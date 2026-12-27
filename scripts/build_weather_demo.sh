#!/usr/bin/env bash
# Compiles the demo of the weather (devkit/example_maps/weather_test.map) into the
# staged game: map weather_test. Needs the built compilers.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"
TOOLS="${TOOLS:-$MOD/sdk}"
[[ -x "$TOOLS/pxcsg" ]] || TOOLS="$ROOT/build/${CONFIG:-Debug}/primext/devkit"
if [[ ! -x "$TOOLS/pxcsg" || ! -d "$MOD/primext" ]]; then
	echo "build_weather_demo: no compilers or no staged game, skipped"
	exit 0
fi

mkdir -p "$MOD/primext/maps"
cp "$ROOT/game_dir/devkit/example_maps/weather_test.map" "$MOD/primext/maps/"
cd "$MOD/primext/maps"
map="$PWD/weather_test"
"$TOOLS/pxcsg" -format pxwm "$map" >weather_test.build.log 2>&1
"$TOOLS/pxbsp" "$map" >>weather_test.build.log 2>&1
"$TOOLS/pxvis" "$map" >>weather_test.build.log 2>&1
"$TOOLS/pxrad" "$map" >>weather_test.build.log 2>&1
echo "build_weather_demo: map weather_test"
