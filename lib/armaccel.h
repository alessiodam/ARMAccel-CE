#ifndef ARMACCEL_H
#define ARMACCEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "armaccel_proto.h"

#define ARMACCEL_OK 0
#define ARMACCEL_NO_COPROCESSOR 1
#define ARMACCEL_UNKNOWN_OS 2
#define ARMACCEL_NO_FIRMWARE 3
#define ARMACCEL_NO_ANSWER 4

typedef struct {
  const void *data;
  size_t size;
} armaccel_input_t;

typedef struct {
  void *data;
  size_t size;
} armaccel_output_t;

typedef struct {
  uint8_t kind, buffered;
  uint32_t size;
  uint8_t state[200];
  uint8_t buffer[136];
} armaccel_hash_t;

typedef struct {
  const uint8_t *key;
  size_t key_size;
  const uint8_t *nonce;
  const void *aad;
  size_t aad_size;
} armaccel_gcm_t;

uint8_t armaccel_init(void);
void armaccel_cleanup(void);
const char *armaccel_strerror(uint8_t result);

uint8_t armaccel_crypto(uint8_t function, const armaccel_input_t *inputs, uint8_t count);
uint8_t armaccel_crypto_result(uint8_t ticket, const armaccel_output_t *outputs, uint8_t count);
uint8_t armaccel_call(uint8_t function, const armaccel_input_t *inputs, uint8_t input_count,
                      const armaccel_output_t *outputs, uint8_t output_count);

bool armaccel_random(void *out, size_t size);

bool armaccel_hash_init(armaccel_hash_t *hash, uint8_t kind);
bool armaccel_hash_update(armaccel_hash_t *hash, const void *data, size_t size);
bool armaccel_hash_final(armaccel_hash_t *hash, uint8_t *digest);
bool armaccel_hmac(uint8_t kind, const void *key, size_t key_size, const void *data, size_t size, uint8_t *mac);

bool armaccel_gcm_encrypt(const armaccel_gcm_t *gcm, const void *in, void *out, size_t size, uint8_t tag[16]);
bool armaccel_gcm_decrypt(const armaccel_gcm_t *gcm, const void *in, void *out, size_t size, const uint8_t tag[16]);

bool armaccel_write(unsigned offset, const void *data, size_t size);
bool armaccel_read(unsigned offset, void *data, size_t size);
bool armaccel_run(unsigned entry, unsigned argument);
uint8_t armaccel_run_result(uint32_t *value);
uint8_t armaccel_run_wait(uint32_t *value);

bool armaccel_op(uint8_t op, bool in, void *data, size_t size);

// Extends kernel memory to ARMACCEL_POOL_BORROWED_SIZE until the next crypto job takes the upper part back.
static inline bool armaccel_borrow(void)
{ return armaccel_op(ARMACCEL_OP_BORROW, false, NULL, 0); }

bool armaccel_adc(uint8_t input, uint8_t average, uint8_t count);
uint8_t armaccel_adc_result(uint16_t *samples, uint8_t count);

bool armaccel_supported(void);
uint8_t armaccel_open_any(void);
void armaccel_close(void);
uint8_t armaccel_sync(void);
bool armaccel_command(const uint8_t cdb[10], bool in, void *data, size_t size);
bool armaccel_enter_bootloader(void);

#endif
