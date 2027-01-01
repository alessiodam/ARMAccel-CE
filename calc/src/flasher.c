#include "flasher.h"
#include "../../fw/build/peek.h"
#include "../../kernels/peek.c"
#include "chip.h"
#include "disk.h"
#include "report.h"
#include <armaccel.h>
#include <string.h>
#include <sys/power.h>
#include <tice.h>

#define LOWEST_BATTERY 2
#define START_TRIES 200
#define POLL_MS 100
#define PEEK_HEADER 8
#define PEEK_AT ((sizeof peek + 3) & ~3u)

static bool write_image(const image_t *image)
{
  uint16_t blocks = (image->size + BLOCK - 1) / BLOCK;

  if (!disk_write_block(0, blocks, blocks + 1, NULL, 0)) return false;
  for (uint16_t i = 1; i <= blocks; i++) {
    uint16_t block = i == blocks ? 0 : i;
    unsigned offset = block * BLOCK;
    unsigned left = image->size - offset;
    unsigned size = left < BLOCK ? left : BLOCK;
    const uint8_t *data = image->data + offset;

    if (!disk_write_block(block, block, blocks + 1, data, size)) {
      say("The chip refused a block");
      return false;
    }
    report_progress(i, blocks);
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
    say("No bootloader reply");
    return false;
  }
  if (!disk_is_known()) {
    say("Unknown bootloader");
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
    say("Write failed. Try again");
    return false;
  }
  if (!wait_for_start()) {
    say("Chip did not restart");
    return false;
  }
  return true;
}

static bool read_back(peek_t *part)
{
  return armaccel_write(PEEK_AT, part, PEEK_HEADER) && armaccel_run(0, PEEK_AT) &&
         armaccel_run_wait(NULL) == ARMACCEL_JOB_OK && armaccel_read(PEEK_AT, part, sizeof *part);
}

static bool verify(const image_t *image)
{
  static peek_t part;
  unsigned total = image->size;

  if (!armaccel_write(0, peek, sizeof peek)) return false;
  for (unsigned done = 0; done < total; done += part.size) {
    part.from = APP_START + done;
    unsigned expected = total - done < PEEK_MAX ? total - done : PEEK_MAX;
    part.size = expected;
    if (!read_back(&part) || part.size != expected) return false;
    if (memcmp(part.data, image->data + done, part.size)) {
      say("Read-back mismatch");
      return false;
    }
    report_progress(done + part.size, total);
  }
  return true;
}

bool install_armaccel(const image_t *image)
{
  if (!replace(image)) return false;
  if (!chip_running(image->version)) {
    say("Firmware did not start");
    return false;
  }
  say("Verifying firmware");
  if (!verify(image)) {
    say("Verification failed");
    return false;
  }
  say("ARMAccel is running");
  return true;
}
