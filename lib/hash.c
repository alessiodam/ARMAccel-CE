#include "armaccel.h"
#include <string.h>

#define LONGEST_BLOCK 136
#define LONGEST_DIGEST 64
#define SHA3_PADDING 0x06
#define SHA3_LAST 0x80
#define SHA2_PADDING 0x80
#define SHA2_LENGTH_SIZE 8
#define INNER_PAD 0x36
#define OUTER_PAD 0x5C
#define FAILED ARMACCEL_HASHES

typedef struct {
  uint8_t function, state_size, block, digest;
  const uint8_t *start;
} kind_t;

static const uint8_t sha256_start[32] = {0x6a, 0x09, 0xe6, 0x67, 0xbb, 0x67, 0xae, 0x85, 0x3c, 0x6e, 0xf3,
                                         0x72, 0xa5, 0x4f, 0xf5, 0x3a, 0x51, 0x0e, 0x52, 0x7f, 0x9b, 0x05,
                                         0x68, 0x8c, 0x1f, 0x83, 0xd9, 0xab, 0x5b, 0xe0, 0xcd, 0x19};
static const uint8_t sha384_start[64] = {0xcb, 0xbb, 0x9d, 0x5d, 0xc1, 0x05, 0x9e, 0xd8, 0x62, 0x9a, 0x29, 0x2a, 0x36,
                                         0x7c, 0xd5, 0x07, 0x91, 0x59, 0x01, 0x5a, 0x30, 0x70, 0xdd, 0x17, 0x15, 0x2f,
                                         0xec, 0xd8, 0xf7, 0x0e, 0x59, 0x39, 0x67, 0x33, 0x26, 0x67, 0xff, 0xc0, 0x0b,
                                         0x31, 0x8e, 0xb4, 0x4a, 0x87, 0x68, 0x58, 0x15, 0x11, 0xdb, 0x0c, 0x2e, 0x0d,
                                         0x64, 0xf9, 0x8f, 0xa7, 0x47, 0xb5, 0x48, 0x1d, 0xbe, 0xfa, 0x4f, 0xa4};
static const uint8_t sha512_start[64] = {0x6a, 0x09, 0xe6, 0x67, 0xf3, 0xbc, 0xc9, 0x08, 0xbb, 0x67, 0xae, 0x85, 0x84,
                                         0xca, 0xa7, 0x3b, 0x3c, 0x6e, 0xf3, 0x72, 0xfe, 0x94, 0xf8, 0x2b, 0xa5, 0x4f,
                                         0xf5, 0x3a, 0x5f, 0x1d, 0x36, 0xf1, 0x51, 0x0e, 0x52, 0x7f, 0xad, 0xe6, 0x82,
                                         0xd1, 0x9b, 0x05, 0x68, 0x8c, 0x2b, 0x3e, 0x6c, 0x1f, 0x1f, 0x83, 0xd9, 0xab,
                                         0xfb, 0x41, 0xbd, 0x6b, 0x5b, 0xe0, 0xcd, 0x19, 0x13, 0x7e, 0x21, 0x79};

static const kind_t kinds[ARMACCEL_HASHES] = {
    [ARMACCEL_HASH_SHA256] = {ARMACCEL_SHA256_BLOCKS, 32, 64, 32, sha256_start},
    [ARMACCEL_HASH_SHA384] = {ARMACCEL_SHA512_BLOCKS, 64, 128, 48, sha384_start},
    [ARMACCEL_HASH_SHA512] = {ARMACCEL_SHA512_BLOCKS, 64, 128, 64, sha512_start},
    [ARMACCEL_HASH_SHA3_256] = {ARMACCEL_KECCAK_ABSORB, 200, 136, 32, NULL},
    [ARMACCEL_HASH_SHA3_512] = {ARMACCEL_KECCAK_ABSORB, 200, 72, 64, NULL},
};

static void wipe(void *at, size_t size)
{
  volatile uint8_t *byte = at;

  while (size--) *byte++ = 0;
}

static bool process(armaccel_hash_t *hash, const uint8_t *blocks, size_t size)
{
  const kind_t *kind = &kinds[hash->kind];
  const uint8_t rate[4] = {kind->block};
  const armaccel_input_t inputs[] = {
      {hash->state, kind->state_size}, {rate, kind->start ? 0 : sizeof rate}, {blocks, size}};
  const armaccel_output_t output = {hash->state, kind->state_size};

  if (armaccel_call(kind->function, inputs, 3, &output, 1) == ARMACCEL_JOB_OK) return true;
  wipe(hash, sizeof *hash);
  hash->kind = FAILED;
  return false;
}

