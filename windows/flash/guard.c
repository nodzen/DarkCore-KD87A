#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <bcrypt.h>
#include <hidsdi.h>
#include <setupapi.h>
#include <stdio.h>
#include <wchar.h>
#include "../identity.h"
#include "../ui/language.h"
#include "target.h"
#include "route.h"

#include <cfgmgr32.h>
#include <commctrl.h>
#include "transport.h"
#include "profiles_win.h"
#include "image.h"
#include "host.h"
#include "permit.h"
#include "diagnostics.h"
static ULONGLONG checked_at;
static unsigned query_timeout = 8000;
static HWND win, logbox, profiles, bar, verify;
static HFONT font;
static wchar_t names[PROFILE_COUNT][96] = {L"DP.bin V1.04.01", USB_MODEL};
static byte image[IMAGE_BYTES];
static int busy, profile, verified;
static wchar_t port[1024], path[1024];
static HANDLE dev = INVALID_HANDLE_VALUE;
static void note(const wchar_t *msg) { SendMessage(win, WM_APP, 0, (LPARAM)msg); }
static void disconnect(void) {
  if (dev != INVALID_HANDLE_VALUE)
    CloseHandle(dev);
  dev = INVALID_HANDLE_VALUE;
}
#ifdef TEST_TRANSPORT
static int transfer(HANDLE dev, int read, unsigned char *buf);
static int connect_device(int boot, int first);
#else
static int transfer(HANDLE dev, int read, unsigned char *buf) {
  // A slow final read or checkpoint may consume the last seconds of
  // approval. Expiry can cancel entry, never an ongoing loader transfer.
  if (!read && !attempted && buf[1] == 11 && GetTickCount64() - checked_at >= 120000) {
    note(T(CheckExpired));
    usb_result("expired", ERROR_TIMEOUT, 0, 0);
    return 0;
  }
  if (!read && !permit(buf)) {
    usb_result("blocked", ERROR_ACCESS_DENIED, 0, 0);
    return 0;
  }
  if (!read)
    query_timeout = !write_window && !attempted && !active_loader ? 1500
                    : active_loader ? (buf[3] == 0 && buf[4] == 0 ? 12000 : 8000)
                                    : 8000;
  OVERLAPPED ov = {0};
  ov.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
  if (!ov.hEvent) {
    usb_result("event_error", GetLastError(), 0, query_timeout);
    return 0;
  }
  DWORD n = 0;
  BOOL ok = read ? ReadFile(dev, buf, 64, &n, &ov) : WriteFile(dev, buf, 64, &n, &ov);
  DWORD err = ok ? 0 : GetLastError();
  if (err == ERROR_IO_PENDING) {
    DWORD waited = WaitForSingleObject(ov.hEvent, query_timeout);
    if (waited == WAIT_OBJECT_0) {
      ok = GetOverlappedResult(dev, &ov, &n, FALSE);
      err = ok ? 0 : GetLastError();
    } else {
      err = waited == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
      CancelIoEx(dev, &ov);
      GetOverlappedResult(dev, &ov, &n, TRUE);
      ok = FALSE;
    }
  }
  usb_result(ok ? (n == 64 ? "ok" : "short")
                : (err == ERROR_TIMEOUT ? "timeout" : "win32_error"),
             err, n, query_timeout);
  CloseHandle(ov.hEvent);
  return ok && n == 64;
}
#include "device.h"
#endif
static int local_test(void) {
  memset(&target, 0, sizeof target);
  if (profile)
    wcscpy(names[1], USB_MODEL);
  struct image_info candidate;
  if (!select_image(image, profile) || !inspect_image(image, profile, &candidate) ||
      !rehearse(image))
    return 0;
  target = candidate;
  if (profile) {
    wchar_t version[64];
    version_label(version, 64, target.version, target.core);
    swprintf(names[1], 96, L"DarkCore %ls", version);
  }
  wchar_t text[192];
  swprintf(text, 192, T(ImageInfo), names[profile], target.sha);
  note(text);
  return 1;
}
static int same_image(void) {
  return checked_sha[0] && checked_profile == profile && !strcmp(checked_sha, target.sha);
}
#include "update.h"
static DWORD WINAPI job(void *p) {
  int action = (int)(INT_PTR)p, pass = 0;
  if (!local_test()) {
    note(profile ? T(InvalidImage) : T(MissingDP));
    goto done;
  }
  // Never write a second valid file substituted after the read-only check.
  if (action == 1 && !same_image()) {
    note(T(ImageChanged));
    goto done;
  }
  if (!simulate(image, NULL, 0, 0)) {
    note(T(SimFailed));
    goto done;
  }
  if (action == 3) {
    note(T(SimPassed));
    PostMessage(win, WM_APP + 1, BLOCKS, 0);
    goto done;
  }
  if (action == 1 &&
      (!confirmed || stop_session || attempted || GetTickCount64() - checked_at >= 120000 ||
       !SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED))) {
    note(T(Expired));
    goto done;
  }
  if (!connect_device(0, new_binding(action, 0))) {
    note(T(EnterService));
    goto done;
  }
  if (action == 1) {
    write_window = 1;
    run_update();
    goto done;
  }
  if (!double_check()) {
    note(T(CheckFailed));
    goto done;
  }
  checked_at = GetTickCount64();
  checked_profile = profile;
  strcpy(checked_sha, target.sha);
  note(initial.family == FACTORY ? T(FactoryFound) : T(CheckOk));
  note(port);
  note(T(ReadOnly));
  pass = 1;
