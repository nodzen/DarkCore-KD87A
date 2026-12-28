#pragma once
static int meter_error(void) {
  live = 0;
  KillTimer(win, 91);
  disconnect();
  connected = 0;
  EnableWindow(GetDlgItem(win, 1), FALSE);
  EnableWindow(GetDlgItem(win, 2), FALSE);
  latency = (Latency){0};
  refresh_choices();
  SetWindowTextW(status, T(MeterFailed));
  return 0;
}
static int stop_meter(void) {
  live = 0;
  KillTimer(win, 91);
  // Read the last completed token, even when Stop beats the next timer tick.
  if (!connected || !exchange(DN_LATENCY, NULL))
    return meter_error();
  if (sample.count || !latency.count)
    latency = sample;
  if (!connected || !exchange(DN_STOP, NULL))
    return meter_error();
  refresh_choices();
  return 1;
}
static void update_meter(void) {
  if (!connected || !exchange(DN_LATENCY, NULL)) {
    meter_error();
    return;
  }
  latency = sample;
  meter_value();
  RECT area = {716, 401, 989, 658};
  InvalidateRect(win, &area, FALSE);
}
static int game_command(unsigned id) {
  if (id != 120 && id != 121 && id != 130 && id != 131 && id != 132 && id != 140)
    return 0;
  if (!connected)
    return 1;
  if (id == 140) {
    if (live)
      stop_meter();
    else {
      if (!exchange(DN_STOP, NULL) || !SetTimer(win, 91, 200, NULL)) {
        meter_error();
        return 1;
      }
      latency = (Latency){0};
      live = 1;
      update_meter();
      refresh_choices();
    }
    return 1;
  }
  if (id <= 121)
    choice[id - 120] = 4;
  else if (id <= 131)
    rate_choice = id - 129;
  else
    quick = !quick;
  if (rate_choice == SCAN_2K)
    selected_slot = 0;
  SetWindowTextW(status, T(Pending));
  refresh_choices();
  return 1;
}
