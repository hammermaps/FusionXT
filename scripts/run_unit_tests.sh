#!/usr/bin/env bash
# Builds and runs the C++ tests of tests/ into build/unit_tests (Linux; hdr_framebuffer_test needs Windows).
# Needs the vcpkg headers and libraries of a configured build.
#   scripts/run_unit_tests.sh [name ...]
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
OUT=build/unit_tests
VCPKG=build/vcpkg_installed/x64-linux
mkdir -p "$OUT"

config=game_shared/config_file.cpp
pxwm=common/worldformat/pxwm.cpp
runtime="$pxwm common/worldformat/pxwm_runtime.cpp"

# sources which a test needs besides its own file; a new test without them is listed here
declare -A sources=(
	[caption_file]="client/caption_file.cpp $config"
	[config_file]="$config"
	[dialogue_set]="game_shared/dialogue_set.cpp $config"
	[effect_light_set]="game_shared/effect_light_set.cpp $config"
	[footprint_set]="game_shared/footprint_set.cpp $config"
	[hud_config]="client/hud_config.cpp $config"
	[hud_sprite_set]="game_shared/hud_sprite_set.cpp $config"
	[inventory_set]="game_shared/inventory_set.cpp $config"
	[landscape_file]="$config"
	[map_config_set]="game_shared/map_config_set.cpp"
	[material_set]="game_shared/material_set.cpp $config"
	[object_hint_set]="game_shared/object_hint_set.cpp $config"
	[pxwm_c_api]="$runtime common/worldformat/pxwm_c_api.cpp"
	[pxwm_format]="$pxwm $OUT/pxwm_meta.o"
	[pxwm_runtime]="$runtime"
	[sentence_set]="$config"
	[sound_scripts]="game_shared/sound_scripts.cpp $config"
	[visual_set]="game_shared/visual_set.cpp $config"
	[warpball_set]="game_shared/warpball_set.cpp game_shared/visual_set.cpp game_shared/sound_scripts.cpp $config"
	[weapon_template_set]="game_shared/weapon_template_set.cpp game_shared/weapon_template_base.cpp $config"
)
# tests which read data of the repository
declare -A arguments=(
	[effect_light_set]="game_dir/scripts/effect_lights.json"
	# the format test writes the map which the runtime test reads
	[pxwm_format]="$OUT/fixture.pxwm"
	[pxwm_runtime]="$OUT/fixture.pxwm"
)

names=("$@")
if [ ${#names[@]} -eq 0 ]; then
	for file in tests/*_test.cpp; do
		name=$(basename "$file" _test.cpp)
		[ "$name" = hdr_framebuffer ] || names+=("$name")
	done
fi

# the only C source
gcc -c -Icommon common/worldformat/pxwm_meta.c -o "$OUT/pxwm_meta.o" || exit 1

failed=0
for name in "${names[@]}"; do
	# word splitting of the lists is wanted
	if ! g++ -std=c++17 -fsanitize=address -Icommon -Ipublic -Igame_shared -Iclient -I"$VCPKG/include" \
		"tests/${name}_test.cpp" ${sources[$name]:-} -L"$VCPKG/lib" -llz4 -o "$OUT/${name}_test" 2> "$OUT/$name.log"; then
		echo "FAILED  $name: does not build, see $OUT/$name.log"
		failed=$((failed + 1))
	elif ! "$OUT/${name}_test" ${arguments[$name]:-} > "$OUT/$name.log" 2>&1; then
		echo "FAILED  $name: see $OUT/$name.log"
		failed=$((failed + 1))
	else
		echo "ok      $name"
	fi
done
echo "$failed failed"
[ "$failed" -eq 0 ]
