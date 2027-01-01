#include <stdint.h>

#define PEEK_MAX 512

typedef struct {
  uint32_t from, size;
  uint8_t data[PEEK_MAX];
} peek_t;

#ifdef __arm__
uint32_t kernel(peek_t *p)
{
  const volatile uint8_t *from = (const volatile uint8_t *)p->from;

  for (uint32_t i = 0; i < p->size; i++) p->data[i] = from[i];
  return p->size;
}
#endif
