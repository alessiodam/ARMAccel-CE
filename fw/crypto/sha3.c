#include <stdint.h>
#include <string.h>
#include "sha3.h"
#include "workspace.h"

#define SHA3_DS 0x06
#define SHAKE_DS 0x1F

bool keccak_init(struct sha3_context *ctx, uint8_t rate, uint8_t dsbyte)
{
  if (ctx == NULL || rate == 0 || rate >= KECCAK_STATE_LEN || dsbyte == 0) return false;
  secure_zero(ctx, sizeof(*ctx));
  ctx->rate = rate;
  ctx->dsbyte = dsbyte;
  return true;
}

bool keccak_absorb(struct sha3_context *ctx, const uint8_t *data, size_t len)
{
  if (ctx == NULL || ctx->rate == 0 || ctx->squeezing || (data == NULL && len != 0)) return false;
  uint8_t rate = ctx->rate;
  uint8_t pos = ctx->pos;
  while (len) {
    size_t n = (size_t)(rate - pos);
    if (n > len) n = len;
    uint8_t *s = &ctx->state[pos];
    len -= n;
    pos += (uint8_t)n;
    while (n--) *s++ ^= *data++;
    if (pos == rate) {
      keccak_f1600(ctx->state);
      pos = 0;
    }
  }
  ctx->pos = pos;
  return true;
}

static void keccak_pad(struct sha3_context *ctx)
{
  ctx->state[ctx->pos] ^= ctx->dsbyte;
  ctx->state[ctx->rate - 1] ^= 0x80;
  keccak_f1600(ctx->state);
  ctx->pos = 0;
  ctx->squeezing = 1;
}

bool keccak_squeeze(struct sha3_context *ctx, uint8_t *out, size_t len)
{
  if (ctx == NULL || ctx->rate == 0 || (out == NULL && len != 0)) return false;
  if (!ctx->squeezing) keccak_pad(ctx);
  uint8_t rate = ctx->rate;
  uint8_t pos = ctx->pos;
  while (len) {

    if (pos == rate) {
      keccak_f1600(ctx->state);
      pos = 0;
    }
    size_t n = (size_t)(rate - pos);
    if (n > len) n = len;
    memcpy(out, &ctx->state[pos], n);
    out += n;
    len -= n;
    pos += (uint8_t)n;
  }
  ctx->pos = pos;
  return true;
}

void sha3_clear(struct sha3_context *ctx)
{
  if (ctx != NULL) secure_zero(ctx, sizeof(*ctx));
}

static bool sha3_digest(struct sha3_context *ctx, uint8_t *digest, size_t len)
{
  if (ctx == NULL || digest == NULL) return false;
  if (!keccak_squeeze(ctx, digest, len)) return false;
  sha3_clear(ctx);
  return true;
}

bool sha3_256_init(struct sha3_context *ctx)
{ return keccak_init(ctx, SHA3_256_RATE, SHA3_DS); }

bool sha3_256_update(struct sha3_context *ctx, const uint8_t *data, size_t len)
{ return keccak_absorb(ctx, data, len); }

bool sha3_256_digest(struct sha3_context *ctx, uint8_t *digest)
{ return sha3_digest(ctx, digest, SHA3_256_DIGEST_LEN); }

bool sha3_512_init(struct sha3_context *ctx)
{ return keccak_init(ctx, SHA3_512_RATE, SHA3_DS); }

bool sha3_512_update(struct sha3_context *ctx, const uint8_t *data, size_t len)
{ return keccak_absorb(ctx, data, len); }

bool sha3_512_digest(struct sha3_context *ctx, uint8_t *digest)
{ return sha3_digest(ctx, digest, SHA3_512_DIGEST_LEN); }

bool shake128_init(struct sha3_context *ctx)
{ return keccak_init(ctx, SHAKE128_RATE, SHAKE_DS); }

bool shake128_update(struct sha3_context *ctx, const uint8_t *data, size_t len)
{ return keccak_absorb(ctx, data, len); }

bool shake128_squeeze(struct sha3_context *ctx, uint8_t *out, size_t len)
{ return keccak_squeeze(ctx, out, len); }

bool shake256_init(struct sha3_context *ctx)
{ return keccak_init(ctx, SHAKE256_RATE, SHAKE_DS); }

bool shake256_update(struct sha3_context *ctx, const uint8_t *data, size_t len)
{ return keccak_absorb(ctx, data, len); }

bool shake256_squeeze(struct sha3_context *ctx, uint8_t *out, size_t len)
{ return keccak_squeeze(ctx, out, len); }
