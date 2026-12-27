#pragma once
#include <stdint.h>
extern unsigned service_mode;
int service_start(void);
void service_clear(void);
int service_request(const uint8_t *p, uint8_t *reply);
int service_next(uint8_t *reply);
int store_identity(const uint32_t *record);
void request_loader(void);
