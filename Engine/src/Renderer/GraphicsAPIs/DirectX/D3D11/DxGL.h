#pragma once

#ifdef CQ_D3D11_ENABLED

// GL -> Direct3D 11 translation layer (the Windows default back end). It uses the same front end as VkGL (GLEmu/GLFrontEnd.inl);
// only the D3D11-specific resources and hooks are defined here.
//
// Basic rules:
//  * Images are kept in the GL orientation (memory row 0 = the GL bottom row). The vertex shader flips gl_Position.y
//    (SPIRV-Cross flip_vert_y) and moves z to [0,w] (fixup_clipspace); so viewport/scissor/
//    gl_FragCoord fall on exactly the same rows as in GL. At present it is copied into the swap chain flipped vertically.
//  * The Y flip reverses the winding: GL_CCW front face => D3D FrontCounterClockwise = FALSE.
//  * Buffers are D3D11 DYNAMIC + Map(WRITE_DISCARD): the driver renames them, the GL semantics are kept.

#include "D3D11Core.h"
#include "../../GLEmu/GLEmuCommon.h"
#include "../Common/DxShared.h"

#include <glad/glad.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::DxGL
{
    // Sampler parameters (the same names as VkGL: the front end writes them)
    struct SamplerParams
    {
        GLenum MinFilter = GL_NEAREST_MIPMAP_LINEAR, MagFilter = GL_LINEAR;
        GLenum WrapS = GL_REPEAT, WrapT = GL_REPEAT, WrapR = GL_REPEAT;
        GLenum CompareMode = GL_NONE, CompareFunc = GL_LEQUAL;
        float MaxAnisotropy = 1.0f, MinLod = -1000.0f, MaxLod = 1000.0f, LodBias = 0.0f;
        int BaseLevel = 0, MaxLevel = 1000;
        float BorderColor[4] = { 0, 0, 0, 0 };
        bool operator==(const SamplerParams&) const = default;
    };

    struct Texture : SamplerParams
    {
        GLenum Target = 0;
        GLenum InternalFormat = 0;
        DXGI_FORMAT Format = DXGI_FORMAT_UNKNOWN;        // resource (typeless for depth)
        DXGI_FORMAT SRVFormat = DXGI_FORMAT_UNKNOWN;
        DXGI_FORMAT RTVFormat = DXGI_FORMAT_UNKNOWN;     // if colour
        DXGI_FORMAT DSVFormat = DXGI_FORMAT_UNKNOWN;     // if depth
        bool Depth = false, Stencil = false;
        uint32_t Width = 0, Height = 0, Levels = 0, Layers = 1, Samples = 1;
        bool Immutable = false;
        bool Integer = false;
        bool AutoMips = false;                           // D3D11_RESOURCE_MISC_GENERATE_MIPS
        uint32_t DefinedLevels = 0;
        ID3D11Texture2D* Image = nullptr;
        ID3D11ShaderResourceView* SRV = nullptr;
        int SRVLevels = 0;
        std::unordered_map<uint32_t, ID3D11RenderTargetView*> RTVs;   // level | layer << 8
        std::unordered_map<uint32_t, ID3D11DepthStencilView*> DSVs;
        // Compute (307): when bound as a storage image it is recreated with UNORDERED_ACCESS; a UAV per level / a single-level SRV
        bool StorageCapable = false;
        std::unordered_map<uint32_t, ID3D11UnorderedAccessView*> UAVs;   // level | layer << 8
        std::unordered_map<uint32_t, ID3D11ShaderResourceView*> LevelSRVs;
        // The sampler object of these parameters as last asked for (every texture of every draw asks; index: integer * 2 + comparison)
        struct SamplerMemo
        {
            SamplerParams Params;
            ID3D11SamplerState* State = nullptr;
            uint32_t Epoch = 0;             // GetSampler's epoch: the states are released with the context
        };
        mutable SamplerMemo SamplerMemos[4];
    };

    // Counted since the start (the Performance Report shows the average per frame)
    struct DrawCounters
    {
        uint64_t Draws = 0, StateCalls = 0, TargetChanges = 0, BufferWrites = 0, BufferBytes = 0;
        // Time inside the driver's calls, only while a report is recorded. A call over kWaitMs is a wait (the driver holds this thread until the GPU has
        // caught up), not work: without the split a report on a slow GPU shows the wait as the cost of whatever pass came first
        enum Kind { Write, Bind, Draw, KindCount };
        static constexpr double kWaitMs = 0.3;
        bool Timing = false;
        double Ms[KindCount] = {}, WaitMs[KindCount] = {};
        uint64_t Waits[KindCount] = {};
    };
    DrawCounters& Counters();

    struct CallTimer
    {
        explicit CallTimer(DrawCounters::Kind kind) : m_Kind(kind), m_On(Counters().Timing)
        {
            if (m_On)
                m_Start = std::chrono::steady_clock::now();
        }
        ~CallTimer()
        {
            if (!m_On)
                return;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_Start).count();
            DrawCounters& c = Counters();
            c.Ms[m_Kind] += ms;
            if (ms > DrawCounters::kWaitMs)
            {
                c.WaitMs[m_Kind] += ms;
                ++c.Waits[m_Kind];
            }
        }
        CallTimer(const CallTimer&) = delete;
        CallTimer& operator=(const CallTimer&) = delete;

    private:
        DrawCounters::Kind m_Kind;
        bool m_On;
        std::chrono::steady_clock::time_point m_Start;
    };

    struct Buffer
    {
        std::vector<uint8_t> Shadow;
        size_t DirtyBegin = SIZE_MAX, DirtyEnd = 0;  // The range the CPU wrote (only this is uploaded in a GPU-owned buffer, 307)
        GLenum Usage = GL_STATIC_DRAW;
        bool Dirty = true;
        size_t HighWater = 0;
        uint64_t Version = 1;                            // increases on every write
        ID3D11Buffer* Geometry = nullptr;                // vertex + index
        size_t GeometrySize = 0;
        uint64_t GeometryVersion = 0;
        ID3D11Buffer* Constant = nullptr;                // constant buffer (the binding flag must be separate)
        size_t ConstantSize = 0;
        uint64_t ConstantVersion = 0;
        // Compute (307): when bound as a storage / indirect buffer the contents are in a DEFAULT buffer on the GPU (UAV + SRV + vertex +
        // index, raw views, indirect arguments); CPU writes go with UpdateSubresource only for the written range
        bool GpuOwned = false;
        ID3D11Buffer* Storage = nullptr;
        size_t StorageSize = 0;
        std::unordered_map<uint64_t, ID3D11UnorderedAccessView*> StorageUAVs;
        std::unordered_map<uint64_t, ID3D11ShaderResourceView*> StorageSRVs;
        ID3D11Buffer* StorageConstant = nullptr;         // A GPU-owned buffer as a constant buffer: its copy
        size_t StorageConstantSize = 0;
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

    using DXCommon::UniformSlot;
    using DXCommon::SamplerBinding;
    using DXCommon::BlockBinding;
    using DXCommon::VertexInput;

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
        bool Linked = false;
        std::string Log;
        ID3D11VertexShader* VS = nullptr;
        ID3D11PixelShader* PS = nullptr;
        ID3D11ComputeShader* CS = nullptr;
        std::vector<uint8_t> VSBytecode;                 // for the input layout signature
        int GlobalsRegister = -1;
        uint32_t GlobalsSize = 0;
        std::vector<uint8_t> Globals;
        bool GlobalsDirty = true;
        ID3D11Buffer* GlobalsBuffer = nullptr;
        std::vector<UniformSlot> Uniforms;
        std::unordered_map<std::string, int> UniformByName;
        std::vector<SamplerBinding> Samplers;
        std::vector<BlockBinding> Blocks;
        std::vector<VertexInput> Inputs;
        uint32_t ColorOutputs = 1;
        uint32_t ColorOutputMask = 1;
        bool DeletePending = false;
        std::unordered_map<uint64_t, ID3D11InputLayout*> InputLayouts;
    };

    struct QueryObject
    {
        std::shared_ptr<ID3D11Query> Query;              // the front end removes it from the map when deleting: a shared release
        uint32_t Frame = 0;                              // the timestamp disjoint query (frame ring) index
        uint64_t FrameSerial = 0;
        bool Written = false;
        std::shared_ptr<ID3D11Query> Occl;              // occlusion query (GL_SAMPLES_PASSED)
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

        // Output merger binding (avoids needless rebinding)
        bool Rendering = false;
        uint32_t RenderingFBO = UINT32_MAX;
        uint64_t RenderingKey = 0;
        uint32_t RenderWidth = 0, RenderHeight = 0;
        std::vector<DXGI_FORMAT> RenderingColorFormats;
        std::vector<bool> RenderingColorInteger;
        bool RenderingHasDepth = false, RenderingHasStencil = false;
        uint32_t RenderingSamples = 1;
        ID3D11RenderTargetView* BoundRTVs[8] = {};
        ID3D11DepthStencilView* BoundDSV = nullptr;
        bool RenderingDepthRead = false;                 // BoundDSV is read only: the shader may read the same depth
        uint32_t BoundRTVCount = 0;

        // State object caches
        std::unordered_map<uint64_t, ID3D11BlendState*> BlendStates;
        std::unordered_map<uint64_t, ID3D11DepthStencilState*> DepthStates;
        std::unordered_map<uint64_t, ID3D11RasterizerState*> RasterStates;
        std::unordered_map<uint64_t, ID3D11SamplerState*> SamplerCache;

        ID3D11Buffer* NullVertexBuffer = nullptr;        // a disabled attribute: (0,0,0,1)
        std::vector<std::unique_ptr<Texture>> InternalTextures;
        Texture* NullTexture2D = nullptr;
        Texture* NullTextureCube = nullptr;
        Texture* NullTextureInt = nullptr;

        std::string Vendor, Renderer, Version;
        std::vector<std::string> Extensions;
        GLDEBUGPROC DebugCallback = nullptr;
        const void* DebugUserParam = nullptr;
        bool Live = false;
        // glFenceSync (307): an event query per submit counter
        std::vector<std::pair<uint64_t, ID3D11Query*>> SyncQueries;
        uint64_t SyncSerial = 0, SyncCompleted = 0;
    };

    Context& Ctx();

    bool Install(std::string& error);
    void Shutdown();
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
    ID3D11ShaderResourceView* GetSRV(Texture& t);
    ID3D11RenderTargetView* GetRTV(Texture& t, int level, int layer);
    ID3D11DepthStencilView* GetDSV(Texture& t, int level, int layer, bool readOnly = false);
    ID3D11SamplerState* GetSampler(const Texture& params, bool integer, bool comparison);
    void ForgetSamplers();                              // the sampler states were released
    void UploadTexture(Texture& t, int level, int layer, int x, int y, int w, int h, GLenum format, GLenum type, const void* data);
    void ReadImage(Texture& t, int level, int layer, int x, int y, int w, int h, GLenum format, GLenum type, void* out, int packAlignment);
    ID3D11Buffer* GeometryBuffer(Buffer& b);
    ID3D11Buffer* ConstantBuffer(Buffer& b);
    // Compute (307)
    bool EnsureStorageImage(Texture& t);
    ID3D11UnorderedAccessView* GetUAV(Texture& t, int level, int layer);
    ID3D11ShaderResourceView* GetLevelSRV(Texture& t, int level, int layer);
    ID3D11Buffer* StorageBuffer(Buffer& b);
    ID3D11UnorderedAccessView* StorageUAV(Buffer& b, size_t offset, size_t size);
    ID3D11ShaderResourceView* StorageSRV(Buffer& b, size_t offset, size_t size);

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

    template <typename T>
    void SafeRelease(T*& p)
    {
        if (p)
        {
            p->Release();
            p = nullptr;
        }
    }
}

#endif
