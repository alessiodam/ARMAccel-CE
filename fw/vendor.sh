#!/bin/sh
set -eu
cd "$(dirname "$0")"

fetch() {
  [ "$(git -C "vendor/$1" rev-parse HEAD 2>/dev/null)" = "$3" ] && return
  rm -rf "vendor/$1"
  git clone --quiet --no-checkout "$2" "vendor/$1"
  git -C "vendor/$1" -c advice.detachedHead=false checkout --quiet "$3"
}

mkdir -p vendor
fetch bearssl https://www.bearssl.org/git/BearSSL 7bea48e5e850ab4cafbe68d3765cdaba13a86d6f
fetch atmel https://github.com/zephyrproject-rtos/hal_atmel 3a32570e1d0ca660905d02b2ec91ff23201f58b7
fetch cmsis https://github.com/ARM-software/CMSIS_6 45dab712ad84f8cbbf2b7bfc089c19088507df6f
touch vendor/.fetched
