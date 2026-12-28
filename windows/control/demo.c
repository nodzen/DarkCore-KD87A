// Standalone, in-memory keyboard for trying Control. No HID backend or Flash.
#define TEST_CLIENT
#define DC_DEMO
#include "client.c"
#include "core_id.h"
#include <assert.h>

static Settings device, saved;
static Effect bank[FX_SLOTS], upload;
static unsigned revision = 1, writing, next_chunk;
static ULONGLONG epoch;
static Latency simulated;

static int transfer(int read, uint8_t *frame) {
  uint8_t *p = frame + 1;
  if (!test_open || dn_crc(p) != p[31])
    return 0;
  if (!read)
    return 1;
  unsigned op = p[3], slot = p[6], chunk = p[7];
  uint8_t data[21] = {0};
  switch (op) {
  case DN_INFO: {
    uint8_t v[] = {DC_PARTS};
    uint32_t ids[] = {CORE_ID, TARGET_PDID};
    memcpy(data, v, 4);
    memcpy(data + 4, ids, 8);
    break;
  }
  case DN_STATS: {
    uint32_t count = (GetTickCount64() - epoch) * device.rate;
    memcpy(data + 7, &count, 4);
    data[15] = device.rate == SCAN_1K ? 3 : 7;
    break;
  }
  case DN_HEALTH: {
    Health h = {.core = CORE_ID};
    memcpy(data, &h, sizeof h);
    break;
  }
  case DN_TIMING: {
    Timing t = {.min_settle = 72, .min_late = 120};
    memcpy(data, &t, sizeof t);
    break;
  }
  case DN_FIRST:
    break;
  case DN_STOP:
    simulated = (Latency){0};
    break;
  case DN_LATENCY:
    memcpy(data, &simulated, sizeof simulated);
    data[20] = METER_ARMED;
    break;
  case DN_GET:
  case DN_SAVE:
  case DN_APPLY:
    if (op == DN_APPLY) {
      Settings s;
      memcpy(&s, p + 6, sizeof s);
      if (!valid_settings(&s) || (s.light > LIGHT_STATIC && !bank[s.light - 2].count))
        return 0;
      device = s;
      epoch = GetTickCount64();
    }
    if (op == DN_SAVE) {
      saved = device;
      revision++;
    }
    memcpy(data, &device, sizeof device);
    memcpy(data + sizeof device, &revision, 4);
    break;
  case DN_SLOT:
    if (slot > FX_SLOTS || chunk >= FX_PARTS)
      return 0;
    if (slot)
      memcpy(data, (uint8_t *)&bank[slot - 1] + chunk * FX_CHUNK, FX_CHUNK);
    else
      memcpy(data, &saved, sizeof saved);
    data[20] = saved.light;
    break;
  case DN_STAGE:
    if (!slot || slot > FX_SLOTS || chunk >= FX_PARTS)
      return 0;
    if (!chunk) {
      writing = slot;
      next_chunk = 0;
    }
    if (writing != slot || next_chunk != chunk)
      return 0;
    memcpy((uint8_t *)&upload + chunk * FX_CHUNK, p + 8, FX_CHUNK);
    next_chunk++;
    break;
  case DN_PREVIEW:
  case DN_COMMIT: {
    uint32_t crc;
    memcpy(&crc, p + 7, 4);
    if (!slot || writing != slot || next_chunk != FX_PARTS || !valid_effect(&upload) ||
        crc != record_crc(&upload, sizeof upload) ||
        (!upload.count && (device.light == slot + 1 || saved.light == slot + 1)))
      return 0;
    writing = 0;
    if (op == DN_COMMIT) {
      bank[slot - 1] = upload;
      revision++;
    } else if (!upload.count || !upload.motion || device.rate != SCAN_1K)
      return 0;
    break;
  }
  case DN_RGB:
    if (device.rate != SCAN_1K)
      return 0;
    break;
  default:
    return 0;
  }
  memcpy(p + 6, data, sizeof data);
  p[3] |= 128;
  p[27] = 'D';
  p[28] = 'C';
  p[29] = 1;
  p[30] = 128;
  p[31] = dn_crc(p);
  return 1;
}

