#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "inner.h"

#define WORDS 8
#define BYTES 32
#define POINT_BYTES 65
#define UNCOMPRESSED 4
#define WINDOW 4
#define WINDOW_POINTS 15
#define COMB_SPACING 64
#define SCALAR_BITS 256

typedef uint32_t p256_field[WORDS];

typedef struct {
  p256_field x, y, z;
} point_t;

#include "p256_tables.h"

void multiply256x256_asm(uint32_t *out, const uint32_t *a, const uint32_t *b);
void square256_asm(uint32_t *out, const uint32_t *a);

#define CHAIN(name, first, next, last)                                                                                 \
  static uint32_t __attribute__((noinline)) name(uint32_t *to, const uint32_t *a, const uint32_t *b)                   \
  {                                                                                                                    \
    uint32_t w, x, y, z;                                                                                               \
                                                                                                                       \
    asm volatile(".syntax unified\n\t"                                                                                 \
                 "ldmia %1!, {%3, %4}\n\tldmia %2!, {%5, %6}\n\t" first " %3, %3, %5\n\t" next                         \
                 " %4, %6\n\tstmia %0!, {%3, %4}\n\t"                                                                  \
                 ".rept 3\n\t"                                                                                         \
                 "ldmia %1!, {%3, %4}\n\tldmia %2!, {%5, %6}\n\t" next " %3, %5\n\t" next                              \
                 " %4, %6\n\tstmia %0!, {%3, %4}\n\t"                                                                  \
                 ".endr\n\t" last                                                                                      \
                 : "+l"(to), "+l"(a), "+l"(b), "=&l"(w), "=&l"(x), "=&l"(y), "=&l"(z)                                  \
                 :                                                                                                     \
                 : "cc", "memory");                                                                                    \
    return w;                                                                                                          \
  }

CHAIN(add_words, "adds", "adcs", "movs %3, #0\n\tadcs %3, %3")
CHAIN(sub_words, "subs", "sbcs", "sbcs %3, %3\n\trsbs %3, %3, #0")

static inline uint32_t hide_from_optimizer(uint32_t value)
{
  asm volatile("" : "+r"(value));
  return value;
}

static void add_prime_if(uint32_t *to, uint32_t condition)
{
  uint32_t mask = hide_from_optimizer(-condition);
  const p256_field prime = {mask, mask, mask, 0, 0, 0, condition, mask};

  add_words(to, to, prime);
}

static void subtract_prime_once(uint32_t *to, uint32_t carry)
{
  static const p256_field prime = {0xffffffff, 0xffffffff, 0xffffffff, 0, 0, 0, 1, 0xffffffff};

  add_prime_if(to, sub_words(to, to, prime) & ~carry);
}

static void add(uint32_t *to, const uint32_t *a, const uint32_t *b)
{ subtract_prime_once(to, add_words(to, a, b)); }

static void subtract(uint32_t *to, const uint32_t *a, const uint32_t *b)
{ add_prime_if(to, sub_words(to, a, b)); }

static void reduce(uint32_t *to, const uint32_t t[2 * WORDS])
{
  uint32_t m0 = t[0], m1 = t[1], m2 = t[2], m3, m4, m5, m6, m7;
  int64_t carry = 0;

#define CANCEL(m, sum) carry += (sum), m = (uint32_t)carry, carry >>= 32
#define KEEP(i, sum) carry += (sum), to[i] = (uint32_t)carry, carry >>= 32
  CANCEL(m3, (int64_t)t[3] + m0);
  CANCEL(m4, (int64_t)t[4] + m1);
  CANCEL(m5, (int64_t)t[5] + m2);
  CANCEL(m6, (int64_t)t[6] + m3 + m0);
  CANCEL(m7, (int64_t)t[7] + m4 + m1 - m0);
  KEEP(0, (int64_t)t[8] + m5 + m2 - m1 + m0);
  KEEP(1, (int64_t)t[9] + m6 + m3 - m2 + m1);
  KEEP(2, (int64_t)t[10] + m7 + m4 - m3 + m2);
  KEEP(3, (int64_t)t[11] + m5 - m4 + m3);
  KEEP(4, (int64_t)t[12] + m6 - m5 + m4);
  KEEP(5, (int64_t)t[13] + m7 - m6 + m5);
  KEEP(6, (int64_t)t[14] - m7 + m6);
  KEEP(7, (int64_t)t[15] + m7);
#undef CANCEL
#undef KEEP
  subtract_prime_once(to, (uint32_t)carry);
}

static void multiply(uint32_t *to, const uint32_t *a, const uint32_t *b)
{
  uint32_t product[2 * WORDS];

  multiply256x256_asm(product, a, b);
  reduce(to, product);
}

static void square(uint32_t *to, const uint32_t *a)
{
  uint32_t product[2 * WORDS];

  square256_asm(product, a);
  reduce(to, product);
}

static void square_times(uint32_t *to, const uint32_t *a, unsigned times)
{
  square(to, a);
  while (--times) square(to, to);
}

