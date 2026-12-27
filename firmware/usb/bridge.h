#pragma once
#include <stdint.h>
// Extended stock 0D query. Neither command invokes the vendor bootloader.
#define TARGET_PDID 0x00f25210u
#define SERVICE_INFO 0x21
#define DC_PRODUCT "M252,01,KB,JC,GK8110DPRGB,DarkCore"
#define DC_SERVICE "DarkCore service 1.0"
static inline uint8_t bridge_byte(unsigned i, unsigned op) {
  static const uint8_t prefix[] = {1, 13, 'D', 'N', 0x10, 1};
  if (i < 6)
    return prefix[i];
  if (i == 6)
    return op;
  if (i == 7)
    return op ^ 255;
  if (i == 63)
    return 0x9a ^ op;
  return 0;
}
static inline int bridge_match(const volatile uint8_t *b, unsigned op) {
  for (unsigned i = 0; i < 64; i++)
    if (b[i] != bridge_byte(i, op))
      return 0;
  return 1;
}
