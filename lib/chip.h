#ifndef ARMACCEL_LIB_CHIP_H
#define ARMACCEL_LIB_CHIP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BOOT_REPLY 0xFF

uint8_t chip_locate(void);
void chip_power_on(void);
void chip_power_off(void);
void chip_select(void);

void spi_to_chip(void);
void spi_to_lcd(void);
void spi_frame(const uint8_t *tx, uint8_t *rx, size_t size);
uint8_t spi_exchange(uint8_t byte);

typedef enum { FAST_OK, FAST_FAILED, FAST_SILENT } fast_t;

bool fast_open(const uint8_t *cdb, bool in, size_t size);
fast_t fast_reply(uint8_t op);
bool fast_close(uint8_t op);

bool chip_wait_ready(uint8_t reply);
void chip_wait_ms(uint16_t ms);
extern bool chip_powered, chip_idle, chip_fast, chip_gcm, spi_for_bootloader;

#endif
