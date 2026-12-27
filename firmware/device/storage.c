#include "storage.h"
#define MAGIC 0x3143444bU
#define COMMIT 0x51af7e0dU
typedef union {
  struct {
    uint32_t magic, generation;
    Settings value;
    uint8_t reserved[8];
    uint32_t crc, commit;
  } f;
  uint32_t words[9];
} Record;
_Static_assert(sizeof(Record) == 36, "journal layout");
static uint32_t crc32(const Record *r) {
  const uint8_t *v = (const uint8_t *)r;
  uint32_t c = ~0u;
  for (unsigned i = 0; i < 28; ++i) {
    c ^= v[i];
    for (unsigned j = 0; j < 8; ++j)
      c = (c >> 1) ^ ((0u - (c & 1)) & 0xedb88320u);
  }
  return ~c;
}
static int read_record(const volatile Page *p, Record *r) {
  for (unsigned i = 0; i < 9; i++)
    r->words[i] = p->words[i];
  return r->f.magic == MAGIC && r->f.commit == COMMIT && r->f.generation &&
         valid_settings(&r->f.value) && crc32(r) == r->f.crc;
}
static int newest(const volatile Store *store, Record *r) {
  Record b;
  int a = read_record(&store->page[0], r);
  if (read_record(&store->page[1], &b) &&
      (!a || (int32_t)(b.f.generation - r->f.generation) > 0)) {
    *r = b;
    return 1;
  }
  return a ? 0 : -1;
}
uint32_t restore(const volatile Store *store, Settings *out) {
  Record r;
  if (newest(store, &r) < 0)
    return 0;
  *out = r.f.value;
  return r.f.generation;
}
int persist(volatile Store *store, const Settings *s) {
  if (!valid_settings(s))
    return 0;
  Record old, r = {0};
  int bank = newest(store, &old);
  if (bank >= 0) {
    unsigned diff = 0;
    for (unsigned i = 0; i < sizeof *s; i++)
      diff |= ((const uint8_t *)s)[i] ^ ((const uint8_t *)&old.f.value)[i];
    if (!diff)
      return 1;
  }
  r.f.magic = MAGIC;
  r.f.generation = bank < 0 ? 1 : old.f.generation + 1;
  if (!r.f.generation)
    r.f.generation = 1;
  r.f.value = *s;
  r.f.crc = crc32(&r);
  r.f.commit = COMMIT;
  // Program only the inactive bank; publish the commit word last.
  volatile Page *dst = &store->page[bank == 0];
  extern int program_page(volatile Page *, const uint32_t *);
  if (!program_page(dst, r.words))
    return 0;
  return read_record(dst, &old) && old.f.generation == r.f.generation;
}
