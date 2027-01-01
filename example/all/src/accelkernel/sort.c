// Runs on the ARM chip. The data is a plain list of numbers, which is sorted in place.

#include "shell_sort.h"

uint32_t kernel(uint16_t *values)
{
  shell_sort(values, SORT_COUNT);
  return SORT_COUNT;
}
