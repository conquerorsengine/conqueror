# script_languages: start and update of a Python script reach the engine, the field has its value, the standard library is there (json
# is Python code, math an extension module)
import json
import math

from nativebridge import *


class LangProbe:
    wanted = 5

    def start(self):
        self._ticks = 0
        CreateEntity(json.loads('["Probe_Start"]')[0])

    def update(self, dt):
        self._ticks += 1
        if self._ticks == int(math.sqrt(self.wanted * self.wanted)):
            CreateEntity("Probe_Update")
