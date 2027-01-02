#include "chip.h"
#include "commands.h"
#include "../../lib/armaccel_proto.h"

#define APP_START 0x2000
#define RAM_START 0x20000000
#define STACK_START (ARMACCEL_CRYPTO_AREA + ARMACCEL_CRYPTO_AREA_SIZE)
#define CORE_VECTORS 16

typedef void (*vector_t)(void);

extern uint32_t _estack, _sidata, _sdata, _edata;
void SysTick_Handler(void);

static void __attribute__((naked, noinline)) wipe_free_memory(uintptr_t from __attribute__((unused)))
{
  asm volatile(".syntax unified\n"
               "movs r1, #0\n"
               "movs r3, #0\n"
               "mov r2, sp\n"
               "1: stmia r0!, {r1, r3}\n"
               "cmp r0, r2\n"
               "blo 1b\n"
               "bx lr\n");
}

void wipe_stack(void)
{ wipe_free_memory(STACK_START); }

static void fault(void)
{ NVIC_SystemReset(); }

void Reset_Handler(void)
{
  __disable_irq();
  SCB->VTOR = APP_START;
  __DSB();
  failsafe_arm();
  wipe_free_memory(RAM_START);
  for (uint32_t *to = &_sdata, *from = &_sidata; to < &_edata;) *to++ = *from++;
  reset_cause = PM->RCAUSE.reg;
  clock_init();
  spi_init();
  serve();
}

__attribute__((section(".vectors"), used)) static const vector_t vectors[CORE_VECTORS + PERIPH_COUNT_IRQn] = {
    [0] = (vector_t)&_estack, [1] = Reset_Handler, [2] = fault, [3] = fault, [15] = SysTick_Handler,
};
