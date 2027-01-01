# Benchmark

`ARMCRYPT` runs the crypto of lwIP-CE on both processors, compares the results and shows which one is faster. The ARM is about 4 times faster on average, and wins 35 of 38. The other 3 stay on the eZ80, which is as fast or faster there.

![The benchmark on the calculator](../assets/screens/benchmark.png){ .screen }

Times in milliseconds, measured on 2027-01-01 on a TI-84 Plus CE Python with OS 5.8.3.0048 and lwIP-CE 4.1.0. They include sending the data.
The average is the geometric mean of all 38.
ML-DSA signing repeats a random number of times, so its time varies.

| Operation | eZ80 | ARM | Times faster |
| --- | ---: | ---: | ---: |
| ML-KEM-512 keys | 637.5 | 78.5 | 8.1 |
| ML-KEM-512 seal | 754.9 | 81.5 | 9.3 |
| ML-KEM-512 open | 975.2 | 78.3 | 12.5 |
| ML-KEM-768 keys | 1022.9 | 111.0 | 9.2 |
| ML-KEM-768 seal | 1212.3 | 119.0 | 10.2 |
| ML-KEM-768 open | 1523.1 | 119.6 | 12.7 |
| ML-DSA-44 keys | 1810.1 | 191.8 | 9.4 |
| ML-DSA-44 sign | 2334.0 | 259.7 | 9.0 |
| ML-DSA-44 verify | 1832.4 | 222.8 | 8.2 |
| X25519 public key | 1999.0 | 103.3 | 19.4 |
| X25519 secret | 2237.2 | 103.4 | 21.6 |
| P-256 public key | 918.0 | 333.4 | 2.8 |
| P-256 secret | 2809.8 | 494.7 | 5.7 |
| P-256 sign | 1102.9 | 458.5 | 2.4 |
| P-256 verify | 2930.4 | 919.8 | 3.2 |
| P-384 public key | 1956.8 | 1956.3 | 1.0 |
| P-384 secret | 8137.3 | 3212.6 | 2.5 |
| P-384 sign | 2502.4 | 2508.8 | 1.0 |
| P-384 verify | 8000.0 | 6422.1 | 1.2 |
| RSA-2048 verify | 1711.9 | 389.4 | 4.4 |
| RSA-4096 verify | 6256.2 | 1818.9 | 3.4 |
| GCM-128 seal 2 KB | 74.4 | 44.7 | 1.7 |
| GCM-256 seal 2 KB | 87.2 | 47.0 | 1.9 |
| GCM-128 seal 64 B | 8.6 | 8.7 | 1.0 |
| GCM-128 open 2 KB | 98.7 | 61.0 | 1.6 |
| CBC encrypt 2 KB | 37.5 | 34.1 | 1.1 |
| CBC decrypt 2 KB | 58.6 | 34.9 | 1.7 |
| CCM-128 seal 2 KB | 81.9 | 41.3 | 2.0 |
| SHA-256 2 KB | 94.8 | 26.1 | 3.6 |
| SHA-256 256 B | 15.5 | 11.0 | 1.4 |
| SHA-384 2 KB | 222.7 | 43.5 | 5.1 |
| SHA-512 2 KB | 223.0 | 43.9 | 5.1 |
| SHA-512 256 B | 42.3 | 24.4 | 1.7 |
| SHA3-256 2 KB | 215.1 | 47.2 | 4.6 |
| SHA3-512 2 KB | 380.8 | 60.4 | 6.3 |
| HMAC-SHA256 2 KB | 104.9 | 37.0 | 2.8 |
| PBKDF2-256 x100 | 741.5 | 62.7 | 11.8 |
| PBKDF2-512 x100 | 3205.4 | 210.6 | 15.2 |

lwIP-CE 4.1.0 keeps some work on the eZ80, because sending it would take longer: AES data below 256 bytes, single hash blocks, and the P-384 public key and signature. On the chip those two P-384 jobs take about 3.2 and 3.5 seconds.

## Run it yourself

1. Install [ARMAccel](../getting-started/install.md) and [lwIP-CE](../lwip-ce.md).
2. Send `ARMCRYPT.8xp` and run it. It takes a few minutes.

It saves the results in an appvar called `ARMCRYPT`.