static void demo_key(WPARAM key) {
  if (key == VK_F5) {
    device = saved;
    action(3);
    return;
  }
  if (key == 'A' && live) {
    if (simulated.count == 1024)
      simulated = (Latency){0};
    simulated.ready = device.down * 48000u + 12000u / device.rate;
    simulated.last = simulated.ready + 4800u + (GetTickCount64() % 42000);
    simulated.sum += simulated.last;
    simulated.count++;
    update_meter();
  }
}
// Show the applied effect on the Control logo, not the pending editor colour.
static void CALLBACK demo_light(HWND w, UINT m, UINT_PTR id, DWORD at) {
  if (studio || IsIconic(w))
    return;
  uint8_t rgb[3] = {0};
  if (device.light > LIGHT_STATIC) {
    uint8_t strip[NCOLS][3];
    effect_strip(&bank[device.light - 2], (GetTickCount64() - epoch) / 20, strip);
    memcpy(rgb, strip[0], 3);
  } else if (device.light)
    memcpy(rgb, device.solid, 3);
  for (unsigned i = 0; i < 3; i++)
    rgb[i] = rgb[i] * device.brightness / 100;
  HDC dc = GetDC(w);
  COLORREF c = RGB(rgb[0], rgb[1], rgb[2]);
  box(dc, (RECT){22, 21, 70, 69}, c, EDGE, 14);
  for (int i = 0; i < 3; i++) {
    int h = i == 1 ? 13 : 8;
    box(dc, (RECT){33 + i * 10, 45 - h, 39 + i * 10, 45 + h}, CANVAS, CANVAS, 4);
  }
  ReleaseDC(w, dc);
}
int WINAPI WinMain(HINSTANCE h, HINSTANCE prev, LPSTR args, int show) {
  language_mode = 1;
  bank[1] = presets[0];
  bank[2] = presets[5];
  device = saved = (Settings){
      .rate = 1, .down = 2, .up = 2, .light = 3, .solid = {40, 215, 255}, .brightness = 75};
  epoch = GetTickCount64();
  if (!create(h))
    return 1;
  SetWindowTextW(win,
                 L"DarkCore Control · ДЕМО 1.0.1 без USB · F5 — виртуальное переподключение");
  if (!strcmp(args, "--test")) {
    assert(connected && selected_slot == 2);
    studio_open();
    assert(onboard && can_stream() && draft.motion);
    load_draft(&presets[5], 0);
    start_playback(FX_PREVIEW);
    assert(playback && streaming && revision == 1 &&
           !memcmp(&bank[1], &presets[0], sizeof draft));
    stop_playback();
    studio_command(FX_ZERO + 1, BN_CLICKED);
    assert(!draft.count && !IsWindowVisible(item(FX_LIST)));
    studio_command(FX_NEW, BN_CLICKED);
    assert(draft.count == 2 && IsWindowVisible(item(FX_LIST)));
    assert(write_slot(1, &presets[0]));
    start_playback(FX_SCREEN);
    assert(streaming && playback && !capture.dc);
    stop_playback();
    SendMessageW(studio, WM_CLOSE, 0, 0);
    selected_slot = 1;
    action(2);
    game_command(131);
    action(1);
    assert(device.rate == 2);
    demo_key(VK_F5);
    assert(device.rate == 1 && selected_slot == 1);
    game_command(140);
    demo_key('A');
    assert(latency.count == 1);
    DestroyWindow(win);
    return 0;
  }
  ShowWindow(win, show);
  SetForegroundWindow(win);
  if (!strcmp(args, "--studio"))
    studio_open();
  SetTimer(win, 93, 50, demo_light);
  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    if (!studio && msg.message == WM_KEYDOWN && !(msg.lParam & (1L << 30)) &&
        IsWindowEnabled(win))
      demo_key(msg.wParam);
    if (!IsDialogMessageW(studio ? studio : win, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  return 0;
}
