#include "chip.h"
#include <string.h>
#include <sys/timers.h>

#define INQUIRY_SIZE 36
#define VENDOR_AT 8
#define VENDOR_SIZE 8
#define PRODUCT_AT 16
#define IDENTIFY_TRIES 3

static chip_state_t identify(chip_info_t *info)
{
  uint8_t reply[INQUIRY_SIZE];
  for (uint8_t tries = 0; tries < IDENTIFY_TRIES; tries++) {
    if (!armaccel_op(ARMACCEL_OP_INQUIRY, true, reply, sizeof reply)) continue;
    memcpy(info->name, reply + PRODUCT_AT, sizeof info->name - 1);
    if (memcmp(reply + VENDOR_AT, ARMACCEL_VENDOR, VENDOR_SIZE)) return CHIP_OTHER;
    if (!armaccel_op(ARMACCEL_OP_INFO, true, reply, ARMACCEL_INFO_SIZE + ARMACCEL_RELEASE_SIZE)) continue;
    info->protocol = reply[0];
    info->boot_lock = reply[2];
    memcpy(info->version, reply + ARMACCEL_INFO_SIZE, sizeof info->version);
    return CHIP_ARMACCEL;
  }
  return CHIP_UNKNOWN;
}

void chip_inspect(chip_info_t *info)
{
  memset(info, 0, sizeof *info);
  if (!armaccel_supported()) {
    info->state = CHIP_UNSUPPORTED;
    return;
  }
  uint8_t mode = armaccel_open_any();
  // A watchdog reset can leave the chip in its bootloader for one start.
  if (mode == ARMACCEL_SYNC_BOOT) {
    armaccel_close();
    delay(500);
    mode = armaccel_open_any();
  }
  if (!mode) {
    info->state = CHIP_SILENT;
    return;
  }
  info->state = mode == ARMACCEL_SYNC_BOOT ? CHIP_BOOTLOADER : identify(info);
  armaccel_close();
}

bool chip_running(const uint8_t *version)
{
  chip_info_t info = {0};
  return identify(&info) == CHIP_ARMACCEL && info.protocol == ARMACCEL_VERSION &&
         !memcmp(info.version, version, sizeof info.version);
}
