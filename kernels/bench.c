#include <stdint.h>

enum {
  BENCH_EMPTY,
  BENCH_SUM,
  BENCH_CRC,
  BENCH_SHA,
  BENCH_SORT,
  BENCH_PRIMES,
  BENCH_MUL32,
  BENCH_MUL64,
  BENCH_FLOAT,
  BENCH_MANDEL
};

#define BENCH_MAX 2048

typedef struct {
  uint32_t test, count;
  uint8_t data[BENCH_MAX];
} bench_t;

#define kernel mandelbrot_row
#include "mandelbrot.c"
#undef kernel
#ifndef __arm__
#define kernel bench_ez80
#endif

static uint32_t crc32(const uint8_t *at, uint32_t size)
{
  uint32_t crc = 0xFFFFFFFF;

  while (size--) {
    crc ^= *at++;
    for (uint8_t bit = 0; bit < 8; bit++) crc = crc & 1 ? crc >> 1 ^ 0xEDB88320 : crc >> 1;
  }
  return ~crc;
}

#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))

static uint32_t sha256(const uint8_t *at, uint32_t size)
{
  static const uint32_t k[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
      0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
      0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
      0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
      0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
      0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
      0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
      0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  uint32_t w[64], v[8];

  for (; size >= 64; size -= 64) {
    for (uint8_t i = 0; i < 16; i++, at += 4)
      w[i] = (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
    for (uint8_t i = 16; i < 64; i++) {
      uint32_t a = w[i - 15], b = w[i - 2];
      w[i] = w[i - 16] + w[i - 7] + (ROR(a, 7) ^ ROR(a, 18) ^ a >> 3) + (ROR(b, 17) ^ ROR(b, 19) ^ b >> 10);
    }
    for (uint8_t i = 0; i < 8; i++) v[i] = h[i];
    for (uint8_t i = 0; i < 64; i++) {
      uint32_t a = v[0], e = v[4];
      uint32_t t1 = v[7] + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & v[5]) ^ (~e & v[6])) + k[i] + w[i];
      uint32_t t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & v[1]) ^ (a & v[2]) ^ (v[1] & v[2]));
      v[7] = v[6], v[6] = v[5], v[5] = e, v[4] = v[3] + t1;
      v[3] = v[2], v[2] = v[1], v[1] = a, v[0] = t1 + t2;
    }
    for (uint8_t i = 0; i < 8; i++) h[i] += v[i];
  }
  return h[0];
}

static uint32_t sort(int16_t *at, uint16_t count)
{
  for (uint16_t gap = count / 2; gap; gap /= 2)
    for (uint16_t i = gap; i < count; i++) {
      int16_t value = at[i];
      uint16_t j = i;
      for (; j >= gap && at[j - gap] > value; j -= gap) at[j] = at[j - gap];
      at[j] = value;
    }
  return (uint16_t)at[count / 2];
}

static uint32_t primes(uint16_t limit)
{
  uint32_t found = 1;

  for (uint16_t n = 3; n < limit; n += 2) {
    uint16_t d = 3;
    while (d * d <= n && n % d) d += 2;
    found += d * d > n;
  }
  return found;
}

uint32_t kernel(void *argument)
{
  bench_t *b = argument;
  uint32_t count = b->count, value = 0;

  switch (b->test) {
  case BENCH_SUM:
    for (uint32_t i = 0; i < count; i++) value += b->data[i];
    return value;
  case BENCH_CRC: return crc32(b->data, count);
  case BENCH_SHA: return sha256(b->data, count);
  case BENCH_SORT: return sort((int16_t *)b->data, count / 2);
  case BENCH_PRIMES: return primes(count);
  case BENCH_MUL32:
    for (value = 1; count--;) value = value * 1664525 + 1013904223;
    return value;
  case BENCH_MUL64: {
    uint64_t x = 88172645463325252u;
    while (count--) x = x * 6364136223846793005u + 1442695040888963407u;
    return x >> 32;
  }
  case BENCH_FLOAT: {
    float x = 1, y = 0;
    while (count--) {
      y = y + x * 0.5f;
      x = x * 0.999f - 0.001f;
    }
    return (uint32_t)(int32_t)(y * 1000);
  }
  case BENCH_MANDEL: {
    mandel_t row;
    row.x = -8192, row.y = 400, row.step = 77, row.width = count;
    return mandelbrot_row(&row);
  }
  }
  return 0;
}
