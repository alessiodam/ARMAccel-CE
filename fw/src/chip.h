#ifndef ARMACCEL_CHIP_H
#define ARMACCEL_CHIP_H

#include <stdbool.h>
#include <stdint.h>
#include <samd21e18a.h>

void clock_init(void);
void clock_to(uint16_t id);

void failsafe_arm(void);
void failsafe_disarm(void);
void failsafe_poll(void);
void watchdog(bool on);
void enter_bootloader(void) __attribute__((noreturn));

void spi_init(void);
unsigned spi_recv(uint8_t *to, unsigned size);
void spi_send(const uint8_t *from, unsigned size);
void spi_ready(uint8_t reply);

void wipe(volatile void *from, volatile void *to);
void wipe_stack(void);

#endif
