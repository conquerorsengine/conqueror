#pragma once
#include <vector>
#include <utility>

#include "Core/Base/Base.h"

#include <array>
#include <cstdint>
#include <string>

// The device limits the GL front end (GLFrontEnd.inl) asks from the back end
namespace Conqueror::GLEmu
{
    // 323: unimplemented GL functions called in the translation layers (each name counted once; the tests
    // expect 0)
    CQ_API void NoteUnimplementedCall(const char* name);
    CQ_API int UnimplementedCallCount();
    CQ_API std::string UnimplementedCallNames();

    // Liste 4 (the Intel HD 620 laptop): the pixel shader statistics of a linked program in the Direct3D translation layers, from the HLSL
    // compiler's reflection (temporary registers, dynamic flow control instructions, instructions), by the program's label (the engine's
    // shader name). The automation "gpu expect_dx_shader" checks that the TAA programs keep their branches; -1: not recorded (other back ends)
    struct PixelShaderStats
    {
        int TempRegisters = -1;
        int DynamicFlowControl = -1;
        int Instructions = -1;
        int TempArrays = -1;   // indexable temporary arrays (x# registers): AMD keeps them in scratch memory
    };
    CQ_API void NotePixelShaderStats(const std::string& label, const PixelShaderStats& stats);
    CQ_API PixelShaderStats GetPixelShaderStats(const std::string& label);
    // Every recorded program (label, statistics), sorted by label
    CQ_API std::vector<std::pair<std::string, PixelShaderStats>> GetAllPixelShaderStats();

    // 316: hardware ray queries (Vulkan VK_KHR_ray_query + VK_KHR_acceleration_structure; later DXR / Metal RT with the same
    // interface). A translation layer that supports them registers at startup; the engine's ray tracer (RayTracingScene) builds
    // the BLAS / TLAS here and compute shaders trace the acceleration structure named "u_TLAS" with GL_EXT_ray_query (instead of
    // the software BVH)
    struct RayQueryInstance
    {
        float Transform[12];          // the first three rows of the world matrix (3 x 4, row-major)
        uint32_t CustomIndex = 0;     // rayQueryGetIntersectionInstanceCustomIndexEXT in the shader (24 bits)
        uint32_t Blas = 0;            // CreateBLAS ID
        bool Opaque = true;           // false: candidate intersections are confirmed in the shader (Cutout / transparent coverage)
    };

    class RayQueryBackend
    {
    public:
        virtual ~RayQueryBackend() = default;
        virtual const char* Name() const = 0;
        // positions: triCount x 3 vertices (xyz, packed); the triangle order is the primitive index in the shader. 0:
        // could not be built
        virtual uint32_t CreateBLAS(const float* positions, uint32_t triCount) = 0;
        virtual void DestroyBLAS(uint32_t id) = 0;
        // Rebuilt when the instances change (recorded in order into the command stream: earlier dispatches see the old
        // structure)
        virtual bool BuildTLAS(const RayQueryInstance* instances, uint32_t count) = 0;
    };
    CQ_API void SetRayQueryBackend(RayQueryBackend* backend);
    CQ_API RayQueryBackend* GetRayQueryBackend();
    struct Limits
    {
        int32_t MaxTextureSize = 16384;
        int32_t MaxCubeMapSize = 16384;
        int32_t MaxTextureUnits = 32;
        int32_t MaxVertexAttribs = 16;
        int32_t MaxUniformBufferBindings = 64;
        int32_t MaxUniformBlockSize = 65536;
        int32_t UniformBufferAlignment = 256;
        int32_t MaxColorAttachments = 8;
        int32_t MaxViewport[2] = { 16384, 16384 };
        float MaxAnisotropy = 1.0f;
        float LineWidthRange[2] = { 1.0f, 1.0f };
        int32_t VideoMemoryKB = 0;
        bool Compute = false;            // compute shaders (glDispatchCompute, image / storage buffers) are supported
    };

    // ── Compute shaders (307): the bindings the front end keeps, the back ends read them at dispatch ──
    // glBindImageTexture unit
    struct ImageUnit
    {
        uint32_t Texture = 0;
        int32_t Level = 0;
        bool Layered = false;
        int32_t Layer = 0;
        uint32_t Access = 0x88B8;        // GL_READ_ONLY
        uint32_t Format = 0x8058;        // GL_RGBA8
    };

    struct ComputeBindings
    {
        std::array<ImageUnit, 8> Images{};
        std::array<uint32_t, 16> Storage{};          // GL_SHADER_STORAGE_BUFFER binding points (glBindBufferBase / Range)
        std::array<int64_t, 16> StorageOffsets{};
        std::array<int64_t, 16> StorageSizes{};      // 0: up to the end of the buffer
        uint32_t StorageBuffer = 0;                  // glBindBuffer(GL_SHADER_STORAGE_BUFFER)
        uint32_t DispatchIndirect = 0;               // glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER)
        uint32_t DrawIndirect = 0;                   // glBindBuffer(GL_DRAW_INDIRECT_BUFFER)
        uint32_t Parameter = 0;                      // glBindBuffer(GL_PARAMETER_BUFFER): the indirect draw count
        uint32_t CopyRead = 0, CopyWrite = 0;        // GL_COPY_READ_BUFFER / GL_COPY_WRITE_BUFFER
    };

    // An image uniform in the program (image2D / uimage2D): its unit by glUniform1i or the layout(binding) in
    // the source
    struct ImageBinding
    {
        std::string Name;
        uint32_t Binding = 0;            // the back end's binding point / register
        int Unit = 0;                    // GL image unit
        bool Integer = false;
        bool Writable = true;
        bool SRV = false;                // D3D / Metal: a read-only image is bound as a shader resource view (t#), a writable one as a UAV (u#)
    };

    // A storage block in the program (std430 buffer)
    struct StorageBlockBinding
    {
        std::string Name;
        uint32_t Binding = 0;            // the back end's binding point / register
        uint32_t GLBinding = 0;          // layout(binding = N)
        bool Writable = true;
        bool SRV = false;                // D3D / Metal: a read-only block as a raw shader resource view (ByteAddressBuffer, t#)
    };
}
