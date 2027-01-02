#include "armaccel.h"
#include "chip.h"
#include <string.h>

#define COMMAND_SIZE 10
#define COMMAND_FUNCTION 1
#define COMMAND_OFFSET 2
#define COMMAND_TOTAL 4
#define COMMAND_TAG 6
#define COPY_TRIES 3
#define FAST_JOB_TRIES 2
#define CALL_SECONDS 20
#define CLOCK_SECONDS (*(volatile uint8_t *)0xF30000)

typedef struct {
  uint8_t second, seconds;
} wait_t;

static uint8_t run_tag;
static uint8_t staging[ARMACCEL_MAX_DATA];

static uint8_t next_tag(void)
{
  static uint8_t last;

  if (!++last) last = 1;
  return last;
}

static void put16(uint8_t *at, unsigned value)
{
  at[0] = (uint8_t)value;
  at[1] = (uint8_t)(value >> 8);
}

static unsigned smaller(unsigned a, unsigned b)
{ return a < b ? a : b; }

static void wipe(uint8_t *at, size_t size)
{
  memset(at, 0, size);
  asm volatile("" : : "r"(at) : "memory");
}

static uint8_t job_status(const uint8_t *header, uint8_t tag)
{ return tag && header[0] && header[1] == tag ? header[0] : ARMACCEL_JOB_LOST; }

static uint8_t job_result(uint8_t tag, void *reply, size_t size)
{
  if (!chip_idle && !armaccel_sync()) return ARMACCEL_JOB_NONE;
  return armaccel_op(ARMACCEL_OP_RESULT, true, reply, size) ? job_status(reply, tag) : ARMACCEL_JOB_LOST;
}

static size_t total_size(const armaccel_input_t *inputs, uint8_t count)
{
  size_t total = 0;

  while (count--) total += inputs[count].size;
  return total;
}

static bool send_chunk(uint8_t function, unsigned offset, unsigned size, size_t total, uint8_t ticket)
{
  uint8_t cdb[COMMAND_SIZE] = {ARMACCEL_OP_CRYPTO, function};

  put16(cdb + COMMAND_OFFSET, offset);
  if (offset + size == total) {
    put16(cdb + COMMAND_TOTAL, total);
    cdb[COMMAND_TAG] = ticket;
  }
  return armaccel_command(cdb, false, staging, size);
}

static bool fast_send(uint8_t function, const armaccel_input_t *inputs, uint8_t count, size_t total, uint8_t ticket)
{
  uint8_t cdb[COMMAND_SIZE] = {ARMACCEL_OP_CRYPTO, function};
  unsigned staged = 0;

  cdb[COMMAND_TAG] = ticket;
  if (!fast_open(cdb, false, total)) return false;
  for (; count--; inputs++) {
    const uint8_t *from = inputs->data;
    size_t left = inputs->size;

    while (left) {
      unsigned part = smaller(left, ARMACCEL_MAX_DATA - staged);

      if (part == ARMACCEL_MAX_DATA) spi_frame(from, NULL, part);
      else {
        memcpy(staging + staged, from, part);
        staged += part;
        if (staged == ARMACCEL_MAX_DATA) {
          spi_frame(staging, NULL, staged);
          staged = 0;
        }
      }
      from += part;
      left -= part;
    }
  }
  if (staged) spi_frame(staging, NULL, staged);
  return fast_close(ARMACCEL_OP_CRYPTO);
}

uint8_t armaccel_crypto(uint8_t function, const armaccel_input_t *inputs, uint8_t count)
{
  size_t total = total_size(inputs, count);
  unsigned sent = 0, staged = 0;
  uint8_t ticket = next_tag();
  bool ok = total && total <= ARMACCEL_CRYPTO_AREA_SIZE;

  if (ok && chip_fast) {
    ok = false;
    for (uint8_t tries = FAST_JOB_TRIES; !ok && tries--;) ok = fast_send(function, inputs, count, total, ticket);
    wipe(staging, smaller(total, sizeof staging));
    return ok ? ticket : 0;
  }

  for (; ok && count; inputs++, count--) {
    const uint8_t *from = inputs->data;
    size_t left = inputs->size;

    while (ok && left) {
      unsigned part = smaller(left, ARMACCEL_MAX_DATA - staged);

      memcpy(staging + staged, from, part);
      staged += part;
      from += part;
      left -= part;
      if (staged < ARMACCEL_MAX_DATA && sent + staged < total) continue;
      ok = send_chunk(function, sent, staged, total, ticket);
      sent += staged;
      staged = 0;
    }
  }
  wipe(staging, sizeof staging);
  return ok ? ticket : 0;
}

