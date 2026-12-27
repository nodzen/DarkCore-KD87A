#define TEST_TRANSPORT
#define DC_PREFLIGHT_ONLY 1
#include "guard.c"
#include <assert.h>
static unsigned opens, seq, mode, last;
static int connect_device(int boot, int first) {
  assert(!boot && !first);
  opens++;
  seq = 0;
  return mode != 4;
}
static int transfer(HANDLE h, int read, byte *p) {
  assert(h == INVALID_HANDLE_VALUE && !write_window && !attempted && !active_loader);
  if (!read) {
    assert(permit(p));
    last = p[1];
    if (last == 13 && p[2] == 'D')
      last = 100;
    if (mode >= 8 && mode <= 12)
      assert(last == 1 || last == 13 || last == 21);
    seq = 0;
    return 1;
  }
  if (last == 13 && (mode == 2 || (mode != 3 && mode < 5 && opens == 0))) {
    usb_result("timeout", ERROR_TIMEOUT, 0, 1500);
    return 0;
  }
  memset(p, 0, 64);
  p[0] = 1;
  p[1] = last;
  if (last == 1) {
    p[5] = 1;
    p[7] = 2;
    p[8] = 1;
  } else if (last == 13) {
    p[4] = seq++;
    p[5] = 50;
    if (mode < 8 || mode > 12)
      strcpy((char *)p + 6, p[4] ? DC_SERVICE : DC_PRODUCT);
    else
      strcpy((char *)p + 6,
             p[4] ? "May  4 2023,14:09:25" : "M252,01,KB,JC,GK8110DPRGB,V1.04.01");
    if (mode == 8 && p[4] == 1)
      p[6] = '?';
    if (mode == 10 && p[4] == 0)
      p[39] = '9';
    if (mode == 11)
      p[63] = 1;
    if (mode == 15)
      p[6] = '?';
  } else if (last == 100) {
    bridge_request(p, SERVICE_INFO | 128);
    memcpy(p + 17, (byte[]){1, 5, 9, 0}, 4);
    if (mode == 13)
      p[17] = 2;
    if (mode == 14 && opens)
      p[19] ^= 1;
    uint32_t id = TARGET_PDID + (mode == 5), core = 0xc1023fb1u + (mode == 7 && opens > 0);
    memcpy(p + 8, &id, 4);
    memcpy(p + 12, &core, 4);
    p[16] = mode != 6;
  } else {
    assert(last == 21);
    p[5] = 32;
    memset(p + 6, (mode == 3 || mode == 12) && opens ? 'b' : 'a', 32);
  }
  usb_result("ok", 0, 64, 1500);
  return 1;
}
int main(void) {
  assert(!same_route(1, 0, 0, L"B", L"HID", L"A", L"HID"));
  assert(!same_route(1, 0, 0, L"A", L"new", L"A", L"old"));
  assert(same_route(1, 0, 1, L"A", L"new", L"A", L"old"));
  assert(!same_route(1, 0, 1, L"B", L"new", L"A", L"old"));
  wchar_t dir[MAX_PATH];
  assert(GetModuleFileNameW(NULL, dir, MAX_PATH));
  *wcsrchr(dir, L'\\') = 0;
  assert(SetEnvironmentVariableW(L"LOCALAPPDATA", dir));
  profile = 1;
  for (mode = 1; mode <= 4; mode++) {
    opens = 0;
    assert(double_check() == (mode == 1));
    assert(opens == (mode == 1 ? 2 : 1));
  }
  for (mode = 5; mode <= 15; ++mode) {
    opens = 0;
    assert(double_check() == (mode == 9));
    assert(!attempted && !field_sent);
    if (mode == 9)
      assert(initial.family == FACTORY && opens == 1);
  }
  profile = 0;
  mode = 9;
  assert(!double_check() && !attempted && !field_sent);
  puts("PASS USB-only DP: exact firmware and date, zero padding, stable field; "
       "rejects DP to DP");
  puts("PASS preflight rejects unknown firmware, invalid integrity, changed core, version or "
       "field");
  puts("PASS preflight retries both checks after timeout; stops on second timeout or missing "
       "port");
}
