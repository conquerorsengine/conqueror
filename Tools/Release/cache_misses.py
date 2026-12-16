#!/usr/bin/env python3
"""cache_misses.py <Conqueror log>...: the shaders that were not in the shader cache (the DxGL layer names each one). A first start that compiles any is
slow on a real laptop (0.59.0: 77 s). Exit code 1 when there is any."""
import sys
n = 0
for path in sys.argv[1:]:
    for line in open(path, encoding="utf-8", errors="replace"):
        if "was not in the shader cache" in line:
            n += 1
            if n <= 30:
                print(line.strip()[:200])
print(f"{n} shader(s) were not in the shader cache")
sys.exit(1 if n else 0)
