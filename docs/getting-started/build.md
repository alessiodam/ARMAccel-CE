# Build

## You need

- The [CE C toolchain](https://ce-programming.github.io/toolchain/) 15, with `ce-libify`
- `arm-none-eabi-gcc`
- For the app, `example/all` and the benchmark: CEUI and CE_app_tools, in folders next to ARMAccel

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
make -C example/all
make -C benchmark
```

`ce-libify install` puts the library and `armaccel.h` in your toolchain. The benchmark also needs [lwIP-CE](../lwip-ce.md) there.

| Output | From |
| --- | --- |
| `lib/bin/ARMACCEL.8xv` | The library |
| `calc/bin/ARMACCEL.8xp`, `calc/bin/ARMACC0.8xv` | The app |
| `example/*/bin/*.8xp`, `benchmark/bin/ARMCRYPT.8xp` | The programs |
