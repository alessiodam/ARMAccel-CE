#include "armaccel.h"
#include "chip.h"
#include <string.h>

#define BLOCK ARMACCEL_AES_BLOCK
#define NONCE 12
#define LONGEST_KEY 32
#define DATA_PARTS 5
#define SHORT 1024

typedef struct {
  const armaccel_gcm_t *gcm;
  uint32_t block;
  uint8_t hash_key[BLOCK];
  uint8_t mask[BLOCK];
  uint8_t mac[BLOCK];
} state_t;

static void wipe(void *at, size_t size)
{
  memset(at, 0, size);
  asm volatile("" : : "r"(at) : "memory");
}

static void put_be(uint8_t *at, uint32_t value)
{
  at[0] = (uint8_t)(value >> 24);
  at[1] = (uint8_t)(value >> 16);
  at[2] = (uint8_t)(value >> 8);
  at[3] = (uint8_t)value;
}

static uint8_t zeros[LONGEST_KEY];

static size_t padding(size_t size)
{ return -size & (BLOCK - 1); }

static bool run(state_t *state, uint8_t mode, const uint8_t counter[BLOCK], const armaccel_input_t data[DATA_PARTS],
                void *out, size_t size)
{
  const armaccel_gcm_t *gcm = state->gcm;
  const uint8_t header[4] = {mode, (uint8_t)gcm->key_size};
  uint8_t extra[BLOCK];
  const armaccel_input_t inputs[] = {{header, sizeof header},
                                     {gcm->key, gcm->key_size},
                                     {zeros, LONGEST_KEY - gcm->key_size},
                                     {counter, BLOCK},
                                     {state->hash_key, BLOCK},
                                     {state->mac, BLOCK},
                                     data[0],
                                     data[1],
                                     data[2],
                                     data[3],
                                     data[4]};
  const armaccel_output_t outputs[] = {{state->mac, BLOCK}, {out, out ? size : 0}, {extra, out ? padding(size) : 0}};
  bool ok = armaccel_call(ARMACCEL_AES, inputs, 6 + DATA_PARTS, outputs, 3) == ARMACCEL_JOB_OK;

  wipe(extra, sizeof extra);
  return ok;
}

static bool cipher(state_t *state, uint8_t mode, const void *in, void *out, size_t size)
{
  const armaccel_input_t data[DATA_PARTS] = {{in, size}, {zeros, padding(size)}};
  uint8_t counter[BLOCK];

  memcpy(counter, state->gcm->nonce, NONCE);
  put_be(counter + NONCE, state->block);
  state->block += size / BLOCK;
  return run(state, mode, counter, data, out, size);
}

static bool authenticate(state_t *state, const uint8_t *data, size_t size)
{
  for (size_t part; size; data += part, size -= part) {
    part = size > ARMACCEL_BULK_MAX ? ARMACCEL_BULK_MAX : size;
    const armaccel_input_t parts[DATA_PARTS] = {{data, part}, {zeros, padding(part)}};
    if (!run(state, ARMACCEL_AES_GHASH, zeros, parts, NULL, 0)) return false;
  }
  return true;
}

static bool start(state_t *state, const armaccel_gcm_t *gcm)
{
  if (gcm->key_size > LONGEST_KEY) return false;
  memset(state, 0, sizeof *state);
  state->gcm = gcm;
  state->block = 1;
  if (!cipher(state, ARMACCEL_AES_CCM_ENCRYPT, zeros, state->mask, BLOCK)) return false;
  memcpy(state->hash_key, state->mac, BLOCK);
  memset(state->mac, 0, BLOCK);
  return true;
}

static bool finish(state_t *state, const uint8_t *data, size_t size, bool pending, uint8_t tag[BLOCK])
{
  const armaccel_gcm_t *gcm = state->gcm;
  size_t aad = pending ? gcm->aad_size : 0, rest = pending ? size : size % BLOCK;
  uint8_t lengths[BLOCK] = {0};
  armaccel_input_t parts[DATA_PARTS] = {
      {gcm->aad, aad}, {zeros, padding(aad)}, {data, rest}, {zeros, padding(rest)}, {lengths, BLOCK}};

  put_be(lengths + 4, (uint32_t)gcm->aad_size << 3);
  put_be(lengths + 12, (uint32_t)size << 3);
  if (!pending) parts[2].data = data + size - rest;
  else if (aad + rest > ARMACCEL_BULK_MAX - 3 * BLOCK) {
    if (!authenticate(state, gcm->aad, aad) || !authenticate(state, data, rest)) return false;
    parts[0].size = parts[1].size = parts[2].size = parts[3].size = 0;
  }
  if (!run(state, ARMACCEL_AES_GHASH, zeros, parts, NULL, 0)) return false;
  for (uint8_t i = 0; i < BLOCK; i++) tag[i] = state->mac[i] ^ state->mask[i];
  return true;
}

