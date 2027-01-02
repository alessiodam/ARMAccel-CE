# Use it safely

- **Random numbers are your job.** Every private key, nonce and `random` input has to come from a cryptographic
  generator, such as the one in lwIP-CE. `rand()` is not one. The examples use a function called
  `demo_random_not_secure` so that nobody copies it by accident.
- **Use `armaccel_random()` as an extra source, not as the only one.** It hashes 1024 readings of the noise on the core
  supply with SHAKE256, and fails when they do not pass the repetition count and adaptive proportion tests of NIST SP 800-90B, depend on the reading before, or follow a simple pattern. Always check its result. On one
  calculator, the NIST SP 800-90B estimate was 2.7 bits per reading, over 30,090 readings. That is less than the million
  readings and the restart tests the standard asks for, so mix it with another generator for real keys.
- **Never use an AES-GCM nonce twice with the same key.** It reveals both messages, and lets others forge new ones.
- **Hash a shared secret before you use it as a key.** The example does it with HMAC.
- **Check who owns a public key.** An exchange with the wrong person is still a valid exchange.
- **Clear keys when you are done**, with a loop over a `volatile` pointer. The compiler may remove a plain `memset`.

The chip clears inputs and working memory after every job, and a result can be read once. Starting another crypto job or
a kernel clears a result that nobody read, and its status becomes `ARMACCEL_JOB_LOST`. Closing the chip clears everything. This does not protect against another program that runs on the calculator at the same time, or against
somebody who opens the calculator.
