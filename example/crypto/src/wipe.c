#include "wipe.h"
#include <stdint.h>

void wipe(void *data, size_t size)
{
  volatile uint8_t *at = data;

  while (size--) *at++ = 0;
}