static bool fetch_chunk(uint8_t ticket, unsigned offset, unsigned size)
{
  uint8_t cdb[COMMAND_SIZE] = {ARMACCEL_OP_SECRET};

  cdb[COMMAND_TAG] = ticket;
  put16(cdb + COMMAND_OFFSET, offset);
  return armaccel_command(cdb, true, staging, size);
}

static bool fast_fetch(uint8_t ticket, const armaccel_output_t *outputs, uint8_t count, size_t total, uint8_t *status)
{
  uint8_t cdb[COMMAND_SIZE] = {ARMACCEL_OP_SECRET};
  uint8_t header[ARMACCEL_RESULT_HEADER];
  unsigned at = 0, held = 0;

  cdb[COMMAND_TAG] = ticket;
  if (!fast_open(cdb, true, total) || fast_reply(ARMACCEL_OP_SECRET) != FAST_OK) return false;
  spi_frame(NULL, header, sizeof header);
  *status = job_status(header, ticket);
  if (*status != ARMACCEL_JOB_OK) return fast_close(ARMACCEL_OP_SECRET);
  for (; count--; outputs++) {
    uint8_t *to = outputs->data;
    size_t left = outputs->size;

    while (left) {
      unsigned part;

      if (at == held && left >= ARMACCEL_MAX_DATA) {
        part = ARMACCEL_MAX_DATA;
        spi_frame(NULL, to, part);
        total -= part;
      } else {
        if (at == held) {
          held = smaller(total, ARMACCEL_MAX_DATA);
          spi_frame(NULL, staging, held);
          total -= held;
          at = 0;
        }
        part = smaller(left, held - at);
        memcpy(to, staging + at, part);
        at += part;
      }
      to += part;
      left -= part;
    }
  }
  return fast_close(ARMACCEL_OP_SECRET);
}

uint8_t armaccel_crypto_result(uint8_t ticket, const armaccel_output_t *outputs, uint8_t count)
{
  unsigned total = ARMACCEL_RESULT_HEADER, fetched, at = ARMACCEL_RESULT_HEADER;
  uint8_t status;

  for (uint8_t i = 0; i < count; i++) total += outputs[i].size;
  fetched = smaller(total, ARMACCEL_MAX_DATA);
  if (!chip_idle && !armaccel_sync()) return ARMACCEL_JOB_NONE;
  if (chip_fast) {
    bool ok = false;

    for (uint8_t tries = FAST_JOB_TRIES; !ok && tries--;)
      ok = fast_fetch(ticket, outputs, count, total - ARMACCEL_RESULT_HEADER, &status);
    wipe(staging, fetched);
    if (ok) return status;
  }
  status = fetch_chunk(ticket, 0, fetched) ? job_status(staging, ticket) : ARMACCEL_JOB_LOST;
  for (; status == ARMACCEL_JOB_OK && count; outputs++, count--) {
    uint8_t *to = outputs->data;
    size_t left = outputs->size;

    while (left) {
      unsigned part;

      if (at == ARMACCEL_MAX_DATA) {
        unsigned size = smaller(total - fetched, ARMACCEL_MAX_DATA);

        if (!fetch_chunk(ticket, fetched, size)) {
          status = ARMACCEL_JOB_LOST;
          break;
        }
        fetched += size;
        at = 0;
      }
      part = smaller(left, ARMACCEL_MAX_DATA - at);
      memcpy(to, staging + at, part);
      at += part;
      to += part;
      left -= part;
    }
  }
  wipe(staging, sizeof staging);
  return status;
}

static bool still_waiting(wait_t *wait)
{
  if (CLOCK_SECONDS == wait->second) return true;
  wait->second = CLOCK_SECONDS;
  return ++wait->seconds <= CALL_SECONDS;
}

