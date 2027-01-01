#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "mldsa.h"
#include "sha3.h"
#include "workspace.h"

#define MLDSA_N 256
#define MLDSA_Q 8380417
#define MLDSA_D 13
#define MLDSA_TAU 39
#define MLDSA_LAMBDA 128
#define MLDSA_GAMMA1 (1 << 17)
#define MLDSA_GAMMA2 ((MLDSA_Q - 1) / 88)
#define MLDSA_K 4
#define MLDSA_L 4
#define MLDSA_ETA 2
#define MLDSA_BETA (MLDSA_TAU * MLDSA_ETA)
#define MLDSA_OMEGA 80

#define MLDSA_CTILDE_BYTES (MLDSA_LAMBDA / 4)
#define MLDSA_T1_BITS 10
#define MLDSA_Z_BITS 18
#define MLDSA_W1_M ((MLDSA_Q - 1) / (2 * MLDSA_GAMMA2))
#define MLDSA_W1_BITS 6
#define MLDSA_ETA_BITS 3
#define MLDSA_POLY_T1_BYTES (32 * MLDSA_T1_BITS)
#define MLDSA_POLY_Z_BYTES (32 * MLDSA_Z_BITS)
#define MLDSA_POLY_ETA_BYTES (32 * MLDSA_ETA_BITS)
#define MLDSA_POLY_T0_BYTES (32 * MLDSA_D)
#define MLDSA_POLY_W1_BYTES (32 * MLDSA_W1_BITS)
#define MLDSA_SIG_Z_OFF MLDSA_CTILDE_BYTES
#define MLDSA_SIG_H_OFF (MLDSA_CTILDE_BYTES + MLDSA_L * MLDSA_POLY_Z_BYTES)
#define MLDSA_SHAKE128_RATE 168
#define MLDSA_SHAKE256_RATE 136

_Static_assert((MLDSA_Q - 1) % 88 == 0 && MLDSA_GAMMA2 == 95232, "gamma2");
_Static_assert((MLDSA_Q - 1) % (2 * MLDSA_GAMMA2) == 0 && MLDSA_W1_M == 44, "m");
_Static_assert(MLDSA_BETA == 78, "beta");
_Static_assert(32 + 32 * MLDSA_K * MLDSA_T1_BITS == MLDSA44_PK_LEN, "pk length (Table 2)");
_Static_assert(MLDSA_CTILDE_BYTES + MLDSA_L * 32 * MLDSA_Z_BITS + MLDSA_OMEGA + MLDSA_K == MLDSA44_SIG_LEN,
               "sig length (Table 2)");
_Static_assert(32 + 32 + 64 + 32 * ((MLDSA_K + MLDSA_L) * MLDSA_ETA_BITS + MLDSA_D * MLDSA_K) == MLDSA44_SK_LEN,
               "sk length (Table 2)");

typedef uint32_t mldsa_coeff;
typedef mldsa_coeff mldsa_poly[MLDSA_N];

#define INT_BITS ((int)(sizeof(int) * 8))
_Static_assert(sizeof(int) >= 3, "int must hold 24 bits");

struct mldsa_ws {
  mldsa_poly vhat[MLDSA_L];
  mldsa_poly apoly;
  uint8_t xbuf[MLDSA_POLY_W1_BYTES];
  int8_t c[MLDSA_N];
  uint8_t cpos[MLDSA_TAU];
  int8_t csgn[MLDSA_TAU];
  struct sha3_context xof;
  uint8_t mu[64];
  uint8_t rhopp[64];
  uint8_t seed[66];
  uint8_t ctilde2[MLDSA_CTILDE_BYTES];
  uint8_t signs[8];
  mldsa_poly w[MLDSA_K];
};
#define MLDSA_WS_SMALL (offsetof(struct mldsa_ws, w) + 2 * sizeof(mldsa_poly))
#define MLDSA_WS_FULL sizeof(struct mldsa_ws)

static struct mldsa_ws *mldsa_ws;
#define ws (*mldsa_ws)

static bool ws_acquire(size_t len)
{
  if (mldsa_ws) return false;
  mldsa_ws = (struct mldsa_ws *)workspace_acquire(len);
  return mldsa_ws != NULL;
}

