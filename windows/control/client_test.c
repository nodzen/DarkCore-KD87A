#define TEST_CLIENT
#include "client.c"
#include <assert.h>
#include "core_id.h"
static const uint8_t test_version[4] = {DC_PARTS};
static Settings state = {.up = 2, .down = 2};
static unsigned saves, fault;
static int reading;
static unsigned applies, info_calls;
static unsigned stats_calls;
static Effect slots[3], upload;
static unsigned sent_frames;
static int transfer(int read, uint8_t *f) {
  assert(test_open);
  uint8_t *p = f + 1;
  if (!read) {
    assert(!f[0] && dn_crc(p) == p[31]);
    return 1;
  }
  if (p[3] == DN_SAVE) {
    ++saves;
    if (fault == 7)
      return 0;
    if (fault == 8)
      p[5] = 1;
  }
  if (p[3] == DN_APPLY) {
    ++applies;
    memcpy(&state, p + 6, sizeof state);
  }
  unsigned slot = p[6], chunk = p[7];
  if (p[3] == DN_STAGE)
    memcpy((uint8_t *)&upload + 20 * chunk, p + 8, 20);
  if (p[3] == DN_COMMIT) {
    uint32_t crc;
    memcpy(&crc, p + 7, 4);
    assert(crc == record_crc(&upload, sizeof upload));
    slots[slot - 1] = upload;
  }
  if (p[3] == DN_RGB)
    sent_frames++;
  memset(p + 6, 0, 21);
  if (p[3] == DN_INFO) {
    ++info_calls;
    uint32_t core = CORE_ID ^ (fault == 10);
    if (fault == 10)
      core = 0;
    uint32_t chip = TARGET_PDID ^ (fault == 11);
    memcpy(p + 6, test_version, 4);
    if (fault == 14 || fault == 15) {
      memcpy(p + 6, (uint8_t[]){1, 17, 22, 0}, 4);
      core = 0x10203040;
      if (fault == 15 && info_calls > 1)
        core++;
    }
    if (fault == 16)
      p[6] = 2;
    if (fault == 12)
      p[9] = 100;
    if (fault == 13)
      p[18] = 1;
    memcpy(p + 10, &core, 4);
    memcpy(p + 14, &chip, 4);
  } else {
    memcpy(p + 6, &state, sizeof state);
    memcpy(p + 6 + sizeof state, &saves, 4);
  }
  if (p[3] == DN_SLOT && slot)
    memcpy(p + 6, (uint8_t *)&slots[slot - 1] + chunk * 20, 20);
  p[3] |= 128;
  p[27] = 'D';
  p[28] = 'C';
  if (p[3] == (DN_STATS | 128)) {
    p[6] = RECOVERY_TAG;
    p[7] = 3;
    p[8] = 1;
    uint32_t waits = 0x12345;
    memcpy(p + 9, &waits, sizeof waits);
    static uint32_t frames = UINT32_MAX - 400;
    ++stats_calls;
    const int limited = fault == 9 && stats_calls > 1;
    if (fault != 5)
      frames += state.rate == 1 || limited ? 240 : 480;
    memcpy(p + 13, &frames, 4);
    p[21] = state.rate == 1 || limited ? 3 : 7;
  }
  if (p[3] == (DN_HEALTH | 128)) {
    Health h = {0xabcde012, 16, 2, 7, 4};
    memcpy(p + 6, &h, sizeof h);
  }
  if (p[3] == (DN_TIMING | 128)) {
    Timing t = {1, 2, 3, 4, 12, 72};
    memcpy(p + 6, &t, sizeof t);
  }
  if (p[3] == (DN_FIRST | 128)) {
    Incident i = {.serial = 42, .period = 706, .column = 16, .reason = 2};
    memcpy(p + 6, &i, sizeof i);
    p[26] = 8;
  }
  if (p[3] == (DN_LATENCY | 128) || p[3] == (DN_STOP | 128)) {
    Latency reply =
        p[3] == (DN_STOP | 128) ? (Latency){0} : (Latency){2, 72000, 120000, 56000, 3};
    if (p[3] == (DN_LATENCY | 128)) {
      p[26] = METER_ARMED;
      if (!reading)
        reply = (Latency){0};
      if (reading == 2)
        reply = (Latency){3, 96000, 216000, 56000, 3};
    }
    memcpy(p + 6, &reply, sizeof reply);
  }
  p[29] = fault != 17;
  if (fault == 1)
    p[4]++;
  if (fault == 2)
    p[28] = '2';
  if (fault == 3)
    f[0] = 1;
  p[30] = fault == 5 ? 128 : (fault == 6 ? seq & 127 : seq | 128);
  p[31] = dn_crc(p) ^ (fault == 4);
  return 1;
}
static void test_studio(void) {
  assert(compatible((uint8_t[]){1, 0, 0, 4}) && !compatible((uint8_t[]){1, 0, 0, 3}));
  state.brightness = 100;
  state.light = 1;
  state.rate = 1;
  action(3);
  assert(connected);
  studio_open();
  assert(studio && onboard && can_stream() && !IsWindowEnabled(win));
  assert(!IsWindowEnabled(item(FX_CLEAR)));
  assert(!draft.count && !IsWindowVisible(item(FX_LIST)));
  studio_command(FX_ZERO + 1, BN_CLICKED);
  select_choice(FX_PRESET, 1);
  studio_command(FX_PRESET, CBN_SELCHANGE);
  assert(draft.count == 6 && (draft.motion >> 5) == FX_WAVE);
  uint8_t a[NCOLS][3], b[NCOLS][3];
  effect_strip(&draft, 10, a);
  draft.motion ^= 16;
  effect_strip(&draft, 10, b);
  assert(memcmp(a[0], a[6], 3) && !memcmp(a[0], b[16], 3));
  studio_command(FX_ZERO + 3, BN_CLICKED);
  assert(!draft.count && !draft.name[0] && !IsWindowVisible(item(FX_TIME)) &&
         !IsWindowEnabled(item(FX_USE)) && !IsWindowEnabled(item(FX_WRITE)));
  studio_command(FX_NEW, BN_CLICKED);
  assert(draft.count == 2 && IsWindowVisible(item(FX_LIST)));
  studio_command(FX_ZERO, BN_CLICKED);
  assert(!draft.count && !IsWindowVisible(item(FX_PRESET)));
  studio_command(FX_ZERO + 1, BN_CLICKED);
  puts("PASS empty and static slots clear the editor; new loop and mirrored rainbow preview");
  load_draft(&presets[5], 0);
  assert(selection(FX_CURVE) == FX_HOLD && !IsWindowEnabled(item(FX_CURVE)));
  effect_strip(&draft, 0, a);
  effect_strip(&draft, 35, b);
  assert(memcmp(a, b, sizeof a) && !memcmp(a[0], b[2], 3));
  select_choice(FX_PATTERN, FX_WAVE);
  studio_command(FX_PATTERN, CBN_SELCHANGE);
  assert(selection(FX_CURVE) == FX_LINEAR && IsWindowEnabled(item(FX_CURVE)));
  select_choice(FX_PATTERN, FX_GRADIENT);
  studio_command(FX_PATTERN, CBN_SELCHANGE);
  effect_strip(&draft, 0, a);
  effect_strip(&draft, 42, b);
  assert(!memcmp(a, b, sizeof a) && !IsWindowEnabled(item(FX_SPEED)));
  puts("PASS moving stripes, smooth wave and stationary gradient");
  for (unsigned i = 0; i < sizeof presets / sizeof presets[0]; i++) {
    assert(valid_effect(&presets[i]));
    load_draft(&presets[i], 0);
    uint8_t color[3];
    preview_rgb(&draft, 0, color);
    assert(!memcmp(color, draft.key[0].rgb, 3));
  }
  SendMessageW(item(FX_ADD), BM_CLICK, 0, 0);
  assert(step == 1 && draft.count == 5 && dirty);
  SetDlgItemInt(studio, FX_TIME, 9999, FALSE);
  studio_command(FX_TIME, EN_KILLFOCUS);
  assert(draft.key[1].ticks == 255);
  edit_step(FX_UP);
  assert(!step && draft.key[0].ticks == 255);
  edit_step(FX_DROP);
  assert(draft.count == 4);
  assert(write_slot(2, &draft) && !memcmp(&memory[1], &draft, sizeof draft));
  wchar_t dir[MAX_PATH], path[MAX_PATH];
  assert(GetTempPathW(MAX_PATH, dir) && GetTempFileNameW(dir, L"dcf", 0, path));
  assert(effect_file(path, 1));
  draft = presets[2];
  assert(effect_file(path, 0) && !memcmp(&draft, &memory[1], sizeof draft));
  FILE *bad = _wfopen(path, L"r+b");
  assert(bad && !fseek(bad, 20, SEEK_SET) && fputc(23, bad) == 23 && !fclose(bad));
  assert(!effect_file(path, 0) && !memcmp(&draft, &memory[1], sizeof draft));
  assert(DeleteFileW(path));
  dirty = 0;
  studio_command(FX_ZERO + 2, BN_CLICKED);
  assert(source_slot == 2);
  start_playback(FX_PREVIEW);
  assert(streaming && playback && sent_frames == 1);
  stop_playback();
  assert(!streaming && !playback && sent_frames == 2);
  uint8_t pixels[SAMPLE_W * SAMPLE_H * 4] = {0}, rgb[3];
  for (unsigned i = 0; i < sizeof pixels; i += 4) {
    pixels[i] = 77;
    pixels[i + 2] = 211;
  }
  average_rgb(pixels, rgb);
  assert(rgb[0] == 211 && !rgb[1] && rgb[2] == 77);
  assert(!changed_rgb(rgb, (uint8_t[]){213, 0, 76}));
  assert(changed_rgb(rgb, (uint8_t[]){214, 0, 77}));
  HDC src = CreateCompatibleDC(NULL);
  HBITMAP bmp = CreateBitmap(128, 72, 1, 32, NULL);
  HGDIOBJ old = SelectObject(src, bmp);
  SetDCBrushColor(src, RGB(60, 90, 120));
  FillRect(src, &(RECT){0, 0, 128, 72}, GetStockObject(DC_BRUSH));
  assert(sample_dc(src, 128, 72, rgb) && rgb[0] == 60 && rgb[1] == 90 && rgb[2] == 120);
  release_capture();
  SelectObject(src, old);
  DeleteObject(bmp);
  DeleteDC(src);
  studio_command(FX_USE, BN_CLICKED);
  assert(!studio && selected_slot == 2 && IsWindowEnabled(win));
  action(1);
  assert(state.light == 3 && state.rate == 1);
  game_command(131);
  assert(!selected_slot);
  action(1);
  assert(state.light == 1 && state.rate == 2);
  studio_open();
  assert(!IsWindowEnabled(item(FX_SCREEN)));
  start_playback(FX_SCREEN);
  assert(!playback && !capture.dc);
  SendMessageW(studio, WM_CLOSE, 0, 0);
  puts("PASS Studio: 9 presets, preview, step edits, slot write/read-back, file round trip, "
       "RGB sampling, 2 kHz gate");
}
int main(void) {
  state.rate = 2;
  assert(create(GetModuleHandleW(NULL)) && connected);
  assert(nominal_rate == 2000 && hz > 500 && hz <= HZ_LIMIT);
  puts("PASS Win64 measured scan rate, frame counter wrap and telemetry");
  for (int n = 0; n < 20; n++) {
    HWND button = GetDlgItem(win, 100 + n);
    assert(button && IsWindowEnabled(button));
    SendMessageW(button, BM_CLICK, 0, 0);
    assert(choice[n / 4] == n % 4 && !saves);
  }
  SendMessageW(GetDlgItem(win, 109), BM_CLICK, 0, 0);
  assert(choice[2] == 1);
  assert(locked && !level);
  assert(nominal_rate == 2000 && hz > 1500);
  for (int n = 0; n < 9; n++) {
    SendMessageW(GetDlgItem(win, 200 + n), BM_CLICK, 0, 0);
    assert(picked == swatch[n] && level == 50 && !saves);
  }
  for (int i = 0; i < 5; i++) {
    SendMessageW(GetDlgItem(win, 210 + i), BM_CLICK, 0, 0);
    assert(level == 25 * i && !saves);
  }
  picked = RGB(13, 27, 192);
  level = 75;
  wchar_t report[1024];
  assert(IsWindowEnabled(GetDlgItem(win, 9)) && read_monitor());
  describe(report, 1024);
  assert(wcsstr(report, L"Компенсации выдержки: 74565") && wcsstr(report, L"Сбросы USB: 3") &&
         wcsstr(report, L"Автоподключения: 1"));
  puts("PASS Control read-only DN_STATS: compensated slots, USB resets and reattachments");
  assert(wcsstr(report, L"ABCDE012") && wcsstr(report, L"0,50 мкс") &&
         wcsstr(report, L"колонка 17") && wcsstr(report, L"поздний выбор"));
  assert(!saves && picked == RGB(13, 27, 192) && level == 75 && choice[2] == 1);
  puts("PASS Control read-only diagnostics, min margins, first fault, last slowdown; no "
       "setting changes");
  assert(language_for(0, 0x409) && !language_for(0, 0x419));
  assert(language_for(2, 0x419) && !language_for(1, 0x409));
  unsigned old_calls = info_calls;
  for (int lang = 2; lang; --lang) {
    SendMessageW(language_picker, CB_SETCURSEL, lang, 0);
    SendMessageW(win, WM_COMMAND, MAKEWPARAM(LANGUAGE_ID, CBN_SELCHANGE),
                 (LPARAM)language_picker);
    wchar_t caption[100];
    assert(english == (lang == 2) && GetWindowTextW(GetDlgItem(win, 3), caption, 100));
    assert(!wcscmp(caption, english ? L"Read" : L"Прочитать"));
    assert(choice[2] == 1 && level == 75 && picked == RGB(13, 27, 192) && !applies && !saves &&
           info_calls == old_calls);
  }
  puts("PASS auto/manual RU/EN; language changes preserve the pending profile without HID "
       "writes");
  action(1);
  assert(state.socd[0] == 1 && !saves);
  assert(state.socd[1] == 3 && state.socd[2] == 3 && state.down == 6 && state.up == 6);
  const int controls[] = {120, 121, 130, 132};
  for (unsigned i = 0; i < 4; ++i)
    SendMessageW(GetDlgItem(win, controls[i]), BM_CLICK, 0, 0);
  assert(quick && choice[0] == 4 && choice[1] == 4 && rate_choice == 1 && !saves);
  action(1);
  assert(state.down == 1 && state.up == 1 && state.rate == 1 && state.quick_wasd &&
         nominal_rate == 1000 && !saves);
  action(3);
  assert(choice[0] == 4 && choice[1] == 4 && quick && rate_choice == 1);
  wchar_t shown[64];
  assert(meter_field && GetWindowTextW(meter_field, shown, 64) && !wcscmp(shown, L"— мс"));
  SendMessageW(GetDlgItem(win, 140), BM_CLICK, 0, 0);
  assert(live && !latency.count && wcsstr(meter_prompt(), L"A"));
  reading = 1;
  SendMessageW(win, WM_TIMER, 91, 0);
  assert(GetWindowTextW(meter_field, shown, 64) && !wcscmp(shown, L"1,500 мс"));
  reading = 2;
  assert(live && latency.count == 2 && latency.last == 72000 && !saves);
  wchar_t val[32];
  timing_text(val, latency.last);
  assert(!wcscmp(val, L"1,500 мс"));
  SendMessageW(GetDlgItem(win, 140), BM_CLICK, 0, 0);
  assert(GetWindowTextW(meter_field, shown, 64) && !wcscmp(shown, L"2,000 мс"));
  assert(latency.count == 3 && !live);
  SendMessageW(GetDlgItem(win, 140), BM_CLICK, 0, 0);
  puts("PASS persistent timing field: empty, armed, 1.500 ms poll, 2.000 ms at Stop");
  SendMessageW(GetDlgItem(win, 131), BM_CLICK, 0, 0);
  assert(rate_choice == 2 && state.rate == 1);
  SendMessageW(win, WM_TIMER, 91, 0);
  assert(rate_choice == 2 && live && !saves);
  puts("PASS Control independent 1 ms filters, 1/2 kHz, WASD, live timing, pending editor "
       "unchanged");
  action(2);
  assert(!live && state.rate == 2 && state.quick_wasd && state.down == 1 && state.up == 1);
  assert(connected && saves == 1 && generation == 1 && hz > 1500 && hz <= HZ_LIMIT);
  assert(test_open && read_monitor() && test_open);
  stats_calls = 0;
  fault = 9;
  action(1);
  assert(connected && stats_calls == 3 && nominal_rate == 1000 && state.rate == 2 && hz > 750 &&
         hz < 1200 && saves == 1);
  wchar_t warning[180];
  assert(GetWindowTextW(status, warning, 180) && wcsstr(warning, L"2000") &&
         wcsstr(warning, L"1000"));
  puts("PASS rebase measured rate after 2->1 kHz fallback during apply; requested rate "
       "unchanged");
  fault = 4;
  assert(!read_monitor() && !connected && !test_open);
  assert(!IsWindowEnabled(GetDlgItem(win, 2)) && saves == 1);
  fault = 5;
  action(3);
  assert(!connected && read_monitor() && !test_open && saves == 1);
  assert(!IsWindowEnabled(GetDlgItem(win, 2)));
  fault = 0;
  puts("PASS Control diagnostics -> APPLY -> SAVE on same HID handle; CRC error and stopped "
       "scanner allow read-only diagnostics, no writes");
  action(3);
  assert(connected && state.light == LIGHT_STATIC && locked && picked == RGB(13, 27, 192) &&
         level == 75 && saves == 1);
  palette_select(210);
  action(1);
  assert(connected && state.light == LIGHT_OFF && !level && saves == 1);
  puts("PASS Native palette, custom RGB 13/27/192, brightness, SAVE, stats preserve profile, "
       "off, phase lock");
  for (fault = 7; fault <= 8; ++fault) {
    unsigned before = saves;
    action(2);
    wchar_t text[180];
    GetWindowTextW(status, text, 180);
    assert(!connected && saves == before + 1);
    assert(wcsstr(text, fault == 7 ? L"нет ответа" : L"Flash"));
    action(3);
    assert(connected && saves == before + 1);
  }
  fault = 0;
  unsigned old_applies = applies;
  for (fault = 10; fault <= 13; fault++) {
    action(2);
    assert(!connected && !test_open && !recognized && applies == old_applies && saves == 3);
    action(3);
    assert(!connected && !test_open && !recognized && !IsWindowEnabled(GetDlgItem(win, 2)));
    unsigned saved_fault = fault;
    fault = 0;
    action(3);
    assert(connected && recognized && !memcmp(bound_identity, test_version, 4));
    fault = saved_fault;
  }
  fault = 16;
  action(3);
  assert(!connected && !test_open && wrong_build);
  fault = 14;
  action(3);
  assert(connected && wcsstr(detected, L"1.17.22") && wcsstr(detected, L"10203040"));
  action(1);
  assert(connected && applies == old_applies + 1);
  fault = 0;
  action(2);
  assert(!connected && !test_open && applies == old_applies + 1 && saves == 3);
  fault = 14;
  action(3);
  info_calls = 0;
  fault = 15;
  action(2);
  assert(!connected && applies == old_applies + 2 && saves == 3 && info_calls == 2);
  puts("PASS Control accepts future protocol-compatible firmware, rejects wrong major, invalid "
       "chip/core and mid-edit or mid-save changes");
  fault = 0;
  test_studio();
  fault = 17;
  action(3);
  assert(!connected && !IsWindowEnabled(GetDlgItem(win, 2)));
  action(2);
  assert(saves == 3);
  for (fault = 1; fault <= 6; fault++) {
    action(3);
    assert(!connected && !IsWindowEnabled(GetDlgItem(win, 1)));
  }
  puts("PASS Win64 Control (mock HID): apply, save, reject seq, "
       "signature, report ID, CRC, stalled or uncalibrated scanner, lost SAVE "
       "and FMC errors without retry");
}
