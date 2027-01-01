#ifndef ARMACCEL_WORKSPACE_H
#define ARMACCEL_WORKSPACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void *workspace_take(size_t size);

static inline void secure_zero(void *at, size_t size)
{
  volatile uint8_t *byte = at;

  while (size--) *byte++ = 0;
}

static inline bool bytes_equal(const void *a, const void *b, size_t size)
{
  const uint8_t *x = a, *y = b;
  uint8_t difference = 0;

  while (size--) difference |= *x++ ^ *y++;
  return !difference;
}

static inline void *workspace_acquire(size_t size)
{
  void *workspace = workspace_take(size);

  if (workspace) secure_zero(workspace, size);
  return workspace;
}

static inline void workspace_release(void *workspace, size_t size)
{
  if (workspace) secure_zero(workspace, size);
}

#endif
