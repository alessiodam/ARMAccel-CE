#ifndef IMAGES_H
#define IMAGES_H

#include <stdint.h>

typedef struct {
  const uint8_t *data;
  unsigned size;
  const uint8_t *version;
} image_t;

// Loads once at startup. Returns NULL on success or a message for the user.
const char *load_image(image_t *image);

// Deletes the ARMFW AppVar from RAM or the archive.
void delete_firmware(void);

#endif
