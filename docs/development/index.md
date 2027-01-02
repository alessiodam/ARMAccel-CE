# Folders and tests

| Folder | Content |
| --- | --- |
| `fw` | Firmware. `fw/src` is the system, `fw/crypto` the crypto |
| `lib` | `ARMACCEL`, the library that programs use |
| `calc` | Standalone program for chip information and firmware updates |
| `kernel` | Build rules for kernels |
| `kernels` | Kernels used for firmware verification and tests |
| `example` | `kernel`, `crypto` and `all` |
| `benchmark` | `ARMCRYPT`: the crypto of lwIP-CE on both processors |
| `test` | The tests below |

## Crypto on a computer

```sh
make -C test/firmware
```

This runs the compiled crypto in QEMU, and compares it with Python's `cryptography` and `hashlib`. It also checks how much stack each function uses. It needs `qemu-system-arm`.

## On the calculator

Run `make -C test/device` after building the firmware and installing the library in the toolchain. This runs the QEMU suite and packs its requests and checked responses into `test/device/bin/ARMCHECK.8xp`. The inputs include generated test keys. Never use them outside the tests.

Send that program to a calculator with the matching firmware and library. Run `ARMCHECK` and wait for the recovery prompt. The result and time of every test are saved in the AppVar `ARMCHECK`. The program checks the version, transfers, all 26 crypto functions, single-use results, streaming hashes, HMAC, AES-GCM, the 16 KB kernel memory, a kernel against its eZ80 implementation, borrowed memory, whether a kernel can see crypto data, and three ADC channels. The ADC tests check for a response within range, not calibration.

Press **Enter** to deliberately fault the coprocessor and check that communication recovers, or **Clear** to skip it. The summary opens at the first failure. Use the up and down arrows to review results and **Clear** to exit. The tests use RAM and do not write firmware.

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
| `test/emulator/manager.py` | Installs, updates and checks version handling, missing files and damaged firmware |
| `test/emulator/check.py` | Runs `ARMCHECK` with the crash test. Needs `tools/release/build.sh` first, for the CE libraries |
| `test/both` | A program and lwIP-CE use the chip at the same time |
| `test/solo` | lwIP-CE uses the chip by itself |
| `test/bench` | Small jobs on both processors, with the time to send them |
| `test/startup` | `ARMSTART`: how long `armaccel_init()` takes after a reset, cold and warm, and whether the bootloader starts the firmware by itself. Saves the results in the AppVar `ARMTIMES` |
| `test/noise` | `ARMNOISE`: how much the sensors vary, and how long `armaccel_random()` takes. **2nd** saves 1,000,000 readings and **Alpha** 1,000 readings after each of 1,000 restarts, for the NIST entropy tests. Each needs about 1 MB of archive |

After building the firmware and calculator program, run `python3 test/emulator/manager.py` from the repository root. It uses disposable chip images and checks the emulated flash after each run.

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
| `fw/vendor/bearssl`, downloaded | MIT, Thomas Pornin. Its `ecdsa_i15_bits.c` is not built: `fw/crypto/ecdsa_bits.c` replaces it, which runs in constant time. Neither are `ec_p256_m15.c` and `i15_modpow.c`: `p256.c` and `inverse.c` replace them. `inverse.c` also builds `i15_moddiv.c` itself, so that the compiler adds no branches on secrets |
| `fw/crypto/x25519` | CC0, B. Haase, Endress+Hauser |
| `fw/crypto/mlkem*`, `mldsa*`, `sha3*` | BSD, see `fw/crypto/LICENSE` |
| `fw/crypto/keccak_permute.s` | CC0, Ronny Van Keer. From the XKCP |
| `fw/vendor/cmsis`, downloaded | Apache 2.0, Arm |
| `fw/vendor/atmel`, downloaded | Apache 2.0, Microchip. From Zephyr's `hal_atmel` |
