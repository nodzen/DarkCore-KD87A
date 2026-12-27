#include "usb.h"
#include "version.h"
static const uint8_t device[] = {18,   1, 0, 2,           0, 0, 0, 64, 0x09,
                                 0x12, 1, 0, USB_BCD_LOW, 1, 1, 2, 0,  1};
static const uint8_t keys[] = {
    5,    1, 9,    6, 0xa1, 1, 5,    7, 0x15, 0, 0x25, 1,    0x75, 1,   0x19, 0xe0, 0x29, 0xe7,
    0x95, 8, 0x81, 2, 0x95, 4, 0x81, 1, 0x19, 4, 0x29, 0x9f, 0x95, 156, 0x81, 2,    5,    8,
    0x19, 1, 0x29, 5, 0x95, 5, 0x91, 2, 0x95, 3, 0x91, 1,    0xc0};
static const uint8_t consumer[] = {
    5,    12,   9,    1,    0xa1, 1,    0x15, 0,    0x25, 1,    0x75, 1,    9,    0xe9, 9,
    0xea, 9,    0xe2, 9,    0xcd, 9,    0xb5, 9,    0xb6, 9,    0xb7, 0x95, 7,    0x81, 2,
    0x95, 1,    0x81, 1,    10,   0x8a, 1,    0x95, 1,    0x81, 2,    0x95, 2,    0x81, 1,
    10,   0x23, 2,    0x95, 1,    0x81, 2,    0x95, 4,    0x81, 1,    10,   0x83, 1,    0x95,
    1,    0x81, 2,    0x95, 1,    0x81, 1,    10,   0x92, 1,    0x95, 1,    0x81, 2,    0x95,
    1,    0x81, 1,    10,   0x94, 1,    0x95, 1,    0x81, 2,    0x95, 3,    0x81, 1,    0xc0};
static const uint8_t control[] = {6, 0x44, 0xff, 9, 1, 0xa1, 1, 0x15, 0, 0x26, 255, 0,   0x75,
                                  8, 0x95, 32,   9, 2, 0x81, 2, 9,    3, 0x91, 2,   0xc0};
#define HID_DESC(x) 9, 0x21, 0x11, 1, 0, 1, 0x22, sizeof(x), 0
#define EP(a, n) 7, 5, a, 3, n, 0, 1
static const uint8_t config[] = {9,
                                 2,
                                 91,
                                 0,
                                 3,
                                 1,
                                 0,
                                 0x80,
                                 50,
                                 9,
                                 4,
                                 0,
                                 0,
                                 1,
                                 3,
                                 1,
                                 1,
                                 0,
                                 HID_DESC(keys),
                                 EP(0x81, 32),
                                 9,
                                 4,
                                 1,
                                 0,
                                 1,
                                 3,
                                 0,
                                 0,
                                 0,
                                 HID_DESC(consumer),
                                 EP(0x82, 8),
                                 9,
                                 4,
                                 2,
                                 0,
                                 2,
                                 3,
                                 0,
                                 0,
                                 0,
                                 HID_DESC(control),
                                 EP(0x83, 32),
                                 EP(4, 32)};
_Static_assert(sizeof config == 91, "configuration size");
#include "../service/service.h"
// Keep interface 2 and 64-byte reports including Report ID 1 for the
// existing local updater. No keyboard scanning occurs in this mode.
static const uint8_t service_device[] = {18, 1,    0,    2,           0, 0, 0, 64, 0x16,
                                         4,  0x45, 0xc3, USB_BCD_LOW, 1, 1, 2, 0,  1};
static const uint8_t service_report[] = {6,    0x1b, 0xff, 9,   0x91, 0xa1, 1,    0x85, 1,
                                         0x15, 0,    0x26, 255, 0,    0x75, 8,    0x95, 63,
                                         9,    2,    0x81, 2,   9,    3,    0x91, 2,    0xc0};
