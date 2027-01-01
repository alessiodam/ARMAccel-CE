#include "work.h"
#include "keys.h"
#include "report.h"
#include "styles.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <ui.h>

#define LINES 13
#define REDRAWS_PER_SECOND 4

static char lines[LINES][REPORT_LINE];
static uint8_t line_count;
static const char *title;
static unsigned progress_done, progress_total;
static bool writing;

static void draw_lines(void)
{
  for (uint8_t i = 0; i < line_count; i++) {
    if (strstr(lines[i], "FAILED")) ui_next_style(&style_danger_text);
    ui_text(lines[i]);
  }
}

static void draw_working(void)
{
  if (writing) ui_next_style(&style_danger_bar);
  ui_titlebar(title, writing ? "DO NOT TURN OFF" : "Working");
  draw_lines();
  if (!progress_total) return;
  ui_progress(progress_done, progress_total);
  ui_caption(ui_fmt("%u%%", (unsigned)((unsigned long)progress_done * 100 / progress_total)));
}

static void show(void)
{
  draw_working();
  ui_wake(0);
  ui_frame();
}

void say(const char *format, ...)
{
  va_list arguments;

  if (line_count == LINES) memmove(lines[0], lines[1], sizeof lines[0] * --line_count);
  va_start(arguments, format);
  vsnprintf(lines[line_count++], REPORT_LINE, format, arguments);
  va_end(arguments);
  progress_total = 0;
  show();
}

void report_progress(unsigned done, unsigned total)
{
  static clock_t drawn;

  progress_done = done;
  progress_total = total;
  if (done == total || clock() - drawn > CLOCKS_PER_SEC / REDRAWS_PER_SECOND) {
    drawn = clock();
    show();
  }
}

void report_writing(bool now)
{
  writing = now;
  show();
}

void report_started(void)
{ keys_start_scan(); }

static void draw_result(bool ok)
{
  ui_titlebar(title, NULL);
  ui_space(4);
  ui_next_style(ok ? &style_good_heading : &style_bad_heading);
  ui_heading(ok ? "All done" : "That did not work");
  ui_space(4);
  draw_lines();
  ui_space(4);
  ui_caption("Press a key to go back");
}

void work_screen(action_t action, const char *action_title)
{
  bool ok;

  title = action_title;
  line_count = 0;
  progress_total = 0;
  say("Starting the chip");
  ok = run_action(action);
  keys_start_scan();
  keys_wait_release();
  ui_invalidate();
  do draw_result(ok);
  while (ui_frame() && !ui_key());
  keys_wait_release();
}
