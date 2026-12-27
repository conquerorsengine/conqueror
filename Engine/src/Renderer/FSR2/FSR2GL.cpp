#include "Renderer/SceneDepth.h"
#include "FSR2GL.h"

#include "Core/Logging/Log.h"
#include "Core/Utils/FileSystem.h"
#include "Core/Utils/Platform.h"
#include "Renderer/ShaderCompiler/ShaderCompiler.h"

#include <glad/glad.h>

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>
#include <spirv_glsl.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <vector>

namespace Conqueror::FSR2GL
{
    namespace
    {
        constexpr int kMaxResources = 64;
        constexpr GLuint kUniformBufferBase = 24;
        constexpr GLuint kCqUniformBinding = kUniformBufferBase + 6;   // 354: the flag for the engine's accumulation pass (cbCq)
        bool s_CqFreeze = false;
        bool s_CqParticleFreeze = false;   // 397
        GLuint s_CqFreezeMask = 0;   // does not clash with the engine's UBO bindings (0 frame, 1 lights, 7 post-processing)
        GLuint s_CqSkyDepth = 0;     // 366: the scene depth (internal resolution, sky 1.0); 0: the sky is ignored
        float s_CqRcasInterior = 0.0f;   // Liste 3 item 8: RCAS sharpness inside surfaces (0: off)
        bool s_CqCameraMoving = false;   // 366: the camera moved this frame (the accumulation pass's sky path)
        GLuint s_CqFogDelta = 0;         // 367: the change of the fog relative to the previous camera (internal resolution); 0: none
        bool s_CqMagnify = false;        // 369: the camera moved, the upscaling matrices are valid
        float s_CqInvViewProj[16] = {}, s_CqPrevViewProj[16] = {}, s_CqProjScale = 1.0f;
        GLuint s_CqExactRange = 0, s_CqExactShare = 0, s_CqExactWide = 0;   // 399: the exact depth (display resolution); 0: off
        float s_CqProjZ[2] = { 0.0f, 0.0f };

        struct FormatInfo
        {
            GLenum Internal;
            GLenum Format;
            GLenum Type;
            bool Integer;
        };

        FormatInfo MapFormat(FfxSurfaceFormat f)
        {
            switch (f)
            {
                case FFX_SURFACE_FORMAT_R32G32B32A32_TYPELESS:
                case FFX_SURFACE_FORMAT_R32G32B32A32_FLOAT: return { GL_RGBA32F, GL_RGBA, GL_FLOAT, false };
                case FFX_SURFACE_FORMAT_R16G16B16A16_FLOAT: return { GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false };
                case FFX_SURFACE_FORMAT_R16G16B16A16_UNORM: return { GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT, false };
                case FFX_SURFACE_FORMAT_R32G32_FLOAT:       return { GL_RG32F, GL_RG, GL_FLOAT, false };
                case FFX_SURFACE_FORMAT_R32_UINT:           return { GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, true };
                case FFX_SURFACE_FORMAT_R8G8B8A8_TYPELESS:
                case FFX_SURFACE_FORMAT_R8G8B8A8_UNORM:     return { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false };
                case FFX_SURFACE_FORMAT_R11G11B10_FLOAT:    return { GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV, false };
                case FFX_SURFACE_FORMAT_R16G16_FLOAT:       return { GL_RG16F, GL_RG, GL_HALF_FLOAT, false };
                case FFX_SURFACE_FORMAT_R16G16_UINT:        return { GL_RG16UI, GL_RG_INTEGER, GL_UNSIGNED_SHORT, true };
                case FFX_SURFACE_FORMAT_R16_FLOAT:          return { GL_R16F, GL_RED, GL_HALF_FLOAT, false };
                case FFX_SURFACE_FORMAT_R16_UINT:           return { GL_R16UI, GL_RED_INTEGER, GL_UNSIGNED_SHORT, true };
                case FFX_SURFACE_FORMAT_R16_UNORM:          return { GL_R16, GL_RED, GL_UNSIGNED_SHORT, false };
                case FFX_SURFACE_FORMAT_R16_SNORM:          return { GL_R16_SNORM, GL_RED, GL_SHORT, false };
                case FFX_SURFACE_FORMAT_R8_UNORM:           return { GL_R8, GL_RED, GL_UNSIGNED_BYTE, false };
                case FFX_SURFACE_FORMAT_R8_UINT:            return { GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, true };
                case FFX_SURFACE_FORMAT_R8G8_UNORM:         return { GL_RG8, GL_RG, GL_UNSIGNED_BYTE, false };
                case FFX_SURFACE_FORMAT_R32_FLOAT:          return { GL_R32F, GL_RED, GL_FLOAT, false };
                default:                                    return { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false };
            }
        }

        FfxSurfaceFormat FromGLFormat(GLenum internalFormat)
        {
            switch (internalFormat)
            {
                case GL_RGBA32F:         return FFX_SURFACE_FORMAT_R32G32B32A32_FLOAT;
                case GL_RGBA16F:         return FFX_SURFACE_FORMAT_R16G16B16A16_FLOAT;
                case GL_RGBA16:          return FFX_SURFACE_FORMAT_R16G16B16A16_UNORM;
                case GL_RG32F:           return FFX_SURFACE_FORMAT_R32G32_FLOAT;
                case GL_R32UI:           return FFX_SURFACE_FORMAT_R32_UINT;
                case GL_RGBA8:           return FFX_SURFACE_FORMAT_R8G8B8A8_UNORM;
                case GL_R11F_G11F_B10F:  return FFX_SURFACE_FORMAT_R11G11B10_FLOAT;
                case GL_RG16F:           return FFX_SURFACE_FORMAT_R16G16_FLOAT;
                case GL_R16F:            return FFX_SURFACE_FORMAT_R16_FLOAT;
                case GL_R8:              return FFX_SURFACE_FORMAT_R8_UNORM;
                case GL_RG8:             return FFX_SURFACE_FORMAT_R8G8_UNORM;
                case GL_R32F:
                case GL_DEPTH_COMPONENT32F:
                case GL_DEPTH24_STENCIL8:
                case GL_DEPTH32F_STENCIL8:
                case GL_DEPTH_COMPONENT24: return FFX_SURFACE_FORMAT_R32_FLOAT;
                default:                 return FFX_SURFACE_FORMAT_UNKNOWN;
            }
        }

        struct Resource
        {
            GLuint Texture = 0;
            bool Owned = false;
            FfxResourceDescription Desc{};
            GLenum InternalFormat = GL_RGBA8;
            bool Integer = false;
        };

