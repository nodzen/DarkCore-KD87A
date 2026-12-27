// Hidden windows only. No button launches a job; transport is read-only even
// if the controller under test is accidentally invoked. No USB calls needed.
#define DC_PREFLIGHT_ONLY 1
#include "guard.c"
#ifdef NDEBUG
#error Tests require assertions
#endif
#include <assert.h>
int main(void) {
  InitCommonControls();
  WNDCLASS c = {.lpfnWndProc = proc,
                .hInstance = GetModuleHandle(NULL),
                .lpszClassName = L"DCBenchControlsTest"};
  assert(RegisterClass(&c));
  HWND h = CreateWindow(c.lpszClassName, L"UI TEST", WS_OVERLAPPED, 0, 0, 772, 590, NULL, NULL,
                        c.hInstance, NULL);
  assert(profile == 1);
  assert(local_test());
  assert(simulate(image, NULL, 0, 0));
  assert(PROFILE_COUNT == 2);
  assert(h && h == win && writebtn && rehearse_btn && verify && history);
  assert(!IsWindowEnabled(writebtn));
  assert(GetDlgItem(h, 12) == browse && IsWindowEnabled(browse));
  for (int i = 0; i < PROFILE_COUNT; i++) {
    SendMessage(profiles, CB_SETCURSEL, i, 0);
    SendMessage(win, WM_COMMAND, MAKEWPARAM(10, CBN_SELCHANGE), (LPARAM)profiles);
    assert(profile == i && !verified && !allowed() && !IsWindowEnabled(writebtn));
    wchar_t hint[240];
    assert(GetWindowText(description, hint, 240) && wcsstr(hint, i ? names[1] : L"DP.bin"));
    checked_at = GetTickCount64();
    SendMessage(win, WM_APP + 2, 1, 0);
    assert(verified && IsWindowEnabled(writebtn) && allowed());
    assert(primary == writebtn);
    checked_at = GetTickCount64() - 65000;
    SendMessage(win, WM_TIMER, 1, 0);
    assert(GetWindowText(status, hint, 240) && wcsstr(hint, L"0:5"));
    checked_at = GetTickCount64() - 120001;
    assert(!allowed());
    SendMessage(win, WM_TIMER, 1, 0);
    assert(!verified && !IsWindowEnabled(writebtn));
    checked_at = GetTickCount64();
    SendMessage(win, WM_APP + 2, 1, 0);
    assert(allowed());
  }
  SendMessageW(language_picker, CB_SETCURSEL, 2, 0);
  SendMessageW(win, WM_COMMAND, MAKEWPARAM(LANGUAGE_ID, CBN_SELCHANGE),
               (LPARAM)language_picker);
  wchar_t caption[80];
  assert(english && GetWindowTextW(verify, caption, 80) && !wcscmp(caption, L"1. Check"));
  assert(allowed() && profile == 1 && SendMessage(profiles, CB_GETCURSEL, 0, 0) == profile);
  // Choosing another file cancels the previous approval even when the
  // new path cannot be opened.
  wcscpy(selected_path[1], L"Z:\\invalid#file\\missing.bin");
  reset_selection();
  assert(!verified && !allowed() && !target.sha[0] && !IsWindowEnabled(writebtn));
  selected_path[1][0] = 0;
  reset_selection();
  assert(target.sha[0] && !allowed());
  busy = 1;
  controls();
  assert(!IsWindowEnabled(browse));
  assert(!allowed() && !IsWindowEnabled(verify) && !IsWindowEnabled(profiles));
  attempted = 1;
  SendMessage(win, WM_APP + 2, 0, 0);
  assert(stop_session && !allowed() && !IsWindowEnabled(writebtn) && !IsWindowEnabled(verify));
  DestroyWindow(h);
  puts("PASS hidden Windows controls: all profiles, no initial write, confirmation gate, "
       "switch, expiry, busy, single-use stop. No device opened.");
}
