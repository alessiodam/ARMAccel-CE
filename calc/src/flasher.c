#include "flasher.h"
#include "../../fw/build/peek.h"
#include "../../kernels/peek.c"
#include "chip.h"
#include "disk.h"
#include "images.h"
#include "report.h"
#include <armaccel.h>
#include <sys/power.h>
#include <tice.h>

#define LOWEST_BATTERY 2
#define START_TRIES 200
#define POLL_MS 100
#define PEEK_HEADER 8
#define PEEK_AT ((sizeof peek + 3) & ~3u)

static bool write_image(const image_t *image)
{
  unsigned size;

  if (!disk_write_block(0, image->blocks, image->blocks + 1, NULL, 0)) return false;
  for (uint16_t i = 1; i <= image->blocks; i++) {
    uint16_t block = i == image->blocks ? 0 : i;
    const uint8_t *data = image->block(block, &size);

    if (!disk_write_block(block, block, image->blocks + 1, data, size)) {
      say("Block %u of %u was refused", i, image->blocks);
      return false;
    }
    report_progress(i, image->blocks);
#ifdef INTERRUPT_AT
    static uint16_t written;
    if (++written == INTERRUPT_AT)
      for (;;) {}
#endif
  }
  return true;
}

static bool wait_for_start(void)
{
  for (uint8_t i = 0; i < START_TRIES; i++) {
    delay(POLL_MS);
    if (armaccel_sync() == ARMACCEL_SYNC_APP) return true;
  }
  return false;
}

static bool safe_to_write(void)
{
  if (boot_GetBatteryStatus() < LOWEST_BATTERY) {
    say("Charge the battery first");
    return false;
  }
  if (!armaccel_enter_bootloader()) {
    say("The bootloader does not answer");
    return false;
  }
  if (!disk_is_known()) {
    say("Unknown bootloader. Nothing changed");
    return false;
  }
  return true;
}

static bool replace(const image_t *image)
{
  bool written;

  if (!safe_to_write()) return false;
  report_writing(true);
  written = write_image(image);
  report_writing(false);
  if (!written) {
    say("Writing stopped. Run it again");
    return false;
  }
  if (!wait_for_start()) {
    say("The chip did not start. Run it again");
    return false;
  }
  return true;
}

static bool read_back(peek_t *part)
{
  return armaccel_write(PEEK_AT, part, PEEK_HEADER) && armaccel_run(0, PEEK_AT) &&
         armaccel_run_wait(NULL) == ARMACCEL_JOB_OK && armaccel_read(PEEK_AT, part, sizeof *part);
}

static bool verify(void)
{
  static peek_t part;
  unsigned total = armaccel_size();

  if (!armaccel_write(0, peek, sizeof peek)) return false;
  for (unsigned done = 0; done < total; done += part.size) {
    part.from = APP_START + done;
    part.size = total - done < PEEK_MAX ? total - done : PEEK_MAX;
    if (!read_back(&part)) return false;
    if (!armaccel_matches(part.data, done, part.size)) {
      say("Different at %u", done);
      return false;
    }
    report_progress(done + part.size, total);
  }
  return true;
}

bool restore_python(void)
{
  image_t image;
  chip_state_t state;

  if (!python_image(&image)) {
    say("Install TI's Python app first");
    return false;
  }
  say("Writing TI's firmware");
  if (!replace(&image)) return false;
  state = chip_identify();
  if (state == CHIP_ARMACCEL) {
    say("The chip still runs ARMAccel");
    return false;
  }
  say(state == CHIP_PYTHON ? "Python firmware is running" : "Written. Open Python to check it");
  return true;
}

bool install_armaccel(void)
{
  image_t image;

  if (!python_image(&image)) {
    say("Install TI's Python app first");
    return false;
  }
  if (chip_identify() != CHIP_ARMACCEL) {
    say("Rehearsal with TI's firmware");
    if (!restore_python()) return false;
  }
  armaccel_image(&image);
  say("Writing ARMAccel");
  if (!replace(&image)) return false;
  if (chip_identify() != CHIP_ARMACCEL) {
    say("ARMAccel does not answer");
    return false;
  }
  say("Reading it back");
  if (!verify()) {
    say("Not the same. Run Restore Python");
    return false;
  }
  say("ARMAccel is running");
  return true;
}
