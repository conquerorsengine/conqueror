#!/usr/bin/env python3
"""Generates fallbacks for the GL functions WebGL lacks from the glad header (External/glad/include/glad/glad.h):
Engine/src/Renderer/GraphicsAPIs/OpenGL/GLMissingStubs.cpp

the glad pointers of desktop functions missing in WebGL 2 stay null (glDispatchCompute, glPolygonMode, glGetTexImage ...);
when WebAssembly calls a null pointer the page stops ("null function"). The signature of every fallback function matches the type in glad exactly
(WebAssembly checks the signature on an indirect call), writes a warning once on the first call and returns zero / empty.

  python3 Tools/Web/gen_gl_stubs.py      (when glad is regenerated)
"""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GLAD = ROOT / "External" / "glad" / "include" / "glad" / "glad.h"
OUT = ROOT / "Engine" / "src" / "Renderer" / "GraphicsAPIs" / "OpenGL" / "GLMissingStubs.cpp"

TYPEDEF = re.compile(r"^typedef (.+?) \(APIENTRYP (PFNGL\w+PROC)\)\((.*)\);\s*$")
GLAPI = re.compile(r"^GLAPI (PFNGL\w+PROC) glad_(gl\w+);\s*$")


def main():
    text = GLAD.read_text(encoding="utf-8").splitlines()
    types = {}
    for line in text:
        m = TYPEDEF.match(line)
        if m:
            types[m.group(2)] = (m.group(1).strip(), m.group(3).strip())
    funcs = []
    seen = set()
    for line in text:
        m = GLAPI.match(line)
        if m and m.group(2) not in seen and m.group(1) in types:
            seen.add(m.group(2))
            funcs.append((m.group(2), m.group(1)) + types[m.group(1)])

    out = [
        "// GENERATED: Tools/Web/gen_gl_stubs.py (do not edit by hand). Fallbacks with the same signature for GL functions",
        "// WebGL lacks: one warning at the first call, zero / empty return. Only in the Web (Emscripten) build.",
        "#include \"GLMissingStubs.h\"",
        "",
        "#if defined(__EMSCRIPTEN__)",
        "#include \"Core/Logging/Log.h\"",
        "#include <glad/glad.h>",
        "",
        "#if defined(__clang__)",
        "#pragma clang diagnostic ignored \"-Wunused-parameter\"",
        "#endif",
        "",
        "namespace Conqueror::GLProfile",
        "{",
        "    namespace",
        "    {",
        "        void Missing(const char* name) { CQ_CORE_WARN(\"{0} is not available in this graphics backend (WebGL 2 / WebGPU; call ignored)\", name); }",
        "",
    ]
    for name, _, ret, params in funcs:
        params = params if params and params != "void" else "void"
        body = f"static bool cqWarned = false; if (!cqWarned) {{ cqWarned = true; Missing(\"{name}\"); }}"
        if ret != "void":
            body += " return {};"
        out.append(f"        {ret} APIENTRY S_{name}({params}) {{ {body} }}")
    out += [
        "    }",
        "",
        "    int InstallMissingStubs()",
        "    {",
        "        int count = 0;",
    ]
    for name, _, _, _ in funcs:
        out.append(f"        if (!glad_{name}) {{ glad_{name} = &S_{name}; ++count; }}")
    out += [
        "        return count;",
        "    }",
        "}",
        "#else",
        "namespace Conqueror::GLProfile",
        "{",
        "    int InstallMissingStubs() { return 0; }",
        "}",
        "#endif",
        "",
    ]
    OUT.write_text("\n".join(out), encoding="utf-8")
    print(f"{OUT}: {len(funcs)} functions")


if __name__ == "__main__":
    main()
