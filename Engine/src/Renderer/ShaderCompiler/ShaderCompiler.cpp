#include "ShaderCompiler.h"
#include <random>
#include "Core/Logging/Log.h"
#include <glad/glad.h>
#include "Core/Utils/FileSystem.h"
#include "Core/Utils/Platform.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Renderer/RHI/RendererAPI.h"
#if defined(__EMSCRIPTEN__)
    #include <emscripten/html5.h>
#endif

#include <glslang/Public/ShaderLang.h>
#include <glslang/Public/ResourceLimits.h>
#include <SPIRV/GlslangToSpv.h>
#include <SPIRV/disassemble.h>

#include <spirv_cross.hpp>
#include <spirv_glsl.hpp>
#include <spirv_hlsl.hpp>
#include <spirv_msl.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <regex>
#include <memory>
#include <mutex>
#include <sstream>

namespace Conqueror
{
    namespace
    {
        bool s_Initialized = false;
        std::mutex s_Mutex;
        ShaderCompiler::Settings s_Settings;
        ShaderCompiler::Stats s_Stats;
        constexpr uint32_t kCacheVersion = 6;   // 4: the target profile (330 / 410 / ES) + ES block names; 6: zero initial values for variables

        EShLanguage ToGlslang(ShaderStage s)
        {
            switch (s)
            {
                case ShaderStage::Vertex: return EShLangVertex;
                case ShaderStage::Fragment: return EShLangFragment;
                case ShaderStage::Geometry: return EShLangGeometry;
                case ShaderStage::Compute: return EShLangCompute;
                case ShaderStage::TessControl: return EShLangTessControl;
                case ShaderStage::TessEvaluation: return EShLangTessEvaluation;
            }
            return EShLangVertex;
        }

        uint64_t Fnv1a(const std::string& s, uint64_t h = 1469598103934665603ull)
        {
            for (unsigned char c : s)
            {
                h ^= c;
                h *= 1099511628211ull;
            }
            return h;
        }

        // The (pre-warmed) cache that comes with the game: in the working folder
        std::filesystem::path ShippedCacheDir()
        {
            std::error_code ec;
            return std::filesystem::current_path(ec) / "Cache" / "ShaderCache";
        }

        // The write target: the user data folder if the working folder is not writable (/usr/share on AGL / Yocto,
        // Program Files, a read-only install outside an Android APK). The result is checked once per folder.
        std::filesystem::path CacheDir()
        {
            if (!s_Settings.CacheDirectory.empty())
                return s_Settings.CacheDirectory;
            static std::mutex s_DirMutex;
            static std::filesystem::path s_Checked, s_Result;
            const auto local = ShippedCacheDir();
            std::lock_guard<std::mutex> lock(s_DirMutex);
            if (local == s_Checked)
                return s_Result;
            s_Checked = local;
            s_Result = local;
            if (!FileSystem::IsWritableDirectory(local.string(), true))
            {
                std::string base = Platform::GetUserAppDataDirectory();
                if (base.empty())
                    base = Platform::GetTempDirectory();
                char tag[32];
                snprintf(tag, sizeof(tag), "%016llx", (unsigned long long)Fnv1a(local.string()));
                s_Result = std::filesystem::path(base) / "ConquerorEngine" / "ShaderCache" / tag;
                CQ_CORE_INFO("Shader cache: {0} is read-only, using {1}", local.string(), s_Result.string());
            }
            return s_Result;
        }

        // Cache file: [version][stage count] { stage, glsl size, glsl, spirv word count, spirv }
        bool LoadCache(const std::filesystem::path& file, std::map<ShaderStage, std::string>& glsl, std::map<ShaderStage, std::vector<uint32_t>>& spirv)
        {
            std::ifstream f(file, std::ios::binary);
            if (!f)
                return false;
            uint32_t version = 0, count = 0;
            f.read((char*)&version, 4);
            f.read((char*)&count, 4);
            if (!f || version != kCacheVersion || count > 8)
                return false;
            for (uint32_t i = 0; i < count; ++i)
            {
                uint32_t stage = 0, glslSize = 0, words = 0;
                f.read((char*)&stage, 4);
                f.read((char*)&glslSize, 4);
                if (!f || glslSize > (64u << 20))
                    return false;
                std::string text(glslSize, '\0');
                f.read(text.data(), glslSize);
                f.read((char*)&words, 4);
                if (!f || words > (16u << 20))
                    return false;
                std::vector<uint32_t> code(words);
                f.read((char*)code.data(), (std::streamsize)words * 4);
                if (!f)
                    return false;
                glsl[(ShaderStage)stage] = std::move(text);
                spirv[(ShaderStage)stage] = std::move(code);
            }
            return true;
        }

