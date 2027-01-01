#include "jobs.h"
#include "chip.h"
#include "../../lib/armaccel_proto.h"

#define WAIT_SPINS 200000
#define WARM_UP_SAMPLES 4
#define TEMPERATURE_SAMPLE_TIME 63
#define SUPPLY_SAMPLE_TIME 8
#define LINEARITY_HIGH_SHIFT 5

static bool wait_for(const volatile uint8_t *reg, uint8_t mask, uint8_t want)
{
  for (uint32_t spin = 0; spin < WAIT_SPINS; spin++)
    if ((*reg & mask) == want) return true;
  return false;
}

static bool adc_sync(void)
{ return wait_for(&ADC->STATUS.reg, ADC_STATUS_SYNCBUSY, 0); }

static uint16_t calibration(void)
{
  uint32_t low = (*(uint32_t *)ADC_FUSES_LINEARITY_0_ADDR & ADC_FUSES_LINEARITY_0_Msk) >> ADC_FUSES_LINEARITY_0_Pos;
  uint32_t high = (*(uint32_t *)ADC_FUSES_LINEARITY_1_ADDR & ADC_FUSES_LINEARITY_1_Msk) >> ADC_FUSES_LINEARITY_1_Pos;
  uint32_t bias = (*(uint32_t *)ADC_FUSES_BIASCAL_ADDR & ADC_FUSES_BIASCAL_Msk) >> ADC_FUSES_BIASCAL_Pos;

  return ADC_CALIB_BIAS_CAL(bias) | ADC_CALIB_LINEARITY_CAL(low | high << LINEARITY_HIGH_SHIFT);
}

uint8_t adc_sample(uint8_t input, uint8_t average, unsigned count, uint16_t *out)
{
  PM->APBCMASK.reg |= PM_APBCMASK_ADC;
  clock_to(GCLK_CLKCTRL_ID_ADC);
  SYSCTRL->VREF.reg |= SYSCTRL_VREF_TSEN | SYSCTRL_VREF_BGOUTEN;
  ADC->CTRLA.reg = ADC_CTRLA_SWRST;
  if (!wait_for(&ADC->CTRLA.reg, ADC_CTRLA_SWRST, 0) || !adc_sync()) return ARMACCEL_JOB_TIMEOUT;
  ADC->CALIB.reg = calibration();
  ADC->REFCTRL.reg = ADC_REFCTRL_REFSEL_INT1V;
  ADC->AVGCTRL.reg = average ? ADC_AVGCTRL_SAMPLENUM(average) : 0;
  ADC->SAMPCTRL.reg = input == ARMACCEL_ADC_TEMP ? TEMPERATURE_SAMPLE_TIME : SUPPLY_SAMPLE_TIME;
  ADC->CTRLB.reg =
      ADC_CTRLB_PRESCALER_DIV32 | ADC_CTRLB_FREERUN | (average ? ADC_CTRLB_RESSEL_16BIT : ADC_CTRLB_RESSEL_12BIT);
  adc_sync();
  ADC->INPUTCTRL.reg = ADC_INPUTCTRL_MUXPOS(input) | ADC_INPUTCTRL_MUXNEG_GND | ADC_INPUTCTRL_GAIN_1X;
  adc_sync();
  ADC->CTRLA.reg = ADC_CTRLA_ENABLE;
  adc_sync();
  ADC->SWTRIG.reg = ADC_SWTRIG_START;
  for (int i = -WARM_UP_SAMPLES; i < (int)count; i++) {
    uint16_t value;

    if (!wait_for(&ADC->INTFLAG.reg, ADC_INTFLAG_RESRDY, ADC_INTFLAG_RESRDY)) return ARMACCEL_JOB_TIMEOUT;
    value = ADC->RESULT.reg;
    if (i >= 0) out[i] = value;
  }
  ADC->CTRLA.reg = 0;
  return ARMACCEL_JOB_OK;
}
