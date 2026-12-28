#!/usr/bin/env python3
"""The build_prebuilt_player test (47): puts into the editor's folder a "Windows Build Support" module as if installed from the Hub (its
player is a copy of this computer's player under the .exe name: only packaging is tried, it is not run) or removes it.

usage: fake_player_module.py <editor bin folder> create|remove [module id] [platform key] [exe name]
(default: windows windows ConquerorRuntime.exe; for the platform key "android" the last argument names the processor types, e.g.
arm64-v8a,x86_64)
"""
import os
import shutil
import sys

bin_dir, action = os.path.abspath(sys.argv[1]), sys.argv[2]
module_id = sys.argv[3] if len(sys.argv) > 3 else "windows"
key = sys.argv[4] if len(sys.argv) > 4 else "windows"
exe_name = sys.argv[5] if len(sys.argv) > 5 else "ConquerorRuntime.exe"
# The same rule as InstallRootOf (EditorInstalls.cpp): a released engine keeps its modules one level above bin
root = os.path.dirname(bin_dir)
if os.path.basename(bin_dir) != "bin" or not (os.path.exists(os.path.join(root, "conqueror-install.json")) or os.path.isdir(os.path.join(root, "Modules"))):
    root = bin_dir
module = os.path.join(root, "Modules", module_id)
marker = os.path.join(module, "FAKE_TEST_MODULE")
if action == "remove":
    if os.path.isfile(marker):
        shutil.rmtree(module)
    modules = os.path.join(root, "Modules")
    if os.path.isdir(modules) and not os.listdir(modules):
        os.rmdir(modules)
else:
    if os.path.isdir(module) and not os.path.isfile(marker):
        sys.exit(f"a real {module_id} module is installed here; not touching it")
    if key == "android":
        # The packager strips and packs the library, nothing runs it
        for abi in exe_name.split(","):
            os.makedirs(os.path.join(module, "player", key, abi), exist_ok=True)
            open(os.path.join(module, "player", key, abi, "libconqueror.so"), "wb").write(b"\x7fELF fake " + abi.encode())
        open(marker, "w").write("created by a regression test\n")
        print("ok", action, module)
        sys.exit(0)
    player = os.path.join(module, "player", key, "bin")
    os.makedirs(player, exist_ok=True)
    # (a Windows build tried with Wine has the .exe although this script runs on Linux)
    runtime = os.path.join(bin_dir, "conquerorsruntime")
    shutil.copy2(runtime if os.path.exists(runtime) else runtime + ".exe", os.path.join(player, exe_name))
    if exe_name.endswith(".exe"):
        open(os.path.join(player, "fake.dll"), "wb").write(b"MZ fake")
    else:
        os.makedirs(os.path.join(module, "player", key, "lib"), exist_ok=True)
        open(os.path.join(module, "player", key, "lib", "libfake.so"), "wb").write(b"\x7fELF fake")
    open(marker, "w").write("created by the regression test build_prebuilt_player\n")
print("ok", action, module)
