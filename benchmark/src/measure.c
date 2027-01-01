#include "measure.h"
#include <lwip.h>
#include <lwip/cryptography/random.h>
#include <string.h>
#include <time.h>

#define MICROSECONDS 1000000
#define LEAST_TICKS (CLOCKS_PER_SEC / 4)
#define RANDOM_WAIT_MS 60000
#define FNV_START 2166136261u
#define FNV_PRIME 16777619u

static uint32_t fingerprint(uint16_t size)
{
  uint32_t hash = FNV_START;

  for (uint16_t i = 0; i < size; i++) hash = (hash ^ output[i]) * FNV_PRIME;
  return hash;
}

static bool time_one(const case_t *test, uint32_t *us)
{
  clock_t start = clock(), ticks;
  uint16_t runs = 0;
  bool ok = true;

  do {
    ok = test->run(test->option) && ok;
    runs++;
    ticks = clock() - start;
  } while (ticks < LEAST_TICKS);
  *us = (uint32_t)((uint64_t)ticks * MICROSECONDS / CLOCKS_PER_SEC / runs);
  return ok;
}

bool prepare_random(void)
{ return lwip_tls_rng_wait_for_ready(TLS_RNG_STRENGTH_192, RANDOM_WAIT_MS); }

void measure(const case_t *test, bool has_arm, result_t *result)
{
  uint32_t expected;

  result->test = test;
  lwip_use_armaccel(false);
  memset(output, 0, sizeof output);
  result->ok = time_one(test, &result->us[EZ80]);
  expected = fingerprint(test->output_size);
  if (has_arm) {
    memset(output, 0, sizeof output);
    result->ok = lwip_use_armaccel(true) && time_one(test, &result->us[ARM]) && result->ok &&
                 fingerprint(test->output_size) == expected;
  }
  result->done = true;
}
