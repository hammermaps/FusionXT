#!/usr/bin/env bash
# Converts the text data of Half-Life and of the mods into the JSON files which the game reads.
# Runs at the end of stage_mod.sh. The files of mod/valve are left as they are.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"

# convert <kind> <name without extension>
convert()
{
	local own="$MOD/fusionxt/$2.txt" base="$MOD/valve/$2.txt" target="$MOD/fusionxt/$2.json" source=""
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
convert titles titles
convert cdaudio media/cdaudio

# the sprite lists of the HUD and of the weapons
while IFS= read -r list; do
	convert hud_sprites "sprites/$list"
done < <(for dir in "$MOD/fusionxt/sprites" "$MOD/valve/sprites"; do
	[ -d "$dir" ] && find "$dir" -maxdepth 1 -type f \( -name 'hud.txt' -o -name 'weapon_*.txt' \) -printf '%f\n'
done | sed 's/\.txt$//' | sort -u)

# the captions; the colors of the speakers were a file of their own
SOUND="$MOD/fusionxt/sound"
for own in "$SOUND"/captions.txt "$SOUND"/captions_*.txt; do
	[ -f "$own" ] && [ "$(basename "$own")" != captions_profiles.txt ] || continue
	target="${own%.txt}.json"
	if [ ! -f "$target" ]; then
		source="$(mktemp)"
		if [ "$(basename "$own")" = captions.txt ] && [ -f "$SOUND/captions_profiles.txt" ]; then
			cat "$SOUND/captions_profiles.txt" > "$source"
			echo >> "$source"
		fi
		cat "$own" >> "$source"
		python3 -I "$ROOT/scripts/txt_to_json.py" captions "$source" "$target"
		rm -f "$source"
		echo "converted ${own#"$MOD"/} to ${target#"$MOD"/}"
	fi
	rm -f "$own"
done
rm -f "$SOUND/captions_profiles.txt"
