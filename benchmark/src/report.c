#include "report.h"
#include <fileioc.h>
#include <stdio.h>
#include <string.h>

#define REPORT "ARMCRYPT"
#define LINE_SIZE 64

static bool put(uint8_t file, const char *line)
{
  size_t size = strlen(line);

  return ti_Write(line, 1, size, file) == size;
}

bool save_report(const result_t *results, uint8_t count)
{
  char line[LINE_SIZE];
  uint8_t file = ti_Open(REPORT, "w");
  bool ok = file && put(file, "test,ez80_us,arm_us,same_result\n");

  for (uint8_t i = 0; ok && i < count; i++) {
    snprintf(line, sizeof line, "%s,%lu,%lu,%s\n", results[i].test->name, (unsigned long)results[i].us[EZ80],
             (unsigned long)results[i].us[ARM], results[i].ok ? "yes" : "no");
    ok = put(file, line);
  }
  if (file) ti_Close(file);
  return ok;
}
