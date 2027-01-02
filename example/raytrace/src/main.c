#include "accelkernel/scene.h"
#include <armaccel.h>
#include <raytrace.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/lcd.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <time.h>

#define BAND_AT ((sizeof raytrace + 3) & ~3u)
#define BLOCK_START 32
#define BLOCK_END 4
#define CHECK_COLUMNS (IMAGE_WIDTH / BLOCK_END)
#define CHECK_ROWS (IMAGE_HEIGHT / BLOCK_END)
#define PIXELS ((uint32_t)IMAGE_WIDTH * IMAGE_HEIGHT)
#define TEXT_LEFT 8
#define TEXT_TOP 168
#define TEXT_STEP 17

typedef struct {
  clock_t took;
  uint32_t pixels, different;
} score_t;

_Static_assert(BAND_AT + sizeof(band_t) <= ARMACCEL_POOL_SIZE, "the band does not fit");

static band_t band;
static uint16_t arm_pixels[CHECK_ROWS][CHECK_COLUMNS];

static uint16_t *screen_at(unsigned column, unsigned row)
{ return (uint16_t *)lcd_Ram + row * LCD_WIDTH + column; }

static bool render_on_arm(clock_t *took)
{
  clock_t start = clock();

  if (!armaccel_write(0, raytrace, sizeof raytrace)) return false;
  for (unsigned first = 0; first < IMAGE_HEIGHT; first += BAND_ROWS) {
    band.first_row = first;
    if (!armaccel_write(BAND_AT, &band.first_row, sizeof band.first_row) || !armaccel_run(0, BAND_AT) ||
        armaccel_run_wait(NULL) != ARMACCEL_JOB_OK || !armaccel_read(BAND_AT, &band, sizeof band))
      return false;
    memcpy(screen_at(0, first), band.pixels, sizeof band.pixels);
  }
  *took = clock() - start;
  return true;
}

static void keep_arm_pixels(void)
{
  for (unsigned row = 0; row < CHECK_ROWS; row++)
    for (unsigned column = 0; column < CHECK_COLUMNS; column++)
      arm_pixels[row][column] = *screen_at(column * BLOCK_END, row * BLOCK_END);
}

static void fill_block(unsigned column, unsigned row, unsigned size, uint16_t color)
{
  for (unsigned y = row; y < row + size && y < IMAGE_HEIGHT; y++) {
    uint16_t *pixel = screen_at(column, y);

    for (unsigned x = 0; x < size; x++) pixel[x] = color;
  }
}

static bool render_on_ez80(clock_t limit, score_t *score)
{
  clock_t start = clock();

  for (unsigned size = BLOCK_START; size >= BLOCK_END; size /= 2)
    for (unsigned row = 0; row < IMAGE_HEIGHT; row += size)
      for (unsigned column = 0; column < IMAGE_WIDTH; column += size) {
        uint16_t color;

        if (size < BLOCK_START && !((row | column) & (2 * size - 1))) continue;
        color = render_pixel(column, row);
        fill_block(column, row, size, color);
        score->pixels++;
        score->different += color != arm_pixels[row / BLOCK_END][column / BLOCK_END];
        score->took = clock() - start;
        if (os_GetCSC() == sk_Clear) return false;
        if (score->took >= limit) return true;
      }
  return true;
}

static void show_line(uint8_t line, const char *text)
{ os_FontDrawText(text, TEXT_LEFT, TEXT_TOP + line * TEXT_STEP); }

static uint8_t wait_key(void)
{
  uint8_t key;

  while (!(key = os_GetCSC())) {}
  return key;
}

static void show_scores(clock_t arm, const score_t *ez80)
{
  char text[40];
  uint32_t milliseconds = ez80->took * 125 / (CLOCKS_PER_SEC / 8);
  uint32_t seconds = milliseconds * (PIXELS / 100) / ez80->pixels / 10;
  uint32_t tenths = seconds * 10 / (arm / CLOCKS_PER_SEC);

  snprintf(text, sizeof text, "ARM: all pixels in %lu s", (unsigned long)(arm / CLOCKS_PER_SEC));
  show_line(0, text);
  snprintf(text, sizeof text, "eZ80: %lu of %lu", (unsigned long)ez80->pixels, (unsigned long)PIXELS);
  show_line(1, text);
  snprintf(text, sizeof text, "All would take %lu:%02lu", (unsigned long)seconds / 60, (unsigned long)seconds % 60);
  show_line(2, text);
  snprintf(text, sizeof text, "ARM %lu.%lux, %lu differ", (unsigned long)tenths / 10, (unsigned long)tenths % 10,
           (unsigned long)ez80->different);
  show_line(3, text);
}

static void compare(void)
{
  clock_t arm;
  score_t ez80 = {0};

  if (!render_on_arm(&arm)) {
    show_line(0, "The kernel did not finish");
    wait_key();
    return;
  }
  keep_arm_pixels();
  if (wait_key() == sk_Clear || !render_on_ez80(arm, &ez80)) return;
  show_scores(arm, &ez80);
  wait_key();
}

int main(void)
{
  uint8_t result = armaccel_init();

  os_ClrHome();
  if (result != ARMACCEL_OK) {
    os_PutStrFull(armaccel_strerror(result));
    wait_key();
  } else {
    os_DisableCursor();
    memset(lcd_Ram, 0, LCD_SIZE);
    compare();
    armaccel_cleanup();
  }
  os_ClrHome();
  os_DrawStatusBar();
  return 0;
}
