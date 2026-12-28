#include "board.h"
#include "../input/meter.h"
// M251/M252: slots 0/1 share EP0 address, separate buffers. Slots 2..5
// correspond to addresses 81/82/83/04. Single owner: foreground polls USBD.
#define USB(off) REG(0x400c0000u + (off))
#define EP(i, off) USB(0x500u + 16u * (i) + (off))
#define LEN(i) EP(i, 4)
#define CFG(i) EP(i, 8)
#define ACTION(i) EP(i, 12)
#define ATTR USB(0x10)
#define STATUS USB(4)
#define EVENT(i) BIT(16 + (i))
#define SETUPIF BIT(31)
#define SRAM(i) (*(volatile uint8_t *)(0x400c0100u + (i)))
static const uint16_t offset[] = {8, 72, 136, 168, 176, 208};
#define VENDOR_LEN (service_mode ? 64u : 32u)
static const uint16_t mode[] = {0x240, 0x220, 0x41, 0x42, 0x43, 0x24};
static Usb usb;
static uint32_t token[2];
static uint8_t req[9], reply[96], sent, total, need_zlp;
static uint8_t halted, vendor_busy; // outstanding reply, in remaining SOFs
static enum { IDLE, DATA_IN, DATA_OUT, STATUS_IN, STATUS_OUT } stage;
static void send(unsigned ep, const uint8_t *data, unsigned n) {
  for (unsigned i = 0; i < n; i++)
    SRAM(offset[ep] + i) = data[i];
  LEN(ep) = n;
}
static void cancel(unsigned ep) { ACTION(ep) = 1; }
static void init_slot(unsigned ep) {
  cancel(ep);
  ACTION(ep) = 0;
  EP(ep, 0) = ep == 5 ? offset[4] + VENDOR_LEN : offset[ep];
  CFG(ep) = mode[ep];
}
static void reset_bus(void) {
  control_disconnect();
  service_clear();
  usb = (Usb){0};
  hid_bus(&keyboard.hid, BUS_RESET);
  stage = IDLE;
  USB(8) = 0;
  USB(0x18) = 0;
  halted = vendor_busy = 0;
  for (unsigned i = 0; i < 6; i++)
    init_slot(i);
}
// M251BSP USBD_HID_Keyboard, crystal-less HIRC48. On loss of the USB
// reference restore factory trim; re-arm only on a subsequent host frame.
static uint32_t factory_trim;
static void sync_hirc(uint32_t flags) {
  unsigned error = SYS(0xf8) & 6;
  if (!error && (!(flags & BIT(4)) || (SYS(0xf0) & 3) == 1))
    return;
  SYS(0x100) = 0x59;
  SYS(0x100) = 0x16;
  SYS(0x100) = 0x88;
  if (error) {
    SYS(0x118) = factory_trim;
    SYS(0xf0) = 0;
    SYS(0xf8) = error;
  } else {
    SYS(0xf0) = (10u << 16) | BIT(10) | BIT(9) | 1;
  }
  SYS(0x100) = 0;
}
void usb_start(void) {
  factory_trim = SYS(0x118);
  USB(0x90) = 1;
  ATTR = 0x7d0;
  reset_bus();
  STATUS = 0x803f001f;
  USB(0) = 0x11f; // event flags enabled; NVIC IRQ53 stays disabled
  USB(0x90) = 0;
}
static void stall(void) {
  stage = IDLE;
  ACTION(0) = 2;
  ACTION(1) = 2;
}
static void more(void) {
  unsigned n = total - sent;
  if (!n && !need_zlp) {
    stage = STATUS_OUT;
    CFG(1) |= 128;
    LEN(1) = 0;
    return;
  }
  if (n > 64)
    n = 64;
  if (!n)
    need_zlp = 0;
  send(0, reply + sent, n);
  sent += n;
}
static int endpoint_request(void) {
  if (!keyboard.hid.configured || req[2] || req[3] || req[5] || req[7])
    return -1;
  unsigned i = 2;
  while (i < 6 && req[4] != (uint8_t)((mode[i] & 15) | (i == 5 ? 0 : 128)))
    ++i;
  if (i >= 6)
    return -1;
  if (req[0] == 130 && !req[1] && req[6] == 2) {
    reply[0] = !!(halted & BIT(i));
    reply[1] = 0;
    return 2;
  }
  if (req[0] != 2 || req[6] || (req[1] != 1 && req[1] != 3))
    return -1;
  if (req[1] == 3) {
    halted |= BIT(i);
    ACTION(i) = 2;
  } else {
    halted &= ~BIT(i);
    init_slot(i);
    if (i < 4 && keyboard.hid.ep[i - 2].busy) {
      Transfer *t = &keyboard.hid.ep[i - 2].active;
      send(i, t->payload.data, t->len);
    } else if (i == 4 && vendor_busy)
      LEN(4) = VENDOR_LEN;
    else if (i == 5 && !vendor_busy)
      LEN(5) = VENDOR_LEN;
  }
  return 0;
}
static void dispatch(unsigned bytes) {
  unsigned len = req[6] + 256u * req[7];
  Hid *h = &keyboard.hid;
  unsigned boot = h->boot;
  int n;
  // SET_ADDRESS becomes visible only on completion of the status packet.
  if (!req[0] && req[1] == 5) {
    Usb pending = usb;
    n = setup(&pending, h, req, bytes, reply);
  } else if ((req[0] & 0x7f) == 2)
    n = endpoint_request();
  else
    n = setup(&usb, h, req, bytes, reply);
  if (n < 0) {
    stall();
    return;
  }
  if (!req[0] && req[1] == 9) {
    control_disconnect();
    meter_clear();
    for (unsigned i = 2; i < 6; i++)
      init_slot(i);
    service_clear();
    halted = vendor_busy = 0;
    if (h->configured)
      LEN(5) = VENDOR_LEN;
  }
  if (h->boot != boot) {
    meter_clear();
    cancel(2);
  }
  CFG(0) |= 128;
  if (req[0] & 128) {
    stage = DATA_IN;
    sent = 0;
    total = n;
    need_zlp = (unsigned)n < len && !(n & 63);
    more();
  } else {
    stage = STATUS_IN;
    LEN(0) = 0;
  }
}
static void control(uint32_t flags) {
  if (flags & SETUPIF) {
    init_slot(0);
    init_slot(1);
    for (unsigned i = 0; i < 8; i++)
      req[i] = SRAM(i);
    if (!(req[0] & 128) && (req[6] || req[7])) {
      if (req[0] != 0x21 || req[1] != 9 || req[6] != 1 || req[7]) {
        stall();
        return;
      }
      stage = DATA_OUT;
      CFG(1) |= 128;
      LEN(1) = 1;
    } else
      dispatch(8);
    return;
  }
  if (flags & EVENT(0)) {
    if (stage == DATA_IN)
      more();
    else if (stage == STATUS_IN) {
      if (!req[0] && req[1] == 5)
        USB(8) = usb.address = req[2];
      stage = IDLE;
    }
  }
  if (flags & EVENT(1)) {
    if (stage == DATA_OUT && LEN(1) == 1) {
      req[8] = SRAM(offset[1]);
      dispatch(9);
    } else if (stage == STATUS_OUT && !LEN(1))
      stage = IDLE;
    else
      stall();
  }
}
static void vendor(uint32_t flags) {
  // A closed client or a missed IN completion must not lock out later GETs.
  // Cancel only the old reply. Never replay an operation (especially SAVE).
  if (vendor_busy && !(halted & BIT(4)) && (flags & BIT(4)) && !(flags & EVENT(4)) &&
      !--vendor_busy) {
    cancel(4);
    service_clear();
    if (!(halted & BIT(5)))
      LEN(5) = VENDOR_LEN;
  }
  if ((flags & EVENT(4)) && vendor_busy) {
    uint8_t next[64];
    if (service_mode && service_next(next)) {
      vendor_busy = 250;
      send(4, next, 64);
      return;
    }
    vendor_busy = 0;
    if (!(halted & BIT(5)))
      LEN(5) = VENDOR_LEN;
  }
  if ((flags & EVENT(5)) && !vendor_busy && !(halted & BIT(5))) {
    if (service_mode) {
      uint8_t request[64], answer[64];
      for (unsigned i = 0; i < 64; i++)
        request[i] = SRAM(offset[4] + 64 + i);
      if (LEN(5) == 64 && !(halted & BIT(4)) && service_request(request, answer)) {
        vendor_busy = 250;
        send(4, answer, 64);
      } else
        LEN(5) = 64;
      return;
    }
    uint8_t data[32], response[32];
    for (unsigned i = 0; i < 32; i++)
      data[i] = SRAM(offset[5] + i);
    if (LEN(5) == 32 && !(halted & BIT(4)) && command(data, response)) {
      vendor_busy = 250;
      send(4, response, 32);
    } else
      LEN(5) = VENDOR_LEN;
  }
}
// A host can restart traffic without a separately observed RESUMEIF. Never
// wake from retained VBUS alone or from a single/stale SOF. Require a real
// SETUP token or two consecutive frame numbers, including 2047 -> 0.
static unsigned wake_fn;
static int host_back(uint32_t flags) {
  if (!(USB(0x14) & 1)) {
    wake_fn = ~0u;
    return 0;
  }
  if (flags & SETUPIF)
    return 1;
  if (!(flags & BIT(4)))
    return 0;
  unsigned fn = USB(0x8c) & 2047u, prev = wake_fn;
  wake_fn = fn;
  return prev != ~0u && ((fn - prev) & 2047u) == 1;
}
#include "../usb/reconnect.h"
void usb_poll(void) {
  // INTSTS.USBIF (bit 1) is a global clear: it would also drop any
  // completion arriving between this read and the W1C write below.
  uint32_t flags = STATUS & 0x803f001du;
  // ATTR is live. Sample the bus state before clearing the W1C BUSIF flag.
  uint32_t bus_state = (flags & 1) ? USB(16) : 0;
  if (retry_state == PULLUP_OFF) {
    USB(4) = flags & ~2u;
    retry_poll();
    return;
  }
  // EPSTS2=0 is IN ACK. Snapshot before W1C and before servicing SOF.
  unsigned observed = 0;
  if (flags & EVENT(2)) {
    observed = REG(0xe000e018);
    if (USB(0x20) & 0xf00)
      observed = 0x1000000u;
  }
  // Routine setup traffic (including lock LEDs) must not reset measurements.
  if (meter_lease && (flags & 5))
    meter_clear();
  if (flags)
    STATUS = flags; // W1C only the observed events
  if (!service_mode) {
    if ((flags & 5) || (SYS(0xf8) & 6)) {
      phase_reset();
      light_stop();
    } else if ((flags & BIT(4)) && keyboard.hid.configured && !keyboard.hid.suspended) {
      light_sof();
      phase_sof();
    }
  }
  sync_hirc(flags);
  Hid *h = &keyboard.hid;
  if ((flags & 4) && !(USB(0x14) & 1)) {
    retry_state = IDLE_BUS;
    reset_bus();
    return;
  }
  if (flags & 1) {
    uint32_t a = bus_state;
    if (a & 1) {
      reset_bus();
      if (usb_resets < 255)
        ++usb_resets;
      retry_arm();
      flags &= SETUPIF;
    } else if (a & 2) {
      wake_fn = ~0u;
      service_clear();
      control_disconnect();
      hid_bus(h, SUSPEND);
      for (unsigned i = 2; i < 6; i++)
        cancel(i);
      vendor_busy = 0;
      if (!(flags & SETUPIF))
        return;
    } else if (a & 4) {
      if (h->suspended)
        flags &= SETUPIF;
      hid_bus(h, RESUME);
      if (h->configured && !(halted & BIT(5)))
        LEN(5) = VENDOR_LEN;
    }
  }
  if (h->suspended) {
    if (!host_back(flags))
      return;
    // The previous endpoints were cancelled at suspend. Do not interpret
    // stale completions as acknowledgements of the restarted transfers.
    flags &= SETUPIF;
    hid_bus(h, RESUME);
    if (h->configured && !(halted & BIT(5)))
      LEN(5) = VENDOR_LEN;
  }
  // Retire the old transfer before a simultaneous SET_PROTOCOL can replace it.
  for (unsigned i = 0; i < 2; i++)
    if (flags & EVENT(i + 2)) {
      int valid = hid_complete(h, i, token[i], now);
      if (valid && !i && meter_lease && observed < 0x1000000u)
        meter_ack(token[0], observed);
    }
  if (flags & (SETUPIF | EVENT(0) | EVENT(1))) {
    control(flags);
    // SET_CONFIGURATION reinitialises both vendor endpoints. An OUT flag
    // sampled before that setup belongs to the cancelled configuration.
    if ((flags & SETUPIF) && !req[0] && req[1] == 9 && stage == STATUS_IN)
      flags &= ~(EVENT(4) | EVENT(5));
  }
  if (!service_mode && (flags & SETUPIF) && !h->configured) {
    light_stop();
    phase_reset();
  }
  if (!h->configured) {
    // Count idle time, not total enumeration time. Do not interrupt an
    // active EP0 sequence, or rearm a spent retry on new control traffic.
    if (retry_state == ENUMERATING && (flags & (SETUPIF | EVENT(0) | EVENT(1))))
      retry_arm();
    else
      retry_poll();
  } else if (flags & SETUPIF) {
    retry_state = IDLE_BUS;
  }
  if (!h->configured)
    return;
  for (unsigned i = 0; i < 2; i++)
    if (!(halted & BIT(i + 2))) {
      const Transfer *t = hid_begin(h, i, now);
      if (t) {
        token[i] = t->token;
        send(i + 2, t->payload.data, t->len);
      }
    }
  // Arm pending keyboard/consumer reports before any expensive SAVE.
  vendor(flags);
}
