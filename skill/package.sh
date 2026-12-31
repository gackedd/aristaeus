#!/bin/sh
# Builds aristaeus-skill.zip from the current source, docs and SKILL.md.
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d) && S="$T/aristaeus" && mkdir -p "$S/compiler/src" "$S/references" || exit 1
cp skill/SKILL.md "$S/"; cp build.sh tests.sh "$S/compiler/"; cp -r stub "$S/compiler/"; cp src/*.c "$S/compiler/src/"; cp -r lib "$S/lib"; cp -r lib "$S/compiler/lib"; cp docs/LANGUAGE.md docs/GRAPHICS.md "$S/references/"
rm -f aristaeus-skill.zip; (cd "$T" && zip -qr - aristaeus) > aristaeus-skill.zip; rm -rf "$T"; echo "wrote aristaeus-skill.zip"
