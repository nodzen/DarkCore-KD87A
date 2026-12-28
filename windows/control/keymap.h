#pragma once
// TKL silhouette. The scan column, not the keycap width, determines its colour.
static void cap(HDC dc, int x, int y, int width, const uint8_t *rgb, const wchar_t *legend) {
  RECT r = {x, y, x + width - 3, y + 19};
  COLORREF color = RGB(rgb[0], rgb[1], rgb[2]);
  box(dc, r, color, EDGE, 6);
  SetTextColor(dc, rgb[0] * 3 + rgb[1] * 6 + rgb[2] > 1320 ? CANVAS : INK);
  DrawTextW(dc, legend, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
}
static void keymap(HDC dc, const uint8_t rgb[NCOLS][3]) {
  HGDIOBJ old = SelectObject(dc, small);
  SetBkMode(dc, TRANSPARENT);
  const wchar_t *keys[6][17] = {{NULL, L"Esc", L"F1", L"F2", L"F3", L"F4", L"F5", L"F6", L"F7",
                                 L"F8", L"F9", L"F10", L"F11", L"F12", L"Pr", L"Sl", L"Ps"},
                                {L"~", L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9",
                                 L"0", L"-", L"=", L"←", L"Ins", L"Hm", L"Up"},
                                {L"Tab", L"Q", L"W", L"E", L"R", L"T", L"Y", L"U", L"I", L"O",
                                 L"P", L"[", L"]", L"\\", L"Del", L"End", L"Dn"},
                                {L"Caps", L"A", L"S", L"D", L"F", L"G", L"H", L"J", L"K", L"L",
                                 L";", L"'", NULL, L"Enter"},
                                {L"Shift", L"Z", L"X", L"C", L"V", L"B", L"N", L"M", L",", L".",
                                 L"/", NULL, L"Shift", NULL, NULL, L"↑"},
                                {L"Ctrl", L"Win", L"Alt", NULL, NULL, L"", NULL, NULL, NULL,
                                 L"Alt", L"Fn", L"☰", L"Ctrl", NULL, L"←", L"↓", L"→"}};
  const unsigned first[] = {0, 36, 54, 63, 81, 45}, last[] = {13, 13, 13, 13, 12, 12};
  for (unsigned row = 0; row < 6; row++) {
    int x = 0, y = row * 23 + (row ? 7 : 0);
    for (unsigned c = 0; c < NCOLS; c++) {
      if (!keys[row][c])
        continue;
      int w = 36;
      if (c >= 14)
        x = 554 + 36 * (c - 14);
      else if (!row) {
        if (c == 2)
          x += 36;
        if (c == 6 || c == 10)
          x += 18;
      } else if (row == 5)
        w = c == 5 ? 225 : 45;
      else if (!c)
        w = first[row];
      else if (c == last[row])
        w = 540 - x;
      cap(dc, x, y, w, rgb[c], keys[row][c]);
      x += w;
    }
  }
  SelectObject(dc, old);
}
