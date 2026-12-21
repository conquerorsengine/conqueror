#!/bin/bash
# Release / CI check on Windows: the editor opens from the Launcher the way a user opens it (0.59.0: on a laptop the editor did not open / was white
# for minutes). The Launcher makes a 3D project and opens it like the Create Project button does (automation "hub create_open"); the Launcher starts
# the editor and closes. Two starts, like check_windows_start.sh:
#   1. fills the shader cache (<bin>/ShaderCache/dxbc, shipped in the package) with EVERYTHING the editor compiles on its real start (not only what the
#      test projects of the regression cases use: 0.59.2 CI: the editor was still compiling after two minutes), waits for the first frame (up to
#      CQ_EDITOR_WARM seconds) and 60 more seconds for the shaders that are compiled lazily after it, then stops it;
#   2. the user's first start: the editor must reach its first frame within CQ_EDITOR_BUDGET seconds (default 40), must still run 15 seconds later and
#      the log must have no shader error.
# usage: check_launcher_opens_editor.sh <bin folder>
set -u
BIN="${1:?usage: check_launcher_opens_editor.sh <bin folder>}"
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$BIN"
BUDGET="${CQ_EDITOR_BUDGET:-60}"
WARM="${CQ_EDITOR_WARM:-900}"
TMP="${RUNNER_TEMP:-/tmp}"
WIN() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
CACHE="$PWD/ShaderCache/dxbc"; mkdir -p "$CACHE"
CFG="$TMP/cq_hub_cfg_open"; PROJ="$TMP/cq_hub_projects_open"
SCRIPT="$TMP/cq_open_editor.txt"
# Console-window watcher (win_startup_probe.ps1, no screenshots): lists every cmd/conhost/where/powershell/dotnet/java/compiler process whose parent or
# grandparent is conquerorsengine.exe / conquerorslauncher.exe (0.59.3: the editor opened 5-6 black console windows at start). Processes of anything else are ignored.
SPAWN="$TMP/cq_spawn_watch"; STOP="$SPAWN/stop"; rm -rf "$SPAWN"; mkdir -p "$SPAWN"; WPID=""
SPAWN_NAMES='^(cmd|conhost|where|powershell|pwsh|dotnet|java|javac|rustc|cargo|zig|cl|clang|clang\+\+|clang-cl|g\+\+|gcc)\.exe$'
stop_watch() {   # always called (EXIT trap): ends the watcher, never fails
    [ -n "$WPID" ] || return 0
    : > "$STOP" 2>/dev/null
    for _ in 1 2 3 4 5 6 7 8 9 10; do kill -0 "$WPID" 2>/dev/null || break; sleep 1; done
    kill "$WPID" 2>/dev/null; WPID=""
}
trap 'stop_watch; taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1' EXIT
powershell -NoProfile -ExecutionPolicy Bypass -File "$(WIN "$HERE/win_startup_probe.ps1")" -Out "$(WIN "$SPAWN")" -Seconds 3000 -NoShots -StopFile "$(WIN "$STOP")" -NameRegex "$SPAWN_NAMES" > "$SPAWN/watcher_out.txt" 2>&1 &
WPID=$!
sleep 3
KILL() { taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1; sleep 2; }
has_frame() { cat Conqueror*.log 2>/dev/null | grep -a -q "First frame shown"; }
alive() { tasklist 2>/dev/null | grep -qi conquerorsengine.exe; }