        struct SrvUnit
        {
            GLint Unit;
            bool Linear;
        };

        struct Pipeline
        {
            GLuint Program = 0;
            std::vector<std::vector<SrvUnit>> Srvs;   // FSR 2 SRV order -> texture units (one per combined sampler)
            std::vector<GLuint> Uavs;                 // FSR 2 UAV order -> image unit
            std::vector<GLuint> Cbs;                  // FSR 2 constant buffer order -> UBO binding point
            GLint MaxTextureUnit = -1;
            GLint MaxImageUnit = -1;
            GLint CqMaskUnit = -1;   // 354: r_cq_freeze_mask (only the accumulation pass)
            GLint CqSkyUnit = -1;    // 366: r_cq_sky_depth (only RCAS: sky pixels are not sharpened)
            GLint CqFogUnit = -1;    // 367: r_cq_fog_delta (only the accumulation pass)
            GLint CqExactUnit[3] = { -1, -1, -1 };   // 399: r_cq_exact_range / share / wide (only the accumulation pass)
            bool HasCq = false;      // 354: the cbCq block
        };

        struct Context
        {
            std::string ShaderDir;
            Resource Resources[kMaxResources];
            int NextStatic = 1;   // 0: FFX_FSR2_RESOURCE_IDENTIFIER_NULL
            int NextDynamic = kMaxResources - 1;
            std::vector<FfxGpuJobDescription> Jobs;
            std::vector<std::unique_ptr<Pipeline>> Pipelines;
            GLuint SamplerPoint = 0;
            GLuint SamplerLinear = 0;
            GLuint Ubos[FFX_MAX_NUM_CONST_BUFFERS] = {};
            GLuint CqUbo = 0;
            int Upscaled = 0;     // the resource the accumulation pass wrote last
        };

        Context* Ctx(FfxFsr2Interface* backendInterface)
        {
            return *reinterpret_cast<Context**>(backendInterface->scratchBuffer);
        }

        std::wstring Widen(const std::string& s)
        {
            return std::wstring(s.begin(), s.end());
        }

        void CopyName(wchar_t (&dst)[64], const std::string& s)
        {
            const std::wstring w = Widen(s);
            const size_t n = std::min<size_t>(w.size(), 63);
            std::wmemcpy(dst, w.data(), n);
            dst[n] = 0;
        }

        // #include "..." -> the FSR 2 GLSL folder
        class Includer : public glslang::TShader::Includer
        {
        public:
            explicit Includer(std::string dir) : m_Dir(std::move(dir)) {}
            IncludeResult* includeLocal(const char* headerName, const char*, size_t) override { return Load(headerName); }
            IncludeResult* includeSystem(const char* headerName, const char*, size_t) override { return Load(headerName); }
            void releaseInclude(IncludeResult* result) override
            {
                if (!result)
                    return;
                delete static_cast<std::string*>(result->userData);
                delete result;
            }

        private:
            IncludeResult* Load(const char* name)
            {
                const std::string path = m_Dir + "/" + name;
                std::ifstream f(path, std::ios::binary);
                if (!f)
                    return nullptr;
                auto* text = new std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
                return new IncludeResult(path, text->data(), text->size(), text);
            }

            std::string m_Dir;
        };

        const char* PassFile(FfxFsr2Pass pass)
        {
            switch (pass)
            {
                case FFX_FSR2_PASS_DEPTH_CLIP:                 return "ffx_fsr2_depth_clip_pass.glsl";
                case FFX_FSR2_PASS_RECONSTRUCT_PREVIOUS_DEPTH: return "ffx_fsr2_reconstruct_previous_depth_pass.glsl";
                case FFX_FSR2_PASS_LOCK:                       return "ffx_fsr2_lock_pass.glsl";
                case FFX_FSR2_PASS_ACCUMULATE:
                case FFX_FSR2_PASS_ACCUMULATE_SHARPEN:         return "ffx_fsr2_accumulate_pass.glsl";
                case FFX_FSR2_PASS_RCAS:                       return "ffx_fsr2_rcas_pass.glsl";
                case FFX_FSR2_PASS_COMPUTE_LUMINANCE_PYRAMID:  return "ffx_fsr2_compute_luminance_pyramid_pass.glsl";
                case FFX_FSR2_PASS_GENERATE_REACTIVE:          return "ffx_fsr2_autogen_reactive_pass.glsl";
                case FFX_FSR2_PASS_TCR_AUTOGENERATE:           return "ffx_fsr2_tcr_autogen_pass.glsl";
                default:                                       return nullptr;
            }
        }

        // The translated GLSL cache: glslang + SPIRV-Cross take ~30 ms per pass; FSR 2 hitched ~250 ms when first selected. The
        // key: all files in the FSR 2 shader folder + the pass file + the defines (the output is the same GLSL)
        uint64_t HashBytes(const void* data, size_t size, uint64_t h = 1469598103934665603ull)
        {
            const auto* b = (const unsigned char*)data;
            for (size_t i = 0; i < size; ++i)
                h = (h ^ b[i]) * 1099511628211ull;
            return h;
        }

        uint64_t ShaderDirHash(const std::string& dir)
        {
            static std::string s_Dir;
            static uint64_t s_Hash = 0;
            if (s_Dir == dir && s_Hash)
                return s_Hash;
            std::vector<std::filesystem::path> files;
            std::error_code ec;
            for (const auto& e : std::filesystem::recursive_directory_iterator(dir, ec))
                if (e.is_regular_file(ec))
                    files.push_back(e.path());
            std::sort(files.begin(), files.end());
            uint64_t h = 1469598103934665603ull;
            for (const auto& f : files)
            {
                std::ifstream in(f, std::ios::binary);
                const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const std::string name = f.filename().string();
                h = HashBytes(name.data(), name.size(), h);
                h = HashBytes(data.data(), data.size(), h);
            }
            s_Dir = dir;
            s_Hash = h ? h : 1;
            return s_Hash;
        }

        std::filesystem::path TranslatedCacheDir()
        {
            static std::filesystem::path s_Dir;
            static bool s_Done = false;
            if (s_Done)
                return s_Dir;
            s_Done = true;
            std::error_code ec;
            const auto local = std::filesystem::current_path(ec) / "Cache" / "FSR2";
            if (!ec && FileSystem::IsWritableDirectory(local.string(), true))
                s_Dir = local;
            else if (const std::string user = Platform::GetUserAppDataDirectory(); !user.empty())
            {
                // Installed read-only (/opt, Program Files, a Mac app): without a cache every start compiled the passes again
                const auto dir = std::filesystem::path(user) / "ConquerorEngine" / "FSR2";
                if (FileSystem::IsWritableDirectory(dir.string(), true))
                    s_Dir = dir;
            }
            return s_Dir;
        }

