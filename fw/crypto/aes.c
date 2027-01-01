#include <string.h>
#include "aes.h"

#define SBOX_SIZE 256
#define REDUCTION 0x1b
#define SCHEDULE_WORDS(rounds) ((unsigned)AES_WORDS * ((rounds) + 1))

static const uint8_t forward[SBOX_SIZE] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76, 0xca, 0x82, 0xc9,
    0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0, 0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f,
    0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15, 0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07,
    0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75, 0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3,
    0x29, 0xe3, 0x2f, 0x84, 0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58,
    0xcf, 0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8, 0x51, 0xa3,
    0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2, 0xcd, 0x0c, 0x13, 0xec, 0x5f,
    0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73, 0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88,
    0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb, 0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac,
    0x62, 0x91, 0x95, 0xe4, 0x79, 0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a,
    0xae, 0x08, 0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a, 0x70,
    0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e, 0xe1, 0xf8, 0x98, 0x11,
    0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf, 0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42,
    0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16,
};

static inline uint32_t rotate(uint32_t x, unsigned by)
{ return x << by | x >> (32 - by); }

static inline uint8_t twice(uint8_t x)
{ return x << 1 ^ (REDUCTION & -(x >> 7)); }

static uint32_t substitute(const uint8_t *sbox, uint32_t x)
{ return sbox[x & 0xFF] | sbox[x >> 8 & 0xFF] << 8 | sbox[x >> 16 & 0xFF] << 16 | (uint32_t)sbox[x >> 24] << 24; }

static void encrypt_tables(aes_key_t *key)
{
  memcpy(key->sbox, forward, sizeof key->sbox);
  for (unsigned i = 0; i < SBOX_SIZE; i++) {
    uint32_t s = forward[i], s2 = twice(s);
    key->column[i] = s2 | s << 8 | s << 16 | (s2 ^ s) << 24;
  }
}

static void decrypt_tables(aes_key_t *key)
{
  for (unsigned i = 0; i < SBOX_SIZE; i++) key->sbox[forward[i]] = i;
  for (unsigned i = 0; i < SBOX_SIZE; i++) {
    uint32_t s = key->sbox[i], s2 = twice(s), s4 = twice(s2), s8 = twice(s4);
    key->column[i] = (s8 ^ s4 ^ s2) | (s8 ^ s) << 8 | (s8 ^ s4 ^ s) << 16 | (s8 ^ s2 ^ s) << 24;
  }
}

void aes_expand(aes_key_t *key, const uint8_t *bytes, unsigned length)
{
  unsigned words = length / sizeof(uint32_t);
  uint32_t *w = key->schedule;
  uint8_t constant = 1;

  encrypt_tables(key);
  key->rounds = words + 6;
  memcpy(w, bytes, length);
  for (unsigned i = words; i < SCHEDULE_WORDS(key->rounds); i++) {
    uint32_t t = w[i - 1];

    if (i % words == 0) {
      t = substitute(key->sbox, rotate(t, 24)) ^ constant;
      constant = twice(constant);
    } else if (words > 6 && i % words == 4) t = substitute(key->sbox, t);
    w[i] = w[i - words] ^ t;
  }
}

void aes_prepare_decrypt(aes_key_t *key)
{
  uint32_t *w = key->schedule;
  unsigned last = AES_WORDS * key->rounds;
  uint8_t sbox[SBOX_SIZE];

  memcpy(sbox, key->sbox, sizeof sbox);
  decrypt_tables(key);
  for (unsigned i = AES_WORDS; i < last; i++) {
    uint32_t t = substitute(sbox, w[i]);
    w[i] = key->column[t & 0xFF] ^ rotate(key->column[t >> 8 & 0xFF], 8) ^ rotate(key->column[t >> 16 & 0xFF], 16) ^
           rotate(key->column[t >> 24], 24);
  }
}

#define MIX(a, b, c, d)                                                                                                \
  (t[(a) & 0xFF] ^ rotate(t[(b) >> 8 & 0xFF], 8) ^ rotate(t[(c) >> 16 & 0xFF], 16) ^ rotate(t[(d) >> 24], 24))
#define LAST(a, b, c, d)                                                                                               \
  (s[(a) & 0xFF] | s[(b) >> 8 & 0xFF] << 8 | s[(c) >> 16 & 0xFF] << 16 | (uint32_t)s[(d) >> 24] << 24)

void aes_encrypt(const aes_key_t *key, uint32_t block[AES_WORDS])
{
  const uint32_t *t = key->column, *w = key->schedule;
  const uint8_t *s = key->sbox;
  uint32_t a = block[0] ^ w[0], b = block[1] ^ w[1], c = block[2] ^ w[2], d = block[3] ^ w[3];

  for (unsigned round = key->rounds; --round;) {
    uint32_t e, f, g;

    w += AES_WORDS;
    e = MIX(a, b, c, d) ^ w[0];
    f = MIX(b, c, d, a) ^ w[1];
    g = MIX(c, d, a, b) ^ w[2];
    d = MIX(d, a, b, c) ^ w[3];
    a = e, b = f, c = g;
  }
  w += AES_WORDS;
  block[0] = LAST(a, b, c, d) ^ w[0];
  block[1] = LAST(b, c, d, a) ^ w[1];
  block[2] = LAST(c, d, a, b) ^ w[2];
  block[3] = LAST(d, a, b, c) ^ w[3];
}

void aes_decrypt(const aes_key_t *key, uint32_t block[AES_WORDS])
{
  const uint32_t *t = key->column, *w = key->schedule + AES_WORDS * key->rounds;
  const uint8_t *s = key->sbox;
  uint32_t a = block[0] ^ w[0], b = block[1] ^ w[1], c = block[2] ^ w[2], d = block[3] ^ w[3];

  for (unsigned round = key->rounds; --round;) {
    uint32_t e, f, g;

    w -= AES_WORDS;
    e = MIX(a, d, c, b) ^ w[0];
    f = MIX(b, a, d, c) ^ w[1];
    g = MIX(c, b, a, d) ^ w[2];
    d = MIX(d, c, b, a) ^ w[3];
    a = e, b = f, c = g;
  }
  w -= AES_WORDS;
  block[0] = LAST(a, d, c, b) ^ w[0];
  block[1] = LAST(b, a, d, c) ^ w[1];
  block[2] = LAST(c, b, a, d) ^ w[2];
  block[3] = LAST(d, c, b, a) ^ w[3];
}
