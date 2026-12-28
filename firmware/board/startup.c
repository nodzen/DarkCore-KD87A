#include "board.h"
#include "runtime.h"
#include "../rgb/effects.h"
extern uint32_t __start_bss[], __end_bss[], STACK_TOP[];
extern const uintptr_t vectors[];
static void park(void);
__attribute__((noinline)) static void halt(void) {
  __asm volatile("cpsid i");
  for (;;)
    __asm volatile("wfi");
}
static void clocks(void) {
  SYS(0x100) = 0x59;
  SYS(0x100) = 0x16;
  SYS(0x100) = 0x88;
  // M251BSP CLK: HCLK and USB from HIRC48, TMR2 HIRC/2 at the timer.
  CLK(0) |= 4;
  unsigned left = 480000;
  while (!(CLK(0x50) & 16))
    if (!--left) {
      SYS(0x100) = 0;
      halt();
    }
  REG(0x4000c04c) = 0x103; // FMC CYCCTL, conservative wait states as in DP
  CLK(0x10) = (CLK(0x10) & ~0x107u) | 7;
  CLK(0x20) &= ~255u;
  CLK(0x14) |= 7u << 16;
  CLK(4) |= 0x2fu << 24; // GPIO A..D and F, leave E unchanged
  CLK(8) |= BIT(27) | BIT(4);
  REG(0xe000e014) = 0xffffff;
  REG(0xe000e018) = 0;
  REG(0xe000e010) = 5; // SysTick HCLK, no interrupt
}
// Unsigned delta of the free-running 24-bit downcounter, including wrap.
static inline void wait_ticks(unsigned cycles) {
  uint32_t start = REG(0xe000e018);
  while (((start - REG(0xe000e018)) & 0xffffffu) < cycles) {
  }
}
static const uint8_t pins[NCOLS] = {28, 29, 46, 48, 49, 50, 81, 80, 2,
                                    63, 82, 83, 84, 85, 86, 16, 17};
// PF1/PF0 double as ICE_CLK/ICE_DAT. Leave both intact while debugging.
static unsigned debug_mode;
static int reserved(unsigned i) { return debug_mode && (i == 6 || i == 7); }
static void park(void) {
  for (unsigned i = 0; i < NCOLS; ++i)
    if (!reserved(i))
      PIN(pins[i]) = 1;
}
static void gpio_init(void) {
  // Peripheral reset state required. Do not drive any PWM outputs.
  // Honor a live debugger. A debugger attached under reset must retain SWD.
  debug_mode = REG(0xe000edf0) & 1;
  if (!debug_mode)
    SYS(0x58) &= ~255u; // GPF_MFPL: PF0,PF1 become GPIO on the full matrix.
  park();
  for (unsigned i = 0; i < NCOLS; i++) {
    if (reserved(i))
      continue;
    unsigned id = pins[i], shift = (id & 15) * 2;
    GPIO(id / 16, 0) = (GPIO(id / 16, 0) & ~(3u << shift)) | BIT(shift);
  }
  GPIO(2, 0) &= ~0xfffu;
  GPIO(3, 0) &= ~0xc0u;
  GPIO(2, 0x30) = (GPIO(2, 0x30) & ~0xfffu) | 0x555;
  GPIO(3, 0x30) = (GPIO(3, 0x30) & ~0xc0u) | 0x40;
  GPIO(2, 8) |= 63;
  PIN(51) = 1;
}
Keyboard keyboard;
uint32_t now;
// ISR owns filling and published; foreground owns consumed and keyboard.
// No writer can touch an unread slot while the foreground processes it.
static Samples fifo[4];
static volatile uint32_t published, consumed, missed;
static uint32_t stamp, serial;
// TMR2 at 24 MHz, 17 columns per pass. See scheduler/irq.h.
static volatile unsigned period;
uint32_t frame_count(void) { return consumed; }
uint32_t lost_frames(void) { return missed; }
static volatile uint8_t col;
static uint8_t dropping;
#include "../scheduler/irq.h"
static unsigned calibrated;
uint8_t scan_status(void) {
  // Updated only in the foreground after it consumes a complete frame.
  return (calibrated ? 128u : 0u) | (consumed & 127u);
}
static int drain(void) {
  if (consumed == published)
    return 0;
  barrier();
  Samples *s = &fifo[consumed & 3];
  now = s->tick[NCOLS - 1];
  if (calibrated) {
    if (reserved(6))
      s->raw[6] = s->raw[7] = keyboard.idle;
    keyboard_samples(&keyboard, s);
    if (meter_lease)
      meter_frame(consumed & 3, s);
    if (keyboard.slot_request) {
      select_slot(keyboard.slot_request);
      keyboard.slot_request = 0;
    }
  } else {
    unsigned ones = 0;
    for (unsigned i = 0; i < NCOLS; i++)
      for (unsigned j = 0; j < NROWS; j++)
        ones += (s->raw[i] >> j) & 1;
    // Discard ambiguous frames and retry calibration on the next scan.
    if (ones <= 38 || ones >= 81) {
      keyboard.idle = ones >= 81 ? 127 : 0;
      calibrated = 1;
    }
  }
  barrier();
  ++consumed;
  return calibrated;
}
__attribute__((noinline)) void poll_once(void) {
  scan_watchdog();
  int frame = drain();
  // Retire ACKs and arm the key report before rendering the next RGB frame.
  usb_poll();
  light_update_locks();
  if (frame && keyboard.hid.configured && !keyboard.hid.suspended)
    effects_tick();
}
void reset(void) {
  __asm volatile("cpsid i");
  if (SYS(0) != 0x00f25210u) // Nuvoton M252SD2AE only
    halt();
  light_park(); // before BSS, clocks, identity/CRC and the Esc probe
  REG(0xe000ed08) = (uintptr_t)vectors;
  __asm volatile("dsb\nisb" ::: "memory");
  for (volatile uint32_t *p = __start_bss; p < __end_bss; ++p)
    *p = 0;
  clocks();
  if (service_start()) {
    SYS(0x100) = 0;
    keyboard_init(&keyboard);
    usb_start();
    for (;;)
      poll_once(); // polling only; no scanner, no PWM, SWD intact
  }
  gpio_init();
  light_init();
  phase_reset();
  SYS(0x100) = 0;
  keyboard_init(&keyboard);
  profile_start();
  usb_start();
  TIMER(0) = 0;
  scan_prepare();
  period = requested_period();
  light_slower(period);
  phase_reset();
  TIMER(4) = period;
  TIMER(8) = 1;
  REG(0xe000e284) = 4;
  REG(0xe000e104) = 4;
  TIMER(0) = SCAN_TIMER;
  __asm volatile("cpsie i");
  for (;;)
    poll_once();
}
__attribute__((section(".vectors"), used)) const uintptr_t vectors[80] = {
    (uintptr_t)STACK_TOP, (uintptr_t)reset, [2 ... 49] = (uintptr_t)halt,
    [50] = (uintptr_t)timer_irq, [51 ... 79] = (uintptr_t)halt};
