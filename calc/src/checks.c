#include "checks.h"
#include "../../fw/build/mandelbrot.h"
#include "../../kernels/mandelbrot.c"
#include "chip.h"
#include "report.h"
#include <armaccel.h>
#include <string.h>
#include <time.h>

#define ECHO_ROUNDS 32
#define CRASH_SECONDS 20
#define SAMPLES 16
#define PARAMETERS_AT ((sizeof mandelbrot + 3) & ~3u)
#define MILLISECONDS(ticks) ((unsigned)((unsigned long)(ticks) * 1000 / CLOCKS_PER_SEC))

static uint8_t sent[ARMACCEL_MAX_DATA], received[ARMACCEL_MAX_DATA];

static const char *word(bool ok)
{ return ok ? "OK" : "FAILED"; }

static bool check_echo(void)
{
  clock_t start = clock();
  bool ok = true;

  for (uint8_t round = 0; ok && round < ECHO_ROUNDS; round++) {
    for (unsigned i = 0; i < sizeof sent; i++) sent[i] = (uint8_t)(i * 7 + round + (i >> 8));
    memset(received, 0, sizeof received);
    ok = armaccel_op(ARMACCEL_OP_ECHO, false, sent, sizeof sent) &&
         armaccel_op(ARMACCEL_OP_ECHO, true, received, sizeof received) && !memcmp(sent, received, sizeof sent);
  }
  say("Transfer 32 KB: %s, %u ms", word(ok), MILLISECONDS(clock() - start));
  return ok;
}

static bool check_kernel(void)
{
  static mandel_t here, there;
  clock_t start = clock();
  uint32_t total = 0, expected;
  unsigned ez80;
  bool ok;

  here = there = (mandel_t){.x = -8192, .y = 400, .step = 77, .width = MANDEL_WIDTH};
  expected = kernel(&here);
  ez80 = MILLISECONDS(clock() - start);
  ok = armaccel_write(0, mandelbrot, sizeof mandelbrot) && armaccel_write(PARAMETERS_AT, &there, sizeof there) &&
       armaccel_run(0, PARAMETERS_AT) && armaccel_run_wait(&total) == ARMACCEL_JOB_OK &&
       armaccel_read(PARAMETERS_AT, &there, sizeof there) && total == expected && !memcmp(&here, &there, sizeof here);
  say("Kernel: %s, eZ80 %u ms, ARM %u ms", word(ok), ez80, (unsigned)(chip_job_us() / 1000));
  return ok;
}

static bool check_sensor(void)
{
  uint16_t samples[SAMPLES] = {0};
  clock_t start = clock();
  uint8_t status = ARMACCEL_JOB_LOST;

  if (armaccel_adc(ARMACCEL_ADC_IO, 4, SAMPLES)) do
      status = armaccel_adc_result(samples, SAMPLES);
    while (!status && clock() - start < CLOCKS_PER_SEC);
  say("Sensor: %s", word(status == ARMACCEL_JOB_OK && samples[0]));
  return status == ARMACCEL_JOB_OK && samples[0];
}

static bool check_recovery(void)
{
  static const uint8_t crash[] = {0x00, 0xDE, 0x00, 0xDE};
  clock_t start = clock();
  uint8_t status = 0;
  bool ok = armaccel_write(0, crash, sizeof crash) && armaccel_run(0, 0);

  while (ok && !status && clock() - start < CRASH_SECONDS * CLOCKS_PER_SEC)
    if (armaccel_sync() == ARMACCEL_SYNC_APP) status = armaccel_run_result(NULL);
  ok = ok && status == ARMACCEL_JOB_LOST && chip_identify() == CHIP_ARMACCEL;
  say("Crash recovery: %s", word(ok));
  return ok;
}

bool check_chip(void)
{
  bool ok = check_echo();

  ok = check_crypto() && ok;
  ok = check_kernel() && ok;
  ok = check_sensor() && ok;
  return check_recovery() && ok;
}
