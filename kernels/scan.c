#include <stdint.h>

// Returns every bit that is set in the crypto area, then fills the area. For test/device.
typedef struct {
  uint32_t from, size, fill;
} scan_t;

#ifdef __arm__
uint32_t kernel(const scan_t *scan)
{
  volatile uint32_t *at = (volatile uint32_t *)scan->from;
  uint32_t found = 0;

  for (uint32_t left = scan->size / sizeof *at; left; left--) {
    found |= *at;
    *at++ = scan->fill;
  }
  return found;
}
#endif
