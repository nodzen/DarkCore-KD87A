#include "keyboard.h"
#include "input/filter.h"
#include "matrix/layout.h"

void keyboard_init(Keyboard *k, uint32_t now, int active_low) {
  *k = (Keyboard){0};
  fast_init(&k->board, now, 0);
  k->idle = active_low ? 127 : 0;
  k->input.down_ms = k->input.up_ms = 2;
}

int keyboard_profile(Keyboard *k, InputProfile input) {
  if (!filter_ms_valid(input.down_ms) || !filter_ms_valid(input.up_ms))
    return 0;
  for (unsigned i = 0; i < PAIRS; ++i)
    if (input.mode[i] > SOCD_NEUTRAL)
      return 0;
  k->input = input;
  for (unsigned i = 0; i < PAIRS; ++i)
    k->first[i] = 0;
  debounce_gap(&k->filter);
  k->refresh = 1;
  return 1;
}

Result keyboard_irq(Keyboard *k, Phase event, uint32_t start, uint32_t done, unsigned pc,
                    unsigned pd) {
  unsigned c = k->board.scan.col;
  Result r = fast_irq(&k->board, event, start, done, pc, pd);
  if (r == INVALID) {
    k->fault = 1;
    return r;
  }
  if (event != SAMPLE)
    return r;
  // Never start halfway through a scan if a slot just became free.
  if (c == 0) {
    k->skipping = k->count == 2;
    k->overruns += k->skipping;
  }
  if (!k->skipping) {
    Samples *out = &k->frames[(k->head + k->count) & 1];
    out->raw[c] = k->board.scan.raw[c];
    out->tick[c] = done;
    if (r == FRAME) {
      out->serial = k->board.scan.scans;
      ++k->count;
    }
  }
  return r;
}

// These six base keys have no alternate Fn binding. Resolve only on a copy;
// suppression must not create a new key-down when the winner is released.
static void resolve(Keyboard *k, uint8_t held[NCOLS], unsigned group, unsigned a, unsigned b) {
  unsigned mode = k->input.mode[group];
  if (mode == SOCD_OFF)
    return;
  uint8_t *left = &held[a / 8], *right = &held[b / 8];
  unsigned x = 1u << (a % 8), y = 1u << (b % 8);
  unsigned pair = !!(*left & x) + 2 * !!(*right & y);
  if (pair != 3) {
    k->first[group] = pair;
    return;
  }
  unsigned winner = k->first[group];
  if (mode == SOCD_NEUTRAL || !winner)
    winner = 0;
  else if (mode == SOCD_LAST)
    winner ^= 3;
  if (winner != 1)
    *left &= ~x;
  if (winner != 2)
    *right &= ~y;
}

static void bind(Keyboard *k) {
  Snapshot next = {0};
  uint8_t base[NCOLS];
  int fn = k->filter.held[10] & 32;
  // Win must be pressed after (or together with) Fn. Never repeat on hold.
  if (fn && (k->filter.held[1] & ~k->previous[1] & 32))
    k->win_lock ^= 1;
  // Retain the Fn path until all bindings from that layer have been released.
  if (!fn && !k->has_layer) {
    for (unsigned c = 0; c < NCOLS; ++c)
      base[c] = k->previous[c] = k->filter.held[c];
  } else {
    k->has_layer = 0;
    for (unsigned c = 0; c < NCOLS; ++c) {
      uint8_t held = k->filter.held[c];
      k->layered[c] &= held;
      if (fn)
        k->layered[c] |= held & ~k->previous[c] & fn_mask[c];
      k->previous[c] = held;
      if (c >= 2 && c <= 13 && (k->layered[c] & 1)) {
        unsigned bit = consumer_bit[c - 2];
        next.media[bit / 8] |= 1u << (bit % 8);
      }
      // Suppress unimplemented local Fn commands, never leak the base action.
      base[c] = held & ~k->layered[c];
      k->has_layer |= k->layered[c];
    }
  }
  if (k->win_lock)
    base[1] &= ~32u;
  resolve(k, base, PAIR_AD, 8 + 3, 24 + 3);
  resolve(k, base, PAIR_WS, 16 + 2, 16 + 3);
  resolve(k, base, PAIR_QE, 8 + 2, 24 + 2);
  for (unsigned c = 0; c < NCOLS; ++c) {
    if (!base[c])
      continue;
    static const uint8_t pos[33] = {[2] = 1, [4] = 2, [8] = 3, [16] = 4, [32] = 5};
    unsigned remaining = base[c] & 63;
    while (remaining) {
      unsigned bit = remaining & -remaining;
      remaining -= bit;
      unsigned id = usage[c][pos[bit]];
      if (!id)
        continue;
      if (id >= 224)
        next.keys[0] |= 1u << (id - 224);
      else
        next.keys[1 + id / 8] |= 1u << (id % 8);
    }
  }
  hid_publish(&k->hid, &next);
}

int keyboard_process(Keyboard *k) {
  if (k->fault) {
    k->settled = 0;
    k->has_layer = 0;
    ++k->faults;
    k->count = k->fault = k->serial = 0;
    debounce_gap(&k->filter);
    for (unsigned c = 0; c < NCOLS; ++c)
      k->filter.held[c] = k->previous[c] = k->layered[c] = 0;
    for (unsigned i = 0; i < PAIRS; ++i)
      k->first[i] = 0;
    hid_release(&k->hid);
    return 1;
  }
  if (!k->count)
    return 0;
  const Samples *in = &k->frames[k->head];
  keyboard_samples(k, in);
  k->head ^= 1;
  --k->count;
  return 1;
}
void keyboard_samples(Keyboard *k, const Samples *in) {
  // Only reuse the raw comparison after all independent timers settled.
  if (k->settled && !k->refresh && in->serial == k->serial + 1) {
    unsigned diff = 0;
    for (unsigned i = 0; i < NCOLS; ++i)
      diff |= in->raw[i] ^ k->sampled[i];
    if (!diff) {
      k->serial = in->serial;
      return;
    }
  }
  // Do not reuse a cached column across profile, sequence or fault boundaries.
  unsigned reuse = !k->refresh && k->serial && in->serial == k->serial + 1;
  if (in->serial != k->serial + 1)
    debounce_gap(&k->filter);
  k->serial = in->serial;
  unsigned changed = k->refresh, waiting = 0;
  unsigned instant = !(k->input.down_ms | k->input.up_ms);
  for (unsigned c = 0; c < NCOLS; ++c) {
    if (reuse && k->sampled[c] == in->raw[c] && !k->filter.pending[c])
      continue;
    k->sampled[c] = in->raw[c];
    uint8_t raw = (in->raw[c] ^ k->idle) & ~masks[c] & 127;
    if (instant) {
      // No pending timestamps can survive keyboard_profile().
      changed |= raw ^ k->filter.held[c];
      k->filter.held[c] = raw;
      continue;
    }
    if (raw == k->filter.held[c]) {
      k->filter.pending[c] = 0;
      continue;
    }
    debounce_single(&k->filter, c, raw, in->tick[c], k->input.down_ms * 24000u,
                    k->input.up_ms * 24000u);
    waiting |= k->filter.pending[c];
    changed |= k->filter.held[c] ^ k->previous[c];
  }
  k->settled = !waiting;
  if (changed)
    bind(k);
  k->refresh = 0;
}
