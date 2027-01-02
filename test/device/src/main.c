#include "../../../fw/build/mandelbrot.h"
#include "../../../fw/build/scan.h"
#include "../../../kernels/mandelbrot.c"
#include "../../../kernels/scan.c"
#include <armaccel.h>
#include <fileioc.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/info.h>
#include <ti/screen.h>
#include <time.h>

typedef struct {
  uint8_t function, status;
  uint16_t input, output;
} case_t;

#include "cases.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define PARAM_AT ((sizeof mandelbrot + 3) & ~3u)
#define UPPER ARMACCEL_POOL_SIZE
#define SCAN_AT ((sizeof scan + 3) & ~3u)
#define PAGE 7
#define RESULTS "ARMCHECK"
#define LINE 48
#define MOST_TESTS 256

static const char *const functions[] = {"",
                                        "X25519",
                                        "SHA256",
                                        "SHA512",
                                        "Keccak absorb",
                                        "Keccak squeeze",
                                        "PBKDF2",
                                        "AES",
                                        "RSA",
                                        "P256 public",
                                        "P256 secret",
                                        "P256 sign",
                                        "P256 verify",
                                        "P384 public",
                                        "P384 secret",
                                        "P384 sign",
                                        "P384 verify",
                                        "KEM512 keys",
                                        "KEM512 enc",
                                        "KEM512 dec",
                                        "KEM768 keys",
                                        "KEM768 enc",
                                        "KEM768 dec",
                                        "DSA44 keys",
                                        "DSA44 sign",
                                        "DSA44 verify"};
static uint8_t input[4096], output[4096], expected[4096];
static const uint16_t *next = indices;
static const char *names[MOST_TESTS];
static bool passed[MOST_TESTS];
static unsigned took[MOST_TESTS];
static unsigned tests, failures, startup;
static clock_t began;
static uint8_t status, info[ARMACCEL_INFO_SIZE + ARMACCEL_RELEASE_SIZE];
static char report[(MOST_TESTS + 4) * LINE];
_Static_assert(COUNT(cases) + 64 <= MOST_TESTS, "Too many tests");

static void text(uint8_t row, const char *s)
{
  os_SetCursorPos(row, 0);
  os_PutStrLine(s);
}

static void number(unsigned n)
{
  char s[4] = {0};
  char *p = s + 3;
  do {
    *--p = '0' + n % 10;
    n /= 10;
  } while (n);
  os_PutStrLine(p);
}

static unsigned since(clock_t from)
{ return (unsigned)((uint32_t)(clock() - from) * 1000 / CLOCKS_PER_SEC); }

static bool save(const char *stage)
{
  const system_info_t *os = os_GetSystemInfo();
  char *at = report;
  uint8_t file;
  bool ok;

  at += sprintf(at, "%s: %u of %u passed\n", stage, tests - failures, tests);
  at += sprintf(at, "OS %u.%u.%u.%u, init %u in %u ms\nInfo", os->osMajorVersion, os->osMinorVersion,
                os->osRevisionVersion, os->osBuildVersion, status, startup);
  for (uint8_t i = 0; i < sizeof info; i++) at += sprintf(at, " %u", info[i]);
  *at++ = '\n';
  for (unsigned i = 0; i < tests; i++)
    at += sprintf(at, "%u %s %s %u ms\n", i + 1, passed[i] ? "OK" : "FAIL", names[i], took[i]);
  file = ti_Open(RESULTS, "w");
  ok = file && ti_Write(report, at - report, 1, file) == 1 && ti_SetArchiveStatus(true, file);
  if (file) ti_Close(file);
  return ok;
}

static void start(const char *name)
{
  names[tests] = name;
  text(2, "                        ");
  text(2, "Test ");
  number(tests + 1);
  os_PutStrLine("  ");
  os_PutStrLine(name);
  began = clock();
}

static void finish(bool ok)
{
  took[tests] = since(began);
  passed[tests++] = ok;
  if (!ok) {
    failures++;
    text(5, "Last failure             ");
    text(6, "                        ");
    text(6, names[tests - 1]);
  }
  text(4, "Failures ");
  number(failures);
}

static void unpack(uint8_t *to, unsigned size)
{
  for (unsigned i = 0; i < size; i += 32) memcpy(to + i, blocks + (unsigned)*next++ * 32, 32);
}

