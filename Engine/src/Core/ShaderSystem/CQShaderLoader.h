#pragma once

#include "Core/Base/Base.h"
#include "Core/ShaderSystem/ShaderLanguage.h"

#include <string>
#include <vector>

namespace Conqueror
{
    struct CQShaderSource
    {
        ShaderLanguage Language = ShaderLanguage::GLSL;
        std::string Source;
        // All files that go into the source (for hot-reload and the cache key)
        std::vector<std::string> Dependencies;
    };

    // .cqsh loader
    //   #language GLSL               -> language header (first line, optional)
    //   #include "Common/Lighting.glsl"
    //       resolved against the shader's folder first, then against the Engine/src/Shaders root;
    //       every file is included once (no include guard needed).
    class CQ_API CQShaderLoader
    {
    public:
        static CQShaderSource Load(const std::string& filepath);
        // Processes an in-memory source (Shader Editor), resolving the includes
        static CQShaderSource LoadFromString(const std::string& source, const std::string& virtualPath = "");
    private:
        static CQShaderSource ParseHeader(const std::string& rawSource);
    };
}
