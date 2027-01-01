// How the demos show their results on the screen. Nothing here uses the chip.

#ifndef SHOW_H
#define SHOW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

void show_row(const char *label, const char *value);
void show_bytes(const char *label, const uint8_t *bytes, size_t size);
void show_result(const char *text, bool good);
unsigned milliseconds(clock_t ticks);

#endif
