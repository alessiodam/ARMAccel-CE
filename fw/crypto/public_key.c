#include <string.h>
#include "crypto.h"
#include "inner.h"

#define RSA_HEADER 8
#define RSA_EXPONENT_AT 4
#define RSA_LONGEST_EXPONENT 4
#define SCALAR_25519 32
#define LONGEST_POINT 97
#define SHARED_X_AT 1

typedef struct {
  const br_ec_impl *multiply;
  const br_hash_class *hash;
  int id;
  uint8_t size;
} curve_t;

extern const br_ec_impl p256_curve;

static const curve_t p256 = {&p256_curve, &br_sha256_vtable, BR_EC_secp256r1, 32};
static const curve_t p384 = {&br_ec_prime_i15, &br_sha384_vtable, BR_EC_secp384r1, 48};

int crypto_scalarmult_curve25519(uint8_t *out, const uint8_t *scalar, const uint8_t *point);

uint8_t run_x25519(uint8_t *in, unsigned size, crypto_output_t *out)
{
  uint8_t any = 0;

  (void)size;
  crypto_scalarmult_curve25519(out->data, in, in + SCALAR_25519);
  for (unsigned i = 0; i < SCALAR_25519; i++) any |= out->data[i];
  return verdict(any);
}

uint8_t run_rsa_public(uint8_t *in, unsigned size, crypto_output_t *out)
{
  unsigned length = in[0] | in[1] << 8;
  br_rsa_public_key key = {in + RSA_HEADER, length, in + RSA_EXPONENT_AT, in[2]};

  if (size < RSA_HEADER || in[2] > RSA_LONGEST_EXPONENT || size != RSA_HEADER + 2 * length)
    return ARMACCEL_JOB_REJECTED;
  *out = (crypto_output_t){in + RSA_HEADER + length, length};
  return verdict(br_rsa_i15_public(out->data, length, &key));
}

static bool valid_scalar(const curve_t *curve, const uint8_t *scalar)
{
  size_t length;
  const uint8_t *order = curve->multiply->order(curve->id, &length);
  uint32_t borrow = 0, any = 0;

  while (length--) {
    borrow = (scalar[length] - order[length] - borrow) >> 31;
    any |= scalar[length];
  }
  return borrow & (any != 0);
}

static uint8_t ec_public(const curve_t *curve, const uint8_t *scalar, uint8_t *out)
{
  return verdict(valid_scalar(curve, scalar) &&
                 curve->multiply->mulgen(out, scalar, curve->size, curve->id) == 2u * curve->size + 1);
}

static uint8_t ec_secret(const curve_t *curve, const uint8_t *scalar, const uint8_t *peer, uint8_t *out)
{
  uint8_t point[LONGEST_POINT];
  unsigned length = 2u * curve->size + 1;

  memcpy(point, peer, length);
  if (!valid_scalar(curve, scalar) || !curve->multiply->mul(point, length, scalar, curve->size, curve->id))
    return ARMACCEL_JOB_REJECTED;
  memcpy(out, point + SHARED_X_AT, curve->size);
  return ARMACCEL_JOB_OK;
}

static uint8_t ec_sign(const curve_t *curve, const uint8_t *digest, uint8_t *scalar, uint8_t *out)
{
  br_ec_private_key key = {curve->id, scalar, curve->size};

  return verdict(valid_scalar(curve, scalar) &&
                 br_ecdsa_i15_sign_raw(curve->multiply, curve->hash, digest, &key, out) == 2u * curve->size);
}

static bool is_zero(const uint8_t *at, size_t size)
{
  while (size--)
    if (at[size]) return false;
  return true;
}

static uint32_t add_products(const curve_t *curve, unsigned char *point, size_t length, const unsigned char *r_part,
                             const unsigned char *digest_part)
{
  if (is_zero(r_part, curve->size)) return 0;
  if (is_zero(digest_part, curve->size)) return curve->multiply->mul(point, length, r_part, curve->size, curve->id);
  return curve->multiply->muladd(point, NULL, length, r_part, curve->size, digest_part, curve->size, curve->id);
}

static uint32_t verify_muladd(unsigned char *point, const unsigned char *generator, size_t length,
                              const unsigned char *x, size_t x_size, const unsigned char *y, size_t y_size, int id)
{
  (void)generator;
  (void)x_size;
  (void)y_size;
  return add_products(id == p384.id ? &p384 : &p256, point, length, x, y);
}

static uint8_t ec_verify(const curve_t *curve, uint8_t *in)
{
  uint8_t *digest = in + 2 * curve->size, *point = digest + curve->size;
  br_ec_public_key key = {curve->id, point, 2u * curve->size + 1};
  br_ec_impl verifier = *curve->multiply;

  verifier.muladd = verify_muladd;
  return verdict(br_ecdsa_i15_vrfy_raw(&verifier, digest, curve->size, &key, in, 2 * curve->size));
}

#define CURVE_FUNCTIONS(curve)                                                                                         \
  uint8_t run_##curve##_public(uint8_t *in, unsigned size, crypto_output_t *out)                                       \
  {                                                                                                                    \
    (void)size;                                                                                                        \
    return ec_public(&curve, in, out->data);                                                                           \
  }                                                                                                                    \
  uint8_t run_##curve##_secret(uint8_t *in, unsigned size, crypto_output_t *out)                                       \
  {                                                                                                                    \
    (void)size;                                                                                                        \
    return ec_secret(&curve, in, in + curve.size, out->data);                                                          \
  }                                                                                                                    \
  uint8_t run_##curve##_sign(uint8_t *in, unsigned size, crypto_output_t *out)                                         \
  {                                                                                                                    \
    (void)size;                                                                                                        \
    return ec_sign(&curve, in, in + curve.size, out->data);                                                            \
  }                                                                                                                    \
  uint8_t run_##curve##_verify(uint8_t *in, unsigned size, crypto_output_t *out)                                       \
  {                                                                                                                    \
    (void)size;                                                                                                        \
    (void)out;                                                                                                         \
    return ec_verify(&curve, in);                                                                                      \
  }

CURVE_FUNCTIONS(p256)
CURVE_FUNCTIONS(p384)
