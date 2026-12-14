#!/usr/bin/env bash
# Conqueror's Engine: a Linux AppImage of the editor (the Launcher starts). usage:
#   make_appimage.sh <the extracted editor archive: bin/ lib/ Tools/> <version> <x86_64|aarch64> <out dir>
# The AppRun starts conquerorslauncher; the editor, the player and the shared libraries are inside (RUNPATH $ORIGIN/../lib).
set -euo pipefail
SRC=$1; VERSION=$2; ARCH=$3; OUT=$4
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
APPDIR=$(mktemp -d)/ConquerorsEngine.AppDir
mkdir -p "$APPDIR/usr" "$OUT"
cp -a "$SRC"/. "$APPDIR/usr/"
cp "$ROOT/Resources/Logo/AppIcon/conqueror_128.png" "$APPDIR/conquerorsengine.png"
cat > "$APPDIR/conquerorsengine.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Conqueror's Engine
Comment=Game engine and editor
Exec=conquerorslauncher
Icon=conquerorsengine
Categories=Development;IDE;
Terminal=false
DESKTOP
cat > "$APPDIR/AppRun" <<'APPRUN'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
cd "$HERE/usr/bin"
exec "$HERE/usr/bin/conquerorslauncher" "$@"
APPRUN
chmod +x "$APPDIR/AppRun"
TOOL=$(mktemp -d)/appimagetool
curl -fsSL --retry 3 -o "$TOOL" "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage"
chmod +x "$TOOL"
# --appimage-extract-and-run: no FUSE on the runner
ARCH=$ARCH "$TOOL" --appimage-extract-and-run "$APPDIR" "$OUT/conquerorsengine-$VERSION-linux-$ARCH.AppImage"
