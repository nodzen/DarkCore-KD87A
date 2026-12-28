#pragma once
#include "../../firmware/device/wire.h"

// Factory rollback is pinned to the original, separately supplied DP image.
// The DarkCore descriptor provides integrity and compatibility, not a signature.
static const char dp_sha[] = "c9942fdffdeb5efe85748b8098b9d1632c7f6986d17f73795014b4ac31133cac";
struct image_info {
  uint32_t core;
  byte version[4];
  char sha[65];
};
static struct image_info target;
static char checked_sha[65];
static int checked_profile;

static int hash_image(byte hash[32], byte *data) {
  BCRYPT_ALG_HANDLE alg = NULL;
  if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0))
    return 0;
  BCRYPT_HASH_HANDLE ctx = NULL;
  int ok = 0;
  if (!BCryptCreateHash(alg, &ctx, NULL, 0, NULL, 0, 0)) {
    ok = !BCryptHashData(ctx, data, IMAGE_BYTES, 0) && !BCryptFinishHash(ctx, hash, 32, 0);
    BCryptDestroyHash(ctx);
  }
  BCryptCloseAlgorithmProvider(alg, 0);
  return ok;
}
static uint32_t word_at(const byte *data) {
  uint32_t v;
  memcpy(&v, data, 4);
  return v;
}
static int inspect_image(byte *data, int native, struct image_info *out) {
  byte hash[32];
  memset(out, 0, sizeof *out);
  if (!hash_image(hash, data))
    return 0;
  for (unsigned i = 0; i < 32; i++)
    sprintf(out->sha + 2 * i, "%02x", hash[i]);
  if (!native)
    return !strcmp(out->sha, dp_sha);
  const byte board[36] = "GK8110P RGB REV1.1";
  const byte protocols[] = {DN_VERSION, 1, sizeof(Settings), 0};
  const byte *meta = data + 0x9800;
  uint32_t length = word_at(meta + 20);
  unsigned span = !meta[13] && !meta[14] && meta[15] == 4 ? 0x6000 : 0x9800;
  if (memcmp(meta + 4, "DCKD87A1", 8) || !compatible(meta + 12) ||
      word_at(meta + 16) != TARGET_PDID || memcmp(meta + 24, protocols, sizeof protocols) ||
      memcmp(meta + 28, board, sizeof board) || length <= 320 || length > span || length % 4 ||
      word_at(data) != 0x20002000)
    return 0;
  for (unsigned i = 4; i < 320; i += 4) {
    uint32_t handler = word_at(data + i);
    if (!(handler & 1) || handler <= 320 || handler >= length)
      return 0;
  }
  for (unsigned i = length; i < 0xfe00; i++)
    if ((i < 0x9800 || i >= 0x9860) && data[i] != 0xff)
      return 0;
  uint32_t core = 0x811c9dc5u;
  for (unsigned i = 0; i < span; i += 4)
    core = (core ^ word_at(data + i)) * 16777619u;
  if (!core || core == UINT32_MAX || core != word_at(meta))
    return 0;
  byte expected[32];
  memcpy(expected, data + 0x9840, 32);
  memset(data + 0x9840, 0, 32);
  int valid = hash_image(hash, data) && !memcmp(hash, expected, 32);
  memcpy(data + 0x9840, expected, 32);
  if (!valid)
    return 0;
  memcpy(out->version, meta + 12, 4);
  out->core = core;
  return 1;
}
