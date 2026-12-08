#!/usr/bin/env bash
# Downloads the Intel XeSS runtime (libxess.dll, Windows games only). Under the Intel Simplified Software License it may be shipped
# next to the game (External/xess/LICENSE-binaries.txt: the copyright notice and the terms go with the distribution). Put the DLL next
# to the editor (build/bin): Build Settings copies it into Windows games.
#
#   Tools/XeSS/fetch-xess.sh <folder>
set -euo pipefail
XESS_COMMIT="de0fb9c"
DEST="${1:?usage: $0 <folder>}"
TMP="$(mktemp -d)"
trap 'rm -rf -- "$TMP"' EXIT
git clone --quiet --filter=blob:none --sparse https://github.com/intel/xess "$TMP/xess"
git -C "$TMP/xess" checkout --quiet "$XESS_COMMIT"
git -C "$TMP/xess" sparse-checkout set bin
mkdir -p "$DEST"
cp "$TMP/xess/bin/libxess.dll" "$TMP/xess/LICENSE.txt" "$DEST/"
echo "libxess.dll and its license are in $DEST"
