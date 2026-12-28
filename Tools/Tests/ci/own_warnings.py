#!/usr/bin/env python3
"""Compiler warnings in our own code (not in External/) of a build log: own_warnings.py <build log>. Fails when there are any."""
import re
import sys

found = {}
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    # GCC / clang: path:line:column: warning: ...   MSVC: path(line,column): warning C1234: ...
    m = re.match(r"\s*(?:\d+>)?(?P<file>[^\s(][^(:]*(?::\\[^(:]*)?)[:(](?P<line>\d+)[^:]*:?\s*(?:\d+:)?\s*warning\b[ :]*(?P<text>.*)", line)
    if not m:
        continue
    path = m["file"].replace("\\", "/")
    if re.search(r"(^|/)(Engine|Editor|Runtime|Launcher|Tools)/", path) and "/External/" not in path and not path.startswith("External/") and "/_deps/" not in path:
        found.setdefault((path, m["line"], m["text"].strip()), None)
for path, line, text in found:
    print(f"{path}:{line}: {text}")
print(f"{len(found)} warnings in our own code")
sys.exit(1 if found else 0)
