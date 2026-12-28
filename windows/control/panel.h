#pragma once
// The right-hand panel edits the pending profile; telemetry never changes it.
static int rate_choice, quick, live;
static Latency latency;
static const unsigned delays[] = {0, 2, 4, 6, 1}; // keep original control IDs
static int delay_choice(unsigned ms) { return ms == 1 ? 4 : ms / 2; }
static int selected_option(unsigned id) {
  if (id >= 400 && id <= 403)
    return id == 400 + source_slot;
  switch (id) {
  case 120:
  case 121:
    return choice[id - 120] == 4;
  case 130:
  case 131:
    return rate_choice == (int)id - 129;
  case 132:
    return quick;
  case 140:
    return live;
  default:
    return 0;
  }
}
static HWND meter_field;
static void meter_value(void);
static void panel_create(void) {
  meter_field = ctl(L"STATIC", T(EmptyTime), SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX, 737, 441,
                    230, 34, 141);
  SendMessageW(meter_field, WM_SETFONT, (WPARAM)heading, TRUE);
  ui_button(MSG_OneK, 737, 139, 111, 36, 130);
  ui_button(MSG_TwoK, 857, 139, 111, 36, 131);
  ui_button(MSG_FastWASD, 737, 304, 231, 38, 132);
  ui_button(MSG_StartMeter, 737, 554, 231, 44, 140);
}
static void panel_refresh(void) {
  meter_value();
  const int ids[] = {120, 121, 130, 131, 132, 140};
  for (unsigned i = 0; i < sizeof ids / sizeof ids[0]; ++i) {
    HWND h = GetDlgItem(win, ids[i]);
    EnableWindow(h, connected);
    InvalidateRect(h, NULL, FALSE);
  }
  SetWindowTextW(GetDlgItem(win, 140), live ? T(StopMeter) : T(StartMeter));
}
static void timing_text(wchar_t *s, unsigned cycles) {
  unsigned us = (cycles + 24) / 48;
  swprintf(s, 32, T(Time), us / 1000, us % 1000);
}
static void meter_value(void) {
  wchar_t out[32];
  wcscpy(out, T(EmptyTime));
  if (latency.count)
    timing_text(out, latency.last);
  SetWindowTextW(meter_field, out);
}
static const wchar_t *meter_prompt(void) {
  if (!live)
    return latency.count ? T(Last) : T(MeterHint);
  switch (meter_phase) {
  case METER_RELEASE:
    return T(ReleaseAll);
  case METER_FILTER:
    return T(Filtering);
  case METER_ACK:
    return T(WaitingACK);
  case METER_BOOT:
    return T(NeedNKRO);
  default:
    return T(TapKey);
  }
}
static void panel_paint(HDC dc) {
  wchar_t s[96];
  box(dc, (RECT){716, 84, 989, 235}, SURFACE, EDGE, 18);
  label(dc, 737, 96, 230, subtitle, INK, T(ScanTitle));
  if (connected)
    swprintf(s, 96, T(Active), nominal_rate);
  else
    wcscpy(s, T(Waiting));
  label(dc, 737, 184, 241, small,
        connected && nominal_rate == 1000 * current.rate ? MINT : AMBER, s);
  box(dc, (RECT){716, 248, 989, 389}, SURFACE, EDGE, 18);
  label(dc, 737, 259, 238, subtitle, INK, T(Movement));
  label(dc, 737, 346, 233, small, MUTED, quick ? T(FastHint) : T(NormalHint));
  box(dc, (RECT){716, 401, 989, 658}, SURFACE, EDGE, 18);
  label(dc, 737, 408, 235, subtitle, INK, T(MeterTitle));
  if (latency.count) {
    wchar_t value[32];
    timing_text(value, latency.sum / latency.count);
    swprintf(s, 96, T(Average), value);
    label(dc, 737, 472, 234, small, INK, s);
    timing_text(value, latency.ready);
    swprintf(s, 96, T(ToReport), value);
    label(dc, 737, 493, 234, small, MUTED, s);
  } else {
    label(dc, 737, 472, 234, small, INK, T(OneKey));
    label(dc, 737, 493, 234, small, MUTED, T(NoCombos));
  }
  label(dc, 737, 517, 236, small, live ? MINT : MUTED, meter_prompt());
  swprintf(s, 96, T(SampleCount), (unsigned)latency.count, (unsigned)latency.rejected);
  label(dc, 737, 599, 237, small, MUTED, s);
  label(dc, 737, 620, 237, small, MUTED, T(MeterScope));
}
