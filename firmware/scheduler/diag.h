#pragma once
#include <stdint.h>
enum { DN_HEALTH = 5, DN_TIMING, DN_FIRST };
// Values are timer ticks (24 per us), counters modulo 2^32, little-endian.
// No keyboard contents, identity or persistent state are exposed.
typedef struct {
  uint32_t core, keyboard_drops, media_drops, gaps, releases;
} Health;
typedef struct {
  uint32_t settle, timeout, late, fifo;
  uint16_t min_settle, min_late;
} Timing;
typedef struct {
  uint32_t serial;
  uint16_t period, start, setup, min_settle, min_late;
  uint8_t reason, column, occupancy, age, pending, reserved;
} Incident;
_Static_assert(sizeof(Health) == 20 && sizeof(Timing) == 20 && sizeof(Incident) == 20,
               "Diagnostic payload size");
// DN_STATS bytes 6..12 only. Independent of the settings payload.
enum { RECOVERY_TAG = 0x92 };
extern volatile uint32_t compensated;
extern uint8_t usb_retries, usb_resets;
void diagnostic(unsigned op, uint8_t *p);
