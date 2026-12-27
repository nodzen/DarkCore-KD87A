#pragma once
// A record is the requested 64-byte frame followed by its actual 64-byte reply.
// Capture only successful transfers on the bound loader handle. Never C345.
#define RECEIPT_BYTES (128u * (BLOCKS + 1u))
static byte exchanges[RECEIPT_BYTES];
static unsigned used;
static HANDLE receipt = INVALID_HANDLE_VALUE;
static int receipt_ok;
static int receipt_path(wchar_t *dest, const wchar_t *log) {
  return swprintf(dest, MAX_PATH, L"%ls.usb", log) > 0;
}
static int reserve_receipt(void) {
  wchar_t path[MAX_PATH];
  used = 0;
  receipt_ok = 1;
  if (!receipt_path(path, auditpath))
    return 0;
  receipt = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL, NULL);
  if (receipt == INVALID_HANDLE_VALUE)
    return 0;
  // Reject unusable storage before entry. Never block the block loop on this file.
  if (!FlushFileBuffers(receipt)) {
    CloseHandle(receipt);
    receipt = INVALID_HANDLE_VALUE;
    DeleteFileW(path);
    return 0;
  }
  return 1;
}
static void capture_packet(int read, const byte *packet) {
  if (used >= RECEIPT_BYTES || ((used / 64) & 1) != (unsigned)read) {
    receipt_ok = 0;
    return;
  }
  memcpy(exchanges + used, packet, 64);
  used += 64;
}
// Validate by decoding the captured bytes independently of stream()/encode().
static int validate_receipt(HANDLE f, const byte *expected, const char *logged_sha) {
  static byte decoded[IMAGE_BYTES];
  LARGE_INTEGER size, start = {0};
  if (!GetFileSizeEx(f, &size) || size.QuadPart != RECEIPT_BYTES ||
      !SetFilePointerEx(f, start, NULL, FILE_BEGIN))
    return 0;
  unsigned off = 0;
  uint32_t state = 1;
  for (unsigned i = 0; i <= BLOCKS; ++i) {
    byte pair[128];
    DWORD n;
    if (!ReadFile(f, pair, 128, &n, NULL) || n != 128 || memcmp(pair, pair + 64, 64))
      return 0;
    if (i == BLOCKS) {
      const byte last[64] = {1, 12, 0, 255, 255};
      if (off != IMAGE_BYTES || memcmp(pair, last, 64))
        return 0;
      if (expected)
        return !memcmp(expected, decoded, IMAGE_BYTES);
      // Verify history against the saved digest, even after a newer BIN
      // has replaced the original. Never use decoded data for updates.
      byte hash[32];
      if (!logged_sha || strlen(logged_sha) < 64 || !hash_image(hash, decoded))
        return 0;
      char digest[65];
      for (unsigned j = 0; j < 32; j++)
        sprintf(digest + 2 * j, "%02x", hash[j]);
      return !memcmp(logged_sha, digest, 64);
    }
    unsigned count = (i + 1 == BLOCKS) ? 16 : 48;
    if (pair[0] != 1 || pair[1] != 12 || pair[2] || 256u * pair[3] + pair[4] != i ||
        pair[5] != count + 2)
      return 0;
    if (off + count > IMAGE_BYTES)
      return 0;
    for (unsigned j = 0; j < count; j++)
      decoded[off++] = pair[6 + j] ^ 255;
    for (unsigned j = 6 + count; j < 64; j++) {
      byte pad = count == 48 && j < 56 ? filler(&state) : 0;
      if (pair[j] != pad)
        return 0;
    }
  }
  return 0;
}
static int finish_receipt(void) {
  if (!attempted && used == 0) {
    CloseHandle(receipt);
    receipt = INVALID_HANDLE_VALUE;
    wchar_t dest[MAX_PATH];
    if (receipt_path(dest, auditpath))
      DeleteFileW(dest);
    event_line("loader_not_entered", 0, 0, 1);
    return 0;
  }
  DWORD n = 0;
  int complete = WriteFile(receipt, exchanges, used, &n, NULL) && n == used &&
                 FlushFileBuffers(receipt) && receipt_ok &&
                 validate_receipt(receipt, image, NULL);
  CloseHandle(receipt);
  receipt = INVALID_HANDLE_VALUE;
  event_line(complete ? "echo_verified" : "echo_incomplete", used / 128, complete ? 0 : 1, 1);
  return complete;
}
static const wchar_t *history_receipt(const wchar_t *log, const char *logged_sha) {
  wchar_t dest[MAX_PATH];
  if (!receipt_path(dest, log))
    return T(LongPath);
  HANDLE f = CreateFileW(dest, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (f == INVALID_HANDLE_VALUE)
    return T(NoTrace);
  int ok = validate_receipt(f, NULL, logged_sha);
  CloseHandle(f);
  return ok ? T(Pairs) : T(Incomplete);
}
