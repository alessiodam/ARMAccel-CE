// The data that both chips share. The eZ80 program and the ARM kernel include this same file. Only use types with a
// fixed size here: an int is 3 bytes on the eZ80 and 4 bytes on the ARM.

#ifndef PRIMES_TYPES_H
#define PRIMES_TYPES_H

#include <stdint.h>

#define PRIMES_SHOWN 8

typedef struct {
  // In: count the primes below this number.
  uint32_t limit;
  // Out: the last primes found. The list wraps around, so it is not sorted.
  uint32_t largest[PRIMES_SHOWN];
} primes_t;

#endif
