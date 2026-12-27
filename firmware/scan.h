#ifndef NATIVE_SCAN_H
#define NATIVE_SCAN_H
#include <stdint.h>
// Virtual HAL, 24 MHz absolute timestamps, all deltas < 2^31 ticks.
// The caller owns GPIO: call complete AFTER the operation, never at IRQ entry.
enum { NCOLS = 17, FRAME_TICKS = 12000 };
typedef enum { BLANK, DRIVE, SAMPLE, FAULT } Phase;
// One writer (scanner). The transport delivers validated requests to this
// owner; never mutate this struct from a USB ISR.
typedef struct {
  uint16_t hz;
  uint8_t rgb[3], seq;
} Profile;
typedef struct {
  Profile active, pending;
  uint16_t base;
  uint8_t extra, queued;
  uint32_t due, end, scans, missed;
  uint16_t blank_ticks, settle_ticks;
  uint8_t col, carry, raw[NCOLS];
  Phase phase;
} Scan;
typedef enum { NEXT, FRAME, INVALID } Result;
void scan_init(Scan *s, uint32_t now, uint16_t blank, uint16_t settle);
int scan_request(Scan *s, Profile p);
Phase scan_event(const Scan *s, uint32_t now, Phase timer);
Result scan_complete(Scan *s, Phase op, uint32_t done, uint8_t bits);
#endif
