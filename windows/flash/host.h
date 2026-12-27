#pragma once
#include "../../firmware/usb/bridge.h"
#include "core_id.h"
static inline void bridge_request(uint8_t *p, unsigned op) {
  for (unsigned i = 0; i < 64; i++)
    p[i] = bridge_byte(i, op);
}
static inline int signature(const uint8_t *p, uint32_t *id) {
  for (unsigned i = 0; i < 64; i++) {
    if (i >= 8 && i < 12)
      continue;
    uint8_t expected = i >= 12 && i < 16   ? (uint8_t)(CORE_ID >> (8 * (i - 12)))
                       : i >= 17 && i < 21 ? target_version_bytes[i - 17]
                       : i == 16           ? 1
                                           : bridge_byte(i, SERVICE_INFO | 128);
    if (p[i] != expected)
      return 0;
  }
  memcpy(id, p + 8, 4);
  return 1;
}
