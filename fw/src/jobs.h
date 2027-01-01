#ifndef ARMACCEL_JOBS_H
#define ARMACCEL_JOBS_H

#include <stdbool.h>
#include <stdint.h>

void job_queue_kernel(unsigned entry, unsigned argument, uint8_t tag);
void job_queue_adc(const uint8_t *request, uint8_t tag);
void job_queue_crypto(uint8_t function, unsigned size, uint8_t tag);
void job_run_queued(void);

void job_read_result(uint8_t *to, unsigned length);
void jobs_forget(void);
void pool_borrow(void);
bool pool_lost(void);
unsigned pool_size(void);
uint32_t job_cycles(void);

bool crypto_load(unsigned offset, const uint8_t *from, unsigned length);
bool crypto_is_result(uint8_t tag);
void crypto_read_result(uint8_t *to, unsigned offset, unsigned length);
void crypto_forget_read(unsigned end);

uint8_t adc_sample(uint8_t input, uint8_t average, unsigned count, uint16_t *out);

#endif
