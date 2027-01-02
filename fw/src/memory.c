#include <stdint.h>
#include <string.h>

#define WORD 4
#define BLOCK 16
#define REPEAT_BYTE 0x01010101u

static int aligned(const void *a, const void *b)
{ return !(((uintptr_t)a | (uintptr_t)b) % WORD); }

void *memcpy(void *restrict to, const void *restrict from, size_t n)
{
  uint8_t *t = to;
  const uint8_t *f = from;

  if (aligned(to, from)) {
    for (uint8_t *end = t + n / BLOCK * BLOCK; t != end;) {
      register uint32_t a asm("r3"), b asm("r4"), c asm("r5"), d asm("r6");

      asm volatile("ldmia %0!, {%2, %3, %4, %5}\n\tstmia %1!, {%2, %3, %4, %5}"
                   : "+l"(f), "+l"(t), "=&r"(a), "=&r"(b), "=&r"(c), "=&r"(d)
                   :
                   : "memory");
    }
    n %= BLOCK;
    for (; n >= WORD; n -= WORD, t += WORD, f += WORD) *(uint32_t *)t = *(const uint32_t *)f;
  }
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

void wipe(volatile void *from, volatile void *to)
{
  volatile uint8_t *at = from, *end = to;

  for (; at < end && (uintptr_t)at % WORD; at++) *at = 0;
  for (; end - at >= BLOCK; at += BLOCK) {
    volatile uint32_t *word = (volatile uint32_t *)at;

    word[0] = 0;
    word[1] = 0;
    word[2] = 0;
    word[3] = 0;
  }
  while (at < end) *at++ = 0;
}
