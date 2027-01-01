#include <stdio.h>
#include <string.h>
#include <tice.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <lwip.h>
#include <cryptography.h>
#include <wireless.h>

int main(void)
{
  static const uint8_t point[32] = {9};
  uint8_t scalar[32], expected[32], out[32];
  char text[40];

  os_ClrHome();
  for (uint8_t i = 0; i < 32; i++) scalar[i] = i * 7 + 1;
  for (uint8_t round = 1; round <= 2; round++) {
    if (!lwip_start() || !lwip_network_up()) {
      os_PutStrFull("lwIP start failed");
      break;
    }
    lwip_use_armaccel(false);
    bool local = tls_x25519_secret(expected, scalar, point);
    lwip_use_armaccel(true);
    lwip_wifi_error_t error = lwip_wifi_x25519(scalar, point, out);
    sprintf(text, "%u: eZ80 %s, chip %s", round, local ? "OK" : "FAIL",
            error == LWIP_WIFI_ERR_NO_BRIDGE     ? "not used"
            : error || memcmp(out, expected, 32) ? "FAIL"
                                                 : "OK");
    os_PutStrFull(text);
    os_NewLine();
    lwip_stop();
  }
  os_PutStrFull("DONE");
  while (!os_GetCSC()) {}
  return 0;
}
