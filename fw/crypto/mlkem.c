#include <stdint.h>
#include <string.h>
#include "mlkem.h"
#include "sha3.h"
#include "workspace.h"

#define MLKEM_N 256
#define MLKEM_Q 3329
#define MLKEM_ETA2 2
#define MLKEM_KMAX 3
#define MLKEM_ETAMAX 3

#define MLKEM_INLINE inline __attribute__((always_inline))

#define POLY12_BYTES 384

struct mlkem_params {
  uint8_t k, eta1, du, dv;
  uint16_t ek_len, dk_len, ct_len;
};
#define MLKEM_PARAMS(k_, eta1_, du_, dv_)                                                                              \
  {k_, eta1_, du_, dv_, POLY12_BYTES * (k_) + 32, 2 * POLY12_BYTES * (k_) + 96, 32 * ((du_) * (k_) + (dv_))}

static const struct mlkem_params mlkem512 = MLKEM_PARAMS(2, 3, 10, 4);
static const struct mlkem_params mlkem768 = MLKEM_PARAMS(3, 2, 10, 4);

_Static_assert(POLY12_BYTES * 2 + 32 == MLKEM512_EK_LEN && 32 * (10 * 2 + 4) == MLKEM512_CT_LEN &&
                   POLY12_BYTES * 4 + 96 == MLKEM512_DK_LEN,
               "ML-KEM-512 sizes");
_Static_assert(POLY12_BYTES * 3 + 32 == MLKEM768_EK_LEN && 32 * (10 * 3 + 4) == MLKEM768_CT_LEN &&
                   POLY12_BYTES * 6 + 96 == MLKEM768_DK_LEN,
               "ML-KEM-768 sizes");

typedef uint16_t poly[MLKEM_N];

struct mlkem_ws {
  poly a;
  poly acc;
  uint8_t y[MLKEM_KMAX * POLY12_BYTES];
  uint8_t buf[64 * MLKEM_ETAMAX];
  struct sha3_context xof;
  uint8_t seed[34];
  uint8_t in[64];
  uint8_t out[64];
  uint8_t kbar[32];
};
static struct mlkem_ws *mlkem_ws;
#define ws (*mlkem_ws)

static bool ws_acquire(void)
{
  if (mlkem_ws != NULL) return false;
  mlkem_ws = (struct mlkem_ws *)workspace_acquire(sizeof(struct mlkem_ws));
  return mlkem_ws != NULL;
}

static void ws_release(void)
{
  workspace_release(mlkem_ws, sizeof(struct mlkem_ws));
  mlkem_ws = NULL;
}

#include "mlkem_tables.h"

#define INT_BITS ((int)(sizeof(int) * 8))

static inline unsigned csubq(unsigned x)
{
  int r = (int)x - MLKEM_Q;
  r += MLKEM_Q & (r >> (INT_BITS - 1));
  return (unsigned)r;
}

static MLKEM_INLINE unsigned divq(unsigned v)
{
  unsigned t = ((v >> 11) * 2519u) >> 12;
  int r = (int)(v - t * MLKEM_Q);
  for (int i = 0; i < 2; i++) {
    int ge = ~((r - MLKEM_Q) >> (INT_BITS - 1));
    t -= (unsigned)ge;
    r -= MLKEM_Q & ge;
  }
  return t;
}

static inline uint16_t reduce24(unsigned v)
{
  unsigned t = ((v >> 11) * 2519u) >> 12;
  return (uint16_t)csubq(csubq(v - t * MLKEM_Q));
}

static inline uint16_t fqmul(uint16_t a, uint16_t b)
{ return reduce24((unsigned)a * b); }

static inline uint16_t fqadd(uint16_t a, uint16_t b)
{ return (uint16_t)csubq((unsigned)a + b); }

static inline uint16_t fqsub(uint16_t a, uint16_t b)
{ return (uint16_t)csubq((unsigned)a + MLKEM_Q - b); }

