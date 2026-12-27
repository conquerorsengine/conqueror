#include "Renderer/SceneDepth.h"
#include "Renderer/PostProcess.h"
#include "Core/Profiling/FrameProfiler.h"
#include "Renderer2D.h"
#include "Renderer.h"
#include "DrawBufferGuard.h"
#include "SpriteSheet.h"
#include "SpriteAtlas.h"
#include "RHI/TextureSettings.h"
#include "RHI/VertexArray.h"
#include "RHI/Shader.h"
#include "RHI/RenderCommand.h"
#include "ShaderCompiler/ShaderCompiler.h"
#include "Scene/Components.h"
#include "Font.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

#include <array>
#include <vector>

namespace Conqueror
{
    struct QuadVertex
    {
        glm::vec3 Position;
        glm::vec4 Color;
        glm::vec2 TexCoord;
        float TexIndex;
        float TilingFactor;
        glm::vec2 UV1{ 0.0f };              // a second UV channel (UI Position As UV1); the default shader does not read it
    };

    // A batched quad renderer: a single vertex buffer, 32 texture slots. The draw order is kept
    // (the triangles in the same draw call are rasterised in order) -> transparency is correct.
    struct Renderer2DData
    {
        static constexpr uint32_t MaxQuads = 20000;
        static constexpr uint32_t MaxVertices = MaxQuads * 4;
        static constexpr uint32_t MaxIndices = MaxQuads * 6;
        static constexpr uint32_t MaxTextureSlots = 31;   // unit 31: the 2D light texture
        // A GPU limited to 16 textures per stage (WebGPU, WebGL 2, many mobile GPUs): 14 slots + the light texture (Texture.cqsh
        // CQ_TEXTURE_BUDGET_16)
        static constexpr uint32_t BudgetTextureSlots = 14;
        uint32_t SlotCount = MaxTextureSlots;
        uint32_t LightTextureSlot = MaxTextureSlots;

        std::shared_ptr<Shader> TextureShader;
        // The custom shader (UI Image > Material) and its extra uniforms; TextureShader if empty
        std::shared_ptr<Shader> CustomShader;
        std::function<void(Shader&)> CustomUniforms;
        std::shared_ptr<Texture2D> WhiteTexture;
        std::shared_ptr<VertexArray> QuadVertexArray;
        std::shared_ptr<VertexBuffer> QuadVertexBuffer;
        std::vector<QuadVertex> Vertices;
        uint32_t IndexCount = 0;
        std::array<std::shared_ptr<Texture2D>, MaxTextureSlots> TextureSlots;
        // The first slot after the used ones (0 = the white texture). With sampler groups there can be empty slots in between
        uint32_t TextureSlotIndex = 1;
        // Neighbouring slots sharing one sampler (ShaderCompiler::Get2DSamplerGroup; 0: a sampler per slot) and the state of each group
        // (Texture::GetSamplerKey of its first slot)
        uint32_t SamplerGroup = 0;
        std::array<uint32_t, MaxTextureSlots> GroupKeys{};
        int OutputMode = -1;
        float AlphaClip = 0.01f;
        // 2D lighting (Light 2D) and the Sprite Mask interaction: applied at draw time
        uint32_t LightTexture = 0;
        glm::vec2 LightOrigin{ 0.0f };
        bool Lit = false;
        int MaskMode = 0;
        glm::mat4 ViewProjection{ 1.0f };
        glm::vec4 QuadVertexPositions[4]{};
        Renderer2D::Statistics Stats;
    };

    static Renderer2DData s_Data;

    // The texture slot samplers: normally u_Textures[0..30], separate u_Tex0..u_Tex13 at the 16-texture limit (no arrays
    // in WGSL)
    static void SetSamplerUniforms(Shader& shader)
    {
        if (s_Data.SlotCount == Renderer2DData::BudgetTextureSlots)
        {
            for (uint32_t i = 0; i < s_Data.SlotCount; ++i)
                shader.SetInt("u_Tex" + std::to_string(i), (int)i);
            return;
        }
        int32_t samplers[Renderer2DData::MaxTextureSlots];
        for (int32_t i = 0; i < (int32_t)s_Data.SlotCount; ++i)
            samplers[i] = i;
        shader.SetIntArray("u_Textures", samplers, s_Data.SlotCount);
    }

