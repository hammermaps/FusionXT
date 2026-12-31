#!/usr/bin/env bash
# Builds the FFmpeg libraries for the movie playback of the engine into build/ffmpeg/install:
# shared, LGPL, decoders and demuxers only, no network. build_xash3d.sh and stage_mod.sh use
# them when they exist. Without nasm on the system its Debian package is only unpacked below
# build/ffmpeg/deps, nothing is installed.
# With --windows the DLLs for 64 bit Windows are cross compiled with MinGW (unpacked there too
# if the system has none) into build/ffmpeg/install-win64.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION=9.1
# release signed with key FCF986EA15E6E293A5644F10B4322F04D67658D8
SHA256=1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433
BUILD="${FFMPEG_BUILD_DIR:-$ROOT/build/ffmpeg}"
JOBS="${JOBS:-$(nproc)}"

windows=
case "${1:-}" in
--windows) windows=1 ;;
"") ;;
*) echo "usage: $0 [--windows]" >&2; exit 1 ;;
esac

PREFIX="$BUILD/install${windows:+-win64}"
OBJ="$BUILD/obj${windows:+-win64}"
cross=()
threads=--enable-pthreads

mkdir -p "$BUILD/download" "$BUILD/src" "$OBJ"
archive="$BUILD/download/ffmpeg-$VERSION.tar.xz"
[ -f "$archive" ] || curl -fL --retry 3 -o "$archive" "https://ffmpeg.org/releases/ffmpeg-$VERSION.tar.xz"
echo "$SHA256  $archive" | sha256sum -c -
[ -f "$BUILD/src/ffmpeg-$VERSION/configure" ] || tar -xJf "$archive" -C "$BUILD/src"

if ! command -v nasm >/dev/null 2>&1; then
	if [ ! -x "$BUILD/deps/usr/bin/nasm" ]; then
		mkdir -p "$BUILD/packages"
		(cd "$BUILD/packages" && apt-get download nasm)
		dpkg-deb -x "$BUILD"/packages/nasm_*.deb "$BUILD/deps"
	fi
	export PATH="$BUILD/deps/usr/bin:$PATH"
fi

if [ -n "$windows" ]; then
	threads=--enable-w32threads
	triplet=x86_64-w64-mingw32
	compiler="/usr/bin/$triplet-gcc-posix"
	sysroot=()
	if [ ! -x "$compiler" ]; then
		compiler="$BUILD/deps/usr/bin/$triplet-gcc-posix"
		if [ ! -x "$compiler" ]; then
			mkdir -p "$BUILD/packages"
			(cd "$BUILD/packages" && apt-get download binutils-mingw-w64-x86-64 gcc-mingw-w64-base \
				gcc-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix-runtime mingw-w64-common mingw-w64-x86-64-dev)
			for package in "$BUILD"/packages/*mingw*.deb; do
				dpkg-deb -x "$package" "$BUILD/deps"
			done
		fi
		sysroot=(--sysroot="$BUILD/deps")
		# windres preprocesses with the compiler name without the thread model
		printf '#!/bin/sh\nexec "%s" --sysroot="%s" "$@"\n' "$compiler" "$BUILD/deps" > "$BUILD/deps/usr/bin/$triplet-gcc"
		chmod +x "$BUILD/deps/usr/bin/$triplet-gcc"
		export PATH="$BUILD/deps/usr/bin:$PATH"
	fi
	cross=(--enable-cross-compile --arch=x86_64 --target-os=mingw32 --cross-prefix=$triplet-
		--cc="$compiler ${sysroot[*]}" --extra-ldflags=-static-libgcc
		--extra-libs="-Wl,-Bstatic -lwinpthread -Wl,-Bdynamic")
fi

cd "$OBJ"
[ -f config.h ] || "$BUILD/src/ffmpeg-$VERSION/configure" --prefix="$PREFIX" "${cross[@]}" \
	--enable-shared --disable-static --disable-autodetect "$threads" --disable-programs --disable-doc \
	--disable-network --disable-encoders --disable-muxers --disable-avdevice --disable-avfilter
make -j"$JOBS"
make install
cp "$BUILD/src/ffmpeg-$VERSION/COPYING.LGPLv2.1" "$PREFIX/"
echo "FFmpeg $VERSION in $PREFIX"
