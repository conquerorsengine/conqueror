#!/bin/bash
# Release / CI check on Windows: the Launcher starts (a software Direct3D 11 device on the runner), compiles every post-process shader
# through the Direct3D translation layer (DxGL + FXC) and quits; a shader that does not link ("Shader 'X' link error", HLSL error Xnnnn) fails
# the job (0.58.0: the TAA shaders did not link on Windows: error X3511)
# usage: check_windows_start.sh <bin folder>
set -u
BIN="${1:?usage: check_windows_start.sh <bin folder>}"
cd "$BIN"
SCRIPT="${RUNNER_TEMP:-/tmp}/cq_start.txt"
printf 'timeout 900\nwait 300\nquit\n' > "$SCRIPT"
rm -f Conqueror*.log
OUT="${RUNNER_TEMP:-/tmp}/cq_start_out.txt"
CQ_AUTOMATION="$(cygpath -w "$SCRIPT" 2>/dev/null || echo "$SCRIPT")" timeout 1200 ./conquerorslauncher.exe > "$OUT" 2>&1
echo "launcher exit code: $?"
ls -la Conqueror*.log 2>/dev/null || { echo "no log file written"; exit 1; }
grep -a -h -E "Graphics backend|Device:" Conqueror.log | head -4
# grep -a: the log can hold bytes that make grep say "binary file matches" and print nothing (0.58 negative test: the check passed with the error in the log)
if grep -a -h -E "link error|error X[0-9]+|rejected by the driver" Conqueror*.log "$OUT" | head -30 | grep -a .; then
    echo "SHADER ERRORS in the log above"
    exit 1
fi
grep -a -q "TextRenderer initialized" Conqueror.log || { echo "the Launcher did not get past the start"; tail -30 Conqueror.log; exit 1; }
echo "the Launcher started and every shader linked"
