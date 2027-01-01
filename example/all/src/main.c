// The list of demos and the loop that shows them. Every demo has its own file, called NAME_demo.c. To see how to use
// the chip, start with one of those.

#include "demos.h"
#include <armaccel.h>
#include <ui.h>

#define ROW_HEIGHT 24
#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

typedef struct {
  const char *name, *about;
  // show draws the demo and runs for every frame. leave stops what is still running, and can be NULL.
  void (*show)(void), (*leave)(void);
} demo_t;

static const demo_t demos[] = {
    {"Chip", "Firmware, supply voltages and temperature", chip_demo, NULL},
    {"Hash", "SHA-2 and SHA-3 while you type", hash_demo, NULL},
    {"Seal", "Hide a message with AES-GCM", seal_demo, NULL},
    {"Exchange", "Agree on a secret, also post-quantum", exchange_demo, NULL},
    {"Sign", "P-256 and ML-DSA signatures", sign_demo, NULL},
    {"Fractal", "Your own kernel, running in the background", fractal_demo, fractal_leave},
    {"Sort", "The same C code on both chips", sort_demo, NULL},
    {"Recovery", "What happens when a kernel breaks", recovery_demo, recovery_leave},
};
static const demo_t *current;
static ui_list_t list;

static void home(void)
{
  int index, chosen;

  ui_list_begin(&list, COUNT(demos), ROW_HEIGHT, UI_FILL);
  while (ui_list_next(&list, &index)) {
    ui_label(demos[index].name);
    ui_caption(demos[index].about);
  }
  chosen = ui_list_end(&list);
  if (chosen < 0) return;
  current = &demos[chosen];
  ui_wake(0);
}

static void no_accelerator(uint8_t problem)
{
  ui_heading("No accelerator");
  ui_text(armaccel_strerror(problem));
  ui_caption("This demo needs a TI-84 Plus CE Python with ARMAccel installed.");
}

int main(void)
{
  uint8_t problem;

  ui_init();
  ui_wake(0);
  ui_frame();
  // Starting the chip takes a moment, so draw something first.
  ui_titlebar("ARMAccel demo", NULL);
  ui_text("Starting the chip");
  ui_wake(0);
  ui_frame();
  // Start the chip once, and keep it on while the program runs.
  problem = armaccel_init();
  ui_wake(0);
  while (ui_frame()) {
    const char *keys[UI_SOFTKEYS] = {[UI_F1] = current ? "Back" : NULL, [UI_F5] = "Quit"};
    const demo_t *shown = current;
    int key = ui_softkeys(keys);
    bool clear = ui_key_pressed(sk_Clear);

    if (key == UI_F5 || (clear && !shown)) ui_quit();
    ui_titlebar(shown ? shown->name : "ARMAccel demo", NULL);
    if (problem) no_accelerator(problem);
    else if (shown) shown->show();
    else home();
    if (shown && (key == UI_F1 || clear)) {
      if (shown->leave) shown->leave();
      current = NULL;
      ui_wake(0);
    }
  }
  // Always do this before the program ends. It turns the chip off and clears its memory.
  if (!problem) armaccel_cleanup();
  ui_exit();
  return 0;
}
