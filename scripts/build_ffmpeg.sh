#!/usr/bin/env bash
# Builds the FFmpeg libraries for the movie playback of the engine into build/ffmpeg/install:
# shared, LGPL, decoders and demuxers only, no network. build_xash3d.sh and stage_mod.sh use
# them when they exist. Without nasm on the system its Debian package is only unpacked below
# build/ffmpeg/deps, nothing is installed.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION=9.1
# release signed with key FCF986EA15E6E293A5644F10B4322F04D67658D8
SHA256=1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433
BUILD="${FFMPEG_BUILD_DIR:-$ROOT/build/ffmpeg}"
JOBS="${JOBS:-$(nproc)}"

mkdir -p "$BUILD/download" "$BUILD/src" "$BUILD/obj"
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

cd "$BUILD/obj"
[ -f config.h ] || "$BUILD/src/ffmpeg-$VERSION/configure" --prefix="$BUILD/install" \
	--enable-shared --disable-static --disable-autodetect --enable-pthreads --disable-programs --disable-doc \
	--disable-network --disable-encoders --disable-muxers --disable-avdevice --disable-avfilter
make -j"$JOBS"
make install
cp "$BUILD/src/ffmpeg-$VERSION/COPYING.LGPLv2.1" "$BUILD/install/"
echo "FFmpeg $VERSION in $BUILD/install"
