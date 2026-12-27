#include "scan.h"
static int before(uint32_t a, uint32_t b) { return (a - b) >> 31; }
static void slot(Scan *s) {
  s->carry += s->extra;
  s->end += s->base;
  if (s->carry >= NCOLS) {
    s->carry -= NCOLS;
    ++s->end;
  }
}
static void apply(Scan *s, Profile p) {
  uint32_t ticks = p.hz == 2000 ? FRAME_TICKS : p.hz == 1000 ? 24000u : 48000u;
  s->base = ticks / NCOLS;
  s->extra = ticks % NCOLS;
  s->active = p;
  s->queued = 0;
}
int scan_request(Scan *s, Profile p) {
  if (s->phase == FAULT || s->queued || (p.hz != 500 && p.hz != 1000 && p.hz != 2000))
    return 0;
  s->pending = p;
  s->queued = 1;
  return 1;
}
void scan_init(Scan *s, uint32_t now, uint16_t blank, uint16_t settle) {
  apply(s, (Profile){.hz = 2000});
  s->due = s->end = now;
  s->scans = s->missed = s->col = s->carry = 0;
  s->blank_ticks = blank;
  s->settle_ticks = settle;
  s->phase = blank && settle && blank + settle < FRAME_TICKS / NCOLS ? BLANK : FAULT;
  slot(s);
}
Phase scan_event(const Scan *s, uint32_t now, Phase timer) {
  // Fail closed on wrong, early or expired events. Caller blanks and disarms.
  if (timer != s->phase || before(now, s->due) || !before(now, s->end))
    return FAULT;
  return timer;
}
#ifdef NATIVE_INLINE_EVENTS
__attribute__((always_inline))
#endif
Result scan_complete(Scan *s, Phase op, uint32_t done, uint8_t bits) {
  if (op == FAULT || scan_event(s, done, op) == FAULT)
    goto fault;
  if (op != SAMPLE) {
    // Do not shorten either wait to recover from a late GPIO update.
    s->due = done + (op == BLANK ? s->blank_ticks : s->settle_ticks);
    uint32_t earliest = s->due + (op == BLANK ? s->settle_ticks : 0);
    if (!before(earliest, s->end))
      goto fault;
    s->phase = op == BLANK ? DRIVE : SAMPLE;
    return NEXT;
  }
  s->raw[s->col] = bits;
  s->due = s->end;
  s->phase = BLANK;
  if (++s->col < NCOLS) {
    slot(s);
    return NEXT;
  }
  s->col = 0;
  ++s->scans;
  if (s->queued)
    apply(s, s->pending);
  slot(s);
  return FRAME; // consumer must snapshot raw before the next sample
fault:
  if (s->phase != FAULT)
    ++s->missed;
  s->queued = 0;
  s->phase = FAULT;
  return INVALID; // discard partial frame, requires explicit restart
}
