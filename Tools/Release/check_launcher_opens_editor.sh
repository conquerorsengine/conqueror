#!/bin/bash
# Release / CI check on Windows: the editor really opens from the Launcher (0.59.0: on a laptop the editor did not open / closed again when it was
# started from the Launcher). The Launcher makes a 3D project and opens it like the Create Project button does (automation "hub create_open");
# the Launcher starts the editor and closes. The editor must reach its first frame within CQ_EDITOR_BUDGET seconds (default 60) and must still be
# running 15 seconds after that; the log must have no shader error. No console window is checked by check_imports.py (GUI subsystem).
# usage: check_launcher_opens_editor.sh <bin folder>
set -u
BIN="${1:?usage: check_launcher_opens_editor.sh <bin folder>}"
cd "$BIN"
BUDGET="${CQ_EDITOR_BUDGET:-60}"
TMP="${RUNNER_TEMP:-/tmp}"
WIN() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
CFG="$TMP/cq_hub_cfg_open"; PROJ="$TMP/cq_hub_projects_open"
rm -rf "$CFG" "$PROJ"; mkdir -p "$CFG" "$PROJ"
SCRIPT="$TMP/cq_open_editor.txt"
printf 'timeout 300\nwait 20\nhub create_open basic3d LauncherOpen %s\nwait 600\nquit\n' "$(WIN "$PROJ")" > "$SCRIPT"
taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1
rm -f Conqueror*.log
echo "== the Launcher makes a project and opens it in the editor"
CQ_HUB_CONFIG_DIR="$(WIN "$CFG")" CQ_AUTOMATION="$(WIN "$SCRIPT")" CQ_AUDIO_NULL=1 timeout 300 ./conquerorslauncher.exe > "$TMP/cq_open_out.txt" 2>&1
echo "launcher exit code: $?"
up=0
for i in $(seq 1 "$BUDGET"); do
    if tasklist 2>/dev/null | grep -qi conquerorsengine.exe && cat Conqueror*.log 2>/dev/null | grep -a -q "First frame shown"; then up=1; break; fi
    sleep 1
done
if [ $up -ne 1 ]; then
    echo "the editor did not come up from the Launcher within $BUDGET s"
    tasklist 2>/dev/null | grep -i conqueror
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
