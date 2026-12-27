#include "hid.h"

static int online(const Hid *h) { return h->configured && !h->suspended; }

// Canonical state always stays NKRO, even when Boot can only show rollover.
static Payload encode(const Hid *h, unsigned port) {
  Payload p = {0};
  if (port == HID_MEDIA) {
    for (unsigned i = 0; i < 3; ++i)
      p.data[i] = h->state.media[i];
  } else if (!h->boot) {
    for (unsigned i = 0; i < 21; ++i)
      p.data[i] = h->state.keys[i];
  } else {
    p.data[0] = h->state.keys[0];
    unsigned n = 2;
    for (unsigned i = 1; i <= 20; ++i) {
      unsigned bits = h->state.keys[i];
      for (unsigned b = 0; bits; ++b, bits >>= 1) {
        if (!(bits & 1))
          continue;
        if (n == 8) {
          for (unsigned j = 2; j < 8; ++j)
            p.data[j] = 1;
          return p;
        }
        p.data[n++] = (i - 1) * 8 + b;
      }
    }
  }
  return p;
}

static void discard(Endpoint *e) {
  e->dropped += e->count;
  e->count = 0;
}

static void enqueue(Hid *h, unsigned port, int force) {
  if (!online(h))
    return;
  Endpoint *e = &h->ep[port];
  // NKRO uses the canonical bytes directly. Avoid creating a temporary
  // payload and copying it twice before it reaches the endpoint FIFO.
  if (port == HID_KEYS && !h->boot) {
    const uint8_t *keys = h->state.keys;
    unsigned i = 0;
    if (!force) {
      while (i < sizeof h->state.keys && keys[i] == e->current.data[i])
        ++i;
      if (i == sizeof h->state.keys)
        return;
    }
    if (e->count == HID_DEPTH) {
      ++e->overflows;
      discard(e);
    }
    Payload *queued = &e->queue[(e->head + e->count) % HID_DEPTH];
    for (unsigned j = 0; j < sizeof h->state.keys; ++j)
      queued->data[j] = e->current.data[j] = keys[j];
    ++e->count;
    return;
  }
  Payload next = encode(h, port);
  if (!force) {
    unsigned changed = 0;
    for (unsigned i = 0; i < sizeof next.data; ++i)
      if (next.data[i] != e->current.data[i]) {
        changed = 1;
        break;
      }
    if (!changed)
      return;
  }
  if (e->count == HID_DEPTH) {
    ++e->overflows;
    discard(e); // Keep the active transfer; resync directly to latest state.
  }
  e->current = next;
  e->queue[(e->head + e->count) % HID_DEPTH] = next;
  ++e->count;
}

void hid_publish(Hid *h, const Snapshot *s) {
  // USB reset, resume and protocol transitions force their own snapshots.
  // An unchanged consumer bitmap needs neither encoding nor enqueueing.
  unsigned media_changed = 0;
  for (unsigned i = 0; i < sizeof s->media; ++i)
    media_changed |= h->state.media[i] ^ s->media[i];
  h->state = *s;
  enqueue(h, HID_KEYS, 0);
  if (media_changed)
    enqueue(h, HID_MEDIA, 0);
}

void hid_release(Hid *h) {
  h->state = (Snapshot){0};
  for (unsigned i = 0; i < HID_PORTS; ++i) {
    discard(&h->ep[i]);
    enqueue(h, i, 1);
  }
}

static void restart(Hid *h, unsigned port) {
  Endpoint *e = &h->ep[port];
  discard(e);
  e->cancelled += e->busy;
  e->busy = 0;
  enqueue(h, port, 1);
}

void hid_bus(Hid *h, BusEvent event) {
  switch (event) {
  case BUS_RESET:
    h->configured = h->suspended = h->boot = h->leds = 0;
    for (unsigned i = 0; i < HID_PORTS; ++i)
      h->ep[i].idle = 0;
    break;
  case CONFIGURE:
    if (h->configured)
      return;
    h->configured = 1;
    break;
  case SUSPEND:
    if (!online(h))
      return;
    h->suspended = 1;
    break;
  case RESUME:
    if (!h->suspended)
      return;
    h->suspended = 0;
    break;
  default:
    return;
  }
  for (unsigned i = 0; i < HID_PORTS; ++i)
    restart(h, i);
}

int hid_protocol(Hid *h, unsigned protocol) {
  if (!online(h) || protocol > 1)
    return 0;
  if (h->boot != !protocol) {
    h->boot = !protocol;
    restart(h, HID_KEYS);
  }
  return 1;
}

int hid_idle(Hid *h, unsigned port, unsigned units_4ms) {
  if (!online(h) || port >= HID_PORTS || units_4ms > 255)
    return 0;
  h->ep[port].idle = units_4ms;
  return 1;
}

int hid_leds(Hid *h, unsigned value) {
  if (!online(h) || value > 31)
    return 0;
  h->leds = value;
  return 1;
}

const Transfer *hid_begin(Hid *h, unsigned port, uint32_t now) {
  if (port >= HID_PORTS || !online(h))
    return 0;
  Endpoint *e = &h->ep[port];
  if (e->busy) {
    if (!e->stalled && now - e->started >= 64u * 24000) {
      e->stalled = 1;
      ++e->stalls;
    }
    return 0;
  }
  if (e->count) {
    e->active.payload = e->queue[e->head];
    e->head = (e->head + 1) % HID_DEPTH;
    --e->count;
  } else {
    if (!e->idle || now - e->last_ack < e->idle * 96000u)
      return 0;
    e->active.payload = e->current;
  }
  e->started = now;
  e->busy = 1;
  e->stalled = 0;
  ++e->active.token;
  e->active.len = port == HID_MEDIA ? 3 : h->boot ? 8 : 21;
  return &e->active;
}

int hid_complete(Hid *h, unsigned port, uint32_t token, uint32_t now) {
  if (port >= HID_PORTS)
    return 0;
  Endpoint *e = &h->ep[port];
  if (!e->busy || e->active.token != token) {
    ++e->stale;
    return 0;
  }
  e->busy = 0;
  e->last_ack = now;
  return 1;
}
