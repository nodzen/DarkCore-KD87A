#pragma once
// Virtual device. No HID functions, delays, filenames or background work.
#include "session.h"
#include "fixture.h"
struct replay_state {
  unsigned app, blocks, acks, changes, saved, ticks, calls, cut, alter;
  int boot, final;
  const byte *reference;
  byte sent[64];
};
static struct replay_state sim;
static int simulated_io(int read, byte *p) {
  unsigned call = ++sim.calls;
  if (call == sim.cut)
    return 0;
  if (sim.boot) {
    unsigned ix = sim.acks;
    if (ix > BLOCKS || sim.blocks != ix + (unsigned)read)
      return 0;
    if (read) {
      memcpy(p, sim.reference ? sim.reference + 64 * (2 * ix + 1) : sim.sent, 64);
      sim.acks++;
      if (ix == BLOCKS)
        sim.final = 1;
    } else {
      if (sim.reference && memcmp(p, sim.reference + 64 * 2 * ix, 64))
        return 0;
      if (ix < BLOCKS && (p[3] * 256u + p[4] != ix || p[5] != (ix == BLOCKS - 1 ? 18 : 50)))
        return 0;
      memcpy(sim.sent, p, 64);
      sim.blocks++;
    }
  } else {
    if (sim.app >= 25 || (sim.app >= 17 && sim.changes != 2))
      return 0;
    unsigned ix = sim.app < 23 ? sim.app : sim.app - 18; // Additional readback: 15
    const byte *a = app_trace[ix];
    if (a[0] != read)
      return 0;
    if (read)
      memcpy(p, a + 1, 64);
    else if (memcmp(p, a + 1, 64))
      return 0;
    sim.app++;
  }
  if (read && call == sim.alter)
    p[read && sim.boot ? 10 : 6] ^= 1;
  return 64;
}
static void no_delay(unsigned ms) { (void)ms; }
static int sim_save(const struct snapshot *s) {
  return sim.app == 14 && !memcmp(s->value, app_trace[6] + 7, 32) && ++sim.saved == 1;
}
static int sim_transition(int boot) {
  if (sim.app != 17 ||
      (boot ? (sim.changes != 0 || sim.saved != 1) : (sim.changes != 1 || !sim.final)))
    return 0;
  sim.boot = boot;
  sim.changes++;
  return 1;
}
static void sim_tick(unsigned n) { sim.ticks = n; }
static int simulate(const byte *img, const byte *trace, unsigned cut, unsigned alter) {
  prepare_fixture();
  memset(&sim, 0, sizeof sim);
  sim.reference = trace;
  sim.cut = cut;
  sim.alter = alter;
  struct run r = {.link = {simulated_io, sim_tick, 0, {0}},
                  .delay = no_delay,
                  .save = sim_save,
                  .transition = sim_transition};
  struct snapshot s;
  return rehearse(img) && identify(simulated_io, no_delay, &s) &&
         update(&r, img, &s) == RUN_OK && sim.app == 25 && sim.changes == 2 &&
         sim.acks == BLOCKS + 1 && sim.ticks == BLOCKS && sim.saved == 1;
}
