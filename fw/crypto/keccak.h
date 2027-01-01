#ifndef ARMACCEL_KECCAK_H
#define ARMACCEL_KECCAK_H

#include <stdint.h>

#define KECCAK_STATE 200

void keccak_f1600(uint8_t state[KECCAK_STATE]);

#endif
