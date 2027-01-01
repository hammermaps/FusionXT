#!/usr/bin/env bash
# Builds follow_test into mod/fusionxt/maps. In the game: map follow_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/follow_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/follow_test" > "$MAPS/follow_test.build" 2>&1 || { echo "follow_test: $tool failed, see $MAPS/follow_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/follow_test.log" 2>/dev/null && echo "follow_test has a leak"
rm -f "$MAPS/follow_test.build"
