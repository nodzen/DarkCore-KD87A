#include "../board/board.h"
#include "light.h"
#define PWM(i, r) REG(0x40058000u + 4096u * (i) + (r))
// A single producer in the foreground. An ISR cannot be preempted by it.
static uint8_t plan[2][28];
static volatile uint8_t selected;
// Foreground renews this 24 MHz countdown ONLY on a configured SOF.
// The timer ISR expires it even if USB polling is wedged. Do not depend
// on phase lock: the scanner can also run at 500 Hz.
#include "../scheduler/pulse.h"
Pulse lamp;
#define pending lamp.update
#define preparing lamp.programming
#define remaining lamp.timeout
#define live lamp.live
#define indicator lamp.indicator
static uint8_t peak[2], duty[2];
static unsigned fraction, active_duty;
#define LAMP_TIMEOUT (4u * 24000u)

// PWM pins only, matching DP's idle level (MSKDAT=0). Preload latches
// before changing direction. Keep PB12/13, PD3, USB and SWD untouched.
// The service path never needs to start a PWM counter.
void light_park(void) {
  CLK(4) |= 7u << 24;
  const uint16_t outputs[] = {0x0efb, 0xcffc, 0x00c0};
  for (unsigned port = 0; port < 3; ++port) {
    uint32_t mode = 0;
    for (unsigned bit = 0; bit < 16; ++bit)
      if (outputs[port] & BIT(bit))
        mode |= BIT(2 * bit);
    GPIO(port, 8) &= ~(uint32_t)outputs[port];
    GPIO(port, 0) = (GPIO(port, 0) & ~(mode | (mode << 1))) | mode;
  }
}
static uint8_t masks[4];
// The producer can cancel a queued frame but never edits the latched one.
// Only the scanner may latch a frame, at the 16 -> 0 boundary.
typedef struct {
  uint8_t rgb[3], mask, repeat;
} Column;
static Column strips[2][NCOLS];
static volatile uint8_t front, queued;
static unsigned spatial;
static uint8_t color_masks[8][4];
void light_blank(void) {
  PWM(0, 0xbc) = 0; // never leave an indicator asserted between columns
  for (unsigned i = 0; i < 4; i++)
    PWM(i, 0xb8) = 63;
}
void light_init(void) {
  // KD87A PB12/13, PB0/1, PA2 and input rows stay GPIO. As in the
  // factory trace, PWM0/1 and BPWM0/1 use PCLK / 6 and 256 steps.
  for (unsigned n = 0; n < 8; n++) {
    uint8_t data[28];
    solid_plan((uint8_t[]){n & 1, n & 2, n & 4}, data);
    for (unsigned i = 0; i < 4; i++)
      color_masks[n][i] = data[7 * i + 6];
  }
  CLK(12) |= 0xf0000;
  CLK(24) |= 0x303;
  light_blank();
  pending = 1; // install black + working lock indicators even without a profile
  for (unsigned i = 0; i < 4; i++)
    plan[0][7 * i + 6] = 63;
  for (unsigned i = 0; i < 4; i++) {
    PWM(i, 0) = 0x3f0000;
    PWM(i, 0x14) = 5;
    PWM(i, 0x30) = 255;
    if (i < 2) {
      PWM(i, 0x18) = PWM(i, 0x1c) = 5;
      PWM(i, 0x38) = PWM(i, 0x40) = 255;
    }
    for (unsigned j = 0; j < 6; j++)
      PWM(i, 0x50 + 4 * j) = 0;
    PWM(i, 0xb0) = 0x0aaa0aaa;
    PWM(i, 0xb4) = 0x555;
    PWM(i, 0xbc) = 0;
    PWM(i, 0xd8) = 63;
    PWM(i, 0x110) = i < 2 ? 21 : 1;
    masks[i] = 63;
  }
  // All four SSCTL registers select PWM0 as the common start source.
  PWM(0, 0x114) = 1;
  SYS(0x38) = 0xaabbbb00;
  SYS(0x3c) = 0xbb00aaaa;
  SYS(0x30) = 0xbbccc0dd;
  SYS(0x40) = 0xbb000000;
  SYS(0x34) = (SYS(0x34) & 0xffff0000u) | 0x9990;
}
void light_stop(void) {
  remaining = 0;
  live = 0;
  light_blank();
}
void light_sof(void) {
  // No flash on a single stray SOF at disconnect or before standby.
  // IRQ preemption must not turn a stale first SOF into permission.
  __asm volatile("cpsid i" ::: "memory");
  live = remaining != 0;
  remaining = LAMP_TIMEOUT;
  __asm volatile("cpsie i" ::: "memory");
}
void light_strip(const uint8_t rgb[][3], unsigned brightness) {
  queued = 0;
  unsigned back = front ^ 1;
  for (unsigned x = 0; x < NCOLS; x++) {
    Column *p = &strips[back][x];
    unsigned mask = 0;
    for (unsigned j = 0; j < 3; j++) {
      unsigned n = (rgb[x][j] * brightness * 3948u + 524288u) >> 20;
      p->rgb[j] = n;
      if (n)
        mask |= 1u << j;
    }
    p->mask = mask;
    // Compare the quantised levels. Column zero always reinstalls the plan,
    // including after a buffer swap, scan restart or rate change.
    p->repeat = x && p->rgb[0] == p[-1].rgb[0] && p->rgb[1] == p[-1].rgb[1] &&
                p->rgb[2] == p[-1].rgb[2];
  }
  barrier();
  queued = back + 1;
}
void light_set(const Settings *s) {
  queued = 0;
  uint8_t rgb[3];
  // Scale duty here; the active scan period controls the pulse window.
  unsigned level = s->light == LIGHT_STATIC ? s->brightness : 0;
  // At 2 kHz, short compare pulses lose a different fraction of each
  // colour to bank start/unmask skew. Dim entire scans at fixed hue instead.
  uint8_t next = selected ^ 1;
  duty[next] = 100;
  if (s->rate == SCAN_2K && level) {
    duty[next] = level < 25 ? 25 : level;
    level = level < 25 ? level * 4 : 100;
  }
  for (unsigned i = 0; i < 3; i++)
    rgb[i] = (s->solid[i] * level * 2632u + 524288u) >> 20;
  for (unsigned i = 0; i < 3; i++)
    rgb[i] = (rgb[i] + 1) / 2;
  solid_plan(rgb, plan[next]);
  peak[next] = rgb[0] > rgb[1] ? rgb[0] : rgb[1];
  if (rgb[2] > peak[next])
    peak[next] = rgb[2];
  barrier();
  selected = next;
  // At the slow rate swap plans after the column select deadline.
  // Keep showing the previous frame until then, without a dark scan.
  pending = s->rate == SCAN_1K && !preparing && pending != 1 ? 2 : 1;
}
// Write one bank per slot with all masks closed. A new request invalidates
// the partial plan. Only switch at a full scan boundary after buffer latch.
// Restore the duty lost at lower scan rates. Max 32,96,128 of 256
// ticks for 2K/1K/500 respectively (4,12,16 us at 8 MHz).
void light_update_locks(void) {
  unsigned leds = keyboard.hid.leds;
  indicator[14] = (leds & 2) << 1;
  indicator[15] = ((leds & 4) << 2) | (keyboard.win_lock << 2);
}
static unsigned gain; // zero means unity
void light_slower(unsigned ticks) {
  if (ticks != 1412) {
    queued = 0;
    spatial = 0;
  }
  gain = ticks == 706 ? 0 : ticks == 1412 ? 2 : 3;
  pending = 1;
}
static unsigned bank;
static inline void load_bank(unsigned i) {
  const uint8_t *p = &plan[selected][i * 7];
  for (unsigned j = 0; j < 6; j++)
    PWM(i, 0x50 + 4 * j) = p[j] * (gain + 1);
  masks[i] = lamp.mask[i] = p[6];
}
void light_prepare(unsigned col) {
  if (pending) {
    spatial = 0;
    pending = 0;
    preparing = 1;
    lamp.full = lamp.rgb = 0;
    bank = 0;
  }
  if (preparing && bank < 4) {
    load_bank(bank++);
  } else if (col == 16) {
    if (preparing) {
      active_duty = duty[selected];
      lamp.rgb = peak[selected] * (gain + 1) * 6;
      lamp.full = 192 * (gain + 1);
    }
    preparing = 0;
  }
}

