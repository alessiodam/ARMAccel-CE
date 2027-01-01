#ifndef REPORT_H
#define REPORT_H

#include <stdbool.h>

#define REPORT_LINE 48

void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
void report_progress(unsigned done, unsigned total);
void report_writing(bool writing);
void report_started(void);

#endif
