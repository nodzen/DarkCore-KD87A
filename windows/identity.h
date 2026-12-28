#pragma once
#include "version.h"
#include "../firmware/usb/bridge.h"
static inline int compatible(const uint8_t v[4]) {
  return v[0] == 1 && v[1] <= 99 && v[2] <= 99 && v[3] <= 99 &&
         (v[1] || v[2] || !v[3] || v[3] >= 4);
}
static inline void version_label(wchar_t *out, size_t size, const uint8_t v[4], uint32_t code) {
  if (v[3])
    swprintf(out, size, L"%u.%u.%u-rc.%u · %08X", v[0], v[1], v[2], v[3], code);
  else
    swprintf(out, size, L"%u.%u.%u · %08X", v[0], v[1], v[2], code);
}