static void ws_release(size_t len)
{
  workspace_release(mldsa_ws, len);
  mldsa_ws = NULL;
}

static inline int neg_mask(int v)
{ return v >> (INT_BITS - 1); }

static inline mldsa_coeff add_q(mldsa_coeff a, mldsa_coeff b)
{
  int r = (int)a - MLDSA_Q + (int)b;
  return (mldsa_coeff)(r + (MLDSA_Q & neg_mask(r)));
}

static inline mldsa_coeff sub_q(mldsa_coeff a, mldsa_coeff b)
{
  int r = (int)a - (int)b;
  return (mldsa_coeff)(r + (MLDSA_Q & neg_mask(r)));
}

static inline mldsa_coeff to_q(int v)
{ return (mldsa_coeff)(v + (MLDSA_Q & neg_mask(v))); }

static inline int centered(mldsa_coeff x)
{
  int v = (int)x;
  return v - (MLDSA_Q & neg_mask((MLDSA_Q - 1) / 2 - v));
}

static inline int abs_ct(int v)
{
  int m = neg_mask(v);
  return (v ^ m) - m;
}

static const int32_t mldsa_zetas[MLDSA_N] = {
    0,       4808194, 3765607, 3761513, 5178923, 5496691, 5234739, 5178987, 7778734, 3542485, 2682288, 2129892, 3764867,
    7375178, 557458,  7159240, 5010068, 4317364, 2663378, 6705802, 4855975, 7946292, 676590,  7044481, 5152541, 1714295,
    2453983, 1460718, 7737789, 4795319, 2815639, 2283733, 3602218, 3182878, 2740543, 4793971, 5269599, 2101410, 3704823,
    1159875, 394148,  928749,  1095468, 4874037, 2071829, 4361428, 3241972, 2156050, 3415069, 1759347, 7562881, 4805951,
    3756790, 6444618, 6663429, 4430364, 5483103, 3192354, 556856,  3870317, 2917338, 1853806, 3345963, 1858416, 3073009,
    1277625, 5744944, 3852015, 4183372, 5157610, 5258977, 8106357, 2508980, 2028118, 1937570, 4564692, 2811291, 5396636,
    7270901, 4158088, 1528066, 482649,  1148858, 5418153, 7814814, 169688,  2462444, 5046034, 4213992, 4892034, 1987814,
    5183169, 1736313, 235407,  5130263, 3258457, 5801164, 1787943, 5989328, 6125690, 3482206, 4197502, 7080401, 6018354,
    7062739, 2461387, 3035980, 621164,  3901472, 7153756, 2925816, 3374250, 1356448, 5604662, 2683270, 5601629, 4912752,
    2312838, 7727142, 7921254, 348812,  8052569, 1011223, 6026202, 4561790, 6458164, 6143691, 1744507, 1753,    6444997,
    5720892, 6924527, 2660408, 6600190, 8321269, 2772600, 1182243, 87208,   636927,  4415111, 4423672, 6084020, 5095502,
    4663471, 8352605, 822541,  1009365, 5926272, 6400920, 1596822, 4423473, 4620952, 6695264, 4969849, 2678278, 4611469,
    4829411, 635956,  8129971, 5925040, 4234153, 6607829, 2192938, 6653329, 2387513, 4768667, 8111961, 5199961, 3747250,
    2296099, 1239911, 4541938, 3195676, 2642980, 1254190, 8368000, 2998219, 141835,  8291116, 2513018, 7025525, 613238,
    7070156, 6161950, 7921677, 6458423, 4040196, 4908348, 2039144, 6500539, 7561656, 6201452, 6757063, 2105286, 6006015,
    6346610, 586241,  7200804, 527981,  5637006, 6903432, 1994046, 2491325, 6987258, 507927,  7192532, 7655613, 6545891,
    5346675, 8041997, 2647994, 3009748, 5767564, 4148469, 749577,  4357667, 3980599, 2569011, 6764887, 1723229, 1665318,
    2028038, 1163598, 5011144, 3994671, 8368538, 7009900, 3020393, 3363542, 214880,  545376,  7609976, 3105558, 7277073,
    508145,  7826699, 860144,  3430436, 140244,  6866265, 6195333, 3123762, 2358373, 6187330, 5365997, 6663603, 2926054,
    7987710, 8077412, 3531229, 4405932, 4606686, 1900052, 7598542, 1054478, 7648983,
};
#define MLDSA_NTT_F 8347681

