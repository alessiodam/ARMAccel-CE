#include "chip.h"

#define SPI ((volatile uint8_t *)0xF80000)
#define CONTROL 0x00
#define CONTROL_SIZE 8
#define FRAME_MODE 0x01
#define ENABLE 0x08
#define TRANSMIT 0x09
#define STATUS 0x0C
#define RECEIVED_COUNT 0x0D
#define PENDING_COUNT 0x0E
#define INTERRUPTS 0x10
#define DATA 0x18
#define BOTH_WAYS 0x10
#define ONE_WAY 0x18
#define ENABLE_IDLE 0x40
#define ENABLE_RESET 0x0C
#define ENABLE_SEND 0x01
#define ENABLE_RECEIVE 0x81
#define ROOM_TO_SEND 2
#define BUSY 4
#define INTERRUPTS_ENABLED 4
#define TURNAROUND_SPINS "40"
#define BOOTLOADER_SPINS 2
#define BOOTLOADER_TURNAROUND_SPINS 20

bool spi_for_bootloader;

static void configure(const uint8_t control[CONTROL_SIZE])
{
  for (uint8_t i = 0; i < CONTROL_SIZE; i++) SPI[CONTROL + i] = control[i];
}

static inline void reset_queues(void)
{
  SPI[ENABLE] = ENABLE_RESET;
  SPI[ENABLE] = ENABLE_IDLE;
}

void spi_to_chip(void)
{
  static const uint8_t control[CONTROL_SIZE] = {0x08, 0x10, 0, 0, 0x07, 0x00, 0x07, 0x00};

  SPI[ENABLE] = ENABLE_IDLE;
  SPI[TRANSMIT] = 0;
  configure(control);
  SPI[INTERRUPTS] = 0x80;
  SPI[INTERRUPTS + 1] = 0;
  SPI[INTERRUPTS + 2] = 1;
  reset_queues();
}

void spi_to_lcd(void)
{
  static const uint8_t control[CONTROL_SIZE] = {0x2B, 0x18, 0, 0, 0x0B, 0x00, 0x02, 0x00};

  configure(control);
  reset_queues();
  SPI[INTERRUPTS] = 0x21;
  SPI[INTERRUPTS + 1] = 0;
  SPI[INTERRUPTS + 2] = 0;
  SPI[ENABLE] = 0;
  SPI[TRANSMIT] = 1;
}

static void __attribute__((noinline)) send(const uint8_t *from, size_t size)
{
  const uint8_t *end = from + size;

  do {
    while (!(SPI[STATUS] & ROOM_TO_SEND)) {}
    SPI[DATA] = *from++;
  } while (from != end);
}

static void send_slowly(const uint8_t *from, size_t size)
{
  do {
    while (!(SPI[STATUS] & ROOM_TO_SEND)) {}
    SPI[DATA] = *from++;
    for (volatile uint8_t i = 0; i < BOOTLOADER_SPINS; i++) {}
  } while (--size);
}

static void receive(uint8_t *to, size_t size)
{
  do {
    while (!(SPI[STATUS] & 0xF0) && !(SPI[RECEIVED_COUNT] & 3)) {}
    *to++ = SPI[DATA];
  } while (--size);
}

static inline uint8_t interrupts_off(void)
{
  uint8_t enabled;

  asm volatile("ld a, i\n\tdi\n\tpush af\n\tpop bc\n\tld a, c\n\tld (%0), a"
               :
               : "r"(&enabled)
               : "a", "bc", "cc", "memory");
  return enabled;
}

static inline void frame_end(uint8_t enabled)
{
  SPI[ENABLE] = 0;
  SPI[TRANSMIT] = 0;
  reset_queues();
  if (enabled & INTERRUPTS_ENABLED) asm volatile("ei");
  asm volatile("ld b, " TURNAROUND_SPINS "\n\tdjnz $" : : : "bc", "cc");
  if (spi_for_bootloader)
    for (volatile uint8_t i = 0; i < BOOTLOADER_TURNAROUND_SPINS; i++) {}
}

void spi_frame(const uint8_t *tx, uint8_t *rx, size_t size)
{
  uint8_t enabled = interrupts_off();

  SPI[FRAME_MODE] = (tx && rx) ? BOTH_WAYS : ONE_WAY;
  SPI[TRANSMIT] = tx != NULL;
  SPI[ENABLE] = ENABLE_RESET;
  SPI[ENABLE] = rx ? ENABLE_RECEIVE : ENABLE_SEND;
  if (tx && rx) {
    SPI[DATA] = *tx;
    receive(rx, size);
  } else if (tx && spi_for_bootloader) send_slowly(tx, size);
  else if (tx) send(tx, size);
  else receive(rx, size);
  if (tx)
    while ((SPI[RECEIVED_COUNT] & 0xF0) || (SPI[PENDING_COUNT] & 3) || (SPI[STATUS] & BUSY)) {}
  frame_end(enabled);
}

uint8_t spi_exchange(uint8_t byte)
{
  uint8_t enabled = interrupts_off();

  SPI[FRAME_MODE] = BOTH_WAYS;
  SPI[TRANSMIT] = 1;
  SPI[ENABLE] = ENABLE_RESET;
  SPI[ENABLE] = ENABLE_RECEIVE;
  SPI[DATA] = byte;
  while (!(SPI[STATUS] & 0xF0)) {}
  byte = SPI[DATA];
  while (SPI[STATUS] & BUSY) {}
  frame_end(enabled);
  return byte;
}
