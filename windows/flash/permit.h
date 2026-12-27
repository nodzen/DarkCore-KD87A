#pragma once
static int write_window, attempted, active_loader, field_sent;

// Exact read requests only; Native also queries the installed controller.
static int permit(const byte *b) {
  if (!b || b[0] != 1)
    return 0;
  if (!attempted && !active_loader && bridge_match(b, SERVICE_INFO))
    return 1;
#ifndef DC_PREFLIGHT_ONLY
  if (attempted && !active_loader &&
      ((write_window && !field_sent) || (!write_window && field_sent)) &&
      bridge_match(b, SERVICE_INFO))
    return 1;
#endif
  if (!active_loader && (b[1] == 1 || b[1] == 13 || b[1] == 21)) {
    for (unsigned i = 2; i < 64; i++)
      if (b[i])
        return 0;
    return 1;
  }
#ifdef DC_PREFLIGHT_ONLY
  return 0;
#else
  if (!write_window)
    return 0;
  if (!attempted && !active_loader && b[1] == 11) {
    for (unsigned i = 2; i < 64; i++)
      if (b[i])
        return 0;
    attempted = 1;
    return 1;
  }
  if (!attempted)
    return 0;
  if (active_loader)
    return b[1] == 12;
  if (b[1] == 22 && !field_sent && b[5] == 32) {
    field_sent = 1;
    return 1;
  }
  return 0;
#endif
}
