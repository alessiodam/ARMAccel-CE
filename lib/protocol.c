#include "armaccel.h"
#include "chip.h"
#include <string.h>

#define SYNC 0xA5
#define SYNC_TRIES 40
#define READY_TRIES 10000
#define REQUEST_SIZE 31
#define REQUEST_TAG 4
#define REQUEST_LENGTH 8
#define REQUEST_DIRECTION 12
#define REQUEST_TO_EZ80 0x80
#define REQUEST_COMMAND_SIZE 14
#define REQUEST_COMMAND 15
#define COMMAND_SIZE 10
#define STATUS_SIZE 13
#define STATUS_FAILED 12
#define BOOTLOADER_PREPARE_MS 10

bool chip_powered;

uint8_t armaccel_sync(void)
{
  uint8_t last = 0xFF;

  if (!chip_powered) return 0;
  spi_exchange(SYNC);
  for (uint8_t i = 0; i < SYNC_TRIES; i++) {
    uint8_t byte = spi_exchange(SYNC);
    if (!last && (byte == ARMACCEL_SYNC_APP || byte == ARMACCEL_SYNC_BOOT)) {
      spi_for_bootloader = byte == ARMACCEL_SYNC_BOOT;
      return byte;
    }
    last = byte;
  }
  return 0;
}

bool chip_wait_ready(uint8_t reply)
{
  uint8_t last = reply;

  for (uint16_t i = 0; i < READY_TRIES; i++) {
    uint8_t byte = spi_exchange(0);
    if (byte && (!last || (byte == reply && last != reply))) return true;
    last = byte;
  }
  return false;
}

bool armaccel_command(const uint8_t cdb[COMMAND_SIZE], bool in, void *data, size_t size)
{
  static uint8_t tag;
  uint8_t request[REQUEST_SIZE] = "USBC";
  uint8_t status[STATUS_SIZE];
  uint8_t reply = cdb[0] + 1;

  if (size > ARMACCEL_MAX_DATA || !armaccel_sync()) return false;
  request[REQUEST_TAG] = ++tag;
  request[REQUEST_LENGTH] = (uint8_t)size;
  request[REQUEST_LENGTH + 1] = (uint8_t)(size >> 8);
  request[REQUEST_DIRECTION] = in ? REQUEST_TO_EZ80 : 0;
  request[REQUEST_COMMAND_SIZE] = COMMAND_SIZE;
  memcpy(request + REQUEST_COMMAND, cdb, COMMAND_SIZE);
  spi_frame(request, NULL, sizeof request);
  if (size) {
    if (!chip_wait_ready(reply)) return false;
    if (in && spi_for_bootloader) chip_wait_ms(BOOTLOADER_PREPARE_MS);
    spi_frame(in ? NULL : data, in ? data : NULL, size);
  }
  if (!chip_wait_ready(reply)) return false;
  spi_frame(NULL, status, sizeof status);
  return !memcmp(status, "USBS", REQUEST_TAG) && status[REQUEST_TAG] == tag && !status[STATUS_FAILED];
}

bool armaccel_op(uint8_t op, bool in, void *data, size_t size)
{
  uint8_t cdb[COMMAND_SIZE] = {op};

  return armaccel_command(cdb, in, data, size);
}