static void mlkem_ntt(uint16_t *f)
{
  unsigned k = 1;
  for (unsigned len = 128; len >= 2; len >>= 1)
    for (unsigned start = 0; start < MLKEM_N; start += 2 * len) {
      uint16_t zeta = mlkem_zetas[k++];
      for (unsigned j = start; j < start + len; j++) {
        uint16_t t = fqmul(zeta, f[j + len]);
        f[j + len] = fqsub(f[j], t);
        f[j] = fqadd(f[j], t);
      }
    }
}

static void mlkem_invntt(uint16_t *f)
{
  unsigned k = 127;
  for (unsigned len = 2; len <= 128; len <<= 1)
    for (unsigned start = 0; start < MLKEM_N; start += 2 * len) {
      uint16_t zeta = mlkem_zetas[k--];
      for (unsigned j = start; j < start + len; j++) {
        uint16_t t = f[j];
        f[j] = fqadd(t, f[j + len]);
        f[j + len] = fqmul(zeta, fqsub(f[j + len], t));
      }
    }
  for (unsigned j = 0; j < MLKEM_N; j++) f[j] = fqmul(f[j], 3303);
}

static void mlkem_basemul_acc(uint16_t *acc, const uint16_t *a, const uint8_t *b)
{
  for (unsigned i = 0; i < 128; i++, b += 3) {
    uint16_t a0 = a[2 * i], a1 = a[2 * i + 1];
    uint16_t b0 = (uint16_t)csubq(b[0] | ((unsigned)(b[1] & 0x0F) << 8));
    uint16_t b1 = (uint16_t)csubq((b[1] >> 4) | ((unsigned)b[2] << 4));
    unsigned c0 = (unsigned)a0 * b0 + fqmul(fqmul(a1, b1), mlkem_gammas[i]);
    uint16_t c1 = fqadd(fqmul(a0, b1), fqmul(a1, b0));
    acc[2 * i] = fqadd(acc[2 * i], reduce24(c0));
    acc[2 * i + 1] = fqadd(acc[2 * i + 1], c1);
  }
}

static void hash_h(uint8_t out[32], const uint8_t *in, size_t len)
{
  sha3_256_init(&ws.xof);
  sha3_256_update(&ws.xof, in, len);
  sha3_256_digest(&ws.xof, out);
}

static void hash_g(uint8_t out[64], const uint8_t *in, size_t len)
{
  sha3_512_init(&ws.xof);
  sha3_512_update(&ws.xof, in, len);
  sha3_512_digest(&ws.xof, out);
}

static void prf(const uint8_t s[32], uint8_t n, size_t outlen)
{
  memcpy(ws.seed, s, 32);
  ws.seed[32] = n;
  shake256_init(&ws.xof);
  shake256_update(&ws.xof, ws.seed, 33);
  shake256_squeeze(&ws.xof, ws.buf, outlen);
  sha3_clear(&ws.xof);
}

static void sample_ntt(uint16_t *f, const uint8_t rho[32], uint8_t b0, uint8_t b1)
{
  memcpy(ws.seed, rho, 32);
  ws.seed[32] = b0;
  ws.seed[33] = b1;
  shake128_init(&ws.xof);
  shake128_update(&ws.xof, ws.seed, 34);
  unsigned j = 0;
  while (j < MLKEM_N) {
    shake128_squeeze(&ws.xof, ws.buf, SHAKE128_RATE);
    for (unsigned p = 0; p < SHAKE128_RATE && j < MLKEM_N; p += 3) {
      uint16_t d1 = ws.buf[p] | ((uint16_t)(ws.buf[p + 1] & 0x0F) << 8);
      uint16_t d2 = (ws.buf[p + 1] >> 4) | ((uint16_t)ws.buf[p + 2] << 4);
      if (d1 < MLKEM_Q) f[j++] = d1;
      if (d2 < MLKEM_Q && j < MLKEM_N) f[j++] = d2;
    }
  }
}

