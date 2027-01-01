# Folders and tests

| Folder | Content |
| --- | --- |
| `fw` | Firmware. `fw/src` is the system, `fw/crypto` the crypto |
| `lib` | `ARMACCEL`, the library that programs use |
| `calc` | The app that installs, checks and restores |
| `kernel` | Build rules for kernels |
| `kernels` | Kernels of the app and the tests |
| `example` | `kernel`, `crypto` and `all` |
| `benchmark` | `ARMCRYPT`: the crypto of lwIP-CE on both processors |
| `test` | The tests below |

## Crypto on a computer

```sh
make -C test/firmware
```

This runs the compiled crypto in QEMU, and compares it with Python's `cryptography` and `hashlib`. It also checks how much stack each function uses. It needs `qemu-system-arm`.

## Whole calculator

`test/emulator` drives a patched CEmu. Apply `cemu.patch` to CEmu, and set these variables:

| Variable | Value |
| --- | --- |
| `CEMU_HEADLESS` | The patched emulator |
| `CEMU_SOURCE` | Its source folder |
| `CEDEV` | The CE toolchain |
| `CALCULATOR_ROM` | A ROM from your own calculator |

| Program | Checks |
| --- | --- |
| `test/both` | A program and lwIP-CE use the chip at the same time |
| `test/solo` | lwIP-CE uses the chip by itself |
| `test/bench` | Small jobs on both processors, with the time to send them |

## These pages

```sh
uvx zensical@0.1.4 serve
```

The pages are in `docs`, and the navigation is in `zensical.toml`.

## Thanks

These projects showed how the coprocessor works:

- [CEmu](https://github.com/CE-Programming/CEmu), the TI-84 Plus CE emulator, which also emulates the coprocessor
- [PyBridge84](https://github.com/koboshchan/pybridge84) by koboshchan

## License

ARMAccel is licensed under GPL-3.0-only. Programs that link the library have to be GPL-compatible. These parts have their own license:

| Code | License |
| --- | --- |
| `fw/vendor/bearssl`, downloaded | MIT, Thomas Pornin. Its `ecdsa_i15_bits.c` is not built: `fw/crypto/ecdsa_bits.c` replaces it, which runs in constant time |
| `fw/crypto/x25519` | CC0, B. Haase, Endress+Hauser |
| `fw/crypto/mlkem*`, `mldsa*`, `sha3*` | BSD, see `fw/crypto/LICENSE` |
| `fw/vendor/cmsis`, downloaded | Apache 2.0, Arm |
| `fw/vendor/atmel`, downloaded | Apache 2.0, Microchip. From Zephyr's `hal_atmel` |
