#include "inner.h"

#define WORD_BITS 15
#define WORD_MASK 0x7FFF

void br_ecdsa_i15_bits2int(uint16_t *x, const void *src, size_t len, uint32_t ebitlen)
{
  const uint8_t *from = src;
  uint32_t bits = 0;
  unsigned held = 0, word = 1;

  br_i15_zero(x, ebitlen);
  while (len--) {
    bits |= (uint32_t)from[len] << held;
    held += 8;
    if (held < WORD_BITS) continue;
    x[word++] = bits & WORD_MASK;
    bits >>= WORD_BITS;
    held -= WORD_BITS;
  }
  if (held) x[word] = bits;
}
