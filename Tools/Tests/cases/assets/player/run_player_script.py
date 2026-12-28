#!/usr/bin/env python3
"""Opens a test's project with the player (conquerorsruntime, the program inside every built game) and plays an automation file there.

usage: run_player_script.py <bin folder> <project folder> <automation file>
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from headless_player import check

check(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), open(sys.argv[3], encoding="utf-8").read(), 90)
