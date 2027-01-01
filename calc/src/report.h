#ifndef REPORT_H
#define REPORT_H

#include <stdbool.h>

void say(const char *text);
void report_progress(unsigned done, unsigned total);
void report_writing(bool writing);

#endif
