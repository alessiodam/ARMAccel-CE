#include <string.h>
#include "../../fw/crypto/crypto.h"
#include "../../fw/src/jobs.h"

#define OPEN 1
#define WRITE 5
#define READ 6
#define EXIT 0x18
#define EXIT_OK 0x20026
#define READ_BINARY 1
#define WRITE_BINARY 5
#define STACK_START (ARMACCEL_CRYPTO_AREA + ARMACCEL_CRYPTO_AREA_SIZE)
#define PAINT 0xA5A5A5A5u
#define SENSOR_LEVEL 19572
#define SYSTICK ((volatile uint32_t *)0xE000E010)
#define TICKS 0xFFFFFF

enum { NOISE, STUCK, SAWTOOTH, PERIODIC, LOPSIDED, SILENT, DRIFTING, ALTERNATING };

typedef struct {
  uint32_t function, size;
} request_t;

typedef struct {
  uint32_t status, size, stack, ticks;
} response_t;

static int semihost(int operation, const void *argument)
{
  register int r0 asm("r0") = operation;
  register const void *r1 asm("r1") = argument;

  asm volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
  return r0;
}

static int open_file(const char *name, uint32_t mode)
{
  uint32_t arguments[] = {(uint32_t)name, mode, strlen(name)};
  return semihost(OPEN, arguments);
}

static bool transfer(int operation, int file, void *data, uint32_t size)
{
  uint32_t arguments[] = {file, (uint32_t)data, size};
  return !size || !semihost(operation, arguments);
}

uint8_t adc_sample(uint8_t input, uint8_t average, unsigned count, uint16_t *out)
{
  uint8_t way = ((uint8_t *)ARMACCEL_CRYPTO_AREA)[2];
  uint32_t noise = 1;

  if (input != ARMACCEL_ADC_CORE || average != 4 || way == SILENT) return ARMACCEL_JOB_TIMEOUT;
  for (unsigned i = 0; i < count; i++) {
    noise = noise * 1664525 + 1013904223;
    out[i] = SENSOR_LEVEL + (noise >> 28);
    if (way == STUCK && i >= count / 2) out[i] = SENSOR_LEVEL;
    if (way == SAWTOOTH) out[i] = SENSOR_LEVEL + i * 37;
    if (way == PERIODIC && i >= 7) out[i] = out[i - 7];
    if (way == DRIFTING && i) out[i] = out[i - 1] + (noise >> 28);
    if (way == ALTERNATING) out[i] += i % 2 * 100;
    if (way == LOPSIDED && noise >> 30) out[i] = SENSOR_LEVEL;
  }
  return ARMACCEL_JOB_OK;
}

static uint32_t stack_used(void)
{
  uint32_t *at = (uint32_t *)STACK_START;

  while (*at == PAINT) at++;
  return ARMACCEL_POOL + ARMACCEL_POOL_SIZE + ARMACCEL_CRYPTO_AREA_SIZE + 0xFF8 - (uint32_t)at;
}

static void __attribute__((noinline)) serve(int requests, int responses)
{
  request_t request;
  response_t response;
  crypto_output_t out;

  while (transfer(READ, requests, &request, sizeof request)) {
    transfer(READ, requests, (void *)ARMACCEL_CRYPTO_AREA, request.size);
    for (uint32_t *at = (uint32_t *)STACK_START; at < (uint32_t *)__builtin_frame_address(0) - 32; at++) *at = PAINT;
    SYSTICK[2] = 0;
    response.status = crypto_run(request.function, request.size, &out);
    response.ticks = TICKS - SYSTICK[2];
    response.stack = stack_used();
    response.size = response.status == ARMACCEL_JOB_OK ? out.size : 0;
    transfer(WRITE, responses, &response, sizeof response);
    transfer(WRITE, responses, out.data, response.size);
  }
}

void reset(void)
{
  memset((void *)0x20000000, 0, 0x1000);
  SYSTICK[1] = TICKS;
  SYSTICK[0] = 5;
  serve(open_file("requests.bin", READ_BINARY), open_file("responses.bin", WRITE_BINARY));
  semihost(EXIT, (void *)EXIT_OK);
}

extern uint32_t _estack;
__attribute__((section(".vectors"), used)) static void *const vectors[] = {&_estack, reset};