static void crypto(void)
{
  for (unsigned i = 0; i < COUNT(cases); i++) {
    const case_t *c = &cases[i];
    start(functions[c->function]);
    unpack(input, c->input);
    unpack(expected, c->output);
    const armaccel_input_t in = {input, c->input};
    const armaccel_output_t out = {output, c->output};
    memset(output, 0xa5, c->output);
    uint8_t result = armaccel_call(c->function, &in, 1, &out, 1);
    finish(result == c->status && !memcmp(output, expected, c->output));
    if (c->function == ARMACCEL_X25519 && c->status == ARMACCEL_JOB_OK) {
      start("One-time result");
      uint8_t ticket = armaccel_crypto(c->function, &in, 1);
      clock_t sent = clock();
      do result = armaccel_crypto_result(ticket, &out, 1);
      while (!result && clock() - sent < 3 * CLOCKS_PER_SEC);
      finish(ticket && result == ARMACCEL_JOB_OK && !memcmp(output, expected, c->output) &&
             armaccel_crypto_result(ticket, &out, 1) == ARMACCEL_JOB_LOST);
    }
  }
}

static void wrappers(void)
{
  uint8_t key[32], nonce[12] = {0}, tag[16];
  static const char *const hashes[] = {"SHA256", "SHA384", "SHA512", "SHA3-256", "SHA3-512"};
  static const char *const mac_names[] = {"HMAC SHA256", "HMAC SHA384", "HMAC SHA512", "HMAC SHA3-256",
                                          "HMAC SHA3-512"};
  for (unsigned i = 0; i < sizeof key; i++) key[i] = i;
  for (unsigned i = 0; i < 513; i++) input[i] = i;
  unsigned offset = 0;
  for (uint8_t i = 0; i < ARMACCEL_HASHES; i++) {
    armaccel_hash_t hash;
    start(hashes[i]);
    finish(armaccel_hash_init(&hash, i) && armaccel_hash_update(&hash, input, 17) &&
           armaccel_hash_update(&hash, input + 17, 496) && armaccel_hash_final(&hash, output) &&
           !memcmp(output, digests + offset, digest_lengths[i]));
    start(mac_names[i]);
    finish(armaccel_hmac(i, key, sizeof key, input, 513, output) && !memcmp(output, macs + offset, digest_lengths[i]));
    offset += digest_lengths[i];
  }
  static const char *const encrypt[] = {"GCM128 seal", "GCM192 seal", "GCM256 seal"};
  static const char *const decrypt[] = {"GCM128 open", "GCM192 open", "GCM256 open"};
  for (uint8_t i = 0; i < 3; i++) {
    const armaccel_gcm_t gcm = {key, 16u + i * 8u, nonce, "ARMAccel", 8};
    const uint8_t *ciphertext = sealed + i * 529u;
    start(encrypt[i]);
    finish(armaccel_gcm_encrypt(&gcm, input, output, 513, tag) && !memcmp(output, ciphertext, 513) &&
           !memcmp(tag, ciphertext + 513, 16));
    start(decrypt[i]);
    finish(armaccel_gcm_decrypt(&gcm, ciphertext, output, 513, ciphertext + 513) && !memcmp(input, output, 513));
    start("GCM bad tag");
    memcpy(tag, ciphertext + 513, 16);
    tag[0] ^= 1;
    finish(!armaccel_gcm_decrypt(&gcm, ciphertext, output, 513, tag));
  }
}

static bool echo(void)
{
  for (unsigned round = 0; round < 32; round++) {
    for (unsigned i = 0; i < 512; i++) input[i] = i * 7 + round + (i >> 8);
    if (!armaccel_op(ARMACCEL_OP_ECHO, false, input, 512) || !armaccel_op(ARMACCEL_OP_ECHO, true, output, 512) ||
        memcmp(input, output, 512))
      return false;
  }
  return true;
}

static bool memory(unsigned size)
{
  for (unsigned at = 0; at < size; at += sizeof input) {
    for (unsigned i = 0; i < sizeof input; i++) input[i] = i * 31 + ((at + i) >> 8);
    if (!armaccel_write(at, input, sizeof input)) return false;
  }
  for (unsigned at = 0; at < size; at += sizeof input) {
    if (!armaccel_read(at, output, sizeof output)) return false;
    for (unsigned i = 0; i < sizeof output; i++)
      if (output[i] != (uint8_t)(i * 31 + ((at + i) >> 8))) return false;
  }
  return true;
}

