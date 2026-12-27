#include "debounce.h"
static const uint8_t movement[17] = {[1] = 8, [2] = 12, [3] = 8};

void debounce_gap(Debounce *s) {
  for (unsigned c = 0; c < 17; ++c)
    s->pending[c] = 0;
}

static void column(Debounce *s, unsigned c, uint8_t raw, uint32_t tick, uint32_t down,
                   uint32_t up) {
  unsigned diff = (raw ^ s->held[c]) & 127u;
  s->pending[c] &= diff;
  if (!diff)
    return;
  // Iterate only changed contacts, including independent opposite edges.
  static const uint8_t index[65] = {[2] = 1, [4] = 2, [8] = 3, [16] = 4, [32] = 5, [64] = 6};
  while (diff) {
    unsigned bit = diff & -diff;
    unsigned i = index[bit];
    diff -= bit;
    uint32_t threshold = (raw & bit) ? down : up;
    // Only the four physical switches; never accelerate Q/E or Fn neighbours.
    // A second consecutive opposite sample confirms the edge. Unchanged
    // samples, gaps and profile changes clear pending. Explicit 0 ms wins.

    if (s->quick_wasd && (movement[c] & s->pending[c] & bit))
      threshold = 0;
    if (!(s->pending[c] & bit)) {
      s->since[c][i] = tick;
      s->pending[c] |= bit;
    }
    if (tick - s->since[c][i] >= threshold) {
      s->held[c] ^= bit;
      s->pending[c] &= ~bit;
    }
  }
}

void debounce_frame(Debounce *s, const uint8_t raw[17], uint32_t tick, uint32_t down,
                    uint32_t up) {
  for (unsigned c = 0; c < 17; ++c)
    column(s, c, raw[c], tick, down, up);
}

void debounce_samples(Debounce *s, const uint8_t raw[17], const uint32_t tick[17],
                      uint32_t down, uint32_t up) {
  for (unsigned c = 0; c < 17; ++c)
    column(s, c, raw[c], tick[c], down, up);
}

void debounce_single(Debounce *s, unsigned c, uint8_t raw, uint32_t tick, uint32_t down,
                     uint32_t up) {
  // Common case: exactly one edge in the column, pending or new.
  unsigned bit = raw ^ s->held[c];
  if (bit && !(bit & (bit - 1))) {
    static const uint8_t row[65] = {[2] = 1, [4] = 2, [8] = 3, [16] = 4, [32] = 5, [64] = 6};
    uint32_t *since = &s->since[c][row[bit]];
    uint32_t limit = raw & bit ? down : up;
    if (!(s->pending[c] & bit)) {
      *since = tick;
    } else if (s->quick_wasd && (movement[c] & bit)) {
      limit = 0;
    }
    if (tick - *since < limit) {
      s->pending[c] = bit;
    } else {
      s->held[c] = raw;
      s->pending[c] = 0;
    }
    return;
  }
  column(s, c, raw, tick, down, up);
}
