#pragma once
#include "../device/wire.h"
#include "../matrix/geometry.h"
enum { FX_SLOTS = 3, FX_KEYS = 24, FX_CHUNK = 20, FX_PARTS = 7 };
enum { FX_HOLD, FX_LINEAR, FX_SMOOTH };
// Each step travels from its colour to the next in ticks of 20 ms.
typedef struct {
  uint8_t rgb[3], ticks, curve;
} Keyframe;
typedef struct {
  uint16_t name[9];
  uint8_t count, motion;
  Keyframe key[FX_KEYS];
} Effect;
_Static_assert(sizeof(Effect) == FX_CHUNK * FX_PARTS, "effect wire layout");
static inline int valid_effect(const Effect *e) {
  if (e->count > FX_KEYS || (e->motion && (!(e->motion >> 5) || (e->motion >> 5) > 6)) ||
      (e->count && !e->name[0]))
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
// Motion byte: pattern (3 bits), reverse, scale (2), speed (2).
// Zero preserves full-board loops. All rendering runs in the foreground.
enum { FX_ALL, FX_WAVE, FX_BARS, FX_MIRROR, FX_COMET, FX_GRADIENT, FX_TWINKLE };
#define MOTION(kind) ((kind) << 5)
static inline void effect_strip(const Effect *e, unsigned time, uint8_t rgb[NCOLS][3]) {
  const unsigned kind = e->motion >> 5, scale = (e->motion >> 2) & 3, speed = e->motion & 3;
  unsigned total = 0;
  for (unsigned i = 0; i < e->count; i++)
    total += e->key[i].ticks;
  if (!total)
    return;
  unsigned t = speed == 3 ? time / 2 : time << speed;
  if (kind == FX_GRADIENT)
    t = 0;
  unsigned span = (unsigned[]){17, 8, 5, 34}[scale];
  for (unsigned c = 0; c < NCOLS; c++) {
    unsigned x = e->motion & 16 ? NCOLS - 1 - c : c;
    if (kind == FX_MIRROR) {
      x = c > 8 ? c - 8 : 8 - c;
      if (e->motion & 16)
        x = 8 - x;
    }
    if (kind == FX_TWINKLE)
      x = (x * 23 + x * x * 7) % 97;
    unsigned phase = kind == FX_ALL ? 0 : x * total / span;
    unsigned pos = (t + total - phase % total) % total;
    unsigned i = 0;
    while (pos >= e->key[i].ticks)
      pos -= e->key[i++].ticks;
    effect_color(e, i, kind == FX_BARS ? 0 : pos, rgb[c]);
    if (kind == FX_COMET) {
      unsigned fade = (t + total - phase % total) % total;
      unsigned brightness = fade * 3 >= total ? 0 : 255 - 765 * fade / total;
      for (unsigned j = 0; j < 3; j++)
        rgb[c][j] = rgb[c][j] * brightness / 255;
    }
  }
}
void effects_cancel_preview(void);
int effects_preview(const Effect *e);
void effects_select(const Settings *s, const Effect *slots);
int effects_rgb(const uint8_t *input);
void effects_tick(void);
