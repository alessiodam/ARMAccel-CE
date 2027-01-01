// This file runs on the ARM chip, not on the eZ80. There is no C library and no screen here.

#include "primes_types.h"

static int is_prime(uint32_t number)
{
  if (number % 2 == 0) return number == 2;
  for (uint32_t divisor = 3; divisor * divisor <= number; divisor += 2)
    if (number % divisor == 0) return 0;
  return number > 1;
}

// Every kernel starts at a function called kernel. It gets a pointer to the data that the program placed in the
// chip's memory, and returns one 32-bit number. Larger results go into that data.
uint32_t kernel(primes_t *job)
{
  uint32_t count = 0;

  for (uint32_t number = 2; number < job->limit; number++)
    if (is_prime(number)) job->largest[count++ % PRIMES_SHOWN] = number;
  return count;
}
