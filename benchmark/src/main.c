#include "cases.h"
#include "measure.h"
#include "report.h"
#include <lwip.h>
#include <ui.h>

#define MAX_RESULTS 40
#define ROW_HEIGHT 14
#define LIST_HEIGHT 162
#define MILLISECOND 1000
#define DECIMALS_BELOW 100000
#define TIMES_SCALE 10

uint8_t message[MESSAGE_SIZE];
uint8_t output[OUTPUT_SIZE];
uint8_t key[48];
uint8_t scratch[SCRATCH_SIZE];

static const group_t *const groups[GROUPS] = {&post_quantum_group, &public_key_group, &aes_group, &hash_group};
static const int columns[] = {128, 62, 62, 52};
static const ui_style_t won = {.c = {{.fg = UI_OK}}, .text = UI_ALIGN_RIGHT};
static const ui_style_t lost = {.c = {{.fg = UI_TEXT}}, .text = UI_ALIGN_RIGHT};
static const ui_style_t wrong = {.c = {{.fg = UI_DANGER}}, .text = UI_ALIGN_RIGHT};

static result_t results[MAX_RESULTS];
static uint8_t total, finished;
static bool has_arm, saved;
static ui_list_t list;

static void fill_inputs(void)
{
  uint32_t x = 0xC0FFEE11;

  for (unsigned i = 0; i < MESSAGE_SIZE; i++) {
    x = x * 1664525 + 1013904223;
    message[i] = (uint8_t)(x >> 24);
  }
  for (uint8_t i = 0; i < sizeof key; i++) key[i] = i * 7 + 1;
}

static const char *milliseconds(uint32_t us)
{
  if (us < DECIMALS_BELOW) return ui_fmt("%u.%u", (unsigned)(us / MILLISECOND), (unsigned)(us % MILLISECOND / 100));
  return ui_fmt("%u", (unsigned)(us / MILLISECOND));
}

static uint8_t winner(const result_t *result)
{ return result->us[ARM] < result->us[EZ80] ? ARM : EZ80; }

static const char *times_faster(const result_t *result)
{
  uint8_t best = winner(result);
  unsigned tenths = (unsigned)((uint64_t)result->us[!best] * TIMES_SCALE / (result->us[best] ? result->us[best] : 1));

  return tenths < 10 * TIMES_SCALE ? ui_fmt("%u.%ux", tenths / TIMES_SCALE, tenths % TIMES_SCALE)
                                   : ui_fmt("%ux", tenths / TIMES_SCALE);
}

static void draw_row(const result_t *result)
{
  ui_columns(4, columns);
  ui_text(result->test->name);
  for (uint8_t chip = EZ80; chip <= ARM; chip++) {
    bool measured = result->done && (chip == EZ80 || has_arm);

    ui_next_style(measured && has_arm && winner(result) == chip ? &won : &lost);
    ui_text(measured ? milliseconds(result->us[chip]) : "-");
  }
  ui_next_style(!result->done || !has_arm ? &lost : !result->ok ? &wrong : winner(result) == ARM ? &won : &lost);
  ui_text(!result->done ? "" : !result->ok ? "FAIL" : has_arm ? times_faster(result) : "");
}

static const char *summary(void)
{
  uint8_t arm = 0, failed = 0;

  for (uint8_t i = 0; i < finished; i++) {
    arm += winner(&results[i]) == ARM;
    failed += !results[i].ok;
  }
  if (failed) return ui_fmt("%u of %u tests failed", failed, finished);
  if (!has_arm) return "No ARM chip in use. Install ARMAccel on it first.";
  return ui_fmt("ARM won %u of %u. Same results on both chips.%s", arm, finished, saved ? " Saved: ARMCRYPT" : "");
}

static void draw(void)
{
  static const char *const labels[] = {"Milliseconds", "eZ80", "ARM", "Win"};
  static const char *const softkeys[UI_SOFTKEYS] = {[UI_F5] = "Quit"};
  int index;

  if (ui_softkeys(softkeys) == UI_F5 || ui_key_pressed(sk_Clear)) ui_quit();
  ui_titlebar("Crypto benchmark", finished < total ? ui_fmt("%u/%u", finished + 1, total) : "Done");
  ui_header(labels, columns, 4);
  ui_list_begin(&list, total, ROW_HEIGHT, LIST_HEIGHT);
  while (ui_list_next(&list, &index)) draw_row(&results[index]);
  ui_list_end(&list);
  if (finished < total) ui_progress(finished, total);
  else ui_caption(summary());
}

static void list_cases(void)
{
  for (uint8_t g = 0; g < GROUPS; g++)
    for (uint8_t i = 0; i < groups[g]->count; i++) results[total++].test = &groups[g]->cases[i];
}

int main(void)
{
  bool random;

  ui_init();
  list_cases();
  fill_inputs();
  ui_wake(0);
  ui_frame();
  draw();
  ui_wake(0);
  ui_frame();
  if (!lwip_start()) {
    ui_exit();
    return 1;
  }
  has_arm = lwip_use_armaccel(true);
  lwip_use_armaccel(false);
  random = prepare_random();
  while (ui_frame()) {
    draw();
    if (finished == total) continue;
    ui_wake(0);
    if (random || finished >= groups[0]->count) measure(results[finished].test, has_arm, &results[finished]);
    list.selected = finished++;
    if (finished == total) saved = save_report(results, total);
  }
  lwip_stop();
  ui_exit();
  return 0;
}
