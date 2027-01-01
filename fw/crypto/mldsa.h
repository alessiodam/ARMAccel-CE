#ifndef ARMACCEL_MLDSA_H
#define ARMACCEL_MLDSA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MLDSA44_PK_LEN 1312
#define MLDSA44_SIG_LEN 2420
#define MLDSA44_SK_LEN 2560
#define MLDSA44_SEED_LEN 32

bool mldsa44_keygen(uint8_t pk[MLDSA44_PK_LEN], uint8_t sk[MLDSA44_SK_LEN], const uint8_t xi[MLDSA44_SEED_LEN]);
bool mldsa44_sign_mu(uint8_t sig[MLDSA44_SIG_LEN], const uint8_t sk[MLDSA44_SK_LEN], const uint8_t mu[64],
                     const uint8_t rnd[32]);
bool mldsa44_verify_mu(const uint8_t *pk, size_t pk_len, const uint8_t *sig, size_t sig_len, const uint8_t mu[64]);

#endif
