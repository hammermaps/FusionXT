#!/usr/bin/env bash
# Builds story_test into mod/fusionxt/maps. In the game: map story_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/story_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/story_test" > "$MAPS/story_test.build" 2>&1 || { echo "story_test: $tool failed, see $MAPS/story_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/story_test.log" 2>/dev/null && echo "story_test has a leak"
rm -f "$MAPS/story_test.build"
cp "$ROOT/game_dir/maps/story_test_dialogues.json" "$MAPS/"