    void Renderer2D::Init()
    {
        s_Data.WhiteTexture = Texture2D::Create(1, 1);
        uint32_t whiteTextureData = 0xffffffff;
        s_Data.WhiteTexture->SetData(&whiteTextureData, sizeof(uint32_t));

        const bool budget = ShaderCompiler::IsTextureBudget16();
        // On an API whose per-stage texture limit is below 32 (Metal 31) one slot fewer: so the light texture fits too (Texture.cqsh
        // CQ_2D_SLOTS)
        s_Data.SlotCount = budget ? Renderer2DData::BudgetTextureSlots : std::min(Renderer2DData::MaxTextureSlots, ShaderCompiler::Get2DTextureSlots());
        s_Data.LightTextureSlot = s_Data.SlotCount;
        s_Data.SamplerGroup = budget ? 0u : ShaderCompiler::Get2DSamplerGroup();
        s_Data.GroupKeys[0] = s_Data.WhiteTexture->GetSamplerKey();
        s_Data.TextureShader = Shader::Create("Engine/src/Shaders/2D/Texture.cqsh");
        s_Data.TextureShader->Bind();
        SetSamplerUniforms(*s_Data.TextureShader);

        s_Data.QuadVertexArray = VertexArray::Create();
        s_Data.QuadVertexBuffer = VertexBuffer::Create(Renderer2DData::MaxVertices * sizeof(QuadVertex));
        s_Data.QuadVertexBuffer->SetLayout({
            { ShaderDataType::Float3, "a_Position"     },
            { ShaderDataType::Float4, "a_Color"        },
            { ShaderDataType::Float2, "a_TexCoord"     },
            { ShaderDataType::Float,  "a_TexIndex"     },
            { ShaderDataType::Float,  "a_TilingFactor" },
            { ShaderDataType::Float2, "a_UV1"          }
        });
        s_Data.QuadVertexArray->AddVertexBuffer(s_Data.QuadVertexBuffer);

        std::vector<uint32_t> indices(Renderer2DData::MaxIndices);
        for (uint32_t i = 0, offset = 0; i < Renderer2DData::MaxIndices; i += 6, offset += 4)
        {
            indices[i + 0] = offset + 0;
            indices[i + 1] = offset + 1;
            indices[i + 2] = offset + 2;
            indices[i + 3] = offset + 2;
            indices[i + 4] = offset + 3;
            indices[i + 5] = offset + 0;
        }
        s_Data.QuadVertexArray->SetIndexBuffer(IndexBuffer::Create(indices.data(), Renderer2DData::MaxIndices));
        s_Data.Vertices.reserve(Renderer2DData::MaxVertices);
        s_Data.TextureSlots[0] = s_Data.WhiteTexture;

        s_Data.QuadVertexPositions[0] = { -0.5f, -0.5f, 0.0f, 1.0f };
        s_Data.QuadVertexPositions[1] = {  0.5f, -0.5f, 0.0f, 1.0f };
        s_Data.QuadVertexPositions[2] = {  0.5f,  0.5f, 0.0f, 1.0f };
        s_Data.QuadVertexPositions[3] = { -0.5f,  0.5f, 0.0f, 1.0f };
    }

    void Renderer2D::Shutdown()
    {
        // The GL objects are released before the context closes
        s_Data = Renderer2DData{};
    }

