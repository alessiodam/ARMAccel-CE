#include <string.h>
#include "crypto.h"
#include "mldsa.h"
#include "mlkem.h"

#define SEED 32
#define MU 64

#define MLKEM_FUNCTIONS(level)                                                                                         \
  uint8_t run_mlkem##level##_keygen(uint8_t *in, unsigned size, crypto_output_t *out)                                  \
  {                                                                                                                    \
    (void)size;                                                                                                        \
    return verdict(mlkem##level##_keygen(out->data, out->data + MLKEM##level##_EK_LEN, in, in + SEED));                \
  }                                                                                                                    \
  uint8_t run_mlkem##level##_encaps(uint8_t *in, unsigned size, crypto_output_t *out)                                  \
  {                                                                                                                    \
    (void)size;                                                                                                        \
    return verdict(mlkem##level##_encaps(out->data, out->data + MLKEM##level##_CT_LEN, in + SEED, in));                \
  }                                                                                                                    \
  uint8_t run_mlkem##level##_decaps(uint8_t *in, unsigned size, crypto_output_t *out)                                  \
  {                                                                                                                    \
    (void)size;                                                                                                        \
    return verdict(mlkem##level##_decaps(out->data, in, in + MLKEM##level##_CT_LEN));                                  \
  }

MLKEM_FUNCTIONS(512)
MLKEM_FUNCTIONS(768)

uint8_t run_mldsa44_keygen(uint8_t *in, unsigned size, crypto_output_t *out)
{
  (void)size;
  return verdict(mldsa44_keygen(out->data, out->data + MLDSA44_PK_LEN, in));
}

uint8_t run_mldsa44_sign(uint8_t *in, unsigned size, crypto_output_t *out)
{
  (void)size;
  return verdict(mldsa44_sign_mu(out->data, in + SEED + MU, in + SEED, in));
}

uint8_t run_mldsa44_verify(uint8_t *in, unsigned size, crypto_output_t *out)
{
  const uint8_t *key = in + MU, *signature = key + MLDSA44_PK_LEN;

  (void)size;
  (void)out;
  return verdict(mldsa44_verify_mu(key, MLDSA44_PK_LEN, signature, MLDSA44_SIG_LEN, in));
}
