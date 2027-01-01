#include <string.h>
#include "aes.h"
#include "crypto.h"

typedef struct {
  uint8_t mode, key_length, unused[2];
  uint8_t key[32];
  uint32_t counter[AES_WORDS];
  uint32_t hash_key[AES_WORDS];
  uint32_t mac[AES_WORDS];
  uint32_t data[];
} request_t;

_Static_assert(offsetof(request_t, data) == ARMACCEL_AES_HEADER, "wire format");

typedef struct {
  aes_key_t aes;
  ghash_key_t ghash;
} workspace_t;

static inline void add(uint32_t to[AES_WORDS], const uint32_t from[AES_WORDS])
{
  to[0] ^= from[0];
  to[1] ^= from[1];
  to[2] ^= from[2];
  to[3] ^= from[3];
}

static inline void copy(uint32_t to[AES_WORDS], const uint32_t from[AES_WORDS])
{
  to[0] = from[0];
  to[1] = from[1];
  to[2] = from[2];
  to[3] = from[3];
}

static void stream(const aes_key_t *key, uint32_t counter[AES_WORDS], uint32_t block[AES_WORDS])
{
  uint32_t pad[AES_WORDS];

  copy(pad, counter);
  aes_encrypt(key, pad);
  add(block, pad);
  counter[3] = __builtin_bswap32(__builtin_bswap32(counter[3]) + 1);
}

static void chain(const aes_key_t *key, uint32_t mac[AES_WORDS], const uint32_t block[AES_WORDS])
{
  add(mac, block);
  aes_encrypt(key, mac);
}

static void unchain(const aes_key_t *key, uint32_t previous[AES_WORDS], uint32_t block[AES_WORDS])
{
  uint32_t input[AES_WORDS];

  copy(input, block);
  aes_decrypt(key, block);
  add(block, previous);
  copy(previous, input);
}

static void process(request_t *request, const workspace_t *w, uint32_t block[AES_WORDS])
{
  switch (request->mode) {
  case ARMACCEL_AES_CBC_ENCRYPT:
    chain(&w->aes, request->counter, block);
    copy(block, request->counter);
    break;
  case ARMACCEL_AES_CBC_DECRYPT: unchain(&w->aes, request->counter, block); break;
  case ARMACCEL_AES_CTR: stream(&w->aes, request->counter, block); break;
  case ARMACCEL_AES_GCM_ENCRYPT:
    stream(&w->aes, request->counter, block);
    ghash_block(&w->ghash, request->mac, block);
    break;
  case ARMACCEL_AES_GHASH: ghash_block(&w->ghash, request->mac, block); break;
  case ARMACCEL_AES_CCM_ENCRYPT:
    chain(&w->aes, request->mac, block);
    stream(&w->aes, request->counter, block);
    break;
  case ARMACCEL_AES_CCM_VERIFY:
    stream(&w->aes, request->counter, block);
    chain(&w->aes, request->mac, block);
    break;
  }
}

static bool valid_key_length(unsigned length)
{ return length == 16 || length == 24 || length == 32; }

uint8_t run_aes(uint8_t *in, unsigned size, crypto_output_t *out)
{
  request_t *request = (request_t *)in;
  unsigned length = size - sizeof *request;
  bool mac_only = request->mode == ARMACCEL_AES_GHASH || request->mode == ARMACCEL_AES_CCM_VERIFY;
  workspace_t *w;

  if (size < sizeof *request || length > ARMACCEL_BULK_MAX || length % ARMACCEL_AES_BLOCK ||
      request->mode >= ARMACCEL_AES_MODES || !valid_key_length(request->key_length))
    return ARMACCEL_JOB_REJECTED;
  w = workspace_take(sizeof *w);
  if (!w) return ARMACCEL_JOB_NO_ROOM;
  if (request->mode != ARMACCEL_AES_GHASH) aes_expand(&w->aes, request->key, request->key_length);
  if (request->mode == ARMACCEL_AES_CBC_DECRYPT) aes_prepare_decrypt(&w->aes);
  if (request->mode == ARMACCEL_AES_GCM_ENCRYPT || request->mode == ARMACCEL_AES_GHASH)
    ghash_prepare(&w->ghash, request->hash_key);
  for (uint32_t *block = request->data; block < request->data + length / sizeof *block; block += AES_WORDS)
    process(request, w, block);
  *out = (crypto_output_t){(uint8_t *)request->mac, ARMACCEL_AES_BLOCK + (mac_only ? 0 : length)};
  return ARMACCEL_JOB_OK;
}
