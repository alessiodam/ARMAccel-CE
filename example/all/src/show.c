#include "show.h"
#include <stdio.h>
#include <string.h>
#include <ui.h>

#define BYTES_SHOWN 12

static const ui_style_t right = {.c = {{.fg = UI_TEXT}}, .text = UI_ALIGN_RIGHT};
static const ui_style_t good_style = {.c = {{.fg = UI_OK}}};
static const ui_style_t bad_style = {.c = {{.fg = UI_DANGER}}};
static const int columns[] = {100, UI_FILL};

void show_row(const char *label, const char *value)
{
  ui_columns(2, columns);
  ui_text(label);
  ui_next_style(&right);
  ui_text(value);
  ui_columns(1, NULL);
}

void show_bytes(const char *label, const uint8_t *bytes, size_t size)
{
  char text[2 * BYTES_SHOWN + 3];
  size_t shown = size < BYTES_SHOWN ? size : BYTES_SHOWN;

  for (size_t i = 0; i < shown; i++) sprintf(text + 2 * i, "%02x", bytes[i]);
  text[2 * shown] = '\0';
  if (shown < size) strcat(text, "..");
  show_row(label, ui_fmt("%s", text));
}

void show_result(const char *text, bool good)
{
  ui_next_style(good ? &good_style : &bad_style);
  ui_text(text);
}

unsigned milliseconds(clock_t ticks)
{ return (unsigned)((unsigned long)ticks * 1000 / CLOCKS_PER_SEC); }
