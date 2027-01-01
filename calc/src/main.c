#include "chip.h"
#include "home.h"
#include "keys.h"
#include "warning.h"
#include "work.h"
#include <armaccel.h>
#include <ui.h>

static const uint8_t shortcuts[ACTIONS] = {sk_1, sk_2, sk_3, sk_4};

static void look_at_chip(chip_info_t *info)
{
  chip_state_t state;

  ui_titlebar("ARMAccel", NULL);
  ui_text("Looking for the chip");
  ui_wake(0);
  ui_frame();
  state = chip_open();
  chip_describe(state, info);
  if (state >= CHIP_BOOTLOADER) armaccel_close();
  keys_start_scan();
  ui_wake(0);
}

static void start(action_t action, chip_info_t *info)
{
  const char *name = action_name(action, info);

  if (action <= ACTION_RESTORE && !warning_accepted(action)) return;
  work_screen(action, name);
  ui_wake(0);
  ui_frame();
  look_at_chip(info);
}

int main(void)
{
  chip_info_t info;
  int next = -1;

  ui_init();
  ui_wake(0);
  ui_frame();
  look_at_chip(&info);
  while (ui_frame()) {
    if (next >= 0) {
      start(next, &info);
      next = -1;
      ui_wake(0);
      continue;
    }
    next = home_draw(&info);
    for (uint8_t i = 0; i < ACTIONS; i++)
      if (ui_key_pressed(shortcuts[i])) next = i;
    if (next >= 0) ui_wake(0);
  }
  ui_exit();
  return 0;
}
