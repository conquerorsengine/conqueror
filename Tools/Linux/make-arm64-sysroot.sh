#!/bin/sh
# ARM64 Linux sysroot (Raspberry Pi 4 / 5, ARM laptops, Jetson): the same as Tools/Linux/make-linux-sysroot.sh arm64.
# For Raspberry Pi OS bookworm, CQ_ARM64_SUITE=bookworm (or CQ_LINUX_SUITE=bookworm).
#   Tools/Linux/make-arm64-sysroot.sh <target folder>
set -eu
exec "$(dirname "$0")/make-linux-sysroot.sh" arm64 "${1:?usage: make-arm64-sysroot.sh <sysroot dir>}"
