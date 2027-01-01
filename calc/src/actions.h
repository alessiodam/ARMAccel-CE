#ifndef ACTIONS_H
#define ACTIONS_H

#include <stdbool.h>

typedef enum { ACTION_INSTALL, ACTION_RESTORE, ACTION_CHECK, ACTION_FRACTAL, ACTIONS } action_t;

bool run_action(action_t action);

#endif
