#!/usr/bin/env bash
# Builds video_test into mod/fusionxt/maps. In the game: map video_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/video_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/video_test" > "$MAPS/video_test.build" 2>&1 || { echo "video_test: $tool failed, see $MAPS/video_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/video_test.log" 2>/dev/null && echo "video_test has a leak"
rm -f "$MAPS/video_test.build"
cp "$ROOT/game_dir/maps/video_test_dialogues.json" "$MAPS/"
