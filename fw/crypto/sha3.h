#ifndef ARMACCEL_SHA3_H
#define ARMACCEL_SHA3_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KECCAK_STATE_LEN 200

#define SHA3_256_DIGEST_LEN 32
#define SHA3_256_RATE 136
#define SHA3_512_DIGEST_LEN 64
#define SHA3_512_RATE 72
#define SHAKE128_RATE 168
#define SHAKE256_RATE 136

struct sha3_context {
  uint8_t state[KECCAK_STATE_LEN];
  uint8_t rate;
  uint8_t pos;
  uint8_t dsbyte;
  uint8_t squeezing;
};

void keccak_f1600(uint8_t state[KECCAK_STATE_LEN]);

bool keccak_init(struct sha3_context *ctx, uint8_t rate, uint8_t dsbyte);
bool keccak_absorb(struct sha3_context *ctx, const uint8_t *data, size_t len);
bool keccak_squeeze(struct sha3_context *ctx, uint8_t *out, size_t len);

bool sha3_256_init(struct sha3_context *ctx);
bool sha3_256_update(struct sha3_context *ctx, const uint8_t *data, size_t len);
bool sha3_256_digest(struct sha3_context *ctx, uint8_t *digest);

bool sha3_512_init(struct sha3_context *ctx);
bool sha3_512_update(struct sha3_context *ctx, const uint8_t *data, size_t len);
bool sha3_512_digest(struct sha3_context *ctx, uint8_t *digest);

bool shake128_init(struct sha3_context *ctx);
bool shake128_update(struct sha3_context *ctx, const uint8_t *data, size_t len);
bool shake128_squeeze(struct sha3_context *ctx, uint8_t *out, size_t len);

bool shake256_init(struct sha3_context *ctx);
bool shake256_update(struct sha3_context *ctx, const uint8_t *data, size_t len);
bool shake256_squeeze(struct sha3_context *ctx, uint8_t *out, size_t len);

void sha3_clear(struct sha3_context *ctx);

#endif
