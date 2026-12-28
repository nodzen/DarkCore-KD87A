#include "board.h"
#include "version.h"
#include "../scheduler/diag.h"
#include "../device/storage.h"
#include "../input/meter.h"
static Settings current;
static Profile saved;
static Effect staging;
static unsigned writing, part;
static const Settings defaults = {.rate = SCAN_2K, .down = 2, .up = 2};
static uint32_t generation;
static volatile Store *const pages = (volatile Store *)0x9c00;
static int apply(const Settings *s) {
  if (!valid_settings(s) || (s->light > LIGHT_STATIC && !saved.slots[s->light - 2].count))
    return 0;
  InputProfile p = {s->down, s->up, {s->socd[0], s->socd[1], s->socd[2]}};
  if (s->quick_wasd != current.quick_wasd || s->down != current.down || s->up != current.up ||
      s->socd[0] != current.socd[0] || s->socd[1] != current.socd[1] ||
      s->socd[2] != current.socd[2]) {
    if (!keyboard_profile(&keyboard, p))
      return 0;
    keyboard.filter.quick_wasd = s->quick_wasd;
  }
  board_request_rate(s->rate);
  effects_select(s, saved.slots);
  current = *s;
  return 1;
}
void profile_start(void) {
  current = saved.settings = defaults;
  generation = restore(pages, &saved);
  apply(&saved.settings);
}
void select_slot(unsigned mode) {
  if (mode < LIGHT_STATIC || mode > LIGHT_LAST || current.rate != SCAN_1K ||
      (phase_flags() & 5) != 1 || (mode > LIGHT_STATIC && !saved.slots[mode - 2].count))
    return;
  current.light = mode;
  if (!current.brightness)
    current.brightness = 50;
  effects_select(&current, saved.slots);
}
void control_disconnect(void) {
  writing = 0;
  effects_cancel_preview();
}
// Slot writes commit only that slot, never an unsaved input profile.
static unsigned save_profile(void) {
  uint32_t written = persist(pages, &saved);
  generation = written ? written : restore(pages, &saved);
  if (!generation) {
    saved = (Profile){0};
    saved.settings = defaults;
  }
  if (current.light > LIGHT_STATIC && !saved.slots[current.light - 2].count)
    current.light = LIGHT_STATIC;
  effects_select(&current, saved.slots);
  return !written;
}
static unsigned effect_command(unsigned op, const uint8_t *p, uint8_t *out) {
  unsigned slot = p[0], chunk = p[1];
  if (op == DN_RGB)
    return !effects_rgb(p);
  if (slot > FX_SLOTS)
    return 1;
  if (op == DN_SLOT) {
    if (chunk >= FX_PARTS || (!slot && chunk))
      return 1;
    if (!slot) {
      for (unsigned i = 0; i < sizeof(Settings); i++)
        out[i] = ((uint8_t *)&saved.settings)[i];
    } else {
      const uint8_t *src = (const uint8_t *)&saved.slots[slot - 1];
      for (unsigned i = 0; i < FX_CHUNK; i++)
        out[i] = src[chunk * FX_CHUNK + i];
    }
    out[20] = saved.settings.light;
    return 0;
  }
  if (!slot)
    return 1;
  if (op == DN_STAGE) {
    if (!chunk) {
      writing = slot;
      part = 0;
    }
    if (slot != writing || chunk != part || chunk >= FX_PARTS) {
      writing = 0;
      return 1;
    }
    for (unsigned i = 0; i < FX_CHUNK; i++)
      ((uint8_t *)&staging)[chunk * FX_CHUNK + i] = p[2 + i];
    part++;
    return 0;
  }
  int complete = writing == slot && part == FX_PARTS;
  writing = 0;
  if (!complete || !valid_effect(&staging) ||
      (!staging.count && (current.light == slot + 1 || saved.settings.light == slot + 1)))
    return 1;
  uint32_t crc = record_crc(&staging, sizeof staging);
  for (unsigned i = 0; i < 4; i++)
    if (p[i + 1] != (uint8_t)(crc >> (8 * i)))
      return 1;
  if (op == DN_PREVIEW)
    return !effects_preview(&staging);
  saved.slots[slot - 1] = staging;
  return save_profile();
}
int command(const uint8_t *in, uint8_t *out) {
  if (in[0] != 'D' || in[1] != 'N' || in[2] != DN_VERSION || in[5] || in[31] != dn_crc(in))
    return 0;
  unsigned op = in[3];
  if (op < DN_GET || op > DN_PREVIEW)
    return 0;
  unsigned size = op == DN_APPLY                        ? sizeof(Settings)
                  : op == DN_SLOT                       ? 2
                  : op == DN_STAGE                      ? 22
                  : op == DN_COMMIT || op == DN_PREVIEW ? 5
                  : op == DN_RGB                        ? 4
                                                        : 0;
  for (unsigned i = 6 + size; i < 31; i++)
    if (in[i])
      return 0;
  if (op == DN_APPLY || op == DN_SAVE || op == DN_COMMIT)
    meter_clear();
  if (op == DN_APPLY) {
    Settings s;
    for (unsigned i = 0; i < sizeof s; i++)
      ((uint8_t *)&s)[i] = in[i + 6];
    if (!apply(&s))
      return 0;
  }
  unsigned error = 0;
  if (op == DN_SAVE) {
    saved.settings = current;
    error = save_profile();
  }
  for (unsigned i = 0; i < 31; i++)
    out[i] = i < 5 ? in[i] : 0;
  out[3] |= 128;
  out[5] = error;
  if (op >= DN_SLOT) {
    out[5] = effect_command(op, in + 6, out + 6);
  } else {
    for (unsigned i = 0; i < sizeof current; i++)
      out[6 + i] = ((uint8_t *)&current)[i];
    for (unsigned i = 0; i < 4; i++)
      out[6 + sizeof(Settings) + i] = generation >> (8 * i);
    if (op == DN_INFO) {
      // Identify without exposing profile contents or starting a measurement.
      const uint8_t version[] = {DC_PARTS};
      uint32_t code = REG(0x9800), chip = SYS(0);
      for (unsigned i = 6; i < 27; ++i)
        out[i] = 0;
      for (unsigned i = 0; i < 4; ++i) {
        out[6 + i] = version[i];
        out[10 + i] = code >> (8 * i);
        out[14 + i] = chip >> (8 * i);
      }
    } else if (op >= DN_LATENCY)
      meter_reply(op, out);
    else if (op >= DN_HEALTH)
      diagnostic(op, out);
  }
  out[27] = 'D';
  out[28] = 'C';
  if (op == DN_STATS) {
    uint32_t waits = compensated;
    out[6] = RECOVERY_TAG;
    out[7] = usb_resets;
    out[8] = usb_retries;
    for (unsigned i = 0; i < 4; ++i)
      out[9 + i] = waits >> (8 * i);
    uint32_t frames = frame_count(), lost = lost_frames();
    for (unsigned i = 0; i < 4; i++) {
      out[13 + i] = frames >> (8 * i);
      out[17 + i] = lost >> (8 * i);
    }
    out[21] = phase_flags();
    extern volatile uint8_t scan_causes;
    out[22] = scan_causes;
  }
  out[29] = 1;
  out[30] = scan_status();
  out[31] = dn_crc(out);
  return 1;
}
