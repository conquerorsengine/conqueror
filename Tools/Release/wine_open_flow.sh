#!/bin/bash
# wine_open_flow.sh [outdir] [seconds]: Windows Launcher -> create + open a project -> editor under Wine (headless mutter), like
# Tools/Release/check_launcher_opens_editor.sh. winprobe.exe (same Wine desktop) writes the timeline of every visible top-level window to <outdir>/windows.txt
OUT=${1:-$HOME/.cache/cq-build/wine_open}
SECS=${2:-100}
BIN=${CQ_WINDOWS_BIN:-$HOME/.cache/cq-build/win_main/bin}
PROBE=$HOME/.cache/cq-harness/work/tools/winprobe/winprobe.exe
W() { echo "Z:$(echo "$1" | tr / '\\')"; }
rm -rf "$OUT"; mkdir -p "$OUT/cfg" "$OUT/proj"
printf 'timeout 600\nwait 20\nhub create_open %s WineOpen %s\nwait 600\nquit\n' "${TEMPLATE:-basic3d}" "$(W "$OUT/proj")" > "$OUT/auto.txt"
cp -f "$PROBE" "$BIN/winprobe.exe"
printf 'start /b winprobe.exe %s %s\r\nconquerorslauncher.exe\r\n' "$SECS" "$(W "$OUT/windows.txt")" > "$BIN/open_flow.bat"
cd "$BIN" || exit 1
rm -f Conqueror*.log
export WINEPREFIX=$HOME/.cache/cq-build/wineprefix WINEDLLOVERRIDES="d3dcompiler_47=n" WINEDEBUG=-all XDG_DATA_HOME=$OUT/xdg
export CQ_HUB_CONFIG_DIR="$(W "$OUT/cfg")" CQ_AUTOMATION="$(W "$OUT/auto.txt")" CQ_REAL_START=1 CQ_AUDIO_NULL=1
N=$$-$RANDOM
timeout $((SECS + 60)) dbus-run-session -- mutter --headless --virtual-monitor 1920x1080 --wayland-display cqwine-$N -- sh -c "
  wine explorer /desktop=cqopen,1920x1080 cmd /c open_flow.bat > $OUT/wine.out 2>&1 &
  sleep $((SECS + 5))
  wineserver -k
  echo FLOW_DONE
" 2>&1 | grep FLOW_DONE
cp -f Conqueror*.log "$OUT/" 2>/dev/null
