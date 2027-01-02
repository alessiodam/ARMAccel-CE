#ifndef SCENE_H
#define SCENE_H

#include "raytrace_types.h"
#include "spheres.h"

#define ONE_BITS 12
#define ONE FIXED(1)
#define UNIT_BITS 14
#define NEAR FIXED(0.01)
#define FAR FIXED(18)
#define FLOOR SPHERES
#define NOTHING (SPHERES + 1)
#define FLOOR_Y FIXED(-1)
#define MAX_WAITING 6
#define MAX_RAYS 9
#define WEAKEST FIXED(0.03)
#define LIGHT_SIZE FIXED(0.3)
#define LIGHT_POWER (FIXED(7) * 1024)
#define GLOW_POWER FIXED(0.011)
#define SUN_Y UNIT(0.17)
#define SUN_RADIUS UNIT(0.29)
#define GLASS_BEND UNIT(1 / 1.5)

typedef struct {
  vec_t origin, direction, weight;
  uint8_t spread;
} ray_t;

static const vec_t eye = {0, FIXED(0.75), FIXED(-6.6)};
static const vec_t haze = {FIXED(0.3), FIXED(0.04), FIXED(0.24)};
static const uint8_t dither[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

static int32_t square_root(uint32_t value)
{
  uint32_t root = 0, bit = (uint32_t)1 << 30;

  while (bit > value) bit >>= 2;
  for (; bit; bit >>= 2) {
    uint32_t trial = root + bit;

    root >>= 1;
    if (value >= trial) {
      value -= trial;
      root += bit;
    }
  }
  return (int32_t)root;
}

static int32_t size_of(int32_t value)
{ return value < 0 ? -value : value; }

static int32_t dot(const vec_t *a, const vec_t *b)
{ return a->x * b->x + a->y * b->y + a->z * b->z; }

static vec_t between(const vec_t *from, const vec_t *to)
{ return (vec_t){to->x - from->x, to->y - from->y, to->z - from->z}; }

static vec_t along(const vec_t *start, const vec_t *direction, int32_t amount)
{
  return (vec_t){start->x + (direction->x * amount >> UNIT_BITS), start->y + (direction->y * amount >> UNIT_BITS),
                 start->z + (direction->z * amount >> UNIT_BITS)};
}

static vec_t scaled(const vec_t *color, int32_t amount)
{ return (vec_t){color->x * amount >> ONE_BITS, color->y * amount >> ONE_BITS, color->z * amount >> ONE_BITS}; }

static vec_t tinted(const vec_t *a, const vec_t *b)
{ return (vec_t){a->x * b->x >> ONE_BITS, a->y * b->y >> ONE_BITS, a->z * b->z >> ONE_BITS}; }

static void add(vec_t *total, const vec_t *color)
{
  total->x += color->x;
  total->y += color->y;
  total->z += color->z;
}

static vec_t unit(const vec_t *vector)
{
  int32_t length = square_root((uint32_t)dot(vector, vector));

  return (vec_t){vector->x * UNIT(1) / length, vector->y * UNIT(1) / length, vector->z * UNIT(1) / length};
}

static int32_t miss_distance(const vec_t *to, const vec_t *direction, int32_t middle, int32_t limit)
{
  const vec_t start = {0, 0, 0};
  vec_t nearest = along(&start, direction, middle);

  nearest = between(&nearest, to);
  if (size_of(nearest.x) >= limit || size_of(nearest.y) >= limit || size_of(nearest.z) >= limit) return -1;
  return dot(&nearest, &nearest);
}

static uint8_t misses_group(const vec_t *origin, const vec_t *direction, int32_t distance, int32_t radius)
{
  vec_t to = between(origin, &spheres[GROUP].center);
  int32_t middle = dot(&to, direction) >> UNIT_BITS;
  int32_t miss;

  if (middle <= -radius || middle - radius >= distance) return 1;
  miss = miss_distance(&to, direction, middle, radius);
  return miss < 0 || miss >= radius * radius;
}

static uint8_t find_hit(const ray_t *ray, int32_t *distance)
{
  uint8_t found = NOTHING;

  *distance = FAR;
  for (uint8_t i = 0; i < SPHERES; i++) {
    const sphere_t *sphere = &spheres[i];
    vec_t to = between(&ray->origin, &sphere->center);
    int32_t middle = dot(&to, &ray->direction) >> UNIT_BITS;
    int32_t miss, hit;

    if (i == GROUP && misses_group(&ray->origin, &ray->direction, *distance, GROUP_RADIUS)) break;
    if (middle <= 0 || middle - sphere->radius >= *distance) continue;
    miss = miss_distance(&to, &ray->direction, middle, sphere->radius);
    if (miss < 0 || miss >= sphere->radius * sphere->radius) continue;
    hit = middle - square_root((uint32_t)(sphere->radius * sphere->radius - miss));
    if (hit > NEAR && hit < *distance) {
      *distance = hit;
      found = i;
    }
  }
  if (ray->direction.y < 0) {
    int32_t hit = (FLOOR_Y - ray->origin.y) * UNIT(1) / ray->direction.y;

    if (hit > NEAR && hit < *distance) {
      *distance = hit;
      found = FLOOR;
    }
  }
  return found;
}

static int32_t light_left(const vec_t *point, const vec_t *direction, int32_t distance)
{
  int32_t left = ONE;

  for (uint8_t i = LIGHTS; i < SPHERES && left; i++) {
    const sphere_t *sphere = &spheres[i];
    vec_t to = between(point, &sphere->center);
    int32_t middle = dot(&to, direction) >> UNIT_BITS;
    int32_t miss, blur, blocked;

    if (i == GROUP && misses_group(point, direction, distance, GROUP_RADIUS + LIGHT_SIZE)) break;
    if (middle <= 0 || middle >= distance) continue;
    blur = LIGHT_SIZE * middle / distance + 8;
    miss = miss_distance(&to, direction, middle, sphere->radius + blur);
    if (miss < 0) continue;
    miss = square_root((uint32_t)miss);
    blocked = (sphere->radius + blur - miss) * (ONE / 2) / blur;
    if (blocked <= 0) continue;
    if (blocked > ONE) blocked = ONE;
    if (sphere->kind == GLASS) {
      int32_t focus = miss < sphere->radius ? ONE - (miss * sphere->inverse_radius >> ONE_BITS) : 0;

      blocked = (blocked * 3 >> 2) - 2 * (focus * focus >> ONE_BITS);
    }
    left = left * (ONE - blocked) >> ONE_BITS;
  }
  return left;
}

static void add_sky(vec_t *total, const vec_t *direction, const vec_t *weight)
{
  int32_t height = direction->y > 0 ? direction->y : 0;
  int32_t low = UNIT(1) - height;
  int32_t up = height - SUN_Y;
  vec_t color;

  low = low * low >> UNIT_BITS;
  low = low * low >> UNIT_BITS;
  low = low * low >> (2 * UNIT_BITS - ONE_BITS);
  color = scaled(&haze, low);
  color.z += FIXED(0.035);
  if (direction->z > 0) {
    int32_t spread = direction->x * direction->x + up * up;

    if (spread < SUN_RADIUS * SUN_RADIUS) {
      int32_t slit = (SUN_Y + UNIT(0.1) - height) >> 3;

      if (slit <= 0 || (height & 1023) > slit) {
        int32_t warm = (up + SUN_RADIUS) >> 2;

        color = (vec_t){FIXED(1), FIXED(0.04) + (warm * warm >> ONE_BITS) * 3 / 4, FIXED(0.35) - (warm >> 2)};
      }
    } else {
      int32_t halo = FIXED(0.35) - ((spread - SUN_RADIUS * SUN_RADIUS) >> 15);

      if (halo > 0) {
        halo = halo * halo >> ONE_BITS;
        color.x += halo * 2;
        color.z += halo;
      }
      if (height > UNIT(0.05)) {
        uint32_t cell = (uint32_t)((direction->x + UNIT(1)) >> 6) * 7919 + (uint32_t)(height >> 6) * 104729;

        cell ^= cell >> 7;
        cell = cell * 40503 & 0xFFFF;
        if (cell < 160) {
          vec_t star = {FIXED(0.2) + (int32_t)cell * 16, FIXED(0.2) + (int32_t)cell * 16, FIXED(0.9)};

          add(&color, &star);
        }
      }
    }
  }
  color = tinted(&color, weight);
  add(total, &color);
}

static void add_glow(vec_t *total, const ray_t *ray, int32_t distance)
{
  for (uint8_t i = 0; i < LIGHTS; i++) {
    vec_t to = between(&ray->origin, &spheres[i].center);
    int32_t middle = dot(&to, &ray->direction) >> UNIT_BITS;
    int32_t miss, glow;
    vec_t color;

    if (middle <= 0 || middle >= distance) continue;
    miss = miss_distance(&to, &ray->direction, middle, FIXED(1.2));
    if (miss < 0) continue;
    glow = GLOW_POWER * ONE / ((miss >> ONE_BITS) + FIXED(0.02)) - GLOW_POWER * 2 / 3;
    if (glow <= 0) continue;
    color = scaled(&spheres[i].color, glow);
    color = tinted(&color, &ray->weight);
    add(total, &color);
  }
}

static vec_t floor_color(const vec_t *point, int32_t spread, vec_t *neon)
{
  int32_t width = FIXED(0.02) + spread;
  int32_t x = point->x & (ONE - 1), z = point->z & (ONE - 1);
  uint8_t odd = ((point->x >> ONE_BITS) ^ (point->z >> ONE_BITS)) & 1;

  x = x > ONE / 2 ? ONE - x : x;
  z = z > ONE / 2 ? ONE - z : z;
  x = x < z ? x : z;
  *neon = (vec_t){0, 0, 0};
  if (x < width * 2) {
    int32_t power = ONE - x * (ONE / 2) / width;

    if (width > FIXED(0.08)) power = power * FIXED(0.08) / width;

    *neon = scaled(&(vec_t){FIXED(0.9), FIXED(0.08), FIXED(0.8)}, power);
  }
  return odd ? (vec_t){FIXED(0.1), FIXED(0.08), FIXED(0.16)} : (vec_t){FIXED(0.5), FIXED(0.46), FIXED(0.6)};
}

static void add_lights(vec_t *total, const vec_t *point, const vec_t *normal, const vec_t *mirrored, const vec_t *color,
                       const vec_t *weight, int32_t gloss)
{
  vec_t sum = scaled(color, FIXED(0.05));

  for (uint8_t i = 0; i < LIGHTS; i++) {
    vec_t to = between(point, &spheres[i].center), direction, light;
    int32_t facing, squared, distance, power, shine;

    if (dot(&to, normal) <= 0) continue;
    light = (vec_t){to.x >> 2, to.y >> 2, to.z >> 2};
    squared = dot(&light, &light);
    distance = square_root((uint32_t)squared);
    direction = (vec_t){light.x * UNIT(1) / distance, light.y * UNIT(1) / distance, light.z * UNIT(1) / distance};
    facing = dot(&direction, normal) >> UNIT_BITS;
    if (facing <= 0) continue;
    power = light_left(point, &direction, distance << 2);
    if (!power) continue;
    power = (LIGHT_POWER / ((squared >> 10) + 1024)) * power >> ONE_BITS;
    light = scaled(&spheres[i].color, power);
    shine = dot(&direction, mirrored) >> UNIT_BITS;
    if (shine > UNIT(1)) shine = UNIT(1);
    if (shine > 0 && gloss) {
      vec_t spot;

      for (uint8_t j = 0; j < 5; j++) shine = shine * shine >> UNIT_BITS;
      spot = scaled(&light, shine * gloss >> UNIT_BITS);
      add(&sum, &spot);
    }
    light = tinted(&light, color);
    light = scaled(&light, facing >> (UNIT_BITS - ONE_BITS));
    add(&sum, &light);
  }
  sum = tinted(&sum, weight);
  add(total, &sum);
}

static uint8_t is_strong(const vec_t *weight)
{ return weight->x > WEAKEST || weight->y > WEAKEST || weight->z > WEAKEST; }

static void pass_glass(ray_t *ray, const sphere_t *sphere, const vec_t *normal, int32_t facing)
{
  int32_t bent = facing * GLASS_BEND >> UNIT_BITS;
  int32_t inner = square_root((uint32_t)(UNIT(1) * UNIT(1) - GLASS_BEND * GLASS_BEND + bent * bent));
  const vec_t start = {0, 0, 0};
  vec_t inside = along(&start, &ray->direction, GLASS_BEND), out;

  inside = along(&inside, normal, bent - inner);
  ray->origin = along(&ray->origin, &inside, 2 * (sphere->radius * inner >> UNIT_BITS));
  out = between(&sphere->center, &ray->origin);
  out = unit(&out);
  inside = (vec_t){inside.x * 3 / 2, inside.y * 3 / 2, inside.z * 3 / 2};
  inside = along(&inside, &out, facing - inner * 3 / 2);
  ray->direction = unit(&inside);
}

static uint16_t pack(const vec_t *color, unsigned column, unsigned row)
{
  int32_t noise = dither[(row & 3) * 4 + (column & 3)];
  int32_t red = color->x >= ONE ? 1023 : square_root((uint32_t)color->x << 8);
  int32_t green = color->y >= ONE ? 1023 : square_root((uint32_t)color->y << 8);
  int32_t blue = color->z >= ONE ? 1023 : square_root((uint32_t)color->z << 8);

  red = (red + 2 * noise) >> 5;
  green = (green + noise) >> 4;
  blue = (blue + 2 * noise) >> 5;
  if (red > 31) red = 31;
  if (green > 63) green = 63;
  if (blue > 31) blue = 31;
  return (uint16_t)(red << 11 | green << 5 | blue);
}

static uint16_t render_pixel(unsigned column, unsigned row)
{
  ray_t waiting[MAX_WAITING];
  uint8_t count = 1;
  vec_t total = {0, 0, 0};
  vec_t aim = {(2 * (int32_t)column - IMAGE_WIDTH + 1) * 18, (IMAGE_HEIGHT - 1 - 2 * (int32_t)row) * 18 - 900,
               UNIT(0.5)};

  waiting[0] = (ray_t){eye, unit(&aim), {ONE, ONE, ONE}, 8};
  for (uint8_t traced = 0; count && traced < MAX_RAYS; traced++) {
    ray_t ray = waiting[--count], next;
    int32_t distance, facing, edge, mirror;
    uint8_t hit = find_hit(&ray, &distance);
    vec_t normal = {0, UNIT(1), 0}, color;
    const sphere_t *sphere = &spheres[hit < SPHERES ? hit : 0];

    add_glow(&total, &ray, distance);
    if (hit == NOTHING) {
      add_sky(&total, &ray.direction, &ray.weight);
      continue;
    }
    if (hit < LIGHTS) {
      color = tinted(&sphere->color, &ray.weight);
      color = scaled(&color, FIXED(2));
      add(&total, &color);
      continue;
    }
    ray.origin = along(&ray.origin, &ray.direction, distance);
    if (hit == FLOOR) {
      int32_t fade = distance / 18;
      vec_t neon, fog;

      ray.origin.y = FLOOR_Y;
      fade = fade > ONE ? ONE : fade * fade >> ONE_BITS;
      fog = scaled(&haze, fade);
      fog = tinted(&fog, &ray.weight);
      add(&total, &fog);
      ray.weight = scaled(&ray.weight, ONE - fade);
      color = floor_color(&ray.origin, distance >> ray.spread, &neon);
      neon = tinted(&neon, &ray.weight);
      add(&total, &neon);
    } else {
      ray.spread = 6;
      normal = between(&sphere->center, &ray.origin);
      normal = (vec_t){normal.x * sphere->inverse_radius >> (2 * ONE_BITS - UNIT_BITS),
                       normal.y * sphere->inverse_radius >> (2 * ONE_BITS - UNIT_BITS),
                       normal.z * sphere->inverse_radius >> (2 * ONE_BITS - UNIT_BITS)};
      color = sphere->color;
    }
    facing = -(dot(&ray.direction, &normal) >> UNIT_BITS);
    if (facing < 0) facing = 0;
    if (facing > UNIT(1)) facing = UNIT(1);
    edge = UNIT(1) - facing;
    edge = (edge * edge >> UNIT_BITS) * edge >> UNIT_BITS;
    edge >>= UNIT_BITS - ONE_BITS;
    next = ray;
    next.direction = along(&ray.direction, &normal, 2 * facing);
    next.direction = unit(&next.direction);
    if (hit != FLOOR && sphere->kind == METAL) {
      vec_t none = {0, 0, 0};

      add_lights(&total, &ray.origin, &normal, &next.direction, &none, &ray.weight, FIXED(1));
      next.weight = tinted(&ray.weight, &color);
    } else {
      mirror = (hit == FLOOR ? FIXED(0.16) : FIXED(0.05)) + (edge * 3 >> 2);
      next.weight = scaled(&ray.weight, mirror);
      ray.weight = scaled(&ray.weight, ONE - mirror);
      if (hit != FLOOR && sphere->kind == GLASS) {
        vec_t none = {0, 0, 0};

        add_lights(&total, &ray.origin, &normal, &next.direction, &none, &ray.weight, FIXED(1));
        ray.weight = tinted(&ray.weight, &color);
        pass_glass(&ray, sphere, &normal, facing);
        if (is_strong(&ray.weight) && count < MAX_WAITING) waiting[count++] = ray;
      } else add_lights(&total, &ray.origin, &normal, &next.direction, &color, &ray.weight, hit == FLOOR ? 0 : ONE);
    }
    if (is_strong(&next.weight) && count < MAX_WAITING) waiting[count++] = next;
  }
  return pack(&total, column, row);
}

#endif
