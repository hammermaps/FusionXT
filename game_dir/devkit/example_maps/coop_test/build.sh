#!/usr/bin/env bash
# Builds coop_test and coop_test2 into mod/fusionxt/maps. In the game: maxplayers 2; coop 1; map coop_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS"
for map in coop_test coop_test2; do
	for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
		"$TOOLS"/$tool "$MAPS/$map" > "$MAPS/$map.build" 2>&1 || { echo "$map: $tool failed, see $MAPS/$map.build"; exit 1; }
	done
	rm -f "$MAPS/$map.build"
done
