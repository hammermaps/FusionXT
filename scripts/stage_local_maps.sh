#!/usr/bin/env bash
# Variants of the cold_start maps with things of third parties which are not part of the repository:
#   external/monorail/source/   HalfLifeMonorailTram.rfg and its textures: the car in tram_station
#   external/prefabs/           halflife_prefabs.rmf of the Half-Life SDK: crates and fittings in the station,
#                               placed as cold_start/prefabs.json says (textures: valve/halflife.wad, xeno.wad)
# The first run builds them (devkit, pxmaptools and the textures of the maps in the staged game), later runs copy.
# Usage: scripts/stage_local_maps.sh [--rebuild]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"
CONFIG="${CONFIG:-RelWithDebInfo}"
SOURCES="$ROOT/game_dir/devkit/example_maps/cold_start"
CACHE="$ROOT/external/local_maps"
MODEL="models/local/tram_monorail.mdl"
RAIL="$ROOT/external/monorail"
RMF="$ROOT/external/prefabs/halflife_prefabs.rmf"
[ -f "$RAIL/source/HalfLifeMonorailTram.rfg" ] || RAIL=""
[ -f "$RMF" ] || RMF=""
[ -n "$RAIL$RMF" ] || exit 0

maps=(tram_station)
[ -z "$RMF" ] || maps+=(cold_start)
TOOLS="$ROOT/build/$CONFIG/fusionxt/devkit"
PXTERRAIN="${PXTERRAIN:-$ROOT/build/pxmaptools/pxterrain}"
OUT="$MOD/fusionxt/maps"
mkdir -p "$MOD/fusionxt/models/local" "$OUT" "$CACHE"

if [ -n "$RAIL" ] && { [ "${1:-}" = "--rebuild" ] || [ ! -f "$RAIL/model/tram_monorail.mdl" ]; }; then
	[ -x "$TOOLS/pxstudiomdl" ] || { echo "stage_local_maps: no devkit in $TOOLS" >&2; exit 0; }
	# the short piece of rail of the group (75) is replaced by the rail of the map
	python3 "$ROOT/scripts/asset_tools/rfg2smd.py" "$RAIL/source/HalfLifeMonorailTram.rfg" "$RAIL/source" "$RAIL/model" --name tram_monorail --skip-uid 75
	(cd "$RAIL/model" && "$TOOLS/pxstudiomdl" tram_monorail.qc > compile.log)
fi
[ -z "$RAIL" ] || cp "$RAIL/model/tram_monorail.mdl" "$MOD/fusionxt/$MODEL"

for name in "${maps[@]}"; do
	if [ "${1:-}" = "--rebuild" ] || [ ! -f "$CACHE/$name.pxwm" ]; then
		[ -x "$TOOLS/pxcsg" ] || { echo "stage_local_maps: no devkit in $TOOLS" >&2; exit 0; }
		map="$OUT/$name"
		[ -z "$RMF" ] || export NO_PROPS=1
		if [ "$name" = tram_station ]; then
			python3 "$SOURCES/tram.py" "$map.map" ${RAIL:+--model "$MODEL"}
			layout=tram_station
		else
			[ -x "$PXTERRAIN" ] || { echo "stage_local_maps: no pxterrain, build pxmaptools" >&2; exit 0; }
			tmp="$(mktemp -d)"
			"$PXTERRAIN" heights "$SOURCES/terrain.json" "$tmp/heights.csv"
			python3 "$SOURCES/make_scene.py" "$tmp/heights.csv" "$tmp/scene.map"
			"$PXTERRAIN" build "$SOURCES/terrain.json" "$tmp/scene.map" "$map.map"
			rm -rf "$tmp"
			cp "$SOURCES/../${name}_foliage.json" "$OUT/"
			layout=bunker
		fi
		[ -z "$RMF" ] || python3 "$ROOT/scripts/asset_tools/prefab_map.py" "$RMF" "$SOURCES/prefabs.json" "$layout" "$map.map"
		for tool in pxcsg pxbsp pxvis; do "$TOOLS/$tool" "$map" > "$CACHE/$name.$tool.log"; done
		"$TOOLS/pxrad" -fastsky -bounce 4 "$map" > "$CACHE/$name.pxrad.log"
		cp "$map.pxwm" "$CACHE/$name.pxwm"
	fi
	cp "$CACHE/$name.pxwm" "$OUT/$name.pxwm"
done
# the frozen background of the menu, built once from what stood in cold_start then
if [ -f "$CACHE/background.pxwm" ]; then
	cp "$CACHE/background.pxwm" "$OUT/background.pxwm"
	cp "$SOURCES/../background_foliage.json" "$OUT/"
fi
echo "local maps staged: ${maps[*]}"
