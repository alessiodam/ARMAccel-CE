// A kernel that breaks on purpose, for the Recovery demo.

#include "misbehave_types.h"

uint32_t kernel(const uint32_t *way)
{
  // An illegal instruction. The chip restarts right away.
  if (*way == MISBEHAVE_CRASH) __builtin_trap();
  // Never ends. The watchdog of the chip restarts it after 16 seconds.
  for (;;) __asm__ volatile("nop");
}
