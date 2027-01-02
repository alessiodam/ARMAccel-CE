#include <string.h>
#include "chip.h"
#include "commands.h"
#include "jobs.h"
#include "../crypto/crypto.h"

#define REQUEST_SIZE 31
#define REQUEST_LENGTH 8
#define REQUEST_DIRECTION 12
#define REQUEST_TO_EZ80 0x80
#define REQUEST_COMMAND 15
#define STATUS_SIZE 13
#define STATUS_FAILED 12
#define TAG_OFFSET 4
#define TAG_SIZE 4
#define COMMAND_FUNCTION 1
#define COMMAND_OFFSET 2
#define COMMAND_SIZE 4
#define COMMAND_TAG 6
#define BOOT_REQUEST_SIZE 8
#define BOOT_REPLY 0xFF
#define POWER_OFF_REPLY 0xA1
#define POWER_OFF 0x1A
#define SYNC 0xA5
#define ADC_REQUEST_SIZE 4
#define BOOT_LOCK_MASK 7

// Last eight bytes of firmware.bin. Keep the protocol and release separate.
__attribute__((section(".firmware_version"), used)) static const uint8_t release[] = {
    'A', 'R', 'M', 'F', ARMACCEL_VERSION, FW_RELEASE};
_Static_assert(sizeof release == 8, "Expected major, minor and patch");

uint8_t reset_cause;

static uint8_t request[REQUEST_SIZE + 1];
static uint8_t data[ARMACCEL_MAX_DATA] __attribute__((aligned(4)));
static uint8_t echo[ARMACCEL_MAX_DATA];

static const uint8_t *command(void)
{ return request + REQUEST_COMMAND; }

static unsigned argument(unsigned at)
{ return command()[at] | command()[at + 1] << 8; }

static bool in_pool(unsigned offset, unsigned length)
{ return offset + length <= pool_size(); }

static void fill_inquiry(void)
{
  static const uint8_t kind[] = {0, 0x80, 2, 2, 31};

  memcpy(data, kind, sizeof kind);
  memcpy(data + 8, ARMACCEL_VENDOR "Coprocessor     0001", 28);
}

static void fill_info(void)
{
  uint32_t cycles = job_cycles();

  data[0] = ARMACCEL_VERSION;
  data[1] = reset_cause;
  data[ARMACCEL_INFO_FEATURES] = ARMACCEL_FEATURE_FAST;
  data[2] = *(volatile uint32_t *)NVMCTRL_USER & BOOT_LOCK_MASK;
  memcpy(data + 4, &cycles, sizeof cycles);
  memcpy(data + ARMACCEL_INFO_SIZE, release + 5, ARMACCEL_RELEASE_SIZE);
}

static bool fill_reply(uint8_t op, unsigned length)
{
  memset(data, 0, sizeof data);
  switch (op) {
  case ARMACCEL_OP_INQUIRY: fill_inquiry(); return true;
  case ARMACCEL_OP_INFO: fill_info(); return true;
  case ARMACCEL_OP_ECHO: memcpy(data, echo, sizeof data); return true;
  case ARMACCEL_OP_RESULT: job_read_result(data, length); return true;
  case ARMACCEL_OP_SECRET:
    if (!crypto_is_result(command()[COMMAND_TAG])) return false;
    crypto_read_result(data, argument(COMMAND_OFFSET), length);
    return true;
  case ARMACCEL_OP_READ:
    if (!in_pool(argument(COMMAND_OFFSET), length)) return false;
    memcpy(data, (uint8_t *)ARMACCEL_POOL + argument(COMMAND_OFFSET), length);
    return true;
  }
  return false;
}

static bool take_crypto(unsigned length)
{
  unsigned offset = argument(COMMAND_OFFSET), size = argument(COMMAND_SIZE);

  if (!crypto_load(offset, data, length)) return false;
  if (size && size != offset + length) return false;
  if (size) job_queue_crypto(command()[COMMAND_FUNCTION], size, command()[COMMAND_TAG]);
  return true;
}

