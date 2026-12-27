#pragma once
#include <stdint.h>
enum { DN_LATENCY = 8, DN_STOP };
// DN_LATENCY byte 26.
enum { METER_RELEASE = 1, METER_ARMED, METER_FILTER, METER_ACK, METER_BOOT };
// All time fields in 48 MHz HCLK cycles; only aggregate timing leaves the
// board.
typedef struct {
  uint32_t count, last, sum, ready, rejected;
} Latency;
_Static_assert(sizeof(Latency) == 20, "Timing: payload");