static inline uint32_t fold(uint32_t x)
{ return (x & 0x7FFFFF) + (x >> 23) * 8191; }

static inline mldsa_coeff mul_q(mldsa_coeff a, mldsa_coeff b)
{
  uint32_t r = fold(a * (b >> 16));

  r = fold(fold(r << 8) + a * (b >> 8 & 0xFF));
  r = fold(fold(r << 8) + a * (b & 0xFF));
  return to_q((int)r - MLDSA_Q);
}

static void mldsa_ntt(mldsa_coeff *w)
{
  unsigned m = 0;
  for (unsigned len = 128; len >= 1; len >>= 1) {
    for (unsigned start = 0; start < MLDSA_N; start += 2 * len) {
      mldsa_coeff z = (mldsa_coeff)mldsa_zetas[++m];
      for (unsigned j = start; j < start + len; j++) {
        mldsa_coeff t = mul_q(z, w[j + len]);
        w[j + len] = sub_q(w[j], t);
        w[j] = add_q(w[j], t);
      }
    }
  }
}

static void mldsa_invntt(mldsa_coeff *w)
{
  unsigned m = MLDSA_N;
  for (unsigned len = 1; len < MLDSA_N; len <<= 1) {
    for (unsigned start = 0; start < MLDSA_N; start += 2 * len) {
      mldsa_coeff z = (mldsa_coeff)(MLDSA_Q - mldsa_zetas[--m]);
      for (unsigned j = start; j < start + len; j++) {
        mldsa_coeff t = w[j];
        w[j] = add_q(t, w[j + len]);
        w[j + len] = mul_q(z, sub_q(t, w[j + len]));
      }
    }
  }
  for (unsigned j = 0; j < MLDSA_N; j++) w[j] = mul_q(MLDSA_NTT_F, w[j]);
}

static void mldsa_sparse_acc(mldsa_coeff *out, const mldsa_coeff *in, const uint8_t *cpos, const int8_t *csgn)
{
  for (unsigned i = 0; i < MLDSA_TAU; i++) {
    unsigned m = cpos[i], k;
    mldsa_coeff *hi = out + m;
    const mldsa_coeff *tw = in + (MLDSA_N - m);
    if (csgn[i] < 0) {
      for (k = 0; k < MLDSA_N - m; k++) hi[k] -= in[k];
      for (k = 0; k < m; k++) out[k] += tw[k];
    } else {
      for (k = 0; k < MLDSA_N - m; k++) hi[k] += in[k];
      for (k = 0; k < m; k++) out[k] -= tw[k];
    }
  }
}

static void mldsa_pointwise_acc(mldsa_coeff *acc, const mldsa_coeff *a, const mldsa_coeff *b)
{
  for (unsigned n = 0; n < MLDSA_N; n++) acc[n] = add_q(acc[n], mul_q(a[n], b[n]));
}

static int decompose(mldsa_coeff r, int *r0_out)
{
  unsigned x = ((unsigned)r + (MLDSA_GAMMA2 - 1)) >> 11;
  int r1 = (int)((x * 2819u) >> 18);
  int r0 = (int)r - r1 * (2 * MLDSA_GAMMA2);
  int m = neg_mask(MLDSA_W1_M - 1 - r1);
  *r0_out = r0 + m;
  return r1 & ~m;
}

static int power2round(mldsa_coeff r, int *r0_out)
{
  int r1 = (int)(((unsigned)r + (1u << (MLDSA_D - 1)) - 1) >> MLDSA_D);
  *r0_out = (int)r - (r1 << MLDSA_D);
  return r1;
}

static mldsa_coeff shl13_q(int x)
{
  int lo = x & 1023, hi = x >> 10;
  return add_q((mldsa_coeff)(lo << 13), to_q(hi * 8191));
}

static int use_hint_parts(bool h, int r1, int r0)
{
  if (!h) return r1;
  if (r0 > 0) return r1 == MLDSA_W1_M - 1 ? 0 : r1 + 1;
  return r1 == 0 ? MLDSA_W1_M - 1 : r1 - 1;
}

