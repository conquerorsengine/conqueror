# usegrad.py <shader folder>: the material textures take their bias through the derivatives instead of texture()'s bias
import re, sys
p = sys.argv[1] + "/Include/PBRForwardFragment.glsl"; s = open(p, newline="").read()
s, n = re.subn(r"texture\((u_\w+Map), (\w+), cqLodBias\)", r"CQ_BiasedTexture(\1, \2, cqLodBias)", s)
i = s.index("float CQ_MaterialLodBias(vec2 uvRef)")
s = s[:i] + "vec4 CQ_BiasedTexture(sampler2D map, vec2 at, float lodBias)\n{\n    float k = exp2(lodBias);\n    return textureGrad(map, at, dFdx(at) * k, dFdy(at) * k);\n}\n\n" + s[i:]
import os; t = p + ".new"; open(t, "w", newline="").write(s); os.replace(t, p); print(n, "places")
