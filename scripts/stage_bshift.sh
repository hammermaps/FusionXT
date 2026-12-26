#!/usr/bin/env bash
# Copies models, sounds and sprites of an installed Half-Life: Blue Shift (Steam app 130) to mod/primext.
# Only files which neither mod/primext nor mod/valve have (and sentences, which are appended), nothing is replaced.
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
if [ ! -d "$MOD/primext" ]; then
	echo "error: $MOD/primext is missing, run stage_mod.sh first" >&2
	exit 1
fi

copied=0
kept=0
while IFS= read -r -d '' file; do
	# the base game is searched after primext, a copy there would hide its file
	if [ -e "$MOD/primext/$file" ] || [ -e "$MOD/valve/$file" ]; then
		kept=$((kept + 1))
		continue
	fi
	mkdir -p "$MOD/primext/$(dirname "$file")"
	cp "$SRC/$file" "$MOD/primext/$file"
	copied=$((copied + 1))
done < <(cd "$SRC" && find models sound sprites -type f -iregex '.*\.\(mdl\|wav\|spr\)' -print0)
# Sentences: what the own file doesn't know at all is appended (Rosenberg ...). Groups are
# only taken as a whole, the ones which exist already stay as they are.
if [ -f "$SRC/sound/sentences.txt" ] && [ -f "$MOD/primext/sound/sentences.txt" ]; then
	python3 -I - "$SRC/sound/sentences.txt" "$MOD/primext/sound/sentences.txt" <<'PY'
import re, sys

def entries(path):
	for line in open(path, 'rb').read().splitlines():
		words = line.split()
		if words and not words[0].startswith(b'//'):
			yield re.sub(rb'\d+$', b'', words[0]).upper(), line

known = {group for group, line in entries(sys.argv[2])}
new = [line for group, line in entries(sys.argv[1]) if group not in known]
if new:
	with open(sys.argv[2], 'ab') as out:
		out.write(b'\n// appended by stage_bshift.sh from Blue Shift\n' + b'\n'.join(new) + b'\n')
print(f'Blue Shift: {len(new)} sentences appended')
PY
fi
echo "Blue Shift: $copied files copied, $kept already there (from $SRC)"
