#!/bin/bash
# Builds the bundled Assimp with AddressSanitizer (the glTF importer: the repository's models are all glTF / GLB) and imports every model in
# the repository (Resources, Samples) with the engine's import flags (Tools/Tests/model_import_asan.cpp). Fails on any AddressSanitizer report. usage: model_import_asan.sh [build dir]
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
B="${1:-$ROOT/build-asan-assimp}"
mkdir -p "$B"
if [ ! -f "$B/lib/libassimp.a" ]; then
  cmake -S "$ROOT/External/assimp" -B "$B" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_SHARED_LIBS=OFF -DASSIMP_BUILD_TESTS=OFF \
    -DASSIMP_BUILD_ASSIMP_TOOLS=OFF -DASSIMP_NO_EXPORT=ON -DASSIMP_WARNINGS_AS_ERRORS=OFF \
    -DASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT=OFF -DASSIMP_BUILD_GLTF_IMPORTER=ON \
    -DCMAKE_C_FLAGS="-fsanitize=address -fno-omit-frame-pointer" -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" > "$B/cfg.txt" 2>&1 || { tail -20 "$B/cfg.txt"; exit 1; }
  cmake --build "$B" --target assimp --parallel > "$B/build.txt" 2>&1 || { grep -E "error" "$B/build.txt" | head -20; exit 1; }
fi
ZLIB=$(find "$B" -name 'libzlibstatic.a' | head -1)
${CXX:-g++} -std=c++17 -g -fsanitize=address -fno-omit-frame-pointer -I "$ROOT/External/assimp/include" -I "$B/include" \
  "$ROOT/Tools/Tests/model_import_asan.cpp" "$B/lib/libassimp.a" ${ZLIB:-} -lz -o "$B/model_import_asan" || exit 1
n=0; bad=0
while IFS= read -r -d '' f; do
  n=$((n + 1))
  out=$(ASAN_OPTIONS=detect_leaks=0 timeout 300 "$B/model_import_asan" "$f" 2>&1)
  if echo "$out" | grep -q 'ERROR: AddressSanitizer'; then
    bad=$((bad + 1))
    echo "== $f"; echo "$out" | grep -E 'ERROR: AddressSanitizer|SUMMARY|    #[0-5] ' | head -12
  fi
done < <(find "$ROOT/Resources" "$ROOT/Samples" -type f \( -iname '*.glb' -o -iname '*.gltf' \) -print0)
echo "imported $n models, $bad with an AddressSanitizer report"
[ "$bad" -eq 0 ]
