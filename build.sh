#!/bin/sh
# Builds ./aris. The runtime is embedded in the compiler as a string.
cd "$(dirname "$0")" || exit 1
for n in runtime gfx; do sed 's/\\/\\\\/g; s/"/\\"/g; s/.*/"&\\n"/' src/$n.c > src/${n}_str.h || exit 1; done
${CC:-cc} -O2 -D_DEFAULT_SOURCE src/main.c -o aris
