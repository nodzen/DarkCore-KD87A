// Verified update: preflight, stable port, one write session, checked receipt.
#include "replay.h"
#include "journal.h"
#include "receipt.h"
static struct snapshot initial;
static int confirmed, stop_session;
static HWND rehearse_btn, writebtn, progress_label, history, status;
#include "diagnostics.h"
static const char *phase = "probe";
static unsigned command, part;
static const char *direction;
static int io_failed;
static void begin_phase(const char *tag) {
  phase = tag;
  io_failed = 0;
  command = part = 0;
  direction = "none";
}
static void detail(const char *why) {
  char line[240];
  snprintf(line, sizeof line, "check_failed phase=%s cmd=%02X dir=%s part=%u reason=%s", phase,
           command, direction, part, why);
  event_line(line, 0, 1, 1);
  wchar_t text[280];
  swprintf(text, 280, T(Detail), phase, command, direction, part, why);
  note(text);
}
static int wire(int read, byte *msg) {
  if (!read) {
    command = msg[1];
    part = 0;
  } else
    part++;
  direction = read ? "IN" : "OUT";
  LARGE_INTEGER startTime, frequency, endTime;
  int timed = QueryPerformanceFrequency(&frequency) && QueryPerformanceCounter(&startTime);
  usb_result("unknown", 0, 0, 0);
  int ok = transfer(dev, read, msg);
  LONGLONG dt = timed && QueryPerformanceCounter(&endTime)
                    ? (endTime.QuadPart - startTime.QuadPart) * 1000000 / frequency.QuadPart
                    : -1;
  if (!active_loader || !ok) {
    char line[320];
    snprintf(line, sizeof line,
             "io phase=%s cmd=%02X dir=%s part=%u result=%s bytes=%lu win32=%lu "
             "elapsed_us=%lld limit_ms=%lu",
             phase, command, direction, part, usb_io.result, usb_io.count, usb_io.code,
             (long long)dt, usb_io.budget);
    event_line(line, used / 128, !ok, !ok);
  }
  if (!ok) {
    io_failed = 1;
    wchar_t line[260];
    swprintf(line, 260, T(IOError), phase, command, direction, part, usb_io.result,
             usb_io.count, usb_io.code, (long long)dt);
    note(line);
    return 0;
  }
  if (active_loader && receipt != INVALID_HANDLE_VALUE)
    capture_packet(read, msg);
  return 64;
}
static void delay(unsigned ms) { Sleep(ms); }
static wchar_t source_name[96];
static void describe_source(const struct snapshot *s) {
  if (s->family == FACTORY)
    wcscpy(source_name, L"DP V1.04.01");
  else
    version_label(source_name, 96, s->version, s->source_core);
}
static int same_check(struct snapshot *s) {
  memset(s, 0, sizeof *s);
  s->family = identify_version(wire, delay);
  if (s->family == FACTORY) {
    if (!profile) {
      note(T(StockAlready));
      return 0;
    }
    delay(DP_QUERY_GAP_MS);
    // DP supports the standard USB query and loader handoff, but no PDID request.
    return get_value(wire, s);
  }
  if (s->family != NATIVE) {
    note(T(Unknown));
    return 0;
  }
  byte q[64], a[64];
  bridge_request(q, SERVICE_INFO);
  delay(DP_QUERY_GAP_MS);
  if (wire(0, q) != 64 || wire(1, a) != 64)
    return 0;
  for (unsigned i = 0; i < 64; ++i) {
    if (i >= 8 && i <= 20)
      continue;
    if (a[i] != bridge_byte(i, SERVICE_INFO | 128))
      return 0;
  }
  uint32_t pdid;
  memcpy(&pdid, a + 8, 4);
  memcpy(&s->source_core, a + 12, 4);
  memcpy(s->version, a + 17, 4);
  if (pdid != TARGET_PDID || a[16] != 1 || !s->source_core || s->source_core == UINT32_MAX) {
    note(T(WrongChip));
    return 0;
  }
  if (!compatible(s->version)) {
    note(T(Unknown));
    return 0;
  }
  delay(DP_QUERY_GAP_MS);
  return get_value(wire, s);
}
static int probe_pair(void) {
  struct snapshot repeat;
  begin_phase("probe_1");
  int ok = same_check(&initial);
  if (!ok && !io_failed)
    detail("response_mismatch");
  if (ok) {
    disconnect();
    delay(250);
    begin_phase("probe_2");
    ok = connect_device(0, 0);
    if (!ok)
      detail("reopen_failed");
    else if (!same_check(&repeat)) {
      if (!io_failed)
        detail("response_mismatch");
      ok = 0;
    } else if (memcmp(initial.value, repeat.value, 32) || initial.family != repeat.family ||
               initial.source_core != repeat.source_core ||
               memcmp(initial.version, repeat.version, 4)) {
      detail("field_changed");
      ok = 0;
    }
  }
  return ok;
}
static int double_check(void) {
  if (!begin_journal(0)) {
    note(T(NoJournal));
    return 0;
  }
  note(auditpath);
  used = 0;
  int ok = probe_pair();
  // A timed-out read may leave stale input. Discard the whole pair, never
  // retry a malformed reply, changed field, failed open or update command.
  if (!ok && io_failed && usb_io.code == ERROR_TIMEOUT && !audit_fault && !write_window &&
      !attempted && !active_loader && !confirmed && direction[0] == 'I') {
    note(T(RetryCheck));
    disconnect();
    delay(400);
    if (connect_device(0, 0))
      ok = probe_pair();
    else
      detail("reopen_failed");
  }
  event_line(ok ? "probe_ok" : "probe_error", 0, !ok, 1);
  close_journal();
  if (audit_fault) {
    note(T(LogFailed));
    return 0;
  }
  if (ok) {
    describe_source(&initial);
    wchar_t route_text[220];
    swprintf(route_text, 220, T(Installed), source_name, names[profile]);
    note(route_text);
    note(T(Matched));
  }
  return ok;
}
static int history_dir(wchar_t *s) {
  DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", s, MAX_PATH);
  if (!n || n > MAX_PATH - 100)
    return 0;
  wcscat(s, DC_LOG_FOLDER L"\\");
  return 1;
}
static void list_logs(void) {
  wchar_t dir[MAX_PATH], querypath[MAX_PATH];
  if (!history_dir(dir))
    return;
  note(dir);
  wcscpy(querypath, dir);
  wcscat(querypath, L"*.log");
  WIN32_FIND_DATAW info;
  HANDLE h = FindFirstFileW(querypath, &info);
  unsigned n = 0;
  if (h == INVALID_HANDLE_VALUE) {
    note(T(EmptyLogs));
    return;
  }
  do {
    if (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
      continue;
    if (wcslen(info.cFileName) + wcslen(dir) >= MAX_PATH)
      continue;
    wcscpy(querypath, dir);
    wcscat(querypath, info.cFileName);
    HANDLE f =
        CreateFileW(querypath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
      continue;
    char header[300] = {0}, tail[512] = {0};
    DWORD size = GetFileSize(f, NULL), rd = 0;
    if (size == INVALID_FILE_SIZE || size < 16 || size > 1048576 ||
        !ReadFile(f, header, sizeof header - 1, &rd, NULL)) {
      CloseHandle(f);
      continue;
    }
    SetFilePointer(f, size >= sizeof tail ? size - sizeof tail + 1 : 0, NULL, FILE_BEGIN);
    BOOL ok = ReadFile(f, tail, sizeof tail - 1, &rd, NULL);
    CloseHandle(f);
    char *p = strstr(header, "profile=");
    if (!ok || !p || p[8] < '0' || p[8] >= '0' + PROFILE_COUNT)
      continue;
    int probe = strstr(tail, " probe_ok ") || strstr(tail, " probe_error ");
    int before = strstr(tail, " loader_not_entered ") != NULL;
    wchar_t entry[512], historical[96];
    char *hash = strstr(header, "sha256=");
    swprintf(historical, 96, L"%ls · %.12hs", p[8] == '1' ? L"DarkCore" : L"DP.bin",
             hash ? hash + 7 : "?");
    swprintf(entry, 512, L"%ls  |  %ls  |  %ls  |  %ls", info.cFileName, historical,
             probe    ? (strstr(tail, " probe_ok ") ? T(Passed) : T(Failed))
             : before ? T(BeforeBoot)
             : strstr(tail, " session_ok ") ? T(Complete)
                                            : T(Stopped),
             (probe || before) ? T(NoWrite)
                               : history_receipt(querypath, hash ? hash + 7 : NULL));
    note(entry);
    n++;
  } while (FindNextFileW(h, &info));
  FindClose(h);
  if (!n)
    note(T(NoSessions));
}
static void tick(unsigned n) {
  event_line("ack", n, 0, 0);
  if (!(n % 8) || n == 1 || n == BLOCKS)
    PostMessage(win, WM_APP + 1, n, 0);
}
static int save_before(const struct snapshot *s) {
  // Write separately from shareable diagnostics. No reload or import command.
  wchar_t dest[MAX_PATH];
  if (wcslen(auditpath) > MAX_PATH - 10)
    return 0;
  wcscpy(dest, auditpath);
  wcscat(dest, L".field");
  HANDLE f = CreateFileW(dest, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW,
                         FILE_ATTRIBUTE_NORMAL, NULL);
  if (f == INVALID_HANDLE_VALUE)
    return 0;
  DWORD size = 0;
  byte check[32];
  int ok = WriteFile(f, s->value, 32, &size, NULL) && size == 32 && FlushFileBuffers(f) &&
           SetFilePointer(f, 0, NULL, FILE_BEGIN) == 0 && ReadFile(f, check, 32, &size, NULL) &&
           size == 32 && !memcmp(check, s->value, 32);
  CloseHandle(f);
  event_line("field_checkpoint", 0, ok, 1);
  if (ok)
    begin_phase("prepare");
  return ok && !audit_fault;
}
static int transition(int boot) {
  disconnect();
  active_loader = 0;
  note(boot ? T(WaitLoader) : T(WaitReturn));
  Sleep(boot ? 1000 : 1500);
  for (int i = 0; i < 80; i++) {
    if (connect_device(boot, 0)) {
      active_loader = boot;
      begin_phase(boot ? "loader" : "returned");
      event_line(boot ? "loader_connected" : "application_connected", boot ? 0 : BLOCKS, 0, 1);
      note(boot ? T(Loader) : T(AppBack));
      return 1;
    }
    Sleep(250);
  }
  return 0;
}
static const wchar_t *failure(enum stage result, enum tx tx) {
  if (result == TX_ERROR) {
    switch (tx) {
    case WRITE_ERROR:
      return T(BlockSend);
    case READ_ERROR:
      return T(BlockRead);
    case REJECT1:
      return T(Reject1);
    case REJECT2:
      return T(Reject2);
    case UNKNOWN_REPLY:
      return T(Unexpected);
    case ECHO_MISMATCH:
      return T(Echo);
    case FINAL_ERROR:
      return T(FinalSend);
    case FINAL_READ_ERROR:
      return T(FinalRead);
    case FINAL_MISMATCH:
      return T(FinalEcho);
    default:
      return T(Transfer);
    }
  }
  switch (result) {
  case DEVICE_CHANGED:
    return T(DeviceChanged);
  case SAVE_ERROR:
    return T(Checkpoint);
  case PREP_ERROR:
    return T(Prep);
  case ENTRY_ERROR:
    return T(Entry);
  case NO_BOOT:
    return T(NoBoot);
  case NO_APP:
    return T(NoApp);
  case APP_ERROR:
    return T(Mismatch);
  case SAVE_BACK_ERROR:
    return T(FieldSend);
  case VERIFY_ERROR:
    return T(FieldRead);
  default:
    return T(UnknownResult);
  }
}
// The generic service name alone cannot identify the flashed image.
// Check before sending any device data, and again after reading it back.
static int target_matches(void) {
  byte q[64], a[64];
  uint32_t chip;
  bridge_request(q, SERVICE_INFO);
  return wire(0, q) == 64 && wire(1, a) == 64 && signature(a, &chip) && chip == TARGET_PDID;
}
static int installed_ok;
static void run_update(void) {
  if (!begin_journal(0)) {
    note(T(LogRequired));
    return;
  }
  if (!reserve_receipt()) {
    event_line("receipt_unavailable", 0, 1, 1);
    close_journal();
    note(T(NoReceipt));
    return;
  }
  note(auditpath);
  struct run r = {.link = {wire, tick, 0, {0}},
                  .delay = delay,
                  .save = save_before,
                  .transition = transition};
  r.expected_family = profile ? NATIVE : FACTORY;
  r.checked_probe = same_check;
  if (profile)
    r.verify_target = target_matches;
  begin_phase("recheck");
  enum stage result = update(&r, image, &initial);
  write_window = 0;
  if (!io_failed && (result == DEVICE_CHANGED || result == VERIFY_ERROR ||
                     result == PREP_ERROR || result == APP_ERROR))
    detail(field_changed ? "field_changed" : "response_mismatch");
  int pairs = finish_receipt();
  if (pairs)
    note(T(VerifiedReceipt));
  else if (attempted)
    note(T(BadReceipt));
  installed_ok = !profile && result == RUN_OK && pairs;
  if (result == RUN_OK) {
    event_line("transport_ok", r.link.done, 0, 1);
    note(T(EndSession));
  } else {
    event_line("session_error", r.link.done, result, 1);
    if (result == TX_ERROR)
      event_line("transport_error", r.link.done, r.transport, 1);
    note(failure(result, r.transport));
    note(attempted ? T(KeepPower) : T(BeforeEntry));
  }
  if (result == RUN_OK && profile == 1) {
    byte q[64], a[64];
    uint32_t id = 0;
    bridge_request(q, SERVICE_INFO);
    begin_phase("core");
    int valid = wire(0, q) == 64 && wire(1, a) == 64 && signature(a, &id);
    event_line(valid ? "native_core" : "native_unverified", r.link.done, id, 1);
    installed_ok = valid && id == TARGET_PDID && pairs;
    if (valid && id == TARGET_PDID)
      note(T(CoreConfirmed));
    else if (valid) {
      wchar_t text[160];
      swprintf(text, 160, T(OtherChip), (unsigned)id);
      note(text);
    } else
      note(T(Unconfirmed));
  }
  event_line(installed_ok ? "session_ok" : "unconfirmed", r.link.done, 0, 1);
  close_journal();
  if (audit_fault) {
    installed_ok = 0;
    note(T(IncompleteLog));
  }
}
