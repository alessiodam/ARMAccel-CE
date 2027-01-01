#ifndef MANDELBROT_TYPES_H
#define MANDELBROT_TYPES_H

#include <stdint.h>

#define MANDEL_WIDTH 160
#define MANDEL_ITERATIONS 64

typedef struct {
  int32_t x, y, step, width;
  uint8_t out[MANDEL_WIDTH];
} mandel_t;

#endif
