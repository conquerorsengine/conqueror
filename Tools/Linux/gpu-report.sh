#!/bin/sh
# Conqueror's Engine: a report of this computer's graphics (for bug reports: NVIDIA, AMD, Intel, Apple GPUs).
#   Tools/Linux/gpu-report.sh <a Conqueror project folder>      (macOS: Tools/macOS/gpu-report.sh, the same script)
# It opens the editor twice: first every shader of the engine is compiled on this GPU and driver, then the anti-aliasing / upscaler self-test runs.
# The results are in the folder ~/conqueror-report: send the .zip (or the whole folder) to the developers.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$HERE/../../bin"
PROJECT="${1:?usage: gpu-report.sh <a Conqueror project folder (a folder with a .cqproj file)>}"
OUT="$HOME/conqueror-report"
mkdir -p "$OUT"
cd "$BIN" || exit 1
EDITOR=./conquerorsengine
printf 'timeout 900\nwait 90\ngpu compile_all_shaders\ngpu expect_shaders_ok\nquit\n' > "$OUT/shaders.txt"
echo "1/2: compiling every shader on this GPU ..."
CQ_AUTOMATION="$OUT/shaders.txt" "$EDITOR" "$PROJECT"
cp Conqueror.log "$OUT/shaders-editor.log" 2>/dev/null
echo "2/2: the anti-aliasing / upscaler self-test (a few minutes) ..."
"$EDITOR" "$PROJECT" --upscaler-self-test="$OUT/self-test.txt"
cp Conqueror.log "$OUT/self-test-editor.log" 2>/dev/null
{ echo "system: $(uname -a)"; echo "engine: $(cat "$HERE/../../conqueror-install.json" 2>/dev/null)"; } > "$OUT/system.txt"
( cd "$HOME" && (zip -qr conqueror-report.zip conqueror-report 2>/dev/null || tar -czf conqueror-report.tar.gz conqueror-report) )
echo "Done. Send $HOME/conqueror-report.zip (or .tar.gz)."
