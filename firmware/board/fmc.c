#include "board.h"
#include "../device/storage.h"
#define FMC(off) REG(0x4000c000u + (off))
// Private to this image. No address, length, opcode or raw data from USB.
static int issue(unsigned cmd, uint32_t address, uint32_t data) {
  FMC(12) = cmd;
  FMC(4) = address;
  if (cmd == 0x21)
    FMC(8) = data;
  FMC(16) = 1;
  __asm volatile("isb" ::: "memory");
  unsigned left = 480000;
  while (FMC(16) & 1)
    if (!--left)
      return 0;
  return !(FMC(0) & 64);
}
int program_page(volatile Page *page, const uint32_t *words) {
  uintptr_t a = (uintptr_t)page;
  if ((a != 0x9c00 && a != 0x9e00) || (FMC(16) & 1))
    return 0;
  // The foreground owns this operation. Silence timer while APROM can stall.
  __asm volatile("cpsid i" ::: "memory");
  scan_pause_save();
  SYS(0x100) = 0x59;
  SYS(0x100) = 0x16;
  SYS(0x100) = 0x88;
  uint32_t saved = FMC(0) & ~64u;
  FMC(0) = saved | 0x49;
  int ok = issue(0x22, a, 0);
  for (unsigned i = 0; ok && i < 128; i++)
    ok = page->words[i] == ~0u;
  for (unsigned i = 0; ok && i < RECORD_WORDS; i++) {
    ok = issue(0x21, a + 4 * i, words[i]) && page->words[i] == words[i];
  }
  FMC(0) = saved | 64;
  SYS(0x100) = 0;
  scan_resume_save();
  __asm volatile("cpsie i" ::: "memory");
  return ok;
}
#include "../service/service.h"
// Restricted to the two fixed pages in the service protocol. Never
// expose an ISP opcode/address, CONFIG or LDROM through a USB report.
static int service_page(unsigned addr, const uint32_t *record) {
  if (!service_mode || (FMC(16) & 1))
    return 0;
  SYS(0x100) = 0x59;
  SYS(0x100) = 0x16;
  SYS(0x100) = 0x88;
  uint32_t saved = FMC(0) & ~64u;
  FMC(0) = saved | 0x49;
  int ok = issue(0x22, addr, 0);
  for (unsigned i = 0; ok && i < 512; i += 4)
    ok = REG(addr + i) == ~0u;
  if (record)
    for (unsigned i = 0; ok && i < 16; i++)
      ok = issue(0x21, addr + 4 * i, record[i]) && REG(addr + 4 * i) == record[i];
  FMC(0) = saved | 64;
  SYS(0x100) = 0;
  return ok;
}
int store_identity(const uint32_t *record) { return service_page(0xde00, record); }
void request_loader(void) {
  // DP USB_RX_0B (3B94): erase FE00 then request CHIPRST. Unlike DP,
  // do not reset after ISPFF or an incomplete erase.
  if (!service_page(0xfe00, 0))
    return;
  SYS(0x100) = 0x59;
  SYS(0x100) = 0x16;
  SYS(0x100) = 0x88;
  SYS(8) = 1;
  __asm volatile("dsb" ::: "memory");
  for (;;) {
  }
}
