# Build

## You need

- The [CE C toolchain](https://ce-programming.github.io/toolchain/) 15, with `ce-libify`
- `arm-none-eabi-gcc`
- Python 3 and [CE_app_tools](https://github.com/alessiodam/CE_app_tools) for its bounded ZX7 decoder. The examples in `example/all` and the benchmark use CEUI. Put CE_app_tools and CEUI next to ARMAccel.

## Get the code

```sh
git clone https://github.com/alessiodam/ARMAccel-CE
```

The repository uses SHA-256 object names, so Git 2.29 or newer is needed. The first firmware build downloads BearSSL and the chip headers into `fw/vendor`, at the commits in `fw/vendor.sh`.

## Order

```sh
make -C fw
(cd lib && ce-libify build && ce-libify install)
make -C calc
make -C example/kernel
make -C example/crypto
make -C example/raytrace
make -C example/all
make -C benchmark
```

`ce-libify install` puts the library and `armaccel.h` in your toolchain. The benchmark also needs [lwIP-CE](../lwip-ce.md) there.

| Output | From |
| --- | --- |
| `lib/bin/ARMACCEL.8xv` | The library |
| `calc/bin/ARMACCEL.8xp`, `calc/bin/ARMFW.8xv` | Standalone program and compressed firmware |
| `example/*/bin/*.8xp`, `benchmark/bin/ARMCRYPT.8xp` | The programs |

## Release ZIPs

Run `tools/release/build.sh dist/release` in a Git checkout. The script uses curl to fetch the CE libraries and their license, checks their SHA-256 digests and caches them under `.cache/release`. It builds the install and developer ZIPs alongside the individual files. GitHub releases publish both ZIPs with checksums.

Set the firmware release in `VERSION` before building. Use three decimal components from 0 to 255. Reserve 0.0.0 for unversioned firmware. Change the protocol number only when the wire format becomes incompatible.
