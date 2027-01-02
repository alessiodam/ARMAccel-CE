# How it works

## Parts of the chip's memory

| Address | Size | Use |
| --- | --- | --- |
| `0x00000000` flash | 8 KB | TI's bootloader, never written |
| `0x00002000` flash | 248 KB | TI's Python firmware, or ARMAccel |
| `0x20000000` RAM | 4 KB | Variables of the firmware |
| `0x20001000` RAM | 16 KB | Kernels and their data |
| `0x20005000` RAM | 8 KB | Crypto inputs, results and working memory. Kernels can borrow it |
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
| `INFO` | `44` | Protocol, reset cause, boot protection, cycle count and optional release number |
| `WRITE`, `READ` | `45`, `46` | Kernel memory |
| `RUN` | `47` | Start a kernel |
| `SECRET` | `48` | Result of a crypto job. Can be read once |
| `BORROW` | `49` | Add the crypto memory to kernel memory, until the next crypto job |

Byte 3 of `INFO` lists features. Bit 0 means that the firmware takes [fast requests](#fast-requests); older firmware returns 0. The rest of the first eight bytes is unchanged. A request for 11 bytes also returns major, minor and patch in bytes 8–10. Older firmware returns zeros there. The protocol number in byte 0 controls compatibility, independently of release numbering.

### Fast requests

The library uses these when the firmware offers them. Older libraries and firmware keep using the frames above.

| Byte | Content |
| --- | --- |
| 0 | `F5` |
| 1 | Operation, plus `80` when the data goes to the eZ80 |
| 2–7 | Function, offset (2), size or argument (2) and tag, as in the normal request |
| 8–9 | Length of the data |
| 10 | XOR of bytes 0–9 |

- While the chip is idle, a request needs no `A5` first. After a job starts, the library synchronizes once.
- `WRITE`, `READ`, `CRYPTO` and `SECRET` move everything with one request, in frames of 512 bytes. Interrupts are on between frames.
- Data to the chip follows the request directly. Before data to the eZ80, the chip sends `00` and the operation plus 1.
- The chip ends every request with `00` and the operation plus 1, or `EE` when it refused the request or missed a part. There is no status frame. The library then tries again.
- `SECRET` starts with a 2-byte frame that holds the status and the tag. The chip wipes the result once all of it was sent.

Every job carries a tag, and its result carries the same one. A result with another tag counts as lost. The chip refuses to
hand out a crypto result without the tag of its job, so two users of the chip cannot get each other's secrets.

`lib/armaccel_proto.h` is the only definition, used by the firmware, the library and lwIP-CE.

## What keeps the chip safe

- TI's bootloader is never written. It can always take a new firmware.
- The manager writes only ARMAccel. Opening TI's Python app reinstalls TI's own firmware.
- The first block is cleared first and written last. After an interruption the chip stays in the bootloader and can accept another installation.
- Before offering to write, the program unpacks `ARMFW` in RAM and checks its length, CRC-32, initial vectors, firmware marker and protocol. The checksum detects corruption but cannot authenticate the publisher. Use trusted release files.
- The installed firmware is read back from the chip and compared.
- ARMAccel returns to the bootloader when nobody talks to it for about 16 seconds after it starts.
- A watchdog stops every job after 16 seconds, and a crash restarts the chip. Kernels cannot write flash by accident,
  because the flash controller is locked while they run. A kernel can undo that lock on purpose, so only run kernels you trust.

Bootloader transfers are slower on purpose: about half the speed of the ones to ARMAccel. That is the speed that was
tested on a real calculator.
