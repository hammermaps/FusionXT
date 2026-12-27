#!/usr/bin/env bash
# The car of the monorail for tram_station, from the group file of a third party which is not part of the repository.
# Put HalfLifeMonorailTram.rfg and its textures into external/monorail/source/. The first run builds the model and a
# tram_station with it (needs a built devkit and the textures of the map in the staged game), later runs only copy.
# Usage: scripts/stage_monorail.sh [--rebuild]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"
CONFIG="${CONFIG:-RelWithDebInfo}"
BASE="$ROOT/external/monorail"
MODEL="models/local/tram_monorail.mdl"
[ -f "$BASE/source/HalfLifeMonorailTram.rfg" ] || exit 0

mkdir -p "$MOD/primext/models/local" "$MOD/primext/maps"
if [ "${1:-}" = "--rebuild" ] || [ ! -f "$BASE/tram_station.pxwm" ]; then
	TOOLS="$ROOT/build/$CONFIG/primext/devkit"
	[ -x "$TOOLS/pxstudiomdl" ] || { echo "stage_monorail: no devkit in $TOOLS" >&2; exit 0; }
	# the short piece of rail of the group (75) is replaced by the rail of the map
	python3 "$ROOT/scripts/asset_tools/rfg2smd.py" "$BASE/source/HalfLifeMonorailTram.rfg" "$BASE/source" "$BASE/model" --name tram_monorail --skip-uid 75
	(cd "$BASE/model" && "$TOOLS/pxstudiomdl" tram_monorail.qc > compile.log)
	cp "$BASE/model/tram_monorail.mdl" "$MOD/primext/$MODEL"
	map="$MOD/primext/maps/tram_station"
	python3 "$ROOT/game_dir/devkit/example_maps/cold_start/tram.py" "$map.map" --model "$MODEL"
	for tool in pxcsg pxbsp pxvis; do "$TOOLS/$tool" "$map" > "$BASE/$tool.log"; done
	"$TOOLS/pxrad" -fastsky -bounce 4 "$map" > "$BASE/pxrad.log"
	cp "$map.pxwm" "$BASE/tram_station.pxwm"
fi
cp "$BASE/model/tram_monorail.mdl" "$MOD/primext/$MODEL"
cp "$BASE/tram_station.pxwm" "$MOD/primext/maps/tram_station.pxwm"
echo "monorail car staged"
