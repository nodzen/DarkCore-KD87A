#include "board.h"
#include "version.h"
#include "../scheduler/diag.h"
#include "../device/storage.h"
#include "../input/meter.h"
static Settings current;
static uint32_t generation;
static volatile Store *const pages = (volatile Store *)0x9c00;
static int apply(const Settings *s) {
  if (!valid_settings(s))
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
  light_set(s);
  current = *s;
  return 1;
}
void profile_start(void) {
  current = (Settings){.down = 2, .up = 2};
  current.rate = SCAN_2K;
  Settings s;
  uint32_t n = restore(pages, &s);
  if (n && apply(&s))
    generation = n;
}
int command(const uint8_t *in, uint8_t *out) {
  if (in[0] != 'D' || in[1] != 'N' || in[2] != DN_VERSION || in[5] || in[31] != dn_crc(in))
    return 0;
  unsigned op = in[3];
  if (op < DN_GET || op > DN_INFO)
    return 0;
  for (unsigned i = op == DN_APPLY ? 6 + sizeof(Settings) : 6; i < 31; i++)
    if (in[i])
      return 0;
  if (op == DN_APPLY || op == DN_SAVE)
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
    // A valid request must also receive a definite reply on FMC failure.
    // A later GET reports the live profile, not proof of persistence.
    if (!persist(pages, &current)) {
      error = 1;
    } else {
      Settings check;
      uint32_t next = restore(pages, &check);
      if (!next) {
        error = 2;
      } else {
        for (unsigned i = 0; i < sizeof check; i++)
          if (((uint8_t *)&check)[i] != ((uint8_t *)&current)[i])
            error = 2;
        if (!error)
          generation = next;
      }
    }
  }
  for (unsigned i = 0; i < 31; i++)
    out[i] = i < 5 ? in[i] : 0;
  out[3] |= 128;
  out[5] = error;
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
