#ifndef DC_NATIVE_USB_H
#define DC_NATIVE_USB_H
#include "../hid.h"
typedef struct {
  uint8_t address, idle;
} Usb;
// Synchronous control transfer including status. -1 = STALL.
int setup(Usb *u, Hid *h, const uint8_t *p, unsigned n, uint8_t *reply);
#endif
