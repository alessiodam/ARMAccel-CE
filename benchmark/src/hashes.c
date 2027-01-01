#include "cases.h"
#include <lwip/cryptography/hash.h>
#include <lwip/cryptography/hmac.h>
#include <lwip/cryptography/passwords.h>

#define LONG_MESSAGE MESSAGE_SIZE
#define SHORT_MESSAGE 256
#define PASSWORD_ROUNDS 100
#define SALT_SIZE 16
#define DERIVED_SIZE 32

static bool hash(uint8_t algorithm, size_t size)
{
  struct tls_hash_context context;

  if (!tls_hash_context_init(&context, algorithm)) return false;
  tls_hash_update(&context, message, size);
  tls_hash_digest(&context, output);
  return true;
}

static bool hash_long(uint8_t algorithm)
{ return hash(algorithm, LONG_MESSAGE); }

static bool hash_short(uint8_t algorithm)
{ return hash(algorithm, SHORT_MESSAGE); }

static bool hmac(uint8_t algorithm)
{
  struct tls_hmac_context context;

  if (!tls_hmac_context_init(&context, algorithm, key, TLS_SHA256_DIGEST_LEN)) return false;
  tls_hmac_update(&context, message, LONG_MESSAGE);
  tls_hmac_digest(&context, output);
  return true;
}

static bool pbkdf2(uint8_t algorithm)
{ return tls_pbkdf2("password", 8, message, SALT_SIZE, output, DERIVED_SIZE, PASSWORD_ROUNDS, algorithm); }

static const case_t cases[] = {
    {"SHA-256 2 KB", hash_long, TLS_HASH_SHA256, 32},
    {"SHA-256 256 B", hash_short, TLS_HASH_SHA256, 32},
    {"SHA-384 2 KB", hash_long, TLS_HASH_SHA384, 48},
    {"SHA-512 2 KB", hash_long, TLS_HASH_SHA512, 64},
    {"SHA-512 256 B", hash_short, TLS_HASH_SHA512, 64},
    {"SHA3-256 2 KB", hash_long, TLS_HASH_SHA3_256, 32},
    {"SHA3-512 2 KB", hash_long, TLS_HASH_SHA3_512, 64},
    {"HMAC-SHA256 2 KB", hmac, TLS_HASH_SHA256, 32},
    {"PBKDF2-256 x100", pbkdf2, TLS_HASH_SHA256, DERIVED_SIZE},
    {"PBKDF2-512 x100", pbkdf2, TLS_HASH_SHA512, DERIVED_SIZE},
};

const group_t hash_group = {"Hashes", cases, CASE_COUNT(cases), false};