bool armaccel_hash_init(armaccel_hash_t *hash, uint8_t kind)
{
  if (kind >= ARMACCEL_HASHES) return false;
  memset(hash, 0, sizeof *hash);
  hash->kind = kind;
  if (kinds[kind].start) memcpy(hash->state, kinds[kind].start, kinds[kind].state_size);
  return true;
}

bool armaccel_hash_update(armaccel_hash_t *hash, const void *data, size_t size)
{
  const uint8_t *from = data;
  uint8_t block;
  size_t longest;

  if (hash->kind >= FAILED) return false;
  block = kinds[hash->kind].block;
  longest = ARMACCEL_BULK_MAX / block * block;
  hash->size += size;
  while (size) {
    size_t part = size > longest ? longest : size / block * block;

    if (hash->buffered || !part) {
      part = block - hash->buffered;
      if (part > size) part = size;
      memcpy(hash->buffer + hash->buffered, from, part);
      hash->buffered += part;
      if (hash->buffered == block) {
        if (!process(hash, hash->buffer, block)) return false;
        hash->buffered = 0;
      }
    } else if (!process(hash, from, part)) return false;
    from += part;
    size -= part;
  }
  return true;
}

static bool finish_sha2(armaccel_hash_t *hash, uint8_t block)
{
  uint8_t length_size = block / SHA2_LENGTH_SIZE;
  uint32_t size = hash->size;

  hash->buffer[hash->buffered++] = SHA2_PADDING;
  memset(hash->buffer + hash->buffered, 0, block - hash->buffered);
  if (hash->buffered > block - length_size) {
    if (!process(hash, hash->buffer, block)) return false;
    memset(hash->buffer, 0, block);
  }
  hash->buffer[block - 1] = (uint8_t)(size << 3);
  hash->buffer[block - 2] = (uint8_t)(size >> 5);
  hash->buffer[block - 3] = (uint8_t)(size >> 13);
  hash->buffer[block - 4] = (uint8_t)(size >> 21);
  hash->buffer[block - 5] = (uint8_t)(size >> 29);
  return process(hash, hash->buffer, block);
}

static bool finish_sha3(armaccel_hash_t *hash, uint8_t block)
{
  memset(hash->buffer + hash->buffered, 0, block - hash->buffered);
  hash->buffer[hash->buffered] = SHA3_PADDING;
  hash->buffer[block - 1] |= SHA3_LAST;
  return process(hash, hash->buffer, block);
}

bool armaccel_hash_final(armaccel_hash_t *hash, uint8_t *digest)
{
  const kind_t *kind = &kinds[hash->kind];
  bool ok = hash->kind < FAILED && (kind->start ? finish_sha2(hash, kind->block) : finish_sha3(hash, kind->block));

  if (ok) memcpy(digest, hash->state, kind->digest);
  wipe(hash, sizeof *hash);
  hash->kind = FAILED;
  return ok;
}

static bool start_hmac(armaccel_hash_t *hash, uint8_t kind, const uint8_t key[LONGEST_BLOCK], uint8_t pad)
{
  uint8_t block[LONGEST_BLOCK];
  bool ok;

  for (uint8_t i = 0; i < kinds[kind].block; i++) block[i] = key[i] ^ pad;
  ok = armaccel_hash_init(hash, kind) && armaccel_hash_update(hash, block, kinds[kind].block);
  wipe(block, sizeof block);
  return ok;
}

bool armaccel_hmac(uint8_t kind, const void *key, size_t key_size, const void *data, size_t size, uint8_t *mac)
{
  armaccel_hash_t hash;
  uint8_t block[LONGEST_BLOCK] = {0}, digest[LONGEST_DIGEST];
  bool ok;

  if (kind >= ARMACCEL_HASHES) return false;
  if (key_size <= kinds[kind].block) {
    memcpy(block, key, key_size);
    ok = true;
  } else
    ok = armaccel_hash_init(&hash, kind) && armaccel_hash_update(&hash, key, key_size) &&
         armaccel_hash_final(&hash, block);
  ok = ok && start_hmac(&hash, kind, block, INNER_PAD) && armaccel_hash_update(&hash, data, size) &&
       armaccel_hash_final(&hash, digest) && start_hmac(&hash, kind, block, OUTER_PAD) &&
       armaccel_hash_update(&hash, digest, kinds[kind].digest) && armaccel_hash_final(&hash, mac);
  wipe(&hash, sizeof hash);
  wipe(block, sizeof block);
  wipe(digest, sizeof digest);
  return ok;
}
