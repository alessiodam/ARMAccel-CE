#include "chip.h"
#include "images.h"
#include <armaccel.h>
#include <string.h>

#define INQUIRY_SIZE 36
#define VENDOR_AT 8
#define VENDOR_SIZE 8
#define PRODUCT_AT 16
#define PRODUCT_SIZE 16
#define CYCLES_AT 4
#define CYCLES_PER_US 48
#define IDENTIFY_TRIES 3

static uint8_t reply[INQUIRY_SIZE];

chip_state_t chip_identify(void)
{
  for (uint8_t tries = 0; tries < IDENTIFY_TRIES; tries++)
    if (armaccel_op(ARMACCEL_OP_INQUIRY, true, reply, INQUIRY_SIZE))
      return memcmp(reply + VENDOR_AT, ARMACCEL_VENDOR, VENDOR_SIZE) ? CHIP_PYTHON : CHIP_ARMACCEL;
  return CHIP_SILENT;
}

chip_state_t chip_open(void)
{
  uint8_t mode;

  if (!armaccel_supported()) return CHIP_UNSUPPORTED;
  mode = armaccel_open_any();
  if (!mode) return CHIP_SILENT;
  if (mode == ARMACCEL_SYNC_BOOT) return CHIP_BOOTLOADER;
  return chip_identify() == CHIP_ARMACCEL ? CHIP_ARMACCEL : CHIP_PYTHON;
}

void chip_describe(chip_state_t state, chip_info_t *info)
{
  image_t image;
  uint8_t details[ARMACCEL_INFO_SIZE];

  memset(info, 0, sizeof *info);
  info->state = state;
  info->python_app = python_image(&image);
  if (state < CHIP_BOOTLOADER) return;
  if (armaccel_op(ARMACCEL_OP_INQUIRY, true, reply, INQUIRY_SIZE)) memcpy(info->name, reply + PRODUCT_AT, PRODUCT_SIZE);
  if (state == CHIP_ARMACCEL && armaccel_op(ARMACCEL_OP_INFO, true, details, sizeof details)) {
    info->version = details[0];
    info->boot_lock = details[2];
  }
}

uint32_t chip_job_us(void)
{
  uint8_t details[ARMACCEL_INFO_SIZE];
  uint32_t cycles = 0;

  if (armaccel_op(ARMACCEL_OP_INFO, true, details, sizeof details)) memcpy(&cycles, details + CYCLES_AT, sizeof cycles);
  return cycles / CYCLES_PER_US;
}
