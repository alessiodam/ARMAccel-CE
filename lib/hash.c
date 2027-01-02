#include "armaccel.h"
#include <string.h>

#define LONGEST_BLOCK 136
#define LONGEST_DIGEST 64
#define LONGEST_TAIL 256
#define LONGEST_JOB (ARMACCEL_CRYPTO_AREA_SIZE - 204 - LONGEST_BLOCK - LONGEST_TAIL)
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
  memset(at, 0, size);
  asm volatile("" : : "r"(at) : "memory");
}

static bool process(armaccel_hash_t *hash, const armaccel_input_t blocks[3])
{
  const kind_t *kind = &kinds[hash->kind];
  const uint8_t rate[4] = {kind->block};
  const armaccel_input_t inputs[] = {
      {hash->state, kind->state_size}, {rate, kind->start ? 0 : sizeof rate}, blocks[0], blocks[1], blocks[2]};
  const armaccel_output_t output = {hash->state, kind->state_size};

  if (!blocks[0].size && !blocks[1].size && !blocks[2].size) return true;
  if (armaccel_call(kind->function, inputs, 5, &output, 1) == ARMACCEL_JOB_OK) return true;
  wipe(hash, sizeof *hash);
  hash->kind = FAILED;
  return false;
}

static size_t pad(const armaccel_hash_t *hash, uint8_t tail[LONGEST_TAIL], const uint8_t *from, uint8_t size)
{
  uint8_t block = kinds[hash->kind].block;
  uint32_t total = hash->size;
  uint8_t *end;

  memset(tail, 0, LONGEST_TAIL);
  memcpy(tail, from, size);
  if (!kinds[hash->kind].start) {
    tail[size] = SHA3_PADDING;
    tail[block - 1] |= SHA3_LAST;
    return block;
  }
  tail[size] = SHA2_PADDING;
  end = tail + block;
  if (size >= block - block / SHA2_LENGTH_SIZE) end += block;
  end[-1] = (uint8_t)(total << 3);
  end[-2] = (uint8_t)(total >> 5);
  end[-3] = (uint8_t)(total >> 13);
  end[-4] = (uint8_t)(total >> 21);
  end[-5] = (uint8_t)(total >> 29);
  return end - tail;
}

static bool absorb(armaccel_hash_t *hash, const uint8_t *from, size_t size, bool last)
{
  uint8_t block = kinds[hash->kind].block, tail[LONGEST_TAIL];
  size_t longest = LONGEST_JOB / block * block;
  armaccel_input_t blocks[3] = {{hash->buffer, 0}, {from, 0}, {tail, 0}};
  size_t part;
  bool ok;

  hash->size += size;
  if (hash->buffered) {
    part = block - hash->buffered;
    if (part > size) part = size;
    memcpy(hash->buffer + hash->buffered, from, part);
    hash->buffered += part;
    from += part;
    size -= part;
    if (hash->buffered < block) {
      if (!last) return true;
      from = hash->buffer;
      size = hash->buffered;
    } else blocks[0].size = block;
  }
  for (; size >= longest; from += longest, size -= longest) {
    blocks[1] = (armaccel_input_t){from, longest - blocks[0].size};
    if (!process(hash, blocks)) return false;
    from -= blocks[0].size;
    size += blocks[0].size;
    blocks[0].size = 0;
  }
  blocks[1] = (armaccel_input_t){from, size / block * block};
  from += blocks[1].size;
  size -= blocks[1].size;
  if (last) blocks[2].size = pad(hash, tail, from, size);
  ok = process(hash, blocks);
  if (last) wipe(tail, sizeof tail);
  else if (ok) {
    memcpy(hash->buffer, from, size);
    hash->buffered = size;
  }
  return ok;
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
{ return hash->kind < FAILED && absorb(hash, data, size, false); }

static bool finish(armaccel_hash_t *hash, const void *data, size_t size, uint8_t *digest)
{
  uint8_t length = kinds[hash->kind].digest;
  bool ok = absorb(hash, data, size, true);

  if (ok) memcpy(digest, hash->state, length);
  wipe(hash, sizeof *hash);
  hash->kind = FAILED;
  return ok;
}

bool armaccel_hash_final(armaccel_hash_t *hash, uint8_t *digest)
{ return hash->kind < FAILED && finish(hash, NULL, 0, digest); }

static void start_hmac(armaccel_hash_t *hash, uint8_t kind, const uint8_t key[LONGEST_BLOCK], uint8_t pad)
{
  uint8_t block = kinds[kind].block;

  armaccel_hash_init(hash, kind);
  for (uint8_t i = 0; i < block; i++) hash->buffer[i] = key[i] ^ pad;
  hash->size = hash->buffered = block;
}

bool armaccel_hmac(uint8_t kind, const void *key, size_t key_size, const void *data, size_t size, uint8_t *mac)
{
  armaccel_hash_t hash;
  uint8_t block[LONGEST_BLOCK] = {0}, digest[LONGEST_DIGEST];
  bool ok = true;

  if (!armaccel_hash_init(&hash, kind)) return false;
  if (key_size <= kinds[kind].block) memcpy(block, key, key_size);
  else ok = finish(&hash, key, key_size, block);
  if (ok) {
    start_hmac(&hash, kind, block, INNER_PAD);
    ok = finish(&hash, data, size, digest);
  }
  if (ok) {
    start_hmac(&hash, kind, block, OUTER_PAD);
    ok = finish(&hash, digest, kinds[kind].digest, mac);
  }
  wipe(block, sizeof block);
  wipe(digest, sizeof digest);
  return ok;
}
