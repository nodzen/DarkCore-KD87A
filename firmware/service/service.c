// Only the wire contract and the hand-off to the existing ISP are shared
// with DP. No dispatch table, vectors or callable addresses from stock.
#include "../board/board.h"
#include "../usb/bridge.h"
#include "service.h"
#include "version.h"
#define WORD(a) REG(a)
#include "start.h"
#define RECORD ((const volatile uint32_t *)0xde00u)
#define FIELD ((const volatile uint8_t *)0xde1cu)
#define COMMIT 0x364e444bU
unsigned service_mode;
static unsigned pending, read_field, armed, first_install;
static uint32_t digest(const volatile uint32_t *p, unsigned n) {
  uint32_t x = 0x811c9dc5;
  while (n--)
    x = (x ^ *p++) * 16777619u;
  return x;
}
static uint32_t code_id(void) {
  // Address 0 is the physical vector table, not a C null pointer.
  uintptr_t base = 0;
  __asm volatile("" : "+r"(base));
  return digest((const volatile uint32_t *)base, 0x9800 / 4);
}
static int known(void) {
  return RECORD[15] == COMMIT && installed() && RECORD[0] == digest(RECORD + 7, 8);
}
int service_start(void) {
  first_install = !known();
  service_mode = first_install || code_id() != REG(0x9800) || service_key();
  return service_mode;
}
void service_clear(void) { pending = read_field = armed = 0; }
static int zero(const uint8_t *p, unsigned i) {
  for (; i < 64; i++)
    if (p[i])
      return 0;
  return 1;
}
static void version(uint8_t *o, unsigned part) {
  const char *s = part ? DC_SERVICE : DC_PRODUCT;
  for (unsigned i = 0; i < 64; i++)
    o[i] = 0;
  o[0] = 1;
  o[1] = 13;
  o[4] = part;
  o[5] = 50;
  for (unsigned i = 6; *s; i++)
    o[i] = (uint8_t)*s++;
}
int service_next(uint8_t *o) {
  if (!pending)
    return 0;
  pending = 0;
  version(o, 1);
  return 1;
}
int service_request(const uint8_t *p, uint8_t *o) {
  unsigned go = armed;
  armed = pending = 0;
  if (!service_mode || p[0] != 1)
    return 0;
  for (unsigned i = 0; i < 64; i++)
    o[i] = 0;
  o[0] = 1;
  o[1] = p[1];
  if (bridge_match(p, SERVICE_INFO)) {
    uint32_t sum = code_id();
    for (unsigned i = 0; i < 64; i++)
      o[i] = bridge_byte(i, SERVICE_INFO | 128);
    for (unsigned i = 0; i < 4; i++) {
      o[8 + i] = SYS(0) >> (8 * i);
      o[12 + i] = sum >> (8 * i);
    }
    o[16] = sum == REG(0x9800);
    const uint8_t version[] = {DC_PARTS};
    for (unsigned i = 0; i < sizeof version; ++i)
      o[17 + i] = version[i];
    return 1;
  }
  if (p[1] == 0x16) {
    // Only accept a first provisioning; no way to overwrite an installed ID.
    if (!first_install || known() || p[2] || p[3] || p[4] || p[5] != 32 || !zero(p, 38))
      return 0;
    uint32_t record[16] = {0};
    for (unsigned i = 0; i < 32; i++) {
      unsigned c = p[6 + i];
      if (c - '0' > 9 && (c | 32u) - 'a' > 5)
        return 0;
      record[7 + i / 4] |= c << (8 * (i % 4));
    }
    record[0] = digest(record + 7, 8);
    record[15] = COMMIT;
    if (store_identity(record) && known())
      first_install = 0;
    return 0; // No ACK: the installer reads 15 back and compares all 32 bytes.
  }
  if (!zero(p, 2))
    return 0;
  switch (p[1]) {
  case 1:
    armed = read_field;
    read_field = 0;
    o[5] = 1;
    o[7] = 2;
    o[8] = 1;
    return 1;
  case 13:
    version(o, 0);
    pending = 1;
    return 1;
  case 0x15:
    if (!known())
      return 0;
    o[5] = 32;
    for (unsigned i = 0; i < 32; i++)
      o[6 + i] = FIELD[i];
    read_field = 1;
    return 1;
  case 11:
    if (go && known())
      request_loader();
    return 0;
  default:
    return 0;
  }
}
