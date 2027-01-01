#include "styles.h"

const ui_style_t style_danger_bar = {.c = {{.bg = UI_DANGER, .fg = UI_ON_ACCENT}}, .pad = UI_PAD(6, 2)};
const ui_style_t style_danger_text = {.c = {{.fg = UI_DANGER}}};
const ui_style_t style_good_heading = {.c = {{.fg = UI_OK}}, .text = UI_FONT(1)};
const ui_style_t style_bad_heading = {.c = {{.fg = UI_DANGER}}, .text = UI_FONT(1)};
const ui_style_t style_value = {.c = {{.fg = UI_TEXT}}, .text = UI_ALIGN_RIGHT};
