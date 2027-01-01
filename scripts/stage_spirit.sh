#!/usr/bin/env bash
# Copies the demo maps of Spirit of Half-Life (submodule external/spirit-of-half-life)
# and their sounds, models and pictures into the staged game and writes their
# entities for our game (spirit_convert.py). Files of ours are never replaced.
# The data is not ours: it stays in mod/, never commit it.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SPIRIT="$ROOT/external/spirit-of-half-life/Spirit"
MOD="${MOD:-$ROOT/mod}"

if [[ ! -d "$SPIRIT/maps" || ! -d "$MOD/fusionxt" ]]; then
	echo "stage_spirit: no Spirit maps or no staged game, skipped"
	exit 0
fi

mkdir -p "$MOD/fusionxt/maps"
for dir in models sound sprites gfx aurora events; do
	[[ -d "$SPIRIT/$dir" ]] && cp -rn "$SPIRIT/$dir" "$MOD/fusionxt/" 2>/dev/null || true
done

count=0
for map in "$SPIRIT"/maps/*.bsp; do
	name="$(basename "$map" .bsp)"
	# a map of ours or of another source keeps its place
	if [[ -e "$MOD/fusionxt/maps/$name.bsp" ]] && ! cmp -s "$map" "$MOD/fusionxt/maps/$name.bsp"; then
		echo "stage_spirit: maps/$name exists already, skipped"
		continue
	fi
	cp "$map" "$MOD/fusionxt/maps/$name.bsp"
	python3 "$ROOT/scripts/spirit_convert.py" "$map" "$MOD/fusionxt/maps/$name.ent"
	count=$((count + 1))
done
echo "stage_spirit: $count demo maps (map spiritdemo, weathdemo, ...)"
