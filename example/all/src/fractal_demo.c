// A kernel that runs in the background, while the eZ80 keeps drawing and reading keys. It goes through these states:
// NEEDED, RUNNING while the chip draws, and then SHOWN or FAILED.

#include "accelerator.h"
#include "accelkernel/fractal_types.h"
#include "demos.h"
#include "show.h"
// Made from accelkernel/fractal.c during the build. It holds the kernel in an array called fractal.
#include <fractal.h>
#include <ui.h>

#define SCALE 2
#define POLL_MS 30
#define PAN 16
#define STEP_START (FRACTAL_ONE(5) / (2 * FRACTAL_WIDTH))
#define STEP_SMALLEST 64
#define FRACTAL_ONE(x) ((int32_t)(x) << FRACTAL_ONE_BITS)
#define JOB_AT KERNEL_ARGUMENT_AT(fractal)
#define COLOR_STEP 1057u
#define FIRST_COLOR 0x0210
#define CENTER_X (-FRACTAL_ONE(3) / 4)

// A graphx sprite: the width, the height, and then the pixels.
static uint8_t sprite_data[2 + FRACTAL_PIXELS];
static int32_t center_x = CENTER_X, center_y, step = STEP_START;
static enum { NEEDED, RUNNING, SHOWN, FAILED } state;
static unsigned version, took;
static clock_t started;

static void set_colors(void)
{
  for (uint8_t i = 0; i < FRACTAL_ROUNDS; i++)
    gfx_palette[FRACTAL_FIRST_COLOR + i] = (uint16_t)(i * COLOR_STEP + FIRST_COLOR);
  gfx_palette[FRACTAL_FIRST_COLOR + FRACTAL_ROUNDS] = 0;
}

// Sends only the view, and not the pixels after it, because the kernel fills those in.
static void start(void)
{
  const fractal_view_t view = {center_x - step * (FRACTAL_WIDTH / 2), center_y - step * (FRACTAL_HEIGHT / 2), step};

  started = clock();
  state = kernel_start(fractal, sizeof fractal, &view, sizeof view) ? RUNNING : FAILED;
}

// Called for every frame while the kernel runs.
static void collect(void)
{
  // This does not wait. It returns 0 while the kernel is still busy.
  uint8_t status = armaccel_run_result(NULL);

  if (!status) return;
  // Finished: fetch the pixels, which come after the view.
  if (status == ARMACCEL_JOB_OK && armaccel_read(JOB_AT + sizeof(fractal_view_t), sprite_data + 2, FRACTAL_PIXELS)) {
    sprite_data[0] = FRACTAL_WIDTH;
    sprite_data[1] = FRACTAL_HEIGHT;
    state = SHOWN;
    took = milliseconds(clock() - started);
    version++;
  } else state = FAILED;
}

static void handle_keys(void)
{
  int32_t move = step * PAN, old_step = step, old_x = center_x, old_y = center_y;

  if (ui_key_pressed(sk_Left)) center_x -= move;
  if (ui_key_pressed(sk_Right)) center_x += move;
  if (ui_key_pressed(sk_Up)) center_y -= move;
  if (ui_key_pressed(sk_Down)) center_y += move;
  if (ui_key_pressed(sk_Add) && step > STEP_SMALLEST) step /= 2;
  if (ui_key_pressed(sk_Sub) && step < STEP_START) step *= 2;
  if (old_step != step || old_x != center_x || old_y != center_y) state = NEEDED;
}

static void draw(ui_rect_t area, void *context)
{
  (void)context;
  gfx_ScaledSprite_NoClip((gfx_sprite_t *)sprite_data, area.x + (area.w - FRACTAL_WIDTH * SCALE) / 2, area.y, SCALE,
                          SCALE);
}

void fractal_demo(void)
{
  set_colors();
  if (state != RUNNING) handle_keys();
  if (state == NEEDED) start();
  else if (state == RUNNING) collect();
  if (version) ui_canvas(FRACTAL_HEIGHT * SCALE, draw, NULL, version);
  if (state == FAILED) show_result("The kernel did not finish", false);
  else if (state == SHOWN) ui_caption(ui_fmt("Arrows move, + and - zoom. %u points in %u ms", FRACTAL_PIXELS, took));
  else {
    ui_caption("The chip is drawing while this screen stays alive");
    // Draw the next frame soon, to ask again whether the kernel is done.
    ui_wake(POLL_MS);
  }
}

// The chip runs one job at a time, so stop the kernel before another demo needs the chip.
void fractal_leave(void)
{
  if (state != RUNNING) return;
  accelerator_restart();
  state = NEEDED;
}