        void SaveCache(const std::filesystem::path& file, const std::map<ShaderStage, std::string>& glsl, const std::map<ShaderStage, std::vector<uint32_t>>& spirv)
        {
            std::error_code ec;
            std::filesystem::create_directories(file.parent_path(), ec);
            // The temporary file is unique on every write: so two editors sharing the same cache (parallel tests) do not write
            // mixed into the same .tmp and leave a broken cache file; rename puts the written file in place in one go
            std::filesystem::path tmp = file;
            tmp += "." + std::to_string(std::random_device{}()) + ".tmp";
            {
                std::ofstream f(tmp, std::ios::binary);
                if (!f)
                    return;
                uint32_t version = kCacheVersion, count = (uint32_t)glsl.size();
                f.write((const char*)&version, 4);
                f.write((const char*)&count, 4);
                for (const auto& [stage, text] : glsl)
                {
                    uint32_t st = (uint32_t)stage, size = (uint32_t)text.size();
                    const auto it = spirv.find(stage);
                    uint32_t words = it != spirv.end() ? (uint32_t)it->second.size() : 0;
                    f.write((const char*)&st, 4);
                    f.write((const char*)&size, 4);
                    f.write(text.data(), size);
                    f.write((const char*)&words, 4);
                    if (words)
                        f.write((const char*)it->second.data(), (std::streamsize)words * 4);
                }
            }
            std::filesystem::rename(tmp, file, ec);
            if (ec)
                std::filesystem::remove(tmp, ec);
        }

        std::string TypeName(const spirv_cross::Compiler& comp, const spirv_cross::SPIRType& type)
        {
            using BT = spirv_cross::SPIRType::BaseType;
            if (type.basetype == BT::Struct)
                return comp.get_name(type.self).empty() ? "struct" : comp.get_name(type.self);
            if (type.basetype == BT::SampledImage || type.basetype == BT::Image || type.basetype == BT::Sampler)
            {
                switch (type.image.dim)
                {
                    case spv::Dim2D: return type.image.arrayed ? "sampler2DArray" : (type.image.depth ? "sampler2DShadow" : "sampler2D");
                    case spv::Dim3D: return "sampler3D";
                    case spv::DimCube: return "samplerCube";
                    default: return "sampler";
                }
            }
            std::string base;
            switch (type.basetype)
            {
                case BT::Float: base = "float"; break;
                case BT::Int: base = "int"; break;
                case BT::UInt: base = "uint"; break;
                case BT::Boolean: base = "bool"; break;
                case BT::Double: base = "double"; break;
                default: base = "?"; break;
            }
            if (type.columns > 1)
                return (base == "float" ? std::string("mat") : base.substr(0, 1) + "mat") + std::to_string(type.columns) +
                       (type.vecsize != type.columns ? "x" + std::to_string(type.vecsize) : "");
            if (type.vecsize > 1)
            {
                std::string prefix = base == "float" ? "" : base == "int" ? "i" : base == "uint" ? "u" : base == "bool" ? "b" : "d";
                return prefix + "vec" + std::to_string(type.vecsize);
            }
            return base;
        }
    }

    const char* ShaderCompiler::StageName(ShaderStage s)
    {
        switch (s)
        {
            case ShaderStage::Vertex: return "vertex";
            case ShaderStage::Fragment: return "fragment";
            case ShaderStage::Geometry: return "geometry";
            case ShaderStage::Compute: return "compute";
            case ShaderStage::TessControl: return "tess_control";
            case ShaderStage::TessEvaluation: return "tess_evaluation";
        }
        return "?";
    }