static void invert(uint32_t *to, const uint32_t *a)
{
  p256_field ones2, ones4, ones8, t, ones30, ones32;

  square(t, a);
  multiply(ones2, t, a);
  square_times(t, ones2, 2);
  multiply(ones4, t, ones2);
  square_times(t, ones4, 4);
  multiply(ones8, t, ones4);
  square_times(t, ones8, 8);
  multiply(t, t, ones8);
  square_times(t, t, 8);
  multiply(t, t, ones8);
  square_times(t, t, 4);
  multiply(t, t, ones4);
  square_times(t, t, 2);
  multiply(ones30, t, ones2);
  square_times(t, ones30, 2);
  multiply(ones32, t, ones2);
  square_times(t, ones32, 32);
  multiply(t, t, a);
  square_times(t, t, 128);
  multiply(t, t, ones32);
  square_times(t, t, 32);
  multiply(t, t, ones32);
  square_times(t, t, 30);
  multiply(t, t, ones30);
  square_times(t, t, 2);
  multiply(to, t, a);
}

static uint32_t is_zero(const uint32_t *a)
{
  uint32_t any = 0;

  for (unsigned i = 0; i < WORDS; i++) any |= a[i];
  return hide_from_optimizer(((any | -any) >> 31) ^ 1);
}

static void copy_if(void *to, const void *from, uint32_t condition, unsigned words)
{
  uint32_t *t = to, mask = hide_from_optimizer(-condition);
  const uint32_t *f = from;

  while (words--) {
    *t ^= (*t ^ *f++) & mask;
    t++;
  }
}

static void double_point(point_t *p)
{
  p256_field delta, gamma, beta, alpha, t;

  square(delta, p->z);
  square(gamma, p->y);
  multiply(beta, p->x, gamma);
  subtract(t, p->x, delta);
  add(delta, p->x, delta);
  multiply(t, t, delta);
  add(alpha, t, t);
  add(alpha, alpha, t);
  multiply(t, p->y, p->z);
  add(p->z, t, t);
  add(beta, beta, beta);
  add(beta, beta, beta);
  add(t, beta, beta);
  square(p->x, alpha);
  subtract(p->x, p->x, t);
  subtract(beta, beta, p->x);
  multiply(t, alpha, beta);
  add(gamma, gamma, gamma);
  square(gamma, gamma);
  add(gamma, gamma, gamma);
  subtract(p->y, t, gamma);
}

static void add_point(point_t *p, const point_t *q, bool affine)
{
  const uint32_t p_infinite = is_zero(p->z), q_infinite = is_zero(q->z);
  p256_field u, s, h, r, t;
  point_t sum;

  square(t, p->z);
  multiply(h, q->x, t);
  multiply(t, t, p->z);
  multiply(r, q->y, t);
  if (affine) {
    memcpy(u, p->x, sizeof u);
    memcpy(s, p->y, sizeof s);
    memcpy(sum.z, p->z, sizeof sum.z);
  } else {
    square(t, q->z);
    multiply(u, p->x, t);
    multiply(t, t, q->z);
    multiply(s, p->y, t);
    multiply(sum.z, p->z, q->z);
  }
  subtract(h, h, u);
  subtract(r, r, s);
  if (is_zero(h) & (p_infinite ^ 1) & (q_infinite ^ 1)) {
    if (is_zero(r)) double_point(p);
    else memset(p, 0, sizeof *p);
    return;
  }
  multiply(sum.z, sum.z, h);
  square(t, h);
  multiply(u, u, t);
  multiply(t, t, h);
  multiply(s, s, t);
  square(sum.x, r);
  subtract(sum.x, sum.x, t);
  subtract(sum.x, sum.x, u);
  subtract(sum.x, sum.x, u);
  subtract(u, u, sum.x);
  multiply(sum.y, r, u);
  subtract(sum.y, sum.y, s);
  copy_if(&sum, q, p_infinite, sizeof sum / sizeof(uint32_t));
  copy_if(&sum, p, q_infinite, sizeof sum / sizeof(uint32_t));
  *p = sum;
}

static void decode_words(uint32_t *to, const uint8_t *from)
{
  for (unsigned i = 0; i < WORDS; i++) to[i] = br_dec32be(from + BYTES - 4 - 4 * i);
}

static uint32_t decode_coordinate(uint32_t *to, const uint8_t *from)
{
  p256_field reduced;

  decode_words(to, from);
  memcpy(reduced, to, sizeof reduced);
  subtract_prime_once(reduced, 0);
  if (memcmp(reduced, to, sizeof reduced)) return 0;
  multiply(to, to, square_of_radix);
  return 1;
}

static uint32_t decode_point(point_t *p, const uint8_t *from, size_t length)
{
  p256_field left, right;

  if (length != POINT_BYTES || *from != UNCOMPRESSED || !decode_coordinate(p->x, from + 1) ||
      !decode_coordinate(p->y, from + 1 + BYTES))
    return 0;
  memcpy(p->z, one, sizeof one);
  square(right, p->x);
  subtract(right, right, one);
  subtract(right, right, one);
  subtract(right, right, one);
  multiply(right, right, p->x);
  add(right, right, curve_b);
  square(left, p->y);
  subtract(left, left, right);
  return is_zero(left);
}

