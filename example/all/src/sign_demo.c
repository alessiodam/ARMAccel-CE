// Signs a message, and checks it again. Only the owner of the private key can sign, and everybody with the public key
// can check. P-256 is common today. ML-DSA-44 is also safe against quantum computers, but its keys and signatures are
// much larger.

#include "accelerator.h"
#include "demo_random.h"
#include "demos.h"
#include "message_digest.h"
#include "show.h"
#include "wipe.h"
#include <string.h>
#include <ui.h>

#define TEXT 25
#define KEY 32
#define P256_PUBLIC 65
#define P256_SIGNATURE 64
#define DSA_PUBLIC 1312
#define DSA_PRIVATE 2560
#define DSA_SIGNATURE 2420
#define DSA_RANDOM 32
#define DIGEST 64

static const char *const names[] = {"P-256", "ML-DSA-44"};
static char text[TEXT] = "I agree";
static uint8_t method, public_key[DSA_PUBLIC], signature[DSA_SIGNATURE];
static size_t signature_size;
static unsigned sign_ms, verify_ms;
static bool checked, accepted, failed;

// You sign a digest and not the message itself. ML-DSA needs its own kind of digest, which also depends on the public
// key.
static bool digest_text(uint8_t *digest)
{
  armaccel_hash_t hash;

  if (method) return mldsa_message_digest(public_key, text, strlen(text), digest);
  return armaccel_hash_init(&hash, ARMACCEL_HASH_SHA256) && armaccel_hash_update(&hash, text, strlen(text)) &&
         armaccel_hash_final(&hash, digest);
}

static bool sign_p256(void)
{
  uint8_t private_key[KEY], digest[DIGEST];
  const armaccel_input_t scalar = {private_key, KEY};
  const armaccel_input_t to_sign[] = {{digest, KEY}, {private_key, KEY}};
  const armaccel_output_t key_output = {public_key, P256_PUBLIC}, output = {signature, P256_SIGNATURE};
  bool ok;

  demo_random_not_secure(private_key, KEY);
  ok = accelerator_call(ARMACCEL_P256_PUBLIC, &scalar, 1, &key_output, 1) && digest_text(digest) &&
       accelerator_call(ARMACCEL_P256_SIGN, to_sign, 2, &output, 1);
  wipe(private_key, KEY);
  signature_size = P256_SIGNATURE;
  return ok;
}

// The same steps as sign_p256, but the key pair comes from one seed, and signing takes random bytes too.
static bool sign_mldsa(void)
{
  static uint8_t private_key[DSA_PRIVATE];
  uint8_t seed[KEY], random[DSA_RANDOM], digest[DIGEST];
  const armaccel_input_t from_seed = {seed, KEY};
  const armaccel_output_t keys[] = {{public_key, DSA_PUBLIC}, {private_key, DSA_PRIVATE}};
  const armaccel_input_t to_sign[] = {{random, DSA_RANDOM}, {digest, DIGEST}, {private_key, DSA_PRIVATE}};
  const armaccel_output_t output = {signature, DSA_SIGNATURE};
  bool ok;

  demo_random_not_secure(seed, KEY);
  demo_random_not_secure(random, DSA_RANDOM);
  ok = accelerator_call(ARMACCEL_MLDSA44_KEYGEN, &from_seed, 1, keys, 2) && digest_text(digest) &&
       accelerator_call(ARMACCEL_MLDSA44_SIGN, to_sign, 3, &output, 1);
  wipe(seed, KEY);
  wipe(private_key, sizeof private_key);
  signature_size = DSA_SIGNATURE;
  return ok;
}

static void sign(void)
{
  clock_t start = clock();

  failed = !(method ? sign_mldsa() : sign_p256());
  if (failed) signature_size = 0;
  sign_ms = milliseconds(clock() - start);
  checked = false;
}

// A check has no output. ARMACCEL_JOB_OK means that the signature is genuine.
static void check(void)
{
  uint8_t digest[DIGEST];
  const armaccel_input_t p256[] = {{signature, P256_SIGNATURE}, {digest, KEY}, {public_key, P256_PUBLIC}};
  const armaccel_input_t mldsa[] = {{digest, DIGEST}, {public_key, DSA_PUBLIC}, {signature, DSA_SIGNATURE}};
  clock_t start = clock();

  accepted = digest_text(digest) && accelerator_call(method ? ARMACCEL_MLDSA44_VERIFY : ARMACCEL_P256_VERIFY,
                                                     method ? mldsa : p256, 3, NULL, 0);
  verify_ms = milliseconds(clock() - start);
  checked = true;
}

void sign_demo(void)
{
  if (ui_choice("Method", &method, names, sizeof names / sizeof names[0])) signature_size = 0;
  ui_input("Message", text, sizeof text, 0);
  if (ui_button("Sign")) sign();
  if (failed) show_result("Signing failed", false);
  if (!signature_size) return;
  show_bytes("Signature", signature, signature_size);
  show_row("Size", ui_fmt("%u bytes, %u ms", (unsigned)signature_size, sign_ms));
  if (ui_button("Check")) check();
  if (!checked) ui_caption("Edit the message, then check it again.");
  else show_result(accepted ? ui_fmt("Genuine, checked in %u ms", verify_ms) : "Not what was signed", accepted);
}
