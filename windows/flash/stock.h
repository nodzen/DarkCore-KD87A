#pragma once
// DP V1.04.01 reports its product, not the MCU part number. Never infer a
// PDID from it. Read live values on the same board using local OpenOCD's Tcl
// RPC (loopback only). No adapter configuration, halt, reset, write or unlock.
#define STOCK_REPLY 96
static int stock_matches(const char *reply, const byte field[32]) {
  // PDID, initial SP, reset vector and pointer used by DP's field 15 routine.
  const char prefix[] = "00f25210200021d00000015520000f5c";
  if (memcmp(reply, prefix, 32))
    return 0;
  const char digits[] = "0123456789abcdef";
  for (unsigned i = 0; i < 32; ++i)
    if (reply[32 + 2 * i] != digits[field[i] >> 4] ||
        reply[33 + 2 * i] != digits[field[i] & 15])
      return 0;
  return 1;
}
#ifdef TEST_TRANSPORT
static int stock_query(char out[STOCK_REPLY]);
#else
static int stock_query(char out[STOCK_REPLY]) {
  static const char request[] =
      "set result [format %08x%08x%08x%08x [lindex [read_memory 0x40000000 32 1] 0] "
      "[lindex [read_memory 0 32 1] 0] [lindex [read_memory 4 32 1] 0] "
      "[lindex [read_memory 0x3964 32 1] 0]]; "
      "foreach n [read_memory 0x20000f5c 8 32] {append result [format %02x $n]}; set "
      "result\x1a";
  WSADATA ws;
  if (WSAStartup(MAKEWORD(2, 2), &ws))
    return 0;
  SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  int ok = 0;
  if (s != INVALID_SOCKET) {
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(6666);
    DWORD timeout = 1500;
    char data[STOCK_REPLY + 1];
    if (!setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof timeout) &&
        !setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout, sizeof timeout) &&
        !connect(s, (const struct sockaddr *)&addr, sizeof addr) &&
        send(s, request, sizeof request - 1, 0) == sizeof request - 1) {
      ULONGLONG start = GetTickCount64();
      unsigned n = 0;
      while (n < sizeof data && GetTickCount64() - start < timeout) {
        int got = recv(s, data + n, sizeof data - n, 0);
        if (got <= 0)
          break;
        n += (unsigned)got;
        if (memchr(data, 0x1a, n))
          break;
      }
      if (n == sizeof data && data[STOCK_REPLY] == 0x1a && GetTickCount64() - start < timeout) {
        memcpy(out, data, STOCK_REPLY);
        ok = 1;
      }
    }
    closesocket(s);
  }
  WSACleanup();
  return ok;
}
#endif
static int stock_check(const byte field[32]) {
  char response[STOCK_REPLY];
  if (!stock_query(response)) {
    note(T(Stock));
    return 0;
  }
  if (!stock_matches(response, field)) {
    note(T(SwdMismatch));
    return 0;
  }
  return 1;
}