static void encode_coordinate(uint8_t *to, const uint32_t *from)
{
  uint32_t wide[2 * WORDS] = {0};
  p256_field plain;

  memcpy(wide, from, sizeof plain);
  reduce(plain, wide);
  for (unsigned i = 0; i < WORDS; i++) br_enc32be(to + BYTES - 4 - 4 * i, plain[i]);
}

static uint32_t encode_point(uint8_t *to, point_t *p)
{
  p256_field inverse, t;
  uint32_t finite = is_zero(p->z) ^ 1;

  invert(inverse, p->z);
  square(t, inverse);
  multiply(p->x, p->x, t);
  multiply(t, t, inverse);
  multiply(p->y, p->y, t);
  *to = UNCOMPRESSED;
  encode_coordinate(to + 1, p->x);
  encode_coordinate(to + 1 + BYTES, p->y);
  return finite;
}

static uint32_t is_equal(uint32_t a, uint32_t b)
{ return hide_from_optimizer(((a ^ b) - 1) >> 31); }

static void add_window(point_t *p, const point_t table[WINDOW_POINTS], const uint32_t *scalar, unsigned bit)
{
  const uint32_t digit = scalar[bit / 32] >> bit % 32 & WINDOW_POINTS;
  point_t chosen = {0};

  for (uint32_t i = 0; i < WINDOW_POINTS; i++)
    copy_if(&chosen, &table[i], is_equal(digit, i + 1), sizeof chosen / sizeof(uint32_t));
  add_point(p, &chosen, false);
}

static void add_comb(point_t *p, const uint32_t *scalar, unsigned bit)
{
  point_t chosen = {0};
  uint32_t digit = 0;

  for (unsigned i = WINDOW; i--;) {
    unsigned at = bit + i * COMB_SPACING;

    digit = digit << 1 | (scalar[at / 32] >> at % 32 & 1);
  }
  for (uint32_t i = 0; i < WINDOW_POINTS; i++)
    copy_if(&chosen, generator_comb[i], is_equal(digit, i + 1), sizeof generator_comb[i] / sizeof(uint32_t));
  copy_if(chosen.z, one, is_equal(digit, 0) ^ 1, WORDS);
  add_point(p, &chosen, true);
}

static void fill_window(point_t table[WINDOW_POINTS], const point_t *p)
{
  table[0] = *p;
  for (unsigned i = 1; i < WINDOW_POINTS; i++) {
    if (i % 2) {
      table[i] = table[i / 2];
      double_point(&table[i]);
    } else {
      table[i] = table[i - 1];
      add_point(&table[i], p, true);
    }
  }
}

static uint32_t combine(uint8_t *out, const point_t *p, const uint8_t *p_scalar, const uint8_t *g_scalar)
{
  point_t table[WINDOW_POINTS], sum = {0};
  p256_field k, g;

  if (p) {
    decode_words(k, p_scalar);
    fill_window(table, p);
  }
  if (g_scalar) decode_words(g, g_scalar);
  for (unsigned bit = p ? SCALAR_BITS : COMB_SPACING; bit--;) {
    double_point(&sum);
    if (p && bit % WINDOW == 0) add_window(&sum, table, k, bit);
    if (g_scalar && bit < COMB_SPACING) add_comb(&sum, g, bit);
  }
  return encode_point(out, &sum);
}

static const unsigned char *generator(int curve, size_t *length)
{
  (void)curve;
  *length = br_secp256r1.generator_len;
  return br_secp256r1.generator;
}

static const unsigned char *order(int curve, size_t *length)
{
  (void)curve;
  *length = br_secp256r1.order_len;
  return br_secp256r1.order;
}

static size_t x_offset(int curve, size_t *length)
{
  (void)curve;
  *length = BYTES;
  return 1;
}

static uint32_t mul(unsigned char *point, size_t length, const unsigned char *scalar, size_t scalar_length, int curve)
{
  point_t p;

  (void)curve;
  return scalar_length == BYTES && decode_point(&p, point, length) && combine(point, &p, scalar, NULL);
}

static size_t mulgen(unsigned char *out, const unsigned char *scalar, size_t scalar_length, int curve)
{
  (void)curve;
  return scalar_length == BYTES && combine(out, NULL, NULL, scalar) ? POINT_BYTES : 0;
}

static uint32_t muladd(unsigned char *point, const unsigned char *other, size_t length, const unsigned char *x,
                       size_t x_length, const unsigned char *y, size_t y_length, int curve)
{
  point_t p;

  (void)curve;
  return !other && x_length == BYTES && y_length == BYTES && decode_point(&p, point, length) &&
         combine(point, &p, x, y);
}

const br_ec_impl p256_curve = {(uint32_t)1 << BR_EC_secp256r1, generator, order, x_offset, mul, mulgen, muladd};
