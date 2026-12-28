#!/usr/bin/env bash
# The Android player in an emulator, the way a user has it: the small game of player_run.py is packaged as an APK, installed, started, its picture checked,
# sent to the background and brought back, turned, and closed; no crash, no "not responding", no shader error may be in the system's log.
# usage: android_emulator.sh <folder with x86_64/libconqueror.so> <output folder> [API level, default 34]
# Needs KVM (/dev/kvm), the Android SDK ($ANDROID_HOME) and a JDK. Ends the emulator it started
set -euo pipefail
LIBS=$1; OUT=$(mkdir -p "$2" && cd "$2" && pwd); API=${3:-34}; ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}}; PKG=com.conqueror.citest; IMAGE="system-images;android-$API;google_apis;x86_64"
WORK=$(mktemp -d); TOOLS=$(ls -d "$SDK"/cmdline-tools/*/bin | sort -V | tail -1); export ANDROID_AVD_HOME=$WORK/avd; mkdir -p "$ANDROID_AVD_HOME"
ADB="timeout 60 $SDK/platform-tools/adb"
finish() { if [ -n "${EMU:-}" ] && kill -0 "$EMU" 2>/dev/null; then $ADB emu kill > /dev/null 2>&1 || true; sleep 3; kill "$EMU" 2>/dev/null || true; fi; rm -rf "$WORK"; }
trap finish EXIT   # swangle: OpenGL ES through ANGLE as in Chrome; the emulator's old "swiftshader" counts the members of uniform blocks as single uniforms
fail() {
    echo "FAIL: $1"; [ -n "${2:-}" ] || $ADB logcat -d > "$OUT/logcat.txt" 2>/dev/null || true
    # A machine without a graphics card: now and then the emulator itself stands still (28 December: Android's own System UI "isn't responding", 20 s for a
    # touch; the screenshot command without an answer for 60 s). That says nothing about the game: the whole test again, twice at most
    if [ "${ATTEMPT:-1}" -lt 3 ] && { [ -n "${STUCK:-}" ] || grep -qE "ANR in com.android.systemui|\(server\) spent [0-9]{5,}ms" "$OUT/logcat.txt"; }; then
        echo "== the emulator itself stood still (attempt ${ATTEMPT:-1}): once more"; mkdir -p "$OUT/attempt${ATTEMPT:-1}"; mv "$OUT"/*.png "$OUT"/*.txt "$OUT/attempt${ATTEMPT:-1}/" 2>/dev/null || true
        finish; trap - EXIT; ATTEMPT=$((${ATTEMPT:-1} + 1)) exec bash "$0" "$LIBS" "$OUT" "$API"
    fi
    $ADB shell "run-as $PKG sh -c 'cat files/game/crash_dumps/*.txt'" > "$OUT/crash.txt" 2>/dev/null || true; $ADB shell "run-as $PKG sh -c 'cat files/game/*.log'" > "$OUT/Conqueror.log" 2>/dev/null || true
    # "Isn't responding": where every thread of the game stood (only root may read it)
    if grep -q "ANR in $PKG" "$OUT/logcat.txt"; then
        $ADB root > /dev/null 2>&1 || true; sleep 5; $ADB shell 'cat /data/anr/anr_* 2>/dev/null' > "$OUT/not_responding.txt" 2>/dev/null || true
        grep -m1 -A40 '^"main"' "$OUT/not_responding.txt" | cut -c1-160 || true
    fi
    head -40 "$OUT/crash.txt" || true; grep -E "$PKG|F DEBUG|libsigchain|Conqueror" "$OUT/logcat.txt" | tail -60 || true; exit 1
}

# The connection to a busy emulator breaks now and then ("error: closed"): that is not the end of the game
alive() {
    local answer; for i in 1 2 3 4 5 6; do
        answer=$($ADB shell "pidof $PKG || echo gone" 2>/dev/null | tr -d '\r'); [ "$answer" = gone ] && return 1; [ -n "$answer" ] && return 0
        kill -0 "$EMU" 2>/dev/null || { tail -20 "$OUT/emulator.txt"; fail "the emulator itself ended"; }
        timeout 60 "$SDK/platform-tools/adb" wait-for-device || true; sleep 3
    done; fail "no connection to the emulator"
}

echo "== the game as an APK"
python3 - "$ROOT" "$WORK/game" <<'P'
import sys; sys.path.insert(0, sys.argv[1] + "/Tools/Tests")
import pathlib, web_player; web_player.make_game(pathlib.Path(sys.argv[2]))
P
python3 "$ROOT/Tools/Android/package_apk.py" "$WORK/game" --lib-dir "$LIBS" --abi x86_64 --package $PKG --label "Conqueror CI" --out "$OUT/game.apk" | tail -3

echo "== emulator, Android API $API"
yes | "$TOOLS/sdkmanager" --licenses > /dev/null 2>&1 || true
"$TOOLS/sdkmanager" --install "$IMAGE" emulator platform-tools > "$OUT/sdkmanager.txt" 2>&1 || { tail -5 "$OUT/sdkmanager.txt"; exit 1; }
echo no | "$TOOLS/avdmanager" create avd -n citest -k "$IMAGE" -d pixel_6 --force > /dev/null
"$SDK/emulator/emulator" -avd citest -no-window -no-audio -no-boot-anim -no-snapshot -gpu swangle -memory 4096 -cores 4 > "$OUT/emulator.txt" 2>&1 & EMU=$!
for i in $(seq 300); do [ "$(timeout 20 "$SDK/platform-tools/adb" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ] && break; kill -0 $EMU 2>/dev/null || { tail -20 "$OUT/emulator.txt"; exit 1; }; sleep 2; done
[ "$($ADB shell getprop sys.boot_completed | tr -d '\r')" = 1 ] || fail "the emulator did not start"
# No windows of the system over the game: "Pixel Launcher isn't responding" (a slow machine) and the hint about the full screen
$ADB shell settings put global hide_error_dialogs 1; $ADB shell settings put secure immersive_mode_confirmations confirmed
$ADB shell settings put global window_animation_scale 0; $ADB shell input keyevent 82; $ADB logcat -G 16M
# A quarter of the pixels (every one is drawn by the processor), and the game starts when Android is through with its first start
$ADB shell wm size 540x1200; $ADB shell wm density 210
for i in $(seq 60); do load=$($ADB shell dumpsys cpuinfo 2>/dev/null | sed -n 's/^Load: \([0-9]*\).*/\1/p' | head -1 || true); [ "${load:-9}" -lt 3 ] && break; sleep 5; done; echo "the system is quiet after $((i * 5)) s (load ${load:-?})"

echo "== install and start"
timeout 300 "$SDK/platform-tools/adb" install -r "$OUT/game.apk"
$ADB logcat -c; $ADB shell am start -W -n $PKG/android.app.NativeActivity | tail -4
picture() {   # picture <name> <seconds>: until the smoke and the water are right
    local end=$((SECONDS + $2)); while [ $SECONDS -lt $end ]; do
        sleep 5; alive || fail "the game ended ($1)"
        $ADB exec-out screencap -p > "$OUT/$1.png" || { [ $? = 124 ] && STUCK=1; continue; }
        if python3 - "$ROOT" "$OUT/$1.png" > "$OUT/$1.txt" <<'P'
import sys; sys.path.insert(0, sys.argv[1] + "/Tools/Tests")
import web_player; ok, lines = web_player.check_picture(sys.argv[2]); print("\n".join(lines)); sys.exit(0 if ok else 1)
P
        then echo "$1: right"; cat "$OUT/$1.txt"; return; fi
    done; cat "$OUT/$1.txt"; fail "the picture is wrong ($1)"
}
picture started 240
echo "== touch, background and back, the screen turned the other way"
$ADB shell input tap 600 500; $ADB shell input swipe 300 500 900 500 400
$ADB shell input keyevent KEYCODE_HOME; sleep 4; alive || fail "the game ended in the background"
$ADB shell am start -n $PKG/android.app.NativeActivity > /dev/null; picture resumed 90
$ADB shell settings put system accelerometer_rotation 0; $ADB shell settings put system user_rotation 3; picture turned 90
echo "== ended and started ten times"
for i in $(seq 10); do
    $ADB shell am force-stop $PKG; sleep 1; $ADB shell am start -W -n $PKG/android.app.NativeActivity > /dev/null
    sleep 8; alive || fail "the game ended (start $i of 10)"
done
echo "all ten run"
echo "== closed with Back or by the system"
$ADB shell am force-stop $PKG; sleep 2; $ADB logcat -d > "$OUT/logcat.txt"
if grep -E "Process: $PKG|Process $PKG .*has died|ANR in $PKG|Conqueror.*(link error|compile error|\[CRITICAL\])" "$OUT/logcat.txt" | grep -v "Force stopping" | head -20 | grep .; then fail "errors in the system's log" kept; fi
grep -oE "OpenGL ES [0-9.]+|Graphics backend: .*|Vulkan [0-9.]+" "$OUT/logcat.txt" | sort | uniq -c | head -5
echo "PASS Android API $API"
