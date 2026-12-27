#ifndef DC_NATIVE_KEYBOARD_H
#define DC_NATIVE_KEYBOARD_H
#include "debounce.h"
#include "fast.h"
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
// Virtual HAL: event dispatch and main loop are serialized. No physical ISR
// synchronization implied. Only keyboard_irq writes samples and touches Fast.
typedef struct {
  Fast board;
  Samples frames[2];
  uint32_t overruns, faults, serial;
  uint8_t head, count, skipping, fault;
  Debounce filter;
  uint8_t previous[NCOLS], layered[NCOLS], first[PAIRS], idle, refresh;
  InputProfile input;
  Hid hid;
  uint8_t sampled[NCOLS], settled;
  volatile uint8_t win_lock;
  uint8_t has_layer;
} Keyboard;

void keyboard_init(Keyboard *k, uint32_t now, int active_low);
// Main loop: apply before processing the next frame. 0/1/2/4/6 ms, per pair
// modes.
int keyboard_profile(Keyboard *k, InputProfile input);
Result keyboard_irq(Keyboard *k, Phase event, uint32_t start, uint32_t done, unsigned pc,
                    unsigned pd);
// One complete scan or fault per call. Drain even when USB is blocked.
int keyboard_process(Keyboard *k);
void keyboard_samples(Keyboard *k, const Samples *in);
#endif