    static void ApplySceneState(bool enableDepthTest, bool enableDepthWrite)
    {
        if (enableDepthTest)
        {
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LEQUAL);
        }
        else
        {
            glDisable(GL_DEPTH_TEST);
        }
        glDepthMask(enableDepthWrite ? GL_TRUE : GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    static void ResetCustomShader()
    {
        s_Data.CustomShader.reset();
        s_Data.CustomUniforms = {};
    }

    static void StartBatch()
    {
        s_Data.Vertices.clear();
        s_Data.IndexCount = 0;
        s_Data.TextureSlotIndex = 1;
        for (uint32_t i = 1; i < Renderer2DData::MaxTextureSlots; ++i)
            s_Data.TextureSlots[i].reset();
    }

    void Renderer2D::BeginScene(const EditorCamera& camera, bool enableDepthTest, bool enableDepthWrite)
    {
        ResetStats();
        ApplySceneState(enableDepthTest, enableDepthWrite);
        s_Data.ViewProjection = camera.GetViewProjection();
        PostProcessStack::ApplyCurrentJitter(s_Data.ViewProjection);   // TAA: the same jitter as the 3D scene (the edges smooth)
        ResetCustomShader();
        StartBatch();
    }

    void Renderer2D::BeginScene(const SceneCamera& camera, const glm::mat4& transform, bool enableDepthTest, bool enableDepthWrite)
    {
        ResetStats();
        ApplySceneState(enableDepthTest, enableDepthWrite);
        s_Data.ViewProjection = camera.GetProjection() * glm::inverse(transform);
        PostProcessStack::ApplyCurrentJitter(s_Data.ViewProjection);   // TAA: the same jitter as the 3D scene (the edges smooth)
        ResetCustomShader();
        StartBatch();
    }

    void Renderer2D::BeginScene(const glm::mat4& viewProjection, bool enableDepthTest, bool enableDepthWrite)
    {
        // UI: depth test off (always in front)
        ApplySceneState(enableDepthTest, enableDepthWrite);
        s_Data.ViewProjection = viewProjection;
        if (enableDepthTest)   // a canvas in the world (screen-space UI stays sharp without jitter)
            PostProcessStack::ApplyCurrentJitter(s_Data.ViewProjection);
        ResetCustomShader();
        StartBatch();
    }

    void Renderer2D::Flush()
    {
        if (s_Data.IndexCount == 0 || !s_Data.TextureShader)
            return;
        CQ_PROFILE_SAMPLE("Render.2D.Flush", Rendering);

        s_Data.QuadVertexBuffer->SetData(s_Data.Vertices.data(), (uint32_t)(s_Data.Vertices.size() * sizeof(QuadVertex)));
        for (uint32_t i = 0; i < s_Data.TextureSlotIndex; ++i)
            if (s_Data.TextureSlots[i])
                s_Data.TextureSlots[i]->Bind(i);

        Shader& shader = s_Data.CustomShader ? *s_Data.CustomShader : *s_Data.TextureShader;
        shader.Bind();
        if (s_Data.CustomShader)
            SetSamplerUniforms(shader);
        shader.SetMat4("u_ViewProjection", s_Data.ViewProjection);
        const SceneDepth::Matrix depth(s_Data.ViewProjection);
        shader.SetInt("u_OutputMode", s_Data.OutputMode);
        shader.SetFloat("u_AlphaClip", s_Data.AlphaClip);
        const bool lit = s_Data.Lit && s_Data.LightTexture != 0;
        shader.SetInt("u_Lit", lit ? 1 : 0);
        if (lit)
        {
            glBindTextureUnit(s_Data.LightTextureSlot, s_Data.LightTexture);
            shader.SetInt("u_LightTex", (int)s_Data.LightTextureSlot);
            shader.SetFloat2("u_LightOrigin", s_Data.LightOrigin);
        }
        if (s_Data.CustomShader && s_Data.CustomUniforms)
            s_Data.CustomUniforms(shader);
        // Sprite Mask: stencil bit 0 (written by Lighting2D); other users' stencil state is not touched
        if (s_Data.MaskMode != 0)
        {
            glEnable(GL_STENCIL_TEST);
            glStencilFunc(s_Data.MaskMode == 1 ? GL_EQUAL : GL_NOTEQUAL, 1, 0x01);
            glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
            glStencilMask(0x00);
        }
        {
            DrawBufferGuard colourOnly(0x1);   // the 2D shader writes the colour only (the Viewport's entity-id attachment stays)
            RenderCommand::DrawIndexed(s_Data.QuadVertexArray, s_Data.IndexCount);
        }
        if (s_Data.MaskMode != 0)
        {
            glStencilMask(0xFF);
            glDisable(GL_STENCIL_TEST);
        }
        s_Data.Stats.DrawCalls++;
        StartBatch();
    }

    void Renderer2D::SetCustomShader(const std::shared_ptr<Shader>& shader, const std::function<void(Shader&)>& uniforms)
    {
        // Default -> default: nothing (called on every UI image, so the batching is not broken)
        if (!shader && !s_Data.CustomShader)
            return;
        Flush();
        s_Data.CustomShader = shader;
        s_Data.CustomUniforms = shader ? uniforms : std::function<void(Shader&)>{};
    }

    void Renderer2D::SetLighting(uint32_t lightTexture, const glm::vec2& viewportOrigin)
    {
        if (lightTexture != s_Data.LightTexture || viewportOrigin != s_Data.LightOrigin)
        {
            Flush();
            s_Data.LightTexture = lightTexture;
            s_Data.LightOrigin = viewportOrigin;
        }
    }

    void Renderer2D::SetLit(bool lit)
    {
        if (lit != s_Data.Lit)
        {
            Flush();
            s_Data.Lit = lit;
        }
    }

    void Renderer2D::SetMaskInteraction(int mode)
    {
        if (mode != s_Data.MaskMode)
        {
            Flush();
            s_Data.MaskMode = mode;
        }
    }

    void Renderer2D::SetAlphaClip(float alpha)
    {
        if (alpha != s_Data.AlphaClip)
        {
            Flush();
            s_Data.AlphaClip = alpha;
        }
    }

    void Renderer2D::SetOutputMode(int mode)
    {
        if (mode != s_Data.OutputMode)
        {
            Flush();
            s_Data.OutputMode = mode;
        }
    }

    void Renderer2D::EndScene()
    {
        Flush();

        // Pass the Stats to the Renderer
        auto& rendererStats = Renderer::GetStats();
        rendererStats.DrawCalls += s_Data.Stats.DrawCalls;
        rendererStats.Vertices += s_Data.Stats.Vertices;
        rendererStats.Triangles += s_Data.Stats.Triangles;
        rendererStats.QuadCount += s_Data.Stats.QuadCount;
        rendererStats.SpriteCount += s_Data.Stats.SpriteCount;
        s_Data.Stats = Statistics();

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // A slot whose sampler group has the texture's filter and wrap mode: a free one in such a group, otherwise the first of an unused group; without
    // either the batch is drawn and starts again
    static uint32_t GroupedSlot(const std::shared_ptr<Texture2D>& texture)
    {
        const uint32_t group = s_Data.SamplerGroup, key = texture->GetSamplerKey();
        for (;;)
        {
            uint32_t slot = UINT32_MAX;
            for (uint32_t first = 0; first < s_Data.SlotCount && slot == UINT32_MAX; first += group)
            {
                if (!s_Data.TextureSlots[first])   // the groups are used in order: the first slot of an unused one is empty
                {
                    s_Data.GroupKeys[first / group] = key;
                    slot = first;
                }
                else if (s_Data.GroupKeys[first / group] == key)
                    for (uint32_t i = first + 1; i < std::min(first + group, s_Data.SlotCount); ++i)
                        if (!s_Data.TextureSlots[i])
                        {
                            slot = i;
                            break;
                        }
            }
            if (slot != UINT32_MAX)
            {
                s_Data.TextureSlots[slot] = texture;
                s_Data.TextureSlotIndex = std::max(s_Data.TextureSlotIndex, slot + 1);
                return slot;
            }
            Renderer2D::Flush();
            StartBatch();
        }
    }

    static float GetTextureSlot(const std::shared_ptr<Texture2D>& texture)
    {
        if (!texture || texture == s_Data.WhiteTexture)
            return 0.0f;
        for (uint32_t i = 1; i < s_Data.TextureSlotIndex; ++i)
            if (s_Data.TextureSlots[i] == texture || (s_Data.TextureSlots[i] && s_Data.TextureSlots[i]->GetRendererID() == texture->GetRendererID()))
                return (float)i;
        if (s_Data.SamplerGroup > 1)
            return (float)GroupedSlot(texture);
        if (s_Data.TextureSlotIndex >= s_Data.SlotCount)
            Renderer2D::Flush();
        uint32_t slot = s_Data.TextureSlotIndex++;
        s_Data.TextureSlots[slot] = texture;
        return (float)slot;
    }

    void Renderer2D::DrawQuadCorners(const glm::vec3 positions[4], const glm::vec2 uvs[4], const std::shared_ptr<Texture2D>& texture, const glm::vec4& tintColor,
                                     float tilingFactor, const glm::vec2* uv1)
    {
        if (!s_Data.TextureShader)
            return;
        if (s_Data.IndexCount + 6 > Renderer2DData::MaxIndices)
            Flush();
        const float texIndex = GetTextureSlot(texture);
        for (int i = 0; i < 4; ++i)
            s_Data.Vertices.push_back({ positions[i], tintColor, uvs[i], texIndex, tilingFactor, uv1 ? uv1[i] : glm::vec2(0.0f) });
        s_Data.IndexCount += 6;
        s_Data.Stats.QuadCount++;
        s_Data.Stats.Vertices += 4;
        s_Data.Stats.Triangles += 2;
    }

    void Renderer2D::DrawQuadCornersColors(const glm::vec3 positions[4], const glm::vec2 uvs[4], const std::shared_ptr<Texture2D>& texture, const glm::vec4 colors[4],
                                           float tilingFactor, const glm::vec2* uv1)
    {
        if (!s_Data.TextureShader)
            return;
        if (s_Data.IndexCount + 6 > Renderer2DData::MaxIndices)
            Flush();
        const float texIndex = GetTextureSlot(texture);
        for (int i = 0; i < 4; ++i)
            s_Data.Vertices.push_back({ positions[i], colors[i], uvs[i], texIndex, tilingFactor, uv1 ? uv1[i] : glm::vec2(0.0f) });
        s_Data.IndexCount += 6;
        s_Data.Stats.QuadCount++;
        s_Data.Stats.Vertices += 4;
        s_Data.Stats.Triangles += 2;
    }

    void Renderer2D::DrawRect(const glm::mat4& transform, const glm::vec2& mn, const glm::vec2& mx, const std::shared_ptr<Texture2D>& texture,
                              const glm::vec2& uvMin, const glm::vec2& uvMax, const glm::vec4& tintColor)
    {
        glm::vec3 p[4] = {
            glm::vec3(transform * glm::vec4(mn.x, mn.y, 0.0f, 1.0f)),
            glm::vec3(transform * glm::vec4(mx.x, mn.y, 0.0f, 1.0f)),
            glm::vec3(transform * glm::vec4(mx.x, mx.y, 0.0f, 1.0f)),
            glm::vec3(transform * glm::vec4(mn.x, mx.y, 0.0f, 1.0f)),
        };
        glm::vec2 uv[4] = { { uvMin.x, uvMin.y }, { uvMax.x, uvMin.y }, { uvMax.x, uvMax.y }, { uvMin.x, uvMax.y } };
        DrawQuadCorners(p, uv, texture, tintColor);
    }

    void Renderer2D::DrawQuad(const glm::mat4& transform, const glm::vec4& color)
    {
        DrawRect(transform, glm::vec2(-0.5f), glm::vec2(0.5f), s_Data.WhiteTexture, glm::vec2(0.0f), glm::vec2(1.0f), color);
    }

    void Renderer2D::DrawQuad(const glm::mat4& transform, const std::shared_ptr<Texture2D>& texture, const glm::vec2& uvMin, const glm::vec2& uvMax, const glm::vec4& tintColor)
    {
        DrawRect(transform, glm::vec2(-0.5f), glm::vec2(0.5f), texture, uvMin, uvMax, tintColor);
    }

    // ------------------------------------------------------------------ Sprite geometry resolution

    namespace
    {
        struct SpriteGeometry
        {
            glm::vec4 RectPx;   // x, y, w, h
            glm::vec2 Pivot;
            glm::vec4 BorderPx;
            float PPU;
            glm::vec2 TexSize;
            const std::vector<glm::vec2>* Outline = nullptr;   // Custom Outline triangles (pixels, relative to the slice)
        };

        bool ResolveSprite(const SpriteRendererComponent& sprite, SpriteGeometry& g)
        {
            if (!sprite.Texture || sprite.Texture->GetWidth() == 0 || sprite.Texture->GetHeight() == 0)
                return false;
            g.TexSize = glm::vec2((float)sprite.Texture->GetWidth(), (float)sprite.Texture->GetHeight());
            g.RectPx = sprite.Rect.z > 0.0f && sprite.Rect.w > 0.0f ? sprite.Rect : glm::vec4(0.0f, 0.0f, g.TexSize.x, g.TexSize.y);
            g.Pivot = sprite.Pivot;
            g.BorderPx = sprite.Border;
            g.PPU = sprite.PixelsPerUnit > 0.0f ? sprite.PixelsPerUnit : 100.0f;
            if (!sprite.Texture->GetPath().empty())
            {
                auto sheet = SpriteSheet::Get(sprite.Texture->GetPath());
                if (const SpriteDef* def = sheet ? sheet->FindForSprite(sprite.SpriteName, g.TexSize) : nullptr)
                {
                    // Sprite Mode: Single (empty name, a single slice the whole texture): the size and pivot from the
                    // component, only the draw mesh from the slice
                    if (!sprite.SpriteName.empty())
                    {
                        g.RectPx = def->Rect;
                        g.Pivot = def->Pivot;
                        g.BorderPx = def->Border;
                        g.PPU = sheet->PixelsPerUnit > 0.0f ? sheet->PixelsPerUnit : 100.0f;
                    }
                    if (!sheet->FullRectMesh && !def->OutlineTriangles.empty() && (sprite.Rect.z <= 0.0f || !sprite.SpriteName.empty()))
                        g.Outline = &def->OutlineTriangles;
                }
            }
            return g.RectPx.z > 0.0f && g.RectPx.w > 0.0f;
        }
    }

    void Renderer2D::ApplySpriteImport(SpriteRendererComponent& sprite)
    {
        if (!sprite.Texture || sprite.Texture->GetPath().empty())
            return;
        TextureImportSettings settings;
        if (TextureImportSettings::Load(sprite.Texture->GetPath(), settings) &&
            (settings.Type == TextureType::Sprite || settings.Type == TextureType::UI))
            sprite.PixelsPerUnit = settings.PixelsPerUnit;
        // A single-slice sheet (e.g. Create > 2D > Sprites > 9-Sliced): the slice is selected, its borders are used in Sliced /
        // Tiled mode
        if (auto sheet = SpriteSheet::Get(sprite.Texture->GetPath()); sheet && sheet->Sprites.size() == 1 && sprite.SpriteName.empty())
            sprite.SpriteName = sheet->Sprites.front().Name;
    }

    bool Renderer2D::GetSpriteLocalBounds(const SpriteRendererComponent& sprite, glm::vec2& outMin, glm::vec2& outMax)
    {
        SpriteGeometry g;
        if (!sprite.Texture)
        {
            // A sprite without a texture: a solid-colour unit square (Sliced/Tiled: Size)
            const glm::vec2 size = sprite.DrawMode == SpriteDrawMode::Simple ? glm::vec2(1.0f) : glm::max(sprite.Size, glm::vec2(0.0001f));
            outMin = -sprite.Pivot * size;
            outMax = outMin + size;
            return true;
        }
        if (!ResolveSprite(sprite, g))
            return false;
        glm::vec2 size = sprite.DrawMode == SpriteDrawMode::Simple ? glm::vec2(g.RectPx.z, g.RectPx.w) / g.PPU : sprite.Size;
        outMin = -g.Pivot * size;
        outMax = outMin + size;
        return true;
    }

    bool Renderer2D::GetSpriteUV(const SpriteRendererComponent& sprite, std::shared_ptr<Texture2D>& outTexture, glm::vec2& uvMin, glm::vec2& uvMax)
    {
        if (!sprite.Texture)
        {
            outTexture = s_Data.WhiteTexture;
            uvMin = glm::vec2(0.0f);
            uvMax = glm::vec2(1.0f);
            return true;
        }
        SpriteGeometry g;
        if (!ResolveSprite(sprite, g))
            return false;
        outTexture = sprite.Texture;
        glm::vec2 atlasOffset(0.0f), uvSpace = g.TexSize;
        SpriteAtlases::Lookup atlas;
        if (SpriteAtlases::Find(sprite.Texture->GetPath(), atlas))
        {
            outTexture = atlas.Texture;
            atlasOffset = atlas.Offset;
            uvSpace = atlas.Size;
        }
        uvMin = glm::vec2((atlasOffset.x + g.RectPx.x) / uvSpace.x, (atlasOffset.y + g.RectPx.y) / uvSpace.y);
        uvMax = glm::vec2((atlasOffset.x + g.RectPx.x + g.RectPx.z) / uvSpace.x, (atlasOffset.y + g.RectPx.y + g.RectPx.w) / uvSpace.y);
        if (sprite.FlipX) std::swap(uvMin.x, uvMax.x);
        if (sprite.FlipY) std::swap(uvMin.y, uvMax.y);
        return true;
    }

    void Renderer2D::DrawSprite(const glm::mat4& transform, const std::shared_ptr<Texture2D>& texture, float tilingFactor, const glm::vec4& tintColor, SpriteRendererComponent& sprite)
    {
        (void)tilingFactor;
        if (!texture)
        {
            // A sprite without a texture is drawn as a solid-colour rectangle (the same in the
            // scene and game views)
            glm::vec2 mn, mx;
            GetSpriteLocalBounds(sprite, mn, mx);
            DrawRect(transform, mn, mx, s_Data.WhiteTexture, glm::vec2(0.0f), glm::vec2(1.0f), tintColor);
            s_Data.Stats.SpriteCount++;
            return;
        }
        SpriteGeometry g;
        if (!ResolveSprite(sprite, g))
            return;

        // Sprite Atlas: if the image is packed into an atlas, the atlas texture and its place there
        // are used
        std::shared_ptr<Texture2D> drawTexture = texture;
        glm::vec2 atlasOffset(0.0f), uvSpace = g.TexSize;
        SpriteAtlases::Lookup atlas;
        if (texture == sprite.Texture && SpriteAtlases::Find(texture->GetPath(), atlas))
        {
            drawTexture = atlas.Texture;
            atlasOffset = atlas.Offset;
            uvSpace = atlas.Size;
        }
        const std::shared_ptr<Texture2D>& tex = drawTexture;

        // UV: the pixel rectangle -> [0,1] (texture bottom-left origin; the loader flips
        // vertically)
        glm::vec2 uvMin((atlasOffset.x + g.RectPx.x) / uvSpace.x, (atlasOffset.y + g.RectPx.y) / uvSpace.y);
        glm::vec2 uvMax((atlasOffset.x + g.RectPx.x + g.RectPx.z) / uvSpace.x, (atlasOffset.y + g.RectPx.y + g.RectPx.w) / uvSpace.y);
        if (sprite.FlipX) std::swap(uvMin.x, uvMax.x);
        if (sprite.FlipY) std::swap(uvMin.y, uvMax.y);

        const glm::vec2 nativeSize = glm::vec2(g.RectPx.z, g.RectPx.w) / g.PPU;
        s_Data.Stats.SpriteCount++;

        if (sprite.DrawMode == SpriteDrawMode::Simple)
        {
            glm::vec2 mn = -g.Pivot * nativeSize;
            if (g.Outline)
            {
                // Custom Outline (Mesh Type: Tight): only the inside of the polygon is drawn; on a flipped sprite the
                // polygon is flipped too
                const glm::vec2 rectSize(std::max(g.RectPx.z, 1.0f), std::max(g.RectPx.w, 1.0f));
                auto corner = [&](const glm::vec2& px, glm::vec3& pos, glm::vec2& uv) {
                    glm::vec2 f = px / rectSize;
                    if (sprite.FlipX) f.x = 1.0f - f.x;
                    if (sprite.FlipY) f.y = 1.0f - f.y;
                    pos = glm::vec3(transform * glm::vec4(mn + nativeSize * f, 0.0f, 1.0f));
                    uv = uvMin + (uvMax - uvMin) * f;
                };
                for (size_t t = 0; t + 2 < g.Outline->size(); t += 3)
                {
                    glm::vec3 p[4];
                    glm::vec2 uv[4];
                    corner((*g.Outline)[t], p[0], uv[0]);
                    corner((*g.Outline)[t + 1], p[1], uv[1]);
                    corner((*g.Outline)[t + 2], p[2], uv[2]);
                    p[3] = p[2];
                    uv[3] = uv[2];
                    DrawQuadCorners(p, uv, tex, tintColor);
                }
                return;
            }
            DrawRect(transform, mn, mn + nativeSize, tex, uvMin, uvMax, tintColor);
            return;
        }

        const glm::vec2 size = glm::max(sprite.Size, glm::vec2(0.0001f));
        const glm::vec2 origin = -g.Pivot * size;

        if (sprite.DrawMode == SpriteDrawMode::Tiled)
        {
            // Fill the rectangle with tiles at their natural size (the last tiles are cropped)
            int nx = std::min(256, (int)std::ceil(size.x / nativeSize.x));
            int ny = std::min(256, (int)std::ceil(size.y / nativeSize.y));
            for (int y = 0; y < ny; ++y)
            {
                for (int x = 0; x < nx; ++x)
                {
                    glm::vec2 mn = origin + glm::vec2(x, y) * nativeSize;
                    glm::vec2 mx = glm::min(mn + nativeSize, origin + size);
                    glm::vec2 frac = (mx - mn) / nativeSize;
                    glm::vec2 uv1 = uvMin + (uvMax - uvMin) * frac;
                    DrawRect(transform, mn, mx, tex, uvMin, uv1, tintColor);
                }
            }
            return;
        }

        // Sliced (9-slice): the corners fixed, the edges / centre stretch
        glm::vec4 b = g.BorderPx / g.PPU; // left, bottom, right, top (world)
        // If the borders exceed the total size, shrink them proportionally
        float sx = (b.x + b.z) > size.x ? size.x / (b.x + b.z) : 1.0f;
        float sy = (b.y + b.w) > size.y ? size.y / (b.y + b.w) : 1.0f;
        b.x *= sx; b.z *= sx; b.y *= sy; b.w *= sy;
        const float xs[4] = { origin.x, origin.x + b.x, origin.x + size.x - b.z, origin.x + size.x };
        const float ys[4] = { origin.y, origin.y + b.y, origin.y + size.y - b.w, origin.y + size.y };
        const glm::vec2 duv = uvMax - uvMin;
        const float us[4] = { uvMin.x, uvMin.x + duv.x * (g.BorderPx.x / g.RectPx.z), uvMax.x - duv.x * (g.BorderPx.z / g.RectPx.z), uvMax.x };
        const float vs[4] = { uvMin.y, uvMin.y + duv.y * (g.BorderPx.y / g.RectPx.w), uvMax.y - duv.y * (g.BorderPx.w / g.RectPx.w), uvMax.y };
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 3; ++x)
                if (xs[x + 1] > xs[x] && ys[y + 1] > ys[y])
                    DrawRect(transform, glm::vec2(xs[x], ys[y]), glm::vec2(xs[x + 1], ys[y + 1]), tex,
                             glm::vec2(us[x], vs[y]), glm::vec2(us[x + 1], vs[y + 1]), tintColor);
    }

    void Renderer2D::InitializeSpriteResources(SpriteRendererComponent&) {}

    void Renderer2D::ResetStats()
    {
        s_Data.Stats = Statistics();
    }

    Renderer2D::Statistics Renderer2D::GetStats()
    {
        return s_Data.Stats;
    }

    std::shared_ptr<Texture2D> Renderer2D::GetWhiteTexture()
    {
        return s_Data.WhiteTexture;
    }

    std::shared_ptr<Texture2D> Renderer2D::GetCircleTexture()
    {
        // TODO: create a circle texture
        return s_Data.WhiteTexture;
    }

    void Renderer2D::DrawText(const std::string& text, const glm::vec2& position, float scale, const glm::vec4& color)
    {
        DrawText(text, glm::vec3(position.x, position.y, 0.0f), scale, color);
    }

    void Renderer2D::DrawText(const std::string& text, const glm::vec3& position, float scale, const glm::vec4& color)
    {
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), position);
        DrawText(text, transform, scale, color);
    }

    void Renderer2D::DrawText(const std::string& text, const glm::mat4& transform, float scale, const glm::vec4& color)
    {
        // Text rendering needs a separate system
        // The current Renderer2D structure is sprite-based, not suitable for text
        // TODO: set up a TextRenderer system
        (void)text;
        (void)transform;
        (void)scale;
        (void)color;
    }

    void Renderer2D::DrawSprite9Slice(const glm::mat4& transform, const std::shared_ptr<Texture2D>& texture, float borderSize, const glm::vec4& tintColor, SpriteRendererComponent& sprite)
    {
        (void)sprite;
        if (!texture)
            return;
        const float texW = (float)texture->GetWidth(), texH = (float)texture->GetHeight();
        const float halfW = texW / 200.0f, halfH = texH / 200.0f;
        const float bw = std::min(borderSize / 100.0f, halfW), bh = std::min(borderSize / 100.0f, halfH);
        const float bu = std::min(borderSize / texW, 0.5f), bv = std::min(borderSize / texH, 0.5f);
        const float xs[4] = { -halfW, -halfW + bw, halfW - bw, halfW };
        const float ys[4] = { -halfH, -halfH + bh, halfH - bh, halfH };
        const float us[4] = { 0.0f, bu, 1.0f - bu, 1.0f };
        const float vs[4] = { 0.0f, bv, 1.0f - bv, 1.0f };
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 3; ++x)
                if (xs[x + 1] > xs[x] && ys[y + 1] > ys[y])
                    DrawRect(transform, glm::vec2(xs[x], ys[y]), glm::vec2(xs[x + 1], ys[y + 1]), texture,
                             glm::vec2(us[x], vs[y]), glm::vec2(us[x + 1], vs[y + 1]), tintColor);
        s_Data.Stats.SpriteCount++;
    }
}
