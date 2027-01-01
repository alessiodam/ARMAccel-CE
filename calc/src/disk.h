#ifndef DISK_H
#define DISK_H

#include <stdbool.h>
#include <stdint.h>

#define BLOCK 256u
#define SECTOR 512u
#define APP_START 0x2000ul
#define APP_END 0x40000ul

bool disk_is_known(void);
bool disk_write_block(uint16_t block, uint16_t number, uint16_t count, const uint8_t *data, unsigned size);

#endif
