#!/bin/bash
# warpvar.sh <bin folder> <seconds> <shader folder to take files from> <name=file,file ...>...: which shader files end the editor on the software device of Windows on ARM
B=$1; S=$2; N=$3; shift 3; T="${RUNNER_TEMP:-/tmp}"; W() { cygpath -w "$1"; }
SH=$(dirname "$(find "$B" -path "*Shaders/Editor/Grid.cqsh" | head -1)")/..; SH=$(cd "$SH" && pwd); echo "shaders: $SH"; rm -rf "$T/base"; cp -r "$SH" "$T/base"
mkdir -p "$T/cfg" "$T/proj" "$T/dx"; cd "$B"; [ -d ShaderCache/dxbc ] && cp ShaderCache/dxbc/* "$T/dx/" 2>/dev/null
export CQ_DXBC_CACHE_DIR="$(W "$T/dx")" CQ_AUDIO_NULL=1
if [ ! -d "$T/proj/P" ]; then printf 'timeout 100\nwait 20\nhub create_open basic3d P %s\nwait 600\nquit\n' "$(W "$T/proj")" > "$T/a.txt"
CQ_HUB_CONFIG_DIR="$(W "$T/cfg")" CQ_AUTOMATION="$(W "$T/a.txt")" CQ_REAL_START=1 timeout 60 ./conquerorslauncher.exe > /dev/null 2>&1; sleep 4; taskkill //F //IM conquerorsengine.exe > /dev/null 2>&1; ls "$T/proj/P"; fi
for v in "$@"; do
  n=${v%%=*}; f=${v#*=}; [ "$f" = "$n" ] && f=""; rm -rf "$SH"; cp -r "$T/base" "$SH"
  for x in ${f//,/ }; do if [ "$x" = SF ]; then cp "$N/../../../probe/sf/Include/TAAFragment.glsl" "$SH/Include/"; elif [ "$x" = ALL ]; then cp -r "$N"/. "$SH/"; else for y in $(cd "$N" && ls $x); do cp "$N/$y" "$SH/$y"; done; fi; done
  rm -f Conqueror*.log; t=$SECONDS; timeout $S ./conquerorsengine.exe "$(W "$T/proj/P")" > "$T/o.txt" 2>&1; e=$?; taskkill //F //IM conquerorsengine.exe > /dev/null 2>&1
  echo "VARIANT $n: exit $e after $((SECONDS-t)) s $([ $e = 124 ] && echo ALIVE || echo DIED), programs: $(cat Conqueror*.log | grep -a -o 'linking program [A-Za-z0-9]*' | cut -c17- | sort -u | tr '\n' ' '), errors: $(cat Conqueror*.log | grep -a -c -E 'link error|error X[0-9]+')"
done
rm -rf "$SH"; cp -r "$T/base" "$SH"
