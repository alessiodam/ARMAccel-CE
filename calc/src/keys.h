#ifndef KEYS_H
#define KEYS_H

#include <stdbool.h>

void keys_start_scan(void);
bool keys_down(void);
void keys_wait_press(void);
void keys_wait_release(void);

#endif
