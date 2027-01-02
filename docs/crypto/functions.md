# Function list

Pass these to `armaccel_call` or `armaccel_crypto`. Sizes are in bytes, and inputs and outputs are in this order.

Keys, points and signatures are big-endian and uncompressed, as in TLS. X25519 is little-endian, as in RFC 7748.

| Function | Inputs, in order | Outputs, in order |
| --- | --- | --- |
| `ARMACCEL_X25519` | private key 32, public key 32 | secret 32 |
| `ARMACCEL_P256_PUBLIC` | private key 32 | public key 65 |
| `ARMACCEL_P256_SECRET` | private key 32, public key 65 | secret 32 |
| `ARMACCEL_P256_SIGN` | digest 32, private key 32 | signature 64 |
| `ARMACCEL_P256_VERIFY` | signature 64, digest 32, public key 65 | none |
| `ARMACCEL_P384_PUBLIC` | private key 48 | public key 97 |
| `ARMACCEL_P384_SECRET` | private key 48, public key 97 | secret 48 |
| `ARMACCEL_P384_SIGN` | digest 48, private key 48 | signature 96 |
| `ARMACCEL_P384_VERIFY` | signature 96, digest 48, public key 97 | none |
| `ARMACCEL_RSA_PUBLIC` | size 2, exponent size 1, zero 1, exponent 4, modulus, signature | padded message, as long as the modulus |
| `ARMACCEL_MLKEM512_KEYGEN` | random 64 | public key 800, private key 1632 |
| `ARMACCEL_MLKEM512_ENCAPS` | random 32, public key 800 | sealed secret 768, secret 32 |
| `ARMACCEL_MLKEM512_DECAPS` | sealed secret 768, private key 1632 | secret 32 |
| `ARMACCEL_MLKEM768_KEYGEN` | random 64 | public key 1184, private key 2400 |
| `ARMACCEL_MLKEM768_ENCAPS` | random 32, public key 1184 | sealed secret 1088, secret 32 |
| `ARMACCEL_MLKEM768_DECAPS` | sealed secret 1088, private key 2400 | secret 32 |
| `ARMACCEL_MLDSA44_KEYGEN` | random 32 | public key 1312, private key 2560 |
| `ARMACCEL_MLDSA44_SIGN` | random 32, mu 64, private key 2560 | signature 2420 |
| `ARMACCEL_MLDSA44_VERIFY` | mu 64, public key 1312, signature 2420 | none |
| `ARMACCEL_PBKDF2` | hash 1, zero 1, rounds 2, U, T, password | U, T |
| `ARMACCEL_AES` | mode 1, key size 1, zero 2, key padded to 32, counter or IV 16, hash key 16, MAC 16, data | MAC 16, data |
| `ARMACCEL_SHA256_BLOCKS` | state 32, whole blocks | state 32 |
| `ARMACCEL_SHA512_BLOCKS` | state 64, whole blocks | state 64 |
| `ARMACCEL_KECCAK_ABSORB` | state 200, rate 1, zero 3, whole blocks | state 200 |
| `ARMACCEL_KECCAK_SQUEEZE` | state 200, rate 1, blocks 1, zero 2 | state 200, data |
| `ARMACCEL_RANDOM` | length 2, your own random data up to 4094 (optional) | random, as long as `length` |

The six before `ARMACCEL_RANDOM` are building blocks. Use the ready-made calls unless you need something those do not offer. `mu` is the
64-byte message representative of FIPS 204. Sizes and round counts are little-endian. One call takes at most 4096 bytes
of data, and PBKDF2 at most 10,000 rounds.

Three of them check less than their name suggests:

- `ARMACCEL_AES` with mode `ARMACCEL_AES_GCM_SEAL` or `_OPEN` does a whole AES-GCM message. The counter holds the 12-byte nonce, the hash key field holds the text size and the additional data size, 2 bytes each, and the data is the text, then the additional data, each padded to 16 bytes. `_OPEN` takes the tag as MAC and refuses a wrong one. `INFO` shows whether the firmware has these modes: `ARMACCEL_FEATURE_GCM`.
- `ARMACCEL_AES` with mode `ARMACCEL_AES_CCM_VERIFY` returns a MAC. Comparing it is up to you.
- `ARMACCEL_RSA_PUBLIC` is the bare RSA operation. Check the padding yourself, and refuse exponents below 3.
- `ARMACCEL_MLDSA44_SIGN` and `_VERIFY` need `mu`, not the message. `example/all/src/message_digest.c` computes it.
