#pragma once
#include "../keyboard.h"
#include "../device/usb.h"
#include "../device/wire.h"
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define BIT(n) (1u << (n))
#define SYS(b) REG(0x40000000u + (b))
#define CLK(b) REG(0x40000200u + (b))
#define TIMER(b) REG(0x40051000u + (b))
#define PIN(id) REG(0x40004800u + 4u * (id))
#define GPIO(port, offset) REG(0x40004000u + 64u * (port) + (offset))
static inline void barrier(void) { __asm volatile("dmb" ::: "memory"); }
extern Keyboard keyboard;
extern uint32_t now;
void usb_start(void);
void usb_poll(void);
int command(const uint8_t *in, uint8_t *out);
void profile_start(void);
void select_slot(unsigned mode);
void control_disconnect(void);
void board_request_rate(uint8_t rate);
void scan_pause_save(void);
void scan_finish_save(void);
uint8_t scan_status(void);

uint32_t frame_count(void);
uint32_t lost_frames(void);

#include "../service/service.h"
#include "../rgb/light.h"
