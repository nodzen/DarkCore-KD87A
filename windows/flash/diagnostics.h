#pragma once
// Single worker, one transfer at a time. Never log payload bytes or field 15.
static struct {
  DWORD code, count, budget;
  const char *result;
} usb_io;
static void usb_result(const char *result, DWORD code, DWORD count, DWORD budget) {
  usb_io.result = result;
  usb_io.code = code;
  usb_io.count = count;
  usb_io.budget = budget;
}
