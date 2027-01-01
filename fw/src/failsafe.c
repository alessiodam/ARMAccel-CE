#include "chip.h"

#define BOOT_WORD (*(volatile uint32_t *)0x20007FFC)
#define BOOT_MAGIC 0xF01669EFu
#define WATCHDOG_CLOCK 2
#define WATCHDOG_CLOCK_DIVIDER 4
#define SILENT_SPINS 40000000
#define WATCHDOG_IDLE_SPINS 100000

static bool confirmed, watching;
static uint32_t idle_spins_left;

static void watchdog_sync(void)
{
  while (WDT->STATUS.bit.SYNCBUSY) {}
}

static void watchdog_start(void)
{
  watchdog_sync();
  WDT->CTRL.reg = WDT_CTRL_ENABLE;
  watching = true;
}

void watchdog(bool on)
{
  idle_spins_left = on ? 0 : WATCHDOG_IDLE_SPINS;
  if (!on) return;
  if (!watching) watchdog_start();
  else if (!WDT->STATUS.bit.SYNCBUSY) WDT->CLEAR.reg = WDT_CLEAR_CLEAR_KEY;
}

static void watchdog_stop_when_idle(void)
{
  if (!idle_spins_left || --idle_spins_left) return;
  watchdog_sync();
  WDT->CTRL.reg = 0;
  watching = false;
}

void failsafe_arm(void)
{
  BOOT_WORD = BOOT_MAGIC;
  GCLK->GENDIV.reg = GCLK_GENDIV_ID(WATCHDOG_CLOCK) | GCLK_GENDIV_DIV(WATCHDOG_CLOCK_DIVIDER);
  while (GCLK->STATUS.bit.SYNCBUSY) {}
  GCLK->GENCTRL.reg =
      GCLK_GENCTRL_ID(WATCHDOG_CLOCK) | GCLK_GENCTRL_SRC_OSCULP32K | GCLK_GENCTRL_GENEN | GCLK_GENCTRL_DIVSEL;
  while (GCLK->STATUS.bit.SYNCBUSY) {}
  GCLK->CLKCTRL.reg = GCLK_CLKCTRL_ID_WDT | GCLK_CLKCTRL_GEN_GCLK2 | GCLK_CLKCTRL_CLKEN;
  WDT->CONFIG.reg = WDT_CONFIG_PER_16K;
  watchdog(true);
}

void failsafe_disarm(void)
{
  if (confirmed) return;
  confirmed = true;
  BOOT_WORD = 0;
  watchdog(false);
}

void failsafe_poll(void)
{
  static uint32_t spins;

  watchdog_stop_when_idle();
  if (!confirmed && ++spins > SILENT_SPINS) enter_bootloader();
}

void enter_bootloader(void)
{
  BOOT_WORD = BOOT_MAGIC;
  __DSB();
  NVIC_SystemReset();
}
