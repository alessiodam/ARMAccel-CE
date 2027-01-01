// Sorts the same numbers on both chips with the same C code, and compares time and result.

#include "accelerator.h"
#include "accelkernel/shell_sort.h"
#include "demos.h"
#include "show.h"
// Made from accelkernel/sort.c during the build. It holds the kernel in an array called sort.
#include <sort.h>
#include <stdlib.h>
#include <string.h>
#include <ui.h>

#define JOB_AT KERNEL_ARGUMENT_AT(sort)

static uint16_t here[SORT_COUNT], there[SORT_COUNT];
static unsigned here_ms, there_ms;
static uint8_t status;
static bool done, same;

static void race(void)
{
  clock_t start;

  for (unsigned i = 0; i < SORT_COUNT; i++) here[i] = there[i] = (uint16_t)rand();
  // First on the eZ80.
  start = clock();
  shell_sort(here, SORT_COUNT);
  here_ms = milliseconds(clock() - start);

  // Then on the ARM: send the code and the numbers, wait, and fetch the sorted numbers.
  start = clock();
  status = kernel_start(sort, sizeof sort, there, sizeof there) ? armaccel_run_wait(NULL) : ARMACCEL_JOB_NOT_SENT;
  if (status == ARMACCEL_JOB_OK && !armaccel_read(JOB_AT, there, sizeof there)) status = ARMACCEL_JOB_LOST;
  there_ms = milliseconds(clock() - start);
  same = status == ARMACCEL_JOB_OK && !memcmp(here, there, sizeof here);
  done = true;
  ui_wake(0);
}

void sort_demo(void)
{
  ui_text(ui_fmt("Sorts %u numbers with the same C code on both chips. The ARM time includes sending.", SORT_COUNT));
  if (ui_button("Race")) race();
  if (!done) return;
  show_row("eZ80", ui_fmt("%u ms", here_ms));
  show_row("ARM", ui_fmt("%u ms", there_ms));
  show_result(same ? "Same result on both" : job_text(status), same);
}