static bool compute(unsigned param_at)
{
  static mandel_t local, remote;
  uint32_t result;
  local = remote = (mandel_t){.x = -8192, .y = 400, .step = 77, .width = MANDEL_WIDTH};
  uint32_t total = kernel(&local);
  return armaccel_write(0, mandelbrot, sizeof mandelbrot) && armaccel_write(param_at, &remote, sizeof remote) &&
         armaccel_run(0, param_at) && armaccel_run_wait(&result) == ARMACCEL_JOB_OK &&
         armaccel_read(param_at, &remote, sizeof remote) && result == total && !memcmp(&local, &remote, sizeof local);
}

static uint8_t hash_block(void)
{
  static const uint8_t state[32] = {0}, block[64] = {0};
  const armaccel_input_t in[] = {{state, sizeof state}, {block, sizeof block}};
  const armaccel_output_t out = {output, 32};
  return armaccel_call(ARMACCEL_SHA256_BLOCKS, in, 2, &out, 1);
}

// The crypto area, and transfers that cross into it, are refused without a loan.
static bool upper_closed(void)
{
  uint8_t byte = 1;
  return !armaccel_read(UPPER, &byte, 1) && !armaccel_write(UPPER, &byte, 1) && !armaccel_write(UPPER - 1, input, 2) &&
         !armaccel_write(0x10000, &byte, 1) && !armaccel_read(0x10000, &byte, 1) && !armaccel_run(0x10000, 0) &&
         !armaccel_run(0, 0x10000) && armaccel_read(UPPER - 1, &byte, 1);
}

static bool upper_is(uint8_t value)
{
  for (unsigned at = UPPER; at < ARMACCEL_POOL_BORROWED_SIZE; at += sizeof output) {
    if (!armaccel_read(at, output, sizeof output)) return false;
    for (unsigned i = 0; i < sizeof output; i++)
      if (output[i] != value) return false;
  }
  return true;
}

static bool borrow_limits(void)
{
  uint8_t byte = 0;
  return armaccel_borrow() && !armaccel_write(ARMACCEL_POOL_BORROWED_SIZE, &byte, 1) &&
         !armaccel_write(ARMACCEL_POOL_BORROWED_SIZE - 1, input, 2) &&
         !armaccel_read(ARMACCEL_POOL_BORROWED_SIZE, &byte, 1) && !armaccel_run(0, ARMACCEL_POOL_BORROWED_SIZE);
}

// Crypto takes the memory back in the middle of an upload. The rest of the upload has to fail.
static bool evicted_upload(void)
{
  uint8_t low = 0x3c, got = 0;
  memset(input, 0xa5, sizeof input);
  return armaccel_borrow() && armaccel_write(0, &low, 1) && armaccel_write(UPPER, input, 512) &&
         hash_block() == ARMACCEL_JOB_OK && !armaccel_write(UPPER + 512, input, 512) && upper_closed() &&
         !armaccel_run(0, 0) && armaccel_read(0, &got, 1) && got == low && armaccel_borrow() && upper_is(0);
}

// Crypto runs after a kernel, before the program reads its output.
static bool evicted_output(void)
{
  mandel_t row;
  return armaccel_borrow() && compute(UPPER) && hash_block() == ARMACCEL_JOB_OK &&
         !armaccel_read(UPPER, &row, sizeof row) && !armaccel_run(0, UPPER) && armaccel_borrow() && compute(UPPER);
}

// Borrowing drops a crypto result that nobody read, and never shows it to the kernel.
static bool borrow_over_crypto(void)
{
  static const uint8_t message[96] = {1};
  const armaccel_input_t in = {message, sizeof message};
  const armaccel_output_t out = {output, 32};
  uint8_t ticket = armaccel_crypto(ARMACCEL_SHA256_BLOCKS, &in, 1);
  return ticket && armaccel_borrow() && upper_is(0) && armaccel_crypto_result(ticket, &out, 1) == ARMACCEL_JOB_LOST &&
         hash_block() == ARMACCEL_JOB_OK;
}

// Closing the chip ends the loan, also one that crypto took back.
static bool borrow_closed(void)
{
  if (!armaccel_borrow() || hash_block() != ARMACCEL_JOB_OK || armaccel_run(0, 0)) return false;
  armaccel_cleanup();
  return armaccel_init() == ARMACCEL_OK && upper_closed() && compute(PARAM_AT);
}