static inline int use_hint(bool h, mldsa_coeff r)
{
  int r0;
  int r1 = decompose(r, &r0);
  return use_hint_parts(h, r1, r0);
}

static void mldsa_unpack(mldsa_coeff *out, const uint8_t *in, unsigned bits, int b, int canon)
{
  const uint8_t *p = in + 32 * bits;
  uint32_t acc = 0;
  unsigned have = 0;
  for (unsigned k = MLDSA_N; k-- > 0;) {
    while (have < bits) {
      acc = (acc << 8) | *--p;
      have += 8;
    }
    have -= bits;
    int v = b - (int)((acc >> have) & ((1u << bits) - 1));
    acc &= (1u << have) - 1;
    out[k] = canon ? to_q(v) : (mldsa_coeff)v;
  }
}

static void mldsa_pack(uint8_t *out, const mldsa_coeff *in, unsigned bits, int b)
{
  uint32_t acc = 0;
  unsigned have = 0;
  for (unsigned k = 0; k < MLDSA_N; k++) {
    unsigned f = (unsigned)(b ? b - (int)in[k] : (int)in[k]) & ((1u << bits) - 1);
    acc |= (uint32_t)f << have;
    for (have += bits; have >= 8; have -= 8) {
      *out++ = (uint8_t)acc;
      acc >>= 8;
    }
  }
}

static void mldsa_decompose_poly(mldsa_coeff *hi, mldsa_coeff *r, int keep)
{
  for (unsigned n = 0; n < MLDSA_N; n++) {
    int r0;
    hi[n] = (mldsa_coeff)decompose(r[n], &r0);
    if (!keep) r[n] = (mldsa_coeff)r0;
  }
}

static void mldsa_power2round(mldsa_coeff *t1, mldsa_coeff *r)
{
  for (unsigned n = 0; n < MLDSA_N; n++) {
    int r0;
    t1[n] = (mldsa_coeff)power2round(r[n], &r0);
    r[n] = (mldsa_coeff)r0;
  }
}

static unsigned mldsa_rej_parse(mldsa_coeff *a, unsigned n, const uint8_t *buf)
{
  for (const uint8_t *b = buf; b < buf + MLDSA_SHAKE128_RATE && n < MLDSA_N; b += 3) {

    uint32_t v = b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)(b[2] & 0x7F) << 16);
    if (v < (uint32_t)MLDSA_Q) a[n++] = (mldsa_coeff)v;
  }
  return n;
}

static unsigned mldsa_rej_eta(mldsa_coeff *s, unsigned n, const uint8_t *buf)
{
  for (unsigned p = 0; p < 2 * MLDSA_SHAKE256_RATE && n < MLDSA_N; p++) {
    unsigned b = (p & 1) ? (unsigned)buf[p >> 1] >> 4 : buf[p >> 1] & 15u;
    if (b < 15) s[n++] = (mldsa_coeff)(MLDSA_ETA - (int)(b - 5 * (b * 205 >> 10)));
  }
  return n;
}

static int mldsa_chknorm(const mldsa_coeff *p, int bound)
{
  int bad = 0;
  for (unsigned n = 0; n < MLDSA_N; n++) bad |= abs_ct((int)p[n]) >= bound;
  return bad;
}

static void mldsa_center(mldsa_coeff *p)
{
  for (unsigned n = 0; n < MLDSA_N; n++) p[n] = (mldsa_coeff)centered(p[n]);
}

static void mldsa_poly_addq(mldsa_coeff *out, const mldsa_coeff *in, int sub)
{
  for (unsigned n = 0; n < MLDSA_N; n++) {
    mldsa_coeff v = to_q((int)in[n]);
    out[n] = sub ? sub_q(out[n], v) : add_q(out[n], v);
  }
}

static void mldsa_fold_t1(mldsa_coeff *acc, const mldsa_coeff *ct1)
{
  for (unsigned n = 0; n < MLDSA_N; n++) acc[n] = add_q(acc[n], shl13_q((int)ct1[n]));
}

static void unpack_poly(mldsa_coeff out[MLDSA_N], const uint8_t *in, unsigned bits, int b)
{ mldsa_unpack(out, in, bits, b, 0); }

