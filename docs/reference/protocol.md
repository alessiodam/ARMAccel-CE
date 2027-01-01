# How it works

## Parts of the chip's memory

| Address | Size | Use |
| --- | --- | --- |
| `0x00000000` flash | 8 KB | TI's bootloader, never written |
| `0x00002000` flash | 248 KB | TI's Python firmware, or ARMAccel |
| `0x20000000` RAM | 4 KB | Variables of the firmware |
| `0x20001000` RAM | 16 KB | Kernels and their data |
| `0x20005000` RAM | 8 KB | Crypto inputs, results and working memory |
| `0x20007000` RAM | 4 KB | Stack. The last word tells the bootloader to stay |

## Talking to the chip

Both TI's bootloader and ARMAccel use frames that look like USB mass storage, over SPI. The eZ80 sends `A5` until the
chip answers: `C3` from a firmware, `5A` from the bootloader. Then follow a 31-byte request, at most 512 bytes of data,
and a 13-byte status. While a job runs, the chip does not answer.

| Operation | Code | Use |
| --- | --- | --- |
| `INQUIRY` | `12` | Name of the firmware |
| `ECHO` | `40` | Transfer test |
| `CRYPTO` | `41` | Send a part of a crypto input. The last part starts the job |
| `RESULT` | `42` | Result of a kernel or sensor job |
| `ADC` | `43` | Measure a voltage or the temperature |
| `INFO` | `44` | Version, reason of the last restart, cycles of the last job |
| `WRITE`, `READ` | `45`, `46` | Kernel memory |
| `RUN` | `47` | Start a kernel |
| `SECRET` | `48` | Result of a crypto job. Can be read once |

Every job carries a tag, and its result carries the same one. A result with another tag counts as lost. The chip refuses to
hand out a crypto result without the tag of its job, so two users of the chip cannot get each other's secrets.

`lib/armaccel_proto.h` is the only definition, used by the firmware, the library and lwIP-CE.

## What keeps the chip safe

- TI's bootloader is never written. It can always take a new firmware.
- There is no backup of TI's firmware: the bootloader reads back only `FF`. Restore writes the copy inside TI's Python
  app, and nothing is written when that app is not installed.
- An installation first writes TI's own firmware as a rehearsal. ARMAccel follows only when the chip comes back from it.
- The first block is cleared first and written last. After an interruption the chip stays in the bootloader, and
  installing or restoring works again.
- The installer takes the first complete firmware image it finds in the archive as TI's. It checks the structure, not who
  made it.
- The installed firmware is read back from the chip and compared.
- ARMAccel returns to the bootloader when nobody talks to it for about 16 seconds after it starts.
- A watchdog stops every job after 16 seconds, and a crash restarts the chip. Kernels cannot write flash by accident,
  because the flash controller is locked while they run. A kernel can undo that lock on purpose, so only run kernels you trust.

Bootloader transfers are slower on purpose: about half the speed of the ones to ARMAccel. That is the speed that was
tested on a real calculator.
