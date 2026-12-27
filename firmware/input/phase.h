#pragma once
// Only voluntary 1 kHz and normal 2 kHz track SOF. After a safety
// downgrade there is no further correction or manual acceleration.
static volatile uint8_t manual_1k;
static inline unsigned requested_period(void) { return manual_1k ? 1412 : NOMINAL; }
void phase_reset(void) {
  next_period = requested_period();
  good_sofs = 0;
  last_fn = ~0u;
}
unsigned phase_flags(void) {
  unsigned p = period;
  if (p == 2824)
    return 0;
  return (p <= MAX_SLOT ? 5u : 1u) | (!last_reason && good_sofs >= 8 ? 2u : 0u);
}
void phase_sof(void) {
  unsigned fn = REG(0x400c008c) & 2047u;
  __asm volatile("cpsid i" ::: "memory");
  unsigned next = col, p = period, cnt = TIMER(12), late = TIMER(8) & 1;
  __asm volatile("cpsie i" ::: "memory");
  if (!p || last_reason || late || cnt >= p) {
    phase_reset();
    return;
  }
  unsigned prev = last_fn;
  if (prev != ~0u && ((fn - prev) & 2047u) != 1) {
    ++gaps;
    phase_reset();
    last_fn = fn;
    age = 0;
    return;
  }
  if (!age) {
    phase_reset();
    return;
  }
  last_fn = fn;
  age = 0;
  int error = (int)((next ? next - 1 : 16) * p + cnt) - 2678;
  int frame = p > MAX_SLOT ? 24000 : 12000;
  if (error > frame / 2)
    error -= frame;
  int adjust = error / 64;
  next_period = requested_period() + (adjust > 12 ? 12 : adjust < -12 ? -12 : adjust);
  if (error < -360 || error > 360)
    good_sofs = 0;
  else if (good_sofs < 8)
    ++good_sofs;
}
static inline void phase_boundary(void) {
  unsigned base = requested_period();
  if (age < 4 && ++age == 4) {
    next_period = base;
    good_sofs = 0;
  }
  unsigned p = next_period;
  if (!last_reason && p != period && p - (base - 12) <= 24 && TIMER(12) < base - 132) {
    TIMER(4) = p;
    period = p;
  }
}
