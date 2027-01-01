#include "armaccel.h"
#include <string.h>

#define BLOCK ARMACCEL_AES_BLOCK
#define NONCE 12
#define LONGEST_KEY 32
#define FIRST_DATA_BLOCK 2

typedef struct {
  const armaccel_gcm_t *gcm;
  uint32_t block;
  uint8_t hash_key[BLOCK];
  uint8_t mask[BLOCK];
  uint8_t mac[BLOCK];
} state_t;

static void wipe(void *at, size_t size)
{
  volatile uint8_t *byte = at;

  while (size--) *byte++ = 0;
}

static void put_be(uint8_t *at, uint32_t value)
{
  at[0] = (uint8_t)(value >> 24);
  at[1] = (uint8_t)(value >> 16);
  at[2] = (uint8_t)(value >> 8);
  at[3] = (uint8_t)value;
}

static bool run(state_t *state, uint8_t mode, const uint8_t counter[BLOCK], const void *in, void *out, size_t size)
{
  static const uint8_t zeros[LONGEST_KEY];
  const armaccel_gcm_t *gcm = state->gcm;
  const uint8_t header[4] = {mode, (uint8_t)gcm->key_size};
  const armaccel_input_t inputs[] = {{header, sizeof header},
                                     {gcm->key, gcm->key_size},
                                     {zeros, LONGEST_KEY - gcm->key_size},
                                     {counter, BLOCK},
                                     {state->hash_key, BLOCK},
                                     {state->mac, BLOCK},
                                     {in, size}};
  const armaccel_output_t outputs[] = {{state->mac, BLOCK}, {out, out ? size : 0}};

  return armaccel_call(ARMACCEL_AES, inputs, 7, outputs, 2) == ARMACCEL_JOB_OK;
}

static bool cipher(state_t *state, uint8_t mode, const void *in, void *out, size_t size)
{
  uint8_t counter[BLOCK];

  memcpy(counter, state->gcm->nonce, NONCE);
  put_be(counter + NONCE, state->block);
  state->block += size / BLOCK;
  return run(state, mode, counter, in, out, size);
}

static bool authenticate(state_t *state, const uint8_t *data, size_t size)
{
  uint8_t last[BLOCK] = {0};

  for (size_t part; size >= BLOCK; data += part, size -= part) {
    part = size > ARMACCEL_BULK_MAX ? ARMACCEL_BULK_MAX : size & ~(size_t)(BLOCK - 1);
    if (!run(state, ARMACCEL_AES_GHASH, last, data, NULL, part)) return false;
  }
  if (!size) return true;
  memcpy(last, data, size);
  return run(state, ARMACCEL_AES_GHASH, last, last, NULL, BLOCK);
}

static bool start(state_t *state, const armaccel_gcm_t *gcm)
{
  static const uint8_t zeros[BLOCK];

  if (gcm->key_size > LONGEST_KEY) return false;
  memset(state, 0, sizeof *state);
  state->gcm = gcm;
  state->block = 1;
  return run(state, ARMACCEL_AES_CTR, zeros, zeros, state->hash_key, BLOCK) &&
         cipher(state, ARMACCEL_AES_CTR, zeros, state->mask, BLOCK) && authenticate(state, gcm->aad, gcm->aad_size);
}

static bool finish(state_t *state, size_t size, uint8_t tag[BLOCK])
{
  uint8_t lengths[BLOCK] = {0};

  put_be(lengths + 4, (uint32_t)state->gcm->aad_size << 3);
  put_be(lengths + 12, (uint32_t)size << 3);
  if (!authenticate(state, lengths, BLOCK)) return false;
  for (uint8_t i = 0; i < BLOCK; i++) tag[i] = state->mac[i] ^ state->mask[i];
  return true;
}

static bool crypt(state_t *state, bool encrypt, const uint8_t *in, uint8_t *out, size_t size)
{
  uint8_t last[BLOCK] = {0};
  bool ok;

  for (size_t part; size >= BLOCK; in += part, out += part, size -= part) {
    part = size > ARMACCEL_BULK_MAX ? ARMACCEL_BULK_MAX : size & ~(size_t)(BLOCK - 1);
    if (!cipher(state, encrypt ? ARMACCEL_AES_GCM_ENCRYPT : ARMACCEL_AES_CTR, in, out, part)) return false;
  }
  if (!size) return true;
  memcpy(last, in, size);
  ok = cipher(state, ARMACCEL_AES_CTR, last, last, BLOCK);
  if (ok) memcpy(out, last, size);
  wipe(last, sizeof last);
  return ok && (!encrypt || authenticate(state, out, size));
}

bool armaccel_gcm_encrypt(const armaccel_gcm_t *gcm, const void *in, void *out, size_t size, uint8_t tag[BLOCK])
{
  state_t state;
  bool ok = start(&state, gcm) && crypt(&state, true, in, out, size) && finish(&state, size, tag);

  if (!ok) wipe(out, size);
  wipe(&state, sizeof state);
  return ok;
}

bool armaccel_gcm_decrypt(const armaccel_gcm_t *gcm, const void *in, void *out, size_t size, const uint8_t tag[BLOCK])
{
  state_t state;
  uint8_t expected[BLOCK], difference = 0;
  bool ok = start(&state, gcm) && authenticate(&state, in, size) && finish(&state, size, expected);

  for (uint8_t i = 0; i < BLOCK; i++) difference |= expected[i] ^ tag[i];
  ok = ok && !difference && crypt(&state, false, in, out, size);
  if (!ok) wipe(out, size);
  wipe(&state, sizeof state);
  wipe(expected, sizeof expected);
  return ok;
}
