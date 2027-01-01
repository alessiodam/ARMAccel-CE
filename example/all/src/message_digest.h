#ifndef MESSAGE_DIGEST_H
#define MESSAGE_DIGEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MLDSA_PUBLIC 1312
#define MLDSA_MU 64

// Makes mu, the digest that ML-DSA signs. Returns false when the text is too long for this demo.
bool mldsa_message_digest(const uint8_t public_key[MLDSA_PUBLIC], const char *text, size_t size, uint8_t mu[MLDSA_MU]);

#endif
