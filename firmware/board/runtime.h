#pragma once
#include <stdint.h>
// Minimal freestanding runtime for Cortex-M23 (no libc).
void __aeabi_memclr(void *dst, unsigned n) {
  volatile uint8_t *d = dst;
  while (n--)
    *d++ = 0;
}
void __aeabi_memclr4(void *dst, unsigned n) { __aeabi_memclr(dst, n); }
void __aeabi_memcpy(void *dst, const void *src, unsigned n) {
  volatile uint8_t *d = dst;
  const uint8_t *s = src;
  while (n--)
    *d++ = *s++;
}

void __aeabi_memcpy4(void *dst, const void *src, unsigned n) { __aeabi_memcpy(dst, src, n); }
