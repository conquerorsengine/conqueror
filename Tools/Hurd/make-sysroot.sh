#!/bin/sh
# GNU/Hurd (hurd-amd64) sysroot: from the Debian debian-ports packages, for cross-compiling on Linux.
#   Tools/Hurd/make-sysroot.sh <target folder>
# Needs: curl, xz, ar (binutils), tar, python3
set -eu
DEST="${1:?usage: make-sysroot.sh <sysroot dir>}"
WORK="$(mktemp -d)"
trap 'rm -r -- "$WORK"' EXIT
MIRROR="https://deb.debian.org/debian-ports"
mkdir -p "$DEST"
curl -sfL -o "$WORK/Packages.xz" "$MIRROR/dists/unstable/main/binary-hurd-amd64/Packages.xz"
xz -d "$WORK/Packages.xz"
python3 - "$WORK/Packages" "$WORK/files.txt" <<'PY'
import re, sys
pk = {}
cur = {}
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    line = line.rstrip("\n")
    if not line:
        if "Package" in cur:
            pk.setdefault(cur["Package"], []).append(cur)
        cur = {}
        continue
    m = re.match(r"^([A-Za-z0-9.+-]+): (.*)$", line)
    if m:
        cur[m.group(1)] = m.group(2)
want = ["libc0.3", "libc0.3-dev", "hurd-dev", "gnumach-dev", "libx11-dev", "libx11-6", "x11proto-dev", "libxrandr-dev", "libxrandr2",
        "libxinerama-dev", "libxinerama1", "libxcursor-dev", "libxcursor1", "libxi-dev", "libxi6", "libxext-dev", "libxext6",
        "libxrender-dev", "libxrender1", "libxfixes-dev", "libxfixes3", "libxcb1-dev", "libxcb1", "libxau-dev", "libxau6",
        "libxdmcp-dev", "libxdmcp6", "libbsd0", "libmd0", "libstdc++6", "libgcc-s1", "libstdc++-15-dev", "libgcc-15-dev"]
# CQ_HURD_EDITOR=1: also GTK 3 (the editor's file dialogs) with everything it depends on, so the editor can be built too
import os
extra = []
if os.environ.get("CQ_HURD_EDITOR"):
    provides = {}
    for name, entries in pk.items():
        for part in entries[-1].get("Provides", "").split(","):
            part = part.strip().split(" ")[0]
            if part:
                provides.setdefault(part, name)
    seen, stack = set(want), ["libgtk-3-dev", "pkgconf", "libdbus-1-dev"]
    while stack:
        n = stack.pop()
        if n not in pk:
            n = provides.get(n, n)
        if n in seen or n not in pk:
            continue
        seen.add(n)
        extra.append(n)
        for part in pk[n][-1].get("Depends", "").split(","):
            alt = part.strip().split("|")[0].strip()
            dep = re.sub(r"\s*\(.*\)", "", alt).split(":")[0].strip()
            if dep:
                stack.append(dep)
with open(sys.argv[2], "w") as out:
    for w in want + extra:
        if w not in pk:
            sys.exit("missing package " + w)
        out.write(pk[w][-1]["Filename"] + "\n")
PY
mkdir -p "$WORK/deb"
while read -r f; do
    n="$(basename "$f")"
    curl -sfL -o "$WORK/$n" "$MIRROR/$f" || curl -sfL -o "$WORK/$n" "https://deb.debian.org/debian/$f"
    (cd "$WORK/deb" && rm -f data.tar.* control.tar.* debian-binary && ar x "$WORK/$n" && tar -xf data.tar.* -C "$DEST")
done < "$WORK/files.txt"
# clang's Hurd target does not support __float128: let the glibc header enable it only for GCC
F="$DEST/usr/include/x86_64-gnu/bits/floatn.h"
python3 - "$F" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
old = "# define __HAVE_FLOAT128 1\n#else\n# define __HAVE_FLOAT128 0\n#endif"
if old in s and "__clang__ && defined __GNU__" not in s:
    s = s.replace(old, "# if defined __clang__ && defined __GNU__\n#  define __HAVE_FLOAT128 0\n# else\n#  define __HAVE_FLOAT128 1\n# endif\n#else\n# define __HAVE_FLOAT128 0\n#endif", 1)
    open(p, "w").write(s)
PY
# The Debian merged /usr layout: the libc.so script looks for /lib/ld-x86-64.so.1
[ -e "$DEST/lib" ] || ln -s usr/lib "$DEST/lib"
# The editor build (CQ_HURD_EDITOR=1): the pkg-config files of some packages are missing on the Hurd because glibc has the pthread functions
# itself (libxcb asks for pthread-stubs): an empty description is what is meant
if [ -n "${CQ_HURD_EDITOR:-}" ]; then
    PC="$DEST/usr/lib/x86_64-gnu/pkgconfig"
    mkdir -p "$PC"
    [ -e "$PC/pthread-stubs.pc" ] || printf 'Name: pthread-stubs\nDescription: pthread functions are in libc on the Hurd\nVersion: 0.5\nLibs:\nCflags:\n' > "$PC/pthread-stubs.pc"
fi
echo "GNU/Hurd sysroot ready: $DEST"
