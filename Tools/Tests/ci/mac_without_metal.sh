#!/usr/bin/env bash
# A Mac without Metal, Vulkan and an accelerated OpenGL (a virtual machine): the Launcher has to start with Apple's software OpenGL, make a project and open it
# in the editor, whose Game view draws. And when really nothing works the program has to say why: in its log and in a window (up to 0.59.17 the icon
# appeared in the Dock and vanished). usage (on a Mac): mac_without_metal.sh <bin folder> <output folder>
set -uo pipefail
BIN=$(cd "$1" && pwd); mkdir -p "$2"; OUT=$(cd "$2" && pwd); ROOT=$(cd "$(dirname "$0")/../../.." && pwd); S=0
bad() { echo "FAIL: $1"; S=1; }

echo "== software OpenGL: project, editor, Game view"
# (a frame takes two seconds there: measured on GitHub, 28 December)
export CQ_REGRESSION_BIN=$BIN CQ_PROCESS_TIMEOUT=${CQ_PROCESS_TIMEOUT:-1800} CQ_AUTOMATION_SLOWER=${CQ_AUTOMATION_SLOWER:-4}
rm -f "$BIN"/Conqueror*.log
CQ_GL_SOFTWARE=1 CQ_RENDERER=opengl python3 "$ROOT/Tools/Tests/regression.py" --report "$OUT/software" linux_smoke || bad "the editor on Apple's software OpenGL"
grep -aE "Graphics backend|Device|Renderer:" "$BIN/Conqueror.log" | tail -2 | tee "$OUT/device.txt"
grep -qi "software" "$OUT/device.txt" || bad "it was not the software renderer"

echo "== nothing works: OpenGL 4.6 does not exist on a Mac"
cd "$BIN" && CQ_RENDERER_ONLY=1 ./conquerorslauncher --opengl --gl=4.6 > "$OUT/nothing.txt" 2>&1 & PID=$!
for i in $(seq 60); do grep -q "Could not create\|This Mac offers" "$OUT/nothing.txt" && break; kill -0 $PID 2>/dev/null || break; sleep 1; done
sleep 4; screencapture -x "$OUT/nothing.png" || true
grep -a "This Mac offers" "$OUT/nothing.txt" || { bad "the reason is not written"; tail -20 "$OUT/nothing.txt"; }
if kill -0 $PID 2>/dev/null; then echo "the window with the reason waits for OK"; kill $PID; else bad "it ended without a window"; fi
wait $PID 2>/dev/null
[ $S = 0 ] && echo PASS; exit $S