// Column 16 has already closed. Preserve MSKDAT lock indicators on dark scans.
void light_boundary(void) {
  if (queued && gain == 2) {
    front = queued - 1;
    queued = preparing = pending = 0;
    spatial = 1;
    active_duty = 100;
    lamp.full = 576;
    return;
  }

  // Outputs are still masked. Use the 1 kHz settling interval, not
  // precharge: doing the writes before select would shorten settling.
  if (pending == 2) {
    spatial = 0;
    for (unsigned i = 0; i < 4; i++)
      load_bank(i);
    pending = 0;
    active_duty = 100;
    lamp.rgb = peak[selected] * (gain + 1) * 6;
    lamp.full = 192 * (gain + 1);
    return;
  }
  if (preparing || !active_duty || active_duty == 100)
    return;
  fraction += active_duty;
  unsigned dark = fraction < 100;
  if (!dark)
    fraction -= 100;
  for (unsigned i = 0; i < 4; i++)
    lamp.mask[i] = dark ? 63 : masks[i];
}

// Program the next physical column while every PWM output is masked.
// Group equal lanes to keep this within the 1 kHz settling interval.
void light_column(unsigned next) {
  if (!spatial)
    return;
  const Column *p = &strips[front][next];
  if (p->repeat)
    return;
  // Black columns need no RGB pulse. Lock indicators still use lamp.full.
  lamp.rgb = p->mask ? lamp.full : 0;
  const uint8_t *mask = color_masks[p->mask];
  for (unsigned i = 0; i < 4; i++)
    lamp.mask[i] = mask[i];
#define CMP(b, c) PWM(b, 0x50 + 4 * (c))
  CMP(1, 0) = CMP(1, 1) = CMP(2, 0) = CMP(2, 5) = CMP(3, 0) = CMP(3, 1) = CMP(3, 2) =
      CMP(3, 3) = p->rgb[0];
  CMP(0, 0) = CMP(0, 1) = CMP(0, 2) = CMP(0, 3) = CMP(2, 1) = CMP(2, 4) = CMP(3, 4) =
      CMP(3, 5) = p->rgb[1];
  CMP(0, 4) = CMP(0, 5) = CMP(1, 2) = CMP(1, 3) = CMP(1, 4) = CMP(1, 5) = CMP(2, 2) =
      CMP(2, 3) = p->rgb[2];
#undef CMP
}
