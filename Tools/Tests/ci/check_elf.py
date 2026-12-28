#!/usr/bin/env python3
"""Would the system load this program? For the platforms whose programs cannot be started here (GNU/Hurd, HarmonyOS, the oldest Android).

  check_elf.py <program or library> --in <library folder of the platform> [--in ...] [--given <name> ...]

Every library it needs must exist in the folders, and every function it takes from outside must be in one of them (also in the libraries those need).
--given: a library that is on the device but not in the folders; what is missing is then only listed if its name is not from there.
Needs readelf (binutils; it reads the files of every processor)."""
import argparse
import os
import re
import subprocess
import sys


def readelf(path, *what):
    return subprocess.run(["readelf", "-W", *what, path], capture_output=True, text=True, errors="replace").stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("program")
    ap.add_argument("--in", dest="folders", action="append", required=True)
    ap.add_argument("--given", action="append", default=[])
    a = ap.parse_args()
    a.folders.append(os.path.dirname(os.path.abspath(a.program)))

    def find(name):
        for folder in a.folders:
            path = os.path.join(folder, name)
            if os.path.isfile(path):
                with open(path, "rb") as f:
                    if f.read(4) == b"\x7fELF":
                        return path
        return None

    needed, seen, missing_libraries, have = [a.program], set(), [], set()
    wanted = set()
    while needed:
        path = needed.pop()
        if path in seen:
            continue
        seen.add(path)
        for name in re.findall(r"\(NEEDED\).*\[(.+?)\]", readelf(path, "-d")):
            found = find(name)
            if found:
                needed.append(found)
            elif name not in a.given and (path == a.program or path.startswith(a.folders[-1])):
                missing_libraries.append(f"{name} (needed by {os.path.basename(path)})")
        for line in readelf(path, "--dyn-syms").splitlines():
            #  Num: Value Size Type Bind Vis Ndx Name[@version]
            f = line.split()
            if len(f) < 8 or not f[0].endswith(":") or not f[0][:-1].isdigit():
                continue
            name = f[7].split("@")[0]
            if f[6] != "UND":
                have.add(name)
            elif f[4] == "GLOBAL" and (path == a.program or path.startswith(a.folders[-1])):
                wanted.add(name)
    missing = sorted(wanted - have)
    print(f"{os.path.basename(a.program)}: {len(seen) - 1} libraries, {len(wanted)} functions from outside, {len(missing)} not found")
    for m in missing_libraries:
        print("  missing library:", m)
    for m in missing[:40]:
        print("  missing function:", m)
    if not wanted:
        print("  nothing was read: is this an ELF file?")
    sys.exit(1 if missing or missing_libraries or not wanted else 0)


if __name__ == "__main__":
    main()
