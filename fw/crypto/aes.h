#ifndef ARMACCEL_AES_H
#define ARMACCEL_AES_H

#include <stdbool.h>
#include <stdint.h>

#define AES_WORDS 4
#define AES_LONGEST_SCHEDULE 60

typedef struct {
  uint32_t column[256];
  uint8_t sbox[256];
  uint32_t schedule[AES_LONGEST_SCHEDULE];
  uint8_t rounds;
} aes_key_t;

void aes_expand(aes_key_t *key, const uint8_t *bytes, unsigned length);
void aes_prepare_decrypt(aes_key_t *key);
void aes_encrypt(const aes_key_t *key, uint32_t block[AES_WORDS]);
void aes_decrypt(const aes_key_t *key, uint32_t block[AES_WORDS]);

typedef struct {
  uint32_t multiple[16][AES_WORDS];
  uint32_t reduce[16];
} ghash_key_t;

void ghash_prepare(ghash_key_t *key, const uint32_t h[AES_WORDS]);
void ghash_block(const ghash_key_t *key, uint32_t state[AES_WORDS], const uint32_t block[AES_WORDS]);

#endif