static bool take_data(uint8_t op, unsigned length)
{
  switch (op) {
  case ARMACCEL_OP_ECHO: memcpy(echo, data, length); return true;
  case ARMACCEL_OP_CRYPTO: return take_crypto(length);
  case ARMACCEL_OP_WRITE:
    if (!in_pool(argument(COMMAND_OFFSET), length)) return false;
    crypto_give_up_pool();
    memcpy((uint8_t *)ARMACCEL_POOL + argument(COMMAND_OFFSET), data, length);
    return true;
  case ARMACCEL_OP_ADC:
    if (length != ADC_REQUEST_SIZE) return false;
    job_queue_adc(data, command()[COMMAND_TAG]);
    return true;
  }
  return false;
}

static bool take_plain(uint8_t op)
{
  unsigned entry = argument(COMMAND_OFFSET), at = argument(COMMAND_SIZE);

  if (op == ARMACCEL_OP_BORROW) {
    pool_borrow();
    return true;
  }
  if (op != ARMACCEL_OP_RUN) return op == 0;
  // Crypto wiped memory that this kernel may need. The program has to borrow and send it again.
  if (pool_lost()) return false;
  if (entry >= pool_size() || (entry & 1) || at >= pool_size()) return false;
  job_queue_kernel(entry, at, command()[COMMAND_TAG]);
  return true;
}

static bool exchange_data(uint8_t op, unsigned length)
{
  bool ok;

  if (!length) return take_plain(op);
  if (!(request[REQUEST_DIRECTION] & REQUEST_TO_EZ80)) {
    spi_ready(op + 1);
    ok = spi_recv(data, sizeof data) == length && take_data(op, length);
    if (op == ARMACCEL_OP_CRYPTO || !ok) wipe(data, data + sizeof data);
    return ok;
  }
  ok = fill_reply(op, length);
  spi_ready(op + 1);
  spi_send(data, length);
  if (op == ARMACCEL_OP_SECRET) {
    if (ok) crypto_forget_read(argument(COMMAND_OFFSET) + length);
    wipe(data, data + sizeof data);
  }
  return ok;
}

static void forget_session(void)
{
  jobs_forget();
  wipe(data, data + sizeof data);
  wipe(echo, echo + sizeof echo);
}

static void handle_request(unsigned size)
{
  static const uint8_t boot_request[BOOT_REQUEST_SIZE] = {0xA1, 0xFF, 0x55, 0xAA};
  uint8_t status[STATUS_SIZE] = "USBS";
  uint8_t op = *command();
  uint32_t length;

  if (size == BOOT_REQUEST_SIZE && !memcmp(request, boot_request, sizeof boot_request)) {
    spi_ready(BOOT_REPLY);
    forget_session();
    enter_bootloader();
  }
  if (size != REQUEST_SIZE || memcmp(request, "USBC", TAG_OFFSET)) return;
  memcpy(&length, request + REQUEST_LENGTH, sizeof length);
  if (length > ARMACCEL_MAX_DATA) return;

  status[STATUS_FAILED] = !exchange_data(op, length);
  memcpy(status + TAG_OFFSET, request + TAG_OFFSET, TAG_SIZE);
  spi_ready(op + 1);
  spi_send(status, sizeof status);
  failsafe_disarm();
  job_run_queued();
}

static bool is_fast(unsigned size)
{
  uint8_t check = 0;

  if (size != ARMACCEL_FAST_SIZE || request[0] != ARMACCEL_FAST_MAGIC) return false;
  for (unsigned i = 0; i < ARMACCEL_FAST_SIZE; i++) check ^= request[i];
  return !check;
}

