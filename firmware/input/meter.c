#include "../board/board.h"
#include "meter.h"
#include "../matrix/layout.h"

// Polling is opt-in. No hooks on the PC, no keys or timestamps in Flash.
// Follow one unambiguous NKRO press from a quiet matrix to one IN token.
// HCLK SysTick counts down and wraps every ~349 ms. Cancel long before wrap.
unsigned meter_lease;
uint32_t sample_clock[4][NCOLS];
static Latency result;
static enum { QUIET, ARMED, FILTERING, WAIT_ACK } state;
static unsigned serial, column, row, edge, ready, expected;
#define CLOCK REG(0xe000e018)
#define AGE(at) ((edge - (at)) & 0xffffffu)
#define LIMIT (48000u * 50)
void meter_clear(void) {
  meter_lease = 0;
  state = QUIET;
  result = (Latency){0};
}
void meter_reply(unsigned op, uint8_t *out) {
  if (op == DN_STOP || !meter_lease)
    meter_clear();
  if (op == DN_LATENCY)
    meter_lease = 1500; // renewed every 200 ms
  for (unsigned i = 0; i < sizeof result; i++)
    out[6 + i] = ((const uint8_t *)&result)[i];
  out[26] = 0;
  if (op == DN_LATENCY)
    out[26] = keyboard.hid.boot ? METER_BOOT : METER_RELEASE + state;
}
static void reject(void) {
  // Count an ambiguous chord once, not every scan until release. An empty
  // ARMED frame is normal and is handled below without calling reject().
  if (state != QUIET)
    ++result.rejected;
  state = QUIET;
}
void meter_frame(unsigned slot, const Samples *frame) {
  Hid *h = &keyboard.hid;
  Endpoint *e = &h->ep[0];
  if (!--meter_lease) {
    meter_clear();
    return;
  }
  unsigned gap = frame->serial != serial + 1;
  serial = frame->serial;
  if (gap || h->boot || h->suspended || !h->configured ||
      (state >= FILTERING && AGE(CLOCK) >= LIMIT)) {
    reject();
    return;
  }
  if (state == WAIT_ACK)
    return;
  // Once a chord/other ambiguous input has been rejected, the next eligible
  // event requires a fully settled empty keyboard with no pending reports.
  if (state == QUIET && (!keyboard.settled || e->busy || e->count))
    return;
  unsigned col = 0, bit = 0, held = 0;
  if (state == FILTERING && keyboard.settled) {
    // No pending edges: held is the already masked raw image of this scan.
    for (unsigned c = 0; c < NCOLS; ++c) {
      if (!(keyboard.filter.held[c] & 63))
        continue;
      if (c != column || (keyboard.filter.held[c] & 63) != (1u << row)) {
        reject();
        return;
      }
      col = c;
      bit = keyboard.filter.held[c] & 63;
    }
  } else
    for (unsigned c = 0; c < NCOLS; c++) {
      unsigned bits = (frame->raw[c] ^ keyboard.idle) & ~masks[c] & 63;
      held |= keyboard.filter.held[c] & 63;
      if (!bits)
        continue;
      if (bit || (bits & (bits - 1))) {
        reject();
        return;
      }
      col = c;
      bit = bits;
    }
  if (!bit) {
    if (state == ARMED)
      state = QUIET;
    reject();
    if (!held && !e->busy && !e->count)
      state = ARMED;
    return;
  }
  if (state == QUIET)
    return;
  unsigned r = 0;
  while ((1u << r) != bit)
    ++r;
  unsigned code = usage[col][r];
  if (!code || e->busy || e->count > 1) {
    reject();
    return;
  }
  if (state == ARMED) {
    edge = sample_clock[slot][col];
    column = col;
    row = r;
    state = FILTERING;
  }
  if (col != column || row != r) {
    reject();
    return;
  }
  if (!e->count)
    return;
  unsigned pos = code >= 224 ? 0 : 1 + code / 8;
  if (!(h->state.keys[pos] & (1u << (code % 8)))) {
    reject();
    return;
  }
  ready = AGE(CLOCK);
  expected = e->active.token + 1;
  state = WAIT_ACK;
}
void meter_ack(unsigned token, unsigned at) {
  if (state != WAIT_ACK)
    return;
  unsigned delta = AGE(at);
  if (token != expected || delta >= LIMIT || delta < ready) {
    reject();
    return;
  }
  // Bound the running average even if a session lasts several hours.
  if (result.count == 1024)
    result.count = result.sum = 0;
  ++result.count;
  result.last = delta;
  result.sum += delta;
  result.ready = ready;
  state = QUIET;
}