        // Compiles an FSR 2 pass: Vulkan GLSL -> SPIR-V -> OpenGL GLSL 450 -> a GL compute program
        GLuint CompilePass(Context* c, FfxFsr2Pass pass, uint32_t contextFlags, std::string& error)
        {
            const char* file = PassFile(pass);
            if (!file)
            {
                error = "unknown pass";
                return 0;
            }
            const std::string path = c->ShaderDir + "/" + file;
            std::ifstream f(path, std::ios::binary);
            if (!f)
            {
                error = "cannot read " + path;
                return 0;
            }
            const std::string source((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            // The defines of the official Vulkan build (External/FidelityFX-FSR2/src/ffx-fsr2-api/CMakeLists.txt) + this context's permutation.
            // FP16 and wave operations off (OpenGL has no subgroup quad operations: the SPD shared memory path). The history
            // reprojection uses the reference Lanczos without a table (REPROJECT_USE_LANCZOS_TYPE 0: the Vulkan back end's choice for wave widths
            // other than 32 / 64); on this back end the table path softened the history every frame (blurry after 18 frames with a still camera)
            std::ostringstream pre;
            pre << "#define FFX_GPU 1\n#define FFX_GLSL 1\n#define FFX_HALF 0\n#define SPD_NO_WAVE_OPERATIONS 1\n"
                << "#define FFX_FSR2_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF 0\n"
                << "#define FFX_FSR2_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF 0\n"
                << "#define FFX_FSR2_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF 1\n"
                << "#define FFX_FSR2_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF 0\n"
                << "#define FFX_FSR2_OPTION_UPSAMPLE_USE_LANCZOS_TYPE 2\n"
                << "#define FFX_FSR2_OPTION_REPROJECT_USE_LANCZOS_TYPE 0\n"
                << "#define FFX_FSR2_OPTION_HDR_COLOR_INPUT " << ((contextFlags & FFX_FSR2_ENABLE_HIGH_DYNAMIC_RANGE) ? 1 : 0) << "\n"
                << "#define FFX_FSR2_OPTION_LOW_RESOLUTION_MOTION_VECTORS " << ((contextFlags & FFX_FSR2_ENABLE_DISPLAY_RESOLUTION_MOTION_VECTORS) ? 0 : 1) << "\n"
                << "#define FFX_FSR2_OPTION_JITTERED_MOTION_VECTORS " << ((contextFlags & FFX_FSR2_ENABLE_MOTION_VECTORS_JITTER_CANCELLATION) ? 1 : 0) << "\n"
                << "#define FFX_FSR2_OPTION_INVERTED_DEPTH " << ((contextFlags & FFX_FSR2_ENABLE_DEPTH_INVERTED) ? 1 : 0) << "\n"
                // The engine's own depth textures (Renderer/SceneDepth.h): FSR 2 sees the usual depth
                << "#define CQ_SCENE_DEPTH(stored) " << (SceneDepth::Reversed() ? "(1.0 - (stored))" : "(stored)") << "\n"
                << "#define FFX_FSR2_OPTION_APPLY_SHARPENING " << (pass == FFX_FSR2_PASS_ACCUMULATE_SHARPEN ? 1 : 0) << "\n";
            const std::string preamble = pre.str();

            std::string glsl;
            std::filesystem::path cacheFile;
            if (const auto cacheDir = TranslatedCacheDir(); !cacheDir.empty())
            {
                uint64_t key = ShaderDirHash(c->ShaderDir);
                key = HashBytes(file, std::strlen(file), key);
                key = HashBytes(preamble.data(), preamble.size(), key);
                char name[40];
                snprintf(name, sizeof(name), "%016llx.glsl", (unsigned long long)key);
                cacheFile = cacheDir / name;
                std::ifstream cached(cacheFile, std::ios::binary);
                if (cached)
                    glsl.assign((std::istreambuf_iterator<char>(cached)), std::istreambuf_iterator<char>());
            }
            if (glsl.empty())
            {
            ShaderCompiler::Init();
            glslang::TShader shader(EShLangCompute);
            const char* src = source.c_str();
            const char* name = path.c_str();
            shader.setStringsWithLengthsAndNames(&src, nullptr, &name, 1);
            shader.setPreamble(preamble.c_str());
            shader.setEnvInput(glslang::EShSourceGlsl, EShLangCompute, glslang::EShClientVulkan, 110);
            shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_1);
            shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_3);
            shader.setEntryPoint("main");
            Includer includer(c->ShaderDir);
            const EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules);
            if (!shader.parse(GetDefaultResources(), 450, false, messages, includer))
            {
                error = std::string(file) + ": " + shader.getInfoLog();
                return 0;
            }
            glslang::TProgram program;
            program.addShader(&shader);
            if (!program.link(messages))
            {
                error = std::string(file) + ": " + program.getInfoLog();
                return 0;
            }
            std::vector<uint32_t> spirv;
            glslang::SpvOptions spvOptions;
            glslang::GlslangToSpv(*program.getIntermediate(EShLangCompute), spirv, &spvOptions);

            try
            {
                spirv_cross::CompilerGLSL comp(std::move(spirv));
                spirv_cross::CompilerGLSL::Options options;
                options.version = 450;
                options.es = false;
                options.vulkan_semantics = false;
                options.enable_420pack_extension = true;
                // The temporaries SPIRV-Cross produces (param_N for out / inout parameters, FSR 2's clippingBox) stayed without an initial
                // value: the OpenGL driver wrote a "used uninitialized" warning on every compile
                options.force_zero_initialized_variables = true;
                comp.set_common_options(options);
                comp.build_dummy_sampler_for_combined_images();
                comp.build_combined_image_samplers();
                // The combined sampler name: CQFSR2_<texture>_S<L linear | P point | N texelFetch without a sampler> (a single
                // underscore, since GLSL rejects names containing "__")
                for (const auto& combined : comp.get_combined_image_samplers())
                {
                    const std::string image = comp.get_name(combined.image_id);
                    const std::string sampler = comp.get_name(combined.sampler_id);
                    const char kind = sampler == "s_LinearClamp" ? 'L' : sampler == "s_PointClamp" ? 'P' : 'N';
                    comp.set_name(combined.combined_id, "CQFSR2_" + image + "_S" + kind);
                    comp.unset_decoration(combined.combined_id, spv::DecorationBinding);
                }
                glsl = comp.compile();
            }
            catch (const std::exception& e)
            {
                error = std::string(file) + ": SPIRV-Cross: " + e.what();
                return 0;
            }
            if (!cacheFile.empty() && !glsl.empty())
            {
                const auto tmp = cacheFile.string() + ".tmp";
                {
                    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                    out << glsl;
                }
                std::error_code ec;
                std::filesystem::rename(tmp, cacheFile, ec);
            }
            }

