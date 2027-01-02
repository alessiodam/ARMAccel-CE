#include "armaccel.h"
#include "chip.h"
#include <string.h>

#define OS_START ((const uint8_t *)0x020000)
#define OS_END ((const uint8_t *)0x0C0000)
#define ANY 0x100
#define COPROCESSOR 1
#define MATCHES(at, sig) matches(at, sig, sizeof(sig) / sizeof(sig[0]))
#define CHECK(slot, anchor, offset, sig) check(&(slot), anchor, offset, sig, sizeof(sig) / sizeof(sig[0]))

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

typedef struct {
  const uint8_t *address;
  bool duplicate;
} match_t;

static void check(match_t *slot, const uint8_t *anchor, uint8_t offset, const uint16_t *signature, uint8_t size)
{
  if (anchor < OS_START + offset || anchor >= OS_END + offset) return;
  const uint8_t *at = anchor - offset;
  if (!matches(at, signature, size)) return;
  if (slot->address) slot->duplicate = true;
  slot->address = at;
}

static void *unique(match_t slot)
{ return slot.duplicate ? NULL : (void *)slot.address; }

static bool known_routines(const uint8_t *detect, const uint8_t *on, const uint8_t *off, const uint8_t *select)
{
  if (!MATCHES(on, power_on_signature) || !MATCHES(select, select_signature)) return false;
  if (!(MATCHES(detect, detect_58_signature) && MATCHES(off, power_off_58_signature)) &&
      !(MATCHES(detect, detect_54_signature) && MATCHES(off, power_off_54_signature)))
    return false;
  os_detect = (void *)detect;
  os_power_on = (void *)on;
  os_power_off = (void *)off;
  os_select = (void *)select;
  return true;
}

static void locate_routines(void)
{
  match_t detect_54 = {0}, detect_58 = {0}, off_54 = {0}, off_58 = {0}, on = {0}, select = {0};
  const uint8_t *at = OS_START + 3;
  const uint8_t *end = OS_END + 15;

  if (known_routines((void *)0x04C5BA, (void *)0x04C0D3, (void *)0x04C139, (void *)0x04C1DA) ||
      known_routines((void *)0x0B90F0, (void *)0x0B8C90, (void *)0x0B8CF1, (void *)0x0B8D70))
    return;

  // Every signature contains CB 42 or CB 47. Scan flash once and check
  // the complete patterns only at these anchors. The bounds apply to
  // the start of each signature, not the position of the CB byte.
  while ((at = memchr(at, 0xCB, end - at))) {
    if (at[1] == 0x47) {
      CHECK(detect_54, at, 3, detect_54_signature);
    } else if (at[1] == 0x42) {
      CHECK(detect_58, at, 6, detect_58_signature);
      CHECK(off_54, at, 6, power_off_54_signature);
      CHECK(off_58, at, 6, power_off_58_signature);
      CHECK(on, at, 6, power_on_signature);
      CHECK(select, at, 15, select_signature);
    }
    at++;
  }

  os_detect = unique(detect_58);
  if (!os_detect) os_detect = unique(detect_54);
  os_power_off = unique(off_58);
  if (!os_power_off) os_power_off = unique(off_54);
  os_power_on = unique(on);
  os_select = unique(select);
}

uint8_t chip_locate(void)
{
  if (!os_detect) locate_routines();
  if (!os_detect) return ARMACCEL_UNKNOWN_OS;
  if (!os_detect()) return ARMACCEL_NO_COPROCESSOR;
  if (!os_power_off || !os_power_on || !os_select) return ARMACCEL_UNKNOWN_OS;
  return ARMACCEL_OK;
}

void chip_power_on(void)
{ os_power_on(); }

void chip_power_off(void)
{ os_power_off(); }

void chip_select(void)
{ os_select(COPROCESSOR); }