static inline uint16_t cbd_coeff(unsigned w, unsigned eta)
{
  int x, y;
  if (eta == 3) {
    x = (int)((w & 1) + ((w >> 1) & 1) + ((w >> 2) & 1));
    y = (int)(((w >> 3) & 1) + ((w >> 4) & 1) + ((w >> 5) & 1));
  } else {
    x = (int)((w & 1) + ((w >> 1) & 1));
    y = (int)(((w >> 2) & 1) + ((w >> 3) & 1));
  }
  int v = x - y;
  return (uint16_t)(v + (MLKEM_Q & (v >> (INT_BITS - 1))));
}

static void cbd(uint16_t *f, unsigned eta, bool add)
{
  const uint8_t *b = ws.buf;
  uint16_t c[4];
  for (unsigned i = 0; i < MLKEM_N; i += 4) {
    if (eta == 3) {
      unsigned bits = b[0] | ((unsigned)b[1] << 8) | ((unsigned)b[2] << 16);
      b += 3;
      c[0] = cbd_coeff(bits, 3);
      c[1] = cbd_coeff(bits >> 6, 3);
      c[2] = cbd_coeff(bits >> 12, 3);
      c[3] = cbd_coeff(bits >> 18, 3);
    } else {
      c[0] = cbd_coeff(b[0], 2);
      c[1] = cbd_coeff(b[0] >> 4, 2);
      c[2] = cbd_coeff(b[1], 2);
      c[3] = cbd_coeff(b[1] >> 4, 2);
      b += 2;
    }
    for (unsigned k = 0; k < 4; k++) f[i + k] = add ? fqadd(f[i + k], c[k]) : c[k];
  }
}

static void encode12(uint8_t *out, const uint16_t *f)
{
  for (unsigned i = 0; i < MLKEM_N; i += 2, out += 3) {
    out[0] = (uint8_t)f[i];
    out[1] = (uint8_t)((f[i] >> 8) | (f[i + 1] << 4));
    out[2] = (uint8_t)(f[i + 1] >> 4);
  }
}

static uint16_t decode12(uint16_t *f, const uint8_t *in)
{
  uint16_t bad = 0;
  for (unsigned i = 0; i < MLKEM_N; i += 2, in += 3) {
    uint16_t d1 = in[0] | ((uint16_t)(in[1] & 0x0F) << 8);
    uint16_t d2 = (in[1] >> 4) | ((uint16_t)in[2] << 4);

    bad |= (uint16_t)((uint16_t)(MLKEM_Q - 1 - d1) >> 15);
    bad |= (uint16_t)((uint16_t)(MLKEM_Q - 1 - d2) >> 15);
    f[i] = (uint16_t)csubq(d1);
    f[i + 1] = (uint16_t)csubq(d2);
  }
  return bad;
}

static MLKEM_INLINE uint16_t compress(uint16_t x, unsigned d)
{ return (uint16_t)((divq(((unsigned)x << (d + 1)) + MLKEM_Q) >> 1) & ((1u << d) - 1)); }
#define compress1(x) compress((x), 1)
#define compress4(x) compress((x), 4)
#define compress10(x) compress((x), 10)
#define compress5(x) compress((x), 5)
#define compress11(x) compress((x), 11)

static MLKEM_INLINE uint16_t decompress(uint16_t y, unsigned d)
{ return (uint16_t)(((unsigned)y * MLKEM_Q + (1u << (d - 1))) >> d); }

struct sink {
  uint8_t *out;
  const uint8_t *cmp;
  uint8_t diff;
};

static void sink_put(struct sink *s, const uint8_t *chunk, size_t n)
{
  if (s->cmp) {
    for (size_t i = 0; i < n; i++) s->diff |= (uint8_t)(chunk[i] ^ s->cmp[i]);
    s->cmp += n;
  } else {
    memcpy(s->out, chunk, n);
    s->out += n;
  }
}

