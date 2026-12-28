#!/usr/bin/env python3
"""The build_portable_package test (264): opens the built .cqspace package with the player (conquerorsruntime) and checks it with the player's
automation commands: the package is unpacked, the game's start scene loads; a package needing a newer engine is rejected with a clear message.

usage: run_player.py <bin folder> <package folder>
"""
import glob
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "player"))
from headless_player import check

bin_dir, out_dir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
packages = glob.glob(os.path.join(out_dir, "*.cqspace"))
if not packages:
    sys.exit(f"no .cqspace in {out_dir}")
check(bin_dir, packages[0], "wait_until 60000 game mode project\nwait 30\ngame report\ngame expect_refuses_engine 9.999.0 newer\nquit\n", 160)
print("player opened", os.path.basename(packages[0]))
