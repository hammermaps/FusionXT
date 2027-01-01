#!/usr/bin/env bash
# Builds "outlands", the demo maps of Spirit of Half-Life as one world, into mod/fusionxt/maps.
# Needs the submodule external/spirit-of-half-life and a staged game. In the game: map outlands
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/outlands.map"
# the lamps of Half-Life shine through their textures
cp "$ROOT/game_dir/devkit/lights.rad" "$MAPS/outlands.rad"
cp "$HERE/../cold_start_foliage.json" "$MAPS/outlands_foliage.json"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/outlands" > "$MAPS/outlands.build" 2>&1 || { echo "$tool failed, see $MAPS/outlands.build"; exit 1; }
done
if grep -q "LEAK in hull" "$MAPS/outlands.log"; then echo "outlands has a leak"; fi
rm -f "$MAPS/outlands.build"
