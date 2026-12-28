#pragma once

#ifdef CQ_METAL_ENABLED

// GL -> Metal translation layer (.mm only, ARC). It uses the same front end as VkGL / DxGL / D12GL (GLEmu/GLFrontEnd.inl).
//
// Basic rules (the same as the D3D layers):
//  * Images are kept in the GL orientation; the vertex shader flips y and moves z to [0,w]. Flipped vertically at present.
//  * GL_CCW front face => MTLWindingClockwise.
// Specific to Metal:
//  * Shaders are SPIR-V -> MSL (SPIRV-Cross), compiled at run time. Indices: vertex buffers 0..15,
//    constant buffers 16 + b, texture / sampler = the GLEmu register.
//  * A target change, a copy and a read-back close the render encoder; the next draw opens a new pass (load / store).
//  * Metal command buffers hold the resources: releases are not deferred. A buffer update does not change the version used
//    on the GPU (renaming or the ring).

#include "MetalCore.h"
#include "../GLEmu/GLEmuCommon.h"
#include "../GLEmu/GLReflect.h"
#include "../GLEmu/GLTexel.h"

#include <glad/glad.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::MtlGL
{
    struct Texture
    {
        GLenum Target = 0;
        GLenum InternalFormat = 0;
        MTLPixelFormat Format = MTLPixelFormatInvalid;
        GLEmu::TexelKind Kind = GLEmu::TexelKind::RGBA8;
        bool Depth = false, Stencil = false;
        uint32_t Width = 0, Height = 0, Levels = 0, Layers = 1, Samples = 1;
        bool Immutable = false;
        bool Integer = false;
        bool Renderable = false;
        uint32_t DefinedLevels = 0;
        id<MTLTexture> Image = nil;
        id<MTLTexture> View = nil;                       // the sampling view (the defined levels)
        int ViewLevels = 0;
        // Depth: a copy for the draws whose shader reads the depth they test (soft particles, water); valid while the versions are equal
        id<MTLTexture> DepthCopy = nil;
        uint64_t DepthVersion = 1, DepthCopyVersion = 0;
        // Compute (307): when bound as a storage image it is recreated with MTLTextureUsageShaderWrite; level / layer views
        bool StorageCapable = false;
        std::unordered_map<uint32_t, id<MTLTexture>> LevelViews;
        // Sampler parameters (written by the front end)
        GLenum MinFilter = GL_NEAREST_MIPMAP_LINEAR, MagFilter = GL_LINEAR;
        GLenum WrapS = GL_REPEAT, WrapT = GL_REPEAT, WrapR = GL_REPEAT;
        GLenum CompareMode = GL_NONE, CompareFunc = GL_LEQUAL;
        float MaxAnisotropy = 1.0f, MinLod = -1000.0f, MaxLod = 1000.0f, LodBias = 0.0f;
        int BaseLevel = 0, MaxLevel = 1000;
        float BorderColor[4] = { 0, 0, 0, 0 };
    };

    struct Buffer
    {
        std::vector<uint8_t> Shadow;
        size_t DirtyBegin = SIZE_MAX, DirtyEnd = 0;  // The range the CPU wrote (only this is uploaded in a GPU-owned buffer, 307)
        GLenum Usage = GL_STATIC_DRAW;
        bool Dirty = true;
        size_t HighWater = 0;
        uint64_t Version = 1;
        uint64_t GpuVersion = 0;
        id<MTLBuffer> GpuBuffer = nil;                   // the current version (persistent or ring)
        uint64_t GpuOffset = 0, GpuSize = 0;
        bool GpuIsRing = false;
        uint64_t RingFrame = 0;
        id<MTLBuffer> Dedicated = nil;
        uint64_t DedicatedLastUse = 0;                   // the last frame that used it
        uint64_t WriteFrame = 0;
        uint32_t WritesThisFrame = 0;
        // Compute (307): when bound as a storage / indirect buffer the contents are in a persistent buffer on the GPU; CPU writes
        // with a blit
        bool GpuOwned = false;
        id<MTLBuffer> Storage = nil;
    };

    struct Attachment
    {
        uint32_t Texture = 0;
        uint32_t Renderbuffer = 0;
        int Level = 0;
        int Layer = 0;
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

    using GLEmu::UniformSlot;
    using GLEmu::SamplerBinding;
    using GLEmu::BlockBinding;
    using GLEmu::VertexInput;

    struct Program
    {
        std::string Label;                  // glObjectLabel (the engine's shader name, 323)
        uint64_t Id = 0;
        std::vector<uint32_t> Shaders;
        // Compute shader (307): image uniforms and storage blocks; if IsCompute there are no vertex / fragment stages
        bool IsCompute = false;
        uint32_t LocalSize[3] = { 1, 1, 1 };
        std::vector<GLEmu::ImageBinding> Images;
        std::vector<GLEmu::StorageBlockBinding> StorageBlocks;
        int AccelStructBuffer = -1;                      // 316: the buffer index of u_TLAS (Metal ray tracing), -1 otherwise
        bool Linked = false;
        std::string Log;
        id<MTLFunction> VS = nil, PS = nil;
        id<MTLFunction> PSWithoutDepth = nil;            // of a fragment shader that writes gl_FragDepth: for a target without a depth image
        id<MTLComputePipelineState> ComputePipeline = nil;   // compute program (307)
        bool NeedsBufferSizes = false;                       // the size table of the storage blocks [[buffer(kBufferSizeIndex)]] (307)
        int GlobalsRegister = -1;
        uint32_t GlobalsSize = 0;
        std::vector<uint8_t> Globals;
        bool GlobalsDirty = true;
        id<MTLBuffer> GlobalsBuffer = nil;               // in the ring (valid in frame GlobalsFrame)
        uint64_t GlobalsOffset = 0, GlobalsFrame = 0;
        std::vector<UniformSlot> Uniforms;
        std::unordered_map<std::string, int> UniformByName;
        std::vector<SamplerBinding> Samplers;
        std::vector<BlockBinding> Blocks;
        std::vector<VertexInput> Inputs;
        uint32_t ColorOutputs = 1;
        uint32_t ColorOutputMask = 1;
        bool DeletePending = false;
    };

    struct QueryObject
    {
        uint64_t Ns = 0;                                 // CPU time (Metal has no per-command GPU timestamps)
        bool Written = false;
        // Occlusion query: one slot per pass (encoder) in the visibility buffer, the results are summed
        std::vector<uint32_t> Slots;
        uint64_t Frame = 0;
        bool Occlusion = false, Any = false;
    };

    struct State
    {
        GLEmu::ComputeBindings Compute;     // glBindImageTexture / storage buffer / indirect dispatch (307)
        bool Blend = false, DepthTest = false, CullFace = false, ScissorTest = false, StencilTest = false;
        bool PolygonOffsetFill = false, PrimitiveRestart = false;
        GLenum BlendSrcRGB = GL_ONE, BlendDstRGB = GL_ZERO, BlendSrcA = GL_ONE, BlendDstA = GL_ZERO;
        GLenum BlendEqRGB = GL_FUNC_ADD, BlendEqA = GL_FUNC_ADD;
        bool DepthMask = true;
        GLenum DepthFunc = GL_LESS;
        GLenum CullMode = GL_BACK;
        GLenum FrontFace = GL_CCW;
        GLenum PolygonMode = GL_FILL;
        float PolygonOffsetFactor = 0.0f, PolygonOffsetUnits = 0.0f;
        bool ColorMask[4] = { true, true, true, true };
        uint8_t ColorMaskBits[8] = { 15, 15, 15, 15, 15, 15, 15, 15 };   // per attachment (glColorMaski): R=1 G=2 B=4 A=8
        float LineWidth = 1.0f;
        GLenum StencilFunc = GL_ALWAYS;
        GLint StencilRef = 0;
        GLuint StencilValueMask = 0xFFFFFFFF, StencilWriteMask = 0xFFFFFFFF;
        GLenum StencilFail = GL_KEEP, StencilZFail = GL_KEEP, StencilZPass = GL_KEEP;
        GLint Viewport[4] = { 0, 0, 0, 0 };
        GLint Scissor[4] = { 0, 0, 0, 0 };
        float ClearColor[4] = { 0, 0, 0, 0 };
        float ClearDepth = 1.0f;
        GLint ClearStencil = 0;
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
        std::unordered_map<uint32_t, std::unique_ptr<Texture>> SamplerObjects;
        uint32_t NextSamplerName = 1;           // glGenSamplers / glCreateSamplers
        std::unordered_map<uint32_t, QueryObject> QueryObjects;
        uint32_t NextName = 1;
        uint64_t NextProgramId = 1;
        VertexArray DefaultVAO;

        Texture BackColor;
        Texture BackDepth;
        Framebuffer DefaultFB;

        // The open pass (render encoder) and its targets
        bool Rendering = false;
        uint32_t RenderingFBO = UINT32_MAX;
        uint64_t RenderingKey = 0;
        uint64_t RenderingEpoch = 0;
        uint32_t RenderWidth = 0, RenderHeight = 0;
        Texture* RenderColor[8] = {};
        int RenderColorLevel[8] = {}, RenderColorLayer[8] = {};
        uint32_t RenderColorCount = 0;
        Texture* RenderDepth = nullptr;
        int RenderDepthLevel = 0, RenderDepthLayer = 0;
        MTLPixelFormat RenderColorFormats[8] = {};
        bool RenderColorInteger[8] = {};
        MTLPixelFormat RenderingDepthFormat = MTLPixelFormatInvalid;
        bool RenderingHasDepth = false, RenderingHasStencil = false;
        uint32_t RenderingSamples = 1;

        std::unordered_map<uint64_t, id<MTLRenderPipelineState>> Pipelines;
        std::unordered_map<uint64_t, id<MTLDepthStencilState>> DepthStates;
        std::unordered_map<uint64_t, id<MTLSamplerState>> SamplerCache;
        id<MTLBuffer> NullVertexBuffer = nil;            // a disabled attribute: (0,0,0,1)
        id<MTLBuffer> ZeroConstants = nil;               // an unbound block: 64 KB of zeros
        id<MTLBuffer> Visibility = nil;                  // occlusion counters (bound to every pass)
        uint32_t NextVisibilitySlot = 0;
        QueryObject* ActiveOcclusion = nullptr;
        uint64_t OcclusionEpoch = 0;                     // the encoder of the open slot
        std::vector<std::unique_ptr<Texture>> InternalTextures;
        Texture* NullTexture2D = nullptr;
        Texture* NullTextureCube = nullptr;
        Texture* NullTextureInt = nullptr;

        std::string Vendor, Renderer, Version;
        std::vector<std::string> Extensions;
        GLDEBUGPROC DebugCallback = nullptr;
        const void* DebugUserParam = nullptr;
        bool Live = false;
    };

    Context& Ctx();

    bool Install(std::string& error);
    void Shutdown();
    // 316: Metal ray tracing (MtlGLRayQuery.mm): registered with GLEmu if supported; binds the TLAS (and the BLASes it uses) to
    // the compute encoder, false if there is no TLAS
    void InstallRayQuery();
    void ShutdownRayQuery();
    bool BindRayQueryTLAS(id<MTLComputeCommandEncoder> enc, uint32_t bufferIndex);
    void BeginFrameResources();
    void SwapBuffers();
    // Further windows (GraphicsContext::ShowInWindow)
    bool ShowInWindow(GLFWwindow* window, uint32_t texture, WindowProbe* probe);
    void ReleaseWindow(GLFWwindow* window);

    Texture* GetTexture(uint32_t name);
    Texture* GetRenderbuffer(uint32_t name);
    Buffer* GetBuffer(uint32_t name);
    Framebuffer* GetFramebuffer(uint32_t name);
    Program* GetProgram(uint32_t name);
    Texture* AttachmentTexture(const Attachment& a);

    bool AllocateTexture(Texture& t, GLenum target, GLenum internalFormat, uint32_t w, uint32_t h, uint32_t levels, uint32_t samples);
    void DestroyTextureImage(Texture& t);
    id<MTLTexture> SampleView(Texture& t);
    id<MTLSamplerState> GetSampler(const Texture& params, bool integer, bool comparison);
    void UploadTexture(Texture& t, int level, int layer, int x, int y, int w, int h, GLenum format, GLenum type, const void* data);
    void ReadImage(Texture& t, int level, int layer, int x, int y, int w, int h, GLenum format, GLenum type, void* out, int packAlignment);
    // The buffer's GPU version (uploads if needed); minSize: the declared size of a constant buffer
    id<MTLBuffer> BufferBinding(Buffer& b, uint64_t minSize, uint64_t& offset, uint64_t* size = nullptr);

    using GLEmu::Limits;
    const Limits& GetLimits();
    uint32_t ClampSamples(GLsizei samples, bool depth);
    void ReleaseBuffer(Buffer& b);
    void WriteTimestamp(QueryObject& q);
    bool ReadTimestamp(QueryObject& q, bool wait, uint64_t& ns);
    void BeginOcclusion(QueryObject& q);
    void EndOcclusion(QueryObject& q);
    bool ReadOcclusion(QueryObject& q, bool wait, uint64_t& samples);

    VertexArray* CurrentVAO();
    bool Live();
    void FlushAndWaitGL();
    bool GrowLevels(Texture& t, uint32_t levels);
    void GenerateMipmaps(Texture& t);
    void ClearTexture(Texture& t, int level, GLenum format, GLenum type, const void* data);
    void BlitFramebuffer(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter);

    void EndRendering();
    bool EnsureRendering(const Program* reader = nullptr);   // reader: the program of the draw (it may read the bound depth)
    void Draw(GLenum mode, GLint first, GLsizei count, GLsizei instances, bool indexed, GLenum indexType, const void* indices, GLint baseVertex);
    void ClearCurrent(GLbitfield mask);

    // Compute (307)
    bool EnsureStorageImage(Texture& t);
    id<MTLTexture> ImageView(Texture& t, int level, int layer);
    id<MTLBuffer> StorageBuffer(Buffer& b);
    bool LinkProgram(Program& p);
    // Compute shader (307): if the current program IsCompute, dispatch (indirectBuffer 0: x / y / z directly; otherwise the three uints at
    // indirectOffset in that buffer), glMemoryBarrier
    void DispatchComputeGL(uint32_t x, uint32_t y, uint32_t z, uint32_t indirectBuffer, int64_t indirectOffset);
    void ProgramLabelGL(Program& p);       // 323: glObjectLabel(GL_PROGRAM) gives the back-end objects a debug name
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
