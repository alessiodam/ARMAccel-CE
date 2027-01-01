// Reads the name and version of the firmware, and the sensors inside the chip.

#include "accelerator.h"
#include "demos.h"
#include "show.h"
#include <string.h>
#include <ui.h>

#define INQUIRY_SIZE 36
// Where to find the name in the INQUIRY answer, and the cycles of the last job in the INFO answer.
#define NAME_AT 16
#define NAME_SIZE 16
#define CYCLES_AT 4
// The chip averages this many measurements for each sample that it returns.
#define AVERAGE 4
#define SAMPLES 8
#define FULL_SCALE 65536UL
// The chip measures a quarter of the supply voltage, and compares it with 1 volt.
#define SUPPLY_DIVIDER 4
#define REFRESH_MS 1000

static uint8_t inquiry[INQUIRY_SIZE + 1];

static unsigned measure(uint8_t input)
{
  uint16_t samples[SAMPLES];
  uint32_t total = 0;

  // Measuring is a job, like a kernel: start it, wait until it is done, and then get the samples.
  if (!armaccel_adc(input, AVERAGE, SAMPLES)) return 0;
  if (armaccel_run_wait(NULL) != ARMACCEL_JOB_OK || armaccel_adc_result(samples, SAMPLES) != ARMACCEL_JOB_OK) return 0;
  for (uint8_t i = 0; i < SAMPLES; i++) total += samples[i];
  return total / SAMPLES;
}

static unsigned millivolts(unsigned sample)
{ return (unsigned)(sample * 1000UL * SUPPLY_DIVIDER / FULL_SCALE); }

void chip_demo(void)
{
  uint8_t info[ARMACCEL_INFO_SIZE];
  char name[NAME_SIZE + 1] = {0};
  uint32_t cycles;

  // armaccel_op sends a single command. Most programs never need it, because the other functions use it for you.
  if (!armaccel_op(ARMACCEL_OP_INQUIRY, true, inquiry, INQUIRY_SIZE) ||
      !armaccel_op(ARMACCEL_OP_INFO, true, info, sizeof info)) {
    show_result("The chip does not answer", false);
    return;
  }
  memcpy(name, inquiry + NAME_AT, NAME_SIZE);
  memcpy(&cycles, info + CYCLES_AT, sizeof cycles);
  ui_panel_begin("Firmware");
  show_row("Name", name);
  show_row("Version", ui_fmt("%u", info[0]));
  show_row("Last job", ui_fmt("%lu cycles", (unsigned long)cycles));
  ui_panel_end();
  ui_space(4);
  ui_panel_begin("Sensors inside the chip");
  show_row("Core supply", ui_fmt("%u mV", millivolts(measure(ARMACCEL_ADC_CORE))));
  show_row("Input supply", ui_fmt("%u mV", millivolts(measure(ARMACCEL_ADC_IO))));
  show_row("Temperature", ui_fmt("%u raw", measure(ARMACCEL_ADC_TEMP)));
  ui_panel_end();
  ui_caption("Measured again every second");
  ui_wake(REFRESH_MS);
}
