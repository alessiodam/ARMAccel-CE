#!/bin/sh
set -eu
mkdir -p "$1"
out=$(cd "$1" && pwd)
cd "$(dirname "$0")/../.."

make -C fw
(cd lib && ce-libify build && ce-libify install)
for part in calc example/kernel example/crypto example/raytrace example/all; do make -C "$part"; done

cp lib/bin/ARMACCEL.8xv lib/armaccel.h lib/armaccel_proto.h calc/bin/ARMACCEL.8xp calc/bin/ARMFW.8xv "$out"
cp example/*/bin/*.8xp "$out"
cp lib/bin/ARMACCEL.lib "$out"
cp fw/vendor/bearssl/LICENSE.txt "$out/LICENSE-BearSSL.txt"
cp fw/crypto/LICENSE "$out/LICENSE-PQ.txt"
cp LICENSE "$out"
python3 tools/release/package.py "$out"
