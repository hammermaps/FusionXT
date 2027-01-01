#!/usr/bin/env bash
# Builds multi_manager_test into mod/fusionxt/maps. In the game: map multi_manager_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/multi_manager_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/multi_manager_test" > "$MAPS/multi_manager_test.build" 2>&1 || { echo "multi_manager_test: $tool failed, see $MAPS/multi_manager_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/multi_manager_test.log" 2>/dev/null && echo "multi_manager_test has a leak"
rm -f "$MAPS/multi_manager_test.build"
