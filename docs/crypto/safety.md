# Use it safely

- **Random numbers are your job.** The chip has no random source. Every private key, nonce and `random` input has to come
  from a cryptographic generator, such as the one in lwIP-CE. `rand()` is not one. The examples use a function called
  `demo_random_not_secure` so that nobody copies it by accident.
- **Never use an AES-GCM nonce twice with the same key.** It reveals both messages, and lets others forge new ones.
- **Hash a shared secret before you use it as a key.** The example does it with HMAC.
- **Check who owns a public key.** An exchange with the wrong person is still a valid exchange.
- **Clear keys when you are done**, with a loop over a `volatile` pointer. The compiler may remove a plain `memset`.

The chip clears inputs and working memory after every job, and a result can be read once. Starting another crypto job or
a kernel clears a result that nobody read, and its status becomes `ARMACCEL_JOB_LOST`. Closing the chip clears everything. This does not protect against another program that runs on the calculator at the same time, or against
somebody who opens the calculator.
