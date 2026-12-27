# build_host_python: in the built game this script writes what it finds into the file named by CQ_GAME_PROBE. json is Python code and math an
# extension module of the standard library the game brings along
import json
import math
import os
import sys

from nativebridge import *


class GameProbe:
    def start(self):
        self._ticks = 0

    def update(self, dt):
        self._ticks += 1
        target = os.environ.get("CQ_GAME_PROBE")
        if self._ticks == 5 and target:
            with open(target, "w") as f:
                f.write(json.dumps({"ticks": int(math.sqrt(self._ticks * self._ticks)), "version": sys.version.split()[0], "library": os.path.dirname(os.__file__)}))
