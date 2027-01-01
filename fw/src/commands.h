#ifndef ARMACCEL_COMMANDS_H
#define ARMACCEL_COMMANDS_H

#include <stdint.h>

extern uint8_t reset_cause;

void serve(void) __attribute__((noreturn));

#endif
