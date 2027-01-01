#ifndef ARMACCEL_MLKEM_H
#define ARMACCEL_MLKEM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MLKEM512_EK_LEN 800
#define MLKEM512_DK_LEN 1632
#define MLKEM512_CT_LEN 768
#define MLKEM512_SS_LEN 32

#define MLKEM768_EK_LEN 1184
#define MLKEM768_DK_LEN 2400
#define MLKEM768_CT_LEN 1088
#define MLKEM768_SS_LEN 32

bool mlkem512_keygen(uint8_t ek[MLKEM512_EK_LEN], uint8_t dk[MLKEM512_DK_LEN], const uint8_t d[32],
                     const uint8_t z[32]);
bool mlkem512_encaps(uint8_t ct[MLKEM512_CT_LEN], uint8_t ss[MLKEM512_SS_LEN], const uint8_t ek[MLKEM512_EK_LEN],
                     const uint8_t m[32]);
bool mlkem512_decaps(uint8_t ss[MLKEM512_SS_LEN], const uint8_t ct[MLKEM512_CT_LEN], const uint8_t dk[MLKEM512_DK_LEN]);

bool mlkem768_keygen(uint8_t ek[MLKEM768_EK_LEN], uint8_t dk[MLKEM768_DK_LEN], const uint8_t d[32],
                     const uint8_t z[32]);
bool mlkem768_encaps(uint8_t ct[MLKEM768_CT_LEN], uint8_t ss[MLKEM768_SS_LEN], const uint8_t ek[MLKEM768_EK_LEN],
                     const uint8_t m[32]);
bool mlkem768_decaps(uint8_t ss[MLKEM768_SS_LEN], const uint8_t ct[MLKEM768_CT_LEN], const uint8_t dk[MLKEM768_DK_LEN]);

#endif
