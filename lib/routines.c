#include "armaccel.h"
#include "chip.h"
#include <string.h>

#define OS_START ((const uint8_t *)0x020000)
#define OS_END ((const uint8_t *)0x0C0000)
#define ANY 0x100
#define COPROCESSOR 1
#define FIND(signature) find(signature, sizeof(signature) / sizeof(signature[0]))

static const uint16_t power_on_signature[] = {0xFD, 0x21, 0x80, 0x00, 0xD0, 0xFD, 0xCB, 0x42, 0x7E, 0xC8, 0xED, 0x38,
                                              0x0A, 0xCB, 0xD7, 0xED, 0x39, 0x0A, 0x3E, 0x08, 0x32, 0x00, 0x00, 0xF8};
static const uint16_t power_off_54_signature[] = {0xFD, 0x21, 0x80, 0x00, 0xD0, 0xFD, 0xCB, 0x42, 0x7E, 0xC8, 0xFD,
                                                  0x21, 0x80, 0x00, 0xD0, 0xED, 0x38, 0x03, 0xCB, 0x67, 0x28};
static const uint16_t power_off_58_signature[] = {0xFD, 0x21, 0x80, 0x00, 0xD0, 0xFD, 0xCB, 0x42, 0x7E,
                                                  0xC8, 0xFD, 0xCB, ANY,  ANY,  0xC0, 0xFD, 0x21, 0x80,
                                                  0x00, 0xD0, 0xED, 0x38, 0x03, 0xCB, 0x67, 0x28};
static const uint16_t select_signature[] = {0xDD, 0xE5, 0xDD, 0x21, 0x00, 0x00, 0x00, 0xDD, 0x39, 0xFD,
                                            0x21, 0x80, 0x00, 0xD0, 0xFD, 0xCB, 0x42, 0x7E, 0x28, ANY,
                                            0xDD, 0x7E, 0x06, 0xE6, 0x03, 0x47, 0xED, 0x38, 0x07};
static const uint16_t detect_54_signature[] = {0xED, 0x38, 0x03, 0xCB, 0x47, 0x28, ANY,  0xCB, 0x67, 0x28,
                                               ANY,  0xED, 0x38, 0x0A, 0xCB, 0xD7, 0xED, 0x39, 0x0A};
static const uint16_t detect_58_signature[] = {0xFD, 0x21, 0x80, 0x00, 0xD0, 0xFD, 0xCB, 0x42, 0xBE,
                                               0xCD, ANY,  ANY,  ANY,  0x28, ANY,  0xFD, 0x21, 0x80,
                                               0x00, 0xD0, 0x3A, 0x7E, 0x00, 0x00, 0xFE, 0xFF};

static uint8_t (*os_detect)(void);
static void (*os_power_on)(void);
static void (*os_power_off)(void);
static void (*os_select)(uint8_t coprocessor);

static bool matches(const uint8_t *at, const uint16_t *signature, uint8_t size)
{
  while (size--)
    if (signature[size] != ANY && signature[size] != at[size]) return false;
  return true;
}

static void *find(const uint16_t *signature, uint8_t size)
{
  const uint8_t *at = OS_START, *found = NULL;

  for (; (at = memchr(at, signature[0], OS_END - at)); at++) {
    if (!matches(at, signature, size)) continue;
    if (found) return NULL;
    found = at;
  }
  return (void *)found;
}

uint8_t chip_locate(void)
{
  if (!os_detect && !(os_detect = FIND(detect_58_signature)) && !(os_detect = FIND(detect_54_signature)))
    return ARMACCEL_UNKNOWN_OS;
  if (!os_detect()) return ARMACCEL_NO_COPROCESSOR;
  if (os_select) return ARMACCEL_OK;
  if (!(os_power_off = FIND(power_off_58_signature)) && !(os_power_off = FIND(power_off_54_signature)))
    return ARMACCEL_UNKNOWN_OS;
  if (!(os_power_on = FIND(power_on_signature))) return ARMACCEL_UNKNOWN_OS;
  os_select = FIND(select_signature);
  return os_select ? ARMACCEL_OK : ARMACCEL_UNKNOWN_OS;
}

void chip_power_on(void)
{ os_power_on(); }

void chip_power_off(void)
{ os_power_off(); }

void chip_select(void)
{ os_select(COPROCESSOR); }
