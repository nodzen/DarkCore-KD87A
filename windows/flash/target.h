#pragma once
#include <stddef.h>
#include <string.h>
#include "../../firmware/usb/bridge.h"
enum { FACTORY = 1, NATIVE = 2 };
static const unsigned char query[64] = {1, 13};
static int matching(const unsigned char *data, unsigned len, unsigned part) {
  if (part > 1 || len != 64)
    return 0;
  const char *s = part ? "May  4 2023,14:09:25" : "M252,01,KB,JC,GK8110DPRGB,V1.04.01";
  const unsigned char header[6] = {1, 13, 0, 0, (unsigned char)part, 50};
  if (memcmp(data, header, 6))
    return 0;
  // Both supported devices pad the two version reports with zeroes.
  const unsigned char *end = memchr(data + 6, 0, 58);
  if (!end)
    return 0;
  for (; end < data + 64; end++)
    if (*end)
      return 0;
  const char *native = part ? DC_SERVICE : DC_PRODUCT;
  if (!memcmp(data + 6, native, strlen(native) + 1))
    return NATIVE;
  return !memcmp(data + 6, s, strlen(s) + 1) ? FACTORY : 0;
}
static inline int acceptable(unsigned count, unsigned boot, unsigned in_size, unsigned out_size,
                             unsigned feature) {
  return count == 1 && !boot && in_size == 64 && out_size == 64 && feature == 0;
}
