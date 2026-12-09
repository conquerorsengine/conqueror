#pragma once

#include "RHI/Texture.h"
#include "Scene/EditorCamera.h"
#include "Scene/SceneCamera.h"

#include <glm/glm.hpp>

#include <functional>

namespace Conqueror
{
    class Shader;

    class Renderer2D
    {
    public:
        static void Init();
        static void Shutdown();

        static void BeginScene(const EditorCamera& camera, bool enableDepthTest = false, bool enableDepthWrite = true);
        static void BeginScene(const SceneCamera& camera, const glm::mat4& transform, bool enableDepthTest = false, bool enableDepthWrite = true);
        // BeginScene with a raw ViewProjection matrix (for Screen-Space UI rendering)
        static void BeginScene(const glm::mat4& viewProjection, bool enableDepthTest = false, bool enableDepthWrite = true);
        static void EndScene();
        static void Flush();
        // -1: the frame setting (linear in the HDR pipeline), 0: sRGB output (UI after
        // post-processing), 1: linear
        static void SetOutputMode(int mode);
        // Pixels below this alpha are not drawn (default 0.01). Raised only in a depth-only pass: so semi-transparent darkening
        // layers do not write depth (274)
        static void SetAlphaClip(float alpha);
        // The 2D light texture (0 = off) and the view origin (gl_FragCoord -> texture pixel)
        static void SetLighting(uint32_t lightTexture, const glm::vec2& viewportOrigin);
        // Are the next draws multiplied by the light (sprite / tile: yes, UI / text: no)
        static void SetLit(bool lit);
        // Sprite Mask interaction: 0 none, 1 visible inside the mask, 2 visible outside
        static void SetMaskInteraction(int mode);

        // Primitives - Textured (a separate render for each sprite)
        static void DrawSprite(const glm::mat4& transform, const std::shared_ptr<Texture2D>& texture, float tilingFactor, const glm::vec4& tintColor, struct SpriteRendererComponent& sprite);
        
        // 9-Slice rendering
        static void DrawSprite9Slice(const glm::mat4& transform, const std::shared_ptr<Texture2D>& texture, float borderSize, const glm::vec4& tintColor, struct SpriteRendererComponent& sprite);

        // ---- Batched drawing primitives
        static void DrawQuad(const glm::mat4& transform, const glm::vec4& color);
        static void DrawQuad(const glm::mat4& transform, const std::shared_ptr<Texture2D>& texture, const glm::vec2& uvMin, const glm::vec2& uvMax,
                             const glm::vec4& tintColor = glm::vec4(1.0f));
        // A local rectangle (min/max) + a transform
        static void DrawRect(const glm::mat4& transform, const glm::vec2& localMin, const glm::vec2& localMax, const std::shared_ptr<Texture2D>& texture,
                             const glm::vec2& uvMin, const glm::vec2& uvMax, const glm::vec4& tintColor);
        // tilingFactor < 0: SDF text mode (the texture alpha is a distance field). uv1: a second per-vertex UV channel (UI
        // Position As UV1), nullptr = 0
        static void DrawQuadCorners(const glm::vec3 positions[4], const glm::vec2 uvs[4], const std::shared_ptr<Texture2D>& texture, const glm::vec4& tintColor,
                                    float tilingFactor = 1.0f, const glm::vec2* uv1 = nullptr);

        // Per-vertex colour (text colour gradients): the same order as positions
        static void DrawQuadCornersColors(const glm::vec3 positions[4], const glm::vec2 uvs[4], const std::shared_ptr<Texture2D>& texture, const glm::vec4 colors[4],
                                          float tilingFactor = 1.0f, const glm::vec2* uv1 = nullptr);

        // A custom shader (Unity Graphic.material, UI Image > Material): the next draws are done with this shader (the
        // previous batch is flushed); nullptr = the default 2D shader. The shader uses the 2D vertex layout (a_Position,
        // a_Color, a_TexCoord, a_TexIndex, a_TilingFactor, a_UV1) and u_ViewProjection, u_Textures[31], u_OutputMode; uniforms
        // writes extra values. BeginScene goes back to the default
        static void SetCustomShader(const std::shared_ptr<Shader>& shader, const std::function<void(Shader&)>& uniforms = {});

        // The texture and UV rectangle the sprite is drawn with (the sheet slice, Sprite Atlas, FlipX/FlipY included); for custom draws
        // like Sprite Skin
        static bool GetSpriteUV(const struct SpriteRendererComponent& sprite, std::shared_ptr<Texture2D>& outTexture, glm::vec2& uvMin, glm::vec2& uvMax);
        // The sprite's bounds in local space (pivot, PPU, sheet slice, draw mode included)
        static bool GetSpriteLocalBounds(const struct SpriteRendererComponent& sprite, glm::vec2& outMin, glm::vec2& outMax);
        // When a texture is assigned (Unity: the sprite import settings): the Pixels Per Unit in the .meta and the texture's single
        // slice (9-slice) are applied
        static void ApplySpriteImport(struct SpriteRendererComponent& sprite);

        // Stats
        struct Statistics
        {
            uint32_t DrawCalls = 0;
            uint32_t SpriteCount = 0;
            uint32_t Vertices = 0;
            uint32_t Triangles = 0;
            uint32_t QuadCount = 0;

            uint32_t GetTotalVertexCount() const { return SpriteCount * 4; }
            uint32_t GetTotalIndexCount() const { return SpriteCount * 6; }
        };

        static void ResetStats();
        static Statistics GetStats();

        // Built-in Textures
        static std::shared_ptr<Texture2D> GetWhiteTexture();
        static std::shared_ptr<Texture2D> GetCircleTexture();

        // Text Rendering
        static void DrawText(const std::string& text, const glm::vec2& position, float scale, const glm::vec4& color);
        static void DrawText(const std::string& text, const glm::vec3& position, float scale, const glm::vec4& color);
        static void DrawText(const std::string& text, const glm::mat4& transform, float scale, const glm::vec4& color);

    private:
        static void InitializeSpriteResources(struct SpriteRendererComponent& sprite);
    };
}
