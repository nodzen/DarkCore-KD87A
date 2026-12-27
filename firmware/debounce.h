#ifndef DC_NATIVE_DEBOUNCE_H
#define DC_NATIVE_DEBOUNCE_H
#include <stdint.h>
// Zero-init. Active high, masked, 17 columns x 7 bits. Time in 24 MHz ticks.
typedef struct {
  uint32_t since[17][7];
  uint8_t held[17];
  uint8_t pending[17];
  uint8_t quick_wasd;
} Debounce;

// Feed complete frames only. On a gap discard pending evidence before resuming.
void debounce_gap(Debounce *s);
void debounce_frame(Debounce *s, const uint8_t raw[17], uint32_t tick, uint32_t down,
                    uint32_t up);
// Actual SAMPLE timestamps for a complete scan (including rate transitions).
void debounce_samples(Debounce *s, const uint8_t raw[17], const uint32_t tick[17],
                      uint32_t down, uint32_t up);
void debounce_single(Debounce *s, unsigned c, uint8_t raw, uint32_t tick, uint32_t down,
                     uint32_t up);
#endif
