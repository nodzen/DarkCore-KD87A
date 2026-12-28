// M252, one IRQ/column. Budget 1388..1436 HCLK cycles at the fast rate.
// TMR2 samples are in 24 MHz ticks. SysTick is an independent 48 MHz clock.
#include "pulse.h"
#include "diag.h"
#define SCAN_TIMER (0x68000001u | BIT(20))
enum { NOMINAL = 706, MIN_SLOT = 694, MAX_SLOT = 718, PRECHARGE = 144, SETTLE = 288 };
static volatile unsigned next_period, good_sofs, age, last_valid;
static volatile uint32_t last_fn;
static unsigned setup_at, faults;
static uint8_t primed;
volatile uint8_t scan_causes;
static volatile uint8_t last_reason;
static volatile Timing timing;
static volatile Incident first;
static unsigned gaps, releases;
static volatile uint8_t expired;
#include "../input/phase.h"
#include "../input/meter.h"
// GPIO modes on these two banks and column selects are owned exclusively
// by the scanner after initialization. Do not touch debugger pins.
static uint32_t inputs_c, inputs_d;
static volatile uint32_t ignored_pin;
static volatile uint32_t *pin_lut[NCOLS];
static void scan_prepare(void) {
  timing.min_late = timing.min_settle = 0xffff;
  last_valid = TICK;
  inputs_c = GPIO(2, 0) & ~0xfffu;
  inputs_d = GPIO(3, 0) & ~0xc0u;
  for (unsigned i = 0; i < NCOLS; ++i)
    pin_lut[i] = reserved(i) ? &ignored_pin : &PIN(pins[i]);
}
static inline void charge(void) {
  GPIO(2, 0) = inputs_c | 0x555;
  GPIO(3, 0) = inputs_d | 0x40;
}
static inline void select_column(unsigned c) {
  GPIO(2, 0) = inputs_c;
  GPIO(3, 0) = inputs_d;
  *pin_lut[c] = 0;
}
// Called only with interrupts masked. A flash stall can swallow several
// compare events; never complete a frame using samples from both sides.
void scan_pause_save(void) {
  TIMER(0) = 0;
  light_stop();
  park();
  phase_reset();
  age = 0;
  primed = col = 0;
  ++serial; // break debounce continuity, not a deadline violation
  barrier();
}
static void scan_restart(void) {
  // PERIOSEL is clear while stopped. Reprogram CMP and discard the
  // latched timer and NVIC requests before starting from column zero.
  TIMER(4) = period;
  TIMER(8) = 1;
  REG(0xe000e284) = 4;
  barrier();
  TIMER(0) = SCAN_TIMER;
}
// Only a deliberate FMC pause gets a fresh watchdog deadline. In particular,
// repeated IRQ faults must not postpone releasing keys after a real stall.
void scan_finish_save(void) {
  last_valid = TICK;
  scan_restart();
}
void light_slower(unsigned ticks);
void light_boundary(void);
// At startup IRQs are already masked and TMR2 is not configured. At runtime
// stop and prime from column 0. Never combine pre/post-change observations.
void board_request_rate(uint8_t rate) {
  if ((rate == SCAN_1K) == manual_1k)
    return;
  manual_1k = rate == SCAN_1K;
  if (!period)
    return;
  __asm volatile("cpsid i" ::: "memory");
  // A safety downgrade is latched for the rest of this power cycle.
  if (!last_reason) {
    scan_pause_save();
    consumed = published;
    period = requested_period();
    light_slower(period);
    timing.min_settle = timing.min_late = 0xffff;
    scan_restart();
  }
  __asm volatile("cpsie i" ::: "memory");
}
// Drop partial frames, never accelerate after a fallback. Keep the
// conservative cumulative rule until the fault distribution is measured.
static __attribute__((noinline)) void fault(unsigned why, unsigned start, unsigned tif) {
  if (!first.reason) {
    first = (Incident){serial,
                       period,
                       start,
                       setup_at,
                       timing.min_settle,
                       timing.min_late,
                       why,
                       col,
                       published - consumed,
                       age,
                       tif,
                       0};
  }
  ++missed;
  if (why == 4) {
    ++timing.fifo;
    scan_causes |= 4;
    return;
  }
  if (why == 1)
    ++timing.settle;
  else if (why == 2)
    ++timing.timeout;
  else
    ++timing.late;
  scan_causes |= why == 1 ? 1 : 2;
  TIMER(0) = 0;
  light_stop();
  phase_reset();
  park();
  primed = col = age = 0;
  ++serial;
  if (++faults == 3) {
    if (period < 2824) {
      last_reason = why;
      period = period <= MAX_SLOT ? 1412 : 2824;
      light_slower(period);
      timing.min_settle = timing.min_late = 0xffff;
    }
    faults = 0;
  }
  scan_restart();
}
volatile uint32_t compensated;
// Bound even a halted TMR2. The caller enters only for a positive deficit.
static __attribute__((noinline)) unsigned settle_guard(unsigned elapsed, unsigned at) {
  unsigned due = setup_at + SETTLE - elapsed;
  if (elapsed <= MAX_SLOT && due - at <= 48 && setup_at <= elapsed) {
    for (unsigned i = 0; i < 16; ++i) {
      at = TIMER(12);
      if (at >= due) {
        ++compensated;
        return at;
      }
    }
  }
  fault(1, at, TIMER(8) & 1);
  return 0;
}
static inline void record_sample(Samples *s, unsigned c, unsigned sampled, unsigned start,
                                 unsigned pc, unsigned pd) {
  sample_clock[published & 3][c] = sampled;
  s->tick[c] = stamp + start;
  s->raw[c] = ((pc & 63) << 1) | (pd & 1);
}
static void timer_irq(void) {
  if (!(TIMER(8) & 1))
    return;
  TIMER(8) = 1;
  if (!primed) {
    charge();
    wait_ticks(period <= MAX_SLOT ? 2 * PRECHARGE : 480);
    select_column(0);
    setup_at = TIMER(12);
    if (TIMER(8) & 1) {
      fault(2, 0, 1);
      return;
    }
    primed = 1;
    return;
  }
  unsigned c = col, elapsed = period;
  unsigned flags = lamp.indicator[c];
  unsigned width = light_window(flags, elapsed);
  unsigned start = TIMER(12);
  // An early IRQ following an expensive slot need not drop a frame.
  // Postpone GPIO and suppress this one pulse; still validate the sample.
  if (elapsed + start < setup_at + SETTLE) {
    start = settle_guard(elapsed, start);
    if (!start)
      return;
    width = 0;
  }
  unsigned pc = GPIO(2, 0x10), pd = PIN(51);
  unsigned sampled = TICK;
  unsigned at = width ? light_open(c, flags) : 0;
  // Validate while PWM is active, before recharging the rows.
  unsigned needed = elapsed <= MAX_SLOT ? SETTLE : 480;
  unsigned span = elapsed + start;
  if (setup_at > elapsed || span < setup_at + needed) {
    light_blank();
    fault(1, start, TIMER(8) & 1);
    return;
  }
  unsigned slack = span - setup_at - needed;
  if (slack < timing.min_settle)
    timing.min_settle = slack;
  light_close(at, width);
  *pin_lut[c] = 1;
  charge();
  unsigned charged = TICK;
  // Start charging before advancing the timebase, especially on a slow bus.
  unsigned next = c == 16 ? 0 : c + 1;
  stamp += elapsed;
  if (!c) {
    dropping = published - consumed >= 4;
    phase_boundary();
  }
  // The precharge window is useful work too, not an additional fixed delay.
  Samples *s = &fifo[published & 3];
  // Column 0 shares its precharge window with the SOF period adjustment.
  // Defer only its stores, never its GPIO read or sample timestamp.
  if (!dropping && c)
    record_sample(s, c, sampled, start, pc, pd);
  // Prefetch the GPIO address during precharge rather than after it.
  volatile uint32_t *selected_pin = pin_lut[next];
  if (lamp.update == 1 || lamp.programming)
    light_prepare(c);
  uint32_t mode_c = inputs_c, mode_d = inputs_d;
  __asm volatile("" ::"r"(selected_pin), "r"(mode_c), "r"(mode_d) : "memory");
  unsigned limit = period - 160;
  unsigned high = elapsed <= MAX_SLOT ? 2 * PRECHARGE : 480;
#pragma clang loop unroll(disable)
  while (((charged - TICK) & 0xffffffu) < high) {
  }
  GPIO(2, 0) = mode_c;
  GPIO(3, 0) = mode_d;
  *selected_pin = 0;
  setup_at = TIMER(12);
  unsigned tif = TIMER(8) & 1;
  if (tif || setup_at > limit) {
    fault(tif ? 2 : 8, start, tif);
    return;
  }
  if (limit - setup_at < timing.min_late)
    timing.min_late = limit - setup_at;
  if (!dropping && !c)
    record_sample(s, 0, sampled, start, pc, pd);
  col = next;
  if (!next)
    light_boundary();
  if (elapsed > MAX_SLOT)
    light_column(next);
  if (!next) {
    ++serial;
    if (dropping) {
      fault(4, start, 0);
      return;
    }
    s->serial = serial;
    last_valid = TICK;
    expired = 0;
    barrier();
    ++published;
  }
}
static void scan_watchdog(void) {
  if (service_mode)
    return;
  // Read last_valid before SysTick. Recheck under the mask only on expiry:
  // an ISR may have published while we were comparing the two timestamps.
  unsigned old = last_valid, time = TICK;
  if (expired || ((old - time) & 0xffffffu) < 384000u)
    return;
  __asm volatile("cpsid i" ::: "memory");
  if (last_valid != old) {
    __asm volatile("cpsie i" ::: "memory");
    return;
  }
  // Flush stalled foreground FIFO and partial samples; prime fresh on restart.
  scan_pause_save();
  consumed = published;
  expired = 1;
  scan_restart();
  __asm volatile("cpsie i" ::: "memory");
  meter_clear();
  ++releases;
  keyboard_release(&keyboard);
}
void diagnostic(unsigned op, uint8_t *p) {
  Health health = {REG(0x9800), keyboard.hid.ep[0].dropped, keyboard.hid.ep[1].dropped, gaps,
                   releases};
  const volatile void *src = &health;
  if (op == DN_TIMING)
    src = &timing;
  if (op == DN_FIRST)
    src = &first;
  // On a collision retry in the foreground, never block TMR2 for a USB copy.
  unsigned before;
  do {
    before = missed;
    // Aligned halfword minima cannot tear in an interrupt.
    if (op == DN_TIMING) {
      Timing snapshot = {timing.settle, timing.timeout,    timing.late,
                         timing.fifo,   timing.min_settle, timing.min_late};
      for (unsigned i = 0; i < 20; i++)
        p[6 + i] = ((const uint8_t *)&snapshot)[i];
    } else {
      for (unsigned i = 0; i < 20; i++)
        p[6 + i] = ((const volatile uint8_t *)src)[i];
    }
    p[26] = last_reason;
  } while (before != missed);
}
