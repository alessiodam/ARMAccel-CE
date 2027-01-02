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
#define FAST_TRIES 250
#define FAST_COMMAND_TRIES 2

bool chip_powered, chip_idle, chip_fast;

uint8_t armaccel_sync(void)
{
  uint8_t last = 0xFF;

  chip_idle = false;
  if (!chip_powered) return 0;
  spi_exchange(SYNC);
  for (uint8_t i = 0; i < SYNC_TRIES; i++) {
    uint8_t byte = spi_exchange(SYNC);
    if (!last && (byte == ARMACCEL_SYNC_APP || byte == ARMACCEL_SYNC_BOOT)) {
      spi_for_bootloader = byte == ARMACCEL_SYNC_BOOT;
      chip_idle = !spi_for_bootloader;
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

bool fast_open(const uint8_t *cdb, bool in, size_t size)
{
  static uint8_t request[ARMACCEL_FAST_SIZE];
  uint8_t *at = request + 1;
  uint8_t check = ARMACCEL_FAST_MAGIC;

  if (!chip_idle && armaccel_sync() != ARMACCEL_SYNC_APP) return false;
  request[0] = check;
  check ^= *at++ = in ? *cdb | ARMACCEL_FAST_TO_EZ80 : *cdb;
  for (uint8_t left = ARMACCEL_FAST_ARGUMENTS; --left;) check ^= *at++ = *++cdb;
  check ^= *at++ = (uint8_t)size;
  check ^= *at++ = (uint8_t)(size >> 8);
  *at = check;
  chip_idle = false;
  spi_frame(request, NULL, sizeof request);
  return true;
}

fast_t fast_reply(uint8_t op)
{
  uint8_t last = op;

  for (uint8_t i = 0; i < FAST_TRIES; i++) {
    uint8_t byte = spi_exchange(0);
    if (!last && byte == ARMACCEL_FAST_FAILED) {
      chip_idle = true;
      return FAST_FAILED;
    }
    if (!last && byte == (uint8_t)(op + 1)) return FAST_OK;
    last = byte;
  }
  return FAST_SILENT;
}

bool fast_close(uint8_t op)
{
  if (fast_reply(op) != FAST_OK) return false;
  chip_idle = op != ARMACCEL_OP_RUN && op != ARMACCEL_OP_ADC && op != ARMACCEL_OP_CRYPTO;
  return true;
}

static bool fast_command(const uint8_t *cdb, bool in, uint8_t *data, size_t size)
{
  if (size > ARMACCEL_POOL_BORROWED_SIZE) return false;
  for (uint8_t tries = FAST_COMMAND_TRIES; tries--;) {
    uint8_t *at = data;
    size_t left = size;

    if (!fast_open(cdb, in, size)) return false;
    if (in && fast_reply(cdb[0]) != FAST_OK) continue;
    while (left) {
      size_t part = left < ARMACCEL_MAX_DATA ? left : ARMACCEL_MAX_DATA;

      spi_frame(in ? NULL : at, in ? at : NULL, part);
      at += part;
      left -= part;
    }
    if (fast_close(cdb[0])) return true;
  }
  return false;
}

bool armaccel_command(const uint8_t cdb[COMMAND_SIZE], bool in, void *data, size_t size)
{
  static uint8_t tag;
  uint8_t request[REQUEST_SIZE] = "USBC";
  uint8_t status[STATUS_SIZE];
  uint8_t reply = cdb[0] + 1;

  if (chip_fast && cdb[0] != ARMACCEL_OP_CRYPTO && cdb[0] != ARMACCEL_OP_SECRET)
    return fast_command(cdb, in, data, size);
  if (size > ARMACCEL_MAX_DATA || !armaccel_sync()) return false;
  chip_idle = false;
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
