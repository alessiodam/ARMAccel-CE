#include "chip.h"
#include "flasher.h"
#include "report.h"
#include <string.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <ti/vars.h>
#include <time.h>

#define LOCK_TIME (3 * CLOCKS_PER_SEC)
#define PROGRESS_WIDTH 20

static void text(uint8_t row, const char *message)
{
  os_SetCursorPos(row, 0);
  os_PutStrLine(message);
}

static void number(uint8_t value)
{
  char digits[4];
  char *p = digits + 3;
  *p = 0;
  do {
    *--p = '0' + value % 10;
    value /= 10;
  } while (value);
  os_PutStrLine(p);
}

static void version(const uint8_t *v)
{
  for (uint8_t i = 0; i < ARMACCEL_RELEASE_SIZE; i++) {
    if (i) os_PutStrLine(".");
    number(v[i]);
  }
}

static bool wait_for(uint8_t accept)
{
  for (;;) {
    uint8_t key = os_GetCSC();
    if (key == sk_Clear) return false;
    if (accept && key == accept) return true;
  }
}

static bool confirm(bool last)
{
  os_ClrHome();
  text(0, last ? "LAST WARNING" : "WARNING");
  if (last) {
    text(2, "Charge the battery.");
    text(3, "Disconnect USB.");
    text(4, "Do not reset, turn off");
    text(5, "or remove the battery");
    text(6, "during installation.");
  } else {
    text(2, "This can permanently");
    text(3, "brick the Python chip.");
    text(4, "Python will stop working.");
    text(5, "Recovery is not certain.");
    text(6, "Proceed at your own risk.");
  }
  text(8, "CLEAR  Cancel");
  text(9, "Wait 3 seconds...");
  clock_t start = clock();
  while (clock() - start < LOCK_TIME)
    if (os_GetCSC() == sk_Clear) return false;
  text(9, last ? "ENTER  Write firmware" : "2nd    Continue   ");
  return wait_for(last ? sk_Enter : sk_2nd);
}

void say(const char *message)
{
  text(3, "                         ");
  text(3, message);
}

void report_progress(unsigned done, unsigned total)
{
  static unsigned previous;
  unsigned blocks = (unsigned long)done * PROGRESS_WIDTH / total;
  if (blocks == previous && done != total) return;
  previous = blocks;
  char bar[PROGRESS_WIDTH + 1];
  memset(bar, '=', blocks);
  memset(bar + blocks, '.', PROGRESS_WIDTH - blocks);
  bar[PROGRESS_WIDTH] = 0;
  text(5, bar);
}

void report_writing(bool writing)
{
  if (writing) say("Writing firmware");
  text(7, writing ? "DO NOT TURN OFF" : "               ");
}

static bool offer(const chip_info_t *chip, const image_t *image, const char *error)
{
  os_ClrHome();
  text(0, "ARMAccel");
  if (chip->state == CHIP_UNSUPPORTED || chip->state == CHIP_SILENT || chip->state == CHIP_UNKNOWN) {
    text(2, chip->state == CHIP_UNSUPPORTED ? "Unsupported chip or OS" : "Cannot identify chip");
    return false;
  }
  bool installed = chip->state == CHIP_ARMACCEL;
  text(1, "SAMD21E18A   48 MHz");
  text(2, chip->state == CHIP_BOOTLOADER ? "Bootloader" : chip->name);
  if (installed) {
    text(3, "ARMAccel  ");
    if (chip->version[0] || chip->version[1] || chip->version[2]) version(chip->version);
    else os_PutStrLine("unversioned");
    text(4, "Protocol ");
    number(chip->protocol);
    os_PutStrLine("  BOOTPROT ");
    number(chip->boot_lock);
  } else text(3, "ARMAccel not installed");
  if (error) {
    text(6, error);
    return false;
  }
  text(6, "ARMFW     ");
  version(image->version);
  if (installed) {
    int order = memcmp(image->version, chip->version, sizeof chip->version);
    if (chip->protocol != ARMACCEL_VERSION || order <= 0) {
      text(8, chip->protocol != ARMACCEL_VERSION ? "Protocol mismatch" : order ? "Installed is newer" : "Up to date");
      return false;
    }
  }
  text(8, installed ? "1  Update ARMAccel" : "1  Install ARMAccel");
  return true;
}

int main(void)
{
  chip_info_t chip;
  image_t image;
  os_ClrHome();
  text(0, "Checking chip and ARMFW");
  chip_inspect(&chip);
  const char *error = load_image(&image);
  for (;;) {
    bool available = offer(&chip, &image, error);
    text(9, "CLEAR  Exit");
    if (!wait_for(available ? sk_1 : 0)) break;
    if (!confirm(false) || !confirm(true)) continue;
    os_ClrHome();
    text(0, "ARMAccel");
    say("Starting the chip");
    bool ok = false;
    if (!armaccel_open_any()) say("No reply from chip");
    else {
      ok = install_armaccel(&image);
      armaccel_close();
    }
    if (ok) {
      text(6, "Delete ARMFW from the");
      text(7, "calculator? Frees 42 KB.");
      text(8, "1      Delete ARMFW");
      text(9, "CLEAR  Keep and exit");
      if (!wait_for(sk_1)) break;
      delete_firmware();
      os_ClrHome();
      text(0, "ARMAccel");
      say(os_GetAppVarData("ARMFW", NULL) ? "Could not delete ARMFW" : "ARMFW deleted");
    }
    text(9, ok ? "CLEAR  Exit" : "Failed. CLEAR to exit");
    wait_for(0);
    break;
  }
  os_ClrHome();
  return 0;
}