// Reads the crypto area with a kernel, then fills it.
static bool scan_area(uint32_t *found, uint32_t fill)
{
  const scan_t job = {ARMACCEL_CRYPTO_AREA, ARMACCEL_CRYPTO_AREA_SIZE, fill};
  return armaccel_write(0, scan, sizeof scan) && armaccel_write(SCAN_AT, &job, sizeof job) &&
         armaccel_run(0, SCAN_AT) && armaccel_run_wait(found) == ARMACCEL_JOB_OK;
}

// The start of an upload that never finishes.
static bool partial_upload(void)
{
  uint8_t cdb[10] = {ARMACCEL_OP_CRYPTO, ARMACCEL_SHA256_BLOCKS};
  memset(input, 0xa5, 512);
  return armaccel_command(cdb, false, input, 512);
}

static bool scan_after_upload(void)
{
  uint32_t found = 1;
  return partial_upload() && scan_area(&found, 0) && !found;
}

static bool scan_after_result(void)
{
  uint32_t found = 1;
  memset(input, 0xa5, 96);
  const armaccel_input_t in = {input, 96};
  const armaccel_output_t out = {output, 32};
  uint8_t ticket = armaccel_crypto(ARMACCEL_SHA256_BLOCKS, &in, 1);
  return ticket && scan_area(&found, 0) && !found && armaccel_crypto_result(ticket, &out, 1) == ARMACCEL_JOB_LOST;
}

// Without crypto in between, the area keeps what a kernel left. Borrowing still hands it over zeroed.
static bool scratch_kept(void)
{
  uint32_t found = 0;
  bool ok = scan_area(&found, 0xffffffff) && scan_area(&found, 0xffffffff) && found == 0xffffffff &&
            armaccel_borrow() && upper_is(0);
  // End the loan, or the next crypto job makes the chip refuse kernels.
  armaccel_cleanup();
  return armaccel_init() == ARMACCEL_OK && ok;
}

// One case of every function, each with the area full of a kernel's data. ML-DSA cannot run after a kernel write.
static bool crypto_after_scratch(void)
{
  uint32_t found, done = 0;
  next = indices;
  for (unsigned i = 0; i < COUNT(cases); i++) {
    const case_t *c = &cases[i];
    unpack(input, c->input);
    unpack(expected, c->output);
    if (done >> c->function & 1 || c->function >= ARMACCEL_MLDSA44_KEYGEN || c->status != ARMACCEL_JOB_OK) continue;
    done |= 1ul << c->function;
    const armaccel_input_t in = {input, c->input};
    const armaccel_output_t out = {output, c->output};
    if (!scan_area(&found, 0xffffffff) || armaccel_call(c->function, &in, 1, &out, 1) != ARMACCEL_JOB_OK ||
        memcmp(output, expected, c->output))
      return false;
  }
  return done == (1ul << ARMACCEL_MLDSA44_KEYGEN) - 2;
}

static bool random_bytes(void)
{
  unsigned ones = 0;

  if (!armaccel_random(input, sizeof input) || !armaccel_random(output, sizeof output)) return false;
  if (!memcmp(input, output, 16)) return false;
  for (unsigned i = 0; i < sizeof input; i++)
    for (uint8_t byte = input[i]; byte; byte >>= 1) ones += byte & 1;
  return ones > 15800 && ones < 16968 && armaccel_random(input, 1);
}

static bool random_limits(void)
{
  static const uint8_t none[2] = {0, 0}, too_many[2] = {1, 16};
  const armaccel_input_t in[] = {{none, sizeof none}, {too_many, sizeof too_many}};
  const armaccel_output_t out = {output, 32};
  return armaccel_call(ARMACCEL_RANDOM, &in[0], 1, &out, 1) == ARMACCEL_JOB_REJECTED &&
         armaccel_call(ARMACCEL_RANDOM, &in[1], 1, &out, 1) == ARMACCEL_JOB_REJECTED;
}

static bool sensor(uint8_t channel)
{
  uint16_t samples[16];
  if (!armaccel_adc(channel, 4, COUNT(samples))) return false;
  clock_t t = clock();
  uint8_t result;
  do result = armaccel_adc_result(samples, COUNT(samples));
  while (!result && clock() - t < 2 * CLOCKS_PER_SEC);
  if (result != ARMACCEL_JOB_OK) return false;
  for (unsigned i = 0; i < COUNT(samples); i++)
    if (!samples[i] || samples[i] == 65535) return false;
  return true;
}

