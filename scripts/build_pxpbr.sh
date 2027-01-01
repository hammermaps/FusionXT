#!/usr/bin/env bash
# Build pxpbr (utils/pxmaptools/Pbr, .NET 10 with TorchSharp) into build/pxpbr and fetch its models.
# Apart from build_pxmaptools.sh because the libraries for the graphics card are several GB.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUTPUT="${PXPBR_BUILD_DIR:-$ROOT/build/pxpbr}"
export DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1

cd "$ROOT/utils/pxmaptools"
dotnet publish Pbr/PxPbr.csproj -c Release -r "${PXMAPTOOLS_RID:-linux-x64}" -p:UseSharedCompilation=false -o "$OUTPUT"

if [ ! -f "$OUTPUT/pbrify/1x-PBRify_NormalV3.pth" ]; then
	temp="$(mktemp -d)"
	curl -fL -o "$temp/pbrify.zip" https://github.com/Kim2091/PBRify_Remix/releases/download/v1.7.2/PBRify_Remix-1.7.2.zip
	mkdir -p "$OUTPUT/pbrify"
	unzip -joq "$temp/pbrify.zip" '*/Models/1x-*.pth' '*/LICENSE' -d "$OUTPUT/pbrify"
	rm -rf "$temp"
fi
echo "pxpbr: $OUTPUT"
