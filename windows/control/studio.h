#pragma once
#include "slots.h"
#include "stream.h"

enum {
  FX_ZERO = 400,
  FX_USE = 404,
  FX_CLEAR,
  FX_NAME,
  FX_PRESET,
  FX_LIST,
  FX_COLOR,
  FX_TIME,
  FX_CURVE,
  FX_ADD,
  FX_DROP,
  FX_UP,
  FX_DOWN,
  FX_OPEN,
  FX_EXPORT,
  FX_TARGET,
  FX_WRITE,
  FX_FPS,
  FX_PREVIEW,
  FX_SCREEN,
  FX_STOP,
  FX_STATUS
};
static HWND studio;
static unsigned step;
static int editing, dirty, playback, streaming;
static ULONGLONG started, last_sent;
static uint8_t sent_rgb[3];
static COLORREF sample_color;
static const unsigned fps[] = {5, 10, 15, 20, 30, 60};
static const enum Message curves[] = {MSG_FxHold, MSG_FxLinear, MSG_FxSmooth};
static HWND item(int id) { return GetDlgItem(studio, id); }
static void note_fx(const wchar_t *text) { SetWindowTextW(item(FX_STATUS), text); }
static HWND widget(int id, const wchar_t *cls, const wchar_t *name, DWORD style, int x, int y,
                   int w, int h) {
  HWND c = CreateWindowW(cls, name, style | WS_VISIBLE | WS_CHILD | WS_TABSTOP, x, y, w, h,
                         studio, (HMENU)(INT_PTR)id, NULL, NULL);
  SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
  return c;
}
static void button(int id, const wchar_t *text, int x, int y, int w) {
  widget(id, L"BUTTON", text, BS_OWNERDRAW, x, y, w, 34);
}
static void combo(int id, int x, int y, int w) {
  widget(id, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, x, y, w, 230);
}
static void add_choice(int id, const wchar_t *text) {
  SendMessageW(item(id), CB_ADDSTRING, 0, (LPARAM)text);
}
static void select_choice(int id, int i) { SendMessageW(item(id), CB_SETCURSEL, i, 0); }
static int selection(int id) { return (int)SendMessageW(item(id), CB_GETCURSEL, 0, 0); }
static int can_stream(void) {
  return onboard && current.rate == SCAN_1K && nominal_rate == 1000 && current.brightness;
}
static const wchar_t *hint(void) {
  return !onboard ? T(FxOffline) : !can_stream() ? T(FxNeedRate) : T(FxReady);
}
static void studio_layout(void) {
  for (unsigned i = 0; i <= FX_SLOTS; i++)
    button(FX_ZERO + i, L"", 24, 68 + 42 * i, 226);
  button(FX_USE, T(FxUse), 24, 316, 226);
  button(FX_CLEAR, T(FxClear), 24, 358, 226);
  widget(FX_NAME, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 348, 25, 139, 28);
  SendMessageW(item(FX_NAME), EM_SETLIMITTEXT, 9, 0);
  combo(FX_PRESET, 500, 25, 141);
  add_choice(FX_PRESET, T(FxDraft));
  for (unsigned i = 0; i < sizeof presets / sizeof presets[0]; i++) {
    wchar_t name[10];
    effect_name(name, &presets[i]);
    add_choice(FX_PRESET, name);
  }
  select_choice(FX_PRESET, 0);
  button(FX_OPEN, T(FxOpen), 652, 21, 110);
  button(FX_EXPORT, T(FxExport), 770, 21, 110);
  widget(FX_LIST, L"LISTBOX", L"",
         WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
         296, 98, 345, 241);
  button(FX_ADD, T(FxAdd), 296, 354, 104);
  button(FX_DROP, T(FxDrop), 407, 354, 110);
  button(FX_UP, L"↑", 524, 354, 55);
  button(FX_DOWN, L"↓", 586, 354, 55);
  button(FX_COLOR, T(FxColor), 708, 98, 172);
  widget(FX_TIME, L"EDIT", L"", WS_BORDER | ES_NUMBER, 661, 177, 219, 28);
  SendMessageW(item(FX_TIME), EM_SETLIMITTEXT, 4, 0);
  combo(FX_CURVE, 661, 249, 219);
  for (unsigned i = 0; i < 3; i++)
    add_choice(FX_CURVE, catalog[curves[i]][english]);
  combo(FX_TARGET, 661, 308, 219);
  for (unsigned i = 1; i <= FX_SLOTS; i++) {
    wchar_t label[32];
    swprintf(label, 32, T(FxSlot), i);
    add_choice(FX_TARGET, label);
  }
  select_choice(FX_TARGET, 0);
  button(FX_WRITE, T(FxSave), 661, 354, 219);
  combo(FX_FPS, 24, 442, 126);
  for (unsigned i = 0; i < sizeof fps / sizeof fps[0]; i++) {
    wchar_t label[16];
    swprintf(label, 16, L"%u FPS", fps[i]);
    add_choice(FX_FPS, label);
  }
  select_choice(FX_FPS, 2);
  button(FX_PREVIEW, T(FxPreview), 166, 438, 172);
  button(FX_SCREEN, T(FxScreen), 350, 438, 172);
  button(FX_STOP, T(FxStop), 534, 438, 110);
  widget(FX_STATUS, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, 24, 496, 856, 46);
}
static void studio_paint(void) {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(studio, &ps);
  FillRect(dc, &ps.rcPaint, bg);
  box(dc, (RECT){12, 12, 262, 409}, SURFACE, EDGE, 18);
  box(dc, (RECT){276, 12, 894, 409}, SURFACE, EDGE, 18);
  label(dc, 24, 22, 224, subtitle, INK, T(Bank));
  label(dc, 296, 21, 52, font, MUTED, T(FxName));
  label(dc, 296, 62, 340, subtitle, INK, T(Steps));
  label(dc, 661, 142, 219, font, MUTED, T(FxTime));
  label(dc, 661, 215, 219, font, MUTED, T(FxCurve));
  for (unsigned i = 0; i < 2; i++) {
    unsigned mode = i ? current.light : stored.light;
    wchar_t line[80], value[20];
    if (!onboard || !mode)
      wcscpy(value, onboard ? T(Off) : T(FxUnknown));
    else
      swprintf(value, 20, T(FxSlot), mode - 1);
    swprintf(line, 80, i ? T(FxActive) : T(FxStart), value);
    label(dc, 26, 236 + i * 32, 220, small, i ? MINT : MUTED, line);
  }
  const uint8_t *c = draft.key[step].rgb;
  box(dc, (RECT){661, 98, 698, 132}, RGB(c[0], c[1], c[2]), EDGE, 10);
  box(dc, (RECT){661, 438, 880, 472}, sample_color, EDGE, 10);
  EndPaint(studio, &ps);
}
static void refresh_editor(void) {
  int idle = !playback;
  for (int id = FX_ZERO; id < FX_STOP; id++)
    EnableWindow(item(id), idle);
  for (unsigned i = 0; i <= FX_SLOTS; i++) {
    wchar_t line[70], name[10];
    if (!onboard)
      swprintf(line, 70, L"%u    —", i);
    else if (!i)
      swprintf(line, 70, L"0    #%02X%02X%02X", stored.solid[0], stored.solid[1],
               stored.solid[2]);
    else {
      const Effect *e = &memory[i - 1];
      effect_name(name, e);
      if (e->count)
        swprintf(line, 70, L"%u    %ls   ·   %u", i, name, e->count);
      else
        swprintf(line, 70, L"%u    %ls", i, T(FxEmpty));
    }
    SetWindowTextW(item(FX_ZERO + i), line);
    EnableWindow(item(FX_ZERO + i), idle && onboard);
    InvalidateRect(item(FX_ZERO + i), NULL, FALSE);
  }
  int filled = source_slot && memory[source_slot - 1].count;
  EnableWindow(item(FX_USE), idle && onboard && (!source_slot || filled));
  EnableWindow(item(FX_CLEAR), idle && onboard && filled);
  EnableWindow(item(FX_WRITE), idle && onboard);
  EnableWindow(item(FX_SCREEN), idle && can_stream());
  EnableWindow(item(FX_STOP), !idle);
  EnableWindow(item(FX_ADD), idle && draft.count < FX_KEYS);
  EnableWindow(item(FX_DROP), idle && draft.count > 1);
  EnableWindow(item(FX_UP), idle && step > 0);
  EnableWindow(item(FX_DOWN), idle && step + 1 < draft.count);
  InvalidateRect(studio, NULL, FALSE);
}
static void update_steps(void) {
  editing = 1;
  wchar_t name[10];
  effect_name(name, &draft);
  SetWindowTextW(item(FX_NAME), name);
  SendMessageW(item(FX_LIST), LB_RESETCONTENT, 0, 0);
  for (unsigned i = 0; i < draft.count; i++) {
    Keyframe *k = &draft.key[i];
    wchar_t row[96];
    swprintf(row, 96, T(FxStep), i + 1, k->rgb[0], k->rgb[1], k->rgb[2], 20 * k->ticks,
             catalog[curves[k->curve]][english]);
    SendMessageW(item(FX_LIST), LB_ADDSTRING, 0, (LPARAM)row);
  }
  SendMessageW(item(FX_LIST), LB_SETCURSEL, step, 0);
  SetDlgItemInt(studio, FX_TIME, 20 * draft.key[step].ticks, FALSE);
  select_choice(FX_CURVE, draft.key[step].curve);
  editing = 0;
  refresh_editor();
}
static void studio_error(void) {
  onboard = connected = 0;
  disconnect();
  EnableWindow(GetDlgItem(win, 1), FALSE);
  EnableWindow(GetDlgItem(win, 2), FALSE);
  refresh_choices();
  SetWindowTextW(status, T(FxError));
  note_fx(T(FxError));
}
static void stop_playback(void) {
  KillTimer(studio, 92);
  release_capture();
  playback = 0;
  note_fx(hint());
  if (streaming && !slot_request(DN_RGB, (uint8_t[4]){0}, 4, NULL))
    studio_error();
  streaming = 0;
  sample_color = CANVAS;
  refresh_editor();
}
static void studio_tick(void) {
  if (!playback)
    return;
  ULONGLONG now = GetTickCount64();
  uint8_t data[4] = {1};
  if (playback == FX_SCREEN) {
    if (!screen_rgb(data + 1)) {
      stop_playback();
      note_fx(T(FxCapture));
      return;
    }
  } else
    preview_rgb(&draft, now - started, data + 1);
  if (!last_sent || changed_rgb(data + 1, sent_rgb) || now - last_sent >= 350) {
    if (streaming && !slot_request(DN_RGB, data, 4, NULL)) {
      streaming = 0;
      stop_playback();
      studio_error();
      return;
    }
    last_sent = now;
    memcpy(sent_rgb, data + 1, 3);
    COLORREF next = RGB(data[1], data[2], data[3]);
    if (sample_color != next && !IsIconic(studio)) {
      RECT strip = {661, 438, 880, 472};
      InvalidateRect(studio, &strip, FALSE);
    }
    sample_color = next;
  }
}
static void start_playback(int mode) {
  if (mode == FX_SCREEN && !can_stream())
    return;
  int f = selection(FX_FPS);
  if (f < 0 || (unsigned)f >= sizeof fps / sizeof fps[0] ||
      !SetTimer(studio, 92, (999 + fps[f]) / fps[f], NULL))
    return;
  playback = mode;
  streaming = can_stream();
  last_sent = 0;
  started = GetTickCount64();
  refresh_editor();
  note_fx(mode == FX_SCREEN ? T(FxLive) : hint());
  studio_tick();
}
static int discard_ok(void) {
  return !dirty ||
         MessageBoxW(studio, T(FxDiscard), T(FxTitle), MB_YESNO | MB_DEFBUTTON2) == IDYES;
}
static void load_draft(const Effect *e, int modified) {
  draft = *e;
  step = 0;
  dirty = modified;
  update_steps();
}
static void browse_effect(int save) {
  wchar_t path[MAX_PATH] = {0};
  OPENFILENAMEW of = {.lStructSize = sizeof of,
                      .hwndOwner = studio,
                      .lpstrFile = path,
                      .nMaxFile = MAX_PATH,
                      .lpstrFilter = L"DarkCore RGB (*.dcfx)\0*.dcfx\0",
                      .lpstrDefExt = L"dcfx",
                      .Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                               (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST)};
  if (!(save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of)))
    return;
  if (!valid_effect(&draft) && save) {
    note_fx(T(FxInvalid));
    return;
  }
  if (!effect_file(path, save)) {
    note_fx(T(FxBadFile));
    return;
  }
  dirty = 0;
  if (!save)
    load_draft(&draft, 0);
  note_fx(hint());
}
static void commit_effect(int erase) {
  unsigned slot = erase ? source_slot : selection(FX_TARGET) + 1;
  if (!onboard || !slot || slot > FX_SLOTS)
    return;
  if (erase && (current.light == slot + 1 || stored.light == slot + 1)) {
    note_fx(T(FxBusy));
    return;
  }
  if (!erase && (!valid_effect(&draft) || !draft.name[0])) {
    note_fx(T(FxInvalid));
    return;
  }
  wchar_t prompt[150];
  swprintf(prompt, 150, T(FxConfirm), slot);
  if (MessageBoxW(studio, prompt, T(FxTitle), MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) !=
      IDYES)
    return;
  if (!write_slot(slot, erase ? &(Effect){0} : &draft))
    studio_error();
  else {
    source_slot = slot;
    if (!erase)
      dirty = 0;
    else if (selected_slot == (int)slot)
      selected_slot = 0;
    note_fx(T(FxSaved));
  }
  refresh_editor();
}
static void edit_step(int id) {
  Keyframe *k = &draft.key[step];
  if (id == FX_COLOR) {
    CHOOSECOLORW c = {.lStructSize = sizeof c,
                      .hwndOwner = studio,
                      .lpCustColors = custom,
                      .rgbResult = RGB(k->rgb[0], k->rgb[1], k->rgb[2]),
                      .Flags = CC_RGBINIT | CC_FULLOPEN};
    if (!ChooseColorW(&c))
      return;
    k->rgb[0] = GetRValue(c.rgbResult);
    k->rgb[1] = GetGValue(c.rgbResult);
    k->rgb[2] = GetBValue(c.rgbResult);
  } else if (id == FX_ADD && draft.count < FX_KEYS) {
    memmove(k + 1, k, (draft.count - step) * sizeof *k);
    draft.count++;
    step++;
  } else if (id == FX_DROP && draft.count > 1) {
    memmove(k, k + 1, (draft.count - step - 1) * sizeof *k);
    draft.key[--draft.count] = (Keyframe){0};
    if (step == draft.count)
      step--;
  } else if ((id == FX_UP && step) || (id == FX_DOWN && step + 1 < draft.count)) {
    Keyframe temp = *k;
    step = id == FX_UP ? step - 1 : step + 1;
    *k = draft.key[step];
    draft.key[step] = temp;
  } else if (id == FX_CURVE)
    k->curve = selection(FX_CURVE);
  else if (id == FX_TIME) {
    unsigned n = GetDlgItemInt(studio, FX_TIME, NULL, FALSE);
    unsigned ticks = n < 20 ? 1 : n > 5100 ? 255 : (n + 10) / 20;
    if (ticks != k->ticks)
      dirty = 1;
    k->ticks = ticks;
    update_steps();
    return;
  } else
    return;
  dirty = 1;
  update_steps();
}
static void studio_command(int id, int event) {
  if (editing)
    return;
  if (id == FX_STOP && !event) {
    stop_playback();
    return;
  }
  if (playback)
    return;
  if (id == FX_NAME && event == EN_CHANGE) {
    wchar_t name[10] = {0};
    GetWindowTextW(item(id), name, 10);
    memcpy(draft.name, name, sizeof draft.name);
    dirty = 1;
  } else if (id == FX_TIME && event == EN_KILLFOCUS)
    edit_step(id);
  else if (id == FX_LIST && event == LBN_SELCHANGE) {
    unsigned n = SendMessageW(item(id), LB_GETCURSEL, 0, 0);
    if (n < draft.count) {
      step = n;
      update_steps();
    }
  } else if (id == FX_CURVE && event == CBN_SELCHANGE)
    edit_step(id);
  else if (id == FX_PRESET && event == CBN_SELCHANGE) {
    int i = selection(id);
    select_choice(id, 0);
    if (i > 0 && discard_ok())
      load_draft(&presets[i - 1], 1);
  } else if (event == BN_CLICKED) {
    if (id >= FX_ZERO && id <= FX_ZERO + FX_SLOTS && onboard) {
      unsigned n = id - FX_ZERO;
      if (n && memory[n - 1].count && !discard_ok())
        return;
      source_slot = n;
      if (n) {
        select_choice(FX_TARGET, n - 1);
        if (memory[n - 1].count)
          load_draft(&memory[n - 1], 0);
      }
      refresh_editor();
      note_fx(hint());
    } else if (id == FX_USE && onboard && discard_ok()) {
      selected_slot = source_slot;
      if (source_slot)
        rate_choice = SCAN_1K;
      else
        picked = RGB(stored.solid[0], stored.solid[1], stored.solid[2]);
      if (!level)
        level = stored.brightness ? stored.brightness : 50;
      dirty = 0;
      SetWindowTextW(status, T(FxPending));
      SendMessageW(studio, WM_CLOSE, 0, 0);
    } else if (id == FX_CLEAR || id == FX_WRITE)
      commit_effect(id == FX_CLEAR);
    else if (id == FX_EXPORT || (id == FX_OPEN && discard_ok()))
      browse_effect(id == FX_EXPORT);
    else if (id == FX_SCREEN || id == FX_PREVIEW)
      start_playback(id);
    else
      edit_step(id);
  }
}
static LRESULT CALLBACK studio_proc(HWND w, UINT msg, WPARAM a, LPARAM b) {
  switch (msg) {
  case WM_CREATE:
    studio = w;
    editing = 1;
    studio_layout();
    sample_color = CANVAS;
    source_slot = onboard ? selected_slot : 0;
    if (source_slot)
      select_choice(FX_TARGET, source_slot - 1);
    load_draft(source_slot && memory[source_slot - 1].count ? &memory[source_slot - 1]
                                                            : &presets[0],
               0);
    note_fx(hint());
    return 0;
  case WM_COMMAND:
    studio_command(LOWORD(a), HIWORD(a));
    return 0;
  case WM_SIZE:
    // Hide Control too: its own surface should not tint a minimised capture.
    if (a == SIZE_MINIMIZED && IsWindowVisible(win))
      ShowWindow(win, SW_HIDE);
    else if (a == SIZE_RESTORED && !IsWindowVisible(win))
      ShowWindow(win, SW_SHOWNOACTIVATE);
    break;
  case WM_TIMER:
    if (a == 92)
      studio_tick();
    return 0;
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT:
    studio_paint();
    return 0;
  case WM_MEASUREITEM:
    ((MEASUREITEMSTRUCT *)b)->itemHeight = 30;
    return TRUE;
  case WM_CTLCOLORLISTBOX:
  case WM_CTLCOLOREDIT:
    SetBkColor((HDC)a, CANVAS);
    SetTextColor((HDC)a, INK);
    return (LRESULT)bg;
  case WM_DRAWITEM:
    if (a == FX_LIST) {
      DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)b;
      RECT r = d->rcItem;
      if (d->itemID >= draft.count)
        return TRUE;
      int active = d->itemState & ODS_SELECTED;
      HDC dc = d->hDC;
      SetDCBrushColor(dc, active ? RGB(30, 73, 70) : CANVAS);
      FillRect(dc, &r, GetStockObject(DC_BRUSH));
      const uint8_t *rgb = draft.key[d->itemID].rgb;
      box(dc, (RECT){r.left + 9, r.top + 6, r.left + 27, r.top + 24},
          RGB(rgb[0], rgb[1], rgb[2]), EDGE, 6);
      wchar_t text[96];
      SendMessageW(item(FX_LIST), LB_GETTEXT, d->itemID, (LPARAM)text);
      label(dc, r.left + 36, r.top - 1, r.right - 40, small, active ? MINT : INK, text);
      if (d->itemState & ODS_FOCUS)
        DrawFocusRect(dc, &r);
      return TRUE;
    }
    draw_button((DRAWITEMSTRUCT *)b);
    return TRUE;
  case WM_CTLCOLORSTATIC:
    return colors((HDC)a, (HWND)b, NULL, NULL);
  case WM_CLOSE:
    if (playback)
      stop_playback();
    if (!discard_ok())
      return 0;
    if (!IsWindowVisible(win))
      ShowWindow(win, SW_SHOWNOACTIVATE);
    EnableWindow(win, TRUE);
    DestroyWindow(w);
    SetActiveWindow(win);
    refresh_choices();
    return 0;
  case WM_DESTROY:
    if (playback)
      stop_playback();
    studio = NULL;
    return 0;
  }
  return DefWindowProcW(w, msg, a, b);
}
static void studio_open(void) {
  if (studio)
    return;
  HINSTANCE h = GetModuleHandleW(NULL);
  WNDCLASSW c = {.lpfnWndProc = studio_proc,
                 .hInstance = h,
                 .lpszClassName = L"DarkCoreStudio",
                 .hCursor = LoadCursorW(NULL, IDC_ARROW)};
  if (!RegisterClassW(&c) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    return;
  onboard = connected && (bound_identity[1] || bound_identity[2] || !bound_identity[3]);
  if (onboard && !read_memory()) {
    studio_error();
    return;
  }
  DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  RECT r = {0, 0, 906, 546};
  AdjustWindowRect(&r, style, FALSE);
  if (!CreateWindowExW(WS_EX_APPWINDOW, c.lpszClassName, T(FxTitle), style, CW_USEDEFAULT,
                       CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, win, NULL, h, NULL))
    return;
  EnableWindow(win, FALSE);
  ShowWindow(studio, SW_SHOW);
}