static bool crypt(state_t *state, const uint8_t *in, uint8_t *out, size_t size)
{
  for (size_t part; size; in += part, out += part, size -= part) {
    part = size > ARMACCEL_BULK_MAX ? ARMACCEL_BULK_MAX : size;
    if (!cipher(state, ARMACCEL_AES_CTR, in, out, part)) return false;
  }
  return true;
}

static bool seal(state_t *state, const uint8_t *in, uint8_t *out, size_t size, uint8_t tag[BLOCK])
{
  size_t whole = size & ~(size_t)(BLOCK - 1);
  size_t at = 0;

  if (size <= SHORT) return crypt(state, in, out, size) && finish(state, out, size, true, tag);
  if (!authenticate(state, state->gcm->aad, state->gcm->aad_size)) return false;
  for (size_t part; at < whole; at += part) {
    part = whole - at > ARMACCEL_BULK_MAX ? ARMACCEL_BULK_MAX : whole - at;
    if (!cipher(state, ARMACCEL_AES_GCM_ENCRYPT, in + at, out + at, part)) return false;
  }
  return crypt(state, in + at, out + at, size - at) && finish(state, out, size, false, tag);
}

static bool fits_one_job(const armaccel_gcm_t *gcm, size_t size)
{
  return chip_gcm && gcm->key_size <= LONGEST_KEY && size <= ARMACCEL_BULK_MAX &&
         gcm->aad_size <= ARMACCEL_BULK_MAX - (size + padding(size));
}

static bool run_whole(const armaccel_gcm_t *gcm, uint8_t mode, const void *in, void *out, size_t size,
                      const uint8_t *tag, uint8_t *new_tag)
{
  const uint8_t header[4] = {mode, (uint8_t)gcm->key_size};
  const uint8_t sizes[BLOCK] = {(uint8_t)size, (uint8_t)(size >> 8), (uint8_t)gcm->aad_size,
                                (uint8_t)(gcm->aad_size >> 8)};
  uint8_t extra[BLOCK];
  const armaccel_input_t inputs[] = {{header, sizeof header},
                                     {gcm->key, gcm->key_size},
                                     {zeros, LONGEST_KEY - gcm->key_size},
                                     {gcm->nonce, NONCE},
                                     {zeros, BLOCK - NONCE},
                                     {sizes, BLOCK},
                                     {tag, BLOCK},
                                     {in, size},
                                     {zeros, padding(size)},
                                     {gcm->aad, gcm->aad_size},
                                     {zeros, padding(gcm->aad_size)}};
  const armaccel_output_t outputs[] = {{new_tag, BLOCK}, {out, size}, {extra, padding(size)}};

  return armaccel_call(ARMACCEL_AES, inputs, sizeof inputs / sizeof *inputs, outputs, 3) == ARMACCEL_JOB_OK;
}

bool armaccel_gcm_encrypt(const armaccel_gcm_t *gcm, const void *in, void *out, size_t size, uint8_t tag[BLOCK])
{
  state_t state;
  bool ok;

  if (fits_one_job(gcm, size)) ok = run_whole(gcm, ARMACCEL_AES_GCM_SEAL, in, out, size, zeros, tag);
  else ok = start(&state, gcm) && seal(&state, in, out, size, tag);

  if (!ok) wipe(out, size);
  wipe(&state, sizeof state);
  return ok;
}

bool armaccel_gcm_decrypt(const armaccel_gcm_t *gcm, const void *in, void *out, size_t size, const uint8_t tag[BLOCK])
{
  state_t state;
  uint8_t expected[BLOCK], difference = 0;
  bool ok;

  if (fits_one_job(gcm, size)) ok = run_whole(gcm, ARMACCEL_AES_GCM_OPEN, in, out, size, tag, expected);
  else {
    ok = start(&state, gcm) && finish(&state, in, size, true, expected);
    for (uint8_t i = 0; ok && i < BLOCK; i++) difference |= expected[i] ^ tag[i];
    ok = ok && !difference && crypt(&state, in, out, size);
  }
  if (!ok) wipe(out, size);
  wipe(&state, sizeof state);
  wipe(expected, sizeof expected);
  return ok;
}
