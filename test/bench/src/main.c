#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <tice.h>
#include <fileioc.h>
#include <graphx.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <armaccel.h>
#include "../../../fw/build/bench.h"
#include "../../../kernels/bench.c"

#define CODE_END ((sizeof bench + 3) & ~3u)
#define HEADER 8
#define MIN_TICKS (CLOCKS_PER_SEC / 4)

enum { WHITE = 255, BLACK = 0, GREY = 0xB5, RED = 0xC0, GREEN = 0x04, BLUE = 0x19 };

static const struct {
  const char *name;
  uint8_t test;
  uint16_t count, in, out;
} jobs[] = {
    {"Add 16 bytes", BENCH_SUM, 16, 16, 0},     {"Add 2 KB", BENCH_SUM, 2048, 2048, 0},
    {"CRC-32 2 KB", BENCH_CRC, 2048, 2048, 0},  {"SHA-256 2 KB", BENCH_SHA, 2048, 2048, 0},
    {"Sort 512", BENCH_SORT, 1024, 1024, 1024}, {"Primes <3000", BENCH_PRIMES, 3000, 0, 0},
    {"32-bit mul", BENCH_MUL32, 5000, 0, 0},    {"64-bit mul", BENCH_MUL64, 1000, 0, 0},
    {"Float maths", BENCH_FLOAT, 1000, 0, 0},   {"Mandelbrot", BENCH_MANDEL, 160, 0, 0},
};
#define JOBS (sizeof jobs / sizeof *jobs)

static bench_t input, work;
static uint8_t sorted[BENCH_MAX];
static char report[900];

static uint32_t to_us(clock_t ticks, uint16_t runs)
{ return (uint32_t)((uint64_t)ticks * 1000000 / CLOCKS_PER_SEC / runs); }

static void format(char *to, uint32_t us)
{
  if (us < 100000) sprintf(to, "%3lu.%02lu", (unsigned long)(us / 1000), (unsigned long)(us % 1000 / 10));
  else sprintf(to, "%6lu", (unsigned long)(us / 1000));
}

static void print(const char *text, int x, uint8_t y, uint8_t color)
{
  gfx_SetTextFGColor(color);
  gfx_PrintStringXY(text, x, y);
}

static bool arm_run(uint16_t in, uint16_t out, uint32_t *value)
{
  clock_t start = clock();
  uint8_t status;

  if (!armaccel_write(CODE_END, &input, HEADER + in)) return false;
  while (!armaccel_run(0, CODE_END))
    if (clock() - start > 2 * CLOCKS_PER_SEC) return false;
  while (!(status = armaccel_run_result(value)))
    if (clock() - start > 10 * CLOCKS_PER_SEC) return false;
  return status == ARMACCEL_JOB_OK && (!out || armaccel_read(CODE_END + HEADER, work.data, out));
}

static uint32_t chip_us(void)
{
  uint8_t info[ARMACCEL_INFO_SIZE];
  uint32_t cycles = 0;

  if (armaccel_op(ARMACCEL_OP_INFO, true, info, sizeof info)) memcpy(&cycles, info + 4, 4);
  return cycles / 48;
}

static bool race(uint8_t i, uint8_t y)
{
  const uint16_t in = jobs[i].in, out = jobs[i].out;
  uint32_t here = 0, there = 0, ez80, arm, chip;
  char a[12], b[12], c[12], ratio[12];
  clock_t start, ticks;
  uint16_t runs;
  bool ok;

  print(jobs[i].name, 4, y, BLACK);
  input.test = jobs[i].test;
  input.count = jobs[i].count;

  runs = 0;
  start = clock();
  do {
    memcpy(&work, &input, HEADER + in);
    here = bench_ez80(&work);
    runs++;
  } while ((ticks = clock() - start) < MIN_TICKS);
  ez80 = to_us(ticks, runs);
  memcpy(sorted, work.data, out);
  format(a, ez80);
  print(a, 112, y, BLACK);

  runs = 0;
  start = clock();
  do {
    ok = arm_run(in, out, &there);
    runs++;
  } while ((ticks = clock() - start) < MIN_TICKS && ok);
  arm = to_us(ticks, runs);

  ok = ok && (here > there ? here - there : there - here) <= (jobs[i].test == BENCH_FLOAT ? there / 10000 : 0) &&
       !memcmp(sorted, work.data, out);
  chip = chip_us();
  format(b, arm);
  format(c, chip);
  if (!ok) strcpy(ratio, "WRONG");
  else {
    uint32_t slow = arm > ez80 ? arm : ez80, fast = arm > ez80 ? ez80 : arm;
    uint32_t tenths = slow * 10 / (fast ? fast : 1);

    if (tenths < 100)
      snprintf(ratio, sizeof ratio, "%lu.%lux", (unsigned long)(tenths / 10), (unsigned long)(tenths % 10));
    else snprintf(ratio, sizeof ratio, "%lux", (unsigned long)(tenths / 10));
  }
  print(b, 168, y, BLACK);
  print(c, 224, y, GREY);
  print(ratio, 276, y, !ok ? RED : arm < ez80 ? GREEN : BLUE);
  sprintf(report + strlen(report), "%-13s eZ80 %s ARM %s chip %s %s %s\n", jobs[i].name, a, b, c,
          !ok          ? "-"
          : arm < ez80 ? "ARM"
                       : "eZ80",
          ratio);
  return ok && arm < ez80;
}

int main(void)
{
  uint8_t result, wins = 0, y = 34;
  uint32_t nothing;
  char text[41];

  os_DisableCursor();
  gfx_Begin();
  gfx_SetTextTransparentColor(1);
  gfx_SetTextBGColor(1);
  gfx_FillScreen(WHITE);
  print("eZ80 against ARM, in ms", 4, 4, BLACK);
  print("Starting chip...", 4, 20, GREY);
  result = armaccel_init();
  gfx_SetColor(WHITE);
  gfx_FillRectangle(0, 16, 320, 16);
  if (result != ARMACCEL_OK || !armaccel_write(0, bench, sizeof bench))
    print(result ? armaccel_strerror(result) : "Could not send the code", 4, 20, RED);
  else {
    for (uint16_t i = 0; i < BENCH_MAX; i++) input.data[i] = (uint16_t)(i * 40503u) >> 7;
    print("Job", 4, 20, GREY);
    print("eZ80", 128, 20, GREY);
    print("ARM", 192, 20, GREY);
    print("chip", 240, 20, GREY);
    print("win", 276, 20, GREY);
    for (uint8_t i = 0; i < JOBS; i++, y += 15) wins += race(i, y);

    input.test = BENCH_EMPTY;
    clock_t start = clock();
    for (uint8_t i = 0; i < 20; i++) arm_run(0, 0, &nothing);
    sprintf(text, "Empty ARM job: %lu us", (unsigned long)to_us(clock() - start, 20));
    print(text, 4, y + 6, BLACK);
    sprintf(report + strlen(report), "%s\n", text);
    sprintf(text, "ARM wins %u of %u", wins, (unsigned)JOBS);
    print(text, 4, y + 20, GREEN);
    print("ARM = chip + sending data. Green: ARM", 4, y + 34, GREY);

    armaccel_cleanup();
  }
  ti_var_t file = ti_Open("ARMBENCH", "w");
  if (file) {
    if (!*report) sprintf(report, "Error %u\n", result);
    ti_Write(report, strlen(report), 1, file);
    ti_SetArchiveStatus(true, file);
    ti_Close(file);
  }
  print("Press a key", 228, 228, GREY);
  while (!os_GetCSC()) {}
  gfx_End();
  return 0;
}