uint8_t armaccel_call(uint8_t function, const armaccel_input_t *inputs, uint8_t input_count,
                      const armaccel_output_t *outputs, uint8_t output_count)
{
  wait_t wait = {CLOCK_SECONDS, 0};
  uint8_t status, ticket = armaccel_crypto(function, inputs, input_count);

  if (!ticket) return ARMACCEL_JOB_NOT_SENT;
  while (!(status = armaccel_crypto_result(ticket, outputs, output_count)))
    if (!still_waiting(&wait)) return ARMACCEL_JOB_TIMEOUT;
  return status;
}

bool armaccel_random(void *out, size_t size)
{
  uint8_t *to = out;

  while (size) {
    unsigned part = smaller(size, ARMACCEL_BULK_MAX);
    uint8_t length[2];
    const armaccel_input_t input = {length, sizeof length};
    const armaccel_output_t output = {to, part};

    put16(length, part);
    if (armaccel_call(ARMACCEL_RANDOM, &input, 1, &output, 1) != ARMACCEL_JOB_OK) return false;
    to += part;
    size -= part;
  }
  return true;
}

static bool pool_copy(uint8_t op, unsigned offset, uint8_t *data, size_t size)
{
  if (offset > ARMACCEL_POOL_BORROWED_SIZE || size > ARMACCEL_POOL_BORROWED_SIZE - offset) return false;
  while (size) {
    unsigned part = smaller(size, chip_fast ? ARMACCEL_POOL_BORROWED_SIZE : ARMACCEL_MAX_DATA);
    uint8_t cdb[COMMAND_SIZE] = {op};
    uint8_t tries = COPY_TRIES;

    put16(cdb + COMMAND_OFFSET, offset);
    while (!armaccel_command(cdb, op == ARMACCEL_OP_READ, data, part))
      if (!--tries) return false;
    offset += part;
    data += part;
    size -= part;
  }
  return true;
}

bool armaccel_write(unsigned offset, const void *data, size_t size)
{ return pool_copy(ARMACCEL_OP_WRITE, offset, (uint8_t *)data, size); }

bool armaccel_read(unsigned offset, void *data, size_t size)
{ return pool_copy(ARMACCEL_OP_READ, offset, data, size); }

bool armaccel_run(unsigned entry, unsigned argument)
{
  uint8_t cdb[COMMAND_SIZE] = {ARMACCEL_OP_RUN};

  if (entry >= ARMACCEL_POOL_BORROWED_SIZE || argument >= ARMACCEL_POOL_BORROWED_SIZE) return false;
  put16(cdb + COMMAND_OFFSET, entry);
  put16(cdb + COMMAND_TOTAL, argument);
  run_tag = cdb[COMMAND_TAG] = next_tag();
  return armaccel_command(cdb, false, NULL, 0);
}

uint8_t armaccel_run_result(uint32_t *value)
{
  uint8_t reply[ARMACCEL_RESULT_HEADER + sizeof *value];
  uint8_t status = job_result(run_tag, reply, sizeof reply);

  if (status == ARMACCEL_JOB_OK && value) memcpy(value, reply + ARMACCEL_RESULT_HEADER, sizeof *value);
  return status;
}

uint8_t armaccel_run_wait(uint32_t *value)
{
  wait_t wait = {CLOCK_SECONDS, 0};
  uint8_t status;

  while (!(status = armaccel_run_result(value)))
    if (!still_waiting(&wait)) return ARMACCEL_JOB_TIMEOUT;
  return status;
}

bool armaccel_adc(uint8_t input, uint8_t average, uint8_t count)
{
  uint8_t cdb[COMMAND_SIZE] = {ARMACCEL_OP_ADC};
  uint8_t request[] = {input, average, count, 0};

  run_tag = cdb[COMMAND_TAG] = next_tag();
  return armaccel_command(cdb, false, request, sizeof request);
}

uint8_t armaccel_adc_result(uint16_t *samples, uint8_t count)
{
  uint8_t status = job_result(run_tag, staging, ARMACCEL_RESULT_HEADER + count * sizeof *samples);

  if (status == ARMACCEL_JOB_OK) memcpy(samples, staging + ARMACCEL_RESULT_HEADER, count * sizeof *samples);
  return status;
}
