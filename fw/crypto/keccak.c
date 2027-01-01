#include <string.h>
#include "keccak.h"

#define ROUNDS 24
#define LANES 25
#define PLANE 5

static const uint64_t round_constants[ROUNDS] = {
    0x0000000000000001, 0x0000000000008082, 0x800000000000808a, 0x8000000080008000, 0x000000000000808b,
    0x0000000080000001, 0x8000000080008081, 0x8000000000008009, 0x000000000000008a, 0x0000000000000088,
    0x0000000080008009, 0x000000008000000a, 0x000000008000808b, 0x800000000000008b, 0x8000000000008089,
    0x8000000000008003, 0x8000000000008002, 0x8000000000000080, 0x000000000000800a, 0x800000008000000a,
    0x8000000080008081, 0x8000000000008080, 0x0000000080000001, 0x8000000080008008,
};

static inline uint64_t rotate(uint64_t x, unsigned by)
{ return x << by | x >> (64 - by); }

static inline void theta(uint64_t a[LANES])
{
  uint64_t c[PLANE];

  for (unsigned x = 0; x < PLANE; x++) c[x] = a[x] ^ a[x + 5] ^ a[x + 10] ^ a[x + 15] ^ a[x + 20];
  for (unsigned x = 0; x < PLANE; x++) {
    uint64_t d = c[x ? x - 1 : 4] ^ rotate(c[x < 4 ? x + 1 : 0], 1);
    for (unsigned y = x; y < LANES; y += PLANE) a[y] ^= d;
  }
}

static inline void rho_pi(uint64_t a[LANES])
{
  uint64_t first = a[1];

#define MOVE(to, from, by) a[to] = rotate(a[from], by)
  MOVE(1, 6, 44);
  MOVE(6, 9, 20);
  MOVE(9, 22, 61);
  MOVE(22, 14, 39);
  MOVE(14, 20, 18);
  MOVE(20, 2, 62);
  MOVE(2, 12, 43);
  MOVE(12, 13, 25);
  MOVE(13, 19, 8);
  MOVE(19, 23, 56);
  MOVE(23, 15, 41);
  MOVE(15, 4, 27);
  MOVE(4, 24, 14);
  MOVE(24, 21, 2);
  MOVE(21, 8, 55);
  MOVE(8, 16, 45);
  MOVE(16, 5, 36);
  MOVE(5, 3, 28);
  MOVE(3, 18, 21);
  MOVE(18, 17, 15);
  MOVE(17, 11, 10);
  MOVE(11, 7, 6);
  MOVE(7, 10, 3);
#undef MOVE
  a[10] = rotate(first, 1);
}

static inline void chi(uint64_t a[LANES])
{
  for (unsigned y = 0; y < LANES; y += PLANE) {
    uint32_t *row = (uint32_t *)(a + y);

    for (unsigned half = 0; half < 2; half++, row++) {
      uint32_t r0 = row[0], r1 = row[2], r2 = row[4], r3 = row[6], r4 = row[8];
      row[0] = r0 ^ (~r1 & r2);
      row[2] = r1 ^ (~r2 & r3);
      row[4] = r2 ^ (~r3 & r4);
      row[6] = r3 ^ (~r4 & r0);
      row[8] = r4 ^ (~r0 & r1);
    }
  }
}

void keccak_f1600(uint8_t state[KECCAK_STATE])
{
  uint64_t a[LANES];

  memcpy(a, state, sizeof a);
  for (unsigned round = 0; round < ROUNDS; round++) {
    theta(a);
    rho_pi(a);
    chi(a);
    a[0] ^= round_constants[round];
  }
  memcpy(state, a, sizeof a);
}
