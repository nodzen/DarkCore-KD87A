#ifndef NATIVE_FAST_H
#define NATIVE_FAST_H
#include "scan.h"
// Virtual only. No physical addresses. Timings are in 24 MHz ticks.
typedef struct {
  uint32_t generation, trigger, first, last;
  uint8_t armed, ready, part[2];
} Capture;
typedef struct {
  uint32_t last;
  int32_t error;
  uint8_t valid;
} Lock;
typedef struct {
  Scan scan;
  Capture dma;
  Lock sync;
  uint32_t compare, pwm_writes, pin_writes, commits, starts;
  uint16_t pins[6];
  uint8_t plan[4], next[28], masked[4], cmp[4][6], previous, dirty, lit, use_dma;
} Fast;
void solid_plan(const uint8_t levels[3], uint8_t out[28]);
void fast_init(Fast *f, uint32_t t, int dma);
int fast_request(Fast *f, Profile p);
Result fast_irq(Fast *f, Phase event, uint32_t start, uint32_t done, unsigned pc, unsigned pd);
int dma_part(Capture *d, uint32_t id, unsigned port, uint32_t tick, uint8_t value);
void in_complete(Lock *l, uint32_t tick, uint32_t boundary);
int phase_trim(Lock *l, uint32_t now);
#endif