static bool sample_in_ball(const uint8_t ctilde[MLDSA_CTILDE_BYTES])
{
  struct sha3_context *h = &ws.xof;
  int8_t *c = ws.c;
  memset(c, 0, MLDSA_N);
  if (!shake256_init(h) || !shake256_update(h, ctilde, MLDSA_CTILDE_BYTES) ||
      !shake256_squeeze(h, ws.signs, sizeof(ws.signs)))
    return false;
  for (unsigned i = MLDSA_N - MLDSA_TAU; i < MLDSA_N; i++) {
    uint8_t j;
    do {
      if (!shake256_squeeze(h, &j, 1)) return false;
    } while (j > i);
    unsigned b = i + MLDSA_TAU - MLDSA_N;
    c[i] = c[j];
    c[j] = ((ws.signs[b >> 3] >> (b & 7)) & 1) ? -1 : 1;
  }
  for (unsigned n = 0, t = 0; n < MLDSA_N; n++)
    if (c[n]) {
      ws.cpos[t] = (uint8_t)n;
      ws.csgn[t++] = c[n];
    }
  return true;
}

static void sparse_mul(mldsa_coeff out[MLDSA_N], const mldsa_coeff in[MLDSA_N])
{
  memset(out, 0, sizeof(mldsa_poly));
  mldsa_sparse_acc(out, in, ws.cpos, ws.csgn);
}

static bool rej_ntt_poly(mldsa_coeff a[MLDSA_N], const uint8_t rho[32], unsigned s, unsigned r)
{
  memcpy(ws.seed, rho, 32);
  ws.seed[32] = (uint8_t)s;
  ws.seed[33] = (uint8_t)r;
  if (!shake128_init(&ws.xof) || !shake128_update(&ws.xof, ws.seed, 34)) return false;
  for (unsigned n = 0; n < MLDSA_N;) {
    if (!shake128_squeeze(&ws.xof, ws.xbuf, MLDSA_SHAKE128_RATE)) return false;
    n = mldsa_rej_parse(a, n, ws.xbuf);
  }
  return true;
}

static bool matrix_row_mul(mldsa_coeff acc[MLDSA_N], const uint8_t rho[32], unsigned i)
{
  memset(acc, 0, sizeof(mldsa_poly));
  for (unsigned j = 0; j < MLDSA_L; j++) {
    if (!rej_ntt_poly(ws.apoly, rho, j, i)) return false;
    mldsa_pointwise_acc(acc, ws.apoly, ws.vhat[j]);
  }
  return true;
}

static bool absorb_w1(struct sha3_context *h, const mldsa_coeff w1[MLDSA_N])
{
  mldsa_pack(ws.xbuf, w1, MLDSA_W1_BITS, 0);
  return shake256_update(h, ws.xbuf, MLDSA_POLY_W1_BYTES);
}

static bool hint_valid(const uint8_t y[MLDSA_OMEGA + MLDSA_K])
{
  unsigned index = 0;
  for (unsigned i = 0; i < MLDSA_K; i++) {
    unsigned end = y[MLDSA_OMEGA + i];
    if (end < index || end > MLDSA_OMEGA) return false;
    unsigned first = index;
    while (index < end) {
      if (index > first && y[index - 1] >= y[index]) return false;
      index++;
    }
  }
  for (unsigned i = index; i < MLDSA_OMEGA; i++)
    if (y[i] != 0) return false;
  return true;
}

static bool decode_zhat(const uint8_t *zbytes)
{
  const mldsa_coeff lim = MLDSA_GAMMA1 - MLDSA_BETA;
  for (unsigned j = 0; j < MLDSA_L; j++) {
    mldsa_coeff *z = ws.vhat[j];
    mldsa_unpack(z, zbytes + (size_t)j * MLDSA_POLY_Z_BYTES, MLDSA_Z_BITS, MLDSA_GAMMA1, 1);
    for (unsigned n = 0; n < MLDSA_N; n++)
      if (z[n] >= lim && z[n] <= MLDSA_Q - lim) return false;
    mldsa_ntt(z);
  }
  return true;
}

