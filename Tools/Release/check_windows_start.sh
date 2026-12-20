#!/bin/bash
# Release / CI check on Windows: the Launcher starts (a software Direct3D 11 device on the runner), compiles every post-process shader through the Direct3D
# translation layer (DxGL + FXC) and quits; a shader that does not link ("Shader 'X' link error", HLSL error Xnnnn) fails the job (0.58.0: the TAA shaders
# did not link on Windows: error X3511). Two starts (0.59.0: the first start took 77 seconds on a laptop, FXC compiled every shader there):
#   1. fills the shader cache in <bin>/ShaderCache/dxbc (CQ_DXBC_CACHE_DIR); this cache is shipped in the package;
#   2. starts again with NOTHING else cached and must be ready within CQ_START_BUDGET seconds (default 8): the first start of a user is this one.
# usage: check_windows_start.sh <bin folder>
set -u
BIN="${1:?usage: check_windows_start.sh <bin folder>}"
HERE="$(cd "$(dirname "$0")" && pwd)"   # before the cd: $0 is a relative path
cd "$BIN"
SCRIPT="${RUNNER_TEMP:-/tmp}/cq_start.txt"
OUT="${RUNNER_TEMP:-/tmp}/cq_start_out.txt"
BUDGET="${CQ_START_BUDGET:-8}"
printf 'timeout 900\nwait 300\nquit\n' > "$SCRIPT"
CACHE="$PWD/ShaderCache/dxbc"
mkdir -p "$CACHE"
WIN() { cygpath -w "$1" 2>/dev/null || echo "$1"; }

run_launcher() {   # run_launcher <label>
    rm -f Conqueror*.log
    echo "== Launcher start: $1"
    CQ_AUTOMATION="$(WIN "$SCRIPT")" timeout 1200 ./conquerorslauncher.exe > "$OUT" 2>&1
    echo "launcher exit code: $?"
    ls -la Conqueror*.log 2>/dev/null || { echo "no log file written"; exit 1; }
    grep -a -h -E "Graphics backend|Device:" ConquerorLauncher.log | head -4
    # grep -a: the log can hold bytes that make grep say "binary file matches" and print nothing (0.58 negative test: the check passed with the error in the log)
    if grep -a -h -E "link error|error X[0-9]+|rejected by the driver" Conqueror*.log "$OUT" | head -30 | grep -a .; then
        echo "SHADER ERRORS in the log above"
        exit 1
    fi
    grep -a -q "TextRenderer initialized" ConquerorLauncher.log || { echo "the Launcher did not get past the start"; tail -30 ConquerorLauncher.log; exit 1; }
}

CQ_DXBC_CACHE_DIR="$(WIN "$CACHE")" run_launcher "fills the shader cache"
echo "shader cache: $(ls "$CACHE" | wc -l) programs"
run_launcher "the user's first start (shipped cache only)"
python "$HERE/startup_time.py" ConquerorLauncher.log "LauncherLayer: Initialization complete" "$BUDGET" || { echo "the Launcher is too slow to start"; exit 1; }
echo "the Launcher started, every shader linked, and the first start is fast"