static bool recovery(void)
{
  static const uint8_t fault[] = {0x00, 0xde, 0x00, 0xde};
  if (!armaccel_write(0, fault, sizeof fault) || !armaccel_run(0, 0)) return false;
  return armaccel_run_wait(NULL) == ARMACCEL_JOB_LOST && echo();
}

static void results(bool saved)
{
  unsigned first = 0;
  while (first < tests && passed[first]) first++;
  if (first == tests) first = 0;
  for (;;) {
    os_ClrHome();
    text(0, failures ? "FAILED " : "PASSED ");
    number(failures ? failures : tests);
    os_PutStrLine(" of ");
    number(tests);
    for (unsigned i = first; i < tests && i < first + PAGE; i++) {
      text(1 + i - first, passed[i] ? "OK   " : "FAIL ");
      number(i + 1);
      os_PutStrLine(" ");
      os_PutStrLine(names[i]);
    }
    text(8, saved ? "Saved " RESULTS : "Cannot save " RESULTS);
    text(9, "UP/DOWN pages  CLEAR end");
    uint8_t k;
    while (!(k = os_GetCSC())) {}
    if (k == sk_Clear) return;
    if (k == sk_Down) first = first + PAGE < tests ? first + PAGE : 0;
    if (k == sk_Up) first = first >= PAGE ? first - PAGE : first ? 0 : (tests - 1) / PAGE * PAGE;
  }
}

int main(void)
{
  os_ClrHome();
  text(0, "ARMCHECK");
  began = clock();
  status = armaccel_init();
  startup = since(began);
  if (status != ARMACCEL_OK) {
    text(2, armaccel_strerror(status));
    save("Not started");
    text(9, "CLEAR to exit");
    while (os_GetCSC() != sk_Clear) {}
    return 0;
  }
  start("Firmware version");
  finish(armaccel_op(ARMACCEL_OP_INFO, true, info, sizeof info) && info[0] == ARMACCEL_VERSION &&
         !memcmp(info + ARMACCEL_INFO_SIZE, expected_version, sizeof expected_version));
  start("Echo 32 KB");
  finish(echo());
  crypto();
  wrappers();
  start("RAM 16 KB");
  finish(memory(ARMACCEL_POOL_SIZE));
  start("Kernel vs eZ80");
  finish(compute(PARAM_AT));
  start("Upper RAM closed");
  finish(upper_closed());
  start("Borrowed RAM 24 KB");
  finish(armaccel_borrow() && memory(ARMACCEL_POOL_BORROWED_SIZE));
  start("Borrow limits");
  finish(borrow_limits());
  start("Borrowed kernel");
  finish(armaccel_borrow() && compute(UPPER) && compute(ARMACCEL_POOL_BORROWED_SIZE - sizeof(mandel_t)));
  start("Crypto mid-upload");
  finish(evicted_upload());
  start("Crypto before read");
  finish(evicted_output());
  start("Borrow over crypto");
  finish(borrow_over_crypto());
  start("Close ends borrow");
  finish(borrow_closed());
  start("Scan after upload");
  finish(scan_after_upload());
  start("Scan after result");
  finish(scan_after_result());
  start("Scratch is kept");
  finish(scratch_kept());
  start("Crypto after scratch");
  finish(crypto_after_scratch());
  start("Random");
  finish(random_bytes());
  start("Random limits");
  finish(random_limits());
  start("IO sensor");
  finish(sensor(ARMACCEL_ADC_IO));
  start("Core sensor");
  finish(sensor(ARMACCEL_ADC_CORE));
  start("Temp sensor");
  finish(sensor(ARMACCEL_ADC_TEMP));
  bool saved = save("Before crash test");
  text(7, "Optional ARM crash test");
  text(8, "ENTER reset ARM and test");
  text(9, "CLEAR skip to results");
  uint8_t k;
  while (os_GetCSC()) {}
  do k = os_GetCSC();
  while (k != sk_Clear && k != sk_Enter);
  if (k == sk_Enter) {
    start("Crash recovery");
    finish(recovery());
    saved = save("Complete");
  }
  armaccel_cleanup();
  results(saved);
  os_ClrHome();
  return 0;
}
