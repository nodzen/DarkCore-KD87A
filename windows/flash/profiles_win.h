#pragma once
#define USB_MODEL L"DarkCore"
#ifdef TEST_TRANSPORT
// Damage tests must never truncate the distributed BIN, even if run manually.
#define USB_BIN L"offline-fixture.bin"
#else
#define USB_BIN DC_BIN
#endif
enum { PROFILE_COUNT = 2 };
static wchar_t selected_path[PROFILE_COUNT][1024];
static int select_image(byte *out, unsigned index) {
  if (index >= PROFILE_COUNT)
    return 0;
  wchar_t full[1024];
  DWORD n = GetModuleFileNameW(NULL, full, 1024);
  if (!n || n >= 1000)
    return 0;
  wchar_t *name = wcsrchr(full, L'\\');
  if (!name)
    return 0;
  wcscpy(name + 1, index ? USB_BIN : L"DP.bin");
  const wchar_t *file = selected_path[index][0] ? selected_path[index] : full;
  HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (f == INVALID_HANDLE_VALUE)
    return 0;
  LARGE_INTEGER size;
  DWORD read = 0;
  int ok = GetFileSizeEx(f, &size) && size.QuadPart == IMAGE_BYTES &&
           ReadFile(f, out, IMAGE_BYTES, &read, NULL) && read == IMAGE_BYTES;
  CloseHandle(f);
  return ok;
}
