#!/usr/bin/env bash
# Compiles the demos of the weather and of the entities taken from Spirit of
# Half-Life into the staged game: maps weather_test, sohl_demo and skyzone_demo. Needs the built compilers.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"
TOOLS="${TOOLS:-$MOD/sdk}"
[[ -x "$TOOLS/pxcsg" ]] || TOOLS="$ROOT/build/${CONFIG:-Debug}/fusionxt/devkit"
if [[ ! -x "$TOOLS/pxcsg" || ! -d "$MOD/fusionxt" ]]; then
	echo "build_weather_demo: no compilers or no staged game, skipped"
	exit 0
fi

mkdir -p "$MOD/fusionxt/maps"
for name in weather_test sohl_demo skyzone_demo; do
	cp "$ROOT/game_dir/devkit/example_maps/$name.map" "$MOD/fusionxt/maps/"
	cd "$MOD/fusionxt/maps"
	map="$PWD/$name"
	"$TOOLS/pxcsg" -format pxwm "$map" >$name.build.log 2>&1
	"$TOOLS/pxbsp" "$map" >>$name.build.log 2>&1
	"$TOOLS/pxvis" "$map" >>$name.build.log 2>&1
	"$TOOLS/pxrad" "$map" >>$name.build.log 2>&1
	echo "build_weather_demo: map $name"
done
