#ifndef CHIP_H
#define CHIP_H

#include <armaccel.h>

typedef enum { CHIP_UNSUPPORTED, CHIP_SILENT, CHIP_BOOTLOADER, CHIP_OTHER, CHIP_ARMACCEL, CHIP_UNKNOWN } chip_state_t;
typedef struct {
  chip_state_t state;
  char name[17];
  uint8_t protocol, boot_lock, version[ARMACCEL_RELEASE_SIZE];
} chip_info_t;

void chip_inspect(chip_info_t *info);
bool chip_running(const uint8_t *version);

#endif
