#!/usr/bin/env bash
# Converts the text data of Half-Life and of the mods into the JSON files which the game reads.
# Runs at the end of stage_mod.sh. The files of mod/valve are left as they are.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"

# convert <kind> <name without extension>
convert()
{
	local own="$MOD/primext/$2.txt" base="$MOD/valve/$2.txt" target="$MOD/primext/$2.json" source=""
	if [ -f "$own" ]; then source="$own"; elif [ -f "$base" ]; then source="$base"; fi
	[ -n "$source" ] || return 0
	if [ ! -f "$target" ]; then
		mkdir -p "$(dirname "$target")"
		python3 -I "$ROOT/scripts/txt_to_json.py" "$1" "$source" "$target"
		echo "converted ${source#"$MOD"/} to ${target#"$MOD"/}"
	fi
	rm -f "$own"
}

convert materials sound/materials
convert sentences sound/sentences

# the sprite lists of the HUD and of the weapons
while IFS= read -r list; do
	convert hud_sprites "sprites/$list"
done < <(for dir in "$MOD/primext/sprites" "$MOD/valve/sprites"; do
	[ -d "$dir" ] && find "$dir" -maxdepth 1 -type f \( -name 'hud.txt' -o -name 'weapon_*.txt' \) -printf '%f\n'
done | sed 's/\.txt$//' | sort -u)