static bool verify_core(const uint8_t *pk, const uint8_t *sig, const uint8_t mu[64], struct sha3_context *h)
{
  const uint8_t *rho = pk;
  const uint8_t *t1 = pk + 32;
  const uint8_t *ctilde = sig;
  const uint8_t *zbytes = sig + MLDSA_SIG_Z_OFF;
  const uint8_t *hint = sig + MLDSA_SIG_H_OFF;
  mldsa_coeff *acc = ws.w[0];

  if (!hint_valid(hint)) return false;
  if (!decode_zhat(zbytes)) return false;

  if (!sample_in_ball(ctilde)) return false;

  if (!shake256_init(h) || !shake256_update(h, mu, 64)) return false;
  for (unsigned i = 0; i < MLDSA_K; i++) {
    if (!matrix_row_mul(acc, rho, i)) return false;
    mldsa_invntt(acc);

    unpack_poly(ws.apoly, t1 + (size_t)i * MLDSA_POLY_T1_BYTES, MLDSA_T1_BITS, 0);
    sparse_mul(ws.w[1], ws.apoly);
    mldsa_fold_t1(acc, ws.w[1]);
    mldsa_decompose_poly(ws.w[1], acc, 0);

    unsigned p = i ? hint[MLDSA_OMEGA + i - 1] : 0;
    unsigned end = hint[MLDSA_OMEGA + i];
    for (unsigned n = 0; n < MLDSA_N; n++) {
      bool hb = p < end && hint[p] == n;
      if (hb) p++;
      acc[n] = (mldsa_coeff)use_hint_parts(hb, (int)ws.w[1][n], (int)acc[n]);
    }
    if (!absorb_w1(h, acc)) return false;
  }
  if (!shake256_squeeze(h, ws.ctilde2, MLDSA_CTILDE_BYTES)) return false;

  uint8_t diff = 0;
  for (unsigned i = 0; i < MLDSA_CTILDE_BYTES; i++) diff |= (uint8_t)(ws.ctilde2[i] ^ ctilde[i]);
  return diff == 0;
}

static bool rej_bounded_poly(mldsa_coeff a[MLDSA_N], bool accumulate, uint8_t *packed, const uint8_t rhop[64],
                             unsigned r)
{
  mldsa_coeff *s = ws.apoly;
  memcpy(ws.seed, rhop, 64);
  ws.seed[64] = (uint8_t)(r & 0xFF);
  ws.seed[65] = (uint8_t)(r >> 8);
  if (!shake256_init(&ws.xof) || !shake256_update(&ws.xof, ws.seed, 66)) return false;
  for (unsigned n = 0; n < MLDSA_N;) {
    if (!shake256_squeeze(&ws.xof, ws.xbuf, MLDSA_SHAKE256_RATE)) return false;
    n = mldsa_rej_eta(s, n, ws.xbuf);
  }
  mldsa_pack(packed, s, MLDSA_ETA_BITS, MLDSA_ETA);
  if (!accumulate) memset(a, 0, sizeof(mldsa_poly));
  mldsa_poly_addq(a, s, 0);
  return true;
}

#define SK_S1(sk, j) ((sk) + 128 + (size_t)(j) * MLDSA_POLY_ETA_BYTES)
#define SK_S2(sk, i) ((sk) + 128 + (size_t)(MLDSA_L + (i)) * MLDSA_POLY_ETA_BYTES)
#define SK_T0(sk, i)                                                                                                   \
  ((sk) + 128 + (size_t)(MLDSA_L + MLDSA_K) * MLDSA_POLY_ETA_BYTES + (size_t)(i) * MLDSA_POLY_T0_BYTES)

