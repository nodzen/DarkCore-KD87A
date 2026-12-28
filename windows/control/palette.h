#pragma once
#include <commdlg.h>
static COLORREF picked, custom[16];
static int level, selected_slot;
static const COLORREF swatch[] = {RGB(255, 255, 255), RGB(255, 30, 22),  RGB(255, 117, 20),
                                  RGB(255, 215, 45),  RGB(35, 230, 92),  RGB(40, 215, 255),
                                  RGB(20, 78, 255),   RGB(154, 78, 255), RGB(255, 58, 161)};
static void palette_layout(void) {
  const enum Message names[] = {MSG_White, MSG_Red,  MSG_Orange, MSG_Yellow, MSG_Green,
                                MSG_Cyan,  MSG_Blue, MSG_Violet, MSG_Pink};
  for (int i = 0; i < 9; i++)
    ui_button(names[i], 38 + 41 * i, 505, 34, 34, 200 + i);
  ui_button(MSG_Custom, 411, 505, 90, 34, 209);
  ui_button(MSG_Off, 507, 505, 65, 34, 210);
  ui_button(MSG_Effects, 578, 505, 100, 34, 215);
  const wchar_t *pct[] = {L"25%", L"50%", L"75%", L"100%"};
  for (int i = 0; i < 4; i++)
    text_button(pct[i], 354 + 82 * i, 464, 75, 30, 211 + i);
}
static void palette_refresh(void) {
  for (int i = 200; i <= 214; i++) {
    HWND c = GetDlgItem(win, i);
    EnableWindow(c, connected);
    InvalidateRect(c, NULL, FALSE);
  }
}
static void palette_paint(HDC dc) {
  box(dc, (RECT){22, 458, 694, 550}, SURFACE, EDGE, 18);
  label(dc, 38, 463, 110, subtitle, INK, T(Lighting));
  wchar_t str[40];
  if (selected_slot)
    swprintf(str, 40, T(SlotLevel), selected_slot, level);
  else if (level)
    swprintf(str, 40, L"#%02X%02X%02X  ·  %d%%", GetRValue(picked), GetGValue(picked),
             GetBValue(picked), level);
  else
    wcscpy(str, T(LightOff));
  box(dc, (RECT){151, 470, 169, 488}, level ? picked : CANVAS, EDGE, 8);
  label(dc, 176, 463, 167, small, MUTED, str);
}
static void palette_draw(DRAWITEMSTRUCT *d) {
  int id = (int)d->CtlID;
  int on = id < 209 ? !selected_slot && level && picked == swatch[id - 200]
                    : level == (id - 210) * 25;
  RECT r = d->rcItem;
  HDC dc = d->hDC;
  FillRect(dc, &r, sheet);
  int disabled = d->itemState & ODS_DISABLED;
  COLORREF fill = disabled ? EDGE : id < 209 ? swatch[id - 200] : on ? MINT : RGB(38, 47, 63);
  if (d->itemState & ODS_SELECTED)
    InflateRect(&r, -2, -2);
  if (on && !disabled) {
    box(dc, r, CANVAS, MINT, 12);
    InflateRect(&r, -3, -3);
  }
  box(dc, r, fill, fill, 10);
  if (id >= 209) {
    wchar_t text[40];
    GetWindowTextW(d->hwndItem, text, 40);
    SetTextColor(dc, disabled ? DIM : on ? CANVAS : INK);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ f = SelectObject(dc, small);
    DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    SelectObject(dc, f);
  }
  if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT))
    DrawFocusRect(dc, &r);
}
static void palette_select(int id) {
  if (!connected)
    return;
  if (id == 209) {
    CHOOSECOLORW c = {.lStructSize = sizeof c,
                      .hwndOwner = win,
                      .rgbResult = picked,
                      .lpCustColors = custom,
                      .Flags = CC_RGBINIT | CC_FULLOPEN};
    if (!ChooseColorW(&c))
      return;
    picked = c.rgbResult;
  } else if (id < 209)
    picked = swatch[id - 200];
  if (id <= 210)
    selected_slot = 0;
  if (id >= 210)
    level = (id - 210) * 25;
  else if (!level)
    level = 50;
  palette_refresh();
  InvalidateRect(win, NULL, FALSE);
  SetWindowTextW(status, T(SaveColor));
}
