#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <tice.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <lwip.h>
#include <cryptography.h>
#include <wireless.h>
#include <armaccel.h>
#include "../../../fw/build/mandelbrot.h"
#include "../../../kernels/mandelbrot.c"

#define EASY_HOST "valid.rootca1.demo.amazontrust.com"
#define HARD_HOST "example.com"
#define TIMEOUT_MS 60000u

static void say(const char *text)
{
#ifdef SELFTEST
  static char *report = (char *)0xD1987E - 0x1000;
  report += sprintf(report, "%s\n", text);
#endif
  os_PutStrFull(text);
  os_NewLine();
}

static unsigned long ms_since(clock_t start)
{ return (unsigned long)(clock() - start) * 1000 / CLOCKS_PER_SEC; }

static const uint8_t point[32] = {9};
static uint8_t scalar[32], expected[32], out[32];
static mandel_t input, alone, shared;

static const char *bad_step;
static uint8_t bad_code;

static bool bad(const char *step, uint8_t code)
{
  bad_step = step;
  bad_code = code;
  return false;
}

static bool kernel_row(mandel_t *row, bool tls)
{
  const unsigned at = (sizeof mandelbrot + 3) & ~3u;
  clock_t start = clock();
  uint8_t status;

  if (!armaccel_write(at, &input, sizeof input)) return bad("write", 0);
  while (!armaccel_run(0, at))
    if (ms_since(start) > 2000) return bad("run", 0);
  if (tls) {
    memset(out, 0, sizeof out);
    status = lwip_wifi_x25519(scalar, point, out);
    if (status != LWIP_WIFI_OK) return bad("x25519", status);
    if (memcmp(out, expected, 32)) return bad("x25519 value", 0);
  }
  while (!(status = armaccel_run_result(NULL)))
    if (ms_since(start) > 4000) return bad("result late", 0);
  if (status != ARMACCEL_JOB_OK) return bad("result", status);
  return armaccel_read(at, row, sizeof *row) || bad("read", 0);
}

static uint8_t reset_cause(void)
{
  uint8_t info[ARMACCEL_INFO_SIZE];
  return armaccel_op(ARMACCEL_OP_INFO, true, info, sizeof info) ? info[1] : 255;
}

static bool offline_tests(void)
{
  char text[40];
  clock_t start;
  lwip_wifi_error_t error;
  bool ok, pass = true;

  for (uint8_t i = 0; i < 32; i++) scalar[i] = i * 7 + 1;

  start = clock();
  lwip_use_armaccel(false);
  ok = tls_x25519_secret(expected, scalar, point);
  lwip_use_armaccel(true);
  snprintf(text, sizeof text, "eZ80 X25519: %lu ms", ms_since(start));
  say(text);
  pass &= ok;

  start = clock();
  error = lwip_wifi_x25519(scalar, point, out);
  ok = error == LWIP_WIFI_OK && !memcmp(out, expected, 32);
  snprintf(text, sizeof text, "lwIP+ARM: %s %lu ms", ok ? "OK" : "FAIL", ms_since(start));
  say(text);
  if (error == LWIP_WIFI_ERR_NO_BRIDGE) say("ARMAccel on in lwIP app?");
  pass &= ok;

  input = (mandel_t){.x = -8192, .y = 400, .step = 77, .width = 160};
  ok = armaccel_write(0, mandelbrot, sizeof mandelbrot) && kernel_row(&alone, false);
  if (!ok) bad_step = bad_step ? bad_step : "load";
  else {
    uint8_t good = 0;

    snprintf(text, sizeof text, "chip reset cause %u", reset_cause());
    say(text);
    for (uint8_t i = 0; i < 10; i++) {
      if (!kernel_row(&shared, true)) continue;
      if (memcmp(&alone, &shared, sizeof alone)) bad("row differs", i);
      else good++;
    }
    ok = good == 10;
    snprintf(text, sizeof text, "Both at once: %u/10", good);
    say(text);
  }
  if (!ok) {
    snprintf(text, sizeof text, "%s e%u", bad_step, bad_code);
    say(text);
    snprintf(text, sizeof text, "cause %u bridge %02X", reset_cause(), lwip_wifi_crypto_caps());
    say(text);
  }
  return pass && ok;
}

