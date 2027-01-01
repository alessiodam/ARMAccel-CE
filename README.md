# ARMAccel
Runs crypto and your own code on the ARM chip inside the TI-84 Plus CE Python: a Cortex-M0+ at 48 MHz with 32 KB of RAM.

**Crypto is about 4x faster on average, and up to ~22x.** Measured on a real calculator with lwIP-CE, against its eZ80 code:

| Crypto | Average speedup | Best |
| --- | ---: | --- |
| Post-quantum: ML-KEM, ML-DSA | 9.7x | 12.7x, ML-KEM-768 open |
| Hashes and passwords | 4.5x | 15.2x, PBKDF2-SHA512 |
| Public key: X25519, P-256, P-384, RSA | 3.4x | 21.6x, X25519 shared secret |
| AES | 1.5x | 2.0x, CCM |

Averages are geometric means of 38 tests. [All results](docs/crypto/benchmark.md)

> [!CAUTION]
> **This can brick the Python coprocessor.** Installation rewrites the chip's firmware. If that goes wrong,
> the chip may be damaged for good, and Python may never work again on that calculator. There are safety checks and
> ways to recover, but no guarantee. Use it at your own risk.

Get it from [CEagle](https://ceagle.cc/p/armaccel), or download the **install ZIP** from the
[latest release](https://github.com/alessiodam/ARMAccel-CE/releases/latest). Send the files to the calculator
and run the `ARMACCEL` program to check the chip and install or update its firmware.
The **developer ZIP** on GitHub also includes headers, the link library, examples and project source.

TI's Python app is optional. Opening it reinstalls TI's firmware and replaces ARMAccel.

## Status
| What | Tested |
| --- | --- |
| Firmware manager, version checks, all crypto, kernels, borrowed memory, sensors and crash recovery | On a real calculator with OS 5.8.3.0048 |
| Other OS versions | Not |

## Documentation
**[armaccel-ce.alessiodam.dev](https://armaccel-ce.alessiodam.dev/)**, or the same pages in [docs](docs/index.md).

| You want to | Page |
| --- | --- |
| Install it on a calculator | [Install](docs/getting-started/install.md) |
| Use crypto in your program | [Built-in crypto](docs/crypto/index.md) |
| Run your own code on the chip | [Write a kernel](docs/kernels/index.md) |
| Copy from a working program | [Examples](docs/getting-started/examples.md) |
| Build it | [Build](docs/getting-started/build.md) |
| Know how it works | [How it works](docs/reference/protocol.md) |

## Thanks
These projects showed how the coprocessor works:
- [CEmu](https://github.com/CE-Programming/CEmu), the TI-84 Plus CE emulator, which also emulates the coprocessor
- [PyBridge84](https://github.com/koboshchan/pybridge84) by koboshchan

## License
[GPL-3.0-only](LICENSE). Included code has [its own licenses](https://armaccel-ce.alessiodam.dev/development/#license).
