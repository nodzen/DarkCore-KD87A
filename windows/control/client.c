#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <hidsdi.h>
#include <setupapi.h>
#include <stdio.h>
#include "../../firmware/device/wire.h"
#include "../../firmware/rgb/effects.h"
#include "../identity.h"
#include "../ui/language.h"
static wchar_t detected[64];
static int recognized, wrong_build;
static uint8_t bound_identity[12];
static int bound;
#include "../../firmware/device/latency.h"
#define MODEL_TEXT DC_TITLE
static unsigned meter_phase;
static Latency sample;
#define HZ_LIMIT 2300
static int locked, nominal_rate;
static unsigned reasons;
#include "monitor.h"

static uint32_t frames, drops, hz;

static Settings current;
static unsigned connected;
static uint32_t generation;
static uint8_t seq, scan;
#ifndef TEST_CLIENT
static HANDLE dev = INVALID_HANDLE_VALUE;
static void disconnect(void) {
  if (dev != INVALID_HANDLE_VALUE)
    CloseHandle(dev);
  dev = INVALID_HANDLE_VALUE;
}
static int match(HANDLE h) {
  HIDD_ATTRIBUTES a = {.Size = sizeof a};
  PHIDP_PREPARSED_DATA p;
  HIDP_CAPS c;
  if (!HidD_GetAttributes(h, &a) || a.VendorID != 0x1209 || a.ProductID != 1 ||
      !HidD_GetPreparsedData(h, &p))
    return 0;
  int ok = HidP_GetCaps(p, &c) == HIDP_STATUS_SUCCESS;
  HidD_FreePreparsedData(p);
  return ok && c.UsagePage == 0xff44 && c.Usage == 1 && c.InputReportByteLength == 33 &&
         c.OutputReportByteLength == 33;
}
static int connect_board(void) {
  disconnect();
  GUID id;
  HidD_GetHidGuid(&id);
  HDEVINFO list = SetupDiGetClassDevsW(&id, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
  if (list == INVALID_HANDLE_VALUE)
    return 0;
  unsigned found = 0;
  int complete = 0;
  for (DWORD i = 0;; i++) {
    SP_DEVICE_INTERFACE_DATA iface = {.cbSize = sizeof iface};
    if (!SetupDiEnumDeviceInterfaces(list, NULL, &id, i, &iface)) {
      complete = GetLastError() == ERROR_NO_MORE_ITEMS;
      break;
    }
    DWORD bytes = 0;
    SetupDiGetDeviceInterfaceDetailW(list, &iface, NULL, 0, &bytes, NULL);
    if (bytes < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) || bytes > 65536)
      break;
    PSP_DEVICE_INTERFACE_DETAIL_DATA_W d = malloc(bytes);
    if (!d)
      break;
    d->cbSize = sizeof *d;
    SP_DEVINFO_DATA info = {.cbSize = sizeof info};
    if (!SetupDiGetDeviceInterfaceDetailW(list, &iface, d, bytes, NULL, &info)) {
      free(d);
      break;
    }
    CharUpperBuffW(d->DevicePath, (DWORD)wcslen(d->DevicePath));
    if (wcsstr(d->DevicePath, L"VID_1209&PID_0001&MI_02")) {
      HANDLE h = CreateFileW(d->DevicePath, GENERIC_READ | GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                             FILE_FLAG_OVERLAPPED, NULL);
      if (h == INVALID_HANDLE_VALUE) {
        free(d);
        break;
      }
      if (match(h) && ++found == 1)
        dev = h;
      else
        CloseHandle(h);
    }
    free(d);
  }
  SetupDiDestroyDeviceInfoList(list);
  if (!complete || found != 1) {
    disconnect();
    return 0;
  }
  if (!HidD_FlushQueue(dev)) {
    disconnect();
    return 0;
  }
  return 1;
}
static int transfer(int read, uint8_t *frame) {
  OVERLAPPED ov = {.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL)};
  if (!ov.hEvent)
    return 0;
  DWORD n = 0;
  BOOL ok = read ? ReadFile(dev, frame, 33, &n, &ov) : WriteFile(dev, frame, 33, &n, &ov);
  if (!ok && GetLastError() == ERROR_IO_PENDING) {
    DWORD result = WaitForSingleObject(ov.hEvent, 500);
    if (result != WAIT_OBJECT_0)
      CancelIoEx(dev, &ov);
    ok = GetOverlappedResult(dev, &ov, &n, TRUE) && result == WAIT_OBJECT_0;
  }
  CloseHandle(ov.hEvent);
  return ok && n == 33;
}
#else
static int test_open;
static void disconnect(void) { test_open = 0; }
static int connect_board(void) { return test_open = 1; }
static int transfer(int read, uint8_t *frame);
#endif
static const wchar_t *problem;
static int request(unsigned op, const void *payload, unsigned size, uint8_t reply[32]) {
  if (op != DN_INFO && !recognized)
    return 0;
  uint8_t frame[33] = {0, 'D', 'N', DN_VERSION, op, ++seq, 0};
  uint8_t *p = frame + 1;
  if (size > 25)
    return 0;
  if (size)
    memcpy(p + 6, payload, size);
  p[31] = dn_crc(p);
  problem = T(SendFailed);
  if (!transfer(0, frame))
    return 0;
  problem = T(NoReply);
  if (!transfer(1, frame))
    return 0;
  problem = T(BadReply);
  if (frame[0] || memcmp(p, "DN", 2) || p[2] != DN_VERSION || p[3] != (op | 128) ||
      p[4] != seq || p[27] != 'D' || p[28] != 'C' || p[29] != 1 || p[31] != dn_crc(p))
    return 0;
  if (p[5]) {
    if (op == DN_SAVE && p[5] == 1)
      problem = T(SaveFailed);
    if (op == DN_SAVE && p[5] == 2)
      problem = T(ReadbackFailed);
    return 0;
  }
  memcpy(reply, p, 32);
  problem = NULL;
  return 1;
}
static int exchange(unsigned op, const Settings *s) {
  uint8_t p[32];
  if (!request(op, s, op == DN_APPLY ? sizeof *s : 0, p))
    return 0;
  problem = T(BadReply);
  if (op == DN_INFO) {
    uint32_t chip, code;
    memcpy(&code, p + 10, 4);
    memcpy(&chip, p + 14, 4);
    for (unsigned i = 18; i < 27; i++)
      if (p[i])
        return 0;
    if (chip != TARGET_PDID || !code || code == UINT32_MAX)
      return 0;
    version_label(detected, 64, p + 6, code);
    wrong_build = 0;
    // Accept new releases speaking this protocol. Never transfer pending
    // edits across an identity change on an already opened HID connection.
    if (bound && memcmp(bound_identity, p + 6, sizeof bound_identity)) {
      problem = T(DeviceChanged);
      return 0;
    }
    if (!compatible(p + 6)) {
      wrong_build = 1;
      problem = T(WrongBuild);
      return 0;
    }
    memcpy(bound_identity, p + 6, sizeof bound_identity);
    bound = 1;
    recognized = 1;
    problem = NULL;
    return 1;
  }
  if (op == DN_LATENCY || op == DN_STOP) {
    Latency s1;
    memcpy(&s1, p + 6, sizeof s1);
    if (s1.count > 1024 || s1.last >= 2400000 || s1.ready > s1.last || s1.sum < s1.last ||
        s1.sum > s1.count * 2400000u || (!s1.count && s1.last))
      return 0;
    if (p[26] > METER_BOOT)
      return 0;
    meter_phase = p[26];
    sample = s1;
    problem = NULL;
    return 1;
  }
  if (op >= DN_HEALTH && op <= DN_FIRST) {
    if (op == DN_HEALTH)
      memcpy(&health, p + 6, sizeof health);
    if (op == DN_TIMING)
      memcpy(&timing, p + 6, sizeof timing);
    if (op == DN_FIRST)
      memcpy(&first, p + 6, sizeof first);
    slowdown = p[26];
    problem = NULL;
    return 1;
  }
  if (op == DN_STATS) {
    if (p[21] != 0 && p[21] != 1 && p[21] != 5 && p[21] != 7 && p[21] != 3)
      return 0;
    if (p[6] == RECOVERY_TAG) {
      uint32_t waits;
      memcpy(&waits, p + 9, sizeof waits);
      swprintf(recovery, 160, T(Recovery), waits, p[7], p[8]);
    } else {
      recovery[0] = 0;
    }
    reasons = p[22];
    nominal_rate = (p[21] & 4) ? 2000 : (p[21] & 1) ? 1000 : 500;
    memcpy(&frames, p + 13, 4);
    memcpy(&drops, p + 17, 4);
    locked = !!(p[21] & 2);
    scan = p[30];
    problem = NULL;
    return 1;
  }
  Settings result;
  memcpy(&result, p + 6, sizeof result);
  for (unsigned i = 6 + sizeof result + 4; i < 27; i++)
    if (p[i])
      return 0;
  if (!valid_settings(&result) || (s && memcmp(&result, s, sizeof result)))
    return 0;
  current = result;
  scan = p[30];
  memcpy(&generation, p + 6 + sizeof result, 4);
  if (op == DN_SAVE && !generation)
    return 0;
  problem = NULL;
  return 1;
}
static int identify_board(void) {
  recognized = 0;
  bound = 0;
  wrong_build = 0;
  detected[0] = 0;
  if (!connect_board())
    return 0;
  if (exchange(DN_INFO, NULL))
    return 1;
  disconnect();
  return 0;
}
static HWND win, status;
static unsigned source_slot;
static HFONT font;
static HWND ctl(const wchar_t *cls, const wchar_t *name, DWORD style, int x, int y, int w,
                int h, int id) {
  HWND c = CreateWindowExW(0, cls, name, WS_VISIBLE | WS_CHILD | style, x, y, w, h, win,
                           (HMENU)(INT_PTR)id, NULL, NULL);
  SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
  return c;
}
#include "../ui/control.h"
static int read_monitor(void) {
  // Normal APPLY/SAVE reuse the handle from the last successful GET.
  // A stopped scanner may still answer diagnostics; never enable writes then.
  if (!connected && !identify_board())
    return 0;
  int ok = exchange(DN_STATS, NULL) && exchange(DN_HEALTH, NULL) && exchange(DN_TIMING, NULL) &&
           exchange(DN_FIRST, NULL);
  if (!connected || !ok)
    disconnect();
  if (connected && ok) {
    hz = 0; // diagnostics is a snapshot, not a rate measurement
    InvalidateRect(win, NULL, FALSE);
  }
  if (!ok) {
    connected = 0;
    EnableWindow(GetDlgItem(win, 1), FALSE);
    EnableWindow(GetDlgItem(win, 2), FALSE);
    refresh_choices();
    SetWindowTextW(status, T(NoAck));
  }
  return ok;
}
static int measure_rate(void) {
  hz = 0;
  LARGE_INTEGER start, end, freq;
  if (!exchange(DN_STATS, NULL) || !QueryPerformanceFrequency(&freq))
    return 0;
  for (unsigned attempt = 0; attempt < 3; ++attempt) {
    uint32_t baseline = frames;
    int mode = nominal_rate;
    if (!QueryPerformanceCounter(&start))
      return 0;
    Sleep(240);
    if (!exchange(DN_STATS, NULL) || !QueryPerformanceCounter(&end) ||
        end.QuadPart <= start.QuadPart)
      return 0;
    if (mode != nominal_rate)
      continue;
    hz = (uint32_t)((frames - baseline) * freq.QuadPart / (end.QuadPart - start.QuadPart));
    if (scan & 128 && hz && hz <= HZ_LIMIT)
      return 1;
    break;
  }
  problem = T(NoScans);
  return 0;
}
static void perform_action(unsigned id) {
  int ok = 0, saving = 0;
  problem = NULL;
  if (id == 3) {
    ok = identify_board() && exchange(DN_GET, NULL);
  } else if (connected && (id == 1 || id == 2)) {
    Settings desired = current;
    desired.rate = rate_choice;
    desired.quick_wasd = quick;
    desired.light = level ? LIGHT_STATIC + selected_slot : LIGHT_OFF;
    desired.solid[0] = GetRValue(picked);
    desired.solid[1] = GetGValue(picked);
    desired.solid[2] = GetBValue(picked);
    desired.brightness = level;
    for (unsigned i = 0; i < 5; i++) {
      LRESULT v = choice[i];
      if (i < 2) {
        if (v < 0 || v >= 5)
          return;
        if (!i)
          desired.down = delays[v];
        else
          desired.up = delays[v];
        continue;
      }
      if (v < 0 || v > 3)
        return;
      desired.socd[i - 2] = v;
    }
    recognized = 0;
    ok = exchange(DN_INFO, NULL) && exchange(DN_APPLY, &desired) && exchange(DN_GET, &desired);
    if (ok && id == 2) {
      saving = 1;
      recognized = 0;
      ok = exchange(DN_INFO, NULL) && exchange(DN_SAVE, &desired);
      uint32_t expected = generation;
      ok = ok && exchange(DN_GET, &desired) && expected == generation;
    }

  } else
    return;
  // Compare completed scans in the same mode. A downgrade inside the
  // measurement window needs a new baseline, not a blended 1.5 kHz number.
  if (ok)
    ok = measure_rate();
  connected = ok;
  EnableWindow(GetDlgItem(win, 1), ok);
  EnableWindow(GetDlgItem(win, 2), ok);
  if (!ok) {
    disconnect();
    if (problem || saving) {
      wchar_t msg[180];
      swprintf(msg, 180, L"%ls %ls", problem ? problem : T(Generation),
               saving ? T(SaveUnconfirmed) : T(ReadAgain));
      SetWindowTextW(status, msg);
      return;
    }
    SetWindowTextW(status, T(Disconnected));
    return;
  }
  picked = RGB(current.solid[0], current.solid[1], current.solid[2]);
  if (!picked && current.light == LIGHT_OFF)
    picked = RGB(255, 255, 255);
  level = current.light ? current.brightness : 0;
  selected_slot = current.light > LIGHT_STATIC ? current.light - 1 : 0;
  choice[0] = delay_choice(current.down);
  choice[1] = delay_choice(current.up);
  rate_choice = current.rate;
  quick = current.quick_wasd;
  for (int i = 0; i < 3; i++)
    choice[2 + i] = current.socd[i];
  wchar_t msg[175];
  swprintf(msg, 175, T(ProfileState),
           id == 1   ? T(TempApplied)
           : id == 2 ? T(Saved)
                     : T(Scanning),
           L"APROM", (unsigned long)generation);
  if (id == 3)
    swprintf(msg, 175, T(RateInfo), (unsigned long)hz, nominal_rate, (unsigned long)drops,
             locked ? T(Synced) : T(LocalClock), reasons & 1 ? T(Sensors) : L"",
             reasons & 2 ? T(Timer) : L"", reasons & 4 ? T(Queue) : L"");
  if (current.rate * 1000 != nominal_rate)
    swprintf(msg, 175, T(Fallback), id == 2 ? T(SavedPrefix) : L"", current.rate * 1000,
             nominal_rate);
  SetWindowTextW(status, msg);
}
#include "live.h"
static void action(unsigned id) {
  if (live && !stop_meter() && id != 3)
    return;
  latency = (Latency){0};
  perform_action(id);
  refresh_choices();
}
#include "studio.h"
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
  if (m == WM_COMMAND && LOWORD(a) == 215 && HIWORD(a) == BN_CLICKED) {
    if (!live || stop_meter())
      studio_open();
    return 0;
  }
  if (m == WM_COMMAND && LOWORD(a) == LANGUAGE_ID) {
    if (HIWORD(a) == CBN_SELCHANGE && switch_language()) {
      translate_buttons();
      refresh_choices();
      SetWindowTextW(status, connected     ? T(Changed)
                             : wrong_build ? T(WrongBuild)
                                           : T(Disconnected));
    }
    return 0;
  }
  if (m == WM_TIMER && a == 91) {
    if (live)
      update_meter();
    return 0;
  }
  if (m == WM_COMMAND && HIWORD(a) == BN_CLICKED && game_command(LOWORD(a)))
    return 0;
  if (m == WM_DESTROY && live)
    stop_meter();
  if (m == WM_COMMAND && HIWORD(a) == BN_CLICKED && LOWORD(a) == 9) {
    wchar_t report[1024];
    if (read_monitor())
      describe(report, 1024);
    else
      wcscpy(report, T(NoDiagnostics));
    MessageBoxW(w, report, T(DiagTitle), MB_OK | MB_ICONINFORMATION);
    return 0;
  }
  if (m == WM_ERASEBKGND)
    return 1;
  if (m == WM_PAINT) {
    control_paint(w);
    return 0;
  }
  if (m == WM_DRAWITEM && a >= 200 && a <= 214) {
    palette_draw((DRAWITEMSTRUCT *)b);
    return TRUE;
  }
  if (m == WM_COMMAND && HIWORD(a) == BN_CLICKED && LOWORD(a) >= 200 && LOWORD(a) <= 214) {
    palette_select(LOWORD(a));
    return 0;
  }
  if (m == WM_DRAWITEM) {
    draw_button((DRAWITEMSTRUCT *)b);
    return TRUE;
  }
  if (m == WM_CTLCOLORSTATIC && (HWND)b == meter_field) {
    SetTextColor((HDC)a, latency.count ? MINT : MUTED);
    SetBkColor((HDC)a, SURFACE);
    return (LRESULT)sheet;
  }
  if (m == WM_CTLCOLORSTATIC)
    return colors((HDC)a, (HWND)b, NULL, NULL);
  if (m == WM_COMMAND && HIWORD(a) == BN_CLICKED && LOWORD(a) >= 100 && LOWORD(a) < 120) {
    int n = LOWORD(a) - 100;
    if (connected && choice[n / 4] != n % 4) {
      choice[n / 4] = n % 4;
      refresh_choices();
      SetWindowTextW(status, T(Unsaved));
    }
    return 0;
  }
  if (m == WM_CREATE) {
    win = w;
    settings_layout();
    action(3);
    return 0;
  }
  if (m == WM_COMMAND && HIWORD(a) == BN_CLICKED) {
    action(LOWORD(a));
    return 0;
  }
  if (m == WM_DESTROY) {
    disconnect();
    ui_release();
    DeleteObject(font);
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(w, m, a, b);
}
static HWND create(HINSTANCE h) {
  WNDCLASSW c = {.lpfnWndProc = proc,
                 .hInstance = h,
                 .lpszClassName = L"DarkCoreControl",
                 .hCursor = LoadCursorW(NULL, IDC_ARROW),
                 .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1)};
  if (!RegisterClassW(&c))
    return NULL;
  DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  RECT r = {0, 0, 1011, 592 + EXTRA_HEIGHT};
  AdjustWindowRect(&r, style, FALSE);
  const wchar_t *title = L"DarkCore Control · " MODEL_TEXT;
  return CreateWindowW(c.lpszClassName, title, style, CW_USEDEFAULT, CW_USEDEFAULT,
                       r.right - r.left, r.bottom - r.top, NULL, NULL, h, NULL);
}
#ifndef TEST_CLIENT
int WINAPI WinMain(HINSTANCE h, HINSTANCE prev, LPSTR args, int show) {
  (void)prev;
  (void)args;
  init_language();
  HANDLE lock = CreateMutexW(NULL, FALSE, L"Local\\DarkCoreFlash_KD87A");
  if (lock && GetLastError() == ERROR_ALREADY_EXISTS) {
    MessageBoxW(NULL, T(OtherApp), L"DarkCore", MB_ICONINFORMATION);
    CloseHandle(lock);
    return 1;
  }
  if (!lock || !create(h))
    return 1;
  ShowWindow(win, show);
  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0)
    if (!IsDialogMessageW(studio ? studio : win, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  CloseHandle(lock);
  return 0;
}
#endif