static bool keygen_core(uint8_t *pk, uint8_t *sk, const uint8_t *xi)
{
  struct sha3_context *h = &ws.xof;
  mldsa_coeff *acc = ws.w[0];

  memcpy(ws.seed, xi, 32);
  ws.seed[32] = MLDSA_K;
  ws.seed[33] = MLDSA_L;
  if (!shake256_init(h) || !shake256_update(h, ws.seed, 34) || !shake256_squeeze(h, pk, 32) ||
      !shake256_squeeze(h, ws.rhopp, 64) || !shake256_squeeze(h, sk + 32, 32))
    return false;
  memcpy(sk, pk, 32);

  for (unsigned j = 0; j < MLDSA_L; j++) {
    if (!rej_bounded_poly(ws.vhat[j], false, SK_S1(sk, j), ws.rhopp, j)) return false;
    mldsa_ntt(ws.vhat[j]);
  }

  for (unsigned i = 0; i < MLDSA_K; i++) {
    if (!matrix_row_mul(acc, pk, i)) return false;
    mldsa_invntt(acc);
    if (!rej_bounded_poly(acc, true, SK_S2(sk, i), ws.rhopp, MLDSA_L + i)) return false;
    mldsa_power2round(ws.apoly, acc);
    mldsa_pack(pk + 32 + (size_t)i * MLDSA_POLY_T1_BYTES, ws.apoly, MLDSA_T1_BITS, 0);
    mldsa_pack(SK_T0(sk, i), acc, MLDSA_D, 1 << (MLDSA_D - 1));
  }

  return shake256_init(h) && shake256_update(h, pk, MLDSA44_PK_LEN) && shake256_squeeze(h, sk + 64, 64);
}

bool mldsa44_keygen(uint8_t pk[MLDSA44_PK_LEN], uint8_t sk[MLDSA44_SK_LEN], const uint8_t xi[MLDSA44_SEED_LEN])
{
  if (!pk || !sk || !xi) return false;
  bool ok = ws_acquire(MLDSA_WS_SMALL);
  if (ok) {
    ok = keygen_core(pk, sk, xi);
    ws_release(MLDSA_WS_SMALL);
  }
  if (!ok) {
    secure_zero(pk, MLDSA44_PK_LEN);
    secure_zero(sk, MLDSA44_SK_LEN);
  }
  return ok;
}

static bool sk_valid(const uint8_t *sk)
{
  int bad = 0;
  for (unsigned k = 0; k < MLDSA_L + MLDSA_K; k++) {
    unpack_poly(ws.apoly, SK_S1(sk, k), MLDSA_ETA_BITS, MLDSA_ETA);
    bad |= mldsa_chknorm(ws.apoly, MLDSA_ETA + 1);
  }
  return bad == 0;
}

static bool expand_mask(mldsa_coeff y[MLDSA_N], unsigned kappa)
{
  uint8_t *bytes = (uint8_t *)y;
  _Static_assert(sizeof(mldsa_poly) >= MLDSA_POLY_Z_BYTES, "mask fits in place");
  memcpy(ws.seed, ws.rhopp, 64);
  ws.seed[64] = (uint8_t)(kappa & 0xFF);
  ws.seed[65] = (uint8_t)(kappa >> 8);
  if (!shake256_init(&ws.xof) || !shake256_update(&ws.xof, ws.seed, 66) ||
      !shake256_squeeze(&ws.xof, bytes, MLDSA_POLY_Z_BYTES))
    return false;
  mldsa_unpack(y, bytes, MLDSA_Z_BITS, MLDSA_GAMMA1, 1);
  return true;
}

static void c_times_packed(mldsa_coeff out[MLDSA_N], mldsa_coeff tmp[MLDSA_N], const uint8_t *poly, unsigned bits,
                           int b)
{
  unpack_poly(tmp, poly, bits, b);
  sparse_mul(out, tmp);
}

static bool sign_core(uint8_t *sig, const uint8_t *sk, const uint8_t mu[64], const uint8_t rnd[32],
                      struct sha3_context *h)
{
  const uint8_t *rho = sk, *key = sk + 32;
  uint8_t *ctilde = sig, *zout = sig + MLDSA_SIG_Z_OFF, *hout = sig + MLDSA_SIG_H_OFF;

  mldsa_coeff *tmp = ws.vhat[0], *r0 = ws.vhat[1], *ct0 = ws.vhat[2], *r1 = ws.vhat[3];

  if (!sk_valid(sk)) return false;

  if (!shake256_init(h) || !shake256_update(h, key, 32) || !shake256_update(h, rnd, 32) ||
      !shake256_update(h, mu, 64) || !shake256_squeeze(h, ws.rhopp, 64))
    return false;