            GLuint cs = glCreateShader(GL_COMPUTE_SHADER);
            const char* glslSrc = glsl.c_str();
            glShaderSource(cs, 1, &glslSrc, nullptr);
            glCompileShader(cs);
            GLint ok = 0;
            glGetShaderiv(cs, GL_COMPILE_STATUS, &ok);
            if (!ok)
            {
                char log[4096];
                glGetShaderInfoLog(cs, sizeof(log), nullptr, log);
                error = std::string(file) + ": GL compile: " + log;
                glDeleteShader(cs);
                return 0;
            }
            GLuint prog = glCreateProgram();
            glAttachShader(prog, cs);
            glLinkProgram(prog);
            glDeleteShader(cs);
            glGetProgramiv(prog, GL_LINK_STATUS, &ok);
            if (!ok)
            {
                char log[4096];
                glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
                error = std::string(file) + ": GL link: " + log;
                glDeleteProgram(prog);
                return 0;
            }
            return prog;
        }

        bool IsImageType(GLenum type)
        {
            switch (type)
            {
                case GL_IMAGE_2D:
                case GL_INT_IMAGE_2D:
                case GL_UNSIGNED_INT_IMAGE_2D:
                case GL_IMAGE_1D:
                case GL_UNSIGNED_INT_IMAGE_1D:
                    return true;
                default:
                    return false;
            }
        }

        bool IsSamplerType(GLenum type)
        {
            switch (type)
            {
                case GL_SAMPLER_2D:
                case GL_INT_SAMPLER_2D:
                case GL_UNSIGNED_INT_SAMPLER_2D:
                case GL_SAMPLER_1D:
                case GL_UNSIGNED_INT_SAMPLER_1D:
                    return true;
                default:
                    return false;
            }
        }

        // ---------------------------------------------------------------- FfxFsr2Interface

        FfxErrorCode GetDeviceCapabilitiesGL(FfxFsr2Interface*, FfxDeviceCapabilities* caps, FfxDevice)
        {
            caps->minimumSupportedShaderModel = FFX_SHADER_MODEL_5_1;
            caps->waveLaneCountMin = 32;
            caps->waveLaneCountMax = 64;
            caps->fp16Supported = false;
            caps->raytracingSupported = false;
            return FFX_OK;
        }

