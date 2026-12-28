#ifdef CQ_METAL_ENABLED

// The reflection is shared (GLEmu/GLReflect.cpp); here SPIR-V -> MSL (SPIRV-Cross) -> MTLLibrary (compiled at run time).
// Indices: constant buffer register b -> [[buffer(16 + b)]], texture / sampler register -> [[texture(r)]] / [[sampler(r)]].

#include "MtlGL.h"
#include "Core/Logging/Log.h"
#include "Renderer/GraphicsAPIs/GLEmu/GLSourceScan.h"

#include <spirv_msl.hpp>

#include <cstdlib>
#include <fstream>

namespace Conqueror::MtlGL
{
    using MTL::Core;

    namespace
    {
        // Metal compiles with "fast math" unless told otherwise: the compiler may assume that no number is NaN or infinite, and isnan() answers no. The
        // question is asked of the bits instead (as for Direct3D, DxShaderTranslate.cpp); everything else keeps the fast code
        std::string AskTheBits(const std::string& msl)
        {
            const bool nan = GLEmu::Scan::HasCall(msl, "isnan"), inf = GLEmu::Scan::HasCall(msl, "isinf");
            static const std::string s_Using = "using namespace metal;\n";
            const size_t at = msl.find(s_Using);
            if ((!nan && !inf) || at == std::string::npos)
                return msl;
            std::string helpers;
            for (const char* size : { "", "2", "3", "4" })
            {
                const std::string n = size;
                helpers += "static inline __attribute__((always_inline)) bool" + n + " cq_isnan(float" + n + " x) { return (as_type<uint" + n + ">(x) & 0x7FFFFFFFu) > 0x7F800000u; }\n";
                helpers += "static inline __attribute__((always_inline)) bool" + n + " cq_isinf(float" + n + " x) { return (as_type<uint" + n + ">(x) & 0x7FFFFFFFu) == 0x7F800000u; }\n";
            }
            std::string out = msl.substr(at + s_Using.size());
            out = GLEmu::Scan::ReplaceCall(out, "isnan", "cq_isnan(");
            out = GLEmu::Scan::ReplaceCall(out, "isinf", "cq_isinf(");
            return msl.substr(0, at + s_Using.size()) + helpers + out;
        }

