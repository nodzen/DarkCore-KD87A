#include "storage.h"
#define MAGIC 0x3243444bU
#define COMMIT 0x51af7e0dU
typedef union {
  struct {
    uint32_t magic, generation;
    Profile value;
    uint32_t crc, commit;
  } f;
  uint32_t words[RECORD_WORDS];
} Record;
_Static_assert(sizeof(Record) == RECORD_WORDS * 4 && sizeof(Record) <= sizeof(Page),
               "journal layout");
// Foreground only. Keep the large scratch records off the IRQ stack.
static Record old, scratch;
static int valid_profile(const Profile *p) {
  const Settings *s = &p->settings;
  if (!valid_settings(s) || (s->light > LIGHT_STATIC && !p->slots[s->light - 2].count))
    return 0;
  for (unsigned i = 0; i < FX_SLOTS; i++)
    if (!valid_effect(&p->slots[i]))
      return 0;
  return 1;
}
static uint32_t checksum(const Record *r) { return record_crc(r, sizeof *r - 8); }
static int read_record(const volatile Page *p, Record *r) {
  for (unsigned i = 0; i < RECORD_WORDS; i++)
    r->words[i] = p->words[i];
  return r->f.magic == MAGIC && r->f.commit == COMMIT && r->f.generation &&
         valid_profile(&r->f.value) && checksum(r) == r->f.crc;
}
static int newest(const volatile Store *store) {
  int a = read_record(&store->page[0], &old);
  if (read_record(&store->page[1], &scratch) &&
      (!a || (int32_t)(scratch.f.generation - old.f.generation) > 0)) {
    old = scratch;
    return 1;
  }
  return a ? 0 : -1;
}
uint32_t restore(const volatile Store *store, Profile *out) {
  if (newest(store) < 0)
    return 0;
  *out = old.f.value;
  return old.f.generation;
}
uint32_t persist(volatile Store *store, const Profile *s) {
  if (!valid_profile(s))
    return 0;
  int bank = newest(store);
  if (bank >= 0) {
    unsigned diff = 0;
    for (unsigned i = 0; i < sizeof *s; i++)
      diff |= ((const uint8_t *)s)[i] ^ ((const uint8_t *)&old.f.value)[i];
    if (!diff)
      return old.f.generation;
  }
  scratch.f.magic = MAGIC;
  scratch.f.generation = bank < 0 ? 1 : old.f.generation + 1;
  if (!scratch.f.generation)
    scratch.f.generation = 1;
  scratch.f.value = *s;
  scratch.f.crc = checksum(&scratch);
  scratch.f.commit = COMMIT;
  volatile Page *dst = &store->page[bank == 0];
  extern int program_page(volatile Page *, const uint32_t *);
  if (!program_page(dst, scratch.words))
    return 0;
  return read_record(dst, &old) && old.f.generation == scratch.f.generation &&
                 old.f.crc == scratch.f.crc
             ? old.f.generation
             : 0;
}
