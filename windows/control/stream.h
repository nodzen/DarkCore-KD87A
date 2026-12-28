#pragma once
// A single 64 x 36 sample surface, allocated only while screen sync runs.
enum { SAMPLE_W = 64, SAMPLE_H = 36 };
static struct {
  HDC dc;
  HBITMAP bitmap;
  HGDIOBJ previous;
  void *bits;
} capture;
static void release_capture(void) {
  if (capture.previous)
    SelectObject(capture.dc, capture.previous);
  if (capture.bitmap)
    DeleteObject(capture.bitmap);
  if (capture.dc)
    DeleteDC(capture.dc);
  memset(&capture, 0, sizeof capture);
}
static int init_capture(HDC screen) {
  BITMAPINFO info = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                   .biWidth = SAMPLE_W,
                                   .biHeight = -SAMPLE_H,
                                   .biPlanes = 1,
                                   .biBitCount = 32,
                                   .biCompression = BI_RGB}};
  capture.dc = CreateCompatibleDC(screen);
  capture.bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &capture.bits, NULL, 0);
  if (!capture.dc || !capture.bitmap)
    return 0;
  capture.previous = SelectObject(capture.dc, capture.bitmap);
  return capture.previous && SetStretchBltMode(capture.dc, COLORONCOLOR);
}
static void average_rgb(const uint8_t *pixels, uint8_t rgb[3]) {
  unsigned n = SAMPLE_W * SAMPLE_H, sum[3] = {0};
  for (unsigned i = 0; i < n; i++)
    for (unsigned c = 0; c < 3; c++)
      sum[c] += pixels[i * 4 + 2 - c];
  for (unsigned c = 0; c < 3; c++)
    rgb[c] = (sum[c] + n / 2) / n;
}
static int sample_dc(HDC screen, int width, int height, uint8_t rgb[3]) {
  if ((!capture.dc && !init_capture(screen)) ||
      !StretchBlt(capture.dc, 0, 0, SAMPLE_W, SAMPLE_H, screen, 0, 0, width, height, SRCCOPY) ||
      !GdiFlush())
    return 0;
  average_rgb(capture.bits, rgb);
  return 1;
}
static inline int screen_rgb(uint8_t rgb[3]) {
  HDC screen = GetDC(NULL);
  if (!screen)
    return 0;
  int ok = sample_dc(screen, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), rgb);
  ReleaseDC(NULL, screen);
  return ok;
}
static void preview_rgb(const Effect *e, ULONGLONG ms, uint8_t rgb[3]) {
  unsigned total = 0;
  for (unsigned i = 0; i < e->count; i++)
    total += e->key[i].ticks;
  unsigned tick = (ms / 20) % total;
  unsigned i = 0;
  while (tick >= e->key[i].ticks)
    tick -= e->key[i++].ticks;
  effect_color(e, i, tick, rgb);
}
static int changed_rgb(const uint8_t a[3], const uint8_t b[3]) {
  for (unsigned i = 0; i < 3; i++)
    if (abs(a[i] - b[i]) >= 3)
      return 1;
  return 0;
}
