#!/usr/bin/env bash
# The disk image as a user meets it: the app is copied out of it and started; nothing of the build machine (its Homebrew packages, the
# build folder) may be needed. usage (on a Mac): check_mac_app.sh <the .dmg> [picture.png]
set -euo pipefail
DMG=$1; PICTURE=${2:-}
VOLUME=$(mktemp -d)/volume; HOME_DIR=$(mktemp -d)
hdiutil attach -nobrowse -readonly -mountpoint "$VOLUME" "$DMG" > /dev/null
test -L "$VOLUME/Applications"
cp -R "$VOLUME/Conqueror's Engine.app" "$HOME_DIR/"
hdiutil detach "$VOLUME" > /dev/null
APP="$HOME_DIR/Conqueror's Engine.app"
codesign --verify --strict "$APP"
HUB=$HOME_DIR/hub.txt; START=$HOME_DIR/start; touch "$START"; sleep 1
DYLD_PRINT_LIBRARIES=1 CQ_HUB_CONFIG_DIR="$HOME_DIR/config" "$APP/Contents/MacOS/conquerorslauncher" > "$HUB" 2>&1 & PID=$!
# Until its window is there (a slow machine that has just started needs 20 s and more)
for i in $(seq 120); do grep -q "Window shown" "$HUB" && break; kill -0 $PID 2>/dev/null || break; sleep 1; done
sleep 4
if ! kill -0 $PID 2>/dev/null; then echo "The Launcher ended:"; grep -v "dyld\[" "$HUB" | tail -40; exit 1; fi
grep -q "Window shown" "$HUB" || { echo "the Launcher has no window after 120 s"; grep -v "dyld\[" "$HUB" | tail -20; exit 1; }
[ -n "$PICTURE" ] && screencapture -x "$PICTURE" || true
kill $PID; wait $PID 2>/dev/null || true
grep -v "dyld\[" "$HUB" | head -40
grep "Working Directory" "$HUB" | grep -q "Contents/Resources/engine/bin" || { echo "the Launcher did not find its files"; exit 1; }
if grep -E "dyld\[" "$HUB" | grep -E "/opt/homebrew|/usr/local/(opt|Cellar|lib)"; then echo "libraries of the build machine were loaded"; exit 1; fi
if grep -E "Failed to open file|Could not read file" "$HUB" | grep -v "dyld\["; then echo "the Launcher did not find some of its files"; exit 1; fi
WRITTEN=$(find "$APP" -newer "$START" | head)
[ -z "$WRITTEN" ] || { echo "the Launcher wrote into its own bundle:"; echo "$WRITTEN"; exit 1; }
codesign --verify --strict --verbose=2 "$APP"
"$APP/Contents/Resources/engine/bin/cqs" --help > /dev/null 2>&1 || [ $? -lt 126 ] || { echo "cqs does not start"; exit 1; }
# The player of the package runs a game from another folder (a copy: a game writes its log beside the program)
cp -R "$APP/Contents/Resources/engine" "$HOME_DIR/engine"
python3 "$(dirname "$0")/../Tests/player_run.py" --runtime "$HOME_DIR/engine/bin/conquerorsruntime" --out "$HOME_DIR/player"
echo "ok: $APP starts"
