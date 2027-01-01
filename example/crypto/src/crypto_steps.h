// Each step shows one kind of cryptography and returns true when it worked.

#ifndef CRYPTO_STEPS_H
#define CRYPTO_STEPS_H

#include <stdbool.h>

bool hash_message(void);
// Two people get the same secret key, without ever sending it.
bool agree_on_key(void);
// Encrypts a message with that key, and notices when somebody changes it.
bool seal_and_open(void);
// Proves who wrote a message.
bool sign_and_verify(void);
// Like agree_on_key, but also safe against quantum computers.
bool share_quantum_key(void);
void forget_keys(void);

#endif
