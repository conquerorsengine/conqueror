#!/usr/bin/env bash
# CQ_RUNNER and CQ_HUB_RUNNER of regression.py on a Linux machine without a screen: the editor (<automation file> <project folder>) or the hub (<automation
# file>) in a compositor of its own with a 1920x1080 monitor. Needs mutter and dbus. CQ_CASE_TIMEOUT: seconds for one start (default 900)
BIN=${CQ_REGRESSION_BIN:?folder with conquerorsengine}; cd "$BIN" || exit 1
CQ_AUTOMATION=$(realpath "$1"); export CQ_AUTOMATION CQ_TEST_PROJ=${2:-} CQ_CASE_TIMEOUT=${CQ_CASE_TIMEOUT:-900}
PROGRAM=./conquerorslauncher; [ -n "$CQ_TEST_PROJ" ] && PROGRAM=./conquerorsengine
LOG=$(mktemp); trap 'rm -f "$LOG"' EXIT
# shellcheck disable=SC2016
timeout $((CQ_CASE_TIMEOUT + 60)) dbus-run-session -- mutter --headless --virtual-monitor 1920x1080 --wayland-display "cq-$$-$RANDOM" -- \
    sh -c 'if [ -n "$CQ_TEST_PROJ" ]; then timeout "$CQ_CASE_TIMEOUT" "$0" "$CQ_TEST_PROJ"; else timeout "$CQ_CASE_TIMEOUT" "$0"; fi; echo ENGINE_EXIT=$?' "$PROGRAM" > "$LOG" 2>&1
grep ENGINE_EXIT "$LOG" || { tail -n 30 "$LOG"; echo ENGINE_EXIT=124; }
