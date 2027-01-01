// Small helpers that the demos share, on top of armaccel.h.

#ifndef ACCELERATOR_H
#define ACCELERATOR_H

#include <armaccel.h>

// Where kernel_start puts the data of a kernel: right after its code, rounded up to a multiple of 4. The ARM crashes
// when it reads a 32-bit number from any other address.
#define KERNEL_ARGUMENT_AT(code) ((sizeof(code) + 3) & ~3u)

// Turns the chip off and on. This stops a running kernel and clears the memory of the chip.
uint8_t accelerator_restart(void);
// Runs a built-in crypto function and waits for it.
bool accelerator_call(uint8_t function, const armaccel_input_t *inputs, uint8_t input_count,
                      const armaccel_output_t *outputs, uint8_t output_count);
// Sends a kernel and its data, and starts it. It does not wait.
bool kernel_start(const uint8_t *code, size_t code_size, const void *argument, size_t argument_size);
// What an ARMACCEL_JOB_ status means, as text for the screen.
const char *job_text(uint8_t status);

#endif
