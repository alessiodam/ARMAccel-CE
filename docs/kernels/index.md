# Write a kernel

A kernel is a C function that runs on the ARM chip. Your program sends it to the chip's RAM, starts it, and reads the
result back. Nothing is flashed, and the kernel is gone when the program closes the chip.

`example/kernel` is the smallest complete program. `example/all` has three kernels and a user interface. Copy either one
to start.

## 1. Write the kernel

Put every kernel in its own file in `src/accelkernel`. The entry point is always called `kernel`.

```c
#include "primes_types.h"

uint32_t kernel(primes_t *job)
{
  uint32_t count = 0;

  for (uint32_t number = 2; number < job->limit; number++)
    if (is_prime(number)) job->largest[count++ % PRIMES_SHOWN] = number;
  return count;
}
```

It gets one pointer, to data that your program placed in the chip's memory, and returns one 32-bit number. Share the
struct between both sides through a header.

| Rule | Why |
| --- | --- |
| Use `uint8_t`, `uint16_t` and `uint32_t` in shared structs, never `int` or pointers | `int` is 24 bits on the eZ80 and 32 bits on the ARM |
| Put the largest members first | The ARM aligns a `uint32_t` to 4 bytes, the eZ80 does not |
| Place the argument at a multiple of 4 | The ARM crashes on an unaligned 32-bit read |
| Set every global and static variable before you use it | They keep the value from the last run until you send the kernel again |
| Use less than 3 KB of stack | The stack is 4 KB, shared with the firmware |
| Finish within 16 seconds | The chip restarts itself after that |

There is no C library on the chip. Division and 64-bit maths work. There is no hardware floating point, so `float` works
but is slow.

## 2. Build it

Add this to your makefile, above the line that includes the CE toolchain:

```make
ARMACCEL_PROGRAM = YES
ARMACCEL_KERNELS = src/accelkernel
ARMACCEL_BUILD = obj/accelkernel
include path/to/ARMAccel/kernel/kernel.mk
```

Every `src/accelkernel/NAME.c` becomes a header `NAME.h` that holds an array called `NAME`. You need
`arm-none-eabi-gcc`.

## 3. Run it

```c
#include <armaccel.h>
#include <primes.h>

#define JOB_AT ((sizeof primes + 3) & ~3u)

static uint8_t count_primes(primes_t *job, uint32_t *count)
{
  uint8_t status;

  if (!armaccel_write(0, primes, sizeof primes) || !armaccel_write(JOB_AT, job, sizeof *job) ||
      !armaccel_run(0, JOB_AT))
    return ARMACCEL_JOB_NOT_SENT;
  status = armaccel_run_wait(count);
  if (status == ARMACCEL_JOB_OK && !armaccel_read(JOB_AT, job, sizeof *job)) return ARMACCEL_JOB_LOST;
  return status;
}
```

