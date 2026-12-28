#pragma once
// Foreground only swaps plans while the timer is running. The timer exclusively
// owns this latched plan and all four output masks. Widths are HCLK ticks.
typedef struct {
  volatile uint32_t timeout, live;
  unsigned rgb, full;
  uint8_t mask[4];
  volatile uint8_t indicator[NCOLS], update;
  uint8_t programming;
} Pulse;
extern Pulse lamp;
void light_prepare(unsigned c);
#define BANK(i, r) REG(0x40058000u + 4096u * (i) + (r))
#define TICK REG(0xe000e018)
// CMPDAT terminates individual RGB lanes. MSKDAT (locks) has no compare.
// Bound the window for both, and always isolate the bus before row precharge.
static inline unsigned light_window(unsigned flags, unsigned elapsed) {
  unsigned budget = lamp.timeout;
  if (budget <= elapsed) {
    lamp.timeout = lamp.live = 0;
    return 0;
  }
  lamp.timeout = budget - elapsed;
  // Do not display the old colour on the IRQ that programs the first bank.
  // With the lamp blanked this IRQ can spend the pulse window on CMP writes.
  if (!lamp.live || lamp.update == 1)
    return 0;
  return flags ? lamp.full : lamp.rgb;
}
static inline unsigned light_open(unsigned c, unsigned flags) {
  static const uint8_t locked[NCOLS] = {[14] = 4, [15] = 20};
  BANK(0, 0x24) = 21;
  unsigned at = TICK;
  BANK(1, 0x24) = 21;
  BANK(2, 0x24) = 1;
  BANK(3, 0x24) = 1;
  BANK(0, 0xbc) = flags;
  BANK(0, 0xb8) = lamp.mask[0] | locked[c];
  BANK(1, 0xb8) = lamp.mask[1];
  BANK(2, 0xb8) = lamp.mask[2];
  BANK(3, 0xb8) = lamp.mask[3];
  return at;
}
static inline void light_close(unsigned at, unsigned width) {
  if (!width)
    return;
  // Wait only for any remainder not covered by actual sampling work.
  while (((at - TICK) & 0xffffffu) < width) {
  }
  BANK(0, 0xbc) = 0;
  BANK(0, 0xb8) = 63;
  BANK(1, 0xb8) = 63;
  BANK(2, 0xb8) = 63;
  BANK(3, 0xb8) = 63;
}
