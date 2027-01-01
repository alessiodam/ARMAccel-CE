// Uses the cryptography that is built into ARMAccel, so there is no kernel here. This file runs every step and shows
// whether it worked. The cryptography is in crypto_steps.c.

#include "crypto_steps.h"
#include <armaccel.h>
#include <ti/getcsc.h>
#include <ti/screen.h>

static void line(const char *text)
{
  os_PutStrFull(text);
  os_NewLine();
}

static void run(const char *name, bool (*step)(void))
{
  os_PutStrFull(name);
  line(step() ? ": OK" : ": FAILED");
}

int main(void)
{
  // Starts the chip. This fails on a calculator without the chip, or without ARMAccel on it.
  uint8_t result = armaccel_init();

  os_ClrHome();
  if (result != ARMACCEL_OK) line(armaccel_strerror(result));
  else {
    run("Hash", hash_message);
    run("Agree on a key", agree_on_key);
    run("Seal and open", seal_and_open);
    run("Sign and verify", sign_and_verify);
    run("Post-quantum key", share_quantum_key);
    // Clear the keys from the calculator, then turn the chip off, which clears its memory too.
    forget_keys();
    armaccel_cleanup();
  }
  while (!os_GetCSC()) {}
  return 0;
}
