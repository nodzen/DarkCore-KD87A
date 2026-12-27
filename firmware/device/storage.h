#ifndef DC_NATIVE_STORAGE_H
#define DC_NATIVE_STORAGE_H
#include "wire.h"
typedef struct {
  uint32_t words[128];
} Page;
typedef struct {
  Page page[2];
} Store;
// Newest complete record wins. No address from a client packet reaches storage.
uint32_t restore(const volatile Store *store, Settings *out);
int persist(volatile Store *store, const Settings *s);
#endif
