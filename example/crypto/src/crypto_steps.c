#include "crypto_steps.h"
#include "demo_random.h"
#include "wipe.h"
#include <armaccel.h>
#include <string.h>

// Sizes in bytes. docs/crypto/functions.md lists them for every function.
#define KEY 32
#define DIGEST 32
#define NONCE 12
#define TAG 16
#define P256_PUBLIC 65
#define P256_SIGNATURE 64
#define KEM_PUBLIC 800
#define KEM_PRIVATE 1632
#define KEM_SEALED 768

static const char message[] = "Meet me at the library";
static uint8_t digest[DIGEST], shared_key[KEY];

// Runs one built-in function and waits for it. The inputs are a list of pieces, and their order matters: see
// docs/crypto/functions.md. A check like P256_VERIFY has no output. Its status is the answer.
static bool call(uint8_t function, const armaccel_input_t *inputs, uint8_t input_count, void *output, size_t size)
{
  const armaccel_output_t result = {output, size};

  return armaccel_call(function, inputs, input_count, &result, output != NULL) == ARMACCEL_JOB_OK;
}

// A hash is a short fingerprint of data. Call update as often as you like, for data that arrives in parts.
bool hash_message(void)
{
  armaccel_hash_t hash;

  return armaccel_hash_init(&hash, ARMACCEL_HASH_SHA256) && armaccel_hash_update(&hash, message, sizeof message) &&
         armaccel_hash_final(&hash, digest);
}

// A private key is 32 random bytes. The public key is X25519 of that and the fixed number 9.
static bool make_x25519(uint8_t *private_key, uint8_t *public_key)
{
  static const uint8_t base[KEY] = {9};
  const armaccel_input_t inputs[] = {{private_key, KEY}, {base, KEY}};

  demo_random_not_secure(private_key, KEY);
  return call(ARMACCEL_X25519, inputs, 2, public_key, KEY);
}

// Your private key and the other person's public key give a secret. Do not use that secret as a key directly: HMAC
// turns it into one. The purpose text gives every use its own key.
static bool derive_key(const uint8_t *private_key, const uint8_t *their_public, uint8_t *key)
{
  static const char purpose[] = "ARMAccel example key";
  const armaccel_input_t inputs[] = {{private_key, KEY}, {their_public, KEY}};
  uint8_t secret[KEY];
  bool ok = call(ARMACCEL_X25519, inputs, 2, secret, KEY) &&
            armaccel_hmac(ARMACCEL_HASH_SHA256, secret, KEY, purpose, sizeof purpose, key);

  wipe(secret, sizeof secret);
  return ok;
}

// In a real program, Alice and Bob are two calculators, and only the public keys are sent. Check that a public key
// really belongs to the other person. Otherwise you may be sharing a secret with somebody in between.
bool agree_on_key(void)
{
  uint8_t alice_private[KEY], alice_public[KEY], bob_private[KEY], bob_public[KEY], bob_key[KEY];
  bool ok = make_x25519(alice_private, alice_public) && make_x25519(bob_private, bob_public) &&
            derive_key(alice_private, bob_public, shared_key) && derive_key(bob_private, alice_public, bob_key) &&
            !memcmp(shared_key, bob_key, KEY);

  wipe(alice_private, KEY);
  wipe(bob_private, KEY);
  wipe(bob_key, KEY);
  return ok;
}

// AES-GCM hides the message and makes a tag. Send the nonce, the sealed message and the tag. None of them is secret.
bool seal_and_open(void)
{
  uint8_t nonce[NONCE], tag[TAG], sealed[sizeof message], opened[sizeof message];
  const armaccel_gcm_t gcm = {shared_key, KEY, nonce, NULL, 0};

  // Use a new nonce for every message. Using one twice with the same key reveals both messages.
  demo_random_not_secure(nonce, sizeof nonce);
  if (!armaccel_gcm_encrypt(&gcm, message, sealed, sizeof message, tag) ||
      !armaccel_gcm_decrypt(&gcm, sealed, opened, sizeof message, tag) || memcmp(opened, message, sizeof message))
    return false;
  // Change one bit, like an attacker would. Opening it has to fail now.
  sealed[0] ^= 1;
  return !armaccel_gcm_decrypt(&gcm, sealed, opened, sizeof message, tag);
}

// Only the owner of the private key can sign, and everybody with the public key can check. You sign the hash of the
// message, which hash_message made, and not the message itself.
bool sign_and_verify(void)
{
  uint8_t private_key[KEY], public_key[P256_PUBLIC], signature[P256_SIGNATURE];
  const armaccel_input_t for_public = {private_key, KEY};
  const armaccel_input_t to_sign[] = {{digest, DIGEST}, {private_key, KEY}};
  const armaccel_input_t to_verify[] = {{signature, P256_SIGNATURE}, {digest, DIGEST}, {public_key, P256_PUBLIC}};
  bool ok;

  demo_random_not_secure(private_key, KEY);
  ok = call(ARMACCEL_P256_PUBLIC, &for_public, 1, public_key, P256_PUBLIC) &&
       call(ARMACCEL_P256_SIGN, to_sign, 2, signature, P256_SIGNATURE);
  wipe(private_key, KEY);
  return ok && call(ARMACCEL_P256_VERIFY, to_verify, 3, NULL, 0);
}

// ML-KEM works differently from X25519. Alice makes a key pair. Bob picks a secret and seals it with her public key.
// Alice opens it with her private key.
bool share_quantum_key(void)
{
  static uint8_t public_key[KEM_PUBLIC], private_key[KEM_PRIVATE], sealed[KEM_SEALED];
  // The large keys above are static, because the eZ80 has a small stack.
  uint8_t seeds[2 * KEY], chosen[KEY], sent[KEY], received[KEY];
  const armaccel_input_t seed = {seeds, sizeof seeds};
  const armaccel_output_t keys[] = {{public_key, KEM_PUBLIC}, {private_key, KEM_PRIVATE}};
  const armaccel_input_t to_seal[] = {{chosen, KEY}, {public_key, KEM_PUBLIC}};
  const armaccel_output_t from_seal[] = {{sealed, KEM_SEALED}, {sent, KEY}};
  const armaccel_input_t to_open[] = {{sealed, KEM_SEALED}, {private_key, KEM_PRIVATE}};
  bool ok;

  demo_random_not_secure(seeds, sizeof seeds);
  demo_random_not_secure(chosen, sizeof chosen);
  // Make the keys, seal a secret for them, and open it again. Both sides must end up with the same one.
  ok = armaccel_call(ARMACCEL_MLKEM512_KEYGEN, &seed, 1, keys, 2) == ARMACCEL_JOB_OK &&
       armaccel_call(ARMACCEL_MLKEM512_ENCAPS, to_seal, 2, from_seal, 2) == ARMACCEL_JOB_OK &&
       call(ARMACCEL_MLKEM512_DECAPS, to_open, 2, received, KEY) && !memcmp(sent, received, KEY);
  wipe(seeds, sizeof seeds);
  wipe(chosen, sizeof chosen);
  wipe(private_key, sizeof private_key);
  wipe(sent, sizeof sent);
  wipe(received, sizeof received);
  return ok;
}

void forget_keys(void)
{ wipe(shared_key, sizeof shared_key); }
