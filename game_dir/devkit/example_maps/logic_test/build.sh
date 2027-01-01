#!/usr/bin/env bash
# Builds logic_test into mod/fusionxt/maps. In the game: map logic_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/logic_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/logic_test" > "$MAPS/logic_test.build" 2>&1 || { echo "logic_test: $tool failed, see $MAPS/logic_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/logic_test.log" 2>/dev/null && echo "logic_test has a leak"
rm -f "$MAPS/logic_test.build"
