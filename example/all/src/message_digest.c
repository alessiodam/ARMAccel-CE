// mu = SHAKE256(SHAKE256(public key), 0, 0, message), as in FIPS 204. ARMAccel has no ready-made SHAKE256, so this
// builds it from ARMACCEL_KECCAK_ABSORB, the step inside SHA-3.

#include "message_digest.h"
#include <armaccel.h>
#include <string.h>

#define STATE 200
// SHAKE256 takes data in blocks of this size.
#define RATE 136
#define PADDING 0x1F
#define LAST 0x80
#define KEY_HASH 64
// Two zero bytes: a plain message, with an empty context.
#define NO_CONTEXT 2
#define PADDED_KEY ((MLDSA_PUBLIC / RATE + 1) * RATE)

// Fills the last block the way SHAKE256 wants it, and then runs all blocks in one call.
static bool shake256(uint8_t *padded, size_t size, size_t padded_size, uint8_t out[MLDSA_MU])
{
  static const uint8_t zeros[STATE], header[4] = {RATE};
  const armaccel_input_t inputs[] = {{zeros, STATE}, {header, sizeof header}, {padded, padded_size}};
  uint8_t state[STATE];
  const armaccel_output_t output = {state, STATE};

  memset(padded + size, 0, padded_size - size);
  padded[size] = PADDING;
  padded[padded_size - 1] |= LAST;
  if (armaccel_call(ARMACCEL_KECCAK_ABSORB, inputs, 3, &output, 1) != ARMACCEL_JOB_OK) return false;
  memcpy(out, state, MLDSA_MU);
  return true;
}

bool mldsa_message_digest(const uint8_t public_key[MLDSA_PUBLIC], const char *text, size_t size, uint8_t mu[MLDSA_MU])
{
  static uint8_t padded[PADDED_KEY];

  // Keeps the second hash within one block.
  if (size >= RATE - KEY_HASH - NO_CONTEXT) return false;
  memcpy(padded, public_key, MLDSA_PUBLIC);
  if (!shake256(padded, MLDSA_PUBLIC, PADDED_KEY, padded)) return false;
  memset(padded + KEY_HASH, 0, NO_CONTEXT);
  memcpy(padded + KEY_HASH + NO_CONTEXT, text, size);
  return shake256(padded, KEY_HASH + NO_CONTEXT + size, RATE, mu);
}