static void encode_compressed(struct sink *s, const uint16_t *f, unsigned d)
{
  uint8_t t[8];
  if (d == 10) {
    for (unsigned i = 0; i < MLKEM_N; i += 4, f += 4) {
      uint16_t t0 = compress(f[0], 10), t1 = compress(f[1], 10);
      uint16_t t2 = compress(f[2], 10), t3 = compress(f[3], 10);
      t[0] = (uint8_t)t0;
      t[1] = (uint8_t)((t0 >> 8) | (t1 << 2));
      t[2] = (uint8_t)((t1 >> 6) | (t2 << 4));
      t[3] = (uint8_t)((t2 >> 4) | (t3 << 6));
      t[4] = (uint8_t)(t3 >> 2);
      sink_put(s, t, 5);
    }
  } else {
    for (unsigned i = 0; i < MLKEM_N; i += 16, f += 16) {
      for (unsigned j = 0; j < 8; j++) t[j] = (uint8_t)(compress(f[2 * j], 4) | (compress(f[2 * j + 1], 4) << 4));
      sink_put(s, t, 8);
    }
  }
}

static void decompress_poly(uint16_t *f, const uint8_t *in, unsigned d)
{
  if (d == 10) {
    for (unsigned i = 0; i < MLKEM_N; i += 4, in += 5, f += 4) {
      f[0] = decompress((uint16_t)(in[0] | ((in[1] & 0x03) << 8)), 10);
      f[1] = decompress((uint16_t)((in[1] >> 2) | ((in[2] & 0x0F) << 6)), 10);
      f[2] = decompress((uint16_t)((in[2] >> 4) | ((in[3] & 0x3F) << 4)), 10);
      f[3] = decompress((uint16_t)((in[3] >> 6) | (in[4] << 2)), 10);
    }
  } else {
    for (unsigned i = 0; i < MLKEM_N; i += 2, in++, f += 2) {
      f[0] = decompress(in[0] & 0x0F, 4);
      f[1] = decompress(in[0] >> 4, 4);
    }
  }
}

static void kpke_keygen(const struct mlkem_params *p, uint8_t *ek, uint8_t *dk)
{
  const uint8_t *rho = ws.out, *sigma = ws.out + 32;
  unsigned k = p->k;
  for (unsigned i = 0; i < k; i++) {
    prf(sigma, (uint8_t)i, 64u * p->eta1);
    cbd(ws.a, p->eta1, false);
    mlkem_ntt(ws.a);
    encode12(dk + i * POLY12_BYTES, ws.a);
  }
  for (unsigned i = 0; i < k; i++) {
    prf(sigma, (uint8_t)(k + i), 64u * p->eta1);
    cbd(ws.acc, p->eta1, false);
    mlkem_ntt(ws.acc);
    for (unsigned j = 0; j < k; j++) {
      sample_ntt(ws.a, rho, (uint8_t)j, (uint8_t)i);
      mlkem_basemul_acc(ws.acc, ws.a, dk + j * POLY12_BYTES);
    }
    encode12(ek + i * POLY12_BYTES, ws.acc);
  }
  memcpy(ek + k * POLY12_BYTES, rho, 32);
}

