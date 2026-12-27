#include <stdint.h>
// Precompute outside the slot ISR. Physical lane levels, not calibrated sRGB.
// Output: four banks x (six CMPDAT bytes + MSKEN mask); no MMIO.
void solid_plan(const uint8_t levels[3], uint8_t out[28]) {
  static const uint8_t lane[4][6] = {
      {1, 1, 1, 1, 2, 2}, {0, 0, 2, 2, 2, 2}, {0, 1, 2, 2, 1, 0}, {0, 0, 0, 0, 1, 1}};
  for (unsigned bank = 0; bank < 4; bank++) {
    unsigned mask = 0;
    for (unsigned ch = 0; ch < 6; ch++) {
      uint8_t value = levels[lane[bank][ch]];
      out[bank * 7 + ch] = value;
      if (!value)
        mask |= 1u << ch;
    }
    out[bank * 7 + 6] = mask;
  }
}
