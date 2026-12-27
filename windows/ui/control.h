#pragma once
#include "ui.h"
#include "../control/panel.h"
#include "../control/palette.h"
#define EXTRA_HEIGHT 92
static void settings_layout(void) {
  ui_init();
  language_control(win, small, 850, 29);
  ui_button(MSG_Diagnostics, 386, 23, 136, 39, 9);
  ui_button(MSG_Read, 532, 23, 162, 39, 3);
  panel_create();
  const enum Message opts[] = {MSG_Zero, MSG_Two,      MSG_Four,      MSG_Six,
                               MSG_Off,  MSG_LastWins, MSG_FirstWins, MSG_Neutral};
  for (int i = 0; i < 5; ++i) {
    int y = i < 2 ? 140 + i * 44 : 307 + (i - 2) * 44;
    if (i < 2) {
      for (int j = 0; j < 5; j++) {
        const unsigned ix = (unsigned[]){0, 4, 1, 2, 3}[j];
        ui_button(ix == 4 ? MSG_One : opts[ix], 170 + j * 101, y, 94, 35,
                  ix == 4 ? 120 + i : 100 + i * 4 + ix);
      }
      continue;
    }
    for (int j = 0; j < 4; ++j)
      ui_button(opts[j + 4], 170 + j * 126, y, 118, 35, 100 + i * 4 + j);
  }
  palette_layout();
  ui_button(MSG_Apply, 22, EXTRA_HEIGHT + 474, 271, 44, 1);
  primary = ui_button(MSG_Save, 309, EXTRA_HEIGHT + 474, 385, 44, 2);
  status = ctl(L"STATIC", L"", 0, 24, EXTRA_HEIGHT + 534, 668, 57, 0);
}
static void refresh_choices(void) {
  palette_refresh();
  panel_refresh();
  for (int i = 0; i < 20; i++) {
    HWND c = GetDlgItem(win, 100 + i);
    EnableWindow(c, connected);
    InvalidateRect(c, NULL, FALSE);
  }
  InvalidateRect(win, NULL, FALSE);
}
static void control_paint(HWND w) {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(w, &ps);
  FillRect(dc, &ps.rcPaint, bg);
  wchar_t fw[100];
  swprintf(fw, 100, T(Firmware), detected[0] ? detected : T(Unavailable));
  ui_header(dc, L"Dark Project KD87A", fw);
  label(dc, 715, 25, 129, small, MUTED, L"Control " DC_TITLE);
  box(dc, (RECT){22, 84, 694, 235}, SURFACE, EDGE, 18);
  label(dc, 38, 96, 300, subtitle, INK, T(Debounce));
  wchar_t info[94];
  if (connected && !hz)
    swprintf(info, 94, T(Nominal), nominal_rate, (unsigned long)drops);
  else if (connected)
    swprintf(info, 94, T(Measured), (unsigned long)hz, (unsigned long)drops);
  else
    wcscpy(info, T(NoDevice));
  label(dc, 410, 96, 270, small, connected ? MINT : AMBER, info);
  box(dc, (RECT){22, 248, 694, 449}, SURFACE, EDGE, 18);
  label(dc, 38, 259, 154, subtitle, INK, L"Snap Tap");
  label(dc, 170, 259, 510, small, MUTED, T(SnapHint));
  const wchar_t *rows[] = {T(Press), T(Release), L"A  /  D", L"W  /  S", L"Q  /  E"};
  for (int i = 0; i < 5; i++)
    label(dc, 38, i < 2 ? 142 + i * 44 : 309 + (i - 2) * 44, 128, font, INK, rows[i]);
  palette_paint(dc);
  panel_paint(dc);
  EndPaint(w, &ps);
}
