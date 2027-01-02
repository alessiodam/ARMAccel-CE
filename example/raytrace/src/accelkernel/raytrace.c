#include "scene.h"
#include <stddef.h>

void *memcpy(void *to, const void *from, size_t size)
{
  uint8_t *out = to;
  const uint8_t *in = from;

  while (size--) *out++ = *in++;
  return to;
}

uint32_t kernel(band_t *band)
{
  uint16_t *pixel = band->pixels;

  for (unsigned row = 0; row < BAND_ROWS; row++)
    for (unsigned column = 0; column < IMAGE_WIDTH; column++) *pixel++ = render_pixel(column, band->first_row + row);
  return BAND_ROWS;
}