static unsigned word(const uint8_t *p) { return p[0] | (p[1] << 8); }
static int copy(uint8_t *out, const uint8_t *src, unsigned n, unsigned limit) {
  if (n > limit)
    n = limit;
  for (unsigned i = 0; i < n; i++)
    out[i] = src[i];
  return n;
}
int setup(Usb *u, Hid *h, const uint8_t *p, unsigned n, uint8_t *out) {
  if (n < 8 || h->suspended)
    return -1;
  unsigned typ = p[0], req = p[1], v = word(p + 2), idx = word(p + 4), len = word(p + 6);
  if (n != 8 + ((typ & 128) ? 0 : len))
    return -1;
  if (typ == 0x80 && req == 6 && (v >> 8) == 3) {
    static const uint8_t languages[] = {4, 3, 9, 4};
    if (v == 0x300 && !idx)
      return copy(out, languages, sizeof languages, len);
    if ((idx && idx != 0x409) || (v != 0x301 && v != 0x302))
      return -1;
    // USB string descriptors are UTF-16LE without a terminating NUL.
    static const char product[] = "Dark Project KD87A";
    unsigned size = v == 0x301 ? 2 * sizeof("Dark Project") : 2 * sizeof product;
    if (len > size)
      len = size;
    if (len)
      out[0] = size;
    if (len > 1)
      out[1] = 3;
    for (unsigned i = 2; i < len; ++i)
      out[i] = i & 1 ? 0 : product[i / 2 - 1];
    return len;
  }
  if (typ == 0x80 && req == 6 && !idx) {
    if (service_mode && v == 256)
      return copy(out, service_device, sizeof service_device, len);
    if (service_mode && v == 512) {
      int count = copy(out, config, sizeof config, len);
      if (count > 75)
        out[75] = sizeof service_report;
      if (count > 81)
        out[81] = 64;
      if (count > 88)
        out[88] = 64;
      return count;
    }
    if (v == 256)
      return copy(out, device, sizeof device, len);
    if (v == 512)
      return copy(out, config, sizeof config, len);
  }
  if (typ == 0x81 && req == 6 && idx < 3) {
    if (service_mode && idx == 2) {
      if (v == 0x2200)
        return copy(out, service_report, sizeof service_report, len);
      if (v == 0x2100) {
        int count = copy(out, config + 68, 9, len);
        if (count > 7)
          out[7] = sizeof service_report;
        return count;
      }
    }
    if (v == 0x2100)
      return copy(out, config + 18 + 25 * idx, 9, len);
    if (v == 0x2200) {
      if (!idx)
        return copy(out, keys, sizeof keys, len);
      if (idx == 1)
        return copy(out, consumer, sizeof consumer, len);
      return copy(out, control, sizeof control, len);
    }
  }
  if (!typ && req == 5 && !len && !idx && v < 128 && !h->configured) {
    u->address = v;
    return 0;
  }
  if (!typ && req == 9 && !len && !idx && v <= 1 && u->address) {
    hid_bus(h, BUS_RESET);
    u->idle = 0;
    if (v)
      hid_bus(h, CONFIGURE);
    return 0;
  }
  if (typ == 128 && req == 8 && !v && !idx && len == 1) {
    out[0] = h->configured;
    return 1;
  }
  if (req == 0 && !v && len == 2 &&
      ((typ == 128 && !idx) || (h->configured && ((typ == 129 && idx < 3) ||
                                                  (typ == 130 && (idx == 129 || idx == 130 ||
                                                                  idx == 131 || idx == 4)))))) {
    out[0] = out[1] = 0;
    return 2;
  }
  if (!h->configured || idx >= 3)
    return -1;
  if (typ == 129 && req == 10 && !v && len == 1) {
    out[0] = 0;
    return 1;
  }
  if (typ == 1 && req == 11 && !v && !len)
    return 0;
  if (typ == 0xa1 && req == 3 && !idx && !v && len == 1) {
    out[0] = !h->boot;
    return 1;
  }
  if (typ == 0x21 && req == 11 && !idx && !len && hid_protocol(h, v))
    return 0;
  if (typ == 0xa1 && req == 2 && !v && len == 1) {
    out[0] = idx == 2 ? u->idle : h->ep[idx].idle;
    return 1;
  }
  if (typ == 0x21 && req == 10 && !len && !(v & 255)) {
    if (idx == 2)
      u->idle = v >> 8;
    else
      hid_idle(h, idx, v >> 8);
    return 0;
  }
  if (typ == 0x21 && req == 9 && !idx && v == 512 && len == 1 && hid_leds(h, p[8]))
    return 0;
  if (typ == 0xa1 && req == 1 && v == 512 && !idx && len == 1) {
    out[0] = h->leds;
    return 1;
  }
  if (typ == 0xa1 && req == 1 && v == 256 && idx < 2)
    return copy(out, h->ep[idx].current.data, idx ? 3 : h->boot ? 8 : 21, len);
  return -1;
}
