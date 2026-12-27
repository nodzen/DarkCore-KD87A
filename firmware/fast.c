#include "fast.h"
// GPIO alias IDs: bank*16 + bit. Only the scanner owns these lines.
static const uint8_t select_pin[NCOLS] = {28, 29, 46, 48, 49, 50, 81, 80, 2,
                                          63, 82, 83, 84, 85, 86, 16, 17};
static void mask(Fast *f) {
  for (unsigned b = 0; b < 4; b++)
    f->masked[b] = 63;
  f->pwm_writes += 4;
}
static void park(Fast *f) {
  if (f->previous < NCOLS) {
    unsigned id = select_pin[f->previous];
    f->pins[id >> 4] |= 1u << (id & 15);
    f->pin_writes++;
    f->previous = NCOLS;
  }
}
void fast_init(Fast *f, uint32_t t, int dma) {
  *f = (Fast){0};
  scan_init(&f->scan, t, 144, 288);
  f->compare = t;
  f->use_dma = !!dma;
  f->previous = NCOLS;
  for (unsigned i = 0; i < NCOLS; i++) {
    unsigned id = select_pin[i];
    f->pins[id >> 4] |= 1u << (id & 15);
  }
  mask(f);
}
int fast_request(Fast *f, Profile p) {
  if ((f->dirty && !f->scan.queued) || !scan_request(&f->scan, p))
    return 0;
  const uint8_t *old = f->scan.active.rgb;
  f->dirty = old[0] != p.rgb[0] || old[1] != p.rgb[1] || old[2] != p.rgb[2];
  if (f->dirty)
    solid_plan(p.rgb, f->next);
  return 1;
}
// Model two independent timed reads. Reject missing, duplicate, stale,
// excessively skewed or early data; a late IRQ cannot validate an old sample.
int dma_part(Capture *d, uint32_t id, unsigned port, uint32_t tick, uint8_t value) {
  if (!d->armed || id != d->generation || port > 1)
    return 0;
  if ((d->ready & (1u << port)) || tick - d->trigger > 32u ||
      (d->ready && tick - d->first > 8u)) {
    d->armed = 0;
    return 0;
  }
  if (!d->ready)
    d->first = tick;
  d->last = tick;
  d->part[port] = value;
  d->ready |= 1u << port;
  return 1;
}
// Timestamp of a completed interrupt IN, not an SOF or an IN token.
// Aim to finish 60 us before the next host window at 2K. Phase modulo 500 us.
void in_complete(Lock *l, uint32_t tick, uint32_t boundary) {
  int32_t e = (int32_t)((tick - boundary) % FRAME_TICKS) - 1440;
  if (e > FRAME_TICKS / 2)
    e -= FRAME_TICKS;
  if (l->valid && tick - l->last < 12000u)
    return;
  if (!l->valid || tick - l->last > 24000u * 64)
    l->error = e;
  else {
    int32_t delta = e - l->error;
    if (delta > 6000)
      delta -= 12000;
    if (delta < -6000)
      delta += 12000;
    l->error += delta / 4;
    if (l->error > 6000)
      l->error -= 12000;
    if (l->error < -6000)
      l->error += 12000;
  }
  l->last = tick;
  l->valid = 1;
}
int phase_trim(Lock *l, uint32_t now) {
  if (!l->valid || now - l->last > 24000u * 64) {
    l->valid = 0;
    return 0;
  }
  int trim = l->error / 8;
  trim = trim > 36 ? 36 : trim < -36 ? -36 : trim;
  l->error -= trim;
  return trim;
}
static Result abort_scan(Fast *f) {
  mask(f);
  park(f);
  f->dma.armed = 0;
  f->sync.valid = 0;
  f->dirty = 0;
  return scan_complete(&f->scan, FAULT, f->compare, 0);
}
#ifdef NATIVE_INLINE_EVENTS
__attribute__((always_inline))
#endif
Result fast_irq(Fast *f, Phase event, uint32_t start, uint32_t done, unsigned pc, unsigned pd) {
  Scan *s = &f->scan;
  Capture *d = &f->dma;
  if (scan_event(s, start, event) == FAULT || done - start >= s->end - start ||
      f->compare != s->due)
    return abort_scan(f);
  if (event == BLANK) {
    if (f->lit)
      mask(f);
    park(f);
    // Upload two lanes per slot in a fully blanked frame, never expose
    // a partial colour. Columns 12..16 give the shadow registers time to load.
    if (f->dirty && !s->queued) {
      f->lit = 0;
      if (s->col < 12) {
        unsigned b = s->col / 3, ch = (s->col % 3) * 2;
        f->cmp[b][ch] = f->next[7 * b + ch];
        f->cmp[b][ch + 1] = f->next[7 * b + ch + 1];
        f->plan[b] = f->next[7 * b + 6];
        f->pwm_writes += 2;
      }
    }
  } else if (event == DRIVE) {
    unsigned id = select_pin[s->col];
    f->pins[id >> 4] &= ~(1u << (id & 15));
    f->pin_writes++;
    f->previous = s->col;
    if (f->lit) {
      for (unsigned b = 0; b < 4; b++)
        f->masked[b] = f->plan[b];
      f->pwm_writes += 8; // CNTCLR and mask restore per bank
    }
  } else if (f->use_dma) {
    if (!d->armed || d->ready != 3 || start - d->last >= s->end - d->trigger)
      return abort_scan(f);
    pc = d->part[0];
    pd = d->part[1];
    d->armed = 0;
  }
  int uploading = f->dirty && !s->queued;
  unsigned old = s->active.hz;
  Result r = scan_complete(s, event, done, 0x80 | ((pc & 63) << 1) | (pd & 1));
  if (r == INVALID)
    return abort_scan(f);
  f->compare = s->due;
  if (event == DRIVE && f->use_dma) {
    d->trigger = s->due;
    d->ready = 0;
    d->armed = 1;
    ++d->generation;
    f->starts++;
  }
  if (r == FRAME) {
    if (uploading) {
      for (unsigned b = 0; b < 4; b++)
        f->lit |= f->plan[b] != 63;
      f->dirty = 0;
      ++f->commits;
    }
    if (s->active.hz != 2000 || old != 2000)
      f->sync.valid = 0;
    // Recompute the already reserved first slot, spreading trim over 17 slots.
    if (s->active.hz == 2000 &&
        (f->sync.valid || s->base != FRAME_TICKS / NCOLS || s->extra != FRAME_TICKS % NCOLS)) {
      uint32_t ticks = FRAME_TICKS + phase_trim(&f->sync, done);
      s->base = ticks / NCOLS;
      s->extra = s->carry = ticks % NCOLS;
      s->end = s->due + s->base;
    }
  }
  return r;
}
