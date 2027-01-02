#include <string.h>
#include "keccak.h"

#define WORDS (KECCAK_STATE / 4)
#define LOW_HALF 0xFFFFu

void keccak_permute(uint32_t state[WORDS]);

static inline uint32_t swap_bits(uint32_t x, uint32_t mask, unsigned by)
{
  uint32_t t = (x ^ x >> by) & mask;

  return x ^ t ^ t << by;
}

static inline uint32_t separate(uint32_t x)
{
  x = swap_bits(x, 0x22222222, 1);
  x = swap_bits(x, 0x0C0C0C0C, 2);
  x = swap_bits(x, 0x00F000F0, 4);
  return swap_bits(x, 0x0000FF00, 8);
}

static inline uint32_t merge(uint32_t x)
{
  x = swap_bits(x, 0x0000FF00, 8);
  x = swap_bits(x, 0x00F000F0, 4);
  x = swap_bits(x, 0x0C0C0C0C, 2);
  return swap_bits(x, 0x22222222, 1);
}

void keccak_f1600(uint8_t state[KECCAK_STATE])
{
  uint32_t a[WORDS];

  memcpy(a, state, sizeof a);
  for (unsigned i = 0; i < WORDS; i += 2) {
    uint32_t low = separate(a[i]), high = separate(a[i + 1]);

    a[i] = (low & LOW_HALF) | high << 16;
    a[i + 1] = low >> 16 | (high & ~LOW_HALF);
  }
  keccak_permute(a);
  for (unsigned i = 0; i < WORDS; i += 2) {
    uint32_t even = a[i], odd = a[i + 1];

    a[i] = merge((even & LOW_HALF) | odd << 16);
    a[i + 1] = merge(even >> 16 | (odd & ~LOW_HALF));
  }
  memcpy(state, a, sizeof a);
}