static bool connected, failed;
static clock_t tls_start;

static void on_event(struct lwip_socket *socket, lwip_socket_event_type_t type, const void *data, void *arg)
{
  static const char *const names[] = {"init",    "wait network", "DNS",   "connecting", "connected",
                                      "closing", "closed",       "reset", "error"};
  char text[40];

  (void)socket;
  (void)arg;
  if (type == LWIP_SOCKET_EV_STATE_CHANGE) {
    const lwip_socket_state_data_t *change = data;
    if (!change) return;
    snprintf(text, sizeof text, "%5lu %s", ms_since(tls_start),
             (unsigned)change->current < sizeof names / sizeof *names ? names[change->current] : "?");
    say(text);
    if (change->current == LWIP_STATUS_CONNECTED) connected = true;
    else if (change->current >= LWIP_STATUS_CLOSED) failed = true;
  } else if (type == LWIP_SOCKET_EV_ERROR) {
    const lwip_socket_error_data_t *error = data;
    if (error) {

      snprintf(text, sizeof text, "ERR c%u o%u e%d r%d s%d", error->component, error->operation, (int)error->err,
               error->raw_error, (int)error->status);
      say(text);
    }
    failed = true;
  }
}

static void online_test(const char *host)
{
  struct lwip_socket *socket;
  lwip_wifi_state_t wifi;
  char text[40];
  lwip_error_t error;
  int got;

  os_ClrHome();
  memset(&wifi, 0, sizeof wifi);
  got = lwip_wifi_get_state(&wifi);
  snprintf(text, sizeof text, "WiFi %s e%d reason %u %ddB", wifi.connected ? "on" : "OFF", got, wifi.reason, wifi.rssi);
  say(text);
  say(host);
  tls_start = clock();
  socket = lwip_socket_create(LWIP_SOCKET_ALTCP_TLS, LWIP_NETIF_EXT, NULL, TIMEOUT_MS);
  if (!socket) {
    say("No socket");
    return;
  }
  lwip_socket_on_event(socket, LWIP_SOCKET_EVENTF_ALL, on_event, NULL);
  if ((error = lwip_socket_connect(socket, host, 443)) != LWIP_OK) {
    snprintf(text, sizeof text, "Connect refused: e%d", (int)error);
    say(text);
    failed = true;
  }
  while (!connected && !failed && ms_since(tls_start) < TIMEOUT_MS && os_GetCSC() != sk_Clear) lwip_service_events();
  snprintf(text, sizeof text, "%s %lu ms, e%d", connected ? "TLS OK:" : "No TLS:", ms_since(tls_start),
           (int)lwip_socket_last_error(socket));
  say(text);
  lwip_socket_destroy(socket);
}

int main(void)
{
  uint8_t result;
  uint8_t key = 0;

  os_ClrHome();
  result = armaccel_init();
  say(armaccel_strerror(result));
  if (!lwip_start() || !lwip_network_up()) say("lwIP start failed");
  else {
    if (result == ARMACCEL_OK) say(offline_tests() ? "ALL PASS" : "FAILED");
#ifndef SELFTEST
    say("ENTER: TLS  2: hard TLS");
    while (!(key = os_GetCSC())) lwip_service_events();
    if (key == sk_Enter || key == sk_2) {
      online_test(key == sk_2 ? HARD_HOST : EASY_HOST);
      say("Press a key");
      while (!os_GetCSC()) lwip_service_events();
    }
#endif
    lwip_stop();

    if (result == ARMACCEL_OK)
      say(armaccel_sync() == ARMACCEL_SYNC_APP ? "Still mine after lwIP: OK" : "Lost after lwIP: FAIL");
  }
  if (result == ARMACCEL_OK) armaccel_cleanup();
  (void)key;
  say("DONE");
#ifndef SELFTEST
  while (!os_GetCSC()) {}
#endif
  return 0;
}
