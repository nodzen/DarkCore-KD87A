#ifndef DC_NATIVE_KEYBOARD_H
#define DC_NATIVE_KEYBOARD_H
#include "debounce.h"
#include "hid.h"

enum { SOCD_OFF, SOCD_LAST, SOCD_FIRST, SOCD_NEUTRAL };
enum { PAIR_AD, PAIR_WS, PAIR_QE, PAIRS };
typedef struct {
  uint8_t down_ms, up_ms, mode[PAIRS];
} InputProfile;
typedef struct {
  uint32_t tick[NCOLS], serial;
  uint8_t raw[NCOLS];
} Samples;
typedef struct {
  uint32_t serial;
  Debounce filter;
  uint8_t previous[NCOLS], layered[NCOLS], first[PAIRS], idle, refresh;
  InputProfile input;
  Hid hid;
  uint8_t sampled[NCOLS], settled;
  volatile uint8_t win_lock;
  uint8_t has_layer, slot_request;
} Keyboard;

void keyboard_init(Keyboard *k);
// Main loop: apply before processing the next frame. 0/1/2/4/6 ms, per pair
// modes.
int keyboard_profile(Keyboard *k, InputProfile input);
void keyboard_release(Keyboard *k);
void keyboard_samples(Keyboard *k, const Samples *in);
#endif
