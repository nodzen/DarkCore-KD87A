#pragma once
#include "../rgb/effects.h"
typedef struct {
  uint32_t words[128];
} Page;
typedef struct {
  Page page[2];
} Store;
typedef struct {
  Settings settings;
  Effect slots[FX_SLOTS];
} Profile;
enum { RECORD_WORDS = 4 + sizeof(Profile) / 4 };
uint32_t restore(const volatile Store *store, Profile *out);
uint32_t persist(volatile Store *store, const Profile *s);
