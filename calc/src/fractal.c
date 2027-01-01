#include "fractal.h"
#include "../../fw/build/mandelbrot.h"
#include "../../kernels/mandelbrot_types.h"
#include "chip.h"
#include "keys.h"
#include "report.h"
#include <armaccel.h>
#include <graphx.h>
#include <string.h>
#include <time.h>
#include <ui.h>

#define ROWS 120
#define LEFT (-9216)
#define TOP (-4608)
#define STEP 77
#define PARAMETERS 16
#define PARAMETERS_AT ((sizeof mandelbrot + 3) & ~3u)
#define COLOR_STEP 1057u
#define FIRST_COLOR 0x0210

static mandel_t row;

static void set_colors(void)
{
  for (uint8_t i = 0; i < MANDEL_ITERATIONS; i++) gfx_palette[i] = (uint16_t)(i * COLOR_STEP + FIRST_COLOR);
  gfx_palette[MANDEL_ITERATIONS] = 0;
}

static void draw_row(uint8_t y)
{
  for (uint8_t x = 0; x < MANDEL_WIDTH; x++) {
    uint8_t *pixel = &gfx_vbuffer[y * 2][x * 2];

    pixel[0] = pixel[1] = row.out[x];
  }
  memcpy(gfx_vbuffer[y * 2 + 1], gfx_vbuffer[y * 2], GFX_LCD_WIDTH);
}

static bool draw_rows(void)
{
  for (uint8_t y = 0; y < ROWS; y++) {
    row = (mandel_t){.x = LEFT, .y = TOP + y * STEP, .step = STEP, .width = MANDEL_WIDTH};
    if (!armaccel_write(PARAMETERS_AT, &row, PARAMETERS) || !armaccel_run(0, PARAMETERS_AT) ||
        armaccel_run_wait(NULL) != ARMACCEL_JOB_OK || !armaccel_read(PARAMETERS_AT, &row, sizeof row))
      return false;
    draw_row(y);
  }
  return true;
}

bool draw_fractal(void)
{
  clock_t start = clock();
  bool ok;

  if (!armaccel_write(0, mandelbrot, sizeof mandelbrot)) return false;
  gfx_SetDrawScreen();
  gfx_FillScreen(0);
  set_colors();
  ok = draw_rows();
  start = clock() - start;
  if (ok) {
    keys_wait_release();
    keys_wait_press();
  }
  gfx_SetDrawBuffer();
  ui_palette(ui_palette_default, UI_ROLES);
  ui_invalidate();
  if (ok) say("%u points in %u ms", ROWS * MANDEL_WIDTH, (unsigned)((unsigned long)start * 1000 / CLOCKS_PER_SEC));
  else say("The chip stopped answering");
  return ok;
}
