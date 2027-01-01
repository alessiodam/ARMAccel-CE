#!/bin/sh
set -eu
echo "static const unsigned char $1[] = {"
od -An -v -tu1 "$2" | sed 's/  */,/g;s/^,//;s/$/,/'
echo '};'
