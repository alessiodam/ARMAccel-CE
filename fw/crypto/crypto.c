#include <string.h>
#include "crypto.h"
#include "mldsa.h"
#include "mlkem.h"

#define VARIABLE 0
#define WORD_ALIGNED(size) (((size) + 3) & ~3u)

static const struct {
  crypto_function_t run;
  uint16_t in, out;
} functions[ARMACCEL_FUNCTIONS] = {
    [ARMACCEL_X25519] = {run_x25519, 64, 32},
    [ARMACCEL_SHA256_BLOCKS] = {run_sha256_blocks, VARIABLE, 32},
    [ARMACCEL_SHA512_BLOCKS] = {run_sha512_blocks, VARIABLE, 64},
    [ARMACCEL_KECCAK_ABSORB] = {run_keccak_absorb, VARIABLE, 200},
    [ARMACCEL_KECCAK_SQUEEZE] = {run_keccak_squeeze, 204, VARIABLE},
    [ARMACCEL_PBKDF2] = {run_pbkdf2, VARIABLE, VARIABLE},
    [ARMACCEL_AES] = {run_aes, VARIABLE, VARIABLE},
    [ARMACCEL_RSA_PUBLIC] = {run_rsa_public, VARIABLE, VARIABLE},
    [ARMACCEL_P256_PUBLIC] = {run_p256_public, 32, 65},
    [ARMACCEL_P256_SECRET] = {run_p256_secret, 32 + 65, 32},
    [ARMACCEL_P256_SIGN] = {run_p256_sign, 32 + 32, 64},
    [ARMACCEL_P256_VERIFY] = {run_p256_verify, 64 + 32 + 65, 0},
    [ARMACCEL_P384_PUBLIC] = {run_p384_public, 48, 97},
    [ARMACCEL_P384_SECRET] = {run_p384_secret, 48 + 97, 48},
    [ARMACCEL_P384_SIGN] = {run_p384_sign, 48 + 48, 96},
    [ARMACCEL_P384_VERIFY] = {run_p384_verify, 96 + 48 + 97, 0},
    [ARMACCEL_MLKEM512_KEYGEN] = {run_mlkem512_keygen, 64, MLKEM512_EK_LEN + MLKEM512_DK_LEN},
    [ARMACCEL_MLKEM512_ENCAPS] = {run_mlkem512_encaps, 32 + MLKEM512_EK_LEN, MLKEM512_CT_LEN + 32},
    [ARMACCEL_MLKEM512_DECAPS] = {run_mlkem512_decaps, MLKEM512_CT_LEN + MLKEM512_DK_LEN, 32},
    [ARMACCEL_MLKEM768_KEYGEN] = {run_mlkem768_keygen, 64, MLKEM768_EK_LEN + MLKEM768_DK_LEN},
    [ARMACCEL_MLKEM768_ENCAPS] = {run_mlkem768_encaps, 32 + MLKEM768_EK_LEN, MLKEM768_CT_LEN + 32},
    [ARMACCEL_MLKEM768_DECAPS] = {run_mlkem768_decaps, MLKEM768_CT_LEN + MLKEM768_DK_LEN, 32},
    [ARMACCEL_MLDSA44_KEYGEN] = {run_mldsa44_keygen, 32, MLDSA44_PK_LEN + MLDSA44_SK_LEN},
    [ARMACCEL_MLDSA44_SIGN] = {run_mldsa44_sign, 32 + 64 + MLDSA44_SK_LEN, MLDSA44_SIG_LEN},
    [ARMACCEL_MLDSA44_VERIFY] = {run_mldsa44_verify, 64 + MLDSA44_PK_LEN + MLDSA44_SIG_LEN, 0},
    [ARMACCEL_RANDOM] = {run_random, VARIABLE, VARIABLE},
};

static uint8_t *workspace_start;
static bool pool_taken, no_room;

void crypto_give_up_pool(void)
{ pool_taken = true; }

void crypto_reclaim_pool(void)
{ pool_taken = false; }

void *workspace_take(size_t size)
{
  uint8_t *end = (uint8_t *)ARMACCEL_CRYPTO_AREA + ARMACCEL_CRYPTO_AREA_SIZE;

  size = WORD_ALIGNED(size);
  if (size <= (size_t)(end - workspace_start)) return end - size;
  if (size <= ARMACCEL_POOL_SIZE && !pool_taken) return (void *)ARMACCEL_POOL;
  no_room = true;
  return NULL;
}

uint8_t crypto_run(uint8_t function, unsigned size, crypto_output_t *out)
{
  uint8_t *in = (uint8_t *)ARMACCEL_CRYPTO_AREA;
  uint8_t status;

  if (function >= ARMACCEL_FUNCTIONS || !functions[function].run) return ARMACCEL_JOB_REJECTED;
  if (functions[function].in && size != functions[function].in) return ARMACCEL_JOB_REJECTED;
  *out = (crypto_output_t){in + WORD_ALIGNED(size), functions[function].out};
  workspace_start = out->data + WORD_ALIGNED(out->size);
  no_room = false;
  status = functions[function].run(in, size, out);
  return no_room ? ARMACCEL_JOB_NO_ROOM : status;
}
