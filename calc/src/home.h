#ifndef HOME_H
#define HOME_H

#include "actions.h"
#include "chip.h"

const char *action_name(action_t action, const chip_info_t *info);
int home_draw(const chip_info_t *info);

#endif
