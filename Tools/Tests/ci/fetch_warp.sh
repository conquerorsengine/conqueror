#!/usr/bin/env bash
# Microsoft's newest software graphics device (WARP) beside the programs of a build folder, for tests with Direct3D 12 on a machine without a graphics
# card. The one inside Windows on ARM (windows-11-arm on GitHub, 28 December 2026) writes wrong machine code for the pixel shaders and ends the program
# usage: fetch_warp.sh <bin folder> <x64|arm64>
set -euo pipefail
VERSION=1.0.23; BIN=${1:?usage: $0 <bin folder> <x64|arm64>}; ARCH=${2:?usage: $0 <bin folder> <x64|arm64>}
WORK=$(mktemp -d); trap 'rm -rf -- "$WORK"' EXIT
curl -sSfL --retry 5 --retry-all-errors -o "$WORK/warp.zip" "https://api.nuget.org/v3-flatcontainer/microsoft.direct3d.warp/$VERSION/microsoft.direct3d.warp.$VERSION.nupkg"
PY=python3; command -v python3 > /dev/null 2>&1 || PY=python
"$PY" -I - "$WORK/warp.zip" "$BIN" "$ARCH" <<'P'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
names = [n for n in z.namelist() if n.lower().replace("\\", "/").endswith("/" + sys.argv[3] + "/d3d10warp.dll")]
if len(names) != 1:
    sys.exit("d3d10warp.dll for " + sys.argv[3] + " is not in the package: " + str(names))
with open(sys.argv[2] + "/d3d10warp.dll", "wb") as f:
    f.write(z.read(names[0]))
print(names[0], z.getinfo(names[0]).file_size, "bytes")
P
