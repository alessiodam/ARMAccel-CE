#include "cases.h"
#include <lwip/cryptography/p256.h>
#include <lwip/cryptography/p384.h>
#include <lwip/cryptography/rsa.h>
#include <lwip/cryptography/x25519.h>
#include <string.h>

#define RSA_LONGEST 512
#define RSA_UNIT 256
#define P256 0
#define P384 1

static uint8_t public_keys[2][97], signatures[2][96];

static bool x25519_public(uint8_t unused)
{
  (void)unused;
  return tls_x25519_publickey(output, key);
}

static bool x25519_secret(uint8_t unused)
{
  static const uint8_t peer[32] = {9};

  (void)unused;
  return tls_x25519_secret(output, key, peer);
}

static bool make_public(uint8_t curve)
{
  bool ok = curve == P384 ? tls_p384_publickey(output, key) : tls_p256_publickey(output, key);

  memcpy(public_keys[curve], output, sizeof public_keys[curve]);
  return ok;
}

static bool make_secret(uint8_t curve)
{
  return curve == P384 ? tls_p384_secret(output, key, public_keys[curve])
                       : tls_p256_secret(output, key, public_keys[curve]);
}

static bool sign(uint8_t curve)
{
  bool ok = curve == P384 ? tls_p384_sign(output, message, key) : tls_p256_sign(output, message, key);

  memcpy(signatures[curve], output, sizeof signatures[curve]);
  return ok;
}

static bool verify(uint8_t curve)
{
  return curve == P384 ? tls_p384_verify(signatures[curve], message, public_keys[curve])
                       : tls_p256_verify(signatures[curve], message, public_keys[curve]);
}

static bool rsa(uint8_t units)
{
  static const uint8_t exponent[3] = {1, 0, 1};
  static uint8_t modulus[RSA_LONGEST];
  size_t size = units * RSA_UNIT;
  struct tls_rsa_key rsa_key = {sizeof exponent, exponent, size, modulus};

  memset(modulus, 0xFF, sizeof modulus);
  modulus[size - 1] = 0xFD;
  message[0] &= 0x7F;
  return tls_rsa_decrypt_signature(message, size, output, &rsa_key);
}

static const case_t cases[] = {
    {"X25519 public key", x25519_public, 0, 32},
    {"X25519 secret", x25519_secret, 0, 32},
    {"P-256 public key", make_public, P256, 65},
    {"P-256 secret", make_secret, P256, 32},
    {"P-256 sign", sign, P256, 64},
    {"P-256 verify", verify, P256, 0},
    {"P-384 public key", make_public, P384, 97},
    {"P-384 secret", make_secret, P384, 48},
    {"P-384 sign", sign, P384, 96},
    {"P-384 verify", verify, P384, 0},
    {"RSA-2048 verify", rsa, 1, 256},
    {"RSA-4096 verify", rsa, 2, 512},
};

const group_t public_key_group = {"Public key", cases, CASE_COUNT(cases), false};