  for (unsigned kappa = 0; kappa + MLDSA_L - 1 <= 0xFFFF; kappa += MLDSA_L) {

    for (unsigned j = 0; j < MLDSA_L; j++) {
      if (!expand_mask(ws.vhat[j], kappa + j)) return false;
      mldsa_ntt(ws.vhat[j]);
    }

    if (!shake256_init(h) || !shake256_update(h, mu, 64)) return false;
    for (unsigned i = 0; i < MLDSA_K; i++) {
      if (!matrix_row_mul(ws.w[i], rho, i)) return false;
      mldsa_invntt(ws.w[i]);
      mldsa_decompose_poly(ws.apoly, ws.w[i], 1);
      if (!absorb_w1(h, ws.apoly)) return false;
    }
    if (!shake256_squeeze(h, ctilde, MLDSA_CTILDE_BYTES)) return false;

    if (!sample_in_ball(ctilde)) return false;
    memset(zout, 0, MLDSA44_SIG_LEN - MLDSA_SIG_Z_OFF);

    bool reject = false;
    for (unsigned j = 0; j < MLDSA_L && !reject; j++) {
      mldsa_coeff *z = ws.vhat[j];
      mldsa_invntt(z);
      mldsa_center(z);
      unpack_poly(ws.apoly, SK_S1(sk, j), MLDSA_ETA_BITS, MLDSA_ETA);
      mldsa_sparse_acc(z, ws.apoly, ws.cpos, ws.csgn);
      if (mldsa_chknorm(z, MLDSA_GAMMA1 - MLDSA_BETA)) reject = true;
      else mldsa_pack(zout + (size_t)j * MLDSA_POLY_Z_BYTES, z, MLDSA_Z_BITS, MLDSA_GAMMA1);
    }

    unsigned ones = 0;
    for (unsigned i = 0; i < MLDSA_K && !reject; i++) {
      mldsa_coeff *w = ws.w[i];
      c_times_packed(r0, tmp, SK_S2(sk, i), MLDSA_ETA_BITS, MLDSA_ETA);
      mldsa_poly_addq(w, r0, 1);
      memcpy(r0, w, sizeof(mldsa_poly));
      mldsa_decompose_poly(r1, r0, 0);
      c_times_packed(ct0, tmp, SK_T0(sk, i), MLDSA_D, 1 << (MLDSA_D - 1));
      if (mldsa_chknorm(r0, MLDSA_GAMMA2 - MLDSA_BETA) | mldsa_chknorm(ct0, MLDSA_GAMMA2)) {
        reject = true;
        break;
      }
      mldsa_poly_addq(w, ct0, 0);
      mldsa_decompose_poly(tmp, w, 1);
      for (unsigned n = 0; n < MLDSA_N; n++) {
        if (tmp[n] != r1[n]) {
          if (ones >= MLDSA_OMEGA) {
            reject = true;
            break;
          }
          hout[ones++] = (uint8_t)n;
        }
      }
      hout[MLDSA_OMEGA + i] = (uint8_t)ones;
    }
    if (!reject) return true;
  }
  return false;
}

bool mldsa44_verify_mu(const uint8_t *pk, size_t pk_len, const uint8_t *sig, size_t sig_len, const uint8_t mu[64])
{
  struct sha3_context h;
  bool held = false;
  bool ok = pk && pk_len == MLDSA44_PK_LEN && sig && sig_len == MLDSA44_SIG_LEN && mu &&
            (held = ws_acquire(MLDSA_WS_SMALL)) && verify_core(pk, sig, mu, &h);
  if (held) ws_release(MLDSA_WS_SMALL);
  secure_zero(&h, sizeof(h));
  return ok;
}

bool mldsa44_sign_mu(uint8_t sig[MLDSA44_SIG_LEN], const uint8_t sk[MLDSA44_SK_LEN], const uint8_t mu[64],
                     const uint8_t rnd[32])
{
  struct sha3_context h;
  bool held = false;
  bool ok = sig && sk && mu && rnd && (held = ws_acquire(MLDSA_WS_FULL)) && sign_core(sig, sk, mu, rnd, &h);
  if (!ok && sig) secure_zero(sig, MLDSA44_SIG_LEN);
  if (held) ws_release(MLDSA_WS_FULL);
  secure_zero(&h, sizeof(h));
  return ok;
}
