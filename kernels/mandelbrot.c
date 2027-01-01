#include "mandelbrot_types.h"

#define ONE_BITS 12
#define ESCAPE (4 << ONE_BITS)

uint32_t kernel(void *argument)
{
  mandel_t *m = argument;
  uint32_t total = 0;

  for (int32_t i = 0; i < m->width; i++) {
    int32_t cx = m->x + i * m->step, x = 0, y = 0;
    uint8_t n = 0;

    for (; n < MANDEL_ITERATIONS; n++) {
      int32_t xx = (x * x) >> ONE_BITS, yy = (y * y) >> ONE_BITS;
      if (xx + yy > ESCAPE) break;
      y = ((x * y) >> (ONE_BITS - 1)) + m->y;
      x = xx - yy + cx;
    }
    m->out[i] = n;
    total += n;
  }
  return total;
}
