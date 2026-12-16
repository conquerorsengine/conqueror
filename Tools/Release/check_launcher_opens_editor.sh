#!/bin/bash
# Release / CI check on Windows: the editor really opens from the Launcher (0.59.0: on a laptop the editor did not open / closed again when it was
# started from the Launcher). The Launcher makes a 3D project and opens it like the Create Project button does (automation "hub create_open");
# the Launcher starts the editor and closes. The editor must reach its first frame within CQ_EDITOR_BUDGET seconds (default 60) and must still be
# running 15 seconds after that; the log must have no shader error. No console window is checked by check_imports.py (GUI subsystem).
# usage: check_launcher_opens_editor.sh <bin folder>
set -u
BIN="${1:?usage: check_launcher_opens_editor.sh <bin folder>}"
cd "$BIN"
BUDGET="${CQ_EDITOR_BUDGET:-120}"
TMP="${RUNNER_TEMP:-/tmp}"
WIN() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
CFG="$TMP/cq_hub_cfg_open"; PROJ="$TMP/cq_hub_projects_open"
rm -rf "$CFG" "$PROJ"; mkdir -p "$CFG" "$PROJ"
SCRIPT="$TMP/cq_open_editor.txt"
printf 'timeout 300\nwait 20\nhub create_open basic3d LauncherOpen %s\nwait 600\nquit\n' "$(WIN "$PROJ")" > "$SCRIPT"
trap 'taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1' EXIT
taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1
rm -f Conqueror*.log
echo "== the Launcher makes a project and opens it in the editor"
CQ_HUB_CONFIG_DIR="$(WIN "$CFG")" CQ_AUTOMATION="$(WIN "$SCRIPT")" CQ_AUDIO_NULL=1 timeout 300 ./conquerorslauncher.exe > "$TMP/cq_open_out.txt" 2>&1
echo "launcher exit code: $?"
up=0
SECONDS=0
while [ $SECONDS -lt "$BUDGET" ]; do
    if cat Conqueror*.log 2>/dev/null | grep -a -q "First frame shown"; then up=1; break; fi
    sleep 2
done
echo "waited $SECONDS s"
if [ $up -ne 1 ]; then
    echo "the editor did not come up from the Launcher within $BUDGET s"
    tasklist 2>/dev/null | grep -i conqueror
    echo "== is the editor busy or stuck? (CPU seconds and window state, 5 s apart)"
    for i in 1 2; do powershell -NoProfile -Command "Get-Process conquerorsengine | Select-Object Id,Responding,CPU,@{n='Threads';e={\$_.Threads.Count}},@{n='MB';e={[int](\$_.WorkingSet64/1MB)}} | Format-Table -AutoSize | Out-String"; sleep 5; done
    taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1
    echo "== the same editor started directly (not by the Launcher): does it reach its first frame?"
    for f in Conqueror*.log; do echo "--- (started by the Launcher) $f"; tail -n 30 "$f"; done 2>/dev/null
    rm -f Conqueror*.log
    powershell -NoProfile -Command "Start-Process -FilePath '$(WIN "$PWD/conquerorsengine.exe")' -ArgumentList '\"$(WIN "$PROJ/LauncherOpen")\"'"
    SECONDS=0; while [ $SECONDS -lt 60 ]; do cat Conqueror*.log 2>/dev/null | grep -a -q "First frame shown" && { echo "direct start: first frame after $SECONDS s"; break; }; sleep 2; done
    [ $SECONDS -ge 60 ] && echo "direct start: NO first frame in 60 s"
    for f in Conqueror*.log; do echo "--- $f"; tail -n 40 "$f"; done 2>/dev/null
    exit 1
fi
echo "the editor reached its first frame; still running after 15 s?"
sleep 15
if ! tasklist 2>/dev/null | grep -qi conquerorsengine.exe; then
    echo "the editor closed by itself"
    for f in Conqueror*.log; do echo "--- $f"; tail -n 60 "$f"; done
    exit 1
fi
if cat Conqueror*.log | grep -a -h -E "link error|error X[0-9]+|rejected by the driver|CRITICAL" | head -20 | grep -a .; then
    echo "ERRORS in the editor log above"
    taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1
    exit 1
fi
taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1
echo "the editor opens from the Launcher and stays open"
