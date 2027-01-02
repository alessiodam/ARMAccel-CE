# Benchmark

`ARMCRYPT` runs the crypto of lwIP-CE on both processors, compares the results and shows which one is faster. The ARM is about 6 times faster on average, and wins 35 of 38. The other 3 stay on the eZ80, which is as fast or faster there.

![The benchmark on the calculator](../assets/screens/benchmark.png){ .screen }

Times in milliseconds, measured on 2027-01-02 on a TI-84 Plus CE Python with OS 5.8.3.0048 and lwIP-CE 4.1.0. They include sending the data.
The average is the geometric mean of all 38.
ML-DSA signing repeats a random number of times, so its time varies.

| Operation | eZ80 | ARM | Times faster |
| --- | ---: | ---: | ---: |
| ML-KEM-512 keys | 637.6 | 55.6 | 11.5 |
| ML-KEM-512 seal | 754.6 | 60.9 | 12.4 |
| ML-KEM-512 open | 975.4 | 51.5 | 18.9 |
| ML-KEM-768 keys | 1023.5 | 76.3 | 13.4 |
| ML-KEM-768 seal | 1213.1 | 86.6 | 14.0 |
| ML-KEM-768 open | 1523.9 | 79.1 | 19.3 |
| ML-DSA-44 keys | 1849.5 | 125.2 | 14.8 |
| ML-DSA-44 sign | 2333.9 | 185.8 | 12.6 |
| ML-DSA-44 verify | 1832.1 | 152.2 | 12.0 |
| X25519 public key | 1999.1 | 100.1 | 20.0 |
| X25519 secret | 2237.4 | 100.1 | 22.3 |
| P-256 public key | 917.8 | 76.8 | 11.9 |
| P-256 secret | 2809.6 | 174.7 | 16.1 |
| P-256 sign | 1102.8 | 88.3 | 12.5 |
| P-256 verify | 2930.1 | 221.3 | 13.2 |
| P-384 public key | 1956.9 | 1957.4 | 1.0 |
| P-384 secret | 8139.6 | 2916.5 | 2.8 |
| P-384 sign | 2502.7 | 2509.4 | 1.0 |
| P-384 verify | 7999.9 | 5840.9 | 1.4 |
| RSA-2048 verify | 1711.8 | 385.2 | 4.4 |
| RSA-4096 verify | 6256.3 | 1814.5 | 3.4 |
| GCM-128 seal 2 KB | 74.4 | 31.6 | 2.4 |
| GCM-256 seal 2 KB | 87.1 | 33.9 | 2.6 |
| GCM-128 seal 64 B | 8.5 | 8.6 | 1.0 |
| GCM-128 open 2 KB | 98.6 | 39.0 | 2.5 |
| CBC encrypt 2 KB | 37.5 | 21.2 | 1.8 |
| CBC decrypt 2 KB | 58.6 | 21.9 | 2.7 |
| CCM-128 seal 2 KB | 81.9 | 28.4 | 2.9 |
| SHA-256 2 KB | 94.7 | 16.6 | 5.7 |
| SHA-256 256 B | 15.5 | 7.5 | 2.1 |
| SHA-384 2 KB | 222.7 | 34.8 | 6.4 |
| SHA-512 2 KB | 222.9 | 35.2 | 6.3 |
| SHA-512 256 B | 42.3 | 20.9 | 2.0 |
| SHA3-256 2 KB | 215.2 | 31.0 | 6.9 |
| SHA3-512 2 KB | 380.8 | 37.3 | 10.2 |
| HMAC-SHA256 2 KB | 104.8 | 27.7 | 3.8 |
| PBKDF2-256 x100 | 738.6 | 54.3 | 13.6 |
| PBKDF2-512 x100 | 3203.3 | 206.5 | 15.5 |

lwIP-CE 4.1.0 keeps some work on the eZ80, because sending it would take longer: AES data below 256 bytes, single hash blocks, and the P-384 public key and signature. On the chip those two P-384 jobs take about 2.9 seconds each.

## Run it yourself

1. Install [ARMAccel](../getting-started/install.md) and [lwIP-CE](../lwip-ce.md).
2. Send `ARMCRYPT.8xp` and run it. It takes a few minutes.

It saves the results in an appvar called `ARMCRYPT`.
