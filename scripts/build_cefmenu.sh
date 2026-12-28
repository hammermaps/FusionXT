#!/usr/bin/env bash
# Builds the program of the HTML main menu (utils/cefmenu) to build/cefmenu/bin.
# Needs the unpacked CEF binary package in external/cef/unpacked (CEF_ROOT).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CEF_ROOT="${CEF_ROOT:-$ROOT/external/cef/unpacked}"
if [ ! -f "$CEF_ROOT/cmake/FindCEF.cmake" ]; then
	echo "no CEF package in $CEF_ROOT (https://cef-builds.spotifycdn.com, linux64 minimal)" >&2
	exit 1
fi
cmake -S "$ROOT/utils/cefmenu" -B "$ROOT/build/cefmenu" -G Ninja -DCEF_ROOT="$CEF_ROOT" -DCMAKE_BUILD_TYPE=Release
cmake --build "$ROOT/build/cefmenu" ${JOBS:+-j "$JOBS"}
