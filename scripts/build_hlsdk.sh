#!/usr/bin/env bash
# Baut hlsdk-portable (FWGS) in 64 Bit gegen die Schnittstellen unserer Engine und legt die
# Bibliotheken nach mod/valve, damit man aus dem Menue zu Half-Life wechseln kann.
# Laedt beim ersten Lauf den festgelegten Stand von GitHub. HL-SDK-Lizenz, nie committen.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="$ROOT/external/hlsdk-portable"
BUILD="$ROOT/build/hlsdk"
COMMIT=1db250cfe37e5c4ade9405b236de33ce1db6d17e
PATCH="$ROOT/patches/hlsdk-portable/fusionxt-interfaces.patch"

if [ ! -d "$SRC/.git" ]; then
	git init -q "$SRC"
	git -C "$SRC" remote add origin https://github.com/FWGS/hlsdk-portable.git
	git -C "$SRC" fetch -q --depth 1 origin "$COMMIT"
	git -C "$SRC" checkout -q FETCH_HEAD
fi

# die Patch-Datei schon angewendet?
if ! git -C "$SRC" apply --reverse --check "$PATCH" 2>/dev/null; then
	git -C "$SRC" apply "$PATCH"
fi

cmake -S "$SRC" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -D64BIT=ON
cmake --build "$BUILD" --parallel "${JOBS:-$(nproc)}"

if [ -d "$ROOT/mod/valve" ]; then
	install -D "$BUILD/cl_dll/client_amd64.so" "$ROOT/mod/valve/cl_dlls/client_amd64.so"
	install -D "$BUILD/dlls/hl_amd64.so" "$ROOT/mod/valve/dlls/hl_amd64.so"
	echo "Bibliotheken nach mod/valve kopiert"
else
	echo "mod/valve fehlt, Bibliotheken liegen in $BUILD"
fi
