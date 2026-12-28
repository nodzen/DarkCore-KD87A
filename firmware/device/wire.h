#ifndef DC_NATIVE_WIRE_H
#define DC_NATIVE_WIRE_H
#include <stdint.h>
#define DN_VERSION 0x10
#define DN_INFO 10
#include "../input/filter.h"
enum { SCAN_1K = 1, SCAN_2K = 2 };
enum { DN_GET = 1, DN_APPLY, DN_SAVE, DN_STATS };
enum { LIGHT_OFF, LIGHT_STATIC, LIGHT_LAST = 4 };
enum { DN_SLOT = 11, DN_STAGE, DN_COMMIT, DN_RGB, DN_PREVIEW };
// Public profile. Padding outside this payload must be zero.
typedef struct {
  uint8_t rate, down, up, socd[3], light;
  uint8_t solid[3], brightness;
  uint8_t quick_wasd;
} Settings;
_Static_assert(sizeof(Settings) == 12, "wire size");
static inline int valid_settings(const Settings *s) {
  if (!filter_ms_valid(s->down) || !filter_ms_valid(s->up) ||
      (s->rate != SCAN_1K && s->rate != SCAN_2K) || s->quick_wasd > 1)
    return 0;
  return (s->socd[0] | s->socd[1] | s->socd[2]) <= 3 && s->light <= LIGHT_LAST &&
         (s->light <= LIGHT_STATIC || s->rate == SCAN_1K) && s->brightness <= 100;
}
static inline uint8_t dn_crc(const uint8_t *p) {
  uint8_t c = 0;
  for (unsigned i = 0; i < 31; i++) {
    c ^= p[i];
    for (unsigned j = 0; j < 8; j++)
      c = (c << 1) ^ ((c & 128) ? 7 : 0);
  }
  return c;
}
#endif
