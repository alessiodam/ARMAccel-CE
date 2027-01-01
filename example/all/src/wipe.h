#ifndef WIPE_H
#define WIPE_H

#include <stddef.h>

// Overwrites a key that is no longer needed. The compiler may remove a plain memset, but not this.
void wipe(void *data, size_t size);

#endif
