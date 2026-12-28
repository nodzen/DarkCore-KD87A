#pragma once
static Settings stored;
static Effect memory[FX_SLOTS], draft;
static int onboard;
static int slot_request(unsigned op, const uint8_t *data, unsigned size, uint8_t *result) {
  uint8_t reply[32];
  if (!connected || !request(op, data, size, reply))
    return 0;
  if (result)
    memcpy(result, reply + 6, FX_CHUNK);
  return 1;
}
static int read_slot(unsigned slot, Effect *e) {
  for (uint8_t n = 0; n < FX_PARTS; n++)
    if (!slot_request(DN_SLOT, (uint8_t[]){slot, n}, 2, (uint8_t *)e + n * FX_CHUNK))
      return 0;
  return valid_effect(e);
}
static int read_memory(void) {
  uint8_t data[FX_CHUNK];
  if (!exchange(DN_INFO, NULL) || !exchange(DN_GET, NULL) || !exchange(DN_STATS, NULL) ||
      !slot_request(DN_SLOT, (uint8_t[]){0, 0}, 2, data))
    return 0;
  memcpy(&stored, data, sizeof stored);
  if (!valid_settings(&stored))
    return 0;
  for (unsigned i = 0; i < FX_SLOTS; i++)
    if (!read_slot(i + 1, &memory[i]))
      return 0;
  return stored.light <= LIGHT_STATIC || memory[stored.light - 2].count;
}
static int supports_motion(void) { return !onboard || bound_identity[1] || bound_identity[2]; }
static int upload_slot(unsigned slot, const Effect *e, int preview) {
  if ((e->motion && !supports_motion()) || !onboard || !slot || slot > FX_SLOTS ||
      !valid_effect(e) || !exchange(DN_INFO, NULL))
    return 0;
  for (uint8_t n = 0; n < FX_PARTS; n++) {
    uint8_t data[22] = {slot, n};
    memcpy(data + 2, (const uint8_t *)e + n * FX_CHUNK, FX_CHUNK);
    if (!slot_request(DN_STAGE, data, sizeof data, NULL))
      return 0;
  }
  uint32_t check = record_crc(e, sizeof *e);
  uint8_t commit[5] = {slot};
  memcpy(commit + 1, &check, 4);
  if (preview)
    return slot_request(DN_PREVIEW, commit, sizeof commit, NULL);
  return slot_request(DN_COMMIT, commit, sizeof commit, NULL) &&
         read_slot(slot, &memory[slot - 1]) && !memcmp(e, &memory[slot - 1], sizeof *e);
}

static int write_slot(unsigned slot, const Effect *e) { return upload_slot(slot, e, 0); }
static const Effect presets[] = {
    {L"Rainbow",
     6,
     MOTION(FX_WAVE) | 1,
     {{{255, 0, 0}, 40, 1},
      {{255, 170, 0}, 40, 1},
      {{0, 255, 30}, 40, 1},
      {{0, 220, 255}, 40, 1},
      {{0, 20, 255}, 40, 1},
      {{180, 0, 255}, 40, 1}}},
    {L"Breath", 2, 0, {{{0, 225, 180}, 90, 2}, {{0, 0, 0}, 90, 2}}},
    {L"Aurora",
     4,
     MOTION(FX_MIRROR) | 1,
     {{{12, 35, 110}, 120, 2},
      {{0, 225, 145}, 80, 2},
      {{0, 129, 230}, 95, 2},
      {{160, 22, 225}, 130, 2}}},
    {L"Embers",
     5,
     MOTION(FX_TWINKLE),
     {{{180, 17, 0}, 30, 2},
      {{255, 107, 5}, 14, 2},
      {{255, 32, 1}, 31, 2},
      {{120, 9, 0}, 25, 2},
      {{255, 48, 3}, 20, 2}}},
    {L"Pulse",
     4,
     0,
     {{{255, 30, 66}, 10, 2}, {{10, 0, 5}, 7, 2}, {{240, 0, 40}, 18, 2}, {{0, 0, 0}, 40, 0}}},
    {L"Stripes",
     4,
     MOTION(FX_BARS) | 4,
     {{{30, 220, 255}, 35, FX_LINEAR},
      {{12, 15, 50}, 35, FX_LINEAR},
      {{255, 25, 114}, 35, FX_LINEAR},
      {{12, 15, 50}, 35, FX_LINEAR}}},
    {L"Comet", 2, MOTION(FX_COMET), {{{235, 255, 255}, 35, 1}, {{0, 100, 255}, 60, 2}}},
    {L"Neon",
     4,
     MOTION(FX_GRADIENT),
     {{{255, 20, 180}, 35, 1},
      {{90, 0, 255}, 35, 1},
      {{0, 255, 255}, 35, 1},
      {{255, 144, 0}, 35, 1}}},
    {L"Sunset",
     4,
     0,
     {{{255, 130, 15}, 110, 1},
      {{255, 50, 85}, 90, 1},
      {{105, 12, 170}, 130, 1},
      {{42, 7, 84}, 100, 1}}},
};
static void effect_name(wchar_t name[10], const Effect *e) {
  memcpy(name, e->name, sizeof e->name);
  name[9] = 0;
}
// File exchange never starts playback or writes to the board.
static int effect_file(const wchar_t *path, int save) {
  struct {
    char magic[4];
    Effect effect;
    uint32_t crc;
  } file = {{'D', 'C', 'F', '1'}, draft, record_crc(&draft, sizeof draft)};
  FILE *f = _wfopen(path, save ? L"wb" : L"rb");
  if (!f)
    return 0;
  int ok = save ? fwrite(&file, sizeof file, 1, f) == 1
                : fread(&file, sizeof file, 1, f) == 1 && fgetc(f) == EOF && !ferror(f) &&
                      !memcmp(file.magic, "DCF1", 4) && file.effect.count &&
                      valid_effect(&file.effect) &&
                      record_crc(&file.effect, sizeof file.effect) == file.crc;
  if (fclose(f))
    return 0;
  if (ok && !save)
    draft = file.effect;
  return ok;
}
