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

SH="Engine/src/Shaders/PostProcess"
cp "$SH/SSAO.cqsh" "$TMP/SSAO.orig"; cp "$SH/SSAOBlur.cqsh" "$TMP/SSAOBlur.orig"
shader_variant() {   # shader_variant <name> <python code editing s (SSAO) and b (SSAOBlur)>
    cp "$TMP/SSAO.orig" "$SH/SSAO.cqsh"; cp "$TMP/SSAOBlur.orig" "$SH/SSAOBlur.cqsh"
    python - "$SH" <<PY
import sys
d=sys.argv[1]
s=open(d+"/SSAO.cqsh").read(); b=open(d+"/SSAOBlur.cqsh").read()
$2
open(d+"/SSAO.cqsh","w").write(s); open(d+"/SSAOBlur.cqsh","w").write(b)
PY
    rm -rf "$CACHE"; mkdir -p "$CACHE"
    run_variant "$1" "" ""
}
run_variant base "" ""
shader_variant ssao_trivial 's=s.replace("vec3 p = ViewPos(uv);","FragAO = 1.0; return; vec3 p = ViewPos(uv);")'
shader_variant blur_trivial 'b=b.replace("ivec2 hsz = textureSize(u_AO, 0);","FragAO = 1.0; return; ivec2 hsz = textureSize(u_AO, 0);")'
shader_variant ssao_sets1 's=s.replace("int sets = clamp(u_Sets, 1, 4);","int sets = 1;")'
shader_variant ssao_loop4 's=s.replace("i < 16","i < 4")'
shader_variant ssao_kernel_const 's=s.replace("KERNEL[i]","KERNEL[0]")'
shader_variant ssao_no_viewpos_loop 's=s.replace("float sceneZ = ViewPos(suv).z;","float sceneZ = p.z;")'
shader_variant ssao_no_continue 's=s.replace("            continue;\n","            { }\n")'
shader_variant blur_no_loop 'b=b.replace("for (int y = -2; y <= 2; ++y)","for (int y = 0; y <= 0; ++y)").replace("for (int x = -2; x <= 2; ++x)","for (int x = 0; x <= 0; ++x)")'
shader_variant ssao_noise_const 's=s.replace("InterleavedGradientNoise(gl_FragCoord.xy + 5.588238 * float(u_NoiseFrame)) * 6.2831853","1.0")'
cp "$TMP/SSAO.orig" "$SH/SSAO.cqsh"; cp "$TMP/SSAOBlur.orig" "$SH/SSAOBlur.cqsh"
echo "=============== SUMMARY"
printf "$RESULTS\n"
