#!/bin/bash
# CQ_RUNNER for Windows (CI): "<automation file> <project dir>"; runs the editor under cdb so that a silent death shows where it happened
# (the Direct3D 11 / WARP editor of the FPS template died 3 s after the start in the middle of the Arms_Male.glb import, without a crash report, in every
# probe run; on the user's laptop it happens now and then). CQ_PAGEHEAP=1 also turns the page heap on for the editor (a heap overrun then stops at the
# faulting write). The debugger output is printed (cdb_out*.txt, uploaded with the regression log).
CDB=$(ls /c/Program\ Files*/Windows\ Kits/10/Debuggers/x64/cdb.exe 2>/dev/null | head -1)
GFLAGS=$(ls /c/Program\ Files*/Windows\ Kits/10/Debuggers/x64/gflags.exe 2>/dev/null | head -1)
cd "$CQ_REGRESSION_BIN" || exit 1
export CQ_AUTOMATION="$(cygpath -w "$(realpath "$1")")" CQ_AUDIO_NULL=1
PROJ="$(cygpath -w "$2")"
OUT="cdb_out_${CQ_PAGEHEAP:-0}_$$.txt"
if [ -z "$CDB" ]; then
  echo "cdb: none, the editor runs without the debugger"
  timeout 600 ./conquerorsengine.exe "$PROJ"; echo "ENGINE_EXIT=$?"; exit 0
fi
[ -n "${CQ_PAGEHEAP:-}" ] && [ -n "$GFLAGS" ] && "$GFLAGS" /p /enable conquerorsengine.exe /full >/dev/null 2>&1
timeout 900 "$CDB" -g -G -c "!analyze -v; ~*kb 30; lm; q" ./conquerorsengine.exe "$PROJ" > "$OUT" 2>&1
code=$?
[ -n "${CQ_PAGEHEAP:-}" ] && [ -n "$GFLAGS" ] && "$GFLAGS" /p /disable conquerorsengine.exe >/dev/null 2>&1
echo "== cdb output ($OUT, last lines, noise removed):"
grep -a -v "^ModLoad\|ReturnHr\|^\*\*\*\|^>>>" "$OUT" | tail -n 120
# did the automation finish? (the regression reads the result file itself)
echo "ENGINE_EXIT=$code"
