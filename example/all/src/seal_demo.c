// Hides a message with AES-256-GCM. Sealing also makes a tag, and opening fails when the message or the tag was
// changed. Turn on Tamper to see that.

#include "accelerator.h"
#include "demo_random.h"
#include "demos.h"
#include "show.h"
#include <string.h>
#include <ui.h>

#define TEXT 25
#define KEY 32
#define NONCE 12
#define TAG 16

static char text[TEXT] = "Hello", opened[TEXT];
static uint8_t key[KEY], nonce[NONCE], tag[TAG], sealed[TEXT];
static size_t sealed_size;
static bool have_key, tamper, tried, accepted;

static void seal(void)
{
  // The last two are extra data that is not hidden, but is protected against changes. This demo has none.
  const armaccel_gcm_t gcm = {key, KEY, nonce, NULL, 0};

  if (!have_key) demo_random_not_secure(key, KEY);
  have_key = true;
  // Use a new nonce for every message. Using one twice with the same key reveals both messages.
  demo_random_not_secure(nonce, NONCE);
  sealed_size = armaccel_gcm_encrypt(&gcm, text, sealed, strlen(text), tag) ? strlen(text) : 0;
  tried = false;
}

static void open_sealed(void)
{
  const armaccel_gcm_t gcm = {key, KEY, nonce, NULL, 0};

  memset(opened, 0, sizeof opened);
  if (tamper) sealed[0] ^= 1;
  // Never use the opened message when this returns false.
  accepted = armaccel_gcm_decrypt(&gcm, sealed, opened, sealed_size, tag);
  if (tamper) sealed[0] ^= 1;
  tried = true;
}

void seal_demo(void)
{
  ui_input("Message", text, sizeof text, 0);
  if (ui_button("Seal") && text[0]) seal();
  if (!sealed_size) {
    ui_caption("AES-256-GCM hides a message and notices changes.");
    return;
  }
  show_bytes("Sealed", sealed, sealed_size);
  show_bytes("Tag", tag, TAG);
  if (ui_toggle("Tamper", &tamper)) tried = false;
  if (ui_button("Open")) open_sealed();
  if (!tried) return;
  if (accepted) show_row("Opened", opened);
  else show_result("Refused: the message was changed", false);
}
