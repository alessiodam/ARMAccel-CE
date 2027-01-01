#include "keys.h"
#include <intce.h>
#include <keypadc.h>
#include <stdint.h>

#define GROUPS 7

void keys_start_scan(void)
{
  int_Disable();
  kb_SetMode(MODE_3_CONTINUOUS);
}

bool keys_down(void)
{
  for (uint8_t group = 1; group <= GROUPS; group++)
    if (kb_Data[group]) return true;
  return false;
}

void keys_wait_press(void)
{
  while (!keys_down()) {}
}

void keys_wait_release(void)
{
  while (keys_down()) {}
}
