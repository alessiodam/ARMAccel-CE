#include <armaccel.h>
#include <fileioc.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/timers.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <time.h>

#define COLUMNS 26
#define ROUNDS 10
#define WATCHES 3
#define OFF_MS 500
#define WATCH_MS 5000
#define WATCH_STEP_MS 100
#define RESULTS "ARMTIMES"

typedef struct {
  unsigned low, high, good;
  uint32_t sum;
  uint8_t problem;
} times_t;

static char report[1024];
static size_t used;
static uint8_t row;

static void line(const char *format, ...)
{
  char s[COLUMNS + 1];
  va_list arguments;

  va_start(arguments, format);
  vsnprintf(s, sizeof s, format, arguments);
  va_end(arguments);
  os_SetCursorPos(row++, 0);
  os_PutStrLine(s);
  if (used + strlen(s) + 1 < sizeof report) used += sprintf(report + used, "%s\n", s);
}

static unsigned since(clock_t began)
{ return (unsigned)((uint32_t)(clock() - began) * 1000 / CLOCKS_PER_SEC); }

static void turn_off(void)
{
  armaccel_close();
  delay(OFF_MS);
}

static bool make_cold(void)
{
  for (uint8_t tries = 0; tries < 3; tries++) {
    uint8_t mode = armaccel_open_any();

    turn_off();
    if (mode == ARMACCEL_SYNC_APP) return true;
  }
  return false;
}

static void watch(uint8_t number)
{
  clock_t began;
  uint8_t mode;
  unsigned ms;

  if (!make_cold()) {
    line("Boot %u: cannot prepare", number);
    return;
  }
  began = clock();
  mode = armaccel_open_any();
  ms = since(began);
  if (mode == ARMACCEL_SYNC_BOOT) {
    while (mode != ARMACCEL_SYNC_APP && since(began) < WATCH_MS) {
      delay(WATCH_STEP_MS);
      mode = armaccel_sync();
    }
    if (mode == ARMACCEL_SYNC_APP) line("Boot %u: app after %u ms", number, since(began));
    else line("Boot %u: stays", number);
  } else line(mode ? "Boot %u: app in %u ms" : "Boot %u: silent %u ms", number, ms);
  turn_off();
}

static bool measure(bool cold, times_t *times)
{
  memset(times, 0, sizeof *times);
  times->low = (unsigned)-1;
  for (uint8_t i = 0; i < ROUNDS; i++) {
    clock_t began;
    uint8_t result;
    unsigned ms;

    if (os_GetCSC() == sk_Clear) return false;
    if (cold && !make_cold()) {
      times->problem = ARMACCEL_NO_ANSWER;
      continue;
    }
    began = clock();
    result = armaccel_init();
    ms = since(began);
    if (result == ARMACCEL_OK) {
      times->good++;
      times->sum += ms;
      if (ms < times->low) times->low = ms;
      if (ms > times->high) times->high = ms;
      armaccel_cleanup();
    } else times->problem = result;
    delay(OFF_MS);
  }
  return true;
}

static void show(const char *name, const times_t *times)
{
  line("%s %u/%u OK, error %u", name, times->good, ROUNDS, times->problem);
  if (times->good) line(" %u avg %u-%u ms", (unsigned)(times->sum / times->good), times->low, times->high);
}

static bool save(void)
{
  uint8_t file = ti_Open(RESULTS, "w");
  bool ok = file && ti_Write(report, used, 1, file) == 1 && ti_SetArchiveStatus(true, file);

  if (file) ti_Close(file);
  return ok;
}

int main(void)
{
  clock_t began = clock();
  bool supported = armaccel_supported();
  unsigned search = since(began), start;
  uint8_t result;
  times_t times;
  bool finished = false;

  began = clock();
  result = armaccel_init();
  start = since(began);
  os_ClrHome();
  line("Find OS routines %u ms", search);
  line("First init %u ms, %u", start, result);
  if (result == ARMACCEL_OK) {
    armaccel_cleanup();
    delay(OFF_MS);
  }
  if (supported && result == ARMACCEL_OK) {
    for (uint8_t i = 1; i <= WATCHES; i++) watch(i);
    finished = measure(true, &times);
    if (finished) {
      show("Cold", &times);
      finished = measure(false, &times);
    }
    if (finished) show("Warm", &times);
  } else line("%s", armaccel_strerror(result));
  os_SetCursorPos(row, 0);
  os_PutStrLine(save() ? (finished ? "Done. Saved ARMTIMES" : "Stopped. Saved ARMTIMES") : "Cannot save ARMTIMES");
  while (!os_GetCSC()) {}
  os_ClrHome();
  return 0;
}
