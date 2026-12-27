#pragma once
// Foreground only. Never cycle a configured/sleeping keyboard, or service/ISP.
// VBUS can be present through a BIOS handoff. If a reset never leads to a
// configuration, simulate ONE replug. Only a new configuration renews it.
enum { IDLE_BUS, ENUMERATING, PULLUP_OFF, RETRIED };
static unsigned retry_state, elapsed_usb, previous_usb;
uint8_t usb_retries, usb_resets; // diagnostic counts since power-up, saturating
static void retry_arm(void) {
  if (service_mode || retry_state >= PULLUP_OFF)
    return;
  retry_state = ENUMERATING;
  previous_usb = REG(0xe000e018);
  elapsed_usb = 0;
}
static void retry_poll(void) {
  if (retry_state != ENUMERATING && retry_state != PULLUP_OFF)
    return;
  unsigned now_usb = REG(0xe000e018);
  elapsed_usb += (previous_usb - now_usb) & 0xffffffu;
  previous_usb = now_usb;
  if (retry_state == PULLUP_OFF) {
    if (elapsed_usb >= 48000u * 150) {
      retry_state = RETRIED;
      // Return the controller to address zero before asserting D+.
      reset_bus();
      ATTR = 0x7d0;
      if (usb_retries < 255)
        ++usb_retries;
    }
    return;
  }
  if (elapsed_usb < 48000u * 2000)
    return;
  if (keyboard.hid.configured || !(USB(20) & 1)) {
    retry_state = IDLE_BUS;
    return;
  }
  if (USB(4) & (BIT(31) | BIT(1) | 1))
    return;     // defer rather than interrupt a control packet
  ATTR = 0x6d0; // DPPUEN cleared, PHY and byte addressing unchanged
  retry_state = PULLUP_OFF;
  elapsed_usb = 0;
}
