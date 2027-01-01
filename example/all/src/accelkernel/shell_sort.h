// The Sort demo compiles this function twice: for the ARM in sort.c, and for the eZ80 in sort_demo.c. Ordinary C code
// like this often works on both chips without changes.

#ifndef SHELL_SORT_H
#define SHELL_SORT_H

#include <stdint.h>

#define SORT_COUNT 3000
#define SHRINK 3

static inline void shell_sort(uint16_t *values, unsigned count)
{
  unsigned gap = 1;

  while (gap < count / SHRINK) gap = gap * SHRINK + 1;
  for (; gap; gap /= SHRINK)
    for (unsigned i = gap; i < count; i++) {
      uint16_t value = values[i];
      unsigned at = i;

      for (; at >= gap && values[at - gap] > value; at -= gap) values[at] = values[at - gap];
      values[at] = value;
    }
}

#endif
