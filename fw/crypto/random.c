#include "crypto.h"
#include "sha3.h"
#include "../src/jobs.h"

#define LENGTH_SIZE 2
#define SAMPLES 1024
#define SUM_OF_16 4
#define LONGEST_REPEAT 30
#define WINDOW 512
#define MOST_IN_WINDOW 324
#define LAGS 16
#define MOST_PREDICTED 640
#define CORRELATION_LIMIT 4

static bool stuck(const uint16_t *samples)
{
  unsigned repeat = 1;

  for (unsigned i = 1; i < SAMPLES; i++) {
    repeat = samples[i] == samples[i - 1] ? repeat + 1 : 1;
    if (repeat > LONGEST_REPEAT) return true;
  }
  return false;
}

static bool lopsided(const uint16_t *samples)
{
  for (unsigned start = 0; start < SAMPLES; start += WINDOW) {
    unsigned same = 0;

    for (unsigned i = 0; i < WINDOW; i++) same += samples[start + i] == samples[start];
    if (same > MOST_IN_WINDOW) return true;
  }
  return false;
}

static bool periodic(const uint16_t *samples)
{
  for (unsigned lag = 1; lag <= LAGS; lag++) {
    unsigned same = 0;

    for (unsigned i = lag; i < SAMPLES; i++) same += samples[i] == samples[i - lag];
    if (same > MOST_PREDICTED) return true;
  }
  return false;
}

static bool steady(const uint16_t *samples)
{
  unsigned same = 0;

  for (unsigned i = 2; i < SAMPLES; i++)
    same += (uint16_t)(samples[i] - samples[i - 1]) == (uint16_t)(samples[i - 1] - samples[i - 2]);
  return same > MOST_PREDICTED;
}

static bool correlated(const uint16_t *samples)
{
  uint32_t sum = 0;
  int64_t square = 0, product = 0;
  int32_t mean, last = 0;

  for (unsigned i = 0; i < SAMPLES; i++) sum += samples[i];
  mean = sum / SAMPLES;
  for (unsigned i = 0; i < SAMPLES; i++) {
    int32_t distance = samples[i] - mean;

    square += (int64_t)distance * distance;
    product += (int64_t)distance * last;
    last = distance;
  }
  if (product < 0) product = -product;
  return product * CORRELATION_LIMIT >= square;
}

static bool healthy(const uint16_t *samples)
{ return !stuck(samples) && !lopsided(samples) && !periodic(samples) && !steady(samples) && !correlated(samples); }

uint8_t run_random(uint8_t *in, unsigned size, crypto_output_t *out)
{
  struct sha3_context shake;
  uint16_t *samples;
  unsigned length = in[0] | in[1] << 8;
  uint8_t status;

  if (size < LENGTH_SIZE || size > ARMACCEL_BULK_MAX || !length || length > ARMACCEL_BULK_MAX)
    return ARMACCEL_JOB_REJECTED;
  if (!(samples = workspace_acquire(SAMPLES * sizeof *samples))) return ARMACCEL_JOB_NO_ROOM;
  status = adc_sample(ARMACCEL_ADC_CORE, SUM_OF_16, SAMPLES, samples);
  if (status == ARMACCEL_JOB_OK && !healthy(samples)) status = ARMACCEL_JOB_REJECTED;
  if (status == ARMACCEL_JOB_OK) {
    shake256_init(&shake);
    shake256_update(&shake, (const uint8_t *)samples, SAMPLES * sizeof *samples);
    shake256_update(&shake, in + LENGTH_SIZE, size - LENGTH_SIZE);
    *out = (crypto_output_t){in, length};
    shake256_squeeze(&shake, in, length);
    sha3_clear(&shake);
  }
  workspace_release(samples, SAMPLES * sizeof *samples);
  return status;
}
