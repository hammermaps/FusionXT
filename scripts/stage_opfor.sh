#!/usr/bin/env bash
# Copies models, sounds, sprites, maps and textures (wad) of an installed Half-Life: Opposing Force (Steam app 50) to mod/fusionxt.
# Only files that are missing there (and sentences, which are appended), nothing is ever replaced. Needs the game, its data must not be committed.
# stage_mod.sh calls it. Usage: scripts/stage_opfor.sh [path to the "gearbox" folder]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"
SRC="${1:-${OPFOR_DIR:-}}"

if [ -z "$SRC" ]; then
	for steam in "$HOME/.steam/steam" "$HOME/.steam/debian-installation" "$HOME/.local/share/Steam" \
		"$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam" "$HOME/snap/steam/common/.local/share/Steam"; do
		list="$steam/steamapps/libraryfolders.vdf"
		[ -f "$list" ] || continue
		while IFS= read -r library; do
			if [ -d "$library/steamapps/common/Half-Life/gearbox" ]; then
				SRC="$library/steamapps/common/Half-Life/gearbox"
				break 2
			fi
		done < <(sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"/\1/p' "$list")
	done
fi
if [ -z "$SRC" ] || [ ! -d "$SRC/models" ]; then
	echo "note: no Opposing Force found, its data is optional"
	exit 0
fi
if [ ! -d "$MOD/fusionxt" ]; then
	echo "error: $MOD/fusionxt is missing, run stage_mod.sh first" >&2
	exit 1
fi

copied=0
kept=0
while IFS= read -r -d '' file; do
	target="$file"
	case "$file" in *.WAD) target="${file,,}" ;; esac	# the tools look for small letters
	if [ -e "$MOD/fusionxt/$target" ]; then
		kept=$((kept + 1))
		continue
	fi
	mkdir -p "$MOD/fusionxt/$(dirname "$target")"
	cp "$SRC/$file" "$MOD/fusionxt/$target"
	copied=$((copied + 1))
done < <(cd "$SRC" && find models sound sprites maps -type f -iregex '.*\.\(mdl\|wav\|spr\|bsp\)' -print0; find . -maxdepth 1 -type f \( -iname 'opfor.wad' -o -iname 'op4ctf.wad' -o -iname 'decals.wad' \) -printf '%P\0')
# Sentences: what the own file doesn't know at all is appended (the drill sergeant, the intro ...). Groups are
# only taken as a whole, the ones which exist already stay as they are.
if [ -f "$SRC/sound/sentences.txt" ] && [ -f "$MOD/fusionxt/sound/sentences.json" ]; then
	python3 -I "$ROOT/scripts/txt_to_json.py" append-sentences "$MOD/fusionxt/sound/sentences.json" "$SRC/sound/sentences.txt" "Opposing Force"
fi
# the snow of the weather effects, taken from the textures of the capture the flag maps
if [ -f "$SRC/op4ctf.wad" ] && [ ! -e "$MOD/fusionxt/gfx/weather/snow.tga" ]; then
	mkdir -p "$MOD/fusionxt/gfx/weather"
	python3 -I -B - "$ROOT/scripts/asset_tools" "$SRC/op4ctf.wad" "$MOD/fusionxt/gfx/weather/snow.tga" <<'PY' || echo "note: snow texture skipped"
import sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
from extract_wad import read_wad
for name, image in read_wad(Path(sys.argv[2])):
    if name.lower() == "snow_01":
        image.save(sys.argv[3])
        break
PY
fi
echo "Opposing Force: $copied files copied, $kept already there (from $SRC)"
