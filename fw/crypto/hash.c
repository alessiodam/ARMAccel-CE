#include <string.h>
#include "crypto.h"
#include "keccak.h"
#include "bearssl.h"

#define SHA256_STATE 32
#define SHA256_BLOCK 64
#define SHA512_STATE 64
#define SHA512_BLOCK 128
#define KECCAK_RATE_AT KECCAK_STATE
#define KECCAK_COUNT_AT (KECCAK_STATE + 1)
#define KECCAK_HEADER (KECCAK_STATE + 4)

uint8_t run_sha256_blocks(uint8_t *in, unsigned size, crypto_output_t *out)
{
  br_sha256_context hash;

  if (size < SHA256_STATE || (size - SHA256_STATE) % SHA256_BLOCK) return ARMACCEL_JOB_REJECTED;
  br_sha256_set_state(&hash, in, 0);
  br_sha256_update(&hash, in + SHA256_STATE, size - SHA256_STATE);
  out->data = in;
  br_sha256_state(&hash, in);
  return ARMACCEL_JOB_OK;
}

uint8_t run_sha512_blocks(uint8_t *in, unsigned size, crypto_output_t *out)
{
  br_sha512_context hash;

  if (size < SHA512_STATE || (size - SHA512_STATE) % SHA512_BLOCK) return ARMACCEL_JOB_REJECTED;
  br_sha512_set_state(&hash, in, 0);
  br_sha512_update(&hash, in + SHA512_STATE, size - SHA512_STATE);
  out->data = in;
  br_sha512_state(&hash, in);
  return ARMACCEL_JOB_OK;
}

uint8_t run_keccak_absorb(uint8_t *in, unsigned size, crypto_output_t *out)
{
  const uint8_t *block = in + KECCAK_HEADER;
  unsigned rate = in[KECCAK_RATE_AT];

  if (size < KECCAK_HEADER || !rate || rate >= KECCAK_STATE || (size - KECCAK_HEADER) % rate)
    return ARMACCEL_JOB_REJECTED;
  for (; block < in + size; block += rate) {
    for (unsigned i = 0; i < rate; i++) in[i] ^= block[i];
    keccak_f1600(in);
  }
  out->data = in;
  return ARMACCEL_JOB_OK;
}

uint8_t run_keccak_squeeze(uint8_t *in, unsigned size, crypto_output_t *out)
{
  unsigned rate = in[KECCAK_RATE_AT], count = in[KECCAK_COUNT_AT];
  uint8_t *to = in + KECCAK_STATE;

  (void)size;
  if (!rate || rate >= KECCAK_STATE || rate * count > ARMACCEL_BULK_MAX) return ARMACCEL_JOB_REJECTED;
  *out = (crypto_output_t){in, KECCAK_STATE + rate * count};
  for (; count--; to += rate) {
    keccak_f1600(in);
    memcpy(to, in, rate);
  }
  return ARMACCEL_JOB_OK;
}
