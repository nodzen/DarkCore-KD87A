#pragma once
#include "../device/wire.h"
void solid_plan(const uint8_t levels[3], uint8_t out[28]);
// Only the matrix ISR unmasks outputs, and only after sampling the inputs.
void light_park(void);
void light_init(void);
void light_update_locks(void);
void light_set(const Settings *s);
void light_blank(void);
void light_slot(unsigned col, unsigned elapsed);
void light_stop(void);
void light_sof(void);
void phase_sof(void);
void phase_reset(void);
unsigned phase_flags(void);
