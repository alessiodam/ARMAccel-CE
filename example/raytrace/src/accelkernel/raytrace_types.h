#ifndef RAYTRACE_TYPES_H
#define RAYTRACE_TYPES_H

#include <stdint.h>

#define IMAGE_WIDTH 320
#define IMAGE_HEIGHT 240
#define BAND_ROWS 16

typedef struct {
  uint32_t first_row;
  uint16_t pixels[BAND_ROWS * IMAGE_WIDTH];
} band_t;

#endif
