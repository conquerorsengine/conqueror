#!/usr/bin/env bash
# "Conqueror's Engine.app" in a disk image, from the editor archive. usage (on a Mac):
#   make_mac_app.sh <the extracted editor archive: bin/ lib/ Tools/ conqueror-install.json> <version> <arm64|x86_64> <out dir>
# The Launcher is the app's program (Contents/MacOS); everything else is a resource of the bundle (Contents/Resources/engine), so the
# bundle can be signed as a whole. Signed ad hoc (no Apple developer account): the first start needs System Settings > Privacy &
# Security > Open Anyway.
set -euo pipefail
SRC=$1; VERSION=$2; ARCH=$3; OUT=$4
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
STAGE=$(mktemp -d)
APP="$STAGE/Conqueror's Engine.app"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$OUT"
cp -R "$SRC" "$APP/Contents/Resources/engine"
cp "$SRC/bin/conquerorslauncher" "$APP/Contents/MacOS/conquerorslauncher"

ICONS=$(mktemp -d)/AppIcon.iconset; mkdir -p "$ICONS"
for s in 16 32 128 256 512; do
  cp "$ROOT/Resources/Logo/AppIcon/conqueror_$s.png" "$ICONS/icon_${s}x${s}.png"
  cp "$ROOT/Resources/Logo/AppIcon/conqueror_$((s * 2)).png" "$ICONS/icon_${s}x${s}@2x.png"
done
iconutil -c icns "$ICONS" -o "$APP/Contents/Resources/AppIcon.icns"

MINIMUM=$(otool -l "$SRC/bin/conquerorslauncher" | awk '/LC_BUILD_VERSION/ { f = 1 } f && $1 == "minos" { print $2; exit }')
cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Conqueror's Engine</string>
    <key>CFBundleDisplayName</key><string>Conqueror's Engine</string>
    <key>CFBundleIdentifier</key><string>com.conquerorsengine.launcher</string>
    <key>CFBundleExecutable</key><string>conquerorslauncher</string>
    <key>CFBundleIconFile</key><string>AppIcon</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$VERSION</string>
    <key>CFBundleVersion</key><string>$VERSION</string>
    <key>LSMinimumSystemVersion</key><string>${MINIMUM:?}</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.developer-tools</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
plutil -lint "$APP/Contents/Info.plist"

# Inside out: the programs and libraries first, then the bundle (its signature covers every file)
find "$APP/Contents/Resources/engine" -type f \( -perm -u+x -o -name '*.dylib' -o -name '*.so' \) -print0 | while IFS= read -r -d '' f; do
  file -b "$f" | grep -q '^Mach-O' && codesign --force --sign - "$f" || true
done
codesign --force --sign - "$APP"
codesign --verify --strict --verbose=2 "$APP"

ln -s /Applications "$STAGE/Applications"
hdiutil create -volname "Conqueror's Engine $VERSION" -srcfolder "$STAGE" -ov -format UDZO "$OUT/conquerorsengine-$VERSION-macos-$ARCH.dmg"
