#include "images.h"
#include "../../fw/build/firmware.h"
#include "disk.h"
#include <string.h>
#include <tice.h>

#define ARCHIVE_START ((const uint8_t *)0x0C0000)
#define ARCHIVE_END ((const uint8_t *)0x400000)
#define UF2_MAGIC_START 0x0A324655
#define UF2_MAGIC_SECOND 0x9E5D5157
#define RECORD_HEADER 32u
#define RECORD (RECORD_HEADER + BLOCK)
#define FEWEST_BLOCKS 256
#define RAM_PAGE 0x2000

static const uint8_t *python_records;
static uint16_t python_blocks;

static uint32_t le32(const uint8_t *at)
{
  uint32_t value;

  memcpy(&value, at, sizeof value);
  return value;
}

static bool valid_record(const uint8_t *at, uint16_t number, uint16_t count)
{
  return le32(at) == UF2_MAGIC_START && le32(at + 4) == UF2_MAGIC_SECOND && !le32(at + 8) &&
         le32(at + 12) == APP_START + (uint32_t)number * BLOCK && le32(at + 16) == BLOCK && le32(at + 20) == number &&
         le32(at + 24) == count;
}

static uint16_t count_records(const uint8_t *at)
{
  uint32_t count;

  if ((size_t)(ARCHIVE_END - at) < RECORD) return 0;
  count = le32(at + 24);
  if (count < FEWEST_BLOCKS || count > (APP_END - APP_START) / BLOCK ||
      (size_t)(ARCHIVE_END - at) < (size_t)count * RECORD)
    return 0;
  for (uint16_t i = 0; i < count; i++)
    if (!valid_record(at + (size_t)i * RECORD, i, count)) return 0;
  return count;
}

static bool starts_like_firmware(const uint8_t *code)
{
  uint32_t stack = le32(code), reset = le32(code + 4);

  return stack >> 16 == RAM_PAGE && reset > APP_START && reset < APP_END;
}

static bool find_python(void)
{
  for (const uint8_t *at = ARCHIVE_START; !python_records && (at = memchr(at, 'U', ARCHIVE_END - at)); at++) {
    uint16_t count = count_records(at);

    if (!count || !starts_like_firmware(at + RECORD_HEADER)) continue;
    python_records = at;
    python_blocks = count;
  }
  return python_records;
}

static const uint8_t *python_block(uint16_t number, unsigned *size)
{
  *size = BLOCK;
  return python_records + (size_t)number * RECORD + RECORD_HEADER;
}

static const uint8_t *armaccel_block(uint16_t number, unsigned *size)
{
  unsigned left = sizeof firmware - number * BLOCK;

  *size = left < BLOCK ? left : BLOCK;
  return firmware + number * BLOCK;
}

bool python_image(image_t *image)
{
  if (!find_python()) return false;
  *image = (image_t){python_block, python_blocks};
  return true;
}

void armaccel_image(image_t *image)
{ *image = (image_t){armaccel_block, (sizeof firmware + BLOCK - 1) / BLOCK}; }

bool armaccel_matches(const uint8_t *data, unsigned offset, unsigned size)
{ return !memcmp(firmware + offset, data, size); }

unsigned armaccel_size(void)
{ return sizeof firmware; }
