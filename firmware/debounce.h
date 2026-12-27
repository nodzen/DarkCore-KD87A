#ifndef DC_NATIVE_DEBOUNCE_H
#define DC_NATIVE_DEBOUNCE_H
#include "matrix/geometry.h"
#include <stdint.h>
// Zero-init. Active high, masked, 17 columns x 7 bits. Time in 24 MHz ticks.
typedef struct {
  uint32_t since[NCOLS][NROWS];
  uint8_t held[NCOLS];
  uint8_t pending[NCOLS];
  uint8_t quick_wasd;
} Debounce;

// Feed complete frames only. On a gap discard pending evidence before resuming.
void debounce_gap(Debounce *s);
void debounce_single(Debounce *s, unsigned c, uint8_t raw, uint32_t tick, uint32_t down,
                     uint32_t up);
#endif