        FfxErrorCode CreateBackendContextGL(FfxFsr2Interface* backendInterface, FfxDevice)
        {
            Context* c = Ctx(backendInterface);
            glCreateSamplers(1, &c->SamplerPoint);
            glCreateSamplers(1, &c->SamplerLinear);
            for (GLuint s : { c->SamplerPoint, c->SamplerLinear })
            {
                glSamplerParameteri(s, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glSamplerParameteri(s, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
            glSamplerParameteri(c->SamplerPoint, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
            glSamplerParameteri(c->SamplerPoint, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glSamplerParameteri(c->SamplerLinear, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
            glSamplerParameteri(c->SamplerLinear, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glCreateBuffers(FFX_MAX_NUM_CONST_BUFFERS, c->Ubos);
            for (GLuint b : c->Ubos)
                glNamedBufferStorage(b, FFX_MAX_CONST_SIZE * sizeof(uint32_t), nullptr, GL_DYNAMIC_STORAGE_BIT);
            c->NextStatic = 1;
            c->NextDynamic = kMaxResources - 1;
            return FFX_OK;
        }

        FfxErrorCode DestroyBackendContextGL(FfxFsr2Interface* backendInterface)
        {
            Context* c = Ctx(backendInterface);
            for (Resource& r : c->Resources)
            {
                if (r.Owned && r.Texture)
                    glDeleteTextures(1, &r.Texture);
                r = Resource{};
            }
            for (auto& p : c->Pipelines)
                if (p && p->Program)
                    glDeleteProgram(p->Program);
            c->Pipelines.clear();
            if (c->SamplerPoint) glDeleteSamplers(1, &c->SamplerPoint);
            if (c->SamplerLinear) glDeleteSamplers(1, &c->SamplerLinear);
            glDeleteBuffers(FFX_MAX_NUM_CONST_BUFFERS, c->Ubos);
            if (c->CqUbo)
                glDeleteBuffers(1, &c->CqUbo);
            c->CqUbo = 0;
            c->SamplerPoint = c->SamplerLinear = 0;
            std::memset(c->Ubos, 0, sizeof(c->Ubos));
            c->Jobs.clear();
            return FFX_OK;
        }

        FfxErrorCode CreateResourceGL(FfxFsr2Interface* backendInterface, const FfxCreateResourceDescription* desc, FfxResourceInternal* out)
        {
            Context* c = Ctx(backendInterface);
            if (c->NextStatic >= c->NextDynamic)
                return FFX_ERROR_OUT_OF_MEMORY;
            if (desc->resourceDescription.type == FFX_RESOURCE_TYPE_BUFFER || desc->resourceDescription.type == FFX_RESOURCE_TYPE_TEXTURE3D)
                return FFX_ERROR_INVALID_ARGUMENT;
            out->internalIndex = c->NextStatic++;
            Resource& r = c->Resources[out->internalIndex];
            r.Desc = desc->resourceDescription;
            const uint32_t w = std::max(r.Desc.width, 1u);
            const uint32_t h = r.Desc.type == FFX_RESOURCE_TYPE_TEXTURE1D ? 1u : std::max(r.Desc.height, 1u);
            const uint32_t fullChain = (uint32_t)std::floor(std::log2((float)std::max(w, h))) + 1u;
            const uint32_t mips = r.Desc.mipCount ? std::min(r.Desc.mipCount, fullChain) : fullChain;
            r.Desc.mipCount = mips;
            const FormatInfo f = MapFormat(r.Desc.format);
            r.InternalFormat = f.Internal;
            r.Integer = f.Integer;
            r.Owned = true;
            glCreateTextures(GL_TEXTURE_2D, 1, &r.Texture);
            glTextureStorage2D(r.Texture, (GLsizei)mips, f.Internal, (GLsizei)w, (GLsizei)h);
            glTextureParameteri(r.Texture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(r.Texture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(r.Texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(r.Texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            if (desc->initData && desc->initDataSize)
            {
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTextureSubImage2D(r.Texture, 0, 0, 0, (GLsizei)w, (GLsizei)h, f.Format, f.Type, desc->initData);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            }
            else
            {
                for (uint32_t m = 0; m < mips; ++m)
                {
                    if (f.Integer)
                    {
                        const uint32_t zero[4] = {};
                        glClearTexImage(r.Texture, (GLint)m, GL_RGBA_INTEGER, GL_UNSIGNED_INT, zero);
                    }
                    else
                    {
                        const float zero[4] = {};
                        glClearTexImage(r.Texture, (GLint)m, GL_RGBA, GL_FLOAT, zero);
                    }
                }
            }
            return FFX_OK;
        }

        FfxErrorCode RegisterResourceGL(FfxFsr2Interface* backendInterface, const FfxResource* in, FfxResourceInternal* out)
        {
            Context* c = Ctx(backendInterface);
            if (in->resource == nullptr)
            {
                out->internalIndex = FFX_FSR2_RESOURCE_IDENTIFIER_NULL;
                return FFX_OK;
            }
            if (c->NextDynamic <= c->NextStatic)
                return FFX_ERROR_OUT_OF_MEMORY;
            out->internalIndex = c->NextDynamic--;
            Resource& r = c->Resources[out->internalIndex];
            r.Texture = (GLuint)(uintptr_t)in->resource;
            r.Owned = false;
            r.Desc = in->description;
            // descriptorData: the GL internal format (written by GetTextureResource)
            r.InternalFormat = in->descriptorData ? (GLenum)in->descriptorData : MapFormat(in->description.format).Internal;
            r.Integer = MapFormat(in->description.format).Integer;
            return FFX_OK;
        }

        FfxErrorCode UnregisterResourcesGL(FfxFsr2Interface* backendInterface)
        {
            Context* c = Ctx(backendInterface);
            for (int i = c->NextDynamic + 1; i < kMaxResources; ++i)
                c->Resources[i] = Resource{};
            c->NextDynamic = kMaxResources - 1;
            return FFX_OK;
        }

        FfxResourceDescription GetResourceDescriptionGL(FfxFsr2Interface* backendInterface, FfxResourceInternal resource)
        {
            Context* c = Ctx(backendInterface);
            if (resource.internalIndex <= 0 || resource.internalIndex >= kMaxResources)
                return FfxResourceDescription{};
            return c->Resources[resource.internalIndex].Desc;
        }

        FfxErrorCode DestroyResourceGL(FfxFsr2Interface* backendInterface, FfxResourceInternal resource)
        {
            Context* c = Ctx(backendInterface);
            if (resource.internalIndex <= 0 || resource.internalIndex >= kMaxResources)
                return FFX_OK;
            Resource& r = c->Resources[resource.internalIndex];
            if (r.Owned && r.Texture)
                glDeleteTextures(1, &r.Texture);
            r = Resource{};
            return FFX_OK;
        }

        FfxErrorCode CreatePipelineGL(FfxFsr2Interface* backendInterface, FfxFsr2Pass pass, const FfxPipelineDescription* desc, FfxPipelineState* out)
        {
            Context* c = Ctx(backendInterface);
            std::string error;
            const GLuint program = CompilePass(c, pass, desc->contextFlags, error);
            if (!program)
            {
                CQ_CORE_ERROR("FSR 2: {0}", error);
                return FFX_ERROR_BACKEND_API_ERROR;
            }
            auto p = std::make_unique<Pipeline>();
            p->Program = program;
            std::vector<std::string> srvNames, uavNames, cbNames;
            // Texture (combined sampler) and image variables: the units are assigned in order
            GLint count = 0;
            glGetProgramInterfaceiv(program, GL_UNIFORM, GL_ACTIVE_RESOURCES, &count);
            GLint nextTexture = 0, nextImage = 0;
            for (GLint i = 0; i < count; ++i)
            {
                const GLenum props[3] = { GL_TYPE, GL_LOCATION, GL_BLOCK_INDEX };
                GLint values[3] = {};
                glGetProgramResourceiv(program, GL_UNIFORM, (GLuint)i, 3, props, 3, nullptr, values);
                if (values[2] != -1 || values[1] < 0)
                    continue;
                char nameBuf[256];
                glGetProgramResourceName(program, GL_UNIFORM, (GLuint)i, sizeof(nameBuf), nullptr, nameBuf);
                std::string uname = nameBuf;
                const GLenum type = (GLenum)values[0];
                if (IsSamplerType(type) && uname.rfind("CQFSR2_", 0) == 0 && uname.size() > 10 && uname[uname.size() - 2] == 'S' &&
                    uname[uname.size() - 3] == '_')
                {
                    const char kind = uname.back();
                    const std::string image = uname.substr(7, uname.size() - 7 - 3);
                    if (image == "r_cq_sky_depth")
                    {
                        // 366: the engine's scene depth (RCAS does not sharpen the sky)
                        const GLint unit = nextTexture++;
                        glProgramUniform1i(program, values[1], unit);
                        p->CqSkyUnit = unit;
                        p->MaxTextureUnit = std::max(p->MaxTextureUnit, unit);
                        continue;
                    }
                    if (image == "r_cq_fog_delta")
                    {
                        // 367: the engine's fog delta texture (the accumulation pass), not in the SDK's
                        // resource table
                        const GLint unit = nextTexture++;
                        glProgramUniform1i(program, values[1], unit);
                        p->CqFogUnit = unit;
                        p->MaxTextureUnit = std::max(p->MaxTextureUnit, unit);
                        continue;
                    }
                    if (image == "r_cq_exact_range" || image == "r_cq_exact_share" || image == "r_cq_exact_wide")
                    {
                        // 399: the engine's exact depth (accumulation pass)
                        const GLint unit = nextTexture++;
                        glProgramUniform1i(program, values[1], unit);
                        p->CqExactUnit[image == "r_cq_exact_range" ? 0 : (image == "r_cq_exact_share" ? 1 : 2)] = unit;
                        p->MaxTextureUnit = std::max(p->MaxTextureUnit, unit);
                        continue;
                    }
                    if (image == "r_cq_freeze_mask")
                    {
                        // 354: the engine's mask, not in the SDK's resource table
                        const GLint unit = nextTexture++;
                        glProgramUniform1i(program, values[1], unit);
                        p->CqMaskUnit = unit;
                        p->MaxTextureUnit = std::max(p->MaxTextureUnit, unit);
                        continue;
                    }
                    auto it = std::find(srvNames.begin(), srvNames.end(), image);
                    size_t idx = (size_t)(it - srvNames.begin());
                    if (it == srvNames.end())
                    {
                        srvNames.push_back(image);
                        p->Srvs.emplace_back();
                    }
                    const GLint unit = nextTexture++;
                    glProgramUniform1i(program, values[1], unit);
                    p->Srvs[idx].push_back({ unit, kind == 'L' });
                    p->MaxTextureUnit = std::max(p->MaxTextureUnit, unit);
                }
                else if (IsImageType(type))
                {
                    const GLint unit = nextImage++;
                    glProgramUniform1i(program, values[1], unit);
                    uavNames.push_back(uname);
                    p->Uavs.push_back((GLuint)unit);
                    p->MaxImageUnit = std::max(p->MaxImageUnit, unit);
                }
            }
            GLint blocks = 0;
            glGetProgramInterfaceiv(program, GL_UNIFORM_BLOCK, GL_ACTIVE_RESOURCES, &blocks);
            // Every block is looked at: the engine's own cbCq can be the third block of a pass (RCAS: cbFSR2, cbRCAS, cbCq); the SDK's limit
            // applies to the SDK's constant buffers only (with "b < FFX_MAX_NUM_CONST_BUFFERS" a pass with three blocks left one of them
            // unbound and wrote a black image)
            for (GLint b = 0; b < blocks; ++b)
            {
                char nameBuf[256];
                glGetProgramResourceName(program, GL_UNIFORM_BLOCK, (GLuint)b, sizeof(nameBuf), nullptr, nameBuf);
                std::string bname = nameBuf;
                if (bname.size() > 2 && bname.compare(bname.size() - 2, 2, "_t") == 0)
                    bname.resize(bname.size() - 2);   // cbFSR2_t -> cbFSR2 (the name the SDK looks for)
                if (bname == "cbCq")
                {
                    glUniformBlockBinding(program, (GLuint)b, kCqUniformBinding);
                    p->HasCq = true;
                    continue;
                }
                if (cbNames.size() >= FFX_MAX_NUM_CONST_BUFFERS)
                    continue;
                const GLuint binding = kUniformBufferBase + (GLuint)cbNames.size();
                glUniformBlockBinding(program, (GLuint)b, binding);
                cbNames.push_back(bname);
                p->Cbs.push_back(binding);
            }
            if (srvNames.size() > FFX_MAX_NUM_SRVS || uavNames.size() > FFX_MAX_NUM_UAVS)
            {
                CQ_CORE_ERROR("FSR 2: {0} uses too many resources ({1} SRV / {2} UAV)", PassFile(pass), srvNames.size(), uavNames.size());
                glDeleteProgram(program);
                return FFX_ERROR_BACKEND_API_ERROR;
            }
            std::memset(out, 0, sizeof(*out));
            out->pipeline = p.get();
            out->srvCount = (uint32_t)srvNames.size();
            out->uavCount = (uint32_t)uavNames.size();
            out->constCount = (uint32_t)cbNames.size();
            for (size_t i = 0; i < srvNames.size(); ++i)
            {
                out->srvResourceBindings[i].slotIndex = (uint32_t)i;
                CopyName(out->srvResourceBindings[i].name, srvNames[i]);
            }
            for (size_t i = 0; i < uavNames.size(); ++i)
            {
                out->uavResourceBindings[i].slotIndex = (uint32_t)i;
                CopyName(out->uavResourceBindings[i].name, uavNames[i]);
            }
            for (size_t i = 0; i < cbNames.size(); ++i)
            {
                out->cbResourceBindings[i].slotIndex = (uint32_t)i;
                CopyName(out->cbResourceBindings[i].name, cbNames[i]);
            }
            c->Pipelines.push_back(std::move(p));
            return FFX_OK;
        }

        FfxErrorCode DestroyPipelineGL(FfxFsr2Interface* backendInterface, FfxPipelineState* pipeline)
        {
            Context* c = Ctx(backendInterface);
            if (!pipeline || !pipeline->pipeline)
                return FFX_OK;
            for (auto it = c->Pipelines.begin(); it != c->Pipelines.end(); ++it)
            {
                if (it->get() == pipeline->pipeline)
                {
                    if ((*it)->Program)
                        glDeleteProgram((*it)->Program);
                    c->Pipelines.erase(it);
                    break;
                }
            }
            pipeline->pipeline = nullptr;
            return FFX_OK;
        }

        FfxErrorCode ScheduleGpuJobGL(FfxFsr2Interface* backendInterface, const FfxGpuJobDescription* job)
        {
            Ctx(backendInterface)->Jobs.push_back(*job);
            return FFX_OK;
        }

        void ExecuteClear(Context* c, const FfxClearFloatJobDescription& job)
        {
            if (job.target.internalIndex <= 0 || job.target.internalIndex >= kMaxResources)
                return;
            const Resource& r = c->Resources[job.target.internalIndex];
            if (!r.Texture)
                return;
            for (uint32_t m = 0; m < std::max(r.Desc.mipCount, 1u); ++m)
            {
                if (r.Integer)
                {
                    const uint32_t v[4] = { (uint32_t)job.color[0], (uint32_t)job.color[1], (uint32_t)job.color[2], (uint32_t)job.color[3] };
                    glClearTexImage(r.Texture, (GLint)m, GL_RGBA_INTEGER, GL_UNSIGNED_INT, v);
                }
                else
                    glClearTexImage(r.Texture, (GLint)m, GL_RGBA, GL_FLOAT, job.color);
            }
        }

        void ExecuteCopy(Context* c, const FfxCopyJobDescription& job)
        {
            if (job.src.internalIndex <= 0 || job.dst.internalIndex <= 0 || job.src.internalIndex >= kMaxResources || job.dst.internalIndex >= kMaxResources)
                return;
            const Resource& s = c->Resources[job.src.internalIndex];
            const Resource& d = c->Resources[job.dst.internalIndex];
            if (!s.Texture || !d.Texture)
                return;
            const uint32_t mips = std::min(std::max(s.Desc.mipCount, 1u), std::max(d.Desc.mipCount, 1u));
            for (uint32_t m = 0; m < mips; ++m)
            {
                const GLsizei w = (GLsizei)std::max(std::max(s.Desc.width, 1u) >> m, 1u);
                const GLsizei h = (GLsizei)std::max((s.Desc.type == FFX_RESOURCE_TYPE_TEXTURE1D ? 1u : std::max(s.Desc.height, 1u)) >> m, 1u);
                glCopyImageSubData(s.Texture, GL_TEXTURE_2D, (GLint)m, 0, 0, 0, d.Texture, GL_TEXTURE_2D, (GLint)m, 0, 0, 0, w, h, 1);
            }
        }

        void ExecuteCompute(Context* c, const FfxComputeJobDescription& job, GLint& maxTex, GLint& maxImg)
        {
            const Pipeline* p = static_cast<const Pipeline*>(job.pipeline.pipeline);
            if (!p || !p->Program)
                return;
            glUseProgram(p->Program);
            for (uint32_t s = 0; s < job.pipeline.srvCount && s < p->Srvs.size(); ++s)
            {
                const int idx = job.srvs[s].internalIndex;
                const GLuint tex = (idx > 0 && idx < kMaxResources) ? c->Resources[idx].Texture : 0;
                for (const SrvUnit& u : p->Srvs[s])
                {
                    glBindTextureUnit((GLuint)u.Unit, tex);
                    glBindSampler((GLuint)u.Unit, u.Linear ? c->SamplerLinear : c->SamplerPoint);
                }
            }
            for (uint32_t u = 0; u < job.pipeline.uavCount && u < p->Uavs.size(); ++u)
            {
                const int idx = job.uavs[u].internalIndex;
                if (idx <= 0 || idx >= kMaxResources || !c->Resources[idx].Texture)
                    continue;
                const Resource& r = c->Resources[idx];
                if (std::wcscmp(job.pipeline.uavResourceBindings[u].name, L"rw_internal_upscaled_color") == 0)
                    c->Upscaled = idx;
                glBindImageTexture(p->Uavs[u], r.Texture, (GLint)job.uavMip[u], GL_FALSE, 0, GL_READ_WRITE, r.InternalFormat);
            }
            for (uint32_t k = 0; k < job.pipeline.constCount && k < p->Cbs.size() && k < FFX_MAX_NUM_CONST_BUFFERS; ++k)
            {
                const uint32_t bytes = std::min<uint32_t>(job.cbs[k].uint32Size, FFX_MAX_CONST_SIZE) * sizeof(uint32_t);
                if (bytes)
                    glNamedBufferSubData(c->Ubos[k], 0, bytes, job.cbs[k].data);
                glBindBufferBase(GL_UNIFORM_BUFFER, p->Cbs[k], c->Ubos[k]);
            }
            if (p->CqMaskUnit >= 0)
            {
                glBindTextureUnit((GLuint)p->CqMaskUnit, s_CqFreeze ? s_CqFreezeMask : 0);
                glBindSampler((GLuint)p->CqMaskUnit, c->SamplerPoint);
            }
            if (p->CqSkyUnit >= 0)
            {
                glBindTextureUnit((GLuint)p->CqSkyUnit, s_CqSkyDepth);
                glBindSampler((GLuint)p->CqSkyUnit, c->SamplerPoint);
            }
            if (p->CqFogUnit >= 0)
            {
                glBindTextureUnit((GLuint)p->CqFogUnit, s_CqFogDelta);
                glBindSampler((GLuint)p->CqFogUnit, c->SamplerPoint);
            }
            const GLuint exactTex[3] = { s_CqExactRange, s_CqExactShare, s_CqExactWide };
            for (int e = 0; e < 3; ++e)
                if (p->CqExactUnit[e] >= 0)
                {
                    glBindTextureUnit((GLuint)p->CqExactUnit[e], s_CqExactRange ? exactTex[e] : 0);
                    glBindSampler((GLuint)p->CqExactUnit[e], c->SamplerPoint);
                }
            if (p->HasCq)
            {
                if (!c->CqUbo)
                {
                    glCreateBuffers(1, &c->CqUbo);
                    glNamedBufferData(c->CqUbo, 176, nullptr, GL_DYNAMIC_DRAW);
                }
                // std140 cbCq: 4 ints, two mat4 (369), vec4 (369), vec4 (Liste 3 item 8: RCAS inside surfaces)
                struct { int32_t Flags[4]; float InvViewProj[16]; float PrevViewProj[16]; float ProjScale[4]; float Rcas[4]; } data = {};
                data.Flags[0] = (s_CqFreeze ? 1 : 0) | (s_CqParticleFreeze ? 2 : 0);
                data.Flags[1] = (s_CqCameraMoving && s_CqSkyDepth) ? 1 : 0;
                data.Flags[2] = s_CqFogDelta ? 1 : 0;
                data.Flags[3] = (s_CqMagnify && s_CqSkyDepth) ? 1 : 0;
                std::copy(s_CqInvViewProj, s_CqInvViewProj + 16, data.InvViewProj);
                std::copy(s_CqPrevViewProj, s_CqPrevViewProj + 16, data.PrevViewProj);
                data.ProjScale[0] = s_CqProjScale;
                data.ProjScale[1] = (s_CqExactRange && s_CqSkyDepth) ? 1.0f : 0.0f;   // 399
                data.ProjScale[2] = s_CqProjZ[0];
                data.ProjScale[3] = s_CqProjZ[1];
                // RCAS's lobe scale for the pixels inside surfaces: the SDK maps a sharpness s to exp2(-(2 - 2 s)) (ffx_fsr2.cpp, FsrRcasCon); the
                // edge test needs the scene depth (r_cq_sky_depth) and the projection's z elements
                data.Rcas[0] = (s_CqRcasInterior > 0.0f && s_CqSkyDepth && s_CqProjZ[1] != 0.0f) ? std::exp2(-(2.0f - 2.0f * std::min(s_CqRcasInterior, 1.0f))) : 0.0f;
                static_assert(sizeof(data) == 176, "cbCq layout");
                glNamedBufferSubData(c->CqUbo, 0, sizeof(data), &data);
                glBindBufferBase(GL_UNIFORM_BUFFER, kCqUniformBinding, c->CqUbo);
            }
            glDispatchCompute(std::max(job.dimensions[0], 1u), std::max(job.dimensions[1], 1u), std::max(job.dimensions[2], 1u));
            glMemoryBarrier(GL_ALL_BARRIER_BITS);
            maxTex = std::max(maxTex, p->MaxTextureUnit);
            maxImg = std::max(maxImg, p->MaxImageUnit);
        }

        FfxErrorCode ExecuteGpuJobsGL(FfxFsr2Interface* backendInterface, FfxCommandList)
        {
            Context* c = Ctx(backendInterface);
            GLint maxTex = -1, maxImg = -1;
            for (const FfxGpuJobDescription& job : c->Jobs)
            {
                switch (job.jobType)
                {
                    case FFX_GPU_JOB_CLEAR_FLOAT: ExecuteClear(c, job.clearJobDescriptor); break;
                    case FFX_GPU_JOB_COPY:        ExecuteCopy(c, job.copyJobDescriptor); break;
                    case FFX_GPU_JOB_COMPUTE:     ExecuteCompute(c, job.computeJobDescriptor, maxTex, maxImg); break;
                    default: break;
                }
                glMemoryBarrier(GL_ALL_BARRIER_BITS);
            }
            c->Jobs.clear();
            // The sampler objects and images are released: the engine's next draws use the texture parameters
            for (GLint u = 0; u <= maxTex; ++u)
            {
                glBindSampler((GLuint)u, 0);
                glBindTextureUnit((GLuint)u, 0);
            }
            for (GLint u = 0; u <= maxImg; ++u)
                glBindImageTexture((GLuint)u, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA8);
            for (GLuint k = 0; k < FFX_MAX_NUM_CONST_BUFFERS; ++k)
                glBindBufferBase(GL_UNIFORM_BUFFER, kUniformBufferBase + k, 0);
            glBindBufferBase(GL_UNIFORM_BUFFER, kCqUniformBinding, 0);
            glUseProgram(0);
            return FFX_OK;
        }
    }

    size_t GetScratchMemorySize()
    {
        return sizeof(Context*) + 16;
    }

    FfxErrorCode GetInterface(FfxFsr2Interface* out, void* scratchBuffer, size_t scratchBufferSize, const std::string& shaderDirectory)
    {
        if (!out || !scratchBuffer || scratchBufferSize < GetScratchMemorySize())
            return FFX_ERROR_INVALID_ARGUMENT;
        auto* context = new Context();
        context->ShaderDir = shaderDirectory;
        *reinterpret_cast<Context**>(scratchBuffer) = context;
        out->fpGetDeviceCapabilities = GetDeviceCapabilitiesGL;
        out->fpCreateBackendContext = CreateBackendContextGL;
        out->fpDestroyBackendContext = [](FfxFsr2Interface* backendInterface) -> FfxErrorCode {
            const FfxErrorCode r = DestroyBackendContextGL(backendInterface);
            delete Ctx(backendInterface);
            *reinterpret_cast<Context**>(backendInterface->scratchBuffer) = nullptr;
            return r;
        };
        out->fpCreateResource = CreateResourceGL;
        out->fpRegisterResource = RegisterResourceGL;
        out->fpUnregisterResources = UnregisterResourcesGL;
        out->fpGetResourceDescription = GetResourceDescriptionGL;
        out->fpDestroyResource = DestroyResourceGL;
        out->fpCreatePipeline = CreatePipelineGL;
        out->fpDestroyPipeline = DestroyPipelineGL;
        out->fpScheduleGpuJob = ScheduleGpuJobGL;
        out->fpExecuteGpuJobs = ExecuteGpuJobsGL;
        out->scratchBuffer = scratchBuffer;
        out->scratchBufferSize = scratchBufferSize;
        return FFX_OK;
    }

    FfxResource GetTextureResource(uint32_t texture, uint32_t width, uint32_t height, uint32_t glInternalFormat, const wchar_t* name, bool isDepth)
    {
        FfxResource r{};
        r.resource = (void*)(uintptr_t)texture;
        r.state = FFX_RESOURCE_STATE_COMPUTE_READ;
        r.isDepth = isDepth;
        r.descriptorData = glInternalFormat;
        r.description.type = FFX_RESOURCE_TYPE_TEXTURE2D;
        r.description.format = FromGLFormat((GLenum)glInternalFormat);
        r.description.width = width;
        r.description.height = height;
        r.description.depth = 1;
        r.description.mipCount = 1;
        r.description.flags = FFX_RESOURCE_FLAGS_NONE;
        if (name)
        {
            const size_t n = std::min<size_t>(std::wcslen(name), 63);
            std::wmemcpy(r.name, name, n);
            r.name[n] = 0;
        }
        return r;
    }

    void SetLightingFreeze(bool freeze, uint32_t mask, bool particles)
    {
        s_CqFreeze = freeze;
        s_CqParticleFreeze = particles;
        s_CqFreezeMask = (freeze || particles) ? (GLuint)mask : 0;
    }

    void SetSkyDepth(uint32_t depth, bool cameraMoving)
    {
        s_CqSkyDepth = (GLuint)depth;
        s_CqCameraMoving = cameraMoving;
    }

    void SetRcasInterior(float sharpness)
    {
        s_CqRcasInterior = sharpness;
    }

    uint32_t GetHistoryTexture(const void* scratchBuffer)
    {
        const Context* c = scratchBuffer ? *reinterpret_cast<Context* const*>(scratchBuffer) : nullptr;
        return c && c->Upscaled > 0 ? c->Resources[c->Upscaled].Texture : 0;
    }

    void SetFogDelta(uint32_t texture)
    {
        s_CqFogDelta = (GLuint)texture;
    }

    void SetExactEdge(uint32_t range, uint32_t share, uint32_t wide, float projZx, float projZy)
    {
        s_CqExactRange = (range && share && wide) ? (GLuint)range : 0;
        s_CqExactShare = (GLuint)share;
        s_CqExactWide = (GLuint)wide;
        s_CqProjZ[0] = projZx;
        s_CqProjZ[1] = projZy;
    }

    void SetMagnify(const float* invViewProj, const float* prevViewProj, float projScale)
    {
        s_CqMagnify = invViewProj && prevViewProj;
        if (s_CqMagnify)
        {
            std::copy(invViewProj, invViewProj + 16, s_CqInvViewProj);
            std::copy(prevViewProj, prevViewProj + 16, s_CqPrevViewProj);
        }
        s_CqProjScale = projScale;
    }
}