Call `armaccel_init()` once before this and `armaccel_cleanup()` at the end. Code and data share 16 KB, and offsets count
from its start: see [Memory and offsets](#memory-and-offsets).

`armaccel_run_wait()` waits for the kernel, for at most 20 seconds. To keep drawing or reading keys in the meantime, call
`armaccel_run_result()` now and then instead. It returns 0 while the kernel runs, and also when the chip does not answer,
so give up after 20 seconds. The fractal in `example/all` shows how.

| Status | Meaning |
| --- | --- |
| `ARMACCEL_JOB_NONE` (0) | Still running |
| `ARMACCEL_JOB_OK` | Finished, the result is valid |
| `ARMACCEL_JOB_TIMEOUT` | No answer within 20 seconds. Close the chip |
| `ARMACCEL_JOB_LOST` | The kernel crashed or ran too long, and the chip restarted. Send the kernel again |

## Memory and offsets

Valid offsets are `0x0000` to `0x3FFF`. All 16 KB are for your kernel and its data. You can
[borrow 8 KB more](#borrow-8-kb-more) from the built-in crypto. The firmware's own RAM is outside this range. `armaccel_proto.h`, which `armaccel.h` includes, names the range:

| Name | Value | Meaning |
| --- | --- | --- |
| `ARMACCEL_POOL` | `0x20001000` | Coprocessor address of offset 0 |
| `ARMACCEL_POOL_SIZE` | `0x4000` | Size in bytes |
| `ARMACCEL_POOL_BORROWED_SIZE` | `0x6000` | Size in bytes after `armaccel_borrow()` |

The coprocessor address is `ARMACCEL_POOL + offset`. A transfer must also end inside the range.

- **Code uses the same memory.** `kernel.ld` links the kernel at offset 0, so write it there. Put data after it, rounded
  up to 4 bytes, as `JOB_AT` does above.
- **`armaccel_run(entry, argument)` takes two offsets.** The kernel receives `argument` as a real pointer.
- **Align data to 4 bytes** when the kernel reads or writes it as 32-bit values. The firmware does not check this.

To pass a pointer inside a struct, store the coprocessor address in a `uint32_t` and cast it in the kernel. Pointers are
24 bits on the eZ80, so never put pointer types in a shared struct.

The shared header, `sum_types.h`:

```c
#include <stdint.h>

typedef struct {
  uint32_t values; // coprocessor address of an array of uint32_t
  uint32_t count;
} sum_t;
```

The kernel, `sum.c`:

```c
#include "sum_types.h"

uint32_t kernel(sum_t *job)
{
  const uint32_t *values = (const uint32_t *)job->values;
  uint32_t total = 0;

  for (uint32_t i = 0; i < job->count; i++) total += values[i];
  return total;
}
```

The calculator side:

```c
#include <armaccel.h>
#include <sum.h>
#include "accelkernel/sum_types.h"

#define JOB_AT ((sizeof sum + 3) & ~3u)
#define VALUES_AT (JOB_AT + sizeof(sum_t)) // sum_t is 8 bytes, so this stays aligned

static uint8_t add_up(const uint32_t *values, uint32_t count, uint32_t *total)
{
  sum_t job = {ARMACCEL_POOL + VALUES_AT, count};

  if (count > (ARMACCEL_POOL_SIZE - VALUES_AT) / sizeof *values) return ARMACCEL_JOB_NOT_SENT;
  if (!armaccel_write(0, sum, sizeof sum) || !armaccel_write(JOB_AT, &job, sizeof job) ||
      !armaccel_write(VALUES_AT, values, count * sizeof *values) || !armaccel_run(0, JOB_AT))
    return ARMACCEL_JOB_NOT_SENT;
  return armaccel_run_wait(total);
}
```

### Borrow 8 KB more

The built-in crypto works in the 8 KB after kernel memory. When your program does not need crypto at that moment, call
`armaccel_borrow()`. Offsets up to `0x5FFF` then work in `armaccel_write()`, `armaccel_read()` and `armaccel_run()`, and
the new part starts as zeros. It returns false on firmware older than 0.2.0, so you can fall back to 16 KB.

Crypto always works, and takes the memory back when a job starts, also when lwIP-CE starts it. The chip then wipes
offsets from `0x4000`, refuses them, and refuses every `armaccel_run()`. The first 16 KB stay. To continue, call
`armaccel_borrow()` again and send everything from `0x4000` on again.

- Put code and data that have to last in the first 16 KB, and large buffers after it.
- Read results before you start crypto.
- `armaccel_borrow()` drops a crypto job that is not finished or read. Its status becomes `ARMACCEL_JOB_LOST`.
- The loan ends when the chip is closed. Nested calls must all be closed first.

A kernel can also use `0x20005000` to `0x20006FFF` as scratch memory while it runs, without borrowing. Do not rely on it
being zero: it can hold what an earlier kernel left. Crypto data is always wiped before a kernel starts.

**ML-DSA needs kernel memory too.** Key generation, signing and verifying use it as workspace. After the first
`armaccel_write()` the firmware keeps it for kernels, even when none is running, and ML-DSA returns
`ARMACCEL_JOB_NO_ROOM`. Run ML-DSA before you send a kernel, or turn the chip off and on again with `armaccel_cleanup()`
and `armaccel_init()`, then send the kernel again. Nested calls must all be closed first. The other built-in functions do
not use this memory.

## When it is worth it

Sending or fetching takes about 1.5 ms for every 512 bytes, and an empty kernel takes about 1.3 ms, measured in an
emulator. One large transfer is faster than many small ones. A job that takes the eZ80 less than 2 ms is not worth sending. `test/bench` compares ten small jobs.

## Secrets

A kernel can read the whole memory of the chip, and so can the kernel of the next program until the chip is closed.
Overwrite secrets at the end of your kernel. The built-in crypto does that by itself: see [Use it safely](../crypto/safety.md).
