// Shows the hash of the text while you type. A hash is a short fingerprint of data.

#include "accelerator.h"
#include "demos.h"
#include "show.h"
#include <string.h>
#include <ui.h>

#define TEXT 25
#define LONGEST_DIGEST 64

// In the same order as ARMACCEL_HASH_SHA256 and the kinds after it.
static const char *const names[] = {"SHA-256", "SHA-384", "SHA-512", "SHA3-256", "SHA3-512"};
static const uint8_t sizes[] = {32, 48, 64, 32, 64};
static char text[TEXT] = "abc", hashed[TEXT];
static uint8_t digest[LONGEST_DIGEST], kind, hashed_kind = 0xFF;
static bool ok;

static void hash_text(void)
{
  armaccel_hash_t hash;

  // Call update as often as you like, for data that arrives in parts.
  ok = armaccel_hash_init(&hash, kind) && armaccel_hash_update(&hash, text, strlen(text)) &&
       armaccel_hash_final(&hash, digest);
  strcpy(hashed, text);
  hashed_kind = kind;
}

void hash_demo(void)
{
  ui_input("Text", text, sizeof text, 0);
  ui_choice("Kind", &kind, names, sizeof names / sizeof names[0]);
  // This runs for every frame, so only hash again when something changed.
  if (kind != hashed_kind || strcmp(text, hashed)) hash_text();
  ui_space(4);
  if (!ok) show_result("Hashing failed", false);
  else
    for (uint8_t at = 0; at < sizes[kind]; at += 8) show_bytes(at ? "" : "Digest", digest + at, 8);
}
