#pragma once
#define DC_LOG_FOLDER L"\\DarkCoreFlash-" DC_TITLE
// Local per-attempt diagnostics, not a resume point. Keep the file if the
// process dies. Sync metadata before any USB operation and at stage changes;
// write each ACK without forcing a blocking disk flush in the transfer loop.
static HANDLE journal = INVALID_HANDLE_VALUE;
static wchar_t auditpath[MAX_PATH];
static int audit_fault;
static void event_line(const char *stage, unsigned count, unsigned status, int sync) {
  if (journal == INVALID_HANDLE_VALUE || audit_fault)
    return;
  char line[448];
  DWORD written = 0;
  int n = snprintf(line, sizeof line, "%llu %s acknowledged=%u status=%u\r\n",
                   (unsigned long long)GetTickCount64(), stage, count, status);
  if (n <= 0 || n >= (int)sizeof line || !WriteFile(journal, line, (DWORD)n, &written, NULL) ||
      written != (DWORD)n || (sync && !FlushFileBuffers(journal)))
    audit_fault = 1;
}
static void close_journal(void) {
  if (journal == INVALID_HANDLE_VALUE)
    return;
  if (!FlushFileBuffers(journal))
    audit_fault = 1;
  CloseHandle(journal);
  journal = INVALID_HANDLE_VALUE;
}
static int begin_journal(int recovery) {
  wchar_t folder[MAX_PATH];
  DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", folder, MAX_PATH);
  if (n == 0 || n > MAX_PATH - 100)
    return 0;
  wcscat(folder, DC_LOG_FOLDER);
  if (!CreateDirectoryW(folder, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    return 0;
  SYSTEMTIME s;
  GetSystemTime(&s);
  if (swprintf(auditpath, MAX_PATH, L"%ls\\%04u%02u%02u-%02u%02u%02u-%03u-%lu.log", folder,
               s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, s.wMilliseconds,
               GetCurrentProcessId()) < 0)
    return 0;
  journal = CreateFileW(auditpath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL, NULL);
  if (journal == INVALID_HANDLE_VALUE)
    return 0;
  char route[4096];
  audit_fault = 0;
  int m = WideCharToMultiByte(CP_UTF8, 0, port, -1, route, sizeof route, NULL, NULL);
  char header[4608];
  DWORD wrote = 0;
  int l = m ? snprintf(header, sizeof header,
                       "DarkCore Flash " DC_RELEASE "; UTC in filename; ticks=ms; "
                       "acknowledgements != flash verification\r\nprofile=%d "
                       "sha256=%s recovery=%d port=%s\r\n",
                       profile, checks[profile], recovery, route)
            : 0;
  if (l <= 0 || l >= (int)sizeof header ||
      !WriteFile(journal, header, (DWORD)l, &wrote, NULL) || wrote != (DWORD)l)
    audit_fault = 1;
  event_line("ready", 0, 0, 1);
  if (audit_fault) {
    close_journal();
    return 0;
  }
  return 1;
}
