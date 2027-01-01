#include "home.h"
#include "styles.h"
#include <ui.h>

#define ROW_HEIGHT 12
#define GAP 4

static const int status_columns[] = {110, UI_FILL};
static ui_list_t list;

static const char *state_text(const chip_info_t *info)
{
  switch (info->state) {
  case CHIP_ARMACCEL: return ui_fmt("ARMAccel, version %u", info->version);
  case CHIP_PYTHON: return "TI's Python firmware";
  case CHIP_BOOTLOADER: return "Bootloader only";
  case CHIP_SILENT: return "No answer";
  default: return "Not supported";
  }
}

static void status_row(const char *label, const char *value)
{
  ui_columns(2, status_columns);
  ui_text(label);
  ui_next_style(&style_value);
  ui_text(value);
}

const char *action_name(action_t action, const chip_info_t *info)
{
  switch (action) {
  case ACTION_INSTALL: return info->state == CHIP_ARMACCEL ? "Reinstall ARMAccel" : "Install ARMAccel";
  case ACTION_RESTORE: return "Restore Python";
  case ACTION_CHECK: return "Check chip";
  default: return "Fractal demo";
  }
}

static const char *action_about(action_t action, const chip_info_t *info)
{
  if (action <= ACTION_RESTORE && !info->python_app) return "Needs TI's Python app on this calculator.";
  switch (action) {
  case ACTION_INSTALL: return "Lets programs use the chip. Python stops working until you restore it.";
  case ACTION_RESTORE: return "Puts TI's firmware back on the chip.";
  default:
    if (info->state != CHIP_ARMACCEL) return "Install ARMAccel first.";
    return action == ACTION_CHECK ? "Tests the crypto, kernels and crash recovery."
                                  : "19200 points, drawn by the chip.";
  }
}

int home_draw(const chip_info_t *info)
{
  static const char *const softkeys[UI_SOFTKEYS] = {[UI_F5] = "Quit"};
  int chosen, index;

  if (ui_softkeys(softkeys) == UI_F5 || ui_key_pressed(sk_Clear)) ui_quit();
  ui_titlebar("ARMAccel", NULL);
  ui_panel_begin("Coprocessor");
  status_row("Running", state_text(info));
  status_row("Python app", info->python_app ? "Found" : "Not found");
  ui_panel_end();
  ui_space(GAP);
  ui_list_begin(&list, ACTIONS, ROW_HEIGHT, ACTIONS * ROW_HEIGHT + GAP);
  while (ui_list_next(&list, &index)) ui_text(ui_fmt("%d  %s", index + 1, action_name(index, info)));
  chosen = ui_list_end(&list);
  ui_caption(action_about(list.selected, info));
  return chosen;
}
