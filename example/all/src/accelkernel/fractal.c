// Runs on the ARM chip. Draws a part of the Mandelbrot set into job->pixels.

#include "fractal_types.h"

#define ESCAPE ((int64_t)4 << FRACTAL_ONE_BITS)

// The product has twice as many bits after the point, so shift half of them away.
static int32_t multiply(int32_t a, int32_t b)
{ return (int32_t)((int64_t)a * b >> FRACTAL_ONE_BITS); }

// Repeats z = z * z + c until z is further than 2 from zero. The number of rounds becomes the color.
static uint8_t rounds_until_escape(int32_t cx, int32_t cy)
{
  int32_t x = 0, y = 0;
  uint8_t round = 0;

  for (; round < FRACTAL_ROUNDS; round++) {
    int32_t xx = multiply(x, x), yy = multiply(y, y);

    if ((int64_t)xx + yy > ESCAPE) break;
    y = 2 * multiply(x, y) + cy;
    x = xx - yy + cx;
  }
  return round;
}

// Every kernel starts at a function called kernel.
uint32_t kernel(fractal_t *job)
{
  uint32_t total = 0;
  uint8_t *pixel = job->pixels;

  for (int32_t row = 0; row < FRACTAL_HEIGHT; row++)
    for (int32_t column = 0; column < FRACTAL_WIDTH; column++) {
      uint8_t rounds =
          rounds_until_escape(job->view.left + column * job->view.step, job->view.top + row * job->view.step);

      *pixel++ = FRACTAL_FIRST_COLOR + rounds;
      total += rounds;
    }
  return total;
}
