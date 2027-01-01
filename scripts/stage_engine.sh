#!/usr/bin/env bash
# Copies the engine with its libraries (SDL3, FFmpeg) and the shaders of the Vulkan renderer into a folder which
# holds the game. Used by stage_mod.sh and by the automatic builds.
#   scripts/stage_engine.sh <folder>      the game folder is <folder>/fusionxt
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="$(mkdir -p "$1/fusionxt" && cd "$1" && pwd)"

# xash3d loader and engine libraries stay in mod root.
XASH="$ROOT/xash3d/build"
if [ -f "$XASH/game_launch/xash3d" ]; then
	cp -a "$XASH/game_launch/xash3d" "$MOD/"
elif [ -f "$XASH/game_launch/xash" ]; then
	cp -a "$XASH/game_launch/xash" "$MOD/"
fi
for artifact in \
	"engine/libxash.so" \
	"engine/libxash_ded.so" \
	"ref/gl/libref_gl.so" \
	"filesystem/filesystem_stdio.so" \
	"3rdparty/mainui/libmenu.so" \
	"3rdparty/extras/extras.pk3"; do
	if [ -f "$XASH/$artifact" ]; then
		cp -a "$XASH/$artifact" "$MOD/"
	fi
done
for ref in "$XASH"/ref/*/libref*.so; do
	if [ -f "$ref" ]; then
		cp -a "$ref" "$MOD/"
	fi
done

# SDL3 runtime for engine: from build_sdl3.sh, otherwise from ~/.local/opt/xashdeps.
DEPS="${XASHDEPS_ROOT:-$HOME/.local/opt/xashdeps}"
SDL3_PREFIX="${SDL3_PREFIX:-$ROOT/build/sdl3/install}"
if [ -e "$SDL3_PREFIX/lib/libSDL3.so.0" ]; then
	cp -a "$SDL3_PREFIX/lib/libSDL3.so.0"* "$MOD/"
elif [ -e "$DEPS/usr/lib/x86_64-linux-gnu/libSDL3.so.0" ]; then
	cp -a "$DEPS/usr/lib/x86_64-linux-gnu/libSDL3.so.0"* "$MOD/"
fi

# FFmpeg for movie playback, from build_ffmpeg.sh
FFMPEG_PREFIX="${FFMPEG_PREFIX:-$ROOT/build/ffmpeg/install}"
for lib in avutil swresample swscale avcodec avformat; do
	if [ -e "$FFMPEG_PREFIX/lib/lib$lib.so" ]; then
		cp -a "$FFMPEG_PREFIX/lib/lib$lib.so."* "$MOD/"
	fi
done
# on Windows the DLLs of build_ffmpeg.sh --windows
case "$(uname -s)" in
MINGW*|MSYS*)
	FFMPEG_PREFIX="$ROOT/build/ffmpeg/install-win64"
	if [ -d "$FFMPEG_PREFIX/bin" ]; then
		cp "$FFMPEG_PREFIX"/bin/*.dll "$MOD/"
	fi ;;
esac
if [ -f "$FFMPEG_PREFIX/COPYING.LGPLv2.1" ]; then
	cp "$FFMPEG_PREFIX/COPYING.LGPLv2.1" "$MOD/FFmpeg-LICENSE.txt"
fi

# Vulkan renderer shaders and map data. Shaders are loaded by ref_vk through
# the game filesystem, so stage them into the active gamedir.
if [ -d "$XASH/ref/vk/shaders" ]; then
	cp -a "$XASH/ref/vk/shaders/." "$MOD/fusionxt/"
fi
if [ -d "$ROOT/xash3d/ref/vk/data" ]; then
	cp -a "$ROOT/xash3d/ref/vk/data/." "$MOD/"
fi
