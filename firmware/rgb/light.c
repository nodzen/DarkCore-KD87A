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
void light_blank(void) {
  PWM(0, 0xbc) = 0; // never leave an indicator asserted between columns
  for (unsigned i = 0; i < 4; i++)
    PWM(i, 0xb8) = 63;
}
void light_init(void) {
  // KD87A PB12/13, PB0/1, PA2 and input rows stay GPIO. As in the
  // factory trace, PWM0/1 and BPWM0/1 use PCLK / 6 and 256 steps.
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
void light_set(const Settings *s) {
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
  // Outputs are still masked. Use the 1 kHz settling interval, not
  // precharge: doing the writes before select would shorten settling.
  if (pending == 2) {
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