static bool receive_frames(uint8_t *to, unsigned length, bool wanted)
{
  while (length) {
    unsigned part = length < ARMACCEL_MAX_DATA ? length : ARMACCEL_MAX_DATA;

    if (spi_recv(to, wanted ? part : 0) != part) wanted = false;
    to += part;
    length -= part;
  }
  return wanted;
}

static bool send_frames(const uint8_t *from, unsigned length)
{
  bool ok = true;

  while (length) {
    unsigned part = length < ARMACCEL_MAX_DATA ? length : ARMACCEL_MAX_DATA;

    ok &= spi_send(from, part);
    from += part;
    length -= part;
  }
  return ok;
}

static bool fast_take(uint8_t op, unsigned length)
{
  unsigned offset = argument(COMMAND_OFFSET);
  bool ok;

  if (!length) return take_plain(op);
  switch (op) {
  case ARMACCEL_OP_WRITE:
    ok = in_pool(offset, length);
    if (ok) crypto_give_up_pool();
    return receive_frames((uint8_t *)ARMACCEL_POOL + offset, length, ok);
  case ARMACCEL_OP_CRYPTO:
    crypto_start_whole();
    ok = receive_frames((uint8_t *)ARMACCEL_CRYPTO_AREA, length, length <= ARMACCEL_CRYPTO_AREA_SIZE);
    if (!crypto_end_whole(length, ok)) return false;
    job_queue_crypto(command()[COMMAND_FUNCTION], length, command()[COMMAND_TAG]);
    return true;
  }
  return receive_frames(data, length, length <= sizeof data) && take_data(op, length);
}

static bool fast_secret(unsigned length)
{
  const uint8_t *header;
  const crypto_output_t *output = crypto_result(&header);
  bool done = header[0] == ARMACCEL_JOB_OK, ok;

  if (!crypto_is_result(command()[COMMAND_TAG]) || (done && length != output->size)) return false;
  spi_ready(ARMACCEL_OP_SECRET + 1);
  ok = spi_send(header, ARMACCEL_RESULT_HEADER);
  if (done) ok &= send_frames(output->data, length);
  if (ok) crypto_forget_read(ARMACCEL_RESULT_HEADER + output->size);
  return ok;
}

static bool fast_give(uint8_t op, unsigned length)
{
  const uint8_t *from = data;
  unsigned offset = argument(COMMAND_OFFSET);

  if (op == ARMACCEL_OP_SECRET) return fast_secret(length);
  if (op == ARMACCEL_OP_READ) {
    if (!in_pool(offset, length)) return false;
    from = (const uint8_t *)ARMACCEL_POOL + offset;
  } else if (length > sizeof data || !fill_reply(op, length)) return false;
  spi_ready(op + 1);
  return send_frames(from, length);
}

static void handle_fast(void)
{
  uint8_t op = request[1] & ~ARMACCEL_FAST_TO_EZ80;
  bool to_ez80 = request[1] & ARMACCEL_FAST_TO_EZ80, ok;
  unsigned length = request[ARMACCEL_FAST_LENGTH] | request[ARMACCEL_FAST_LENGTH + 1] << 8;

  memcpy(request + REQUEST_COMMAND, request + 1, ARMACCEL_FAST_ARGUMENTS);
  ok = to_ez80 ? fast_give(op, length) : fast_take(op, length);
  spi_ready(ok ? op + 1 : ARMACCEL_FAST_FAILED);
  failsafe_disarm();
  job_run_queued();
}

static void dispatch(unsigned size)
{
  if (is_fast(size)) handle_fast();
  else handle_request(size);
}

void serve(void)
{
  for (;;) {
    unsigned size = spi_recv(request, sizeof request);

    if (size != 1) dispatch(size);
    else if (request[0] == SYNC) {
      spi_ready(ARMACCEL_SYNC_APP);
      dispatch(spi_recv(request, sizeof request));
    } else if (request[0] == POWER_OFF) {
      spi_ready(POWER_OFF_REPLY);
      forget_session();
    }
  }
}
