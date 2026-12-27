#if defined(CQ_D3D11_ENABLED) || defined(CQ_D3D12_ENABLED)

// The reflection is shared (GLEmu/GLReflect.cpp); here SPIR-V -> HLSL (SPIRV-Cross, SM 5.0, y flip + depth [0,1])
// -> DXBC (d3dcompiler_47). D3D11 and D3D12 use the same DXBC.

#include "DxShared.h"
#include "Core/Logging/Log.h"
#include "Renderer/GraphicsAPIs/GLEmu/GLSourceScan.h"

#include <d3dcompiler.h>
#include <dxcapi.h>
#include <spirv_hlsl.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <thread>
#include <unordered_set>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Conqueror::DXCommon
{
    namespace
    {
        // Some HLSL compilers (Wine/vkd3d) do not know the isnan/isinf intrinsics: an exact equivalent with the bit
        // pattern
        std::string PortableHLSL(const std::string& hlsl)
        {
            // (text scanning, not std::regex: a pass over the whole HLSL took long on MSVC; see GLEmu/GLSourceScan.h)
            const bool nan = GLEmu::Scan::HasCall(hlsl, "isnan"), inf = GLEmu::Scan::HasCall(hlsl, "isinf");
            if (!nan && !inf)
                return hlsl;
            std::string helpers;
            const char* types[][2] = { { "float", "bool" }, { "float2", "bool2" }, { "float3", "bool3" }, { "float4", "bool4" } };
            for (const auto& t : types)
            {
                if (nan)
                    helpers += std::string(t[1]) + " cq_isnan(" + t[0] + " x) { return (asuint(x) & 0x7FFFFFFFu) > 0x7F800000u; }\n";
                if (inf)
                    helpers += std::string(t[1]) + " cq_isinf(" + t[0] + " x) { return (asuint(x) & 0x7FFFFFFFu) == 0x7F800000u; }\n";
            }
            std::string out = GLEmu::Scan::ReplaceCall(hlsl, "isnan", "cq_isnan(");
            out = GLEmu::Scan::ReplaceCall(out, "isinf", "cq_isinf(");
            return helpers + out;
        }

    }

    namespace
    {
        // 316: the DXIL compiler (DirectXShaderCompiler, dxcompiler.dll + dxil.dll for signing) is opened at run time: inline ray
        // queries (RayQuery, DXR 1.1) need Shader Model 6.5, d3dcompiler_47 (FXC) compiles at most 5.1
        DxcCreateInstanceProc DxcCreate()
        {
            static const DxcCreateInstanceProc s_Create = []() -> DxcCreateInstanceProc {
                HMODULE m = LoadLibraryA("dxcompiler.dll");
                return m ? reinterpret_cast<DxcCreateInstanceProc>(reinterpret_cast<void*>(GetProcAddress(m, "DxcCreateInstance"))) : nullptr;
            }();
            return s_Create;
        }
    }

    // dxil.dll is needed too: DXC signs the DXIL it compiled with it (D3D12 does not create a pipeline from
    // unsigned DXIL)
    bool HasDXC()
    {
        static const bool s_Dxil = LoadLibraryA("dxil.dll") != nullptr;
        return s_Dxil && DxcCreate() != nullptr;
    }

    bool CompileDXC(const std::string& source, const wchar_t* target, std::vector<uint8_t>& out, std::string& errors)
    {
        const DxcCreateInstanceProc create = DxcCreate();
        if (!create)
        {
            errors = "dxcompiler.dll is not available";
            return false;
        }
        IDxcCompiler3* compiler = nullptr;
        if (FAILED(create(CLSID_DxcCompiler, __uuidof(IDxcCompiler3), reinterpret_cast<void**>(&compiler))) || !compiler)
        {
            errors = "DxcCreateInstance(CLSID_DxcCompiler) failed";
            return false;
        }
        DxcBuffer buffer{ source.data(), source.size(), DXC_CP_UTF8 };
        const wchar_t* args[] = { L"-E", L"main", L"-T", target, L"-O3", L"-HV", L"2021" };
        IDxcResult* result = nullptr;
        const HRESULT hr = compiler->Compile(&buffer, args, (UINT32)(sizeof(args) / sizeof(args[0])), nullptr, __uuidof(IDxcResult), reinterpret_cast<void**>(&result));
        compiler->Release();
        if (FAILED(hr) || !result)
        {
            errors = "DXC compile call failed";
            return false;
        }
        HRESULT status = E_FAIL;
        result->GetStatus(&status);
        IDxcBlobUtf8* err = nullptr;
        if (SUCCEEDED(result->GetOutput(DXC_OUT_ERRORS, __uuidof(IDxcBlobUtf8), reinterpret_cast<void**>(&err), nullptr)) && err)
        {
            if (err->GetStringLength())
                errors.assign(err->GetStringPointer(), err->GetStringLength());
            err->Release();
        }
        IDxcBlob* object = nullptr;
        if (SUCCEEDED(status))
            result->GetOutput(DXC_OUT_OBJECT, __uuidof(IDxcBlob), reinterpret_cast<void**>(&object), nullptr);
        result->Release();
        if (FAILED(status) || !object || object->GetBufferSize() == 0)
        {
            if (object)
                object->Release();
            if (errors.empty())
                errors = "DXC produced no shader object";
            return false;
        }
        out.assign((const uint8_t*)object->GetBufferPointer(), (const uint8_t*)object->GetBufferPointer() + object->GetBufferSize());
        object->Release();
        return true;
    }

    // The compiled shader cache (DXBC). FXC compiles every program on the user's machine at the first start: on a slow laptop (Intel HD 620) the editor
    // and the Launcher sat for more than a minute in a white window (0.59.0). A compiled program is stored by the hash of its HLSL text and read back
    // instead of being compiled again. Folders, searched in this order: CQ_DXBC_CACHE_DIR (the release build fills it), <executable folder>/ShaderCache/dxbc
    // (shipped in the package, so the very first start is fast too), %LOCALAPPDATA%/ConquerorEngine/ShaderCache/dxbc (the user's own, written on a miss).
    namespace
    {
        namespace fs = std::filesystem;

        uint64_t Fnv1a(const std::string& text, uint64_t hash)
        {
            for (unsigned char c : text)
            {
                hash ^= c;
                hash *= 1099511628211ull;
            }
            return hash;
        }

        std::string DxbcCacheKey(const std::string& source, const char* entry, const char* target, bool strict)
        {
            const std::string salt = std::string(strict ? "dxbc1|d3dcompiler_47|opt2|strict|" : "dxbc1|d3dcompiler_47|opt2|") + entry + "|" + target + "|";
            const std::string text = salt + source;
            char hex[40];
            std::snprintf(hex, sizeof(hex), "%016llx%016llx", (unsigned long long)Fnv1a(text, 14695981039346656037ull), (unsigned long long)Fnv1a(text, 0x9E3779B97F4A7C15ull));
            return hex;
        }

        fs::path UserDxbcDir()
        {
#ifdef _WIN32
            if (const char* local = std::getenv("LOCALAPPDATA"))
                return fs::path(local) / "ConquerorEngine" / "ShaderCache" / "dxbc";
#endif
            if (const char* home = std::getenv("HOME"))
                return fs::path(home) / ".cache" / "ConquerorEngine" / "ShaderCache" / "dxbc";
            return {};
        }

        fs::path ExecutableDxbcDir()
        {
#ifdef _WIN32
            wchar_t buffer[MAX_PATH * 2] = {};
            if (GetModuleFileNameW(nullptr, buffer, (DWORD)(sizeof(buffer) / sizeof(buffer[0]))) > 0)
                return fs::path(buffer).parent_path() / "ShaderCache" / "dxbc";
#endif
            return {};
        }

        std::vector<fs::path> DxbcReadDirs()
        {
            std::vector<fs::path> dirs;
            if (const char* env = std::getenv("CQ_DXBC_CACHE_DIR"); env && *env)
                dirs.emplace_back(env);
            if (auto exe = ExecutableDxbcDir(); !exe.empty())
                dirs.push_back(exe);
            if (auto user = UserDxbcDir(); !user.empty())
                dirs.push_back(user);
            return dirs;
        }

        fs::path DxbcWriteDir()
        {
            if (const char* env = std::getenv("CQ_DXBC_CACHE_DIR"); env && *env)
                return fs::path(env);
            return UserDxbcDir();
        }

        std::atomic<int> s_CacheHits{ 0 }, s_CacheMisses{ 0 };
        std::atomic<long long> s_CompileMs{ 0 };
    }

    bool CompileHLSLUncached(const std::string& source, const char* name, const char* entry, const char* target, std::vector<uint8_t>& out, std::string& errors, bool strict);

    bool CompileHLSL(const std::string& source, const char* name, const char* entry, const char* target, std::vector<uint8_t>& out, std::string& errors, bool strict)
    {
        std::error_code ec;
        const std::string key = DxbcCacheKey(source, entry, target, strict);
        for (const auto& dir : DxbcReadDirs())
        {
            std::ifstream in(dir / (key + ".dxbc"), std::ios::binary);
            if (!in)
                continue;
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            if (!out.empty())
            {
                ++s_CacheHits;
                return true;
            }
        }
        const auto begin = std::chrono::steady_clock::now();
        if (!CompileHLSLUncached(source, name, entry, target, out, errors, strict))
            return false;
        const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
#if defined(_WIN32)
        // A first start without a shipped shader cache compiles for a long time on the thread that owns the window; Windows turns the window
        // white with "Not responding" after 5 s without a message check. Looking at the queue (sent messages only, nothing removed or
        // dispatched, so no window callback runs in the middle of a draw) keeps the window alive.
        {
            MSG pump;
            PeekMessageW(&pump, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
        }
#endif
        s_CompileMs += ms;
        const int misses = ++s_CacheMisses;
        // Every shader that was not in the cache is named: a first start that compiles anything is slow on a real laptop (0.59.0: 77 s), and
        // the release checks (Tools/Release/check_launcher_opens_editor.sh) require none of these lines on the first start
        CQ_CORE_INFO("[DxGL] {0} was not in the shader cache ({1} ms to compile)", name, ms);
        if (misses % 10 == 0)
            CQ_CORE_INFO("[DxGL] shader cache: {0} hits, {1} compiled ({2} ms in the HLSL compiler)", s_CacheHits.load(), misses, s_CompileMs.load());
        if (const fs::path dir = DxbcWriteDir(); !dir.empty())
        {
            fs::create_directories(dir, ec);
            const fs::path tmp = dir / (key + ".tmp" + std::to_string(::std::hash<std::thread::id>{}(std::this_thread::get_id()) % 100000));
            {
                std::ofstream file(tmp, std::ios::binary | std::ios::trunc);
                file.write((const char*)out.data(), (std::streamsize)out.size());
            }
            fs::rename(tmp, dir / (key + ".dxbc"), ec);
            if (ec)
                fs::remove(tmp, ec);
        }
        return true;
    }

    // Every OpSelectionMerge / OpLoopMerge without a control hint gets DontFlatten / DontUnroll (SPIRV-Cross writes [branch] / [loop]). Not a branch on
    // a constant (a uniform that is a constant in this variant of the program): FXC drops the "if (true)" first, and its [branch] landed on the next
    // statement ("X3554: attribute invalid for this statement", "X3524: duplicate attribute branch": the program did not compile)
    static void KeepControlFlow(std::vector<uint32_t>& words)
    {
        constexpr uint32_t kOpConstantTrue = 41, kOpConstantFalse = 42, kOpLoopMerge = 246, kOpSelectionMerge = 247, kOpBranchConditional = 250;
        constexpr uint32_t kDontFlatten = 0x2, kDontUnroll = 0x2;
        std::unordered_set<uint32_t> constants;
        for (size_t i = 5; i < words.size();)
        {
            const uint32_t op = words[i] & 0xFFFFu, count = words[i] >> 16;
            if (count == 0 || i + count > words.size())
                break;
            const size_t next = i + count;
            if ((op == kOpConstantTrue || op == kOpConstantFalse) && count >= 3)
                constants.insert(words[i + 2]);
            else if (op == kOpSelectionMerge && count >= 3)
            {
                const bool constant = next + 1 < words.size() && (words[next] & 0xFFFFu) == kOpBranchConditional && constants.contains(words[next + 1]);
                if (constant)
                    words[i + 2] = 0;
                else if (words[i + 2] == 0)
                    words[i + 2] = kDontFlatten;
            }
            else if (op == kOpLoopMerge && count >= 4 && words[i + 3] == 0)
                words[i + 3] = kDontUnroll;
            i = next;
        }
    }

    bool CompileHLSLUncached(const std::string& source, const char* name, const char* entry, const char* target, std::vector<uint8_t>& out, std::string& errors, bool strict)
    {
        ID3DBlob* blob = nullptr;
        ID3DBlob* err = nullptr;
        const UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL2 | (strict ? D3DCOMPILE_IEEE_STRICTNESS : 0u);
        const HRESULT hr = D3DCompile(source.data(), source.size(), name, nullptr, nullptr, entry, target, flags, 0, &blob, &err);
        if (err)
        {
            errors.assign((const char*)err->GetBufferPointer(), err->GetBufferSize());
            err->Release();
        }
        if (FAILED(hr) || !blob)
        {
            if (errors.empty())
                errors = "D3DCompile failed";
            if (blob)
                blob->Release();
            return false;
        }
        out.assign((const uint8_t*)blob->GetBufferPointer(), (const uint8_t*)blob->GetBufferPointer() + blob->GetBufferSize());
        blob->Release();
        return true;
    }

    bool TranslateProgram(const std::vector<ShaderSource>& shaders, uint64_t id, const ShaderLimits& limits, TranslatedProgram& p, std::string& log)
    {
        p = TranslatedProgram{};
        const auto msSince = [](std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); };
        const auto reflectStart = std::chrono::steady_clock::now();
        if (!GLEmu::ReflectProgram(shaders, limits, p, log))
            return false;
        const double reflectMs = msSince(reflectStart);
        p.ReflectMs = reflectMs;
        static const char* s_Dump = std::getenv("CQ_DXGL_DUMP");
        if (p.Compute)
        {
            // Compute (307): read-only storage images are Texture2D (t#; a UAV read is guaranteed in D3D11 only for R32 formats),
            // writable ones RWTexture2D (u#); storage blocks ByteAddressBuffer / RWByteAddressBuffer
            // 316: a program using an acceleration structure (GL_EXT_ray_query) goes to SM 6.5 with inline ray queries (DXC, DXIL)
            const bool rayQuery = p.AccelStructRegister >= 0;
            std::string hlsl;
            try
            {
                spirv_cross::CompilerHLSL hc(p.ComputeSpirv);
                // A program that includes the common ray tracing header but does not use u_TLAS (the Path Tracer's reprojection /
                // denoising passes): the unused acceleration structure is not declared (FXC does not know the
                // RaytracingAccelerationStructure type)
                if (!rayQuery && !hc.get_shader_resources().acceleration_structures.empty())
                    hc.set_enabled_interface_variables(hc.get_active_interface_variables());
                spirv_cross::CompilerHLSL::Options ho;
                ho.shader_model = rayQuery ? 65 : 50;
                ho.nonwritable_uav_texture_as_srv = true;
                hc.set_hlsl_options(ho);
                hlsl = rayQuery ? hc.compile() : PortableHLSL(hc.compile());
            }
            catch (const std::exception& e)
            {
                log = std::string("SPIRV-Cross HLSL: ") + e.what();
                return false;
            }
            if (s_Dump && *s_Dump)
                std::ofstream(std::string(s_Dump) + "/prog" + std::to_string(id) + ".cs.hlsl") << hlsl;
            std::string err;
            if (rayQuery ? !CompileDXC(hlsl, L"cs_6_5", p.CS, err) : !CompileHLSL(hlsl, "dxgl_cs", "main", "cs_5_0", p.CS, err))
            {
                log = std::string("[compute] ") + err;
                return false;
            }
            return true;
        }
        // A program that marks its branches / loops as kept (GL_EXT_control_flow_attributes: Include/TAAFragment.glsl) keeps every branch and loop
        // of its fragment stage in FXC, also the ones the GLSL front end makes (short-circuit && / ||, ?: chains, inlined helpers): [branch] /
        // [loop] in the HLSL. FXC flattened them (both sides computed and selected): the TAA programs needed 117 / 109 vector registers in the
        // driver (RADV through DXVK) instead of 105 / 97 with every branch kept; the selected side is the one computed, the result is the same
        {
            bool keepBranches = false;
            for (const auto& sh : shaders)
                if (sh.Type == GL_FRAGMENT_SHADER && sh.Source && GLEmu::Scan::FindWholeWord(*sh.Source, "GL_EXT_control_flow_attributes", 0) != std::string::npos)
                    keepBranches = true;
            if (keepBranches)
                KeepControlFlow(p.FragmentSpirv);
        }
        // FXC reorders sums and products as it finds them in the program: two programs with the same formulas (TAA with an upscaler draws the regions of a
        // frame with several of them) differed by the last digits, which the history kept (a few thousand pixels, up to 15 levels). An output named
        // FragColorExact: every operation as written
        bool exact = false;
        for (const auto& sh : shaders)
            exact = exact || (sh.Type == GL_FRAGMENT_SHADER && sh.Source && GLEmu::Scan::FindWholeWord(*sh.Source, "FragColorExact", 0) != std::string::npos);
        for (int stage = 0; stage < 2; ++stage)
        {
            const bool vs = stage == 0;
            std::string hlsl;
            try
            {
                const auto crossStart = std::chrono::steady_clock::now();
                spirv_cross::CompilerHLSL hc(vs ? p.VertexSpirv : p.FragmentSpirv);
                spirv_cross::CompilerHLSL::Options ho;
                ho.shader_model = 50;
                ho.flatten_matrix_vertex_input_semantics = true;
                ho.nonwritable_uav_texture_as_srv = true;   // a read-only storage image t# (the GLReflect register layout)
                hc.set_hlsl_options(ho);
                spirv_cross::CompilerGLSL::Options go = hc.get_common_options();
                go.vertex.flip_vert_y = true;          // The GL row order is kept (images are kept in the GL orientation)
                // z: [-w,w] -> [0,w]; a program with CQ_ClipBlock writes it so itself (Renderer/SceneDepth.h)
                go.vertex.fixup_clipspace = true;
                for (const auto& block : hc.get_shader_resources().uniform_buffers)
                    if (block.name.find("CQ_ClipBlock") != std::string::npos)
                        go.vertex.fixup_clipspace = false;
                hc.set_common_options(go);
                hlsl = PortableHLSL(hc.compile());
                p.CrossMs += msSince(crossStart);
            }
            catch (const std::exception& e)
            {
                log = std::string("SPIRV-Cross HLSL: ") + e.what();
                return false;
            }
            if (s_Dump && *s_Dump)
                std::ofstream(std::string(s_Dump) + "/prog" + std::to_string(id) + (vs ? ".vs.hlsl" : ".ps.hlsl")) << hlsl;
            std::string err;
            const auto compileStart = std::chrono::steady_clock::now();
            const bool compiled = CompileHLSL(hlsl, vs ? "dxgl_vs" : "dxgl_ps", "main", vs ? "vs_5_0" : "ps_5_0", vs ? p.VS : p.PS, err, exact);
            p.CompileMs += msSince(compileStart);
            if (!compiled)
            {
                log = std::string(vs ? "[vertex] " : "[fragment] ") + err;
                return false;
            }
        }
        return true;
    }
}

#endif
