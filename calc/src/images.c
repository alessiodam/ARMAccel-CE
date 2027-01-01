#include "images.h"
#include "disk.h"
#include <appinst.h>
#include <armaccel_proto.h>
#include <stdlib.h>
#include <string.h>
#include <ti/vars.h>

#define HEADER 12
#define TRAILER 8

static uint32_t le32(const uint8_t *at)
{
  uint32_t value;
  memcpy(&value, at, sizeof value);
  return value;
}

static uint32_t checksum(const uint8_t *data, unsigned size)
{
  // CRC-32, four bits per lookup to keep the table small.
  static const uint32_t table[] = {0x00000000ul, 0x1db71064ul, 0x3b6e20c8ul, 0x26d930acul, 0x76dc4190ul, 0x6b6b51f4ul,
                                   0x4db26158ul, 0x5005713cul, 0xedb88320ul, 0xf00f9344ul, 0xd6d6a3e8ul, 0xcb61b38cul,
                                   0x9b64c2b0ul, 0x86d3d2d4ul, 0xa00ae278ul, 0xbdbdf21cul};
  uint32_t crc = 0xfffffffful;
  while (size--) {
    crc ^= *data++;
    crc = table[crc & 15] ^ (crc >> 4);
    crc = table[crc & 15] ^ (crc >> 4);
  }
  return ~crc;
}

const char *load_image(image_t *image)
{
  const var_t *file = os_GetAppVarData("ARMFW", NULL);
  if (!file) return "ARMFW missing";
  if (file->size <= HEADER || memcmp(file->data, "AFW1", 4)) return "Invalid ARMFW";
  uint32_t size = le32(file->data + 4);
  if (size < BLOCK || size > APP_END - APP_START) return "Invalid firmware size";

  // The program never creates or resizes OS variables while this buffer is live.
  void *buffer = malloc(size);
  if (!buffer && os_MemChk(&buffer) < size) return "Free more RAM for ARMFW";
  const uint8_t *code = buffer;
  if (appinst_unpack(file->data + HEADER, file->size - HEADER, buffer, size) != size ||
      checksum(code, size) != le32(file->data + 8))
    return "Damaged ARMFW";
  uint32_t stack = le32(code), reset = le32(code + 4);
  const uint8_t *trailer = code + size - TRAILER;
  if (stack < 0x20000000ul || stack > 0x20008000ul || (stack & 3) || !(reset & 1) || reset <= APP_START ||
      reset >= APP_START + size || memcmp(trailer, "ARMF", 4) || trailer[4] != ARMACCEL_VERSION)
    return "Incompatible ARMFW";
  *image = (image_t){code, size, trailer + 5};
  return NULL;
}
