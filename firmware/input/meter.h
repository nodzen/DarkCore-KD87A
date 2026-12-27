#pragma once
#include "../device/latency.h"
extern unsigned meter_lease;
extern uint32_t sample_clock[4][17];
void meter_frame(unsigned slot, const Samples *frame);
void meter_ack(unsigned token, unsigned at);
void meter_clear(void);
void meter_reply(unsigned op, uint8_t *out);
