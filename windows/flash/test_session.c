// Test-only: no device adapter linked. Work against a synthetic C345/3F00 pair.
#define TEST_TRANSPORT
#include "guard.c"
#include <assert.h>
#include "reply.h"
static int from_dp, bad_core;
static unsigned core_queried, blocks, legs;
#define SOURCE_FAMILY NATIVE
#define SOURCE_ID 0xc1023fb1u
#define installed_version target_version
#define installed_date target_date
#define installed_reply arm_reply
// Feed Flash the response from the installed service before switching images.
static int installed_service(int read, byte *p) {
  int ok = simulated_io(read, p);
  if (!from_dp && ok && read && !sim.boot && !sim.changes && p[1] == 13) {
    memcpy(p, p[4] ? installed_date : installed_version, 64);
    assert(matching(p, 64, p[4]) == SOURCE_FAMILY);
  }
  return ok;
}
static int transfer(HANDLE h, int read, unsigned char *p) {
  assert(h == INVALID_HANDLE_VALUE);
  if (!read)
    assert(permit(p));
  usb_result("ok", 0, 64, query_timeout);
  static int info;
  if (!read && p[1] == 13 && p[4] == installed_reply[4] && !sim.changes) {
    assert(!from_dp);
    info = 1;
    return 1;
  }
  if (read && info) {
    info = 0;
    memcpy(p, installed_reply, 64);
    uint32_t code = SOURCE_ID;
    memcpy(p + 12, &code, 4);
    return 1;
  }
  if (!sim.boot && (sim.app == 22 || sim.app == 25) &&
      (read || bridge_match(p, SERVICE_INFO))) {
    if (!read) {
      assert(bridge_match(p, SERVICE_INFO));
      core_queried++;
    } else {
      assert(core_queried == (sim.app == 22 ? 1 : 2));
      memcpy(p, arm_reply, 64);
      if (bad_core)
        p[12] ^= 1;
    }
    return 1;
  }
  if (!read && active_loader && blocks < BLOCKS) {
    assert(p[3] * 256u + p[4] == blocks);
    for (unsigned i = 0; i < p[5] - 2u; i++)
      assert((p[i + 6] ^ 255) == image[48 * blocks + i]);
    blocks++;
  }
  int ok = installed_service(read, p) == 64;
  if (ok && read && !sim.boot && sim.changes == 2 && p[1] == 13)
    memcpy(p, p[4] ? target_date : target_version, 64);
  return ok;
}
static int connect_device(int boot, int first) {
  assert(!first);
  assert(boot == (legs == 0));
  if (!legs) {
    assert(sim.app == 17 && attempted);
    sim.saved = 1;
  }
  ++legs;
  return sim_transition(boot);
}
static int from_native(int read, byte *p) {
  int ok = simulated_io(read, p);
  if (ok && read && !sim.boot && !sim.changes && p[1] == 13)
    memcpy(p, p[4] ? target_date : target_version, 64);
  return ok;
}
static enum stage rollback(int expected) {
  memset(&sim, 0, sizeof sim);
  struct snapshot s;
  struct run r = {.link = {from_native, sim_tick, 0, {0}},
                  .delay = no_delay,
                  .save = sim_save,
                  .transition = sim_transition,
                  .expected_family = expected};
  assert(identify(from_native, no_delay, &s));
  return update(&r, image, &s);
}
static int mixed(int read, byte *p) {
  int ok = simulated_io(read, p);
  if (ok && read && p[1] == 13 && p[4])
    memcpy(p, target_date, 64);
  return ok;
}
int main(void) {
  prepare_fixture();
  wchar_t dir[MAX_PATH], file[MAX_PATH];
  assert(GetModuleFileNameW(NULL, dir, MAX_PATH));
  *wcsrchr(dir, L'\\') = 0;
  assert(SetEnvironmentVariableW(L"LOCALAPPDATA", dir));
  assert(swprintf(file, MAX_PATH, L"%ls\\" USB_BIN, dir) > 0);
  assert(matching(target_date, 64, 1) == NATIVE && matching(target_version, 64, 0) == NATIVE);
  assert(matching(app_trace[3] + 1, 64, 0) == 1 && matching(app_trace[4] + 1, 64, 1) == 1);
  profile = 1;
  assert(local_test());
  uint32_t chip;
  assert(signature(arm_reply, &chip) && chip == TARGET_PDID);
  strcpy(checked_sha, target.sha);
  checked_profile = profile;
  assert(same_image());
  struct image_info saved = target;
  // A valid later release is usable without rebuilding Flash, but it must
  // never inherit approval for the file that was originally checked.
  byte future[64];
  memcpy(future, arm_reply, 64);
  future[18] = arm_reply[18] == 17 ? 18 : 17;
  future[19] = 22;
  future[20] = 0;
  memcpy(image + 0x980c, future + 17, 4);
  byte hash[32];
  memset(image + 0x9840, 0, 32);
  assert(hash_image(hash, image));
  memcpy(image + 0x9840, hash, 32);
  assert(inspect_image(image, 1, &target) && !same_image());
  assert(!signature(arm_reply, &chip) && signature(future, &chip));
  for (unsigned i = 0; i < 5; i++) {
    unsigned off = (unsigned[]){0x9804, 0x980c, 0x9810, 0x9818, 0x981c}[i];
    byte before = image[off];
    image[off] ^= 128;
    memset(image + 0x9840, 0, 32);
    assert(hash_image(hash, image));
    memcpy(image + 0x9840, hash, 32);
    assert(!inspect_image(image, 1, &target));
    image[off] = before;
  }
  assert(local_test() && same_image() && saved.core == target.core);
  puts("PASS Flash accepts a compatible later BIN, rejects changed approval, wrong board, "
       "chip, protocol, major and format");
  wcscpy(port, L"USB(1)");
  wcscpy(path, L"HID-STUB");
  assert(!same_route(2, 1, 0, port, path, port, path) &&
         !same_route(1, 0, 1, L"USB(2)", path, port, path));
  assert(identify(installed_service, no_delay, &initial));
  initial.family = SOURCE_FAMILY;
  memcpy(initial.version, arm_reply + 17, 4);
  initial.source_core = SOURCE_ID;
  write_window = 1;
  run_update();
  assert(installed_ok && !audit_fault && receipt_ok && core_queried == 2 && field_sent &&
         legs == 2 && blocks == 1366 && used == RECEIPT_BYTES);
  HANDLE f = CreateFileW(auditpath, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
  char log[160000];
  DWORD n;
  assert(ReadFile(f, log, sizeof log - 1, &n, NULL));
  CloseHandle(f);
  log[n] = 0;
  assert(strstr(log, " session_ok ") && strstr(log, " echo_verified ") &&
         strstr(log, " native_core "));
  assert(!strstr(log, FIELD_TEST));
  assert(strstr(log, target.sha));
  assert(!wcscmp(history_receipt(auditpath, target.sha), T(Pairs)));
  assert(!wcscmp(history_receipt(auditpath, dp_sha), T(Incomplete)));
  assert(!permit((byte[64]){1, 11}) && !permit((byte[64]){1, 12}));
  for (bad_core = 0; bad_core < 2; ++bad_core) {
    memset(&sim, 0, sizeof sim);
    attempted = field_sent = legs = blocks = core_queried = 0;
    from_dp = 1;
    memset(&initial, 0, sizeof initial);
    assert(identify(installed_service, no_delay, &initial));
    initial.family = FACTORY;
    write_window = 1;
    run_update();
    assert(!audit_fault && legs == 2 && blocks == BLOCKS);
    if (bad_core)
      assert(!installed_ok && !field_sent && sim.app == 22 && core_queried == 1);
    else
      assert(installed_ok && field_sent && sim.app == 25 && core_queried == 2);
  }
  puts("PASS simulated DP to DarkCore; mismatched returned core blocks factory field restore");
  assert(simulate(image, NULL, 0, 0));
  unsigned calls = sim.calls;
  assert(calls == 2759);
  for (unsigned i = 1; i <= calls; i++)
    assert(!simulate(image, NULL, i, 0) && sim.calls == i);
  for (unsigned i = 0; i <= BLOCKS; i++)
    assert(!simulate(image, NULL, 0, 19 + 2 * i));
  for (int k = 0; k < 2; k++) {
    assert(local_test());
    HANDLE g = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    assert(g != INVALID_HANDLE_VALUE);
    image[0xa011] ^= 1;
    assert(WriteFile(g, image, IMAGE_BYTES - k % 2, &n, NULL));
    CloseHandle(g);
    assert(!local_test());
    if (k == 0) {
      image[0xa011] ^= 1;
      g = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
      assert(WriteFile(g, image, IMAGE_BYTES, &n, NULL));
      CloseHandle(g);
    }
  }
  assert(DeleteFileW(file) && !local_test());
  profile = 0;
  assert(!local_test()); // No redistributable stock firmware in the package.
  memset(&sim, 0, sizeof sim);
  assert(!identity(mixed, no_delay));
  memset(image, 0xA5, sizeof image); // synthetic payload; transport only
  assert(rollback(1) == RUN_OK && sim.app == 25 && sim.acks == 1367);
  assert(rollback(2) == APP_ERROR && sim.app == 22);
  puts("PASS DarkCore 1.0 update, receipt+ARM replies, 2759 cuts, 1367 faults, "
       "malformed/missing "
       "BIN, simulated return, wrong identity");
}
