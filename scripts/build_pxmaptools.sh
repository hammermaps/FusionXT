#!/usr/bin/env bash
# Build pxterrain, pxmap2mdl, pxfoliage, pxlandscape, pxdata, pxlauncher, pxbrush, pxvoice and pxmaterials (utils/pxmaptools, .NET 10) into build/pxmaptools.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUTPUT="${PXMAPTOOLS_BUILD_DIR:-$ROOT/build/pxmaptools}"

if ! command -v dotnet >/dev/null 2>&1 || ! dotnet --list-sdks 2>/dev/null | grep -Eq '^10\.'; then
	echo "error: pxmaptools needs the .NET 10 SDK" >&2
	exit 1
fi

export DOTNET_CLI_TELEMETRY_OPTOUT=1
export DOTNET_NOLOGO=1

# global.json is looked up from the working directory
cd "$ROOT/utils/pxmaptools"
# one platform only, else the graphics libraries of pxfoliage come for all of them
case "$(uname -s)" in
	MINGW*|MSYS*|CYGWIN*) RID="${PXMAPTOOLS_RID:-win-x64}" ;;
	Darwin) RID="${PXMAPTOOLS_RID:-osx-x64}" ;;
	*) RID="${PXMAPTOOLS_RID:-linux-x64}" ;;
esac

for project in Terrain/PxTerrain.csproj Map2Mdl/PxMap2Mdl.csproj Foliage/PxFoliage.csproj Landscape/PxLandscape.csproj DataEditor/PxData.csproj Launcher/PxLauncher.csproj Brush/PxBrush.csproj Voice/PxVoice.csproj Materials/PxMaterials.csproj; do
	dotnet publish "$project" -c "${PXMAPTOOLS_CONFIG:-Release}" -r "$RID" --self-contained false -p:UseSharedCompilation=false -o "$OUTPUT"
done
mkdir -p "$OUTPUT/help"
cp "$ROOT/utils/pxmaptools/README.md" "$OUTPUT/help/pxmaptools.md"
for readme in "$ROOT"/utils/pxmaptools/*/README.md; do
	cp "$readme" "$OUTPUT/help/$(basename "$(dirname "$readme")").md"
done
echo "pxmaptools: $OUTPUT"
