#include <armaccel.h>
#include <fileioc.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <time.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define SAMPLES 255
#define SUM_OF_16 4
#define FULL_SCALE 65536ul
#define CONFIDENCE 2.576f
#define HEX_COLUMNS 26
#define NUMBER_ROW 7
#define NUMBER_SIZE 24
#define BATCH 250
#define BATCHES 200
#define RESTART_BATCHES 4
#define FILES 20

typedef struct {
  const char *name;
  uint8_t input;
  uint16_t full_scale_mv;
} sensor_t;

typedef struct {
  uint16_t last, low, high;
  uint8_t distinct, changed_percent;
  float bits;
} noise_t;

static const sensor_t sensors[] = {
    {"IO", ARMACCEL_ADC_IO, 4000}, {"CORE", ARMACCEL_ADC_CORE, 4000}, {"TEMP", ARMACCEL_ADC_TEMP, 1000}};
static uint16_t samples[SAMPLES];

static void text(uint8_t row, const char *s)
{
  char line[HEX_COLUMNS + 1];

  snprintf(line, sizeof line, "%-25s", s);
  os_SetCursorPos(row, 0);
  os_PutStrLine(line);
}

static bool measure(uint8_t input, uint8_t count)
{
  clock_t began = clock();
  uint8_t status;

  if (!armaccel_adc(input, SUM_OF_16, count)) return false;
  do status = armaccel_adc_result(samples, count);
  while (!status && clock() - began < 2 * CLOCKS_PER_SEC);
  return status == ARMACCEL_JOB_OK;
}

static float random_bits(unsigned best_guess, unsigned count)
{
  float p = (float)best_guess / count;

  p += CONFIDENCE * sqrtf(p * (1 - p) / (count - 1));
  return p >= 1 ? 0 : -log2f(p);
}

static noise_t analyse(void)
{
  static uint8_t seen[256];
  noise_t noise = {samples[SAMPLES - 1], UINT16_MAX, 0, 0, 0, 0};
  unsigned common = 0, repeats = 0, steady = 0;

  memset(seen, 0, sizeof seen);
  for (unsigned i = 0; i < SAMPLES; i++) {
    uint16_t value = samples[i];
    uint8_t times = ++seen[value & 0xFF];

    if (value < noise.low) noise.low = value;
    if (value > noise.high) noise.high = value;
    if (times == 1 && noise.distinct < UINT8_MAX) noise.distinct++;
    if (times > common) common = times;
    if (i && value == samples[i - 1]) repeats++;
    if (i > 1 && (uint16_t)(value - samples[i - 1]) == (uint16_t)(samples[i - 1] - samples[i - 2])) steady++;
  }
  noise.changed_percent = (SAMPLES - 1 - repeats) * 100 / (SAMPLES - 1);
  noise.bits =
      fminf(random_bits(common, SAMPLES), fminf(random_bits(repeats, SAMPLES - 1), random_bits(steady, SAMPLES - 2)));
  return noise;
}

static void show(uint8_t i, const noise_t *noise)
{
  char s[40];
  unsigned mv = (uint32_t)noise->last * sensors[i].full_scale_mv / FULL_SCALE;
  unsigned hundredths = (unsigned)(noise->bits * 100);

  sprintf(s, "%-4s %4umV  %u.%02u bits", sensors[i].name, mv, hundredths / 100, hundredths % 100);
  text(1 + i * 2, s);
  sprintf(s, " %u-%u %uv %u%%", noise->low, noise->high, noise->distinct, noise->changed_percent);
  text(2 + i * 2, s);
}

static bool refresh(void)
{
  for (uint8_t i = 0; i < COUNT(sensors); i++) {
    noise_t noise;

    if (!measure(sensors[i].input, SAMPLES)) return false;
    noise = analyse();
    show(i, &noise);
  }
  return true;
}

static void show_number(void)
{
  uint8_t number[NUMBER_SIZE] = {0};
  char line[40];
  clock_t began = clock();
  bool ok = armaccel_random(number, sizeof number);
  unsigned ms = (unsigned)((clock() - began) * 1000 / CLOCKS_PER_SEC);

  sprintf(line, ok ? "Random in %u ms" : "No random number, %u ms", ms);
  text(NUMBER_ROW, line);
  for (uint8_t row = 0; row < 2; row++) {
    for (uint8_t i = 0; i < NUMBER_SIZE / 2; i++) sprintf(line + i * 2, "%02X", number[row * NUMBER_SIZE / 2 + i]);
    text(NUMBER_ROW + 1 + row, ok ? line : "");
  }
}

static bool is_used(const char *name)
{
  uint8_t file = ti_Open(name, "r");

  if (file) ti_Close(file);
  return file;
}

static bool record_file(const char *name, bool restarts)
{
  static uint8_t low[BATCH];
  uint8_t file = ti_Open(name, "w");
  bool ok = file;

  for (uint8_t batch = 0; ok && batch < BATCHES; batch++) {
    if (restarts && batch % RESTART_BATCHES == 0) {
      armaccel_cleanup();
      ok = armaccel_init() == ARMACCEL_OK;
    }
    ok = ok && os_GetCSC() != sk_Clear && measure(ARMACCEL_ADC_CORE, BATCH);
    for (uint8_t i = 0; i < BATCH; i++) low[i] = (uint8_t)samples[i];
    ok = ok && ti_Write(low, sizeof low, 1, file) == 1;
  }
  ok = ok && ti_SetArchiveStatus(true, file);
  if (file) ti_Close(file);
  if (!ok) ti_Delete(name);
  return ok;
}

static void record(bool restarts)
{
  char name[9], line[40];

  text(NUMBER_ROW + 1, "Hold CLEAR to stop");
  text(NUMBER_ROW + 2, "");
  for (uint8_t i = 0; i < FILES; i++) {
    snprintf(name, sizeof name, "%s%02u", restarts ? "NSTART" : "NLONG", i);
    sprintf(line, "%s of %u", name, FILES);
    text(NUMBER_ROW, line);
    if (!is_used(name) && !record_file(name, restarts)) {
      text(NUMBER_ROW + 1, "Stopped or no space");
      return;
    }
  }
  text(NUMBER_ROW + 1, "All saved");
}

int main(void)
{
  uint8_t key = 0, status = armaccel_init();

  os_ClrHome();
  if (status != ARMACCEL_OK) {
    text(0, armaccel_strerror(status));
    while (!os_GetCSC()) {}
    return 0;
  }
  text(0, "ENTER num 2ND/ALPHA save");
  while (key != sk_Clear) {
    if (!refresh()) text(NUMBER_ROW, "Chip stopped answering");
    key = os_GetCSC();
    if (key == sk_Enter) show_number();
    if (key == sk_2nd) record(false);
    if (key == sk_Alpha) record(true);
  }
  armaccel_cleanup();
  os_ClrHome();
  return 0;
}
