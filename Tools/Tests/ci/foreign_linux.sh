#!/usr/bin/env bash
# A cross-compiled Linux player on a real Debian of its processor: the container runs through qemu's user emulation (32-bit x86 without), with that Debian's
# own C library, X server and software OpenGL. usage: foreign_linux.sh <arch of make-linux-sysroot.sh> <bin folder> <output folder>
# Needs docker and, for processors this computer does not have, binfmt entries (docker run --privileged tonistiigi/binfmt --install all)
set -euo pipefail
ARCH=$1; BIN=$(cd "$2" && pwd); LIB=$(cd "$BIN/../lib" 2>/dev/null && pwd || echo "$BIN"); mkdir -p "$3"; OUT=$(cd "$3" && pwd); ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
case $ARCH in armhf) P=linux/arm/v7 ;; arm64) P=linux/arm64 ;; i386) P=linux/386 ;; riscv64) P=linux/riscv64 ;; ppc64el) P=linux/ppc64le ;; loong64) P=linux/loong64 ;; *) echo "unknown: $ARCH"; exit 2 ;; esac
IMAGE=docker.io/library/debian:trixie-slim; [ "$ARCH" = loong64 ] && IMAGE=ghcr.io/loong64/debian:forky-slim   # Docker's own Debian has no LoongArch
chmod +x "$BIN/conquerorsruntime"
docker run --rm --platform $P -v "$ROOT:$ROOT:ro" -v "$BIN:$BIN" -v "$LIB:$LIB:ro" -v "$OUT:$OUT" -e DEBIAN_FRONTEND=noninteractive $IMAGE bash -c "
set -e; uname -m; . /etc/os-release; echo \"\$PRETTY_NAME\"
for i in 1 2 3; do apt-get update -qq && break; sleep 10; done
# libstdc++6: the image may be older than the packages the player was built with (Debian forky changes every day: GLIBCXX_3.4.37 on 28 December)
apt-get install -y -qq --no-install-recommends libstdc++6 libgcc-s1 python3 xvfb xauth libgl1 libglx-mesa0 libgl1-mesa-dri libx11-6 libxrandr2 libxinerama1 libxcursor1 libxi6 libxkbcommon0 file > /dev/null
file -L '$BIN/conquerorsruntime' | cut -c1-200
missing=\$(LD_LIBRARY_PATH='$LIB' ldd '$BIN/conquerorsruntime' | grep 'not found' || true); [ -z \"\$missing\" ] || { echo \"missing libraries: \$missing\"; exit 1; }
export LD_LIBRARY_PATH='$LIB' LIBGL_ALWAYS_SOFTWARE=1
python3 '$ROOT/Tools/Tests/player_run.py' --runtime '$BIN/conquerorsruntime' --out '$OUT' --seconds ${CQ_SECONDS:-2400} -- xvfb-run -a -s '-screen 0 1280x720x24'
"
