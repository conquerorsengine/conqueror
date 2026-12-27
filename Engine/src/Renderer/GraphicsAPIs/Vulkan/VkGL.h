#pragma once

#ifdef CQ_VULKAN_ENABLED

// GL -> Vulkan translation layer (the ANGLE/Zink approach). The GL 4.5 subset the engine and ImGui use is routed here
// through the glad function pointers; the commands are recorded into Vulkan.
//
// Basic rules:
//  * All images are in the VK_IMAGE_LAYOUT_GENERAL layout; transitions are ordered with coarse full barriers.
//  * Images are kept in the GL orientation (row 0 = bottom). At present they are copied into the swap chain flipped vertically,
//    so gl_FragCoord, glViewport, glReadPixels and drawing into a texture are exactly the same as in GL.
//  * The GL depth range [-1,1] is mapped to Vulkan's [0,1] with a transform appended to the end of the vertex shader;
//    the front-face winding is reversed (the sign difference of the Vulkan area formula).
//  * Buffers behave like GL: an update does not affect draws recorded earlier (renaming).

#include "VulkanCore.h"
#include "../GLEmu/GLEmuCommon.h"

#include <glad/glad.h>

// The 1.3 core functions from the version-independent dispatch table (works on 1.2 + KHR/EXT drivers
// too)
#define vkCmdBeginRendering ::Conqueror::VK::g_Fn.CmdBeginRendering
#define vkCmdEndRendering ::Conqueror::VK::g_Fn.CmdEndRendering
#define vkCmdSetCullMode ::Conqueror::VK::g_Fn.CmdSetCullMode
#define vkCmdSetFrontFace ::Conqueror::VK::g_Fn.CmdSetFrontFace
#define vkCmdSetDepthTestEnable ::Conqueror::VK::g_Fn.CmdSetDepthTestEnable
#define vkCmdSetDepthWriteEnable ::Conqueror::VK::g_Fn.CmdSetDepthWriteEnable
#define vkCmdSetDepthCompareOp ::Conqueror::VK::g_Fn.CmdSetDepthCompareOp
#define vkCmdSetStencilTestEnable ::Conqueror::VK::g_Fn.CmdSetStencilTestEnable
#define vkCmdSetStencilOp ::Conqueror::VK::g_Fn.CmdSetStencilOp
#define vkResetQueryPool ::Conqueror::VK::g_Fn.ResetQueryPool

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::VkGL
{
    struct Texture
    {
        GLenum Target = 0;                  // GL_TEXTURE_2D, GL_TEXTURE_CUBE_MAP, GL_TEXTURE_2D_MULTISAMPLE, GL_RENDERBUFFER
        GLenum InternalFormat = 0;
        VkFormat Format = VK_FORMAT_UNDEFINED;
        VkImageAspectFlags Aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        uint32_t Width = 0, Height = 0, Levels = 0, Layers = 1, Samples = 1;
        bool Immutable = false;
        bool Integer = false;
        uint32_t DefinedLevels = 0;         // bit mask (mutable textures are defined level by level)
        VkImage Image = VK_NULL_HANDLE;
        VkDeviceMemory Memory = VK_NULL_HANDLE;
        VkImageView SampledView = VK_NULL_HANDLE;
        int SampledViewLevels = 0;
        bool StorageCapable = false;        // the image with VK_IMAGE_USAGE_STORAGE_BIT (upgraded on the first glBindImageTexture, 307)
        std::unordered_map<uint32_t, VkImageView> AttachmentViews;   // level | layer << 8
        // Sampler parameters
        GLenum MinFilter = GL_NEAREST_MIPMAP_LINEAR, MagFilter = GL_LINEAR;
        GLenum WrapS = GL_REPEAT, WrapT = GL_REPEAT, WrapR = GL_REPEAT;
        GLenum CompareMode = GL_NONE, CompareFunc = GL_LEQUAL;
        float MaxAnisotropy = 1.0f, MinLod = -1000.0f, MaxLod = 1000.0f, LodBias = 0.0f;
        int BaseLevel = 0, MaxLevel = 1000;
        float BorderColor[4] = { 0, 0, 0, 0 };
    };

    struct Buffer
    {
        std::vector<uint8_t> Shadow;        // The contents GL sees
        size_t DirtyBegin = SIZE_MAX, DirtyEnd = 0;  // The range the CPU wrote (only this is uploaded in a GPU-owned buffer, 307)
        GLenum Usage = GL_STATIC_DRAW;
        bool Dirty = true;                  // the shadow copy is newer than the GPU version
        // The persistent (dedicated) version
        VkBuffer Dedicated = VK_NULL_HANDLE;
        VkDeviceMemory Memory = VK_NULL_HANDLE;
        uint8_t* Mapped = nullptr;
        VkDeviceSize DedicatedSize = 0;
        uint64_t DedicatedLastUse = 0;      // the last submit that used it
        // The current version (dedicated or this frame's ring)
        VkBuffer Current = VK_NULL_HANDLE;
        VkDeviceSize CurrentOffset = 0;
        bool CurrentIsRing = false;
        uint64_t RingFrame = 0;
        size_t HighWater = 0;               // the highest byte written (copies are limited by it)
        bool GpuOwned = false;              // a compute shader writes it (storage / indirect buffer): the contents are on the GPU, it is not
                                            // renamed; CPU writes are copied into the dedicated version in command order (307)
        bool GpuResident = false;           // the dedicated version was created as GPU-owned (not refilled from the shadow)
    };

    struct Attachment
    {
        uint32_t Texture = 0;               // texture name
        uint32_t Renderbuffer = 0;          // or renderbuffer name
        int Level = 0;
        int Layer = 0;                      // cube face
        bool Valid() const { return Texture || Renderbuffer; }
    };

    struct Framebuffer
    {
        Attachment Color[8];
        Attachment Depth;
        Attachment Stencil;
        GLenum DrawBuffers[8] = { GL_COLOR_ATTACHMENT0, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE };
        int NumDrawBuffers = 1;
        GLenum ReadBuffer = GL_COLOR_ATTACHMENT0;
    };

    struct Attrib
    {
        bool Enabled = false;
        GLint Size = 4;
        GLenum Type = GL_FLOAT;
        bool Normalized = false;
        bool Integer = false;
        GLsizei Stride = 0;
        uint64_t Offset = 0;
        uint32_t Buffer = 0;
        GLuint Divisor = 0;
    };

    struct VertexArray
    {
        Attrib Attribs[16];
        uint32_t ElementBuffer = 0;
    };

    struct ShaderObject
    {
        GLenum Type = 0;
        std::string Source;
        bool Compiled = false;
        std::string Log;
        int AttachCount = 0;
        bool DeletePending = false;
    };

    // Uniform location: array elements and struct fields are separate locations
    struct UniformSlot
    {
        std::string Name;
        uint32_t Offset = 0;                // inside CQ_Globals
        GLenum Type = GL_FLOAT;             // GL_FLOAT, GL_FLOAT_VEC2.., GL_INT, GL_FLOAT_MAT4..
        uint32_t MatrixStride = 16;
        int Sampler = -1;                   // the Samplers index if it is a sampler
        int SamplerElement = 0;
        int Image = -1;                     // the Images index if it is an image uniform (the value is the image unit)
        uint32_t ArrayStride = 0;           // for the array base (the glUniform*v count)
        int ArrayRemaining = 1;             // the elements remaining from this element on
    };

    struct SamplerBinding
    {
        std::string Name;
        uint32_t Binding = 0;               // the Vulkan descriptor binding point
        uint32_t Count = 1;
        GLenum Target = GL_TEXTURE_2D;      // GL_TEXTURE_2D / GL_TEXTURE_CUBE_MAP / GL_TEXTURE_2D_MULTISAMPLE
        bool Shadow = false;
        bool Integer = false;
        bool SharedSampler = false;         // a separate texture array + a single sampler (SAMPLED_IMAGE + SAMPLER)
        uint32_t SamplerSlot = 0;           // the binding point of the shared sampler
        std::vector<uint32_t> GroupSlots;   // a sampler per SamplerGroup elements instead: their binding points (UINT32_MAX: not used)
        uint32_t SamplerGroup = 0;
        uint32_t Groups() const { return SamplerGroup ? (uint32_t)GroupSlots.size() : 1u; }
        uint32_t GroupOf(uint32_t element) const { return SamplerGroup ? element / SamplerGroup : 0u; }
        uint32_t GroupSlot(uint32_t group) const { return SamplerGroup ? GroupSlots[group] : SamplerSlot; }
        std::vector<int> Units;
    };

    struct BlockBinding
    {
        std::string Name;
        uint32_t Binding = 0;               // Vulkan
        uint32_t GLBinding = 0;             // glBindBufferBase point
        uint32_t Size = 0;
    };

    struct VertexInput
    {
        int Location = 0;
        VkFormat Format = VK_FORMAT_R32G32B32A32_SFLOAT;
        bool Integer = false;
        std::string Name;
    };

    struct Program
    {
        std::string Label;                  // glObjectLabel (the engine's shader name, 323)
        uint64_t Id = 0;                    // the pipeline cache key (changes on relinking)
        std::vector<uint32_t> Shaders;
        // Compute shader (307): image uniforms and storage blocks; if IsCompute there are no vertex / fragment stages
        bool IsCompute = false;
        uint32_t LocalSize[3] = { 1, 1, 1 };
        std::vector<GLEmu::ImageBinding> Images;
        std::vector<GLEmu::StorageBlockBinding> StorageBlocks;
        std::vector<uint32_t> AccelStructBindings;   // 316: accelerationStructureEXT (the hardware ray query TLAS)
        bool Linked = false;
        std::string Log;
        VkShaderModule Vert = VK_NULL_HANDLE, Frag = VK_NULL_HANDLE;
        VkShaderModule Comp = VK_NULL_HANDLE;          // compute program (307)
        VkPipeline ComputePipeline = VK_NULL_HANDLE;
        VkDescriptorSetLayout SetLayout = VK_NULL_HANDLE;
        VkPipelineLayout Layout = VK_NULL_HANDLE;
        int GlobalsBinding = -1;
        uint32_t GlobalsSize = 0;
        std::vector<uint8_t> Globals;
        bool GlobalsDirty = true;
        VkBuffer GlobalsBuffer = VK_NULL_HANDLE;
        VkDeviceSize GlobalsOffset = 0;
        uint64_t GlobalsFrame = 0;
        std::vector<UniformSlot> Uniforms;
        std::unordered_map<std::string, int> UniformByName;
        std::vector<SamplerBinding> Samplers;
        std::vector<BlockBinding> Blocks;
        std::vector<VertexInput> Inputs;
        uint32_t ColorOutputs = 1;
        uint32_t ColorOutputMask = 1;       // the output locations the fragment shader writes
        bool DeletePending = false;
    };

    // A GL_TIMESTAMP query: every glQueryCounter takes a new index in the pool
    struct QueryObject
    {
        uint32_t Index = UINT32_MAX;
        uint64_t Serial = 0;                // the submit that writes it
        bool Written = false;
        // Occlusion query: a Vulkan query cannot span a draw scope; each scope piece a separate index, the results
        // are summed
        std::vector<uint32_t> OcclIndices;
        uint64_t OcclSerial = 0;
        bool Occlusion = false, Any = false;
    };

    // The GL state machine
    struct State
    {
        GLEmu::ComputeBindings Compute;     // glBindImageTexture / storage buffer / indirect dispatch (307)
        // Enables
        bool Blend = false, DepthTest = false, CullFace = false, ScissorTest = false, StencilTest = false;
        bool PolygonOffsetFill = false, PrimitiveRestart = false;
        // Blending
        GLenum BlendSrcRGB = GL_ONE, BlendDstRGB = GL_ZERO, BlendSrcA = GL_ONE, BlendDstA = GL_ZERO;
        GLenum BlendEqRGB = GL_FUNC_ADD, BlendEqA = GL_FUNC_ADD;
        // Depth / face / polygon
        bool DepthMask = true;
        GLenum DepthFunc = GL_LESS;
        GLenum CullMode = GL_BACK;
        GLenum FrontFace = GL_CCW;
        GLenum PolygonMode = GL_FILL;
        float PolygonOffsetFactor = 0.0f, PolygonOffsetUnits = 0.0f;
        bool ColorMask[4] = { true, true, true, true };
        uint8_t ColorMaskBits[8] = { 15, 15, 15, 15, 15, 15, 15, 15 };   // per attachment (glColorMaski): R=1 G=2 B=4 A=8
        float LineWidth = 1.0f;
        // Stencil
        GLenum StencilFunc = GL_ALWAYS;
        GLint StencilRef = 0;
        GLuint StencilValueMask = 0xFFFFFFFF, StencilWriteMask = 0xFFFFFFFF;
        GLenum StencilFail = GL_KEEP, StencilZFail = GL_KEEP, StencilZPass = GL_KEEP;
        // View
        GLint Viewport[4] = { 0, 0, 0, 0 };
        GLint Scissor[4] = { 0, 0, 0, 0 };
        float ClearColor[4] = { 0, 0, 0, 0 };
        float ClearDepth = 1.0f;
        GLint ClearStencil = 0;
        // Bindings
        uint32_t Program = 0;
        uint32_t VAO = 0;
        uint32_t ArrayBuffer = 0;
        uint32_t ElementBufferNoVAO = 0;
        uint32_t UniformBuffer = 0;
        uint32_t PixelUnpackBuffer = 0;
        uint32_t DrawFBO = 0, ReadFBO = 0;
        uint32_t Renderbuffer = 0;
        uint32_t ActiveTexture = 0;
        std::array<uint32_t, 64> Tex2D{}, TexCube{}, Tex2DMS{}, Samplers{};
        std::array<uint32_t, 64> UBOBindings{};
        std::array<GLintptr, 64> UBOOffsets{};
        std::array<GLsizeiptr, 64> UBOSizes{};
        // Pixel storage
        GLint UnpackAlignment = 4, PackAlignment = 4, UnpackRowLength = 0;
        GLenum ClipOrigin = GL_LOWER_LEFT;
    };

    struct Context
    {
        State S;
        std::unordered_map<uint32_t, std::unique_ptr<Texture>> Textures;
        std::unordered_map<uint32_t, std::unique_ptr<Texture>> Renderbuffers;
        std::unordered_map<uint32_t, std::unique_ptr<Buffer>> Buffers;
        std::unordered_map<uint32_t, std::unique_ptr<Framebuffer>> Framebuffers;
        std::unordered_map<uint32_t, std::unique_ptr<VertexArray>> VertexArrays;
        std::unordered_map<uint32_t, std::unique_ptr<ShaderObject>> ShaderObjects;
        std::unordered_map<uint32_t, std::unique_ptr<Program>> Programs;
        std::unordered_map<uint32_t, std::unique_ptr<Texture>> SamplerObjects;   // parameters only
        uint32_t NextSamplerName = 1;           // glGenSamplers / glCreateSamplers
        std::unordered_map<uint32_t, QueryObject> QueryObjects;
        uint32_t NextName = 1;
        uint32_t NextQueryIndex = 0;
        uint64_t NextProgramId = 1;
        VertexArray DefaultVAO;             // VAO 0

        // The default framebuffer (FBO 0)
        Texture BackColor;
        Texture BackDepth;
        Framebuffer DefaultFB;

        // Recording state
        bool Rendering = false;
        uint32_t RenderingFBO = UINT32_MAX;
        uint64_t RenderingKey = 0;
        VkExtent2D RenderArea{ 0, 0 };
        std::vector<VkFormat> RenderingColorFormats;
        std::vector<bool> RenderingColorInteger;
        VkFormat RenderingDepthFormat = VK_FORMAT_UNDEFINED;
        VkFormat RenderingStencilFormat = VK_FORMAT_UNDEFINED;
        uint32_t RenderingSamples = 1;

        std::unordered_map<uint64_t, VkPipeline> Pipelines;
        std::vector<VkDescriptorPool> Pools[VK::kFramesInFlight];
        uint64_t PoolFrame[VK::kFramesInFlight] = {};
        size_t PoolIndex[VK::kFramesInFlight] = {};
        uint64_t LastSetKey = 0;
        VkDescriptorSet LastSet = VK_NULL_HANDLE;
        uint64_t LastSetFrame = 0;
        uint64_t BoundPipelineKey = 0;
        std::unordered_map<uint64_t, VkSampler> SamplerCache;
        VkQueryPool QueryPool = VK_NULL_HANDLE;
        VkQueryPool OcclusionPool = VK_NULL_HANDLE;
        uint32_t NextOcclusionIndex = 0;
        QueryObject* ActiveOcclusion = nullptr;   // a GL query is active
        bool OcclusionRunning = false;            // a Vulkan query is open in the current draw scope
        static constexpr uint32_t kQueryCount = 4096;
        float TimestampPeriod = 1.0f;       // ns / tick
        bool TimestampsSupported = false;
        VkBuffer NullVertexBuffer = VK_NULL_HANDLE;     // 0..15: float (0,0,0,1), 16..31: int (0,0,0,1)
        VkDeviceMemory NullVertexMemory = VK_NULL_HANDLE;
        std::vector<std::unique_ptr<Texture>> InternalTextures;
        Texture* NullTexture2D = nullptr;
        Texture* NullTextureCube = nullptr;
        Texture* NullTextureInt = nullptr;

        // Info strings
        std::string Vendor, Renderer, Version;
        std::vector<std::string> Extensions;
        GLDEBUGPROC DebugCallback = nullptr;
        const void* DebugUserParam = nullptr;
        bool Live = false;
    };

    Context& Ctx();

    // ── Setup ──
    bool Install(std::string& error);       // points the glad pointers at this layer
    void Shutdown();
    void BeginFrameResources();             // the default framebuffer size etc.
    void SwapBuffers();
    // Further windows (GraphicsContext::ShowInWindow)
    bool ShowInWindow(GLFWwindow* window, uint32_t texture, WindowProbe* probe);
    void ReleaseWindow(GLFWwindow* window);

    // ── Internal helpers (between VkGLObjects / VkGLDraw / VkGLShaders) ──
    Texture* GetTexture(uint32_t name);
    Texture* GetRenderbuffer(uint32_t name);
    Buffer* GetBuffer(uint32_t name);
    Framebuffer* GetFramebuffer(uint32_t name);
    Program* GetProgram(uint32_t name);
    Texture* AttachmentTexture(const Attachment& a);

    VkFormat ToVkFormat(GLenum internalFormat, VkImageAspectFlags& aspect, bool& integer);
    void DestroyTextureImage(Texture& t);
    bool AllocateTexture(Texture& t, GLenum target, GLenum internalFormat, uint32_t w, uint32_t h, uint32_t levels, uint32_t samples);
    VkImageView GetSampledView(Texture& t);
    VkImageView GetAttachmentView(Texture& t, int level, int layer);
    VkSampler GetSampler(const Texture& params, bool integer);
    void UploadTexture(Texture& t, int level, int layer, int x, int y, int w, int h, GLenum format, GLenum type, const void* data);
    void ReadImage(Texture& t, int level, int layer, int x, int y, int w, int h, GLenum format, GLenum type, void* out, int packAlignment);
    void BufferRef(Buffer& b, VkBuffer& outBuffer, VkDeviceSize& outOffset);
    bool EnsureStorageImage(Texture& t);    // 307: the storage usage for an image (recreates and copies if needed)

    // ── GL front end hooks (GLEmu/GLFrontEnd.inl) ──
    using GLEmu::Limits;
    const Limits& GetLimits();
    uint32_t ClampSamples(GLsizei samples, bool depth);
    void ReleaseBuffer(Buffer& b);
    void WriteTimestamp(QueryObject& q);
    bool ReadTimestamp(QueryObject& q, bool wait, uint64_t& ns);
    void BeginOcclusion(QueryObject& q);
    void EndOcclusion(QueryObject& q);
    bool ReadOcclusion(QueryObject& q, bool wait, uint64_t& samples);
    void StartOcclusionSegment();   // at the start of a draw scope (VkGLDraw)
    void StopOcclusionSegment();    // at the end of a draw scope

    VertexArray* CurrentVAO();
    bool Live();                            // the Vulkan device is ready (calls after shutdown are ignored)
    void FlushAndWaitGL();                  // submit the recording + wait (read-back)
    bool GrowLevels(Texture& t, uint32_t levels);   // grow a mutable texture's mip chain keeping the contents
    void GenerateMipmaps(Texture& t);
    void ClearTexture(Texture& t, int level, GLenum format, GLenum type, const void* data);
    void BlitFramebuffer(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter);

    void EndRendering();
    bool EnsureRendering();
    VkCommandBuffer TransferCmd();          // ends the render pass and places a barrier
    // 316: hardware ray queries (VkGLRayQuery.cpp): setup / shutdown and the TLAS the compute dispatch binds
    void InstallRayQuery();
    void ShutdownRayQuery();
    VkAccelerationStructureKHR CurrentTLAS();
    void Draw(GLenum mode, GLint first, GLsizei count, GLsizei instances, bool indexed, GLenum indexType, const void* indices, GLint baseVertex);
    void ClearCurrent(GLbitfield mask);

    bool LinkProgram(Program& p);
    // Devices with few samplers per stage (Metal through MoltenVK: 16, many phones): large sampler arrays become separate textures + a sampler
    // per GLEmu::kSamplerGroup elements. CQ_VKGL_SPLIT_SAMPLERS=1 does it on every device (tests)
    bool SplitsLargeSamplerArrays();
    // Compute shader (307): if the current program IsCompute, dispatch (indirectBuffer 0: x / y / z directly; otherwise the three uints at
    // indirectOffset in that buffer), glMemoryBarrier
    void DispatchComputeGL(uint32_t x, uint32_t y, uint32_t z, uint32_t indirectBuffer, int64_t indirectOffset);
    void ProgramLabelGL(Program& p);       // 323: glObjectLabel(GL_PROGRAM) gives the back-end objects a debug name
    void NameVkObject(VkObjectType type, uint64_t handle, const std::string& name);
    void MemoryBarrierGL(GLbitfield barriers);
    void TextureBarrierGL();   // 381: glTextureBarrier
    // 307: a copy / read-back of a GPU-owned buffer (written by a compute shader) (false: the front end uses the shadow copy), the
    // glFenceSync submit counter, indirect draws and the GL functions the layer does not provide (GetProcAddress returns null)
    bool CopyBufferGL(Buffer& src, Buffer& dst, size_t srcOffset, size_t dstOffset, size_t size);
    bool ReadBufferGL(Buffer& b, size_t offset, size_t size, void* out);
    uint64_t SubmitSerialGL();
    bool SerialCompletedGL(uint64_t serial);
    void DrawIndirectGL(GLenum mode, bool indexed, GLenum indexType, uint32_t indirectBuffer, int64_t offset, GLsizei drawCount, GLsizei stride,
                        uint32_t countBuffer, int64_t countOffset);
    bool BackendSupportsGL(const char* name);
    void DestroyProgram(Program& p);
    UniformSlot* FindUniform(Program& p, GLint location);
}

#endif
