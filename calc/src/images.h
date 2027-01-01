#ifndef IMAGES_H
#define IMAGES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  const uint8_t *(*block)(uint16_t number, unsigned *size);
  uint16_t blocks;
} image_t;

bool python_image(image_t *image);
void armaccel_image(image_t *image);
bool armaccel_matches(const uint8_t *data, unsigned offset, unsigned size);
unsigned armaccel_size(void);

#endif
