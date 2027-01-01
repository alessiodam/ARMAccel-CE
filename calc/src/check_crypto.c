#include "checks.h"
#include "report.h"
#include "vectors.h"
#include <armaccel.h>
#include <string.h>
#include <time.h>

#define MESSAGE "abc"
#define ASSOCIATED "ARMAccel"
#define LONGEST_DIGEST 64
#define SCALAR 32
#define POINT 65
#define SIGNATURE 64
#define KEM_PUBLIC 800
#define KEM_PRIVATE 1632
#define KEM_SEALED 768
#define DSA_PUBLIC 1312
#define DSA_PRIVATE 2560
#define DSA_SIGNATURE 2420
#define RANDOMIZER 32
#define DSA_DIGEST 64
#define INPUTS(list) list, sizeof(list) / sizeof((list)[0])

static uint8_t buffer[DSA_PUBLIC + DSA_PRIVATE + DSA_SIGNATURE];

static bool result(const char *name, bool ok)
{
  say("%s: %s", name, ok ? "OK" : "FAILED");
  return ok;
}

static bool check_hashes(void)
{
  armaccel_hash_t hash;
  uint8_t digest[LONGEST_DIGEST];
  bool ok = true;

  for (uint8_t i = 0; i < sizeof digests / sizeof digests[0]; i++)
    ok = ok && armaccel_hash_init(&hash, digests[i].kind) && armaccel_hash_update(&hash, MESSAGE, strlen(MESSAGE)) &&
         armaccel_hash_final(&hash, digest) && !memcmp(digest, digests[i].digest, digests[i].size);
  return result("Hashes", ok);
}

static bool check_gcm(void)
{
  uint8_t key[32], message[sizeof sealed], opened[sizeof sealed], tag[16];
  const armaccel_gcm_t gcm = {key, sizeof key, key, ASSOCIATED, strlen(ASSOCIATED)};
  bool ok;

  for (uint8_t i = 0; i < sizeof key; i++) key[i] = i;
  for (uint8_t i = 0; i < sizeof message; i++) message[i] = i * 5 + 1;
  ok = armaccel_gcm_encrypt(&gcm, message, opened, sizeof message, tag) && !memcmp(opened, sealed, sizeof sealed) &&
       !memcmp(tag, sealed_tag, sizeof tag) && armaccel_gcm_decrypt(&gcm, sealed, opened, sizeof sealed, sealed_tag) &&
       !memcmp(opened, message, sizeof message);
  tag[0] ^= 1;
  return result("AES-GCM", ok && !armaccel_gcm_decrypt(&gcm, sealed, opened, sizeof sealed, tag));
}

static bool check_x25519(void)
{
  static const uint8_t zero[SCALAR];
  uint8_t secret[SCALAR];
  armaccel_input_t inputs[] = {{x25519_scalar, SCALAR}, {x25519_point, SCALAR}};
  const armaccel_output_t output = {secret, SCALAR};
  bool ok = armaccel_call(ARMACCEL_X25519, INPUTS(inputs), &output, 1) == ARMACCEL_JOB_OK &&
            !memcmp(secret, x25519_expected, SCALAR);
  bool erased;
  clock_t start = clock();
  uint8_t ticket = armaccel_crypto(ARMACCEL_X25519, INPUTS(inputs)), status;

  while (!(status = armaccel_crypto_result(ticket, &output, 1)) && clock() - start < CLOCKS_PER_SEC) {}
  erased = status == ARMACCEL_JOB_OK && armaccel_crypto_result(ticket, &output, 1) == ARMACCEL_JOB_LOST;

  inputs[1].data = zero;
  ok = ok && armaccel_call(ARMACCEL_X25519, INPUTS(inputs), &output, 1) == ARMACCEL_JOB_REJECTED;
  ok = result("X25519", ok);
  return result("Secrets erased", erased) && ok;
}

