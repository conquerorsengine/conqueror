#!/bin/sh
# Dawn source tree for the WebGPU back end (Google, BSD 3-Clause / Apache 2.0): the engine builds only its shader translator Tint
# (SPIR-V -> WGSL); Dawn itself is not built. A pinned version + dependencies (DEPS, no depot_tools needed).
#   Tools/WebGPU/fetch-dawn.sh <target folder>
#   cmake ... -DCQ_DAWN_DIR=<target folder>      (or CQ_DAWN_DIR in the environment)
# Needs: git, python3. About 1.3 GB.
set -eu
DEST="${1:?usage: fetch-dawn.sh <folder>}"
REV="${CQ_DAWN_REV:-12c86c40d485500ec13385b48a5224bbd3ce0f34}"
if [ ! -d "$DEST/.git" ]; then
    mkdir -p "$DEST"
    git -C "$DEST" init -q
    git -C "$DEST" remote add origin https://github.com/google/dawn.git
fi
git -C "$DEST" fetch -q --depth 1 origin "$REV"
git -C "$DEST" checkout -q FETCH_HEAD
python3 "$DEST/tools/fetch_dawn_dependencies.py" --directory "$DEST" --shallow
echo "Dawn $REV ready: $DEST (cmake -DCQ_DAWN_DIR=$DEST)"
