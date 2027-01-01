# Library

Everything is in `armaccel.h`. Programs link the `ARMACCEL` library, which has to be on the calculator.

## Chip

| Function | What it does |
| --- | --- |
| `armaccel_init()` | Turns the chip on. Returns `ARMACCEL_OK` or a reason. Can be nested |
| `armaccel_cleanup()` | Turns it off when called as often as `armaccel_init()`. Clears the chip's memory |
| `armaccel_strerror(result)` | Text for a result of `armaccel_init()` |

| Result of `armaccel_init()` | Meaning |
| --- | --- |
| `ARMACCEL_OK` | Ready |
| `ARMACCEL_NO_COPROCESSOR` | No such chip in this calculator |
| `ARMACCEL_UNKNOWN_OS` | This OS version is not supported |
| `ARMACCEL_NO_FIRMWARE` | ARMAccel is not installed, or another version of it |
| `ARMACCEL_NO_ANSWER` | The chip does not answer |

## Crypto

| Function | What it does |
| --- | --- |
| `armaccel_call(function, inputs, count, outputs, count)` | Runs a [built-in function](../crypto/functions.md) and waits |
| `armaccel_crypto(function, inputs, count)` | Starts one. Returns a ticket, or 0 |
| `armaccel_crypto_result(ticket, outputs, count)` | Its status, or 0 while it runs |
| `armaccel_hash_init`, `armaccel_hash_update`, `armaccel_hash_final` | Hash data of any length |
| `armaccel_hmac(kind, key, key_size, data, size, mac)` | HMAC |
| `armaccel_gcm_encrypt(gcm, in, out, size, tag)` | AES-GCM |
| `armaccel_gcm_decrypt(gcm, in, out, size, tag)` | AES-GCM. `false` when the message was changed |

## Kernels

| Function | What it does |
| --- | --- |
| `armaccel_write(offset, data, size)` | Copies to the chip's kernel memory |
| `armaccel_read(offset, data, size)` | Copies from it |
| `armaccel_run(entry, argument)` | Starts the code at `entry`, with a pointer to `argument`. Both are offsets |
| `armaccel_run_wait(&value)` | Waits for at most 20 seconds. `value` may be `NULL` |
| `armaccel_run_result(&value)` | Status, or 0 while it runs |

## Sensors

| Function | What it does |
| --- | --- |
| `armaccel_adc(input, average, count)` | Starts measuring |
| `armaccel_adc_result(samples, count)` | Status, or 0 while it measures |

| Input | Measures |
| --- | --- |
| `ARMACCEL_ADC_TEMP` | Temperature, as a raw value |
| `ARMACCEL_ADC_CORE` | Core supply |
| `ARMACCEL_ADC_IO` | Input supply |

`example/all/src/chip_demo.c` turns the samples into millivolts.

The functions after those in `armaccel.h`, from `armaccel_supported` on, are for the ARMAccel app. Programs do not need them.