static void kpke_encrypt(const struct mlkem_params *p, struct sink *s, const uint8_t *ek, const uint8_t m[32],
                         const uint8_t r[32])
{
  unsigned k = p->k;
  const uint8_t *rho = ek + k * POLY12_BYTES;
  for (unsigned j = 0; j < k; j++) {
    prf(r, (uint8_t)j, 64u * p->eta1);
    cbd(ws.a, p->eta1, false);
    mlkem_ntt(ws.a);
    encode12(ws.y + j * POLY12_BYTES, ws.a);
  }
  for (unsigned i = 0; i < k; i++) {
    memset(ws.acc, 0, sizeof ws.acc);
    for (unsigned j = 0; j < k; j++) {
      sample_ntt(ws.a, rho, (uint8_t)i, (uint8_t)j);
      mlkem_basemul_acc(ws.acc, ws.a, ws.y + j * POLY12_BYTES);
    }
    mlkem_invntt(ws.acc);
    prf(r, (uint8_t)(k + i), 64 * MLKEM_ETA2);
    cbd(ws.acc, MLKEM_ETA2, true);
    encode_compressed(s, ws.acc, p->du);
  }
  memset(ws.acc, 0, sizeof ws.acc);
  for (unsigned j = 0; j < k; j++) {
    decode12(ws.a, ek + j * POLY12_BYTES);
    mlkem_basemul_acc(ws.acc, ws.a, ws.y + j * POLY12_BYTES);
  }
  mlkem_invntt(ws.acc);
  prf(r, (uint8_t)(2 * k), 64 * MLKEM_ETA2);
  cbd(ws.acc, MLKEM_ETA2, true);
  for (unsigned i = 0; i < MLKEM_N; i++) {
    uint16_t bit = (m[i >> 3] >> (i & 7)) & 1;
    ws.acc[i] = fqadd(ws.acc[i], (uint16_t)(1665 & -bit));
  }
  encode_compressed(s, ws.acc, p->dv);
}

static void kpke_decrypt(const struct mlkem_params *p, uint8_t out[32], const uint8_t *dk_pke, const uint8_t *c)
{
  memset(ws.acc, 0, sizeof ws.acc);
  for (unsigned j = 0; j < p->k; j++) {
    decompress_poly(ws.a, c + j * 32u * p->du, p->du);
    mlkem_ntt(ws.a);
    mlkem_basemul_acc(ws.acc, ws.a, dk_pke + j * POLY12_BYTES);
  }
  mlkem_invntt(ws.acc);
  decompress_poly(ws.a, c + 32u * p->du * p->k, p->dv);
  memset(out, 0, 32);
  for (unsigned i = 0; i < MLKEM_N; i++) {
    uint16_t w = fqsub(ws.a[i], ws.acc[i]);
    out[i >> 3] |= (uint8_t)(compress1(w) << (i & 7));
  }
}

static void wipe_ws(void)
{ secure_zero(&ws, sizeof ws); }

static void keygen_internal(const struct mlkem_params *p, uint8_t *ek, uint8_t *dk, const uint8_t d[32],
                            const uint8_t z[32])
{
  size_t dk_pke = (size_t)p->k * POLY12_BYTES;
  memcpy(ws.in, d, 32);
  ws.in[32] = p->k;
  hash_g(ws.out, ws.in, 33);
  kpke_keygen(p, ek, dk);
  memcpy(dk + dk_pke, ek, p->ek_len);
  hash_h(dk + dk_pke + p->ek_len, ek, p->ek_len);
  memcpy(dk + dk_pke + p->ek_len + 32, z, 32);
  wipe_ws();
}

static void encaps_internal(const struct mlkem_params *p, uint8_t *ct, uint8_t *ss, const uint8_t *ek)
{
  hash_h(ws.in + 32, ek, p->ek_len);
  hash_g(ws.out, ws.in, 64);
  struct sink s = {ct, NULL, 0};
  kpke_encrypt(p, &s, ek, ws.in, ws.out + 32);
  memcpy(ss, ws.out, 32);
  wipe_ws();
}

static bool check_ek(const struct mlkem_params *p, const uint8_t *ek)
{
  if (ek == NULL) return false;
  uint16_t bad = 0;
  for (unsigned i = 0; i < p->k; i++) bad |= decode12(ws.a, ek + i * POLY12_BYTES);
  secure_zero(ws.a, sizeof ws.a);
  return bad == 0;
}

