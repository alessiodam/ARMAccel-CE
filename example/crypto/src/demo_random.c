#include "demo_random.h"
#include <stdint.h>
#include <stdlib.h>
#include <sys/rtc.h>

void demo_random_not_secure(void *to, size_t size)
{
  static bool seeded;
  uint8_t *at = to;

  if (!seeded) srand(rtc_Time());
  seeded = true;
  while (size--) *at++ = (uint8_t)rand();
}
