# Built-in crypto

The firmware has the crypto below built in, so your program needs no kernel for it. `example/crypto` is a complete program that uses the common cases.

!!! danger "You bring the random numbers"
    Keys and nonces have to come from a cryptographic generator, and `rand()` is not one. `armaccel_random()` is an extra source to mix in, not a replacement. Read [Use it safely](safety.md) first.

## Start and stop

```c
#include <armaccel.h>

uint8_t result = armaccel_init();

if (result != ARMACCEL_OK) show(armaccel_strerror(result));
else {
  work();
  armaccel_cleanup();
}
```

`armaccel_init()` fails on calculators without the chip or without ARMAccel. Your program then has to compute on the eZ80 or stop.

## Ready-made calls

| Task | Call |
| --- | --- |
| SHA-256, SHA-384, SHA-512, SHA3-256, SHA3-512 | `armaccel_hash_init`, `armaccel_hash_update`, `armaccel_hash_final` |
| HMAC with any of those | `armaccel_hmac` |
| AES-GCM with a 128, 192 or 256-bit key | `armaccel_gcm_encrypt`, `armaccel_gcm_decrypt` |

All of them return `false` when the chip stopped answering. `armaccel_gcm_decrypt` also returns `false` when the message
was changed, and then clears the output. Check every result.


```c
uint8_t digest[32];
armaccel_hash_t hash;

if (!armaccel_hash_init(&hash, ARMACCEL_HASH_SHA256) || !armaccel_hash_update(&hash, text, size) ||
    !armaccel_hash_final(&hash, digest))
  return false;
```

```c
const armaccel_gcm_t gcm = {.key = key, .key_size = 16, .nonce = nonce, .aad = header, .aad_size = sizeof header};

if (!armaccel_gcm_encrypt(&gcm, text, sealed, size, tag)) return false;
if (!armaccel_gcm_decrypt(&gcm, sealed, opened, size, tag)) return false;
```

The nonce is 12 bytes and the tag 16.

## Keys and signatures

```c
const armaccel_input_t inputs[] = {{private_key, 32}, {their_public_key, 32}};
const armaccel_output_t output = {secret, 32};

if (armaccel_call(ARMACCEL_X25519, inputs, 2, &output, 1) != ARMACCEL_JOB_OK) return false;
```

`armaccel_call` joins the inputs, runs the function, waits, and splits the result over the outputs. Sizes are in bytes.
Keys, points and signatures are big-endian and uncompressed, as in TLS. X25519 is little-endian, as in RFC 7748.

Every function with its inputs and outputs is in the [function list](functions.md).

## Without waiting

`armaccel_crypto` starts a job and returns at once, so your program can keep drawing:

```c
uint8_t ticket = armaccel_crypto(ARMACCEL_X25519, inputs, 2);
uint8_t status;

if (!ticket) return ARMACCEL_JOB_NOT_SENT;
while (!(status = armaccel_crypto_result(ticket, &output, 1))) draw_next_frame();
```

The result belongs to the ticket. It can be read once. Give up after 20 seconds, as `armaccel_call` does.

## Status

| Status | Meaning | What to do |
| --- | --- | --- |
| `ARMACCEL_JOB_OK` | Done. For a verify: the signature is genuine | |
| `ARMACCEL_JOB_REJECTED` | Invalid key, point, size or signature | Treat as a failure. Do not try again |
| `ARMACCEL_JOB_NOT_SENT` | The chip did not take the job. Outputs are unchanged | Compute it on the eZ80, or fail |
| `ARMACCEL_JOB_LOST` | The chip restarted, or the result was already read | Outputs are undefined. Start over |
| `ARMACCEL_JOB_TIMEOUT` | No result within 20 seconds | Close the chip |
| `ARMACCEL_JOB_NO_ROOM` | ML-DSA needs the kernel memory, and a kernel is using it | `armaccel_cleanup()`, `armaccel_init()`, try again |
