#include "aes.h"

#define NIBBLES_PER_WORD 8
#define TOP_BIT 8
#define POLYNOMIAL 0xE1000000u

static void halve(uint32_t v[AES_WORDS])
{
  uint32_t carry = POLYNOMIAL & -(v[3] & 1);

  v[3] = v[3] >> 1 | v[2] << 31;
  v[2] = v[2] >> 1 | v[1] << 31;
  v[1] = v[1] >> 1 | v[0] << 31;
  v[0] = v[0] >> 1 ^ carry;
}

static uint32_t reduction(uint32_t dropped)
{
  uint32_t v[AES_WORDS] = {0, 0, 0, dropped};

  for (unsigned i = 0; i < 4; i++) halve(v);
  return v[0];
}

void ghash_prepare(ghash_key_t *key, const uint32_t h[AES_WORDS])
{
  uint32_t v[AES_WORDS];

  for (unsigned i = 0; i < AES_WORDS; i++) {
    key->multiple[0][i] = 0;
    v[i] = __builtin_bswap32(h[i]);
  }
  for (unsigned bit = TOP_BIT; bit; bit >>= 1, halve(v))
    for (unsigned i = 0; i < AES_WORDS; i++) key->multiple[bit][i] = v[i];
  for (unsigned bit = 2; bit <= TOP_BIT; bit <<= 1)
    for (unsigned low = 1; low < bit; low++)
      for (unsigned i = 0; i < AES_WORDS; i++)
        key->multiple[bit + low][i] = key->multiple[bit][i] ^ key->multiple[low][i];
  for (unsigned i = 0; i < 16; i++) key->reduce[i] = reduction(i);
}

void ghash_block(const ghash_key_t *key, uint32_t state[AES_WORDS], const uint32_t block[AES_WORDS])
{
  uint32_t a = 0, b = 0, c = 0, d = 0;

  for (unsigned word = AES_WORDS; word--;) {
    uint32_t x = __builtin_bswap32(state[word] ^ block[word]);

    for (unsigned i = 0; i < NIBBLES_PER_WORD; i++, x >>= 4) {
      const uint32_t *m = key->multiple[x & 15];
      uint32_t dropped = key->reduce[d & 15];

      d = (d >> 4 | c << 28) ^ m[3];
      c = (c >> 4 | b << 28) ^ m[2];
      b = (b >> 4 | a << 28) ^ m[1];
      a = a >> 4 ^ dropped ^ m[0];
    }
  }
  state[0] = __builtin_bswap32(a);
  state[1] = __builtin_bswap32(b);
  state[2] = __builtin_bswap32(c);
  state[3] = __builtin_bswap32(d);
}
