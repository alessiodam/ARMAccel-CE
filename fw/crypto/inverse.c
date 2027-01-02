#include "inner.h"

static inline uint32_t hide_from_optimizer(uint32_t value)
{
  asm volatile("" : "+r"(value));
  return value;
}

#define NOT(x) hide_from_optimizer((x) ^ 1)
#define GT(x, y) hide_from_optimizer(GT(x, y))
#include "int/i15_moddiv.c"

#define LONGEST_WORDS 26

void br_i15_modpow(uint16_t *x, const unsigned char *prime_minus_2, size_t length, const uint16_t *prime, uint16_t m0i,
                   uint16_t *divisor, uint16_t *unused)
{
  uint16_t work[3 * LONGEST_WORDS];
  size_t words = (prime[0] + 15) >> 4;
  uint32_t invertible;

  (void)prime_minus_2;
  (void)length;
  (void)unused;
  memcpy(divisor, x, (words + 1) * sizeof *x);
  br_i15_zero(x, prime[0]);
  x[1] = 1;
  invertible = br_i15_moddiv(x, divisor, prime, m0i, work);
  for (size_t i = 1; i <= words; i++) x[i] &= -invertible;
}
