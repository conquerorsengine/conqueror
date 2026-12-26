#!/usr/bin/env python3
# same_text.py <folder> run=<n> <a>=<b> <c>!=<d> ...: for a test that runs in two editors (matrix 0 / 1): compares after the second one the text files
# <folder>/<name>.txt. a=b: every line identical; c!=d: at least half of the lines differ. An empty or missing file fails
import os, sys

folder, words = sys.argv[1], sys.argv[2:]
if "run=0" in words:
    sys.exit(0)


def lines(name):
    path = os.path.join(folder, name + ".txt")
    return open(path, encoding="utf-8").read().splitlines() if os.path.exists(path) else []


bad = False
for word in words:
    if word.startswith("run="):
        continue
    same = "!=" not in word
    a, b = (lines(n) for n in word.split("=" if same else "!="))
    count = max(len(a), len(b))
    different = sum(x != y for x, y in zip(a, b)) + abs(len(a) - len(b))
    good = count > 0 and (different == 0 if same else different * 2 >= count)
    print(f"{word}: {count} lines, {different} differ: {'ok' if good else 'WRONG'}")
    bad |= not good
sys.exit(1 if bad else 0)
