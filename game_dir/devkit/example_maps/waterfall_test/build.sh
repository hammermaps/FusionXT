#!/usr/bin/env bash
# Builds waterfall_test into mod/fusionxt/maps. In the game: map waterfall_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/waterfall_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/waterfall_test" > "$MAPS/waterfall_test.build" 2>&1 || { echo "$tool failed, see $MAPS/waterfall_test.build"; exit 1; }
done
rm -f "$MAPS/waterfall_test.build"

