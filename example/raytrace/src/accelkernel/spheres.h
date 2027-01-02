#ifndef SPHERES_H
#define SPHERES_H

#include <stdint.h>

#define ROUNDED(x) ((int32_t)((x) < 0 ? (x) - 0.5 : (x) + 0.5))
#define FIXED(x) ROUNDED((x) * 4096.0)
#define UNIT(x) ROUNDED((x) * 16384.0)
#define BALL(x, y, z, r, red, green, blue, kind)                                                                       \
  {{FIXED(x), FIXED(y), FIXED(z)}, FIXED(r), FIXED(1.0 / (r)), {FIXED(red), FIXED(green), FIXED(blue)}, kind}

typedef struct {
  int32_t x, y, z;
} vec_t;

typedef enum { GLOWING, PLASTIC, METAL, GLASS } kind_t;

typedef struct {
  vec_t center;
  int32_t radius, inverse_radius;
  vec_t color;
  uint8_t kind;
} sphere_t;

#define LIGHTS 3

static const sphere_t spheres[] = {
    BALL(-2.5, 2.1, -2.0, 0.13, 1.6, 0.75, 0.3, GLOWING),
    BALL(2.9, 1.5, -2.2, 0.13, 0.2, 1.0, 1.5, GLOWING),
    BALL(0.6, 2.9, 1.6, 0.13, 1.3, 0.3, 1.5, GLOWING),
    BALL(-1.75, -0.2, -1.5, 0.8, 0.93, 1.0, 0.97, GLASS),
    BALL(1.9, -0.3, -1.1, 0.7, 1.0, 0.68, 0.25, METAL),
    BALL(0.25, -0.68, -2.4, 0.32, 0.95, 0.12, 0.2, PLASTIC),
    BALL(-3.3, -0.55, 0.9, 0.45, 0.2, 0.85, 0.5, PLASTIC),
    BALL(3.5, -0.45, 1.2, 0.55, 0.3, 0.35, 1.0, PLASTIC),
    BALL(0.95, -0.78, -3.0, 0.22, 0.95, 1.0, 1.0, GLASS),
    BALL(0, 0.45, 0.6, 1.15, 0.88, 0.9, 0.95, METAL),
    BALL(1.690, 1.070, 1.053, 0.17, 1.00, 0.15, 0.15, PLASTIC),
    BALL(1.237, 1.131, 1.837, 0.17, 1.00, 0.57, 0.15, PLASTIC),
    BALL(0.453, 1.008, 2.290, 0.17, 1.00, 1.00, 0.15, PLASTIC),
    BALL(-0.453, 0.737, 2.290, 0.17, 0.57, 1.00, 0.15, PLASTIC),
    BALL(-1.237, 0.388, 1.837, 0.17, 0.15, 1.00, 0.15, PLASTIC),
    BALL(-1.690, 0.056, 1.053, 0.17, 0.15, 1.00, 0.57, PLASTIC),
    BALL(-1.690, -0.170, 0.147, 0.17, 0.15, 1.00, 1.00, PLASTIC),
    BALL(-1.237, -0.231, -0.637, 0.17, 0.15, 0.57, 1.00, PLASTIC),
    BALL(-0.453, -0.108, -1.090, 0.17, 0.15, 0.15, 1.00, PLASTIC),
    BALL(0.453, 0.163, -1.090, 0.17, 0.57, 0.15, 1.00, PLASTIC),
    BALL(1.237, 0.512, -0.637, 0.17, 1.00, 0.15, 1.00, PLASTIC),
    BALL(1.690, 0.844, 0.147, 0.17, 1.00, 0.15, 0.57, PLASTIC),
};

#define GROUP 9
#define GROUP_RADIUS FIXED(2.1)
#define SPHERES (sizeof spheres / sizeof *spheres)

#endif
