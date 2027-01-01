#include "accelerator.h"

uint8_t accelerator_restart(void)
{
  armaccel_cleanup();
  return armaccel_init();
}

bool accelerator_call(uint8_t function, const armaccel_input_t *inputs, uint8_t input_count,
                      const armaccel_output_t *outputs, uint8_t output_count)
{
  uint8_t status = armaccel_call(function, inputs, input_count, outputs, output_count);

  // ML-DSA also needs the memory where kernels live. If a kernel was there before, restart the chip to free it, and
  // try once more.
  if (status == ARMACCEL_JOB_NO_ROOM && accelerator_restart() == ARMACCEL_OK)
    status = armaccel_call(function, inputs, input_count, outputs, output_count);
  return status == ARMACCEL_JOB_OK;
}

bool kernel_start(const uint8_t *code, size_t code_size, const void *argument, size_t argument_size)
{
  unsigned argument_at = (code_size + 3) & ~3u;

  // Offsets count from the start of the 16 KB for kernels. armaccel_run gets the offset of the code and the offset of
  // the data. The kernel receives the data as a pointer.
  return armaccel_write(0, code, code_size) && armaccel_write(argument_at, argument, argument_size) &&
         armaccel_run(0, argument_at);
}

const char *job_text(uint8_t status)
{
  switch (status) {
  case ARMACCEL_JOB_NONE: return "Still running";
  case ARMACCEL_JOB_OK: return "Finished";
  case ARMACCEL_JOB_REJECTED: return "Input refused";
  case ARMACCEL_JOB_TIMEOUT: return "Took too long";
  case ARMACCEL_JOB_LOST: return "The chip restarted";
  case ARMACCEL_JOB_NO_ROOM: return "Not enough memory on the chip";
  default: return "Could not be sent";
  }
}
