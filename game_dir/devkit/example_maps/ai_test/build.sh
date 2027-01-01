#!/usr/bin/env bash
# Builds ai_test into mod/fusionxt/maps. In the game: map ai_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/ai_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/ai_test" > "$MAPS/ai_test.build" 2>&1 || { echo "ai_test: $tool failed, see $MAPS/ai_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/ai_test.log" 2>/dev/null && echo "ai_test has a leak"
rm -f "$MAPS/ai_test.build"
