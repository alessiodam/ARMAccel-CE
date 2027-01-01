#ifndef MEASURE_H
#define MEASURE_H

#include "cases.h"

#define EZ80 0
#define ARM 1
#define CHIPS 2

typedef struct {
  const case_t *test;
  uint32_t us[CHIPS];
  bool done, ok;
} result_t;

void measure(const case_t *test, bool has_arm, result_t *result);
bool prepare_random(void);

#endif
