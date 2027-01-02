#include "armaccel.h"
#include "chip.h"
#include <string.h>

#define PORT_POWER (*(volatile uint8_t *)0xD000C2)
#define PORT_POWERED 4
#define RESCUE_TRIES 250
#define START_TRIES 300
#define STARTS 3
#define RESCUE_BOOT_REPLIES 20
#define START_BOOT_REPLIES 2
#define FIRST_POLL_MS 10
#define POLL_MS 100
#define START_POLL_MS 10
#define OFF_MS 500
#define START_OFF_MS 50
#define IDENTIFY_TRIES 5
#define IDENTIFY_MS 50
#define INQUIRY_SIZE 36
#define INQUIRY_VENDOR 8
#define VENDOR_SIZE 8

static uint8_t users;

void chip_wait_ms(uint16_t ms)
{
  void (*const wait_10ms)(void) = (void (*)(void))0x0003B4;

  for (; ms > 10; ms -= 10) wait_10ms();
  wait_10ms();
}

bool armaccel_supported(void)
{ return chip_locate() == ARMACCEL_OK; }

static uint8_t power_up(bool rescue, uint16_t off_ms)
{
  // Probe once early on normal startup, in addition to the regular polls.
  uint8_t delay = rescue ? POLL_MS : FIRST_POLL_MS;
  uint16_t tries = rescue ? RESCUE_TRIES : START_TRIES + 1;
  // A persistent bootloader response calls for a power cycle. Keep the
  // longer confirmation window for recovery and the full wait for silence.
  const uint8_t boot_replies = rescue ? RESCUE_BOOT_REPLIES : START_BOOT_REPLIES;

  if (!armaccel_supported()) return 0;
  if (PORT_POWER & PORT_POWERED) {
    chip_select();
    spi_to_chip();
    armaccel_close();
    chip_wait_ms(off_ms);
  }
  chip_powered = true;
  chip_fast = false;
  chip_power_on();
  chip_select();
  spi_to_chip();
  for (uint8_t boot = 0; tries--;) {
    uint8_t mode;

    chip_wait_ms(delay);
    delay = rescue ? POLL_MS : START_POLL_MS;
    mode = armaccel_sync();
    if (mode == ARMACCEL_SYNC_APP) return mode;
    boot = mode ? boot + 1 : 0;
    if (boot == boot_replies) return mode;
  }
  armaccel_close();
  return 0;
}

uint8_t armaccel_open_any(void)
{ return power_up(true, OFF_MS); }

static bool is_ours(void)
{
  uint8_t reply[INQUIRY_SIZE];

  if (!armaccel_op(ARMACCEL_OP_INQUIRY, true, reply, INQUIRY_SIZE) ||
      memcmp(reply + INQUIRY_VENDOR, ARMACCEL_VENDOR, VENDOR_SIZE) ||
      !armaccel_op(ARMACCEL_OP_INFO, true, reply, ARMACCEL_INFO_SIZE) || reply[0] != ARMACCEL_VERSION)
    return false;
  chip_fast = reply[ARMACCEL_INFO_FEATURES] & ARMACCEL_FEATURE_FAST;
  chip_gcm = reply[ARMACCEL_INFO_FEATURES] & ARMACCEL_FEATURE_GCM;
  return true;
}

uint8_t armaccel_init(void)
{
  uint8_t result = chip_locate();

  if (result) return result;
  if (users) {
    users++;
    return ARMACCEL_OK;
  }
  for (uint8_t starts = 0; starts < STARTS && (!starts || result == ARMACCEL_SYNC_BOOT); starts++)
    result = power_up(false, starts + 1 < STARTS ? START_OFF_MS : OFF_MS);
  if (!result) return ARMACCEL_NO_ANSWER;
  for (uint8_t tries = 0; result == ARMACCEL_SYNC_APP && tries < IDENTIFY_TRIES; tries++) {
    if (is_ours()) {
      users = 1;
      return ARMACCEL_OK;
    }
    chip_wait_ms(IDENTIFY_MS);
  }
  armaccel_close();
  return ARMACCEL_NO_FIRMWARE;
}

void armaccel_cleanup(void)
{
  if (users && !--users) armaccel_close();
}

void armaccel_close(void)
{
  chip_powered = chip_idle = chip_fast = false;
  chip_power_off();
  spi_to_lcd();
}

const char *armaccel_strerror(uint8_t result)
{
  switch (result) {
  case ARMACCEL_OK: return "Accelerator ready";
  case ARMACCEL_NO_COPROCESSOR: return "No accelerator available";
  case ARMACCEL_UNKNOWN_OS: return "OS version not supported";
  case ARMACCEL_NO_FIRMWARE: return "Run ARMACCEL to install";
  default: return "Coprocessor not answering";
  }
}

bool armaccel_enter_bootloader(void)
{
  static const uint8_t request[8] = {0xA1, 0xFF, 0x55, 0xAA};
  uint8_t mode = armaccel_sync();

  chip_idle = chip_fast = false;
  if (mode != ARMACCEL_SYNC_APP) return mode == ARMACCEL_SYNC_BOOT;
  spi_frame(request, NULL, sizeof request);
  chip_wait_ready(BOOT_REPLY);
  for (uint8_t i = 0; i < RESCUE_TRIES && mode != ARMACCEL_SYNC_BOOT; i++) {
    chip_wait_ms(POLL_MS);
    mode = armaccel_sync();
  }
  return mode == ARMACCEL_SYNC_BOOT;
}
