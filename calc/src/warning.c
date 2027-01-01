#include "warning.h"
#include "keys.h"
#include "styles.h"
#include <ui.h>

#define LOCK_MS 3000
#define REFRESH_MS 200
#define GAP 6

static void first_text(void)
{
  ui_text("This rewrites the firmware of the Python coprocessor. If something goes wrong, the chip may be damaged for "
          "good, and Python may never work again on this calculator.");
  ui_space(GAP);
  ui_text("There are safety checks and ways to recover, but nobody can promise that they always work.");
  ui_space(GAP);
  ui_next_style(&style_danger_text);
  ui_text("Only go on if you accept that risk.");
}

static void last_text(action_t action)
{
  ui_text(action == ACTION_INSTALL ? "TI's firmware will be replaced. Python stops working until you restore it."
                                   : "TI's firmware will be written again.");
  ui_space(GAP);
  ui_text("Check first:");
  ui_text("- The battery is well charged.");
  ui_text("- The USB cable is unplugged.");
  ui_space(GAP);
  ui_next_style(&style_danger_text);
  ui_text("While it is writing, do not press reset, do not turn the calculator off, and do not touch the battery.");
  ui_space(GAP);
  ui_text("You do this at your own risk.");
}

static int draw(action_t action, bool last, unsigned long shown)
{
  unsigned long passed = ui_ms() - shown;
  bool locked = passed < LOCK_MS;
  const char *keys[UI_SOFTKEYS] = {0};
  uint8_t yes = last ? UI_F1 : UI_F5, no = last ? UI_F5 : UI_F1;
  int pressed;

  keys[yes] = locked ? ui_fmt("Wait %u", (unsigned)((LOCK_MS - passed + 999) / 1000)) : last ? "WRITE" : "Next";
  keys[no] = "Cancel";
  pressed = ui_softkeys(keys);
  ui_next_style(&style_danger_bar);
  ui_titlebar(last ? "LAST WARNING" : "WARNING", action == ACTION_INSTALL ? "Install" : "Restore");
  ui_space(GAP);
  ui_next_style(&style_danger_text);
  ui_heading("THIS CAN BRICK THE PYTHON CHIP");
  ui_space(GAP);
  if (last) last_text(action);
  else first_text();
  if (pressed == no || ui_key_pressed(sk_Clear)) return UI_NO;
  return pressed == yes && !locked ? UI_YES : UI_PENDING;
}

static int ask(action_t action, bool last)
{
  unsigned long shown = ui_ms();
  int answer;

  while ((answer = draw(action, last, shown)) == UI_PENDING) {
    ui_wake(REFRESH_MS);
    ui_frame();
  }
  keys_wait_release();
  do {
    ui_wake(0);
    ui_frame();
  } while (ui_key());
  return answer;
}

bool warning_accepted(action_t action)
{ return ask(action, false) == UI_YES && ask(action, true) == UI_YES; }
