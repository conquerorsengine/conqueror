#!/usr/bin/env bash
# 316: the DirectX Shader Compiler runtime (dxcompiler.dll + dxil.dll, Windows only). The hardware ray query on Direct3D 12 (DXR 1.1
# inline ray tracing) needs Shader Model 6.5: the translation layer compiles the compute shaders with ray queries to DXIL with DXC, dxil.dll
# signs it. If the DLLs are not next to the editor (build/bin), Direct3D 12 does ray tracing with the compute BVH. dxcompiler.dll (LLVM /
# NCSA and MIT) and dxil.dll (Microsoft's distribution license) may be shipped with the game (the license files are copied with the DLLs).
# CMake: -DCQ_DXC_DIR=<folder> copies them into bin/ at build time; Build Settings carries the DLLs next to the player into Windows games.
#
#   Tools/DXC/fetch-dxc.sh <folder> [x64|arm64]
set -euo pipefail
DXC_TAG="v1.9.2609"
DXC_ZIP="dxc_2026_09_29.zip"
DEST="${1:?usage: $0 <folder> [x64|arm64]}"
ARCH="${2:-x64}"
case "$ARCH" in x64|arm64) ;; *) echo "arch must be x64 or arm64" >&2; exit 1 ;; esac
TMP="$(mktemp -d)"
trap 'rm -rf -- "$TMP"' EXIT
curl -sSfL -o "$TMP/dxc.zip" "https://github.com/microsoft/DirectXShaderCompiler/releases/download/${DXC_TAG}/${DXC_ZIP}"
mkdir -p "$DEST"
PY_BIN="python3"; command -v python3 >/dev/null 2>&1 || PY_BIN="python"
"$PY_BIN" -I - "$TMP/dxc.zip" "$DEST" "$ARCH" <<'PY'
import sys, zipfile, os
z = zipfile.ZipFile(sys.argv[1])
arch = sys.argv[3]
for n in z.namelist():
    p = n.replace('\\', '/')
    base = p.split('/')[-1]
    if p.startswith('bin/%s/' % arch) and base in ('dxcompiler.dll', 'dxil.dll'):
        open(os.path.join(sys.argv[2], base), 'wb').write(z.read(n))
    elif ('LICENSE' in base.upper() or 'LICENCE' in base.upper()) and not p.startswith('inc/'):
        open(os.path.join(sys.argv[2], 'DXC-' + base), 'wb').write(z.read(n))
PY
for f in dxcompiler.dll dxil.dll; do [ -f "$DEST/$f" ] || { echo "$f ($ARCH) not found in $DXC_ZIP" >&2; exit 1; }; done
echo "dxcompiler.dll, dxil.dll ($ARCH) and their licenses are in $DEST"
