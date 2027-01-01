#include "cases.h"
#include <lwip/cryptography/aes.h>

#define LONG_MESSAGE MESSAGE_SIZE
#define SHORT_MESSAGE 64
#define NONCE_SIZE 12
#define BLOCK_SIZE 16
#define KEY_128 16
#define KEY_256 32

static struct tls_aes_context context;
static bool sealed_ready;

static bool gcm_seal(uint8_t key_size, size_t size, uint8_t *to, uint8_t *to_tag)
{
  return tls_aes_init(&context, TLS_AES_GCM, key, key_size, message, NONCE_SIZE) &&
         tls_aes_update_aad(&context, message, NONCE_SIZE) && tls_aes_encrypt(&context, message, size, to) &&
         tls_aes_digest(&context, to_tag);
}

static bool gcm_encrypt(uint8_t key_size)
{ return gcm_seal(key_size, LONG_MESSAGE, output, output + LONG_MESSAGE); }

static bool gcm_encrypt_short(uint8_t key_size)
{ return gcm_seal(key_size, SHORT_MESSAGE, output, output + SHORT_MESSAGE); }

static bool gcm_decrypt(uint8_t key_size)
{
  uint8_t *sealed = scratch, *tag = scratch + LONG_MESSAGE;

  if (!sealed_ready && !(sealed_ready = gcm_seal(key_size, LONG_MESSAGE, sealed, tag))) return false;
  return tls_aes_init(&context, TLS_AES_GCM, key, key_size, message, NONCE_SIZE) &&
         tls_aes_verify(&context, message, NONCE_SIZE, sealed, LONG_MESSAGE, tag) &&
         tls_aes_decrypt(&context, sealed, LONG_MESSAGE, output);
}

static bool cbc(uint8_t decrypt)
{
  if (!tls_aes_init(&context, TLS_AES_CBC, key, KEY_128, message, BLOCK_SIZE)) return false;
  return decrypt ? tls_aes_decrypt(&context, message, LONG_MESSAGE, output)
                 : tls_aes_encrypt(&context, message, LONG_MESSAGE, output);
}

static bool ccm(uint8_t key_size)
{
  return tls_aes_ccm_init(&context, key, key_size, message, NONCE_SIZE, BLOCK_SIZE, LONG_MESSAGE, 0) &&
         tls_aes_encrypt(&context, message, LONG_MESSAGE, output) && tls_aes_digest(&context, output + LONG_MESSAGE);
}

static const case_t cases[] = {
    {"GCM-128 seal 2 KB", gcm_encrypt, KEY_128, LONG_MESSAGE + BLOCK_SIZE},
    {"GCM-256 seal 2 KB", gcm_encrypt, KEY_256, LONG_MESSAGE + BLOCK_SIZE},
    {"GCM-128 seal 64 B", gcm_encrypt_short, KEY_128, SHORT_MESSAGE + BLOCK_SIZE},
    {"GCM-128 open 2 KB", gcm_decrypt, KEY_128, LONG_MESSAGE},
    {"CBC encrypt 2 KB", cbc, false, LONG_MESSAGE},
    {"CBC decrypt 2 KB", cbc, true, LONG_MESSAGE},
    {"CCM-128 seal 2 KB", ccm, KEY_128, LONG_MESSAGE + BLOCK_SIZE},
};

const group_t aes_group = {"AES", cases, CASE_COUNT(cases), false};
