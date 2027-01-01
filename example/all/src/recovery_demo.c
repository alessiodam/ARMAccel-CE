// Runs a kernel that breaks on purpose. The chip restarts by itself, and the program gets ARMACCEL_JOB_LOST. After
// that the chip works again, but the kernel has to be sent again.

#include "accelerator.h"
#include "accelkernel/misbehave_types.h"
#include "demos.h"
#include "show.h"
#include <misbehave.h>
#include <ui.h>

#define POLL_MS 100

static bool running;
static uint8_t status;
static clock_t started;
static unsigned took;

static void start(uint32_t way)
{
  started = clock();
  running = kernel_start(misbehave, sizeof misbehave, &way, sizeof way);
  status = running ? ARMACCEL_JOB_NONE : ARMACCEL_JOB_NOT_SENT;
}

static void poll(void)
{
  // Returns 0 as long as the kernel runs, and also while the chip restarts.
  status = armaccel_run_result(NULL);
  took = milliseconds(clock() - started);
  if (status) running = false;
  else ui_wake(POLL_MS);
}

void recovery_demo(void)
{
  ui_text("A broken kernel cannot freeze the calculator. The chip restarts, and the program is told.");
  ui_enabled(!running);
  if (ui_button("Crash")) start(MISBEHAVE_CRASH);
  if (ui_button("Loop forever")) start(MISBEHAVE_HANG);
  ui_enabled(true);
  if (running) poll();
  if (!started) return;
  show_row("Status", job_text(status));
  show_row("After", ui_fmt("%u ms", took));
  if (running) ui_caption("The chip stops a stuck kernel after 16 seconds.");
}

// Do not wait for a stuck kernel: turning the chip off and on stops it too.
void recovery_leave(void)
{
  if (running) accelerator_restart();
  running = false;
  started = 0;
}
