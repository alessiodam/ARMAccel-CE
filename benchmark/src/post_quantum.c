#include "cases.h"
#include <lwip/cryptography/mldsa.h>
#include <lwip/cryptography/mlkem.h>
#include <string.h>

#define LEVEL_512 0
#define LEVEL_768 1
#define DIGEST_SIZE 32

typedef union {
  struct {
    uint8_t public_key[TLS_MLKEM768_EK_LEN], private_key[TLS_MLKEM768_DK_LEN], sealed[TLS_MLKEM768_CT_LEN];
    uint8_t secret[32];
  } kem;
  struct {
    uint8_t public_key[TLS_MLDSA44_PK_LEN], private_key[TLS_MLDSA44_SK_LEN], signature[TLS_MLDSA44_SIG_LEN];
  } dsa;
} keys_t;

_Static_assert(sizeof(keys_t) == SCRATCH_SIZE, "scratch size");

#define keys (*(keys_t *)scratch)

static bool kem_keys(uint8_t level)
{
  return level == LEVEL_768 ? tls_mlkem768_keygen(keys.kem.public_key, keys.kem.private_key)
                            : tls_mlkem512_keygen(keys.kem.public_key, keys.kem.private_key);
}

static bool kem_seal(uint8_t level)
{
  return level == LEVEL_768 ? tls_mlkem768_encaps(keys.kem.sealed, keys.kem.secret, keys.kem.public_key)
                            : tls_mlkem512_encaps(keys.kem.sealed, keys.kem.secret, keys.kem.public_key);
}

static bool kem_open(uint8_t level)
{
  bool ok = level == LEVEL_768 ? tls_mlkem768_decaps(output, keys.kem.sealed, keys.kem.private_key)
                               : tls_mlkem512_decaps(output, keys.kem.sealed, keys.kem.private_key);

  return ok && !memcmp(output, keys.kem.secret, sizeof keys.kem.secret);
}

static bool dsa_keys(uint8_t unused)
{
  (void)unused;
  return tls_mldsa44_keygen(keys.dsa.public_key, keys.dsa.private_key);
}

static bool dsa_sign(uint8_t unused)
{
  (void)unused;
  return tls_mldsa44_sign_deterministic(keys.dsa.signature, keys.dsa.private_key, sizeof keys.dsa.private_key, message,
                                        DIGEST_SIZE, NULL, 0);
}

static bool dsa_verify(uint8_t unused)
{
  (void)unused;
  return tls_mldsa44_verify(keys.dsa.public_key, sizeof keys.dsa.public_key, keys.dsa.signature,
                            sizeof keys.dsa.signature, NULL, 0, message, DIGEST_SIZE);
}

static const case_t cases[] = {
    {"ML-KEM-512 keys", kem_keys, LEVEL_512, 0}, {"ML-KEM-512 seal", kem_seal, LEVEL_512, 0},
    {"ML-KEM-512 open", kem_open, LEVEL_512, 0}, {"ML-KEM-768 keys", kem_keys, LEVEL_768, 0},
    {"ML-KEM-768 seal", kem_seal, LEVEL_768, 0}, {"ML-KEM-768 open", kem_open, LEVEL_768, 0},
    {"ML-DSA-44 keys", dsa_keys, 0, 0},          {"ML-DSA-44 sign", dsa_sign, 0, 0},
    {"ML-DSA-44 verify", dsa_verify, 0, 0},
};

const group_t post_quantum_group = {"Post-quantum", cases, CASE_COUNT(cases), true};
