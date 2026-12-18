#!/usr/bin/env python3
"""Release check: every DLL a Windows executable imports (directly, not delay-loaded) is in the same folder or belongs to Windows itself.
Run before the packages are made: a missing one (python314.dll, vcruntime140.dll ...) would be a "DLL was not found" on the user's machine.
usage: check_imports.py <bin folder>"""
import os, struct, sys

# What every supported Windows (10 and newer) has in System32; api-ms-win-* / ext-ms-win-* are the Universal CRT forwarders
SYSTEM = {n.lower() for n in """kernel32 user32 gdi32 gdiplus advapi32 shell32 ole32 oleaut32 imm32 winmm ws2_32 iphlpapi bcrypt ntdll shlwapi comdlg32 comctl32
    d3d11 d3d12 dxgi d3dcompiler_47 dwmapi version setupapi cfgmgr32 crypt32 secur32 userenv wldap32 ucrtbase opengl32 glu32 winspool
    dbghelp psapi uxtheme msimg32 hid wininet winhttp mf mfplat mfreadwrite mfuuid propsys shcore xinput1_4 dinput8 dsound avrt
    normaliz rpcrt4 wsock32 mswsock netapi32 powrprof cabinet msvcrt combase""".split()}

def imports(path):
    with open(path, "rb") as f:
        d = f.read()
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    nsec = struct.unpack_from("<H", d, pe + 6)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", d, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    rva = struct.unpack_from("<I", d, dd + 8)[0]          # data directory 1: the import table
    sec = pe + 24 + struct.unpack_from("<H", d, pe + 20)[0]
    sections = [struct.unpack_from("<IIII", d, sec + i * 40 + 8) for i in range(nsec)]   # vsize, vaddr, rawsize, rawptr
    def off(r):
        for vs, va, rs, rp in sections:
            if va <= r < va + max(vs, rs):
                return r - va + rp
        return None
    names, o = [], off(rva) if rva else None
    while o is not None:
        name_rva = struct.unpack_from("<I", d, o + 12)[0]
        if name_rva == 0:
            break
        n = off(name_rva)
        names.append(d[n:d.index(b"\0", n)].decode())
        o += 20
    return names

def subsystem(path):
    with open(path, "rb") as f:
        d = f.read(4096)
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    return struct.unpack_from("<H", d, pe + 24 + 68)[0]   # 2 = Windows GUI, 3 = console


def main():
    folder = sys.argv[1]
    present = {f.lower() for f in os.listdir(folder)}
    bad = []
    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith((".exe", ".dll")):
            continue
        for dll in imports(os.path.join(folder, f)):
            low = dll.lower()
            base = low[:-4] if low.endswith(".dll") else low
            if low in present or base in SYSTEM or low.startswith(("api-ms-win-", "ext-ms-win-")):
                continue
            bad.append(f"{f} -> {dll}")
    for name in ("conquerorsengine.exe", "conquerorslauncher.exe", "conquerorsruntime.exe"):
        path = os.path.join(folder, name)
        if os.path.exists(path) and subsystem(path) != 2:
            bad.append(f"{name} is a console program (a black terminal window opens with it); it must be a GUI program")
    if bad:
        print("MISSING DLLs (not in the folder, not a Windows system DLL):")
        print("\n".join("  " + b for b in bad))
        sys.exit(1)
    print("every imported DLL is in the folder or belongs to Windows")

main()