        // The parameter name cannot be 'id': it shadowed Objective-C's id type (id<MTLLibrary> did not compile). stage: 0
        // vertex, 1 fragment, 2 compute. The Metal indices for storage images and blocks come from rp (assigned by
        // LinkProgram)
        id<MTLFunction> CompileStage(std::vector<uint32_t> words, int stage, uint64_t programId, const GLEmu::ReflectedProgram& rp, std::string& log,
                                     bool* needsBufferSizes = nullptr, bool writeDepth = true, bool* writesDepth = nullptr)
        {
            const bool vertex = stage == 0;
            std::string msl;
            std::string entry = "main0";
            try
            {
                spirv_cross::CompilerMSL comp(std::move(words));
                // A program declaring u_TLAS but not using it (the Path Tracer's reprojection / denoising passes): the unused
                // acceleration structure is not written into the MSL (no such type before MSL 2.3, and its index would clash with
                // the storage blocks)
                if (rp.AccelStructRegister < 0 && !comp.get_shader_resources().acceleration_structures.empty())
                    comp.set_enabled_interface_variables(comp.get_active_interface_variables());
                spirv_cross::CompilerMSL::Options mo;
#if defined(CQ_PLATFORM_IOS)
                mo.platform = spirv_cross::CompilerMSL::Options::iOS;
#else
                mo.platform = spirv_cross::CompilerMSL::Options::macOS;
#endif
                mo.set_msl_version(2, 1);
                // 316: ray queries (intersection_query, user instance ID) need MSL 2.4
                if (stage == 2 && rp.AccelStructRegister >= 0)
                    mo.set_msl_version(2, 4);
                // Compute (307): image atomics (FSR 2's r32ui counters) directly in Metal 3.1. Metal 3.1 for texture
                // atomics in compute (the draw shaders stay on the tested 2.1 output)
                if (stage == 2 && Core::Get().SupportsTextureAtomics())
                    mo.set_msl_version(3, 1);
                mo.enable_decoration_binding = true;   // SPIR-V Binding = the Metal index
                mo.enable_frag_depth_builtin = writeDepth;
                mo.buffer_size_buffer_index = MTL::kBufferSizeIndex;   // it would fall into the default range of 25 constant buffers (16..27)
                comp.set_msl_options(mo);
                spirv_cross::CompilerGLSL::Options go = comp.get_common_options();
                go.vertex.flip_vert_y = true;          // The GL row order is kept (images are kept in the GL orientation)
                // z: [-w,w] -> [0,w]; a program with CQ_ClipBlock writes it so itself (Renderer/SceneDepth.h)
                go.vertex.fixup_clipspace = true;
                for (const auto& block : comp.get_shader_resources().uniform_buffers)
                    if (block.name.find("CQ_ClipBlock") != std::string::npos)
                        go.vertex.fixup_clipspace = false;
                comp.set_common_options(go);
                // The constant buffers after the vertex attribute buffers (0..15)
                spirv_cross::ShaderResources res = comp.get_shader_resources();
                for (const auto& ub : res.uniform_buffers)
                {
                    const uint32_t b = comp.get_decoration(ub.id, spv::DecorationBinding);
                    comp.set_decoration(ub.id, spv::DecorationBinding, MTL::kConstantBufferBase + b);
                }
                // Storage images -> texture index, storage blocks -> buffer index (by name match; the same as GLReflect's names)
                for (const auto& si : res.storage_images)
                    for (const auto& ib : rp.Images)
                        if (ib.Name == si.name)
                            comp.set_decoration(si.id, spv::DecorationBinding, ib.Binding);
                for (const auto& sb : res.storage_buffers)
                {
                    std::string blockName = comp.get_name(sb.base_type_id);
                    if (blockName.empty())
                        blockName = sb.name;
                    for (const auto& blk : rp.StorageBlocks)
                        if (blk.Name == blockName)
                            comp.set_decoration(sb.id, spv::DecorationBinding, blk.Binding);
                }
                // 316: acceleration structure -> buffer index (LinkProgram assigns it after the storage
                // blocks)
                for (const auto& as : res.acceleration_structures)
                    if (rp.AccelStructRegister >= 0)
                        comp.set_decoration(as.id, spv::DecorationBinding, (uint32_t)rp.AccelStructRegister);
                msl = AskTheBits(comp.compile());
                if (needsBufferSizes)
                    *needsBufferSizes = comp.needs_buffer_size_buffer();
                for (const auto& ep : comp.get_entry_points_and_stages())
                    entry = comp.get_cleansed_entry_point_name(ep.name, ep.execution_model);
            }
            catch (const std::exception& e)
            {
                log = std::string("SPIRV-Cross MSL: ") + e.what();
                return nil;
            }
            if (writesDepth)
                *writesDepth = msl.find("[[depth(") != std::string::npos;
            static const char* s_Dump = std::getenv("CQ_MTLGL_DUMP");
            if (s_Dump && *s_Dump)
                std::ofstream(std::string(s_Dump) + "/prog" + std::to_string(programId) + (vertex ? ".vs.metal" : stage == 2 ? ".cs.metal" : ".fs.metal")) << msl;
            NSError* err = nil;
            MTLCompileOptions* opts = [MTLCompileOptions new];
            // CQ_METAL_EXACT_MATH=1 (diagnostics): the compiler keeps the order of the sums instead of its "fast math", which rounds one and the
            // same formula differently in two programs
            static const bool s_ExactMath = [] { const char* e = std::getenv("CQ_METAL_EXACT_MATH"); return e && *e == '1'; }();
            if (s_ExactMath)
            {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                opts.fastMathEnabled = NO;   // macOS 15's mathMode needs a newer SDK; this sets it to safe there
#pragma clang diagnostic pop
            }
            if (stage == 2 && rp.AccelStructRegister >= 0)
                if (@available(macOS 12.0, iOS 15.0, tvOS 15.0, *))
                    opts.languageVersion = MTLLanguageVersion2_4;
            if (stage == 2 && Core::Get().SupportsTextureAtomics())
                if (@available(macOS 14.0, iOS 17.0, tvOS 17.0, *))
                    opts.languageVersion = MTLLanguageVersion3_1;
            // On a GPU without texture atomics SPIRV-Cross emulates image atomics with a buffer behind the texture (an extra 'device
            // atomic_uint*' argument at the texture's index): since the engine's textures are not built on buffers the atomics do not reach the
            // texture, the result would be silently wrong (and it clashed with the indices of the storage blocks). The program is not linked;
            // CMAA 2 / FSR 2 cannot be used on this GPU
            if (msl.find("_atomic [[buffer(") != std::string::npos)
            {
                log = "[compute] image atomics need Metal texture atomics (Metal 3.1, Apple A14 / M1 or newer); not available on this GPU";
                return nil;
            }
            id<MTLLibrary> lib = [Core::Get().Device() newLibraryWithSource:[NSString stringWithUTF8String:msl.c_str()] options:opts error:&err];
            if (!lib)
            {
                log = std::string(vertex ? "[vertex] " : stage == 2 ? "[compute] " : "[fragment] ") + (err ? [[err localizedDescription] UTF8String] : "MSL compile failed");
                return nil;
            }
            id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:entry.c_str()]];
            if (!fn)
                log = "MSL entry point '" + entry + "' not found";
            return fn;
        }
    }

    void DestroyProgram(Program& p)
    {
        p.VS = nil;
        p.PS = nil;
        p.PSWithoutDepth = nil;
        p.ComputePipeline = nil;
        p.NeedsBufferSizes = false;
        p.GlobalsBuffer = nil;
        p.GlobalsFrame = 0;
    }

    bool LinkProgram(Program& p)
    {
        auto& c = Ctx();
        DestroyProgram(p);
        p.Linked = false;
        p.Log.clear();

        std::vector<GLEmu::ShaderSource> shaders;
        for (uint32_t name : p.Shaders)
            if (auto it = c.ShaderObjects.find(name); it != c.ShaderObjects.end())
                shaders.push_back({ it->second->Type, &it->second->Source });
        GLEmu::ResourceLimits limits;
        limits.ConstantBuffers = MTL::kMaxConstantBuffers;
        limits.Resources = MTL::kMaxTextures;
        limits.Samplers = MTL::kMaxSamplers;
        limits.ApiName = "Metal";
        limits.UnorderedAccess = 16;
        GLEmu::ReflectedProgram rp;
        if (!GLEmu::ReflectProgram(shaders, limits, rp, p.Log))
            return false;
        // Metal indices (307): storage images [[texture(n)]] after the sampled textures; storage blocks [[buffer(0..)]] in compute, after the
        // vertex buffer slots in drawing (the constant buffers start at 16)
        {
            uint32_t tex = rp.TextureRegisters;
            for (auto& ib : rp.Images)
                ib.Binding = tex++;
            uint32_t buf = rp.Compute ? 0u : (uint32_t)rp.Inputs.size();
            for (auto& blk : rp.StorageBlocks)
                blk.Binding = buf++;
            // 316: the acceleration structure at the buffer index after the storage blocks (GLReflect's t# register is not used in
            // Metal)
            if (rp.AccelStructRegister >= 0)
                rp.AccelStructRegister = (int)buf++;
            if (tex > MTL::kMaxTextures || buf > MTL::kConstantBufferBase)
            {
                p.Log = "Metal: too many storage images / buffers (" + std::to_string(rp.Images.size()) + " / " + std::to_string(rp.StorageBlocks.size()) + ")";
                return false;
            }
        }
        const uint64_t programId = c.NextProgramId;
        if (rp.Compute)
        {
            id<MTLFunction> cs = CompileStage(std::move(rp.ComputeSpirv), 2, programId, rp, p.Log, &p.NeedsBufferSizes);
            if (!cs)
                return false;
            NSError* err = nil;
            p.ComputePipeline = [Core::Get().Device() newComputePipelineStateWithFunction:cs error:&err];
            if (!p.ComputePipeline)
            {
                p.Log = std::string("[compute] ") + (err ? [[err localizedDescription] UTF8String] : "compute pipeline creation failed");
                return false;
            }
        }
        else
        {
            bool vsSizes = false, psSizes = false, depth = false;
            std::vector<uint32_t> fragment = rp.FragmentSpirv;
            p.VS = CompileStage(std::move(rp.VertexSpirv), 0, programId, rp, p.Log, &vsSizes);
            if (!p.VS)
                return false;
            p.PS = CompileStage(std::move(rp.FragmentSpirv), 1, programId, rp, p.Log, &psSizes, true, &depth);
            p.NeedsBufferSizes = vsSizes || psSizes;
            if (!p.PS)
                return false;
            // OpenGL drops gl_FragDepth when the target has no depth image; Metal refuses the whole pipeline (the Viewport had no grid on a Mac)
            if (depth && !(p.PSWithoutDepth = CompileStage(std::move(fragment), 1, programId, rp, p.Log, nullptr, false)))
                return false;
        }
        p.IsCompute = rp.Compute;
        for (int k = 0; k < 3; ++k)
            p.LocalSize[k] = rp.LocalSize[k];
        p.Images = rp.Images;
        p.StorageBlocks = rp.StorageBlocks;
        p.AccelStructBuffer = rp.AccelStructRegister;

        p.Uniforms = std::move(rp.Uniforms);
        p.UniformByName = std::move(rp.UniformByName);
        p.Samplers = std::move(rp.Samplers);
        p.Blocks = std::move(rp.Blocks);
        p.Inputs = std::move(rp.Inputs);
        p.ColorOutputs = rp.ColorOutputs;
        p.ColorOutputMask = rp.ColorOutputMask;
        p.GlobalsRegister = rp.GlobalsRegister;
        p.GlobalsSize = rp.GlobalsSize;
        p.Globals = std::move(rp.Globals);
        p.GlobalsDirty = true;
        p.Id = c.NextProgramId++;
        p.Linked = true;
        if (!p.Label.empty())
            ProgramLabelGL(p);   // on relinking the new objects get the name too
        return true;
    }

    // 323: Metal label (visible in an Xcode GPU capture); the draw pipeline's name is given when it is created
    // (MtlGLDraw)
    void ProgramLabelGL(Program& p)
    {
        NSString* name = p.Label.empty() ? nil : [NSString stringWithUTF8String:p.Label.c_str()];
        if (p.VS)
            p.VS.label = name;
        if (p.PS)
            p.PS.label = name;
        if (p.PSWithoutDepth)
            p.PSWithoutDepth.label = name;
    }

    UniformSlot* FindUniform(Program& p, GLint location)
    {
        if (location < 0 || location >= (GLint)p.Uniforms.size())
            return nullptr;
        return &p.Uniforms[(size_t)location];
    }
}

#endif