static bool check_p256(void)
{
  uint8_t public_key[POINT], signature[SIGNATURE], digest[SCALAR] = {1};
  const armaccel_input_t scalar = {x25519_expected, SCALAR};
  const armaccel_input_t to_sign[] = {{digest, SCALAR}, scalar};
  const armaccel_input_t to_verify[] = {{signature, SIGNATURE}, {digest, SCALAR}, {public_key, POINT}};
  const armaccel_output_t key_output = {public_key, POINT}, signature_output = {signature, SIGNATURE};
  bool ok = armaccel_call(ARMACCEL_P256_PUBLIC, &scalar, 1, &key_output, 1) == ARMACCEL_JOB_OK &&
            armaccel_call(ARMACCEL_P256_SIGN, INPUTS(to_sign), &signature_output, 1) == ARMACCEL_JOB_OK &&
            armaccel_call(ARMACCEL_P256_VERIFY, INPUTS(to_verify), NULL, 0) == ARMACCEL_JOB_OK;

  digest[0] = 2;
  return result("P-256",
                ok && armaccel_call(ARMACCEL_P256_VERIFY, INPUTS(to_verify), NULL, 0) == ARMACCEL_JOB_REJECTED);
}

static bool check_mlkem(void)
{
  uint8_t *public_key = buffer, *private_key = public_key + KEM_PUBLIC, *sealed_secret = private_key + KEM_PRIVATE;
  uint8_t sent[SCALAR], received[SCALAR];
  const armaccel_input_t seed[] = {{x25519_scalar, SCALAR}, {x25519_point, SCALAR}};
  const armaccel_output_t keys[] = {{public_key, KEM_PUBLIC}, {private_key, KEM_PRIVATE}};
  const armaccel_input_t to_seal[] = {{x25519_expected, SCALAR}, {public_key, KEM_PUBLIC}};
  const armaccel_output_t from_seal[] = {{sealed_secret, KEM_SEALED}, {sent, SCALAR}};
  const armaccel_input_t to_open[] = {{sealed_secret, KEM_SEALED}, {private_key, KEM_PRIVATE}};
  const armaccel_output_t from_open = {received, SCALAR};

  return result("ML-KEM",
                armaccel_call(ARMACCEL_MLKEM512_KEYGEN, INPUTS(seed), keys, 2) == ARMACCEL_JOB_OK &&
                    armaccel_call(ARMACCEL_MLKEM512_ENCAPS, INPUTS(to_seal), from_seal, 2) == ARMACCEL_JOB_OK &&
                    armaccel_call(ARMACCEL_MLKEM512_DECAPS, INPUTS(to_open), &from_open, 1) == ARMACCEL_JOB_OK &&
                    !memcmp(sent, received, SCALAR));
}

static bool check_mldsa(void)
{
  uint8_t *public_key = buffer, *private_key = public_key + DSA_PUBLIC, *signature = private_key + DSA_PRIVATE;
  uint8_t digest[DSA_DIGEST] = {1};
  const armaccel_input_t seed = {x25519_scalar, SCALAR};
  const armaccel_output_t keys[] = {{public_key, DSA_PUBLIC}, {private_key, DSA_PRIVATE}};
  const armaccel_input_t to_sign[] = {{x25519_point, RANDOMIZER}, {digest, DSA_DIGEST}, {private_key, DSA_PRIVATE}};
  const armaccel_output_t signed_output = {signature, DSA_SIGNATURE};
  const armaccel_input_t to_verify[] = {{digest, DSA_DIGEST}, {public_key, DSA_PUBLIC}, {signature, DSA_SIGNATURE}};

  return result("ML-DSA",
                armaccel_call(ARMACCEL_MLDSA44_KEYGEN, &seed, 1, keys, 2) == ARMACCEL_JOB_OK &&
                    armaccel_call(ARMACCEL_MLDSA44_SIGN, INPUTS(to_sign), &signed_output, 1) == ARMACCEL_JOB_OK &&
                    armaccel_call(ARMACCEL_MLDSA44_VERIFY, INPUTS(to_verify), NULL, 0) == ARMACCEL_JOB_OK);
}

bool check_crypto(void)
{
  bool ok = check_hashes();

  ok = check_gcm() && ok;
  ok = check_x25519() && ok;
  ok = check_p256() && ok;
  ok = check_mlkem() && ok;
  return check_mldsa() && ok;
}
