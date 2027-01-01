// The data that the eZ80 program and the ARM kernel share. Only use types with a fixed size here: an int is 3 bytes
// on the eZ80 and 4 bytes on the ARM.

#ifndef FRACTAL_TYPES_H
#define FRACTAL_TYPES_H

#include <stdint.h>

#define FRACTAL_WIDTH 120
#define FRACTAL_HEIGHT 76
#define FRACTAL_PIXELS (FRACTAL_WIDTH * FRACTAL_HEIGHT)
// The chip has no hardware for floating point. Numbers are 32-bit integers that count in steps of 1 / 2^24.
#define FRACTAL_ONE_BITS 24
#define FRACTAL_ROUNDS 64
// The pixels are palette colors. CEUI uses the ones below this.
#define FRACTAL_FIRST_COLOR 16

typedef struct {
  int32_t left, top, step;
} fractal_view_t;

typedef struct {
  // In: which part of the fractal to draw.
  fractal_view_t view;
  // Out: the picture. The program does not send this part, it only reads it back.
  uint8_t pixels[FRACTAL_PIXELS];
} fractal_t;

#endif
