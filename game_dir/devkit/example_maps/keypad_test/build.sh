#!/usr/bin/env bash
# Builds keypad_test into mod/fusionxt/maps. The code of the door is 4711.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS"
for map in keypad_test; do
	for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
		"$TOOLS"/$tool "$MAPS/$map" > "$MAPS/$map.build" 2>&1 || { echo "$map: $tool failed, see $MAPS/$map.build"; exit 1; }
	done
	rm -f "$MAPS/$map.build"
done
