#!/usr/bin/env bash
# Builds path_test into mod/fusionxt/maps. In the game: map path_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/path_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/path_test" > "$MAPS/path_test.build" 2>&1 || { echo "path_test: $tool failed, see $MAPS/path_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/path_test.log" 2>/dev/null && echo "path_test has a leak"
rm -f "$MAPS/path_test.build"
