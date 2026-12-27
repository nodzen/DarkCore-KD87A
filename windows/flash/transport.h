#pragma once
#include <stdint.h>
#include <string.h>
#define BLOCKS 1366u
#define IMAGE_BYTES 65536u
typedef uint8_t byte;
// Two trailing CRT rand bytes from the vendor loop, not a CRC.
static byte filler(uint32_t *state) {
  *state = *state * 214013u + 2531011u;
  return (byte)(*state >> 16);
}
static int encode(byte out[64], const byte *image, unsigned block, uint32_t *state) {
  if (block >= BLOCKS)
    return 0;
  unsigned n = block == BLOCKS - 1 ? 16 : 48;
  memset(out, 0, 64);
  out[0] = 1;
  out[1] = 12;
  out[3] = block >> 8;
  out[4] = (byte)block;
  out[5] = n + 2;
  for (unsigned j = 0; j < n; ++j)
    out[6 + j] = ~image[48 * block + j];
  // Tail exits at 16 even though length is 18 (0x40B20C).
  if (n == 48) {
    out[6 + n] = filler(state);
    out[7 + n] = filler(state);
  }
  return 1;
}
static int rehearse(const byte *image) {
  byte b[64];
  uint32_t s = 1;
  unsigned offset = 0;
  for (unsigned k = 0; k < BLOCKS; k++) {
    if (!encode(b, image, k, &s) || b[0] != 1 || b[1] != 12 || b[2] ||
        b[3] * 256u + b[4] != k || b[5] != (k == 1365 ? 18 : 50))
      return 0;
    for (int j = 0; j < b[5] - 2; j++)
      if (offset >= IMAGE_BYTES || (b[6 + j] ^ 255) != image[offset++])
        return 0;
    for (int j = 6 + b[5]; j < 64; j++)
      if (b[j])
        return 0;
  }
  return offset == IMAGE_BYTES;
}
// 0 length, including a short completion, means stop. Never infer a retry.
struct link {
  int (*io)(int, byte *);
  void (*tick)(unsigned);
  unsigned done;
  byte last[64];
};
enum tx {
  SENT,
  WRITE_ERROR,
  READ_ERROR,
  REJECT1,
  REJECT2,
  UNKNOWN_REPLY,
  ECHO_MISMATCH,
  FINAL_ERROR,
  FINAL_READ_ERROR,
  FINAL_MISMATCH
};
static inline enum tx stream(struct link *l, const byte *image) {
  uint32_t state = 1;
  byte b[64];
  l->done = 0;
  for (unsigned i = 0; i < BLOCKS; i++) {
    if (!encode(b, image, i, &state) || l->io(0, b) != 64)
      return WRITE_ERROR;
    memset(l->last, 0xff, 64);
    if (l->io(1, l->last) != 64)
      return READ_ERROR;
    // The vendor checks byte 2 for 1 and 2 only. Restrict lab mode to 0.
    // Observed exact 64-byte echoes, including filler, on REV1.1.
    // Fail closed on RGB, app version or other unrelated replies.
    if (l->last[0] != 1 || l->last[1] != 12)
      return UNKNOWN_REPLY;
    switch (l->last[2]) {
    case 1:
      return REJECT1;
    case 2:
      return REJECT2;
    case 0:
      break;
    default:
      return UNKNOWN_REPLY;
    }
    if (memcmp(l->last, b, 64))
      return ECHO_MISMATCH;
    l->tick(++l->done);
  }
  byte final[64] = {1, 12, 0, 255, 255};
  if (l->io(0, final) != 64)
    return FINAL_ERROR;
  memset(l->last, 0xff, 64);
  if (l->io(1, l->last) != 64)
    return FINAL_READ_ERROR;
  return memcmp(l->last, final, 64) ? FINAL_MISMATCH : SENT;
}
