#pragma once
#include <wchar.h>
// A diagnostic may bind to a fresh port only outside a pending operation.
// Never rebind on recovery, re-enumeration, or re-check after an error.
static inline int new_binding(int action, int pending) { return !action && !pending; }
static int same_route(unsigned count, int first, int reenumerated, const wchar_t *where,
                      const wchar_t *name, const wchar_t *port, const wchar_t *path) {
  if (count != 1 || !where[0] || !name[0])
    return 0;
  if (first)
    return !reenumerated;
  // After entering the loader, Windows may assign another HID path to
  // the returned firmware. The physical port must still match exactly.
  return !wcscmp(where, port) && (reenumerated || !wcscmp(name, path));
}
