#!/bin/sh
# Builds aristaeus-skill.zip from the current source, docs and SKILL.md.
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d) && S="$T/aristaeus" && mkdir -p "$S/compiler/src" "$S/references" || exit 1
cp skill/SKILL.md "$S/"; cp build.sh tests.sh README.md "$S/compiler/"; cp src/*.c "$S/compiler/src/"
cp -r lib stub tests_c docs "$S/compiler/"; cp -r lib "$S/lib"; cp docs/*.md "$S/references/"
rm -f aristaeus-skill.zip; (cd "$T" && zip -qr - aristaeus) > aristaeus-skill.zip; rm -rf "$T"; echo "wrote aristaeus-skill.zip"
