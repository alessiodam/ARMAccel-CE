#include <string.h>
#include "crypto.h"
#include "inner.h"

#define HEADER 4
#define LONGEST_DIGEST 64
#define LONGEST_BLOCK 128
#define MOST_ROUNDS 10000

static const br_hash_class *const hashes[] = {
    [ARMACCEL_HASH_SHA256] = &br_sha256_vtable,
    [ARMACCEL_HASH_SHA384] = &br_sha384_vtable,
    [ARMACCEL_HASH_SHA512] = &br_sha512_vtable,
};

uint8_t run_pbkdf2(uint8_t *in, unsigned size, crypto_output_t *out)
{
  br_hmac_key_context key;
  br_hmac_context hmac;
  uint8_t *u = in + HEADER, *total;
  unsigned rounds = in[2] | in[3] << 8, digest;

  if (size < HEADER || in[0] > ARMACCEL_HASH_SHA512 || rounds > MOST_ROUNDS) return ARMACCEL_JOB_REJECTED;
  digest = br_digest_size(hashes[in[0]]);
  if (size < HEADER + 2 * digest || size > HEADER + 2 * LONGEST_DIGEST + LONGEST_BLOCK) return ARMACCEL_JOB_REJECTED;
  total = u + digest;
  *out = (crypto_output_t){u, 2 * digest};
  br_hmac_key_init(&key, hashes[in[0]], total + digest, size - HEADER - 2 * digest);
  while (rounds--) {
    br_hmac_init(&hmac, &key, 0);
    br_hmac_update(&hmac, u, digest);
    br_hmac_out(&hmac, u);
    for (unsigned i = 0; i < digest; i++) total[i] ^= u[i];
  }
  return ARMACCEL_JOB_OK;
}
