#include "../board/board.h"
#include "effects.h"

// One call per completed scan, never in the column IRQ. No USB traffic for playback.
static const Effect *playing;
static unsigned index_now, tick, countdown, lease;
static Settings base;
static uint8_t last[3];
static unsigned shown;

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
  lease = shown = index_now = tick = 0;
  countdown = 20;
  if (playing)
    display(playing->key[0].rgb);
  else
    light_set(&base);
}
void effects_select(const Settings *s, const Effect *slots) {
  base = *s;
  playing = s->light > LIGHT_STATIC ? &slots[s->light - 2] : 0;
  resume_light();
}
int effects_rgb(const uint8_t *input) {
  if (!input[0]) {
    resume_light();
    return 1;
  }
  if (input[0] != 1 || base.rate != SCAN_1K || (phase_flags() & 5) != 1)
    return 0;
  lease = 800;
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
    if (!--lease)
      resume_light();
    return;
  }
  if (--countdown)
    return;
  countdown = 20;
  if (++tick >= playing->key[index_now].ticks) {
    tick = 0;
    if (++index_now == playing->count)
      index_now = 0;
  }
  uint8_t rgb[3];
  effect_color(playing, index_now, tick, rgb);
  display(rgb);
}
