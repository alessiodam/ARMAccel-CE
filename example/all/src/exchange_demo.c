// Two people get the same secret without ever sending it. In a real program, Alice and Bob are two calculators. Hash
// the secret before you use it as a key, like example/crypto does.

#include "accelerator.h"
#include "demo_random.h"
#include "demos.h"
#include "show.h"
#include "wipe.h"
#include <string.h>
#include <ui.h>

#define KEY 32
#define KEM_PUBLIC 800
#define KEM_PRIVATE 1632
#define KEM_SEALED 768

static const char *const names[] = {"X25519", "ML-KEM-512"};
static uint8_t method, alice[KEY], bob[KEY];
static unsigned took;
static bool done, ok;

static bool x25519(const uint8_t *scalar, const uint8_t *point, uint8_t *out)
{
  const armaccel_input_t inputs[] = {{scalar, KEY}, {point, KEY}};
  const armaccel_output_t output = {out, KEY};

  return accelerator_call(ARMACCEL_X25519, inputs, 2, &output, 1);
}

// Both make a private key, and a public key from it with the fixed number 9. They swap the public keys. Each private
// key with the other public key gives the same secret.
static bool exchange_x25519(void)
{
  static const uint8_t base[KEY] = {9};
  uint8_t alice_private[KEY], bob_private[KEY], alice_public[KEY], bob_public[KEY];
  bool good;

  demo_random_not_secure(alice_private, KEY);
  demo_random_not_secure(bob_private, KEY);
  good = x25519(alice_private, base, alice_public) && x25519(bob_private, base, bob_public) &&
         x25519(alice_private, bob_public, alice) && x25519(bob_private, alice_public, bob);
  wipe(alice_private, KEY);
  wipe(bob_private, KEY);
  return good;
}

// ML-KEM is also safe against quantum computers. Alice makes a key pair. Bob picks a secret and seals it with her
// public key. Alice opens it with her private key.
static bool exchange_mlkem(void)
{
  static uint8_t public_key[KEM_PUBLIC], private_key[KEM_PRIVATE], sealed[KEM_SEALED];
  // The large keys above are static, because the eZ80 has a small stack.
  uint8_t seeds[2 * KEY], chosen[KEY];
  const armaccel_input_t seed = {seeds, sizeof seeds};
  const armaccel_output_t keys[] = {{public_key, KEM_PUBLIC}, {private_key, KEM_PRIVATE}};
  const armaccel_input_t to_seal[] = {{chosen, KEY}, {public_key, KEM_PUBLIC}};
  const armaccel_output_t from_seal[] = {{sealed, KEM_SEALED}, {bob, KEY}};
  const armaccel_input_t to_open[] = {{sealed, KEM_SEALED}, {private_key, KEM_PRIVATE}};
  const armaccel_output_t from_open = {alice, KEY};
  bool good;

  demo_random_not_secure(seeds, sizeof seeds);
  demo_random_not_secure(chosen, sizeof chosen);
  good = accelerator_call(ARMACCEL_MLKEM512_KEYGEN, &seed, 1, keys, 2) &&
         accelerator_call(ARMACCEL_MLKEM512_ENCAPS, to_seal, 2, from_seal, 2) &&
         accelerator_call(ARMACCEL_MLKEM512_DECAPS, to_open, 2, &from_open, 1);
  wipe(seeds, sizeof seeds);
  wipe(chosen, sizeof chosen);
  wipe(private_key, sizeof private_key);
  return good;
}

void exchange_demo(void)
{
  if (ui_choice("Method", &method, names, sizeof names / sizeof names[0])) done = false;
  if (ui_button("Exchange keys")) {
    clock_t start = clock();

    ok = (method ? exchange_mlkem() : exchange_x25519()) && !memcmp(alice, bob, KEY);
    took = milliseconds(clock() - start);
    done = true;
    ui_wake(0);
  }
  if (!done) {
    ui_caption("Two people get the same secret without ever sending it.");
    return;
  }
  show_bytes("Alice has", alice, KEY);
  show_bytes("Bob has", bob, KEY);
  show_row("Took", ui_fmt("%u ms", took));
  show_result(ok ? "Both have the same secret" : "The exchange failed", ok);
}
