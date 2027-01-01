#ifndef DEMO_RANDOM_H
#define DEMO_RANDOM_H

#include <stddef.h>

// Only good enough for a demo: anybody can guess these numbers. The chip has no random source. Use a cryptographic
// generator for real keys and nonces, such as tls_random_bytes in lwIP-CE.
void demo_random_not_secure(void *to, size_t size);

#endif