    void ShaderCompiler::Init()
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        if (s_Initialized)
            return;
        glslang::InitializeProcess();
        s_Initialized = true;
        if (const char* env = std::getenv("CQ_SHADER_SPIRV"))
            s_Settings.Enabled = std::string(env) != "0";
        CQ_CORE_INFO("ShaderCompiler: SPIR-V pipeline {0} (glslang + SPIRV-Cross)", s_Settings.Enabled ? "enabled" : "disabled");
    }

    void ShaderCompiler::Shutdown()
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        if (!s_Initialized)
            return;
        glslang::FinalizeProcess();
        s_Initialized = false;
        CQ_CORE_INFO("ShaderCompiler: {0} compiled, {1} cache hits, {2} fallbacks", s_Stats.Compiled, s_Stats.CacheHits, s_Stats.Fallbacks);
    }

    ShaderCompiler::Settings& ShaderCompiler::GetSettings() { return s_Settings; }
    const ShaderCompiler::Stats& ShaderCompiler::GetStats() { return s_Stats; }

    namespace
    {
        bool s_RelaxedVulkan11 = false;
        int s_TextureBudget16 = -1;   // -1: queried in OpenGL

        // The translation layers over Direct3D (GL_VERSION "... Conqueror DxGL" / "... D12GL"): explicit LOD in the TAA loops
        // (Include/TAAFragment.glsl, CQ_EXPLICIT_LOD). The answer is kept only once a context answered (a call before any context exists
        // returned "no" for the whole run before)
        int s_ExplicitLod = -1;
        bool ExplicitLod()
        {
            if (s_ExplicitLod < 0)
            {
                const char* version = glad_glGetString ? reinterpret_cast<const char*>(glGetString(GL_VERSION)) : nullptr;
                if (!version)
                    return false;
                s_ExplicitLod = (std::strstr(version, "DxGL") || std::strstr(version, "D12GL")) ? 1 : 0;
            }
            return s_ExplicitLod == 1;
        }

        // Windows on ARM without a graphics driver (a virtual machine): the software device that comes with Windows writes wrong machine code for a pixel shader whose variables do
        // not fit into a small stack frame (D3D12Core.cpp: "str s0,[x28]", the stack pointer is missing) and ends the program. TAA's program for thin gaps
        // (Include/TAAFragment.glsl, ResolveGap) is over that size: there the gaps are resolved like every other pixel. CQ_SMALL_FRAMES=0 / 1 sets it (tests)
        int s_SmallFrames = -1;
        bool SmallFrames()
        {
            if (s_SmallFrames < 0)
            {
                if (const char* set = std::getenv("CQ_SMALL_FRAMES"); set && (set[0] == '0' || set[0] == '1'))
                    return (s_SmallFrames = set[0] - '0') == 1;
                #if defined(_M_ARM64) || (defined(_WIN32) && defined(__aarch64__))
                const char* renderer = glad_glGetString ? reinterpret_cast<const char*>(glGetString(GL_RENDERER)) : nullptr;
                if (!renderer)
                    return false;
                s_SmallFrames = std::strstr(renderer, "Microsoft Basic Render") ? 1 : 0;
                #else
                s_SmallFrames = 0;
                #endif
            }
            return s_SmallFrames == 1;
        }

        // The graphics cards made by Apple limit a negative texture bias (Include/BiasedTexture.glsl, CQ_BIAS_BY_AXES). The card's own name decides, on every API: Metal's
        // vendor is Apple with an AMD or Intel card too, a browser tells the card only when asked for it. CQ_BIAS_BY_AXES=0 / 1 sets it (tests)
        int s_BiasByAxes = -1;
        bool BiasByAxes()
        {
            if (s_BiasByAxes < 0)
            {
                if (const char* set = std::getenv("CQ_BIAS_BY_AXES"); set && (set[0] == '0' || set[0] == '1'))
                    return (s_BiasByAxes = set[0] - '0') == 1;
                const char* renderer = glad_glGetString ? reinterpret_cast<const char*>(glGetString(GL_RENDERER)) : nullptr;
                if (!renderer)
                    return false;
                std::string name = renderer;
#if defined(__EMSCRIPTEN__)
                if (RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL && emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), "WEBGL_debug_renderer_info"))
                    if (const char* unmasked = reinterpret_cast<const char*>(glGetString(0x9246)))   // UNMASKED_RENDERER_WEBGL
                        name = unmasked;
#endif
                s_BiasByAxes = (name.find("Apple") != std::string::npos || name.find("apple") != std::string::npos) && name.find("Software") == std::string::npos ? 1 : 0;
                if (s_BiasByAxes)
                    CQ_CORE_INFO("Shaders: {0} limits a texture's bias, it goes into the derivatives", name);
            }
            return s_BiasByAxes == 1;
        }

        bool TextureBudget16()
        {
            if (s_TextureBudget16 < 0)
            {
                GLint units = 32;
                if (glad_glGetIntegerv)
                    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &units);
                s_TextureBudget16 = units > 0 && units < 24 ? 1 : 0;
                if (s_TextureBudget16)
                    CQ_CORE_INFO("Shaders: GPU has {0} texture units per stage: reflection probes, APV, dynamic GI and planar reflections are "
                                 "not sampled (texture budget 16)", units);
            }
            return s_TextureBudget16 == 1;
        }

        uint32_t s_Slots2D = 0;   // 0: queried

        uint32_t Slots2D()
        {
            if (s_Slots2D == 0)
            {
                GLint units = 32;
                if (glad_glGetIntegerv)
                    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &units);
                s_Slots2D = (uint32_t)std::clamp<GLint>(units - 1, 1, 31);
            }
            return s_Slots2D;
        }

        // the array size of the 2D shader if fewer than 31 slots (not used in the CQ_TEXTURE_BUDGET_16
        // mode)
        std::string Slots2DDefine()
        {
            const uint32_t n = Slots2D();
            return n < 31 && !TextureBudget16() ? "#define CQ_2D_SLOTS " + std::to_string(n) + "\n" : std::string();
        }
    }

    void ShaderCompiler::SetRelaxedTargetVulkan11(bool enabled) { s_RelaxedVulkan11 = enabled; }
    void ShaderCompiler::SetTextureBudget16(bool enabled) { s_TextureBudget16 = enabled ? 1 : 0; }
    bool ShaderCompiler::IsTextureBudget16() { return TextureBudget16(); }
    void ShaderCompiler::Set2DTextureSlots(uint32_t slots) { s_Slots2D = std::clamp<uint32_t>(slots, 1u, 31u); }
    uint32_t ShaderCompiler::Get2DTextureSlots() { return Slots2D(); }
    static uint32_t s_SamplerGroup2D = 0;
    void ShaderCompiler::Set2DSamplerGroup(uint32_t slots) { s_SamplerGroup2D = slots; }
    uint32_t ShaderCompiler::Get2DSamplerGroup() { return s_SamplerGroup2D; }

    bool ShaderCompiler::CompileToSPIRV(const std::map<ShaderStage, std::string>& sources, const std::string& name,
                                        std::map<ShaderStage, std::vector<uint32_t>>& outSpirv, std::string& errors, bool vulkanRelaxed)
    {
        if (!s_Initialized)
            Init();

        std::vector<std::unique_ptr<glslang::TShader>> shaders;
        glslang::TProgram program;
        // Without EShMsgVulkanRules glslang keeps "OpenGL" next to the Vulkan client and takes OpenGL's table of built-in names for both: when a program had been
        // compiled with OpenGL's rules first, gl_VertexIndex was unknown afterwards
        const EShMessages messages = (EShMessages)(EShMsgSpvRules | (vulkanRelaxed ? EShMsgVulkanRules : EShMsgDefault));
        std::vector<std::string> names;
        names.reserve(sources.size());

        for (const auto& [stage, src] : sources)
        {
            auto shader = std::make_unique<glslang::TShader>(ToGlslang(stage));
            const char* str = src.c_str();
            names.push_back(name + ":" + StageName(stage));
            const char* nm = names.back().c_str();
            shader->setStringsWithLengthsAndNames(&str, nullptr, &nm, 1);
            if (vulkanRelaxed)
            {
                shader->setEnvInput(glslang::EShSourceGlsl, ToGlslang(stage), glslang::EShClientVulkan, 100);
                shader->setEnvClient(glslang::EShClientVulkan, s_RelaxedVulkan11 ? glslang::EShTargetVulkan_1_1 : glslang::EShTargetVulkan_1_2);
                shader->setEnvTarget(glslang::EShTargetSpv, s_RelaxedVulkan11 ? glslang::EShTargetSpv_1_3 : glslang::EShTargetSpv_1_5);
                shader->setEnvInputVulkanRulesRelaxed();
                shader->setGlobalUniformBlockName("CQ_Globals");
                shader->setGlobalUniformSet(0);
                shader->setGlobalUniformBinding(15);
                static std::string s_RelaxedPreamble;
                s_RelaxedPreamble = (s_TextureBudget16 == 1 ? std::string("#define CQ_TEXTURE_BUDGET_16 1\n") : std::string()) + Slots2DDefine() +
                                    (BiasByAxes() ? "#define CQ_BIAS_BY_AXES 1\n" : "");
                if (!s_RelaxedPreamble.empty())
                    shader->setPreamble(s_RelaxedPreamble.c_str());
            }
            else
            {
                shader->setEnvInput(glslang::EShSourceGlsl, ToGlslang(stage), glslang::EShClientOpenGL, 450);
                shader->setEnvClient(glslang::EShClientOpenGL, glslang::EShTargetOpenGL_450);
                shader->setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
                // OpenGL ES target: so the shaders can choose ES-specific paths (e.g. a depth texture cannot be filtered)
                // textureGather needs GLSL 4.00 / ESSL 3.10: on WebGL 2 (ES 3.0) and GL 3.3 Include/GatherCompat.glsl turns it into four reads
                const auto& prof = GLProfile::Current();
                const bool noGather = prof.GLSLES ? (prof.Major == 3 && prof.Minor == 0) : prof.GLSLVersion < 400;
                static std::string s_Preamble;
                s_Preamble.clear();
                if (prof.GLSLES)
                    s_Preamble += "#define CQ_GLES 1\n";
                if (noGather)
                    s_Preamble += "#define CQ_NO_GATHER 1\n";
                if (TextureBudget16())
                    s_Preamble += "#define CQ_TEXTURE_BUDGET_16 1\n";
                // The translation layers over Direct3D: explicit LOD in the TAA loops (ExplicitLod)
                if (ExplicitLod())
                    s_Preamble += "#define CQ_EXPLICIT_LOD 1\n";
                if (SmallFrames())
                    s_Preamble += "#define CQ_SMALL_FRAMES 1\n";
                if (BiasByAxes())
                    s_Preamble += "#define CQ_BIAS_BY_AXES 1\n";
                s_Preamble += Slots2DDefine();
                if (!s_Preamble.empty())
                    shader->setPreamble(s_Preamble.c_str());
            }
            shader->setAutoMapLocations(true);
            shader->setAutoMapBindings(true);
            if (!shader->parse(GetDefaultResources(), 450, false, messages))
            {
                errors += std::string("[") + StageName(stage) + "] " + shader->getInfoLog() + "\n";
                return false;
            }
            program.addShader(shader.get());
            shaders.push_back(std::move(shader));
        }

        if (!program.link(messages))
        {
            errors += std::string("[link] ") + program.getInfoLog() + "\n";
            return false;
        }
        if (!program.mapIO())
        {
            errors += std::string("[mapIO] ") + program.getInfoLog() + "\n";
            return false;
        }

        for (const auto& [stage, src] : sources)
        {
            glslang::TIntermediate* inter = program.getIntermediate(ToGlslang(stage));
            if (!inter)
            {
                errors += std::string("[") + StageName(stage) + "] no intermediate\n";
                return false;
            }
            glslang::SpvOptions options;
            options.generateDebugInfo = false;
            options.disableOptimizer = true;
            options.validate = false;
            std::vector<uint32_t> spirv;
            spv::SpvBuildLogger logger;
            glslang::GlslangToSpv(*inter, spirv, &logger, &options);
            if (spirv.empty())
            {
                errors += std::string("[") + StageName(stage) + "] SPIR-V generation failed: " + logger.getAllMessages() + "\n";
                return false;
            }
            outSpirv[stage] = std::move(spirv);
        }
        return true;
    }

    bool ShaderCompiler::CrossCompile(const std::vector<uint32_t>& spirv, const std::string& language, std::string& out, std::string& errors)
    {
        try
        {
            if (language == "glsl")
            {
                spirv_cross::CompilerGLSL comp(spirv);
                // The automatically assigned locations / bindings of loose uniforms are independent per
                // stage and clash at link time; left to the driver as in the original source (queried by
                // name).
                comp.get_shader_resources(); // scan all variables
                comp.get_active_interface_variables();
                for (uint32_t id = 0; id < (uint32_t)comp.get_ir().ids.size(); ++id)
                {
                    if (comp.get_ir().ids[id].get_type() != spirv_cross::TypeVariable)
                        continue;
                    if (comp.get_storage_class(id) != spv::StorageClassUniformConstant)
                        continue;
                    comp.unset_decoration(id, spv::DecorationBinding);
                    comp.unset_decoration(id, spv::DecorationLocation);
                }
                // Target: the active OpenGL profile (4.5: 450; 4.1 / 3.3 core; ES 3.x: 300/310/320 es)
                const auto& profile = GLProfile::Current();
                spirv_cross::CompilerGLSL::Options opt;
                // When the temporaries SPIRV-Cross produces for out / inout parameters (param_N) stayed without an initial value, the OpenGL
                // driver wrote a "used uninitialized" warning on every compile
                opt.force_zero_initialized_variables = true;
                opt.version = profile.GLSLVersion;
                opt.es = profile.GLSLES;
                opt.vulkan_semantics = false;
                opt.enable_420pack_extension = profile.GLSLVersion >= 420 || profile.Use420Pack;
                if (profile.GLSLES)
                {
                    opt.fragment.default_float_precision = spirv_cross::CompilerGLSL::Options::Highp;
                    opt.fragment.default_int_precision = spirv_cross::CompilerGLSL::Options::Highp;
                }
                comp.set_common_options(opt);
                // In GLSL ES the blocks between stages are flattened and the variables match BY NAME: instead of
                // different instance names like "vs_out" / "fs_in", the block type name that is the same in both
                // stages (VS_OUT_FragPos) is used
                if (profile.GLSLES)
                {
                    const auto resources = comp.get_shader_resources();
                    for (const auto* list : { &resources.stage_inputs, &resources.stage_outputs })
                        for (const auto& io : *list)
                            if (comp.get_type(io.base_type_id).basetype == spirv_cross::SPIRType::Struct)
                            {
                                const std::string blockName = comp.get_name(io.base_type_id);
                                if (!blockName.empty())
                                    comp.set_name(io.id, blockName);
                            }
                }
                // On targets that cannot write layout(binding), the block binding points with glUniformBlockBinding after
                // linking
                std::string directives;
                if (!profile.UniformBindingLayouts)
                    for (const auto& ub : comp.get_shader_resources().uniform_buffers)
                        if (comp.has_decoration(ub.id, spv::DecorationBinding))
                            directives += "// CQ_UBO_BINDING " + comp.get_name(ub.base_type_id) + " " +
                                          std::to_string(comp.get_decoration(ub.id, spv::DecorationBinding)) + "\n";
                out = comp.compile();
                // ES: a uniform initial value cannot be written -> remove it from the declaration, give it with
                // glUniform after linking
                if (!profile.UniformInitializers)
                {
                    static const std::regex initRe(R"(uniform\s+((?:highp|mediump|lowp)\s+)?(\w+)\s+(\w+)\s*=\s*([^;]+);)");
                    std::string result;
                    auto begin = std::sregex_iterator(out.begin(), out.end(), initRe);
                    size_t last = 0;
                    for (auto it = begin; it != std::sregex_iterator(); ++it)
                    {
                        const std::smatch& m = *it;
                        result += out.substr(last, (size_t)m.position(0) - last);
                        result += "uniform " + m[1].str() + m[2].str() + " " + m[3].str() + ";";
                        directives += "// CQ_UNIFORM_DEFAULT " + m[2].str() + " " + m[3].str() + " " + m[4].str() + "\n";
                        last = (size_t)(m.position(0) + m.length(0));
                    }
                    result += out.substr(last);
                    out = std::move(result);
                }
                if (!directives.empty())
                    out += "\n" + directives;
            }
            else if (language == "hlsl")
            {
                spirv_cross::CompilerHLSL comp(spirv);
                spirv_cross::CompilerHLSL::Options opt;
                opt.shader_model = 50;
                comp.set_hlsl_options(opt);
                out = comp.compile();
            }
            else if (language == "msl")
            {
                spirv_cross::CompilerMSL comp(spirv);
                spirv_cross::CompilerMSL::Options opt;
                opt.platform = spirv_cross::CompilerMSL::Options::macOS;
                opt.set_msl_version(2, 1);
                comp.set_msl_options(opt);
                out = comp.compile();
            }
            else
            {
                errors = "unknown target language " + language;
                return false;
            }
            return true;
        }
        catch (const std::exception& e)
        {
            errors = std::string("SPIRV-Cross (") + language + "): " + e.what();
            return false;
        }
    }

    void ShaderCompiler::Reflect(const std::vector<uint32_t>& spirv, ShaderStage stage, ShaderReflection& reflection)
    {
        try
        {
            spirv_cross::Compiler comp(spirv);
            auto resources = comp.get_shader_resources();
            const int mask = 1 << (int)stage;
            auto add = [&](ShaderUniformInfo info) {
                for (auto& u : reflection.Uniforms)
                    if (u.Name == info.Name)
                    {
                        u.StageMask |= mask;
                        return;
                    }
                info.StageMask = mask;
                reflection.Uniforms.push_back(std::move(info));
            };
            for (const auto& ub : resources.uniform_buffers)
            {
                ShaderUniformInfo info;
                const auto& type = comp.get_type(ub.base_type_id);
                info.Name = comp.get_name(ub.id).empty() ? ub.name : comp.get_name(ub.id);
                info.Type = comp.get_name(ub.base_type_id);
                info.IsBlock = true;
                info.Binding = comp.has_decoration(ub.id, spv::DecorationBinding) ? (int)comp.get_decoration(ub.id, spv::DecorationBinding) : -1;
                info.Size = (uint32_t)comp.get_declared_struct_size(type);
                add(info);
            }
            for (const auto& s : resources.sampled_images)
            {
                ShaderUniformInfo info;
                const auto& type = comp.get_type(s.type_id);
                info.Name = s.name;
                info.Type = TypeName(comp, comp.get_type(s.base_type_id));
                info.IsSampler = true;
                info.ArraySize = type.array.empty() ? 1 : type.array[0];
                info.Binding = comp.has_decoration(s.id, spv::DecorationBinding) ? (int)comp.get_decoration(s.id, spv::DecorationBinding) : -1;
                add(info);
            }
            // Loose (outside a block) uniforms: UniformConstant storage in OpenGL
            comp.get_active_interface_variables();
            for (uint32_t id : comp.get_active_interface_variables())
            {
                if (comp.get_storage_class(id) != spv::StorageClassUniformConstant)
                    continue;
                const auto& type = comp.get_type(comp.get_type_from_variable(id).self);
                const auto& varType = comp.get_type_from_variable(id);
                if (type.basetype == spirv_cross::SPIRType::SampledImage || type.basetype == spirv_cross::SPIRType::Image ||
                    type.basetype == spirv_cross::SPIRType::Sampler)
                    continue;
                ShaderUniformInfo info;
                info.Name = comp.get_name(id);
                if (info.Name.empty())
                    continue;
                info.Type = TypeName(comp, type);
                info.ArraySize = varType.array.empty() ? 1 : varType.array[0];
                add(info);
            }
            reflection.InstructionCount += (uint32_t)spirv.size();
        }
        catch (const std::exception& e)
        {
            CQ_CORE_WARN("ShaderCompiler: reflection failed: {0}", e.what());
        }
    }

    std::string ShaderCompiler::Disassemble(const std::vector<uint32_t>& spirv)
    {
        std::ostringstream ss;
        spv::Disassemble(ss, spirv);
        return ss.str();
    }

    bool ShaderCompiler::CompileForOpenGL(const std::map<ShaderStage, std::string>& sources, const std::string& name,
                                          std::map<ShaderStage, std::string>& outGLSL, ShaderReflection* reflection, std::string& errors,
                                          std::map<ShaderStage, std::vector<uint32_t>>* outSpirv)
    {
        if (!s_Settings.Enabled)
            return false;

        // Cache key: all stage sources + the pipeline version
        // The target profile is part of the key: so the 450 and "330" / "300 es" outputs do not mix
        const auto& profile = GLProfile::Current();
        // The 16-texture budget too (the CQ_TEXTURE_BUDGET_16 prefix): otherwise an output compiled without the budget (e.g. on OpenGL) was
        // reused on Direct3D / Metal, rejected at the 16-sampler limit, and it fell back to the original GLSL on every start
        uint64_t h = Fnv1a("cq-spirv-gl" + std::to_string(profile.GLSLVersion) + (profile.GLSLES ? "es" : "") +
                           (profile.UniformBindingLayouts ? "b" : "") + (TextureBudget16() ? "t16" : "") + (Slots2D() < 31 ? "s" + std::to_string(Slots2D()) : std::string()) +
                           // and the explicit-LOD prefix: an output compiled on OpenGL / Vulkan (no prefix) was reused on Direct3D 11, FXC could not
                           // unroll the TAA's loops (error X3511) and the TAA program did not link (the Windows editor under Wine after a Vulkan run)
                           (ExplicitLod() ? "xl" : "") + (BiasByAxes() ? "ba" : "") + (SmallFrames() ? "sf" : "") + "-v" +
                           std::to_string(kCacheVersion));
        for (const auto& [stage, src] : sources)
            h = Fnv1a(std::string(StageName(stage)) + "\n" + src, h);
        char hex[32];
        snprintf(hex, sizeof(hex), "%016llx", (unsigned long long)h);
        const std::filesystem::path cacheFile = CacheDir() / (std::string(hex) + ".cqsc");

        std::map<ShaderStage, std::vector<uint32_t>> spirv;
        auto loadCached = [&]() {
            if (LoadCache(cacheFile, outGLSL, spirv) && outGLSL.size() == sources.size())
                return true;
            // If the write target moved to the user folder, the cache that comes with the game is
            // still read
            const auto shipped = ShippedCacheDir() / cacheFile.filename();
            outGLSL.clear();
            spirv.clear();
            return shipped != cacheFile && LoadCache(shipped, outGLSL, spirv) && outGLSL.size() == sources.size();
        };
        if (s_Settings.UseCache && loadCached())
        {
            std::lock_guard<std::mutex> lock(s_Mutex);
            s_Stats.CacheHits++;
        }
        else
        {
            outGLSL.clear();
            spirv.clear();
            if (!CompileToSPIRV(sources, name, spirv, errors))
            {
                std::lock_guard<std::mutex> lock(s_Mutex);
                s_Stats.Fallbacks++;
                return false;
            }
            for (const auto& [stage, code] : spirv)
            {
                std::string glsl, err;
                if (!CrossCompile(code, "glsl", glsl, err))
                {
                    errors += err;
                    std::lock_guard<std::mutex> lock(s_Mutex);
                    s_Stats.Fallbacks++;
                    return false;
                }
                if (std::getenv("CQ_SHADER_DUMP"))
                {
                    std::error_code ec;
                    std::filesystem::path dir = CacheDir().parent_path() / "ShaderDump";
                    std::filesystem::create_directories(dir, ec);
                    std::ofstream(dir / (name + "_" + StageName(stage) + ".glsl")) << glsl;
                    std::ofstream(dir / (name + "_" + StageName(stage) + ".src.glsl")) << sources.at(stage);
                }
                outGLSL[stage] = std::move(glsl);
            }
            if (s_Settings.UseCache)
                SaveCache(cacheFile, outGLSL, spirv);
            std::lock_guard<std::mutex> lock(s_Mutex);
            s_Stats.Compiled++;
        }

        if (reflection)
        {
            reflection->Uniforms.clear();
            reflection->InstructionCount = 0;
            for (const auto& [stage, code] : spirv)
                Reflect(code, stage, *reflection);
        }
        if (outSpirv)
            *outSpirv = std::move(spirv);
        return true;
    }
}
