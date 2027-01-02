#include <string.h>
#include "chip.h"
#include "jobs.h"
#include "../crypto/crypto.h"

#define THUMB 1
#define FLASH_CONTROLLER_LOCK (1u << 2)
#define SYSTICK_MAX 0xFFFFFF
#define ADC_MAX_AVERAGE 10
#define ADC_INPUT_MASK 0x1F
#define ADC_MAX_SAMPLES ((ARMACCEL_MAX_DATA - ARMACCEL_RESULT_HEADER) / 2)

typedef uint32_t (*kernel_t)(void *argument);

static struct {
  void (*run)(void);
  unsigned entry, argument, size;
  uint8_t function;
} queued;

static uint8_t result[ARMACCEL_MAX_DATA] __attribute__((aligned(4)));
static struct {
  uint8_t header[ARMACCEL_RESULT_HEADER];
  crypto_output_t output;
} secret;
static unsigned uploaded;
static bool crypto_dirty; // the crypto area may hold inputs, working memory or results
static enum { NOT_BORROWED, BORROWED, LOST } borrowed;
static uint32_t cycles;
static volatile uint32_t cycle_wraps;

void SysTick_Handler(void)
{ cycle_wraps++; }

static void cycles_start(void)
{
  cycle_wraps = 0;
  SysTick->LOAD = SYSTICK_MAX;
  SysTick->VAL = 0;
  SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
  __enable_irq();
}

static void cycles_stop(void)
{
  SysTick->CTRL = 0;
  __disable_irq();
  cycles = cycle_wraps * (SYSTICK_MAX + 1) + SYSTICK_MAX - SysTick->VAL;
}

uint32_t job_cycles(void)
{ return cycles; }

static void run_kernel(void)
{
  kernel_t kernel = (kernel_t)(ARMACCEL_POOL + queued.entry + THUMB);
  uint32_t value;

  PAC1->WPSET.reg = FLASH_CONTROLLER_LOCK;
  value = kernel((uint8_t *)ARMACCEL_POOL + queued.argument);
  PAC1->WPCLR.reg = FLASH_CONTROLLER_LOCK;
  result[0] = ARMACCEL_JOB_OK;
  memcpy(result + ARMACCEL_RESULT_HEADER, &value, sizeof value);
}

static void run_adc(void)
{
  uint8_t average = queued.argument > ADC_MAX_AVERAGE ? ADC_MAX_AVERAGE : queued.argument;
  unsigned count = queued.size > ADC_MAX_SAMPLES ? ADC_MAX_SAMPLES : queued.size;

  result[0] = adc_sample(queued.entry & ADC_INPUT_MASK, average, count, (uint16_t *)(result + ARMACCEL_RESULT_HEADER));
}

static void run_crypto(void)
{
  uint8_t *area = (uint8_t *)ARMACCEL_CRYPTO_AREA;
  uint8_t status = crypto_run(queued.function, queued.size, &secret.output);

  if (status != ARMACCEL_JOB_OK) secret.output = (crypto_output_t){area, 0};
  wipe(area, secret.output.data);
  wipe(secret.output.data + secret.output.size, area + ARMACCEL_CRYPTO_AREA_SIZE);
  wipe_stack();
  secret.header[0] = status;
}

static void crypto_forget(void)
{
  wipe((uint8_t *)ARMACCEL_CRYPTO_AREA, (uint8_t *)ARMACCEL_CRYPTO_AREA + ARMACCEL_CRYPTO_AREA_SIZE);
  memset(&secret, 0, sizeof secret);
  uploaded = 0;
  crypto_dirty = false;
}

void pool_borrow(void)
{
  crypto_forget();
  borrowed = BORROWED;
}

bool pool_lost(void)
{ return borrowed == LOST; }

unsigned pool_size(void)
{ return borrowed == BORROWED ? ARMACCEL_POOL_BORROWED_SIZE : ARMACCEL_POOL_SIZE; }

void job_queue_kernel(unsigned entry, unsigned argument, uint8_t tag)
{
  if (crypto_dirty) crypto_forget();
  memset(result, 0, sizeof result);
  result[1] = tag;
  queued.entry = entry;
  queued.argument = argument;
  queued.run = run_kernel;
}

void job_queue_adc(const uint8_t *request, uint8_t tag)
{
  memset(result, 0, sizeof result);
  result[1] = tag;
  queued.entry = request[0];
  queued.argument = request[1];
  queued.size = request[2] | request[3] << 8;
  queued.run = run_adc;
}

void job_queue_crypto(uint8_t function, unsigned size, uint8_t tag)
{
  secret.header[0] = ARMACCEL_JOB_NONE;
  secret.header[1] = tag;
  uploaded = 0;
  queued.function = function;
  queued.size = size;
  queued.run = run_crypto;
}

void job_run_queued(void)
{
  void (*run)(void) = queued.run;

  if (!run) return;
  queued.run = NULL;
  watchdog(true);
  cycles_start();
  run();
  cycles_stop();
  if (run == run_crypto) cycles = 0;
  watchdog(false);
}

void job_read_result(uint8_t *to, unsigned length)
{ memcpy(to, result, length); }

bool crypto_load(unsigned offset, const uint8_t *from, unsigned length)
{
  if (!offset) {
    if (borrowed == BORROWED) borrowed = LOST;
    crypto_forget();
  }
  if (offset != uploaded || offset + length > ARMACCEL_CRYPTO_AREA_SIZE) return false;
  crypto_dirty = true;
  memcpy((uint8_t *)ARMACCEL_CRYPTO_AREA + offset, from, length);
  uploaded += length;
  return true;
}

void crypto_start_whole(void)
{
  if (borrowed == BORROWED) borrowed = LOST;
  memset(&secret, 0, sizeof secret);
  uploaded = 0;
  crypto_dirty = true;
}

bool crypto_end_whole(unsigned length, bool ok)
{
  uint8_t *area = (uint8_t *)ARMACCEL_CRYPTO_AREA;

  if (ok) wipe(area + length, area + ARMACCEL_CRYPTO_AREA_SIZE);
  else crypto_forget();
  return ok;
}

const crypto_output_t *crypto_result(const uint8_t **header)
{
  *header = secret.header;
  return &secret.output;
}

bool crypto_is_result(uint8_t tag)
{ return tag && secret.header[0] && secret.header[1] == tag; }

void crypto_read_result(uint8_t *to, unsigned offset, unsigned length)
{
  unsigned at = 0;

  for (; at < length && offset < ARMACCEL_RESULT_HEADER; at++, offset++) to[at] = secret.header[offset];
  offset -= ARMACCEL_RESULT_HEADER;
  if (offset >= secret.output.size) return;
  if (length - at > secret.output.size - offset) length = at + secret.output.size - offset;
  memcpy(to + at, secret.output.data + offset, length - at);
}

void crypto_forget_read(unsigned end)
{
  if (end >= ARMACCEL_RESULT_HEADER + secret.output.size) crypto_forget();
}

void jobs_forget(void)
{
  crypto_forget();
  wipe((uint8_t *)ARMACCEL_POOL, (uint8_t *)ARMACCEL_POOL + ARMACCEL_POOL_SIZE);
  memset(result, 0, sizeof result);
  borrowed = NOT_BORROWED;
  crypto_reclaim_pool();
}
