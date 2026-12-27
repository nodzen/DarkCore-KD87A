#pragma once
#include "ui.h"
static int selected_option(unsigned id) {
  (void)id;
  return 0;
}
static void flash_layout(void) {
  ui_init();
  language_control(win, small, 555, 26);
  profiles = child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 38, 124, 380, 140, 10);
  SendMessageW(profiles, CB_ADDSTRING, 0, (LPARAM)T(ReturnOption));
  SendMessageW(profiles, CB_ADDSTRING, 0, (LPARAM)USB_MODEL L"   /   USB");
  profile = 1;
  SendMessageW(profiles, CB_SETCURSEL, profile, 0);
  browse = ui_button(MSG_Browse, 444, 118, 236, 34, 12);
  description = child(L"STATIC", L"", 0, 38, 158, 652, 45, 0);
  verify = ui_button(MSG_Check, 22, 222, 218, 44, 11);
  writebtn = ui_button(MSG_Install, 252, 222, 268, 44, 13);
  rehearse_btn = ui_button(MSG_Offline, 532, 222, 166, 44, 15);
  status = child(L"STATIC", L"", 0, 24, 280, 675, 44, 0);
  bar = child(PROGRESS_CLASS, L"", 0, 24, 328, 556, 9, 0);
  SendMessage(bar, PBM_SETRANGE32, 0, BLOCKS);
  SendMessage(bar, PBM_SETBARCOLOR, 0, MINT);
  SendMessage(bar, PBM_SETBKCOLOR, 0, EDGE);
  progress_label = child(L"STATIC", L"0 / 1366", SS_RIGHT, 586, 320, 110, 24, 0);
  history = ui_button(MSG_History, 566, 364, 118, 30, 16);
  logbox = child(L"EDIT", L"", WS_VSCROLL | ES_READONLY | ES_MULTILINE | ES_AUTOVSCROLL, 38,
                 405, 644, 117, 0);
  SendMessage(logbox, EM_SETLIMITTEXT, 500000, 0);
  SendMessage(logbox, WM_SETFONT, (WPARAM)small, 0);
  if (!local_test())
    note(profile ? T(MissingBin) : T(NeedDP));
  details();
  note(T(ReadOnlyHint));

  note(T(ServiceHint));
  note(T(LabOnly));
  SetTimer(win, 1, 1000, NULL);
}
static void flash_paint(HWND w) {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(w, &ps);
  FillRect(dc, &ps.rcPaint, bg);
  ui_header(dc, L"DarkCore Flash", L"Dark Project KD87A    /    USB");
  label(dc, 385, 24, 162, small, AMBER, DC_TITLE);
  box(dc, (RECT){22, 84, 698, 206}, SURFACE, EDGE, 20);
  label(dc, 38, 88, 454, subtitle, INK, T(Destination));
  label(dc, 448, 88, 230, small, MUTED, T(FullImage));
  box(dc, (RECT){22, 354, 698, 538}, SURFACE, EDGE, 20);
  label(dc, 38, 363, 350, subtitle, INK, T(Log));
  EndPaint(w, &ps);
}
