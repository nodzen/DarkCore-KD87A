#pragma once
// Shared Win32 surface: system coordinates are virtualized for high-DPI
// displays. All interactive items remain standard tab-focusable Win32 controls.
#define CANVAS RGB(15, 19, 27)
#define SURFACE RGB(26, 32, 44)
#define EDGE RGB(49, 60, 77)
#define INK RGB(239, 244, 252)
#define MUTED RGB(164, 180, 201)
#define MINT RGB(109, 235, 195)
#define DIM RGB(120, 137, 157)
#define AMBER RGB(255, 192, 112)
static HFONT heading, subtitle, small;
static HBRUSH bg, sheet;
static HWND primary;
static int choice[5] = {-1, -1, -1, -1, -1};
static HFONT face(int px, int weight) {
  return CreateFontW(-px, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                     L"Segoe UI");
}
static void ui_init(void) {
  font = face(16, 400);
  heading = face(26, 650);
  subtitle = face(17, 600);
  small = face(14, 500);
  bg = CreateSolidBrush(CANVAS);
  sheet = CreateSolidBrush(SURFACE);
}
static void ui_release(void) {
  DeleteObject(heading);
  DeleteObject(subtitle);
  DeleteObject(small);
  DeleteObject(bg);
  DeleteObject(sheet);
}
static void box(HDC dc, RECT r, COLORREF fill, COLORREF edge, int radius) {
  HGDIOBJ p = SelectObject(dc, GetStockObject(DC_PEN)),
          b = SelectObject(dc, GetStockObject(DC_BRUSH));
  SetDCPenColor(dc, edge);
  SetDCBrushColor(dc, fill);
  RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
  SelectObject(dc, p);
  SelectObject(dc, b);
}
static void label(HDC dc, int x, int y, int width, HFONT f, COLORREF color, const wchar_t *s) {
  RECT r = {x, y, x + width, y + 32};
  HGDIOBJ old = SelectObject(dc, f);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  DrawTextW(dc, s, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
  SelectObject(dc, old);
}
static void ui_header(HDC dc, const wchar_t *title, const wchar_t *tag) {
  RECT r = {22, 21, 70, 69};
  box(dc, r, MINT, MINT, 14);
  for (int i = 0; i < 3; i++) {
    int h = i == 1 ? 13 : 8;
    RECT q = {33 + i * 10, 45 - h, 39 + i * 10, 45 + h};
    box(dc, q, CANVAS, CANVAS, 4);
  }
  label(dc, 84, 12, 400, heading, INK, title);
  label(dc, 85, 40, 420, small, MUTED, tag);
}
static HWND text_button(const wchar_t *text, int x, int y, int width, int height, int id) {
  HWND c =
      CreateWindowExW(0, L"BUTTON", text, WS_TABSTOP | WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, x,
                      y, width, height, win, (HMENU)(INT_PTR)id, NULL, NULL);
  SendMessageW(c, WM_SETFONT, (WPARAM)font, 0);
  return c;
}
static HWND ui_button(enum Message message, int x, int y, int width, int height, int id) {
  HWND button = text_button(catalog[message][english], x, y, width, height, id);
  if (button && translated_count < sizeof translated / sizeof translated[0]) {
    translated[translated_count].button = button;
    translated[translated_count++].message = message;
  }
  return button;
}
static int selected_option(unsigned id);
static void draw_button(DRAWITEMSTRUCT *d) {
  wchar_t text[128];
  GetWindowTextW(d->hwndItem, text, 128);
  int n = (int)d->CtlID - 100;
  int selected = n >= 0 && n < 20 && choice[n / 4] == n % 4;
  selected |= selected_option(d->CtlID);
  int main = d->hwndItem == primary, off = d->itemState & ODS_DISABLED;
  COLORREF fill = off        ? RGB(37, 44, 56)
                  : main     ? MINT
                  : selected ? RGB(30, 73, 70)
                             : RGB(38, 47, 63);
  COLORREF fg = off ? DIM : main ? CANVAS : selected ? MINT : INK;
  if (!off && (d->itemState & ODS_SELECTED))
    fill = main ? RGB(82, 197, 166) : EDGE;
  RECT r = d->rcItem;
  FillRect(d->hDC, &r, (n >= 0 && n < 20) ? sheet : bg);
  box(d->hDC, r, fill, !off && selected ? MINT : fill, 12);
  SetBkMode(d->hDC, TRANSPARENT);
  SetTextColor(d->hDC, fg);
  HGDIOBJ old = SelectObject(d->hDC, main ? subtitle : font);
  DrawTextW(d->hDC, text, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
  SelectObject(d->hDC, old);
  if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT)) {
    InflateRect(&r, -4, -4);
    DrawFocusRect(d->hDC, &r);
  }
}
static LRESULT colors(HDC dc, HWND ctl, HWND log, HWND desc) {
  int panel = ctl == log || ctl == desc;
  SetBkColor(dc, panel ? SURFACE : CANVAS);
  SetTextColor(dc, ctl == desc ? INK : MUTED);
  return (LRESULT)(panel ? sheet : bg);
}
