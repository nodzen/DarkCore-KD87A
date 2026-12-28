#include "../board/board.h"
#include "effects.h"

// One call per completed scan, never in the column IRQ. No USB traffic for playback.
static const Effect *playing;
static unsigned index_now, tick, countdown, lease;
static Settings base;
static uint8_t last[3];
static unsigned shown, elapsed, previewing;
static Effect preview;
static void spatial(const Effect *e) {
  uint8_t rgb[NCOLS][3];
  effect_strip(e, elapsed, rgb);
  light_strip(rgb, base.brightness);
  shown = 0;
}

static void display(const uint8_t rgb[3]) {
  if (shown && rgb[0] == last[0] && rgb[1] == last[1] && rgb[2] == last[2])
    return;
  Settings frame = base;
  frame.light = LIGHT_STATIC;
  for (unsigned i = 0; i < 3; i++)
    frame.solid[i] = last[i] = rgb[i];
  shown = 1;
  light_set(&frame);
}
static void resume_light(void) {
  previewing = elapsed = lease = shown = index_now = tick = 0;
  countdown = 20;
  if (playing && playing->motion)
    spatial(playing);
  else if (playing)
    display(playing->key[0].rgb);
  else
    light_set(&base);
}
void effects_select(const Settings *s, const Effect *slots) {
  base = *s;
  playing = s->light > LIGHT_STATIC ? &slots[s->light - 2] : 0;
  resume_light();
}
void effects_cancel_preview(void) {
  if (lease)
    resume_light();
}
int effects_preview(const Effect *e) {
  if (!e->count || !e->motion || base.rate != SCAN_1K || (phase_flags() & 5) != 1)
    return 0;
  preview = *e;
  previewing = 1;
  lease = 800;
  elapsed = 0;
  countdown = 20;
  spatial(&preview);
  return 1;
}
int effects_rgb(const uint8_t *input) {
  if (!input[0]) {
    effects_cancel_preview();
    return 1;
  }
  if (input[0] == 2 && previewing) {
    lease = 800;
    return 1;
  }
  if (input[0] != 1 || base.rate != SCAN_1K || (phase_flags() & 5) != 1)
    return 0;
  lease = 800;
  previewing = 0;
  display(input + 1);
  return 1;
}
void effects_tick(void) {
  if (!playing && !lease)
    return;
  if ((phase_flags() & 5) != 1) {
    playing = 0;
    resume_light();
    return;
  }
  if (lease) {
    if (!--lease) {
      resume_light();
      return;
    }
    if (!previewing)
      return;
  }
  if (--countdown)
    return;
  countdown = 20;
  const Effect *e = previewing ? &preview : playing;
  if (e->motion) {
    ++elapsed;
    if ((e->motion >> 5) != FX_GRADIENT)
      spatial(e);
    return;
  }
  if (++tick >= playing->key[index_now].ticks) {
    tick = 0;
    if (++index_now == playing->count)
      index_now = 0;
  }
  uint8_t rgb[3];
  effect_color(playing, index_now, tick, rgb);
  display(rgb);
}
