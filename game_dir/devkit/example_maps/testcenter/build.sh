#!/usr/bin/env bash
# Builds the test center into mod/fusionxt/maps, with the maps it changes to if they are not there yet.
# "all" compiles those again as well. cold_start and tram_station of scripts/stage_local_maps.sh are kept.
# In the game: map testcenter
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

compile()
{
	local tool
	for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
		"$TOOLS"/$tool "$MAPS/$1" > "$MAPS/$1.build" 2>&1 || { echo "$1: $tool failed, see $MAPS/$1.build"; exit 1; }
	done
	grep -q "LEAK in hull" "$MAPS/$1.log" 2>/dev/null && echo "$1 has a leak"
	rm -f "$MAPS/$1.build"
}

python3 "$HERE/make.py" "$MAPS/testcenter.map"
compile testcenter
for name in cold_start tram_station foliage_test vegetation_gallery terrain_test weather_test env_sky env_sky_scale; do
	if [ "${1:-}" != "all" ] && { [ -f "$MAPS/$name.pxwm" ] || [ -f "$MAPS/$name.bsp" ]; }; then
		continue
	fi
	cp "$HERE/../$name.map" "$MAPS/$name.map"
	compile "$name"
done
