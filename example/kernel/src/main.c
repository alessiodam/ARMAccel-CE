// The smallest program with its own kernel. It counts primes on the ARM chip and shows the result. This file runs on
// the eZ80. The kernel is in accelkernel/primes.c.

#include "accelkernel/primes_types.h"
#include <armaccel.h>
// Made from accelkernel/primes.c during the build. It holds the kernel in an array called primes.
#include <primes.h>
#include <stdio.h>
#include <ti/getcsc.h>
#include <ti/screen.h>

#define LIMIT 50000
// Where the data goes in the chip's memory: right after the code, rounded up to a multiple of 4. The ARM crashes when
// it reads a 32-bit number from any other address.
#define JOB_AT ((sizeof primes + 3) & ~3u)

// Sends the kernel and its data, runs it, and gets the changed data back.
static uint8_t count_primes(primes_t *job, uint32_t *count)
{
  uint8_t status;

  // The chip has 16 KB for kernels, and offsets count from its start. The code goes to 0 and the data after it. Then
  // armaccel_run starts the code at 0 and gives it the address of the data.
  if (!armaccel_write(0, primes, sizeof primes) || !armaccel_write(JOB_AT, job, sizeof *job) ||
      !armaccel_run(0, JOB_AT))
    return ARMACCEL_JOB_NOT_SENT;
  // Waits for the kernel and gets the number it returned. To do other work in the meantime, call armaccel_run_result
  // now and then instead. The fractal in example/all does that.
  status = armaccel_run_wait(count);
  // The kernel changed the copy on the chip, so fetch that copy.
  if (status == ARMACCEL_JOB_OK && !armaccel_read(JOB_AT, job, sizeof *job)) return ARMACCEL_JOB_LOST;
  return status;
}

static void show(const primes_t *job, uint32_t count)
{
  char text[27];

  snprintf(text, sizeof text, "%lu primes below %lu", (unsigned long)count, (unsigned long)job->limit);
  os_PutStrFull(text);
  os_NewLine();
  snprintf(text, sizeof text, "Largest: %lu", (unsigned long)job->largest[(count - 1) % PRIMES_SHOWN]);
  os_PutStrFull(text);
}

int main(void)
{
  static primes_t job = {.limit = LIMIT};
  uint32_t count;
  // Starts the chip. This fails on a calculator without the chip, or without ARMAccel on it.
  uint8_t result = armaccel_init();

  os_ClrHome();
  if (result != ARMACCEL_OK) os_PutStrFull(armaccel_strerror(result));
  else {
    if (count_primes(&job, &count) == ARMACCEL_JOB_OK) show(&job, count);
    else os_PutStrFull("The kernel did not finish");
    // Always do this before the program ends. It turns the chip off and clears its memory.
    armaccel_cleanup();
  }
  while (!os_GetCSC()) {}
  return 0;
}
