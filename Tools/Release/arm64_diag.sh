#!/bin/bash
# ARM64 diagnosis (CI, windows-11-arm): the editor opened from the Launcher dies inside Microsoft's software renderer
# (d3d10warp!PixelJITProcessor::ExecuteJIT, access violation) soon after its first scene loads. Which render feature draws
# the pixel shader that WARP's JIT cannot run? Starts the editor on the same project once per variant (one feature off, another
# renderer ...) and prints a table: ALIVE = still running 45 s after the scene loaded, DIED = it closed by itself (+ exit code).
# usage: arm64_diag.sh <bin folder>
set -u
BIN="${1:?usage: arm64_diag.sh <bin folder>}"
cd "$BIN"
TMP="${RUNNER_TEMP:-/tmp}"
WIN() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
KILL() { taskkill //F //IM conquerorsengine.exe >/dev/null 2>&1; taskkill //F //IM conquerorslauncher.exe >/dev/null 2>&1; sleep 2; }
alive() { tasklist 2>/dev/null | grep -qi conquerorsengine.exe; }
ready() { cat Conqueror*.log 2>/dev/null | grep -a -q "\[AutoLoad\] Scene loaded successfully"; }
trap KILL EXIT
CFG="$TMP/cq_diag_cfg"; PROJ="$TMP/cq_diag_projects"; CACHE="$PWD/ShaderCache/dxbc"; mkdir -p "$CACHE"
rm -rf "$CFG" "$PROJ"; mkdir -p "$CFG" "$PROJ"

echo "== the Launcher makes the project"
printf 'timeout 300\nwait 20\nhub create_open basic3d LauncherOpen %s\nwait 600\nquit\n' "$(WIN "$PROJ")" > "$TMP/cq_diag_make.txt"
KILL; rm -f Conqueror*.log
CQ_DXBC_CACHE_DIR="$(WIN "$CACHE")" CQ_HUB_CONFIG_DIR="$(WIN "$CFG")" CQ_AUTOMATION="$(WIN "$TMP/cq_diag_make.txt")" CQ_AUDIO_NULL=1 timeout 200 ./conquerorslauncher.exe > "$TMP/cq_diag_make_out.txt" 2>&1 &
SECONDS=0; while [ $SECONDS -lt 150 ] && ! ready; do sleep 2; done
ready && echo "project open after $SECONDS s" || echo "the project did not open within 150 s (the table below may be empty)"
sleep 30   # the shader cache fills
KILL
PROJDIR="$PROJ/LauncherOpen"; ls "$PROJDIR" | head

RESULTS=""
run_variant() {   # run_variant <name> <automation lines (\n separated)> <env assignments>
    local name="$1" lines="$2" envs="$3"
    printf 'timeout 200\n%b\nwait 6000\nquit\n' "$lines" > "$TMP/cq_diag_v.txt"
    KILL; rm -f Conqueror*.log "$TMP/cq_diag_code.txt"
    ( eval "export $envs"; CQ_DXBC_CACHE_DIR="$(WIN "$CACHE")" CQ_AUTOMATION="$(WIN "$TMP/cq_diag_v.txt")" CQ_AUDIO_NULL=1 timeout 170 ./conquerorsengine.exe "$(WIN "$PROJDIR")" > "$TMP/cq_diag_out_$name.txt" 2>&1; echo $? > "$TMP/cq_diag_code.txt" ) &
    local pid=$!
    SECONDS=0; while [ $SECONDS -lt 100 ] && ! ready && [ ! -f "$TMP/cq_diag_code.txt" ]; do sleep 2; done
    local loaded=no; ready && loaded=yes
    if [ "$loaded" = yes ]; then sleep 45; fi
    local res
    if alive; then res="ALIVE"; else res="DIED (exit code $(cat "$TMP/cq_diag_code.txt" 2>/dev/null || echo '?'), scene loaded: $loaded)"; fi
    KILL; wait $pid 2>/dev/null
    echo "RESULT $name: $res"
    RESULTS="$RESULTS\n$name: $res"
}

run_variant base "" ""
run_variant d3d12 "" "CQ_RENDERER=d3d12"
for v in "r.PostProcess 0" "r.Shadows 0" "r.SSGI 0" "r.SSR 0" "r.SSAO 0" "r.AntiAliasing 0" "r.SkyAtmosphere 0" "r.VolumetricClouds 0" "r.CloudDome 0" \
         "r.VolumetricFog 0" "r.Fog 0" "r.Nanite 0" "r.Bloom 0" "r.AutoExposure 0" "r.DepthOfField 0" "r.MotionBlur 0" "r.RTGI 0" "r.SeparateTranslucency 0" \
         "r.TemporalStability 0" "r.Quality 0"; do
    run_variant "$(echo "$v" | tr ' .' '__')" "cvar $v" ""
done
run_variant all_off "cvar r.PostProcess 0\ncvar r.Shadows 0\ncvar r.SSGI 0\ncvar r.SSR 0\ncvar r.SSAO 0\ncvar r.SkyAtmosphere 0\ncvar r.VolumetricClouds 0\ncvar r.VolumetricFog 0\ncvar r.Nanite 0\ncvar r.AntiAliasing 0" ""

echo "=============== SUMMARY"
printf "$RESULTS\n"
