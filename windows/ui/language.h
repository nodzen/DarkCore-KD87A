#pragma once
#include "messages.h"
#include "version.h"
#define T(key) catalog[MSG_##key][english]
#define LANGUAGE_ID 301
#define LANGUAGE_PATH L"Software\\DarkCore\\KD87A"
static HWND language_picker;
static int english;
static DWORD language_mode;
static int language_for(DWORD mode, LANGID id) {
  if (mode == 1 || mode == 2)
    return mode == 2;
  return PRIMARYLANGID(id) != LANG_RUSSIAN;
}
static inline void init_language(void) {
  DWORD n = sizeof language_mode;
  if (RegGetValueW(HKEY_CURRENT_USER, LANGUAGE_PATH, L"Language", RRF_RT_REG_DWORD, NULL,
                   &language_mode, &n) != ERROR_SUCCESS ||
      language_mode > 2)
    language_mode = 0;
  english = language_for(language_mode, GetUserDefaultUILanguage());
}
static void language_control(HWND window, HFONT type, int x, int y) {
  language_picker =
      CreateWindowW(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_CHILD | WS_VISIBLE, x,
                    y, 134, 145, window, (HMENU)(INT_PTR)LANGUAGE_ID, NULL, NULL);
  SendMessageW(language_picker, WM_SETFONT, (WPARAM)type, FALSE);
  const wchar_t *items[] = {L"Auto · Windows", L"Русский", L"English"};
  for (unsigned i = 0; i < 3; i++)
    SendMessageW(language_picker, CB_ADDSTRING, 0, (LPARAM)items[i]);
  SendMessageW(language_picker, CB_SETCURSEL, language_mode, 0);
}
static int switch_language(void) {
  LRESULT mode = SendMessageW(language_picker, CB_GETCURSEL, 0, 0);
  if (mode < 0 || mode > 2)
    return 0;
  language_mode = (DWORD)mode;
#if !defined(TEST_CLIENT) && !defined(TEST_TRANSPORT) && !defined(DC_PREFLIGHT_ONLY)
  RegSetKeyValueW(HKEY_CURRENT_USER, LANGUAGE_PATH, L"Language", REG_DWORD, &language_mode,
                  sizeof language_mode);
#endif
  int before = english;
  english = language_for(language_mode, GetUserDefaultUILanguage());
  return before != english;
}
// Keep IDs, not translated captions, so switching language preserves editor state.
static struct {
  HWND button;
  unsigned message;
} translated[64];
static unsigned translated_count;
static void translate_buttons(void) {
  for (unsigned i = 0; i < translated_count; i++)
    SetWindowTextW(translated[i].button, catalog[translated[i].message][english]);
}
