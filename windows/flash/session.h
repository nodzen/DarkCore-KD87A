#pragma once
// Same state machine for an offline trace, the built-in simulator and the
// bench. One session only. No resume, no blind block retransmission, no vendor
// secrets.
#include "target.h"
#include "transport.h"
struct snapshot {
  byte value[32];
  int family;
  uint32_t source_core;
  byte version[4];
};
typedef int (*exchange)(int, byte *);
typedef void (*delay_ms)(unsigned);
// Short spacing only for the Native installer. Re-enumeration, erase,
// loader timeouts and the factory-field settle interval are independent.
enum { DP_QUERY_GAP_MS = 20 };
static int hello(exchange io, delay_ms delay) {
  byte request[64] = {1, 1}, response[64];
  const byte expected[64] = {1, 1, 0, 0, 0, 1, 0, 2, 1};
  if (io(0, request) != 64 || io(1, response) != 64 || memcmp(response, expected, 64))
    return 0;
  delay(DP_QUERY_GAP_MS);
  return 1;
}
static int identify_version(exchange io, delay_ms delay) {
  byte req[64], v[64];
  memcpy(req, query, 64);
  if (!hello(io, delay) || io(0, req) != 64 || io(1, v) != 64)
    return 0;
  int family = matching(v, 64, 0);
  return family && io(1, v) == 64 && matching(v, 64, 1) == family ? family : 0;
}
static int identity(exchange io, delay_ms delay) { return identify_version(io, delay) != 0; }
static int get_value(exchange io, struct snapshot *out) {
  byte q[64] = {1, 0x15}, v[64];
  const byte header[] = {1, 0x15, 0, 0, 0, 32};
  if (io(0, q) != 64 || io(1, v) != 64 || memcmp(v, header, 6))
    return 0;
  for (int j = 6; j < 38; j++)
    if (!((v[j] >= '0' && v[j] <= '9') || (v[j] >= 'a' && v[j] <= 'f') ||
          (v[j] >= 'A' && v[j] <= 'F')))
      return 0;
  for (int j = 38; j < 64; j++)
    if (v[j])
      return 0;
  memcpy(out->value, v + 6, 32);
  return 1;
}
static int identify(exchange io, delay_ms delay, struct snapshot *out) {
  if (!identity(io, delay))
    return 0;
  delay(DP_QUERY_GAP_MS);
  return get_value(io, out);
}
// Independent of all Win32 handles. The transition callback closes the previous
// handle and finds exactly one device on the bound physical USB port.
enum stage {
  RUN_OK,
  DEVICE_CHANGED,
  PREP_ERROR,
  SAVE_ERROR,
  ENTRY_ERROR,
  NO_BOOT,
  TX_ERROR,
  NO_APP,
  APP_ERROR,
  SAVE_BACK_ERROR,
  VERIFY_ERROR
};
struct run {
  struct link link;
  delay_ms delay;
  int (*save)(const struct snapshot *);
  int (*transition)(int);
  enum tx transport;
  int (*checked_probe)(struct snapshot *);
  int expected_family;
  int (*verify_target)(void);
};
static int field_changed;
static enum stage update(struct run *r, const byte *image, const struct snapshot *original) {
  struct snapshot now;
  exchange io = r->link.io;
  field_changed = 0;
  if (r->checked_probe) {
    if (!r->checked_probe(&now) || now.family != original->family ||
        now.source_core != original->source_core || memcmp(now.version, original->version, 4))
      return DEVICE_CHANGED;
  } else if (!identify(io, r->delay, &now))
    return DEVICE_CHANGED;
  if ((field_changed = memcmp(now.value, original->value, 32) != 0))
    return DEVICE_CHANGED;
  if (!r->save(&now))
    return SAVE_ERROR;
  r->delay(250);
  if (!hello(io, r->delay))
    return PREP_ERROR;
  byte enter[64] = {1, 11};
  if (io(0, enter) != 64)
    return ENTRY_ERROR;
  if (!r->transition(1))
    return NO_BOOT;
  r->transport = stream(&r->link, image);
  if (r->transport != SENT)
    return TX_ERROR;
  if (!r->transition(0))
    return NO_APP;
  int returned = identify_version(io, r->delay);
  if (r->expected_family && r->expected_family != returned)
    return APP_ERROR;
  if (!returned || (r->verify_target && !r->verify_target()))
    return APP_ERROR;
  byte restore[64] = {1, 0x16, 0, 0, 0, 32};
  memcpy(restore + 6, original->value, 32);
  if (io(0, restore) != 64)
    return SAVE_BACK_ERROR;
  // No 16 ACK in the capture. After settling, verify only the 32-byte field.
  r->delay(1000);
  if (!get_value(io, &now) || (field_changed = memcmp(now.value, original->value, 32) != 0))
    return VERIFY_ERROR;
  return RUN_OK;
}
