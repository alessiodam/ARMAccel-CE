#include "actions.h"
#include "checks.h"
#include "chip.h"
#include "flasher.h"
#include "fractal.h"
#include "report.h"
#include <armaccel.h>

static bool run_open(action_t action, chip_state_t state)
{
  if (action == ACTION_INSTALL) return install_armaccel();
  if (action == ACTION_RESTORE) return restore_python();
  if (state != CHIP_ARMACCEL) {
    say("Install ARMAccel first");
    return false;
  }
  return action == ACTION_CHECK ? check_chip() : draw_fractal();
}

bool run_action(action_t action)
{
  chip_state_t state = chip_open();
  bool ok = false;

  if (state == CHIP_UNSUPPORTED) say("No supported chip or OS found");
  else if (state == CHIP_SILENT) say("The chip does not answer");
  else {
    report_started();
    ok = run_open(action, state);
    armaccel_close();
  }
  return ok;
}
