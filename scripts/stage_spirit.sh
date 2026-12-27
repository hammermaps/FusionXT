#!/usr/bin/env bash
# Copies the demo map of Spirit of Half-Life (submodule external/spirit-of-half-life)
# into the staged game and writes its entities for our game (spirit_convert.py).
# The map is not ours: it stays in mod/, never commit it.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MAP="$ROOT/external/spirit-of-half-life/Spirit/maps/spiritdemo.bsp"
MOD="${MOD:-$ROOT/mod}"
DEST="$MOD/primext/maps"

if [[ ! -f "$MAP" || ! -d "$MOD/primext" ]]; then
	echo "stage_spirit: no Spirit demo map or no staged game, skipped"
	exit 0
fi

mkdir -p "$DEST"
cp "$MAP" "$DEST/spiritdemo.bsp"
python3 "$ROOT/scripts/spirit_convert.py" "$DEST/spiritdemo.bsp" "$DEST/spiritdemo.ent"
echo "stage_spirit: maps/spiritdemo (map spiritdemo)"
