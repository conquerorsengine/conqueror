#!/bin/sh
# The player just built on FreeBSD, OpenBSD or NetBSD draws smoke and water: its own C library, X server (Xvfb) and software OpenGL
# usage: bsd_player.sh <folder with conquerorsruntime> <output folder>
BIN=$(cd "$1" && pwd); mkdir -p "$2"; OUT=$(cd "$2" && pwd); ROOT=$(cd "$(dirname "$0")/../../.." && pwd); uname -a
PY=$(ls /usr/local/bin/python3 /usr/pkg/bin/python3 /usr/local/bin/python3.[0-9]* /usr/pkg/bin/python3.[0-9]* 2>/dev/null | grep -v config | head -1)
XVFB=$(ls /usr/local/bin/Xvfb /usr/X11R6/bin/Xvfb /usr/X11R7/bin/Xvfb /usr/pkg/bin/Xvfb 2>/dev/null | head -1)
[ -n "$PY" ] && [ -n "$XVFB" ] || { echo "Python ($PY) or Xvfb ($XVFB) is missing"; exit 1; }
LD_LIBRARY_PATH=$BIN:$BIN/../lib:/usr/X11R7/lib:/usr/X11R6/lib:/usr/local/lib:/usr/pkg/lib; export LD_LIBRARY_PATH
missing=$(ldd "$BIN/conquerorsruntime" | grep -i "not found"); [ -z "$missing" ] || { echo "missing libraries: $missing"; exit 1; }
"$XVFB" :9 -screen 0 1280x720x24 > "$OUT/xvfb.txt" 2>&1 & X=$!; sleep 4
DISPLAY=:9 LIBGL_ALWAYS_SOFTWARE=1; export DISPLAY LIBGL_ALWAYS_SOFTWARE
status=0
"$PY" "$ROOT/Tools/Tests/player_run.py" --runtime "$BIN/conquerorsruntime" --out "$OUT" --seconds 900 || status=1
"$PY" "$ROOT/Tools/Tests/player_run.py" --runtime "$BIN/conquerorsruntime" --hdr-off --out "$OUT/hdr-off" --seconds 900 || status=1
kill $X; exit $status
