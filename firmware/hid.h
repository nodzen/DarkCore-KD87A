#ifndef DC_NATIVE_HID_H
#define DC_NATIVE_HID_H
#include <stdint.h>

// HID endpoints, single owner. Zero-init = unconfigured, Report protocol.
enum { HID_KEYS, HID_MEDIA, HID_PORTS, HID_DEPTH = 16 };
typedef struct {
  uint8_t keys[21], media[3];
} Snapshot;
typedef struct {
  uint8_t data[21];
} Payload;
typedef struct {
  Payload payload;
  uint32_t token;
  uint8_t len;
} Transfer;
typedef struct {
  Transfer active;
  Payload current, queue[HID_DEPTH];
  uint32_t last_ack, started, dropped, overflows, stalls, stale, cancelled;
  uint8_t head, count, busy, stalled, idle;
} Endpoint;
typedef struct {
  Endpoint ep[HID_PORTS];
  Snapshot state;
  uint8_t configured, suspended, boot, leds;
} Hid;
typedef enum { BUS_RESET, CONFIGURE, SUSPEND, RESUME } BusEvent;

// Reset, suspend and protocol changes assume the USB driver cancels the IN transfer.
void hid_bus(Hid *h, BusEvent event);
int hid_protocol(Hid *h, unsigned protocol);
int hid_idle(Hid *h, unsigned port, unsigned units_4ms);
int hid_leds(Hid *h, unsigned value);
void hid_publish(Hid *h, const Snapshot *s);
void hid_release(Hid *h);
// Poll even when busy for stall accounting. 'now' in 24 MHz ticks.
// Save token by value. Bytes are immutable until completion or cancellation.
const Transfer *hid_begin(Hid *h, unsigned port, uint32_t now);
int hid_complete(Hid *h, unsigned port, uint32_t token, uint32_t now);
#endif
