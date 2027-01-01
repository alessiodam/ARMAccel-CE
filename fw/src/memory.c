#include <stdint.h>
#include <string.h>

#define WORD 4
#define REPEAT_BYTE 0x01010101u

static int aligned(const void *a, const void *b)
{ return !(((uintptr_t)a | (uintptr_t)b) % WORD); }

void *memcpy(void *restrict to, const void *restrict from, size_t n)
{
  uint8_t *t = to;
  const uint8_t *f = from;

  if (aligned(to, from))
    for (; n >= WORD; n -= WORD, t += WORD, f += WORD) *(uint32_t *)t = *(const uint32_t *)f;
  while (n--) *t++ = *f++;
  return to;
}

void *memmove(void *to, const void *from, size_t n)
{
  uint8_t *t = to;
  const uint8_t *f = from;

  if (t <= f) return memcpy(to, from, n);
  while (n--) t[n] = f[n];
  return to;
}

void *memset(void *to, int value, size_t n)
{
  uint8_t *t = to;

  if (aligned(to, to))
    for (; n >= WORD; n -= WORD, t += WORD) *(uint32_t *)t = (uint8_t)value * REPEAT_BYTE;
  while (n--) *t++ = value;
  return to;
}

int memcmp(const void *a, const void *b, size_t n)
{
  const uint8_t *x = a, *y = b;

  for (; n--; x++, y++)
    if (*x != *y) return *x - *y;
  return 0;
}

size_t strlen(const char *text)
{
  const char *end = text;

  while (*end) end++;
  return end - text;
}
