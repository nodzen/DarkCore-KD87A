#pragma once
#include "../device/wire.h"
enum { FX_SLOTS = 3, FX_KEYS = 24, FX_CHUNK = 20, FX_PARTS = 7 };
enum { FX_HOLD, FX_LINEAR, FX_SMOOTH };
// Each step travels from its colour to the next in ticks of 20 ms.
typedef struct {
  uint8_t rgb[3], ticks, curve;
} Keyframe;
typedef struct {
  uint16_t name[9];
  uint8_t count, reserved;
  Keyframe key[FX_KEYS];
} Effect;
_Static_assert(sizeof(Effect) == FX_CHUNK * FX_PARTS, "effect wire layout");
static inline int valid_effect(const Effect *e) {
  if (e->count > FX_KEYS || e->reserved || (e->count && !e->name[0]))
    return 0;
  for (unsigned i = 0; i < 9; i++) {
    unsigned c = e->name[i];
    if ((c && c < 32) || (c >= 0xd800 && c <= 0xdfff))
      return 0;
  }
  for (unsigned i = 0; i < e->count; i++)
    if (!e->key[i].ticks || e->key[i].curve > FX_SMOOTH)
      return 0;
  return 1;
}
static inline uint32_t record_crc(const void *data, unsigned size) {
  const uint8_t *v = data;
  static const uint32_t nibble[16] = {0,          0x1db71064, 0x3b6e20c8, 0x26d930ac,
                                      0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
                                      0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
                                      0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
  uint32_t c = ~0u;
  for (unsigned i = 0; i < size; ++i) {
    c ^= v[i];
    for (unsigned j = 0; j < 2; j++)
      c = (c >> 4) ^ nibble[c & 15];
  }
  return ~c;
}
// Q8 blend shared with the Control preview.
static inline void effect_color(const Effect *e, unsigned index, unsigned tick,
                                uint8_t rgb[3]) {
  const Keyframe *a = &e->key[index], *b = &e->key[(index + 1 == e->count) ? 0 : index + 1];
  unsigned t = a->curve ? tick * 256 / a->ticks : 0;
  if (a->curve == FX_SMOOTH)
    t = (t * t * (768 - 2 * t) + 32768) >> 16;
  for (unsigned i = 0; i < 3; ++i)
    rgb[i] = (a->rgb[i] * (256 - t) + b->rgb[i] * t + 128) >> 8;
}
void effects_select(const Settings *s, const Effect *slots);
int effects_rgb(const uint8_t *input);
void effects_tick(void);
