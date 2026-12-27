#pragma once
#include "../../firmware/scheduler/diag.h"
// Read-only snapshot. Never modify the local editor or send APPLY/SAVE.
static Health health;
static Timing timing;
static Incident first;
static unsigned slowdown;
static wchar_t recovery[160];
static const wchar_t *reason(unsigned why) {
  switch (why) {
  case 0:
    return T(None);
  case 1:
    return T(Settle);
  case 2:
    return T(TimerExpired);
  case 4:
    return T(ScanQueue);
  case 8:
    return T(LateColumn);
  default:
    return T(Unknown);
  }
}
static void margin(wchar_t *s, unsigned ticks) {
  if (ticks == 65535)
    wcscpy(s, T(NoData));
  else
    swprintf(s, 24, T(Margin), ticks / 24, (ticks % 24 * 100 + 12) / 24);
}
static void describe(wchar_t *s, size_t n) {
  wchar_t settle[24], deadline[24], details[200];
  margin(settle, timing.min_settle);
  margin(deadline, timing.min_late);
  if (first.reason)
    swprintf(details, 200, T(FirstFault), reason(first.reason), first.serial, first.column + 1,
             first.occupancy, first.period, first.start, first.setup);
  else
    wcscpy(details, T(NoFault));
  swprintf(s, n, T(HealthReport), health.core, nominal_rate, reason(slowdown), settle, deadline,
           timing.settle, timing.timeout, timing.late, timing.fifo, health.keyboard_drops,
           health.media_drops, health.gaps, health.releases, details);
  if (wcslen(s) + wcslen(recovery) < n)
    wcscat(s, recovery);
}
