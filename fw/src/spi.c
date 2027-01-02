#include "chip.h"

#define SPI (&SERCOM0->SPI)
#define PAD_TO_EZ80 6
#define PAD_CLOCK 7
#define PAD_FROM_EZ80 8
#define PAD_SELECT 9

static void spi_sync(void)
{
  while (SPI->SYNCBUSY.reg) {}
}

static void mux(unsigned pin, unsigned function)
{
  if (pin & 1) PORT->Group[0].PMUX[pin / 2].bit.PMUXO = function;
  else PORT->Group[0].PMUX[pin / 2].bit.PMUXE = function;
  PORT->Group[0].PINCFG[pin].reg = PORT_PINCFG_PMUXEN;
}

void spi_init(void)
{
  PM->APBCMASK.reg |= PM_APBCMASK_SERCOM0;
  clock_to(GCLK_CLKCTRL_ID_SERCOM0_CORE);
  mux(PAD_TO_EZ80, MUX_PA06D_SERCOM0_PAD2);
  mux(PAD_CLOCK, MUX_PA07D_SERCOM0_PAD3);
  mux(PAD_FROM_EZ80, MUX_PA08C_SERCOM0_PAD0);
  mux(PAD_SELECT, MUX_PA09C_SERCOM0_PAD1);
  SPI->CTRLA.reg = SERCOM_SPI_CTRLA_SWRST;
  while (SPI->CTRLA.bit.SWRST || SPI->SYNCBUSY.reg) {}
  SPI->CTRLA.reg = SERCOM_SPI_CTRLA_MODE_SPI_SLAVE | SERCOM_SPI_CTRLA_DOPO(1);
  SPI->CTRLB.reg = SERCOM_SPI_CTRLB_SSDE | SERCOM_SPI_CTRLB_PLOADEN;
  spi_sync();
  SPI->CTRLA.reg |= SERCOM_SPI_CTRLA_ENABLE;
  spi_sync();
}

static void frame_begin(void)
{
  SPI->INTFLAG.reg = SERCOM_SPI_INTFLAG_TXC;
  SPI->CTRLB.reg |= SERCOM_SPI_CTRLB_RXEN;
  spi_sync();
  while (!(SPI->INTFLAG.reg & SERCOM_SPI_INTFLAG_SSL)) failsafe_poll();
  SPI->INTFLAG.reg = SERCOM_SPI_INTFLAG_SSL;
}

static void frame_end(void)
{
  SPI->CTRLB.reg &= ~SERCOM_SPI_CTRLB_RXEN;
  spi_sync();
  SPI->INTFLAG.reg = SERCOM_SPI_INTFLAG_TXC;
}

unsigned spi_recv(uint8_t *to, unsigned size)
{
  unsigned n = 0;

  frame_begin();
  for (;;) {
    uint8_t flags = SPI->INTFLAG.reg;
    if (flags & SERCOM_SPI_INTFLAG_RXC) {
      uint8_t byte = SPI->DATA.reg;
      if (n < size) to[n] = byte;
      n++;
    } else if (flags & SERCOM_SPI_INTFLAG_TXC) break;
  }
  frame_end();
  return n;
}

bool spi_send(const uint8_t *from, unsigned size)
{
  unsigned n = 1, clocked = 0;
  bool early = !(SPI->INTFLAG.reg & SERCOM_SPI_INTFLAG_SSL);

  while (!(SPI->INTFLAG.reg & SERCOM_SPI_INTFLAG_DRE)) {}
  SPI->DATA.reg = from[0];
  frame_begin();
  for (;;) {
    uint8_t flags = SPI->INTFLAG.reg;
    if (n < size && (flags & SERCOM_SPI_INTFLAG_DRE)) SPI->DATA.reg = from[n++];
    if (flags & SERCOM_SPI_INTFLAG_RXC) {
      (void)SPI->DATA.reg;
      clocked++;
    } else if (flags & SERCOM_SPI_INTFLAG_TXC) break;
  }
  frame_end();
  return early && clocked >= size;
}

static void drop_stale_byte(void)
{
  if (SPI->INTFLAG.reg & SERCOM_SPI_INTFLAG_DRE) return;
  SPI->CTRLA.reg &= ~SERCOM_SPI_CTRLA_ENABLE;
  spi_sync();
  SPI->CTRLA.reg |= SERCOM_SPI_CTRLA_ENABLE;
  spi_sync();
}

void spi_ready(uint8_t reply)
{
  static const uint8_t zero = 0;

  SPI->INTFLAG.reg = SERCOM_SPI_INTFLAG_TXC;
  while (!(SPI->INTFLAG.reg & SERCOM_SPI_INTFLAG_TXC)) failsafe_poll();
  drop_stale_byte();
  SPI->INTFLAG.reg = SERCOM_SPI_INTFLAG_TXC | SERCOM_SPI_INTFLAG_SSL;
  spi_send(&zero, 1);
  spi_send(&reply, 1);
}