static bool check_dk(const struct mlkem_params *p, const uint8_t *dk)
{
  uint8_t h[32];
  if (dk == NULL) return false;
  const uint8_t *ek = dk + (size_t)p->k * POLY12_BYTES;
  hash_h(h, ek, p->ek_len);
  bool ok = bytes_equal(h, ek + p->ek_len, 32);
  secure_zero(h, sizeof h);
  return ok;
}

static bool decaps(const struct mlkem_params *p, uint8_t *ss, const uint8_t *ct, const uint8_t *dk)
{
  if (ss == NULL || ct == NULL) return false;
  if (!check_dk(p, dk)) {
    memset(ss, 0, 32);
    return false;
  }
  const uint8_t *ek_pke = dk + (size_t)p->k * POLY12_BYTES;
  const uint8_t *h = ek_pke + p->ek_len;
  const uint8_t *z = h + 32;

  kpke_decrypt(p, ws.in, dk, ct);
  memcpy(ws.in + 32, h, 32);
  hash_g(ws.out, ws.in, 64);

  shake256_init(&ws.xof);
  shake256_update(&ws.xof, z, 32);
  shake256_update(&ws.xof, ct, p->ct_len);
  shake256_squeeze(&ws.xof, ws.kbar, 32);

  struct sink s = {NULL, ct, 0};
  kpke_encrypt(p, &s, ek_pke, ws.in, ws.out + 32);

  uint8_t mask = (uint8_t)((uint32_t)(-(int32_t)s.diff) >> 24);
  for (unsigned i = 0; i < 32; i++) ss[i] = (uint8_t)(ws.out[i] ^ (mask & (ws.out[i] ^ ws.kbar[i])));
  wipe_ws();
  return true;
}

static bool api_decaps(const struct mlkem_params *p, uint8_t *ss, const uint8_t *ct, const uint8_t *dk)
{
  if (ss == NULL || ct == NULL) return false;
  bool ok = ws_acquire();
  if (ok) {
    ok = decaps(p, ss, ct, dk);
    ws_release();
  }
  if (!ok) memset(ss, 0, 32);
  return ok;
}

static bool api_keygen(const struct mlkem_params *p, uint8_t *ek, uint8_t *dk, const uint8_t d[32], const uint8_t z[32])
{
  if (ek == NULL || dk == NULL || d == NULL || z == NULL || !ws_acquire()) return false;
  keygen_internal(p, ek, dk, d, z);
  ws_release();
  return true;
}

static bool api_encaps(const struct mlkem_params *p, uint8_t *ct, uint8_t *ss, const uint8_t *ek, const uint8_t m[32])
{
  if (ct == NULL || ss == NULL || m == NULL || !ws_acquire()) return false;
  bool ok = check_ek(p, ek);
  if (ok) {
    memcpy(ws.in, m, 32);
    encaps_internal(p, ct, ss, ek);
  }
  ws_release();
  return ok;
}

#define MLKEM_API(level)                                                                                               \
  bool mlkem##level##_keygen(uint8_t ek[MLKEM##level##_EK_LEN], uint8_t dk[MLKEM##level##_DK_LEN],                     \
                             const uint8_t d[32], const uint8_t z[32])                                                 \
  { return api_keygen(&mlkem##level, ek, dk, d, z); }                                                                  \
  bool mlkem##level##_encaps(uint8_t ct[MLKEM##level##_CT_LEN], uint8_t ss[32],                                        \
                             const uint8_t ek[MLKEM##level##_EK_LEN], const uint8_t m[32])                             \
  { return api_encaps(&mlkem##level, ct, ss, ek, m); }                                                                 \
  bool mlkem##level##_decaps(uint8_t ss[32], const uint8_t ct[MLKEM##level##_CT_LEN],                                  \
                             const uint8_t dk[MLKEM##level##_DK_LEN])                                                  \
  { return api_decaps(&mlkem##level, ss, ct, dk); }

MLKEM_API(512)
MLKEM_API(768)