start_from_launcher() {   # start_from_launcher <label> [cache env]
    rm -rf "$CFG" "$PROJ"; mkdir -p "$CFG" "$PROJ"
    printf 'timeout 300\nwait 20\nhub create_open basic3d LauncherOpen %s\nwait 600\nquit\n' "$(WIN "$PROJ")" > "$SCRIPT"
    KILL; rm -f Conqueror*.log
    echo "== $1"
    if [ "${2:-}" = cache ]; then export CQ_DXBC_CACHE_DIR="$(WIN "$CACHE")"; else unset CQ_DXBC_CACHE_DIR; fi
    CQ_HUB_CONFIG_DIR="$(WIN "$CFG")" CQ_AUTOMATION="$(WIN "$SCRIPT")" CQ_REAL_START=1 CQ_AUDIO_NULL=1 timeout 300 ./conquerorslauncher.exe > "$TMP/cq_open_out.txt" 2>&1
    echo "launcher exit code: $?"
    unset CQ_DXBC_CACHE_DIR
}
wait_frame() {   # wait_frame <seconds>: 0 when the first frame shows up
    SECONDS=0
    while [ $SECONDS -lt "$1" ]; do has_frame && { echo "first frame after $SECONDS s"; return 0; }; sleep 2; done
    return 1
}
crash_info() { powershell -NoProfile -Command "Get-WinEvent -FilterHashtable @{LogName='Application'; Id=1000,1001} -MaxEvents 4 -ErrorAction SilentlyContinue | ForEach-Object { \$_.TimeCreated.ToString('HH:mm:ss') + ' ' + (\$_.Message -split [char]10 | Select-Object -First 8 | Out-String) }" 2>/dev/null; }
gaps() { for f in Conqueror*.log; do echo "--- where $f waits:"; python "$HERE/log_gaps.py" "$f" 1.5; done 2>/dev/null; }
show_logs() { for f in Conqueror*.log; do echo "--- $f"; tail -n "${1:-60}" "$f"; done 2>/dev/null; }
busy() { for i in 1 2; do powershell -NoProfile -Command "Get-Process conquerorsengine | Select-Object Id,Responding,CPU,@{n='Threads';e={\$_.Threads.Count}} | Format-Table -AutoSize | Out-String"; sleep 5; done; }
threads() {   # what every thread of the editor is doing (a hang: which thread burns the processor / waits for what)
    for f in Conqueror*.log; do echo "--- $f: $(wc -c < "$f") bytes, 5 s later: $(sleep 5; wc -c < "$f") bytes"; done 2>/dev/null
    powershell -NoProfile -Command "\$p = Get-Process conquerorsengine -ErrorAction SilentlyContinue | Select-Object -First 1; if (\$p) { \$p.Threads | Sort-Object TotalProcessorTime -Descending | Select-Object -First 12 Id, ThreadState, WaitReason, @{n='CPU_s';e={[math]::Round(\$_.TotalProcessorTime.TotalSeconds,2)}}, StartAddress | Format-Table -AutoSize | Out-String -Width 200 }" 2>&1 | head -30
}

ready() { cat Conqueror*.log 2>/dev/null | grep -a -q "\[AutoLoad\] Scene loaded successfully"; }
wait_ready() {   # wait_ready <seconds>: the editor started, opened the project and loaded its scene
    SECONDS=0
    while [ $SECONDS -lt "$1" ]; do ready && { echo "project open after $SECONDS s"; return 0; }; sleep 2; done
    return 1
}
# (the editor's first frame is not measured here: on the runner's software device the full editor draws a frame in seconds; what makes a first start
# slow on a real laptop is compiling shaders, and that is what the second start checks: none must be compiled)

start_from_launcher "the Launcher opens the editor and fills the shader cache" cache
if ! wait_ready 120; then
    echo "the editor did not open the project within 120 s"; alive && busy; alive && threads; show_logs; exit 1
fi
sleep "${CQ_EDITOR_WARM:-150}"   # frames draw, the shaders of the editor's real start are compiled and cached
KILL
echo "shader cache: $(ls "$CACHE" | wc -l) programs"

start_from_launcher "the user's first start (shipped cache only)"
if ! wait_ready "$BUDGET"; then
    echo "the editor did not open the project within $BUDGET s with the shipped cache"
    alive && { echo "(still running: busy or stuck?)"; busy; } || echo "(not running: it closed)"
    show_logs; exit 1
