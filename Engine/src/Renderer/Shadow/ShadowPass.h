#pragma once

#include "Core/Base/Base.h"
#include "ShadowMap.h"
#include "Renderer/RHI/Shader.h"
#include "Renderer/RenderSettings.h"
#include "Scene/Components.h"

#include <glm/glm.hpp>
#include <memory>
#include <unordered_map>
#include <vector>

namespace Conqueror
{
    class Mesh;
    class Material;
    class Texture2D;

    class Scene;
    class Entity;

    // Cascaded shadow map for the sun (directional light). The cascades are packed into a single
    // atlas: 1 -> full, 2 -> 2x1, 3-4 -> 2x2.
    class CQ_API ShadowPass
    {
    public:
        static constexpr int kMaxCascades = 4;

        ShadowPass();
        ~ShadowPass() = default;

        void Init();
        void Shutdown();

        // Camera: view/projection + position; the settings are the scene's RenderSettings.Shadows
        void Execute(Scene* scene, const glm::vec3& lightDirection,
                     const glm::mat4& cameraView, const glm::mat4& cameraProj,
                     const glm::vec3& cameraPos, const ShadowSettings& settings);

        // Backward compatibility: works with the default settings
        void Execute(Scene* scene, const DirectionalLightComponent& dirLight,
                     const glm::vec3& lightDirection,
                     const glm::mat4& cameraView = glm::mat4(1.0f),
                     const glm::mat4& cameraProj = glm::mat4(1.0f),
                     const glm::vec3& cameraPos = glm::vec3(0.0f));

        uint32_t GetAtlasTextureID() const;
        // The band before the end of a cascade in which its shadows blend into the next one's, world units (Lighting.glsl CQ_SunShadow)
        static float FadeBand(const ShadowSettings& settings) { return std::max(settings.Distance * 0.06f, 0.5f); }
        std::shared_ptr<ShadowMap> GetDirectionalShadowMap() const { return m_DirectionalShadowMap; }
        const std::vector<glm::mat4>& GetLightSpaceMatrices() const { return m_LightSpaceMatrices; }
        const std::vector<float>& GetCascadeSplits() const { return m_CascadeSplits; }
        const std::vector<float>& GetCascadeTexelWorld() const { return m_CascadeTexelWorld; }
        const std::vector<glm::vec4>& GetCascadeRects() const { return m_CascadeRects; }
        int GetActiveCascadeCount() const { return m_ActiveCascades; }
        bool HasValidData() const { return m_ActiveCascades > 0; }

        // Old API (writes straight into the shader uniforms) - for custom shaders
        void BindShadowMapsToShader(std::shared_ptr<Shader> shader);

        // 355: the editor grid's exact depth pass (Renderer3D::RenderGeometryDepth) uses these depth shaders with the camera's
        // unjittered view-projection (u_LightSpaceMatrix). nullptr if not compiled
        std::shared_ptr<Shader> GetDepthShader() const { return m_DepthShader && m_DepthShader->IsValid() ? m_DepthShader : nullptr; }
        std::shared_ptr<Shader> GetSkinnedDepthShader() const { return m_SkinnedDepthShader && m_SkinnedDepthShader->IsValid() ? m_SkinnedDepthShader : nullptr; }
        std::shared_ptr<Shader> GetInstancedDepthShader() const { return m_InstancedDepthShader && m_InstancedDepthShader->IsValid() ? m_InstancedDepthShader : nullptr; }
        bool CutoutReady() const;
        void DrawCutout(const Mesh& mesh, const glm::mat4& transform, const glm::mat4& lightSpace, Texture2D& albedo,
                        float alphaClip, float alpha, const glm::vec2& uvScale, const glm::vec2& uvOffset, const glm::vec4& wind = glm::vec4(0.0f),
                        const glm::vec4& windParams = glm::vec4(0.0f));

    private:
        void CalculateCascadeSplits(float nearPlane, float farPlane, int count, float lambda);
        void EnsureResolution(int resolution);
        struct ReceiverSlice;

        std::shared_ptr<ShadowMap> m_DirectionalShadowMap;
        std::shared_ptr<Shader> m_DepthShader;
        std::shared_ptr<Shader> m_SkinnedDepthShader;
        std::shared_ptr<Shader> m_InstancedDepthShader;
        std::shared_ptr<Shader> m_CutoutDepthShader;     // alpha-clipped materials (leaves, chain-link fence)

        // The mesh objects each cascade draws this frame, by mesh: several with the same one go in a single instanced call
        struct CasterBatch
        {
            const Mesh* Geometry = nullptr;
            const class ShadowMesh* Shadow = nullptr;   // its positions-only geometry, if there is one
            bool TwoSided = false;
            bool Apart = false;                         // big: each object draws its own groups of triangles instead of one call for all
            uint32_t First = 0;
            std::vector<glm::mat4> Transforms;
        };
        struct CutoutCaster { const Mesh* Geometry; const Material* Surface; glm::mat4 World; };
        struct CasterList
        {
            std::vector<CasterBatch> Batches;   // the first Used ones belong to this frame (the rest keep their memory)
            size_t Used = 0;
            std::unordered_map<uint64_t, uint32_t> Index;
            std::vector<CutoutCaster> Cutouts;
            void Clear() { Used = 0; Index.clear(); Cutouts.clear(); }
        };
        CasterList m_Casters[kMaxCascades];
        // What a cascade's part of the map holds: its matrix and, if nothing in it can change unseen, everything drawn there (the meshes by the number of their content, the
        // world matrices). The same again in the next frame would draw the same depths
        struct DrawnCascade
        {
            glm::mat4 LightSpace{ 0.0f };
            std::vector<uint8_t> Record;
            bool Known = false;   // Record is what the map holds
        };
        DrawnCascade m_Drawn[kMaxCascades];
        int m_DrawnCascades = 0;   // the map's division (0: nothing drawn yet)
        uint32_t m_LostFrames = 0;   // LostFrames::Count() at the last look
        std::shared_ptr<Shader> m_ClearDepthShader;   // one cascade's part of the map back to "nothing" (Direct3D 11 clears only a whole depth texture)
        std::shared_ptr<Shader> m_BatchedDepthShader;
        uint32_t m_CasterBuffer = 0;
        size_t m_CasterCapacity = 0;   // in instances

        std::vector<glm::mat4> m_LightSpaceMatrices;
        std::vector<float> m_CascadeSplits;
        std::vector<float> m_CascadeTexelWorld;
        std::vector<glm::vec4> m_CascadeRects;
        int m_ActiveCascades = 0;
        ShadowSettings m_LastSettings;
    };
}
