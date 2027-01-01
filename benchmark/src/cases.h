#ifndef CASES_H
#define CASES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESSAGE_SIZE 2048
#define SCRATCH_SIZE 6292
#define OUTPUT_SIZE (MESSAGE_SIZE + 16)

typedef struct {
  const char *name;
  bool (*run)(uint8_t option);
  uint8_t option;
  uint16_t output_size;
} case_t;

typedef struct {
  const char *name;
  const case_t *cases;
  uint8_t count;
  bool random;
} group_t;

#define GROUPS 4
#define CASE_COUNT(cases) (sizeof(cases) / sizeof((cases)[0]))

extern const group_t hash_group, aes_group, public_key_group, post_quantum_group;

extern uint8_t message[MESSAGE_SIZE];
extern uint8_t output[OUTPUT_SIZE];
extern uint8_t key[48];
extern uint8_t scratch[SCRATCH_SIZE];

#endif