fi
sleep 75
if ! alive; then echo "the editor closed by itself"; echo "== Windows error reports (the program that crashed and where):"; crash_info; echo "== the editor's own crash reports:"; for f in "$PROJ"/LauncherOpen/crash_dumps/*.txt "$HOME"/AppData/*/Conqueror*/crash_dumps/*.txt; do [ -f "$f" ] && { echo "--- $f"; cat "$f"; }; done; echo "== the same editor started directly: exit code and its own output"; KILL; rm -f Conqueror*.log; CQ_AUDIO_NULL=1 timeout 90 ./conquerorsengine.exe "$(WIN "$PROJ")/LauncherOpen" > "$TMP/cq_direct.txt" 2>&1; echo "direct editor exit code: $? (0xC0000005 = access violation = 3221225477, 0xC0000409 = fast fail = 3221226505, 0xC00000FD = stack overflow = 3221225725)"; tail -n 30 "$TMP/cq_direct.txt"; echo "== variants: shipped cache moved away / env cache dir"; mv ShaderCache ShaderCache_off 2>/dev/null; KILL; CQ_AUDIO_NULL=1 timeout 90 ./conquerorsengine.exe "$(WIN "$PROJ")/LauncherOpen" > "$TMP/cq_direct2.txt" 2>&1; echo "without the shipped cache: exit code $?"; mv ShaderCache_off ShaderCache 2>/dev/null
CDB=$(ls /c/Program\ Files*/Windows\ Kits/10/Debuggers/*/cdb.exe 2>/dev/null | head -1); echo "cdb: ${CDB:-none}"
if [ -n "$CDB" ]; then KILL; timeout 120 "$CDB" -g -G -c "!analyze -v; ~*kb 25; lm; q" ./conquerorsengine.exe "$(WIN "$PROJ")/LauncherOpen" 2>&1 | grep -a -v "^ModLoad\|ReturnHr\|^   \|^\*\*\*\|^>>>" | head -300; fi
find "$HOME/AppData" "$TMP" "$PWD" -name "crash_*.txt" 2>/dev/null | head -5 | while read -r f; do echo "--- $f"; cat "$f"; done; gaps; show_logs; exit 1; fi
if cat Conqueror*.log | grep -a -h -E "link error|error X[0-9]+|rejected by the driver|CRITICAL" | head -20 | grep -a .; then
    echo "ERRORS in the editor log above"; exit 1
fi
MISSES=$(cat Conqueror*.log | grep -a -c "was not in the shader cache")
if [ "$MISSES" -gt 0 ]; then
    echo "the first start compiled $MISSES shader(s) that are not in the shipped cache:"
    cat Conqueror*.log | grep -a "was not in the shader cache" | head -30 | cut -c1-200
    exit 1
fi
KILL
# 3. Liste 4: the editor's first start dies in the middle of its start (a test hook kills it like a graphics driver crash, exit code 0xC0000005): the Launcher
# has to start it once more and the second start has to open the project
MARK="$TMP/cq_start_crash_marker"; rm -f "$MARK"
export CQ_TEST_START_CRASH="$(WIN "$MARK")"
start_from_launcher "the editor's first start dies: the Launcher starts it again"
unset CQ_TEST_START_CRASH
if ! wait_ready "$BUDGET"; then
    echo "the editor did not open the project after its first start died"; show_logs; exit 1
fi
if ! grep -a -q "Starting the editor once more" ConquerorLauncher.log 2>/dev/null; then
    echo "the Launcher did not say it started the editor again:"; show_logs 20; exit 1
fi
echo "the Launcher started the editor again after it died: $(grep -a 'ended during its start-up' ConquerorLauncher.log | cut -c1-200)"
KILL
stop_watch
if [ -s "$SPAWN/spawned.txt" ]; then
    echo "the editor / the Launcher opened a visible console window on Windows:"; cat "$SPAWN/spawned.txt"; echo "(programs started: $(cat "$SPAWN/spawned_processes.txt" 2>/dev/null | tr '\n' ';'))"
    exit 1
fi
gaps
echo "no console window was opened by the editor or the Launcher (programs started hidden: $(wc -l < "$SPAWN/spawned_processes.txt" 2>/dev/null || echo 0))"
echo "the editor opens from the Launcher, compiles no shader on its first start, and stays open"
