#ifndef ARMACCEL_CRYPTO_H
#define ARMACCEL_CRYPTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../../lib/armaccel_proto.h"
#include "workspace.h"

typedef struct {
  uint8_t *data;
  unsigned size;
} crypto_output_t;

typedef uint8_t (*crypto_function_t)(uint8_t *in, unsigned size, crypto_output_t *out);

uint8_t crypto_run(uint8_t function, unsigned size, crypto_output_t *out);
void crypto_give_up_pool(void);
void crypto_reclaim_pool(void);

uint8_t run_x25519(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_sha256_blocks(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_sha512_blocks(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_keccak_absorb(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_keccak_squeeze(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_pbkdf2(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_aes(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_rsa_public(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p256_public(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p256_secret(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p256_sign(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p256_verify(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p384_public(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p384_secret(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p384_sign(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_p384_verify(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mlkem512_keygen(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mlkem512_encaps(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mlkem512_decaps(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mlkem768_keygen(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mlkem768_encaps(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mlkem768_decaps(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mldsa44_keygen(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mldsa44_sign(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_mldsa44_verify(uint8_t *in, unsigned size, crypto_output_t *out);
uint8_t run_random(uint8_t *in, unsigned size, crypto_output_t *out);

static inline uint8_t verdict(bool ok)
{ return ok ? ARMACCEL_JOB_OK : ARMACCEL_JOB_REJECTED; }

#endif
