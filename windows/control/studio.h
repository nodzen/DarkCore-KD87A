#pragma once
#include "slots.h"
#include "stream.h"
#include "keymap.h"

enum {
  FX_ZERO = 400,
  FX_USE = 404,
  FX_CLEAR,
  FX_NAME,
  FX_PRESET,
  FX_NEW,
  FX_PATTERN,
  FX_DIR,
  FX_WIDTH,
  FX_SPEED,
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
static int is_static(void) { return onboard && !source_slot; }
static const wchar_t *hint(void) {
  if (is_static())
    return T(FxStaticHint);
  if (!draft.count)
    return T(FxBlank);
  if (draft.motion && !supports_motion())
    return T(FxUpgrade);
  return !onboard ? T(FxOffline) : !can_stream() ? T(FxNeedRate) : T(FxReady);
}
static const RECT layout_rect = {276, 45, 938, 188};
static HDC map_dc;
static HGDIOBJ old_map;
static HBITMAP map_bitmap;
static ULONGLONG anim_start;
static void render_keyboard(HDC dc) {
  if (!map_dc)
    return;
  uint8_t rgb[NCOLS][3] = {0};
  if (playback == FX_SCREEN || is_static()) {
    for (unsigned i = 0; i < NCOLS; i++) {
      if (playback == FX_SCREEN) {
        rgb[i][0] = GetRValue(sample_color);
        rgb[i][1] = GetGValue(sample_color);
        rgb[i][2] = GetBValue(sample_color);
      } else
        memcpy(rgb[i], stored.solid, 3);
    }
  } else if (draft.count)
    effect_strip(&draft, (GetTickCount64() - anim_start) / 20, rgb);
  FillRect(map_dc, &(RECT){0, 0, 662, 143}, sheet);
  keymap(map_dc, rgb);
  BitBlt(dc, layout_rect.left, layout_rect.top, 662, 143, map_dc, 0, 0, SRCCOPY);
}
static void studio_layout(void) {
  HDC dc = GetDC(studio);
  map_dc = CreateCompatibleDC(dc);
  map_bitmap = CreateCompatibleBitmap(dc, 662, 143);
  old_map = SelectObject(map_dc, map_bitmap);
  ReleaseDC(studio, dc);
  for (unsigned i = 0; i <= FX_SLOTS; i++)
    button(FX_ZERO + i, L"", 24, 61 + 46 * i, 214);
  button(FX_WRITE, L"", 24, 343, 214);
  button(FX_USE, T(FxUse), 24, 389, 214);
  button(FX_CLEAR, T(FxClear), 24, 435, 214);
  widget(FX_NAME, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 320, 215, 122, 28);
  SendMessageW(item(FX_NAME), EM_SETLIMITTEXT, 9, 0);
  combo(FX_PRESET, 451, 215, 150);
  add_choice(FX_PRESET, T(FxDraft));
  for (unsigned i = 0; i < sizeof presets / sizeof presets[0]; i++) {
    wchar_t name[10];
    effect_name(name, &presets[i]);
    const wchar_t *ru[] = {L"Радуга", L"Дыхание", L"Сияние", L"Угли", L"Пульс",
                           L"Полосы", L"Комета",  L"Неон",   L"Закат"};
    _Static_assert(sizeof ru / sizeof *ru == sizeof presets / sizeof *presets, "preset titles");
    add_choice(FX_PRESET, english ? name : ru[i]);
  }
  select_choice(FX_PRESET, 0);
  button(FX_NEW, T(FxNew), 610, 211, 106);
  button(FX_OPEN, T(FxOpen), 724, 211, 104);
  button(FX_EXPORT, T(FxExport), 836, 211, 100);
  combo(FX_PATTERN, 276, 285, 211);
  const wchar_t *modes[] = {T(FxAll),   T(FxWave),     T(FxBars),   T(FxMirrorMode),
                            T(FxComet), T(FxGradient), T(FxTwinkle)};
  for (unsigned i = 0; i < 7; i++)
    add_choice(FX_PATTERN, modes[i]);
  combo(FX_DIR, 498, 285, 149);
  combo(FX_WIDTH, 658, 285, 143);
  combo(FX_SPEED, 812, 285, 124);
  for (unsigned i = 0; i < 4; i++) {
    add_choice(FX_WIDTH, (const wchar_t *[]){L"1×", L"0.5×", L"0.3×", L"2×"}[i]);
    add_choice(FX_SPEED, (const wchar_t *[]){L"1×", L"2×", L"4×", L"0.5×"}[i]);
  }
  widget(FX_LIST, L"LISTBOX", L"",
         WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
         276, 357, 395, 150);
  button(FX_ADD, T(FxAdd), 276, 519, 121);
  button(FX_DROP, T(FxDrop), 405, 519, 120);
  button(FX_UP, L"↑", 533, 519, 65);
  button(FX_DOWN, L"↓", 606, 519, 65);
  button(FX_COLOR, T(FxColor), 738, 357, 198);
  widget(FX_TIME, L"EDIT", L"", WS_BORDER | ES_NUMBER, 690, 438, 246, 28);
  SendMessageW(item(FX_TIME), EM_SETLIMITTEXT, 4, 0);
  combo(FX_CURVE, 690, 520, 246);
  for (unsigned i = 0; i < 3; i++)
    add_choice(FX_CURVE, catalog[curves[i]][english]);
  combo(FX_FPS, 24, 590, 125);
  for (unsigned i = 0; i < sizeof fps / sizeof fps[0]; i++) {
    wchar_t caption[16];
    swprintf(caption, 16, L"%u FPS", fps[i]);
    add_choice(FX_FPS, caption);
  }
  select_choice(FX_FPS, 2);
  button(FX_SCREEN, T(FxScreen), 162, 586, 170);
  button(FX_PREVIEW, T(FxPreview), 345, 586, 194);
  button(FX_STOP, T(FxStop), 552, 586, 126);
  widget(FX_STATUS, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, 24, 635, 912, 42);
}
static void studio_paint(void) {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(studio, &ps);
  if (EqualRect(&ps.rcPaint, &layout_rect)) {
    render_keyboard(dc);
    EndPaint(studio, &ps);
    return;
  }
  FillRect(dc, &ps.rcPaint, bg);
  box(dc, (RECT){12, 12, 250, 568}, SURFACE, EDGE, 18);
  box(dc, (RECT){262, 12, 948, 196}, SURFACE, EDGE, 18);
  box(dc, (RECT){262, 201, 948, 568}, SURFACE, EDGE, 18);
  label(dc, 24, 19, 214, subtitle, INK, T(Bank));
  wchar_t title[80];
  swprintf(title, 80, T(FxEditing), source_slot);
  label(dc, 276, 12, 426, subtitle, MINT,
        playback == FX_SCREEN ? T(FxScreen)
        : is_static()         ? T(FxStaticTitle)
        : !onboard            ? T(FxTitle)
                              : title);
  label(dc, 732, 12, 204, small, MUTED, L"KD87A   /   17 × RGB");
  render_keyboard(dc);
  for (unsigned i = 0; i < 2; i++) {
    unsigned mode = i ? current.light : stored.light;
    wchar_t line[80], value[20];
    if (!onboard || !mode)
      wcscpy(value, onboard ? T(Off) : T(FxUnknown));
    else
      swprintf(value, 20, T(FxSlot), mode - 1);
    swprintf(line, 80, i ? T(FxActive) : T(FxStart), value);
    label(dc, 24, 254 + i * 32, 218, small, i ? MINT : MUTED, line);
  }
  label(dc, 24, 503, 217, small, MUTED, L"Fn + 0 / 1 / 2 / 3");
  label(dc, 24, 529, 217, small, MUTED, L"1000 Hz");
  if (draft.count)
    label(dc, 276, 212, 44, small, MUTED, T(FxName));
  else if (!is_static())
    label(dc, 276, 212, 169, small, MUTED, T(FxChoose));
  if (draft.count) {
    label(dc, 276, 251, 208, small, MUTED, T(FxPickMode));
    label(dc, 498, 251, 149, small, MUTED, T(FxDir));
    label(dc, 658, 251, 143, small, MUTED, T(FxScale));
    label(dc, 812, 251, 124, small, MUTED, T(FxSpeed));
    label(dc, 276, 320, 395, subtitle, INK, T(FxSteps));
    const uint8_t *c = draft.key[step].rgb;
    box(dc, (RECT){690, 357, 727, 391}, RGB(c[0], c[1], c[2]), EDGE, 10);
    label(dc, 690, 403, 246, small, MUTED, T(FxTime));
    label(dc, 690, 483, 246, small, MUTED, T(FxCurve));
  } else {
    label(dc, 301, 331, 604, heading, INK, is_static() ? T(FxStaticTitle) : T(FxEmpty));
    label(dc, 301, 376, 614, font, MUTED, is_static() ? T(FxStaticHelp) : T(FxNoSteps));
  }
  if (playback == FX_SCREEN || (playback && !draft.motion))
    box(dc, (RECT){690, 586, 936, 620}, sample_color, EDGE, 10);
  else
    for (unsigned i = 0; i < draft.count; i++) {
      const uint8_t *color = draft.key[i].rgb;
      int left = 690 + i * 246 / draft.count, right = 690 + (i + 1) * 246 / draft.count;
      box(dc, (RECT){left, 586, right - 2, 620}, RGB(color[0], color[1], color[2]),
          i == step ? INK : EDGE, 8);
    }
  EndPaint(studio, &ps);
}
static void refresh_editor(void) {
  int idle = !playback, has = draft.count != 0;
  for (int id = FX_ZERO; id < FX_STOP; id++)
    EnableWindow(item(id), idle);
  for (int id = FX_NAME; id <= FX_EXPORT; id++) {
    int visible = !is_static() && (has || id == FX_PRESET || id == FX_NEW || id == FX_OPEN);
    ShowWindow(item(id), visible ? SW_SHOWNA : SW_HIDE);
  }
  EnableWindow(item(FX_NAME), idle && has);
  EnableWindow(item(FX_EXPORT), idle && has);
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
  wchar_t caption[60];
  swprintf(caption, 60, T(FxTarget), source_slot);
  SetWindowTextW(item(FX_WRITE), source_slot ? caption : T(FxSave));
  EnableWindow(item(FX_USE),
               idle && onboard &&
                   (!source_slot ||
                    (filled && !memcmp(&draft, &memory[source_slot - 1], sizeof draft))));
  EnableWindow(item(FX_CLEAR), idle && onboard && filled);
  EnableWindow(item(FX_WRITE),
               idle && onboard && source_slot && has && (!draft.motion || supports_motion()));
  EnableWindow(item(FX_SCREEN), idle && can_stream());
  EnableWindow(item(FX_PREVIEW),
               idle && has && can_stream() && (!draft.motion || supports_motion()));
  EnableWindow(item(FX_STOP), !idle);
  EnableWindow(item(FX_ADD), idle && has && draft.count < FX_KEYS);
  EnableWindow(item(FX_DROP), idle && draft.count > 1);
  EnableWindow(item(FX_UP), idle && step > 0);
  EnableWindow(item(FX_DOWN), idle && step + 1 < draft.count);
  unsigned kind = draft.motion >> 5;
  EnableWindow(item(FX_DIR), idle && kind && kind != FX_TWINKLE);
  EnableWindow(item(FX_WIDTH), idle && kind);
  EnableWindow(item(FX_SPEED), idle && kind && kind != FX_GRADIENT);
  EnableWindow(item(FX_CURVE), idle && kind != FX_BARS);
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
             catalog[curves[(draft.motion >> 5) == FX_BARS ? FX_HOLD : k->curve]][english]);
    SendMessageW(item(FX_LIST), LB_ADDSTRING, 0, (LPARAM)row);
  }
  SendMessageW(item(FX_LIST), LB_SETCURSEL, step, 0);
  unsigned kind = draft.motion >> 5;
  select_choice(FX_PATTERN, kind);
  SendMessageW(item(FX_DIR), CB_RESETCONTENT, 0, 0);
  add_choice(FX_DIR, kind == FX_MIRROR ? T(FxOut) : T(FxRight));
  add_choice(FX_DIR, kind == FX_MIRROR ? T(FxIn) : T(FxLeft));
  select_choice(FX_DIR, (draft.motion >> 4) & 1);
  select_choice(FX_WIDTH, (draft.motion >> 2) & 3);
  select_choice(FX_SPEED, draft.motion & 3);
  if (draft.count)
    SetDlgItemInt(studio, FX_TIME, 20 * draft.key[step].ticks, FALSE);
  else
    SetWindowTextW(item(FX_TIME), L"");
  select_choice(FX_CURVE, kind == FX_BARS ? FX_HOLD : draft.key[step].curve);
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
  if (playback == FX_PREVIEW && draft.motion) {
    if (now - last_sent >= 350) {
      if (!slot_request(DN_RGB, (uint8_t[4]){2}, 4, NULL)) {
        streaming = 0;
        stop_playback();
        studio_error();
        return;
      }
      last_sent = now;
    }
    return;
  }
  uint8_t data[4] = {1};
  if (playback == FX_SCREEN) {
#ifdef DC_DEMO
    preview_rgb(&presets[8], now - started, data + 1);
#else
    if (!screen_rgb(data + 1)) {
      stop_playback();
      note_fx(T(FxCapture));
      return;
    }
#endif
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
      RECT strip = {690, 586, 936, 620};
      InvalidateRect(studio, &strip, FALSE);
    }
    sample_color = next;
  }
}
static void start_playback(int mode) {
  if (mode == FX_PREVIEW && draft.count && !valid_effect(&draft)) {
    note_fx(T(FxInvalid));
    return;
  }
  if (!can_stream() ||
      (mode == FX_PREVIEW && (!draft.count || (draft.motion && !supports_motion()))))
    return;
  int f = selection(FX_FPS);
  if (f < 0 || (unsigned)f >= sizeof fps / sizeof fps[0] ||
      !SetTimer(studio, 92, (999 + fps[f]) / fps[f], NULL))
    return;
  if (mode == FX_PREVIEW && draft.motion && !upload_slot(source_slot, &draft, 1)) {
    KillTimer(studio, 92);
    studio_error();
    refresh_editor();
    return;
  }
  playback = mode;
  streaming = can_stream();
  last_sent = 0;
  started = anim_start = GetTickCount64();
  if (mode == FX_PREVIEW && draft.motion)
    last_sent = started;
  refresh_editor();
  note_fx(mode == FX_SCREEN ? T(FxLive) : T(FxTry));
#ifdef DC_DEMO
  if (mode == FX_SCREEN)
    note_fx(english ? L"Demo: simulated display. No desktop capture."
                    : L"Демо: виртуальный экран. Рабочий стол не захватывается.");
#endif
  studio_tick();
}
static int discard_ok(void) {
  return !dirty ||
         MessageBoxW(studio, T(FxDiscard), T(FxTitle), MB_YESNO | MB_DEFBUTTON2) == IDYES;
}
static void load_draft(const Effect *e, int modified) {
  anim_start = GetTickCount64();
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
  unsigned slot = source_slot;
  if (!onboard || !slot || slot > FX_SLOTS)
    return;
  if (erase && !discard_ok())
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
    else {
      if (selected_slot == (int)slot)
        selected_slot = 0;
      load_draft(&(Effect){0}, 0);
    }
    note_fx(erase ? T(FxBlank) : T(FxSaved));
  }
  refresh_editor();
}
static void edit_step(int id) {
  if (!draft.count)
    return;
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
    if (ticks != k->ticks) {
      dirty = 1;
      note_fx(hint());
    }
    k->ticks = ticks;
    update_steps();
    return;
  } else
    return;
  dirty = 1;
  note_fx(hint());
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
    note_fx(hint());
    EnableWindow(item(FX_USE), FALSE);
  } else if (id >= FX_PATTERN && id <= FX_SPEED && event == CBN_SELCHANGE && draft.count) {
    unsigned kind = selection(FX_PATTERN);
    draft.motion = kind ? MOTION(kind) | (selection(FX_DIR) << 4) | (selection(FX_WIDTH) << 2) |
                              selection(FX_SPEED)
                        : 0;
    dirty = 1;
    anim_start = GetTickCount64();
    update_steps();
    note_fx(hint());
  } else if (id == FX_TIME && event == EN_KILLFOCUS)
    edit_step(id);
  else if (id == FX_LIST && event == LBN_DBLCLK)
    edit_step(FX_COLOR);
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
    if (i > 0 && discard_ok()) {
      load_draft(&presets[i - 1], 0);
      note_fx(hint());
    }
  } else if (event == BN_CLICKED) {
    if (id >= FX_ZERO && id <= FX_ZERO + FX_SLOTS && onboard) {
      unsigned n = id - FX_ZERO;
      if (n == source_slot || !discard_ok())
        return;
      source_slot = n;
      load_draft(n ? &memory[n - 1] : &(Effect){0}, 0);
      note_fx(hint());
    } else if (id == FX_NEW && discard_ok()) {
      Effect e = {.count = 2,
                  .motion = MOTION(FX_WAVE),
                  .key = {{{0, 210, 255}, 60, FX_LINEAR}, {{240, 26, 140}, 60, FX_LINEAR}}};
      memcpy(e.name, T(FxNewName), wcslen(T(FxNewName)) * 2);
      load_draft(&e, 0);
      note_fx(T(FxStepHint));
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
    load_draft(!onboard      ? &presets[0]
               : source_slot ? &memory[source_slot - 1]
                             : &(Effect){0},
               0);
    SetTimer(studio, 93, 40, NULL);
    note_fx(hint());
    return 0;
  case WM_LBUTTONUP: {
    int x = LOWORD(b), y = HIWORD(b);
    if (!playback && draft.count && x >= 690 && x < 936 && y >= 586 && y < 620) {
      step = (x - 690) * draft.count / 246;
      update_steps();
      edit_step(FX_COLOR);
    }
    break;
  }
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
    if (a == 93 && !IsIconic(w) &&
        (playback == FX_SCREEN || (draft.count && (draft.motion >> 5) != FX_GRADIENT)))
      InvalidateRect(w, &layout_rect, FALSE);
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
    KillTimer(w, 93);
    if (map_dc) {
      SelectObject(map_dc, old_map);
      DeleteDC(map_dc);
      map_dc = NULL;
    }
    DeleteObject(map_bitmap);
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
  RECT r = {0, 0, 960, 682};
  AdjustWindowRect(&r, style, FALSE);
  if (!CreateWindowExW(WS_EX_APPWINDOW, c.lpszClassName, T(FxTitle), style, CW_USEDEFAULT,
                       CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, win, NULL, h, NULL))
    return;
  EnableWindow(win, FALSE);
#ifdef DC_DEMO
  SetWindowTextW(studio, L"DarkCore RGB · DEMO");
#endif
  ShowWindow(studio, SW_SHOW);
}
