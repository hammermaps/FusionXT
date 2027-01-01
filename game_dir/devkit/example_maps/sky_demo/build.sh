#!/usr/bin/env bash
# Builds sky_demo into mod/fusionxt/maps and copies it to game_dir/maps. In the game: map sky_demo
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/sky_demo.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/sky_demo" > "$MAPS/sky_demo.build" 2>&1 || { echo "$tool failed, see $MAPS/sky_demo.build"; exit 1; }
done
rm -f "$MAPS/sky_demo.build"
cp "$MAPS/sky_demo.pxwm" "$ROOT/game_dir/maps/"