done:
  disconnect();
  write_window = 0;
  active_loader = 0;
  if (action == 1)
    SetThreadExecutionState(ES_CONTINUOUS);
  PostMessage(win, WM_APP + 2, pass, 0);
  return 0;
}
static HWND child(const wchar_t *cls, const wchar_t *s, DWORD style, int x, int y, int w, int h,
                  int id) {
  HWND t = CreateWindowEx(0, cls, s, WS_VISIBLE | WS_CHILD | style, x, y, w, h, win,
                          (HMENU)(INT_PTR)id, NULL, NULL);
  SendMessage(t, WM_SETFONT, (WPARAM)font, TRUE);
  return t;
}
static HWND description, browse;
static void details(void);
#include "../ui/flash.h"
static void details(void) {
  SetWindowTextW(writebtn, profile ? T(Install) : T(Restore));
  wchar_t hint[256];
  swprintf(hint, 256, T(NativeHint), names[1]);
  SetWindowTextW(description, profile ? hint : T(ReturnHint));
  if (!target.sha[0])
    SetWindowTextW(description, profile ? T(MissingBin) : T(NeedDP));
}
static void countdown(void) {
  ULONGLONG age = GetTickCount64() - checked_at;
  unsigned sec = age >= 120000 ? 0 : (unsigned)((120000 - age + 999) / 1000);
  wchar_t message[180];
  wchar_t route[120];
  swprintf(route, 120, T(Installed), source_name, names[profile]);
  swprintf(message, 180, T(Countdown), route, sec / 60, sec % 60);
  SetWindowText(status, message);
}
static int allowed(void) {
  return !busy && !stop_session && !attempted && verified &&
         GetTickCount64() - checked_at < 120000;
}
static void controls(void) {
  EnableWindow(language_picker, !busy);
  EnableWindow(browse, !busy && !stop_session);
  EnableWindow(verify, !busy && !stop_session);
  EnableWindow(rehearse_btn, !busy && !stop_session);
  EnableWindow(history, !busy);
  EnableWindow(profiles, !busy && !stop_session);
  primary = allowed() ? writebtn : verify;
  InvalidateRect(verify, NULL, TRUE);
  InvalidateRect(writebtn, NULL, TRUE);
  EnableWindow(writebtn, allowed());
  wchar_t info[256];
  if (stop_session && installed_ok) {
    SetWindowTextW(status, profile ? T(Success) : T(Returned));
    return;
  }
  if (busy)
    wcscpy(info, T(Busy));
  else if (stop_session)
    wcscpy(info, T(FlashFailed));
  else if (verified) {
    countdown();
    return;
  } else
    wcscpy(info, T(Ready));
  SetWindowText(status, info);
}
static void reset_selection(void) {
  verified = 0;
  checked_sha[0] = 0;
  SetWindowText(progress_label, L"0 / 1366");
  SendMessage(bar, PBM_SETPOS, 0, 0);
  if (selected_path[profile][0])
    note(selected_path[profile]);
  if (!local_test())
    note(profile ? T(MissingBin) : T(NeedDP));
  details();
  controls();
}
static void choose_file(void) {
  wchar_t file[1024] = {0};
  OPENFILENAMEW dialog = {.lStructSize = sizeof dialog,
                          .hwndOwner = win,
                          .lpstrFile = file,
                          .nMaxFile = 1024,
                          .lpstrFilter = L"BIN (*.bin)\0*.bin\0",
                          .Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR};
  if (!GetOpenFileNameW(&dialog))
    return;
  wcscpy(selected_path[profile], file);
  reset_selection();
}
static void start(int action) {
  if (busy || stop_session || (action == 1 && !allowed()))
    return;
  confirmed = action == 1;
  SetWindowText(progress_label, L"0 / 1366");
  busy = 1;
  verified = 0;
  controls();
  SendMessage(bar, PBM_SETPOS, 0, 0);
  HANDLE th = CreateThread(NULL, 0, job, (void *)(INT_PTR)action, 0, NULL);
  if (th)
    CloseHandle(th);
  else {
    busy = 0;
    note(T(StartFailed));
    controls();
  }
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
  switch (m) {
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT:
    flash_paint(w);
    return 0;
  case WM_DRAWITEM:
    draw_button((DRAWITEMSTRUCT *)b);
    return TRUE;
  case WM_CTLCOLORSTATIC:
  case WM_CTLCOLOREDIT:
    return colors((HDC)a, (HWND)b, logbox, description);
  case WM_CREATE: {
    win = w;
    flash_layout();
    controls();
    return 0;
  }
  case WM_APP:
    SendMessage(logbox, EM_SETSEL, -1, -1);
    SendMessage(logbox, EM_REPLACESEL, FALSE, b);
    SendMessage(logbox, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
    return 0;
  case WM_TIMER:
    if (!busy && verified && GetTickCount64() - checked_at >= 120000) {
      verified = 0;
      controls();
      note(T(CheckExpired));
    } else if (!busy && verified)
      countdown();
    return 0;
  case WM_APP + 1: {
    wchar_t count[40];
    swprintf(count, 40, L"%u / 1366", (unsigned)a);
    SetWindowText(progress_label, count);
  }
    SendMessage(bar, PBM_SETPOS, a, 0);
    return 0;
  case WM_APP + 2:
    busy = 0;
    verified = (int)a;
    confirmed = 0;
    stop_session = attempted;
    details();
    controls();
    return 0;
  case WM_COMMAND:
    if (busy)
      return 0;
    if (LOWORD(a) == LANGUAGE_ID && HIWORD(a) == CBN_SELCHANGE) {
      if (switch_language()) {
        translate_buttons();
        SendMessage(profiles, CB_DELETESTRING, 0, 0);
        SendMessage(profiles, CB_INSERTSTRING, 0, (LPARAM)T(ReturnOption));
        SendMessage(profiles, CB_SETCURSEL, profile, 0);
        details();
        controls();
        if (!stop_session)
          note(T(ServiceHint));
        InvalidateRect(win, NULL, TRUE);
      }
      return 0;
    }
    if (stop_session && LOWORD(a) != 16)
      return 0;
    if (LOWORD(a) == 12 && HIWORD(a) == BN_CLICKED) {
      choose_file();
      return 0;
    }
    if (LOWORD(a) == 10 && HIWORD(a) == CBN_SELCHANGE) {
      int k = (int)SendMessage(profiles, CB_GETCURSEL, 0, 0);
      if (k < 0 || k >= PROFILE_COUNT)
        return 0;
      profile = k;
      reset_selection();
    }
    if (LOWORD(a) == 11 && HIWORD(a) == BN_CLICKED)
      start(0);
    if (HIWORD(a) == BN_CLICKED) {
      if (LOWORD(a) == 15)
        start(3);
      if (LOWORD(a) == 16)
        list_logs();
      if (LOWORD(a) == 13 && allowed()) {
        int before = profile;
        wchar_t msg[1600];
        if (swprintf(msg, 1600, T(Confirm), source_name, names[profile], port) < 0)
          return 0;
        if (MessageBox(w, msg, T(ConfirmTitle), MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) ==
                IDYES &&
            before == profile && allowed())
          start(1);
      }
    }
    return 0;
  case WM_QUERYENDSESSION:
    return !busy;
  case WM_CLOSE:
    if (!busy)
      DestroyWindow(w);
    return 0;
  case WM_DESTROY:
    ui_release();
    DeleteObject(font);
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProc(w, m, a, b);
}
int WINAPI WinMain(HINSTANCE h, HINSTANCE prev, LPSTR arg, int show) {
  (void)prev;
  (void)arg;
  init_language();
  HANDLE mutex = CreateMutex(NULL, FALSE, L"Local\\DarkCoreFlash_KD87A");
  if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) {
    MessageBoxW(NULL, T(OtherApp), L"DarkCore", MB_ICONINFORMATION);
    return 1;
  }
  InitCommonControls();
  WNDCLASS c = {.lpfnWndProc = proc,
                .hInstance = h,
                .lpszClassName = L"DarkCoreFlash",
                .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1),
                .hCursor = LoadCursor(NULL, IDC_ARROW)};
  if (!RegisterClass(&c))
    return 1;
  const wchar_t *title = T(FlashTitle);
  RECT bounds = {0, 0, 720, 558};
  AdjustWindowRect(&bounds, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
  if (!CreateWindow(c.lpszClassName, title, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                    CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left,
                    bounds.bottom - bounds.top, NULL, NULL, h, NULL))
    return 1;
  ShowWindow(win, show);
  MSG msg;
  while (GetMessage(&msg, NULL, 0, 0) > 0) {
    if (IsDialogMessage(win, &msg))
      continue;
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  CloseHandle(mutex);
  return 0;
}
