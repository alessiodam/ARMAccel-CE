#ifndef CHIP_H
#define CHIP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { CHIP_UNSUPPORTED, CHIP_SILENT, CHIP_BOOTLOADER, CHIP_PYTHON, CHIP_ARMACCEL } chip_state_t;

typedef struct {
  chip_state_t state;
  char name[17];
  uint8_t version, boot_lock;
  bool python_app;
} chip_info_t;

chip_state_t chip_open(void);
chip_state_t chip_identify(void);
void chip_describe(chip_state_t state, chip_info_t *info);
uint32_t chip_job_us(void);

#endif
