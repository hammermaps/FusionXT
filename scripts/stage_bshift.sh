#!/usr/bin/env bash
# Copies models, sounds and sprites of an installed Half-Life: Blue Shift (Steam app 130) to mod/fusionxt.
# Only files which neither mod/fusionxt nor mod/valve have (and sentences, which are appended), nothing is replaced.
# Needs the game, its data must not be committed. stage_mod.sh calls it. Usage: scripts/stage_bshift.sh [path to the "bshift" folder]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"
SRC="${1:-${BSHIFT_DIR:-}}"

if [ -z "$SRC" ]; then
	for steam in "$HOME/.steam/steam" "$HOME/.steam/debian-installation" "$HOME/.local/share/Steam" \
		"$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam" "$HOME/snap/steam/common/.local/share/Steam"; do
		list="$steam/steamapps/libraryfolders.vdf"
		[ -f "$list" ] || continue
		while IFS= read -r library; do
			if [ -d "$library/steamapps/common/Half-Life/bshift" ]; then
				SRC="$library/steamapps/common/Half-Life/bshift"
				break 2
			fi
		done < <(sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"/\1/p' "$list")
	done
fi
if [ -z "$SRC" ] || [ ! -d "$SRC/models" ]; then
	echo "note: no Blue Shift found, its data is optional"
	exit 0
fi
if [ ! -d "$MOD/fusionxt" ]; then
	echo "error: $MOD/fusionxt is missing, run stage_mod.sh first" >&2
	exit 1
fi

copied=0
kept=0
while IFS= read -r -d '' file; do
	# the base game is searched after fusionxt, a copy there would hide its file
	if [ -e "$MOD/fusionxt/$file" ] || [ -e "$MOD/valve/$file" ]; then
		kept=$((kept + 1))
		continue
	fi
	mkdir -p "$MOD/fusionxt/$(dirname "$file")"
	cp "$SRC/$file" "$MOD/fusionxt/$file"
	copied=$((copied + 1))
done < <(cd "$SRC" && find models sound sprites -type f -iregex '.*\.\(mdl\|wav\|spr\)' -print0)
# Sentences: what the own file doesn't know at all is appended (Rosenberg ...). Groups are
# only taken as a whole, the ones which exist already stay as they are.
if [ -f "$SRC/sound/sentences.txt" ] && [ -f "$MOD/fusionxt/sound/sentences.json" ]; then
	python3 -I "$ROOT/scripts/txt_to_json.py" append-sentences "$MOD/fusionxt/sound/sentences.json" "$SRC/sound/sentences.txt" "Blue Shift"
fi
echo "Blue Shift: $copied files copied, $kept already there (from $SRC)"
