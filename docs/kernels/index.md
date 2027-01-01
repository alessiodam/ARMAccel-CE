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
from its start.

`armaccel_run_wait()` waits for the kernel, for at most 20 seconds. To keep drawing or reading keys in the meantime, call
`armaccel_run_result()` now and then instead. It returns 0 while the kernel runs, and also when the chip does not answer,
so give up after 20 seconds. The fractal in `example/all` shows how.

| Status | Meaning |
| --- | --- |
| `ARMACCEL_JOB_NONE` (0) | Still running |
| `ARMACCEL_JOB_OK` | Finished, the result is valid |
| `ARMACCEL_JOB_TIMEOUT` | No answer within 20 seconds. Close the chip |
| `ARMACCEL_JOB_LOST` | The kernel crashed or ran too long, and the chip restarted. Send the kernel again |

## When it is worth it

Sending or fetching 512 bytes takes about 2.5 ms, and starting an empty kernel takes about 3 ms. A job that takes the
eZ80 less than 5 ms is not worth sending. `test/bench` compares ten small jobs.

## Secrets

A kernel can read the whole memory of the chip, and so can the kernel of the next program until the chip is closed.
Overwrite secrets at the end of your kernel. The built-in crypto does that by itself: see [Use it safely](../crypto/safety.md).
