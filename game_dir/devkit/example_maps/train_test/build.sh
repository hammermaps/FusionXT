#!/usr/bin/env bash
# Builds train_test into mod/fusionxt/maps. In the game: map train_test
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MAPS="$ROOT/mod/fusionxt/maps"
TOOLS="${TOOLS:-$ROOT/mod/sdk}"

python3 "$HERE/make.py" "$MAPS/train_test.map"
for tool in "pxcsg -format pxwm" pxbsp pxvis pxrad; do
	"$TOOLS"/$tool "$MAPS/train_test" > "$MAPS/train_test.build" 2>&1 || { echo "train_test: $tool failed, see $MAPS/train_test.build"; exit 1; }
done
grep -q "LEAK in hull" "$MAPS/train_test.log" 2>/dev/null && echo "train_test has a leak"
rm -f "$MAPS/train_test.build"
