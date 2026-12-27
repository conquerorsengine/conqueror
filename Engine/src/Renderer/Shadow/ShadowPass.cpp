#include "Scene/MeshRendererMaterial.h"
#include "Renderer/Utilities/Renderer3D/Material.h"
#include "ShadowPass.h"
#include "ShadowMesh.h"
#include "Core/Console/ConsoleVariables.h"
#include "Scene/Scene.h"
#include "Scene/Entity.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "Renderer/Utilities/Renderer3D/Mesh.h"
#include "Renderer/Utilities/Renderer3D/SkinnedMesh.h"
#include "Scene/BlendShapes.h"
#include "Scene/MetaHuman.h"
#include "Renderer/Utilities/Renderer3D/ModelLoader.h"
#include "Renderer/Utilities/Renderer3D/ClusterMesh.h"
#include "Scene/VirtualGeometry.h"
#include "Renderer/Utilities/Renderer3D/ClusterRenderer.h"
#include "Scene/MultiMesh.h"
#include "Renderer/LostFrames.h"
#include "Renderer/PostProcess.h"
#include "Renderer/RHI/RenderCommand.h"
#include "Renderer/TextureSlots.h"
#include "Renderer/RHI/Texture.h"
#include "Renderer/Utilities/Renderer3D/Material.h"
#include "Renderer/Renderer.h"
#include "Core/Logging/Log.h"
#include "Core/ShaderSystem/CQShaderLoader.h"
#include "Scene/TreeCreator.h"

#include <unordered_map>
#include <glad/glad.h>

#include <limits>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Conqueror
{
    // Tree wind (Include/TreeWind.glsl, expanded with CQShaderLoader in Init): the shadow sways with the tree
    // too
    static const char* s_DepthVertexSrc = R"(
        #version 450 core
        #include "Include/TreeWind.glsl"
        layout(location = 0) in vec3 a_Position;
        layout(location = 4) in vec2 a_TexCoord2;
        uniform mat4 u_LightSpaceMatrix;
        uniform mat4 u_Transform;
        void main()
        {
            vec4 world = u_Transform * vec4(a_Position, 1.0);
            if (u_TreeWindParams.y > 0.5)
                world.xyz += TreeWindOffset(world.xyz, u_Transform[3].xyz, a_TexCoord2, u_TreeWindParams.x);
            gl_Position = u_LightSpaceMatrix * world;
        }
    )";

    // MultiMesh instances: the local instance matrix in attributes 8..11
    static const char* s_InstancedDepthVertexSrc = R"(
        #version 450 core
        layout(location = 0) in vec3 a_Position;
        layout(location = 8) in vec4 a_Instance0;
        layout(location = 9) in vec4 a_Instance1;
        layout(location = 10) in vec4 a_Instance2;
        layout(location = 11) in vec4 a_Instance3;
        uniform mat4 u_LightSpaceMatrix;
        uniform mat4 u_Transform;
        void main()
        {
            gl_Position = u_LightSpaceMatrix * u_Transform * mat4(a_Instance0, a_Instance1, a_Instance2, a_Instance3) * vec4(a_Position, 1.0);
        }
    )";

    // Objects with the same mesh in one call: the world matrix of each in attributes 8..11 (the same arithmetic as s_DepthVertexSrc, so the same depth)
    static const char* s_BatchedDepthVertexSrc = R"(
        #version 450 core
        layout(location = 0) in vec3 a_Position;
        layout(location = 8) in vec4 a_Instance0;
        layout(location = 9) in vec4 a_Instance1;
        layout(location = 10) in vec4 a_Instance2;
        layout(location = 11) in vec4 a_Instance3;
        uniform mat4 u_LightSpaceMatrix;
        void main()
        {
            vec4 world = mat4(a_Instance0, a_Instance1, a_Instance2, a_Instance3) * vec4(a_Position, 1.0);
            gl_Position = u_LightSpaceMatrix * world;
        }
    )";

    // The same palette / blend shape reads as Skinning.glsl (here instead of #include, since it is a
    // source string)
    static const char* s_SkinnedDepthVertexSrc = R"(
        #version 450 core
        layout(location = 0) in vec3 a_Position;
        layout(location = 4) in ivec4 a_BoneIDs;
        layout(location = 5) in vec4 a_BoneWeights;
        uniform mat4 u_LightSpaceMatrix;
        uniform mat4 u_Transform;
        uniform mat4 u_BoneTransforms[128];
        uniform int u_BoneTexture = 0;
        uniform int u_BoneCount = 0;
        uniform sampler2D u_BonePalette;
        uniform int u_HasMorph = 0;
        uniform sampler2D u_MorphDeltas;
        mat4 Bone(int id)
        {
            if (u_BoneTexture == 1)
            {
                int t = id * 4;
                ivec2 p = ivec2(t % 1024, t / 1024);
                return mat4(texelFetch(u_BonePalette, p, 0), texelFetch(u_BonePalette, p + ivec2(1, 0), 0),
                            texelFetch(u_BonePalette, p + ivec2(2, 0), 0), texelFetch(u_BonePalette, p + ivec2(3, 0), 0));
            }
            return u_BoneTransforms[id];
        }
        void main()
        {
            int limit = u_BoneTexture == 1 ? u_BoneCount : 128;
            mat4 skin = mat4(0.0);
            float total = 0.0;
            for (int i = 0; i < 4; ++i)
            {
                float w = a_BoneWeights[i];
                int b = a_BoneIDs[i];
                if (w <= 0.0 || b < 0 || b >= limit) continue;
                skin += Bone(b) * w;
                total += w;
            }
            skin = total < 1e-5 ? mat4(1.0) : skin / total;
            vec3 position = a_Position;
            if (u_HasMorph == 1)
            {
                int t = gl_VertexID * 2;
                position += texelFetch(u_MorphDeltas, ivec2(t % 1024, t / 1024), 0).xyz;
            }
            gl_Position = u_LightSpaceMatrix * u_Transform * skin * vec4(position, 1.0);
        }
    )";

    // A triangle over the whole viewport at the far end
    static const char* s_ClearDepthVertexSrc = R"(
        #version 450 core
        void main()
        {
            gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 1.0, 1.0);
        }
    )";

    static const char* s_DepthFragmentSrc = R"(
        #version 450 core
        void main() { }
    )";

    // Alpha-cutout (Cutout) surfaces: leaf cards, wire mesh, perforated plates cast holes in the shadow too
    static const char* s_CutoutDepthVertexSrc = R"(
        #version 450 core
        #include "Include/TreeWind.glsl"
        layout(location = 0) in vec3 a_Position;
        layout(location = 3) in vec2 a_TexCoord;
        layout(location = 4) in vec2 a_TexCoord2;
        uniform mat4 u_LightSpaceMatrix;
        uniform mat4 u_Transform;
        uniform vec2 u_UVScale;
        uniform vec2 u_UVOffset;
        out vec2 v_UV;
        void main()
        {
            v_UV = a_TexCoord * u_UVScale + u_UVOffset;
            vec4 world = u_Transform * vec4(a_Position, 1.0);
            if (u_TreeWindParams.y > 0.5)
                world.xyz += TreeWindOffset(world.xyz, u_Transform[3].xyz, a_TexCoord2, u_TreeWindParams.x);
            gl_Position = u_LightSpaceMatrix * world;
        }
    )";

    static const char* s_CutoutDepthFragmentSrc = R"(
        #version 450 core
        in vec2 v_UV;
        uniform sampler2D u_AlbedoMap;
        uniform float u_AlphaClip;
        uniform float u_Alpha;
        void main()
        {
            if (texture(u_AlbedoMap, v_UV).a * u_Alpha < u_AlphaClip)
                discard;
        }
    )";

    ShadowPass::ShadowPass()
    {
    }

    bool ShadowPass::CutoutReady() const
    {
        return m_CutoutDepthShader && m_CutoutDepthShader->IsValid();
    }

    void ShadowPass::DrawCutout(const Mesh& mesh, const glm::mat4& transform, const glm::mat4& lightSpace, Texture2D& albedo,
                                float alphaClip, float alpha, const glm::vec2& uvScale, const glm::vec2& uvOffset, const glm::vec4& wind,
                                const glm::vec4& windParams)
    {
        m_CutoutDepthShader->Bind();
        m_CutoutDepthShader->SetFloat4("u_TreeWind", wind);
        m_CutoutDepthShader->SetFloat4("u_TreeWindParams", windParams);
        m_CutoutDepthShader->SetMat4("u_LightSpaceMatrix", lightSpace);
        m_CutoutDepthShader->SetMat4("u_Transform", transform);
        m_CutoutDepthShader->SetFloat2("u_UVScale", uvScale);
        m_CutoutDepthShader->SetFloat2("u_UVOffset", uvOffset);
        m_CutoutDepthShader->SetFloat("u_AlphaClip", alphaClip);
        m_CutoutDepthShader->SetFloat("u_Alpha", alpha);
        albedo.Bind(0);
        m_CutoutDepthShader->SetInt("u_AlbedoMap", 0);
        RenderCommand::DrawIndexed(mesh.GetVertexArray(), mesh.GetIndexCount());
    }

    // Where the pixels that read one cascade can lie (Lighting.glsl CQ_SunShadow, VolumetricFog.cqsh): the slice of the view between two splits, as seen from the
    // light. The cascade's square covers the sphere around that slice, four and more times as much: a car next to the camera was drawn into every cascade although
    // only the first one shows its shadow. A caster whose shadow cannot touch the slice changes no pixel
    struct ShadowPass::ReceiverSlice
    {
        glm::mat4 View{ 1.0f };          // world -> light (looks along -z)
        glm::vec3 Edges[8];              // outline of the slice: outward normal, distance
        int EdgeCount = 0;               // 0: not known, everything may be seen
        glm::vec2 Min{ 0.0f }, Max{ 0.0f };
        float Farthest = 0.0f;           // depth of the last point a shadow can fall on

        ReceiverSlice() = default;
        ReceiverSlice(const glm::mat4& view, const glm::vec3 (&corners)[8], float margin) : View(view)
        {
            glm::vec2 p[8];
            Farthest = -std::numeric_limits<float>::infinity();
            for (int k = 0; k < 8; ++k)
            {
                const glm::vec3 c = glm::vec3(view * glm::vec4(corners[k], 1.0f));
                if (!std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z))
                    return;
                p[k] = glm::vec2(c);
                Farthest = std::max(Farthest, -c.z + margin);
            }
            // The convex outline (Andrew's monotone chain, counter-clockwise)
            std::sort(p, p + 8, [](const glm::vec2& a, const glm::vec2& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
            Min = glm::vec2(p[0].x, p[0].y);
            Max = Min;
            glm::vec2 hull[17];
            int n = 0;
            auto turn = [](const glm::vec2& a, const glm::vec2& b, const glm::vec2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
            for (int k = 0; k < 8; ++k)
            {
                Min = glm::min(Min, p[k]);
                Max = glm::max(Max, p[k]);
                while (n >= 2 && turn(hull[n - 2], hull[n - 1], p[k]) <= 0.0f) --n;
                hull[n++] = p[k];
            }
            for (int k = 6, lower = n + 1; k >= 0; --k)
            {
                while (n >= lower && turn(hull[n - 2], hull[n - 1], p[k]) <= 0.0f) --n;
                hull[n++] = p[k];
            }
            --n;    // the first point again
            Min -= margin;
            Max += margin;
            if (n < 3)
                return;
            for (int k = 0; k < n; ++k)
            {
                const glm::vec2 d = hull[(k + 1) % n] - hull[k];
                const float length = glm::length(d);
                if (!(length > 1e-6f))
                    continue;
                const glm::vec2 normal(d.y / length, -d.x / length);
                Edges[EdgeCount++] = glm::vec3(normal, glm::dot(normal, hull[k]) + margin);
            }
        }

        bool Misses(const glm::mat4& world, const glm::vec3& center, const glm::vec3& extents) const
        {
            if (EdgeCount == 0)
                return false;
            const glm::mat4 m = View * world;
            const glm::vec3 c = glm::vec3(m * glm::vec4(center, 1.0f));
            const glm::vec3 e = glm::abs(glm::vec3(m[0])) * extents.x + glm::abs(glm::vec3(m[1])) * extents.y + glm::abs(glm::vec3(m[2])) * extents.z;
            if (c.x - e.x > Max.x || c.x + e.x < Min.x || c.y - e.y > Max.y || c.y + e.y < Min.y || -c.z - e.z > Farthest)
                return true;
            for (int k = 0; k < EdgeCount; ++k)
                if (Edges[k].x * c.x + Edges[k].y * c.y - std::abs(Edges[k].x) * e.x - std::abs(Edges[k].y) * e.y > Edges[k].z)
                    return true;
            return false;
        }
    };

    void ShadowPass::Init()
    {
        m_DirectionalShadowMap = ShadowMap::Create(4096, 4096);
        // #include "Include/TreeWind.glsl" is expanded (string sources do not resolve includes)
        const std::string depthVertex = CQShaderLoader::LoadFromString(s_DepthVertexSrc).Source;
        const std::string cutoutVertex = CQShaderLoader::LoadFromString(s_CutoutDepthVertexSrc).Source;
        m_DepthShader = Shader::Create("ShadowDepthShader", depthVertex, s_DepthFragmentSrc);
        m_SkinnedDepthShader = Shader::Create("ShadowDepthSkinnedShader", s_SkinnedDepthVertexSrc, s_DepthFragmentSrc);
        m_InstancedDepthShader = Shader::Create("ShadowDepthInstancedShader", s_InstancedDepthVertexSrc, s_DepthFragmentSrc);
        m_BatchedDepthShader = Shader::Create("ShadowDepthBatchedShader", s_BatchedDepthVertexSrc, s_DepthFragmentSrc);
        m_ClearDepthShader = Shader::Create("ShadowClearDepthShader", s_ClearDepthVertexSrc, s_DepthFragmentSrc);
        m_CutoutDepthShader = Shader::Create("ShadowDepthCutoutShader", cutoutVertex, s_CutoutDepthFragmentSrc);
        m_LightSpaceMatrices.assign(kMaxCascades, glm::mat4(1.0f));
        m_CascadeSplits.assign(kMaxCascades, 0.0f);
        m_CascadeTexelWorld.assign(kMaxCascades, 0.05f);
        m_CascadeRects.assign(kMaxCascades, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f));
    }

    void ShadowPass::Shutdown()
    {
        m_DirectionalShadowMap.reset();
        m_DepthShader.reset();
        m_SkinnedDepthShader.reset();
        m_InstancedDepthShader.reset();
        m_BatchedDepthShader.reset();
        m_ClearDepthShader.reset();
        m_DrawnCascades = 0;
        if (m_CasterBuffer)
            glDeleteBuffers(1, &m_CasterBuffer);
        m_CasterBuffer = 0;
        m_CasterCapacity = 0;
        m_CutoutDepthShader.reset();
        ShadowMesh::Shutdown();
        m_LightSpaceMatrices.clear();
        m_CascadeSplits.clear();
        m_CascadeTexelWorld.clear();
        m_CascadeRects.clear();
        m_ActiveCascades = 0;
    }

    uint32_t ShadowPass::GetAtlasTextureID() const
    {
        return m_DirectionalShadowMap ? m_DirectionalShadowMap->GetDepthTextureID() : 0;
    }

    void ShadowPass::EnsureResolution(int resolution)
    {
        resolution = std::clamp(resolution, 512, 8192);
        if (!m_DirectionalShadowMap || (int)m_DirectionalShadowMap->GetWidth() != resolution)
        {
            m_DirectionalShadowMap = ShadowMap::Create((uint32_t)resolution, (uint32_t)resolution);
            m_DrawnCascades = 0;
        }
    }

    void ShadowPass::Execute(Scene* scene, const DirectionalLightComponent& dirLight,
                              const glm::vec3& lightDirection,
                              const glm::mat4& cameraView, const glm::mat4& cameraProj,
                              const glm::vec3& cameraPos)
    {
        ShadowSettings settings;
        settings.Enabled = dirLight.CastShadows;
        Execute(scene, lightDirection, cameraView, cameraProj, cameraPos, settings);
    }

    void ShadowPass::Execute(Scene* scene, const glm::vec3& lightDirection,
                             const glm::mat4& cameraView, const glm::mat4& cameraProj,
                             const glm::vec3& cameraPos, const ShadowSettings& settings)
    {
        m_ActiveCascades = 0;
        if (!scene || !m_DepthShader || !m_DepthShader->IsValid() || !settings.Enabled)
            return;
        if (glm::dot(lightDirection, lightDirection) < 1e-8f)
            return;

        m_LastSettings = settings;
        EnsureResolution(settings.Resolution);

        const int cascades = std::clamp(settings.CascadeCount, 1, kMaxCascades);
        const float shadowFar = std::max(settings.Distance, 1.0f);
        const float shadowNear = 0.1f;
        CalculateCascadeSplits(shadowNear, shadowFar, cascades, settings.CascadeSplitLambda);

        // Atlas layout
        const int cols = cascades == 1 ? 1 : 2;
        const int rows = cascades <= 2 ? 1 : 2;
        const uint32_t atlas = m_DirectionalShadowMap->GetWidth();
        const uint32_t tileW = atlas / cols;
        const uint32_t tileH = atlas / rows;

        const glm::vec3 lightDir = glm::normalize(lightDirection);
        // If the light is almost vertical change the 'up' vector (so lookAt does not produce NaN)
        const glm::vec3 up = std::abs(lightDir.y) > 0.99f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);

        // The positions-only geometry of a mesh (ShadowMesh.h): the same depths from fewer vertices, without the triangles turned away from the light
        const bool shadowMeshes = ConsoleSystem::Overrides().ShadowMeshes != 0;
        if (shadowMeshes)
            ShadowMesh::Update();
        else
            ShadowMesh::Shutdown();
        const auto shadowMeshOf = [&](const Mesh& mesh) { return shadowMeshes ? ShadowMesh::Find(mesh) : nullptr; };

        const glm::mat4 invCamVP = glm::inverse(cameraProj * cameraView);
        glm::vec3 worldNear[4], worldFar[4];
        const glm::vec2 ndc[4] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
        for (int k = 0; k < 4; ++k)
        {
            glm::vec4 n = invCamVP * glm::vec4(ndc[k], -1.0f, 1.0f);
            glm::vec4 f = invCamVP * glm::vec4(ndc[k], 1.0f, 1.0f);
            worldNear[k] = glm::vec3(n) / n.w;
            worldFar[k] = glm::vec3(f) / f.w;
        }
        // Rescale the camera rays by the shadow distance (only the direction is used)
        glm::vec3 camForward = -glm::vec3(glm::inverse(cameraView)[2]);
        glm::vec3 rayDir[4];
        for (int k = 0; k < 4; ++k)
        {
            glm::vec3 d = worldFar[k] - worldNear[k];
            float along = glm::dot(d, camForward);
            rayDir[k] = std::abs(along) > 1e-5f ? d / along : glm::normalize(d); // unit on the forward axis
        }

        auto& registry = scene->m_Registry;

        // Cascade culling: each cascade draws only the shadow casters inside its own light volume (the GPU would clip them
        // anyway; here no draw call is made at all). The pose box of skinned models is expensive: computed once per frame.
        const bool cull = Renderer3D::GetFrustumCulling();
        glm::vec4 cascadePlanes[kMaxCascades][6];
        ReceiverSlice slices[kMaxCascades];
        // The cascades a mesh can be seen in, one bit each. swaying: the wind moves its vertices out of its bounds
        auto cascadesOf = [&](const Mesh& mesh, const glm::mat4& world, bool swaying = false) {
            const uint32_t every = (1u << cascades) - 1u;
            if (!cull || !(mesh.GetBoundsRadius() > 0.0f))
                return every;
            glm::vec3 c, e;
            Renderer3D::TransformBox(world, mesh.GetBoundsCenter(), mesh.GetBoundsExtents(), c, e);
            uint32_t seen = 0;
            for (int i = 0; i < cascades; ++i)
                if (Renderer3D::BoxInFrustum(cascadePlanes[i], c, e) && (swaying || !slices[i].Misses(world, mesh.GetBoundsCenter(), mesh.GetBoundsExtents())))
                    seen |= 1u << i;
            return seen;
        };

        for (CasterList& list : m_Casters)
            list.Clear();
        for (int i = 0; i < cascades; ++i)
        {
            float splitNear = (i == 0) ? shadowNear : m_CascadeSplits[i - 1];
            float splitFar = m_CascadeSplits[i];

            glm::vec3 corners[8];
            for (int k = 0; k < 4; ++k)
            {
                corners[k] = cameraPos + rayDir[k] * splitNear;
                corners[k + 4] = cameraPos + rayDir[k] * splitFar;
            }

            // A stable bounding sphere (the shadow does not swim while the camera turns)
            glm::vec3 center(0.0f);
            for (auto& c : corners) center += c;
            center /= 8.0f;
            float radius = 0.0f;
            for (auto& c : corners) radius = std::max(radius, glm::length(c - center));
            radius = std::ceil(radius * 16.0f) / 16.0f;
            radius = std::max(radius, 1.0f);

            const float texelSize = (radius * 2.0f) / (float)tileW;
            m_CascadeTexelWorld[i] = texelSize;

            // Snap the centre to the texel grid. The grid must be tied to the world origin, in a light space that
            // only rotates: in a view built around the centre the centre always falls on (0,0) and the rounding
            // does nothing (the shadow edges shimmer every time the camera moves).
            const glm::mat4 lightRot = glm::lookAt(glm::vec3(0.0f), lightDir, up);
            glm::vec4 centerLS = lightRot * glm::vec4(center, 1.0f);
            centerLS.x = std::floor(centerLS.x / texelSize + 0.5f) * texelSize;
            centerLS.y = std::floor(centerLS.y / texelSize + 0.5f) * texelSize;
            center = glm::vec3(glm::inverse(lightRot) * centerLS);

            // A wide z range so tall mountains / buildings behind the camera also cast shadows
            const float zBack = radius * 6.0f;
            glm::mat4 lightView = glm::lookAt(center - lightDir * zBack, center, up);
            glm::mat4 lightProjection = glm::ortho(-radius, radius, -radius, radius, 0.0f, zBack + radius * 2.0f);
            m_LightSpaceMatrices[i] = lightProjection * lightView;

            const int col = i % cols;
            const int row = i / cols;
            m_CascadeRects[i] = glm::vec4((float)col / cols, (float)row / rows, 1.0f / cols, 1.0f / rows);
            Renderer3D::ExtractFrustum(m_LightSpaceMatrices[i], cascadePlanes[i]);
            if (cameraProj[3][3] == 0.0f)   // perspective
            {
                // The pixels of the cascade before blend into this one near its end; 2 % more on every side for the jitter of the picture and of the fog. The
                // margin: what the filter reaches (14 texels times 1.24, the longest arm of its disk, Lighting.glsl) and the shift along the normal
                const float from = i == 0 ? 0.0f : std::max(splitNear - FadeBand(settings) * 1.01f, 0.0f), to = splitFar * 1.001f;
                const float softness = std::max(settings.Softness, 0.25f);
                const float margin = (17.5f * softness + 3.0f) * texelSize + std::max(settings.NormalBias, texelSize);
                const glm::vec3 middle = (rayDir[0] + rayDir[1] + rayDir[2] + rayDir[3]) * 0.25f;
                glm::vec3 receivers[8];
                for (int k = 0; k < 4; ++k)
                {
                    const glm::vec3 ray = middle + (rayDir[k] - middle) * 1.02f;
                    receivers[k] = cameraPos + ray * from;
                    receivers[k + 4] = cameraPos + ray * to;
                }
                slices[i] = ReceiverSlice(lightView, receivers, margin);
            }
        }

        // What casts a shadow. One walk for all the cascades: whether an object is active, its material and its level of detail are the same in each of them
        struct ModelCaster
        {
            entt::entity Object;
            const TransformComponent* Transform;
            const Model* Geometry;
            bool Skinned = false, Windy = false, OnGpu = false;
            const std::vector<glm::mat4>* Bones = nullptr;   // skinned: its pose
            uint32_t Cascades = 0;                            // skinned: the ones it can be seen in
            glm::vec4 Wind{ 0.0f };
            glm::vec2 WindParams{ 0.0f };
            uint32_t First = 0, Count = 0;   // its meshes in s_ModelMeshes
            uint32_t Shadows = 0;            // how many of them have a shadow mesh, in the cascade being drawn
        };
        struct ModelMesh
        {
            const Mesh* Geometry = nullptr;
            const Material* Cutout = nullptr;
            uint32_t Cascades = 0;
            bool Asked = false;                   // for its shadow mesh: once, not again in every cascade
            const ShadowMesh* Shadow = nullptr;
            ShadowMesh::Known Facing;
        };
        static thread_local std::vector<ModelCaster> s_Models;
        static thread_local std::vector<ModelMesh> s_ModelMeshes;
        s_Models.clear();
        s_ModelMeshes.clear();
        const std::shared_ptr<Mesh> cube = Renderer3D::GetCubeMesh(), sphere = Renderer3D::GetSphereMesh(), plane = Renderer3D::GetPlaneMesh(), cylinder = Renderer3D::GetCylinderMesh();
        uint64_t lastKey[kMaxCascades] = {};
        uint32_t lastBatch[kMaxCascades] = {};
        // The cascades in which something is drawn that can change without a trace in the record below (a pose, the wind, a texture with holes)
        const uint32_t every = (1u << cascades) - 1u;
        uint32_t unsure = ClusterRenderer::CastsShadows() ? every : 0u;
        const auto view = registry.view<TransformComponent, MeshRendererComponent>();
        for (auto entity : view)
        {
            const auto [transform, meshRenderer] = view.get<TransformComponent, MeshRendererComponent>(entity);
            if (!meshRenderer.CastShadows || (meshRenderer.IsModel() && !meshRenderer.ModelData) || !scene->IsEntityActive(entity))
                continue;
            if (const Model* model = meshRenderer.ModelData.get())
            {
                ModelCaster caster{ entity, &transform, model };
                caster.Skinned = model->IsSkinned && model->SkeletonData && !model->SkinnedMeshes.empty() && m_SkinnedDepthShader && m_SkinnedDepthShader->IsValid();
                if (!caster.Skinned)
                {
                    // A Tree Creator tree in the wind: its shadow with the same sway
                    caster.Windy = TreeCreator::WindFor(*scene, entity, caster.Wind, caster.WindParams);
                    // Virtual Geometry: the objects on the GPU-driven path are drawn in batches below
                    caster.OnGpu = ClusterRenderer::Handles((uint32_t)entity);
                    caster.First = (uint32_t)s_ModelMeshes.size();
                    for (size_t mi = 0; mi < model->Meshes.size() && !caster.OnGpu; ++mi)
                    {
                        const Mesh* mesh = model->Meshes[mi].get();
                        const uint32_t seen = mesh ? cascadesOf(*mesh, transform.WorldTransform, caster.Windy) : 0u;
                        if (!seen)
                            continue;
                        // The shadow uses the automatic LOD too (a cheap depth draw)
                        const Mesh* lod = mesh->HasLODs() ? mesh->GetLOD(Renderer3D::SelectMeshLOD(*mesh, transform.WorldTransform)) : mesh;
                        const Material* mat = mi < model->Materials.size() ? model->Materials[mi].get() : nullptr;
                        ModelMesh& part = s_ModelMeshes.emplace_back();
                        part.Geometry = lod;
                        part.Cutout = mat && mat->Rendering == Material::RenderMode::Cutout && mat->AlbedoMap && CutoutReady() ? mat : nullptr;
                        part.Cascades = seen;
                    }
                    caster.Count = (uint32_t)s_ModelMeshes.size() - caster.First;
                    for (uint32_t m = caster.First; m < caster.First + caster.Count; ++m)
                        if (caster.Windy || s_ModelMeshes[m].Cutout)
                            unsure |= s_ModelMeshes[m].Cascades;
                    // (its clusters are chosen by the camera's distance)
                    if (const auto* vg = registry.try_get<VirtualGeometryComponent>(entity); vg && vg->Enabled && !caster.OnGpu)
                        unsure = every;
                }
                else
                {
                    if (const auto* lp = registry.try_get<LeaderPoseComponent>(entity); lp && !lp->BoneMatrices.empty())
                        caster.Bones = &lp->BoneMatrices;
                    else if (const auto* animator = registry.try_get<AnimatorComponent>(entity))
                        caster.Bones = &animator->BoneMatricesGPU;
                    else if (const auto* animation = registry.try_get<AnimationComponent>(entity))
                        caster.Bones = &animation->BoneMatricesGPU;
                    caster.Cascades = every;
                    if (cull)
                    {
                        // The same palette as the upload below: the current bones or 128 identity matrices
                        const uint32_t boneCount = model->SkeletonData->GetBoneCount();
                        const bool posed = caster.Bones && caster.Bones->size() >= boneCount && boneCount > 0;
                        glm::vec3 c, e, center, extents;
                        if (Renderer3D::SkinnedModelBounds(*model, posed ? caster.Bones->data() : nullptr, posed ? boneCount : 0u, posed ? boneCount : 128u, c, e))
                        {
                            Renderer3D::TransformBox(transform.WorldTransform, c, e, center, extents);
                            for (int i = 0; i < cascades; ++i)
                                if (!Renderer3D::BoxInFrustum(cascadePlanes[i], center, extents) || slices[i].Misses(glm::mat4(1.0f), center, extents))
                                    caster.Cascades &= ~(1u << i);
                        }
                    }
                    unsure |= caster.Cascades;
                }
                s_Models.push_back(caster);
            }
            if (meshRenderer.IsModel())
                continue;
            // Mostly transparent surfaces (glass) do not block light
            const Material& mat = MeshRendererMaterial::Shared(meshRenderer);
            if (mat.Rendering == Material::RenderMode::Transparent && mat.Opacity < 0.5f)
                continue;

            // If there is a procedural mesh (cloth, Spline Extrude ...) it is used as in drawing;
            // otherwise the primitive mesh
            const Mesh* mesh = meshRenderer.CustomMesh.get();
            if (!mesh)
            {
                switch (meshRenderer.Type)
                {
                    case MeshType::Sphere:   mesh = sphere.get(); break;
                    case MeshType::Plane:    mesh = plane.get(); break;
                    case MeshType::Cylinder: mesh = cylinder.get(); break;
                    default:                 mesh = cube.get(); break;
                }
            }
            const uint32_t seen = mesh ? cascadesOf(*mesh, transform.WorldTransform) : 0u;
            if (!seen)
                continue;
            // Planes and procedural surfaces (single-layer like cloth) may be single-sided; so back-face culling
            // does not erase them from the shadow
            const bool twoSided = meshRenderer.CustomMesh || meshRenderer.Type == MeshType::Plane;
            const Mesh* lod = mesh->HasLODs() ? mesh->GetLOD(Renderer3D::SelectMeshLOD(*mesh, transform.WorldTransform)) : mesh;
            // An alpha-cutout texture (object UVs): holes are holes in the shadow too (a full shadow with
            // world-aligned UVs)
            const bool cutout = mat.Rendering == Material::RenderMode::Cutout && mat.AlbedoMap && !mat.WorldAligned && CutoutReady();
            const uint64_t key = ((uint64_t)(uintptr_t)lod << 1) | (twoSided ? 1u : 0u);
            for (int i = 0; i < cascades; ++i)
            {
                if (!(seen & (1u << i)))
                    continue;
                CasterList& casters = m_Casters[i];
                if (cutout)
                {
                    casters.Cutouts.push_back({ lod, &mat, transform.WorldTransform });
                    continue;
                }
                if (lastKey[i] != key)   // (objects with the same mesh often follow each other)
                {
                    const auto [it, added] = casters.Index.try_emplace(key, (uint32_t)casters.Used);
                    if (added)
                    {
                        if (casters.Used == casters.Batches.size())
                            casters.Batches.emplace_back();
                        CasterBatch& fresh = casters.Batches[casters.Used++];
                        fresh.Geometry = lod;
                        fresh.TwoSided = twoSided;
                        fresh.Transforms.clear();
                    }
                    lastKey[i] = key;
                    lastBatch[i] = it->second;
                }
                casters.Batches[lastBatch[i]].Transforms.push_back(transform.WorldTransform);
            }
        }
        for (int i = 0; i < cascades; ++i)
            if (!m_Casters[i].Cutouts.empty())
                unsure |= 1u << i;
        // Liste 1 item 14: a cascade that would come out as in the last frame is not drawn again: while the camera stands still (the editor's viewport most of the time) every
        // cascade was drawn in every frame, a third of the frame in a scene of large meshes. Compared is everything that is drawn, not a sum of it; while the camera moves this
        // costs one comparison of the matrix
        uint32_t redraw = every;
        const bool reuse = ConsoleSystem::Overrides().ShadowReuse != 0;
        if (const uint32_t lost = LostFrames::Count(); lost != m_LostFrames)
        {
            // A frame the graphics card did not finish may have been the one that drew them
            m_LostFrames = lost;
            m_DrawnCascades = 0;
        }
        if (m_DrawnCascades != cascades || !reuse)
            for (DrawnCascade& drawn : m_Drawn)
                drawn = DrawnCascade{};
        m_DrawnCascades = cascades;
        for (int i = 0; i < cascades && reuse; ++i)
        {
            DrawnCascade& drawn = m_Drawn[i];
            const bool stands = drawn.LightSpace == m_LightSpaceMatrices[i];
            drawn.LightSpace = m_LightSpaceMatrices[i];
            if (!stands || (unsure & (1u << i)))
            {
                drawn.Known = false;
                continue;
            }
            static thread_local std::vector<uint8_t> s_Record;
            s_Record.clear();
            const auto putBytes = [](const void* data, size_t size) { s_Record.insert(s_Record.end(), (const uint8_t*)data, (const uint8_t*)data + size); };
            const auto put = [&](uint64_t value) { putBytes(&value, sizeof(value)); };
            put(m_Casters[i].Used);
            for (size_t b = 0; b < m_Casters[i].Used; ++b)
            {
                const CasterBatch& batch = m_Casters[i].Batches[b];
                put(batch.Geometry->GetContentId());
                put(((uint64_t)batch.Transforms.size() << 1) | (batch.TwoSided ? 1u : 0u));
                putBytes(batch.Transforms.data(), batch.Transforms.size() * sizeof(glm::mat4));
            }
            for (const ModelCaster& caster : s_Models)
                for (uint32_t m = caster.First; m < caster.First + caster.Count; ++m)
                    if (s_ModelMeshes[m].Cascades & (1u << i))
                    {
                        put(s_ModelMeshes[m].Geometry->GetContentId());
                        putBytes(&caster.Transform->WorldTransform, sizeof(glm::mat4));
                    }
            const auto terrains = registry.view<TransformComponent, TerrainComponent>();
            for (auto entity : terrains)
            {
                const auto [transform, terrain] = terrains.get<TransformComponent, TerrainComponent>(entity);
                if (!terrain.CastShadows || !terrain.RuntimeMesh || !scene->IsEntityActive(entity))
                    continue;
                put(terrain.RuntimeMesh->GetContentId());
                putBytes(&transform.WorldTransform, sizeof(glm::mat4));
            }
            MultiMesh::ForEachShadowBatch(*scene, cull ? cascadePlanes[i] : nullptr, [&](const Mesh& mesh, const glm::mat4& world, uint32_t, uint32_t first, uint32_t count,
                                                                                         bool doubleSided, uint64_t version) {
                put(mesh.GetContentId());
                put(version);
                put(((uint64_t)first << 32) | count);
                put(doubleSided ? 1u : 0u);
                putBytes(&world, sizeof(glm::mat4));
            });
            if (drawn.Known && drawn.Record == s_Record)
                redraw &= ~(1u << i);
            drawn.Record.swap(s_Record);
            drawn.Known = true;
        }
        m_ActiveCascades = cascades;
        if (!redraw)
        {
            Renderer::GetStats().ShadowCascadesKept += (uint32_t)cascades;
            return;
        }

        GLint prevViewport[4];
        GLint prevFBO;
        glGetIntegerv(GL_VIEWPORT, prevViewport);
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFBO);
        GLboolean cullWasEnabled = glIsEnabled(GL_CULL_FACE);
        GLint prevCullMode = GL_BACK;
        glGetIntegerv(GL_CULL_FACE_MODE, &prevCullMode);

        m_DirectionalShadowMap->Bind();
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        if (redraw != every && (!m_ClearDepthShader || !m_ClearDepthShader->IsValid()))
            redraw = every;
        if (redraw == every)
        {
            glViewport(0, 0, atlas, atlas);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        else
        {
            GLint prevDepthFunc = GL_LESS;
            glGetIntegerv(GL_DEPTH_FUNC, &prevDepthFunc);
            glDepthFunc(GL_ALWAYS);
            glDisable(GL_CULL_FACE);
            m_ClearDepthShader->Bind();
            for (int i = 0; i < cascades; ++i)
                if (redraw & (1u << i))
                {
                    glViewport((i % cols) * tileW, (i / cols) * tileH, tileW, tileH);
                    PostProcess::DrawWithoutBuffers(3);
                }
            glDepthFunc((GLenum)prevDepthFunc);
        }
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        // Suppress acne on slanted surfaces
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.5f, 2.0f);

        // The matrices of every cascade's repeated meshes in one buffer, written once per frame. A scene of many small objects made one call and one
        // constant buffer write per object and cascade: most of the CPU time of the shadows on a slow laptop
        const bool batching = m_BatchedDepthShader && m_BatchedDepthShader->IsValid();
        for (int i = 0; i < cascades; ++i)
            for (size_t b = 0; b < m_Casters[i].Used && (redraw & (1u << i)); ++b)
            {
                CasterBatch& batch = m_Casters[i].Batches[b];
                batch.Shadow = shadowMeshOf(*batch.Geometry);
                batch.Apart = batch.Shadow && !batch.TwoSided && batch.Shadow->GetTriangleCount() >= 8192 && batch.Transforms.size() <= 32;
            }
        if (batching)
        {
            struct Record { glm::mat4 World; glm::vec4 Unused; };   // (the layout of Renderer3D::BindInstanceAttributes)
            static thread_local std::vector<Record> s_Records;
            s_Records.clear();
            for (int i = 0; i < cascades; ++i)
                for (size_t b = 0; b < m_Casters[i].Used && (redraw & (1u << i)); ++b)
                {
                    CasterBatch& batch = m_Casters[i].Batches[b];
                    batch.First = (uint32_t)s_Records.size();
                    if (batch.Apart)
                        continue;
                    if (batch.Transforms.size() > 1)
                        for (const glm::mat4& m : batch.Transforms)
                            s_Records.push_back({ m, glm::vec4(1.0f) });
                }
            if (!s_Records.empty())
            {
                if (!m_CasterBuffer)
                    glGenBuffers(1, &m_CasterBuffer);
                glBindBuffer(GL_ARRAY_BUFFER, m_CasterBuffer);
                if (m_CasterCapacity < s_Records.size())
                    m_CasterCapacity = std::max<size_t>(s_Records.size() + s_Records.size() / 2, 256);
                glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m_CasterCapacity * sizeof(Record)), nullptr, GL_STREAM_DRAW);
                glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(s_Records.size() * sizeof(Record)), s_Records.data());
                glBindBuffer(GL_ARRAY_BUFFER, 0);
            }
        }

        for (int i = 0; i < cascades; ++i)
        {
            if (!(redraw & (1u << i)))
            {
                Renderer::GetStats().ShadowCascadesKept++;
                continue;
            }
            glViewport((i % cols) * tileW, (i / cols) * tileH, tileW, tileH);
            m_DepthShader->Bind();
            m_DepthShader->SetMat4("u_LightSpaceMatrix", m_LightSpaceMatrices[i]);
            // The tree wind is turned on only for tree models (so it does not carry over from the
            // last tree of the previous cascade)
            m_DepthShader->SetFloat4("u_TreeWindParams", glm::vec4(0.0f));
            const glm::vec4* planes = cascadePlanes[i];

            bool batches = false;
            for (size_t b = 0; b < m_Casters[i].Used; ++b)
            {
                const CasterBatch& batch = m_Casters[i].Batches[b];
                if (batching && batch.Transforms.size() > 1 && !batch.Apart)
                {
                    batches = true;
                    continue;
                }
                if (batch.TwoSided) glDisable(GL_CULL_FACE);
                if (batch.Shadow)
                    batch.Shadow->GetVertexArray()->Bind();
                for (const glm::mat4& world : batch.Transforms)
                {
                    m_DepthShader->SetMat4("u_Transform", world);
                    if (batch.Shadow)
                    {
                        if (batch.TwoSided)
                            batch.Shadow->DrawAll();
                        else
                            batch.Shadow->DrawFacing(world, -lightDir);
                    }
                    else
                        RenderCommand::DrawIndexed(batch.Geometry->GetVertexArray(), batch.Geometry->GetIndexCount());
                    Renderer::GetStats().ShadowDrawCalls++;
                    Renderer::GetStats().ShadowMeshDraws += batch.Shadow ? 1 : 0;
                }
                if (batch.TwoSided) glEnable(GL_CULL_FACE);
            }
            if (batches)
            {
                m_BatchedDepthShader->Bind();
                m_BatchedDepthShader->SetMat4("u_LightSpaceMatrix", m_LightSpaceMatrices[i]);
                for (size_t b = 0; b < m_Casters[i].Used; ++b)
                {
                    const CasterBatch& batch = m_Casters[i].Batches[b];
                    if (batch.Transforms.size() < 2 || batch.Apart)
                        continue;
                    if (batch.TwoSided) glDisable(GL_CULL_FACE);
                    const VertexArray& geometry = batch.Shadow ? *batch.Shadow->GetVertexArray() : *batch.Geometry->GetVertexArray();
                    Renderer3D::BindInstanceAttributes(geometry, m_CasterBuffer, batch.First);
                    if (batch.Shadow)
                    {
                        // The groups any of them needs; most of the mesh in several draws would cost more than the whole in one
                        ShadowMesh::Facing facing;
                        bool all = batch.TwoSided || !batch.Shadow->HasGroups();
                        glm::mat3 last(0.0f);
                        int directions = 0;
                        for (size_t t = 0; t < batch.Transforms.size() && !all; ++t)
                        {
                            const glm::mat3 turned(batch.Transforms[t]);
                            if (turned == last)
                                continue;
                            last = turned;
                            facing.Add(batch.Shadow->FacingLight(batch.Transforms[t], -lightDir));
                            all = ++directions >= 5 || batch.Shadow->CountTriangles(facing) * 5 > batch.Shadow->GetTriangleCount() * 4;
                        }
                        if (all)
                            batch.Shadow->DrawAll((uint32_t)batch.Transforms.size());
                        else
                            batch.Shadow->Draw(facing, (uint32_t)batch.Transforms.size());
                    }
                    else
                        glDrawElementsInstanced(GL_TRIANGLES, (GLsizei)batch.Geometry->GetIndexCount(), GL_UNSIGNED_INT, nullptr, (GLsizei)batch.Transforms.size());
                    Renderer3D::UnbindInstanceAttributes(geometry);
                    if (batch.TwoSided) glEnable(GL_CULL_FACE);
                    Renderer::GetStats().ShadowDrawCalls++;
                    Renderer::GetStats().ShadowMeshDraws += batch.Shadow ? 1 : 0;
                }
                m_DepthShader->Bind();
            }
            if (!m_Casters[i].Cutouts.empty())
            {
                glDisable(GL_CULL_FACE);
                for (const CutoutCaster& c : m_Casters[i].Cutouts)
                {
                    DrawCutout(*c.Geometry, c.World, m_LightSpaceMatrices[i], *c.Surface->AlbedoMap, c.Surface->AlphaClip, c.Surface->Opacity, c.Surface->Tiling, c.Surface->Offset);
                    Renderer::GetStats().ShadowDrawCalls++;
                }
                glEnable(GL_CULL_FACE);
                m_DepthShader->Bind();
            }

            // Terrain shadows (the mesh is created on the first draw)
            {
                auto terrainView = registry.view<TransformComponent, TerrainComponent>();
                for (auto entity : terrainView)
                {
                    if (!scene->IsEntityActive(entity))
                        continue;
                    auto [transform, terrain] = terrainView.get<TransformComponent, TerrainComponent>(entity);
                    if (!terrain.CastShadows || !terrain.RuntimeMesh || !(cascadesOf(*terrain.RuntimeMesh, transform.WorldTransform) & (1u << i)))
                        continue;
                    m_DepthShader->Bind();
                    m_DepthShader->SetMat4("u_LightSpaceMatrix", m_LightSpaceMatrices[i]);
                    m_DepthShader->SetMat4("u_Transform", transform.WorldTransform);
                    RenderCommand::DrawIndexed(terrain.RuntimeMesh->GetVertexArray(), terrain.RuntimeMesh->GetIndexCount());
                    Renderer::GetStats().ShadowDrawCalls++;
                }
            }

            bool shadows = false;
            for (ModelCaster& caster : s_Models)
            {
                caster.Shadows = 0;
                const entt::entity entity = caster.Object;
                const TransformComponent& transform = *caster.Transform;
                const Model* model = caster.Geometry;
                if (caster.Skinned)
                {
                    if (!(caster.Cascades & (1u << i)))
                        continue;
                    const std::vector<glm::mat4>* bones = caster.Bones;
                    const uint32_t boneCount = model->SkeletonData->GetBoneCount();

                    m_SkinnedDepthShader->Bind();
                    m_SkinnedDepthShader->SetMat4("u_LightSpaceMatrix", m_LightSpaceMatrices[i]);
                    m_SkinnedDepthShader->SetMat4("u_Transform", transform.WorldTransform);
                    if (bones && bones->size() >= boneCount && boneCount > 0)
                    {
                        Renderer3D::SetBonePalette(m_SkinnedDepthShader, bones->data(), boneCount);
                    }
                    else
                    {
                        static std::vector<glm::mat4> s_Identity;
                        s_Identity.assign(std::max<uint32_t>(boneCount, 1u), glm::mat4(1.0f));
                        Renderer3D::SetBonePalette(m_SkinnedDepthShader, s_Identity.data(), (uint32_t)s_Identity.size());
                    }
                    const std::vector<uint32_t>* morph = BlendShapes::GetTextures(*scene, (uint32_t)entity);
                    for (size_t mi = 0; mi < model->SkinnedMeshes.size(); ++mi)
                    {
                        const auto& mesh = model->SkinnedMeshes[mi];
                        Renderer3D::SetMorphDeltas(m_SkinnedDepthShader, morph && mi < morph->size() ? (*morph)[mi] : 0u);
                        RenderCommand::DrawIndexed(mesh->GetVertexArray(), mesh->GetIndexCount());
                        Renderer::GetStats().ShadowDrawCalls++;
                    }
                    Renderer3D::SetMorphDeltas(m_SkinnedDepthShader, 0u);
                    m_DepthShader->Bind();
                    m_DepthShader->SetMat4("u_LightSpaceMatrix", m_LightSpaceMatrices[i]);
                    continue;
                }

                if (caster.OnGpu)
                    continue;
                const bool windy = caster.Windy;
                bool ready = false;
                const auto prepare = [&]()
                {
                    if (ready)
                        return;
                    ready = true;
                    m_DepthShader->SetMat4("u_Transform", transform.WorldTransform);
                    if (windy)   // (turned off again after the tree)
                    {
                        m_DepthShader->SetFloat4("u_TreeWind", caster.Wind);
                        m_DepthShader->SetFloat4("u_TreeWindParams", glm::vec4(Renderer3D::GetWindTime(), 1.0f, caster.WindParams.x, caster.WindParams.y));
                    }
                };
                // Virtual Geometry (CPU selection): cluster selection with a coarser error threshold in the
                // shadow (relative to the main camera)
                if (auto* vg = registry.try_get<VirtualGeometryComponent>(entity); vg && vg->Enabled && vg->Ready)
                {
                    prepare();
                    const RenderCamera& cam = Renderer3D::GetCamera();
                    const glm::mat4& world = transform.WorldTransform;
                    const glm::vec3 cameraLocal = glm::vec3(glm::inverse(world) * glm::vec4(cam.Position, 1.0f));
                    const float scale = std::max({ glm::length(glm::vec3(world[0])), glm::length(glm::vec3(world[1])), glm::length(glm::vec3(world[2])) });
                    const float pixelScale = std::abs(cam.Projection[1][1]) * (float)std::max(cam.ViewportHeight, 1u) * 0.5f;
                    static thread_local std::vector<uint32_t> s_Selected;
                    bool drawnAll = true;
                    for (auto& mesh : model->Meshes)
                    {
                        auto clusters = VirtualGeometry::Acquire(mesh, vg->ClusterSize);
                        if (!clusters || !clusters->IsUploaded()) { drawnAll = false; break; }
                        // The clusters are culled with the cascade's light volume too
                        clusters->Select(cameraLocal, scale, pixelScale, vg->ShadowErrorThreshold, cam.Orthographic, world,
                                         cull ? planes : nullptr, s_Selected);
                        clusters->Draw(s_Selected);
                        Renderer::GetStats().ShadowDrawCalls++;
                    }
                    if (drawnAll)
                    {
                        if (windy)
                            m_DepthShader->SetFloat4("u_TreeWindParams", glm::vec4(0.0f));
                        continue;
                    }
                }
                for (uint32_t m = caster.First; m < caster.First + caster.Count; ++m)
                {
                    if (!(s_ModelMeshes[m].Cascades & (1u << i)))
                        continue;
                    const Mesh* lod = s_ModelMeshes[m].Geometry;
                    if (const Material* mat = s_ModelMeshes[m].Cutout)
                    {
                        // Leaf cards / wire mesh: clipped with the albedo alpha; with a two-sided material both faces cast
                        // shadows
                        const bool open = mat->Culling == Material::CullMode::Off;
                        if (open) glDisable(GL_CULL_FACE);
                        DrawCutout(*lod, transform.WorldTransform, m_LightSpaceMatrices[i], *mat->AlbedoMap, mat->AlphaClip, 1.0f, glm::vec2(1.0f), glm::vec2(0.0f), caster.Wind,
                                   windy ? glm::vec4(Renderer3D::GetWindTime(), 1.0f, caster.WindParams.x, caster.WindParams.y) : glm::vec4(0.0f));
                        if (open) glEnable(GL_CULL_FACE);
                        m_DepthShader->Bind();
                        Renderer::GetStats().ShadowDrawCalls++;
                        continue;
                    }
                    ModelMesh& drawn = s_ModelMeshes[m];
                    if (!drawn.Asked && !windy)
                        drawn.Shadow = shadowMeshOf(*lod);
                    drawn.Asked = true;
                    if (drawn.Shadow)
                    {
                        ++caster.Shadows;
                        shadows = true;
                        continue;
                    }
                    prepare();
                    RenderCommand::DrawIndexed(lod->GetVertexArray(), lod->GetIndexCount());
                    Renderer::GetStats().ShadowDrawCalls++;
                }
                if (windy && ready)
                    m_DepthShader->SetFloat4("u_TreeWindParams", glm::vec4(0.0f));
            }
            // The meshes with a shadow mesh after all the others: their vertices are laid out in another way, and the driver sets that up anew at every change. A car of 88
            // parts, RX 580: this step 0.36 ms of CPU time with both kinds mixed and a call per part, 0.27 so
            static thread_local ShadowMesh::Batch s_Parts;
            for (size_t c = 0; c < s_Models.size() && shadows; ++c)
            {
                const ModelCaster& caster = s_Models[c];
                if (caster.Shadows == 0)
                    continue;
                const glm::mat4& world = caster.Transform->WorldTransform;
                m_DepthShader->SetMat4("u_Transform", world);
                for (uint32_t m = caster.First; m < caster.First + caster.Count; ++m)
                {
                    ModelMesh& drawn = s_ModelMeshes[m];
                    if (!drawn.Shadow || drawn.Cutout || !(drawn.Cascades & (1u << i)))
                        continue;
                    drawn.Shadow->AddFacing(s_Parts, world, -lightDir, &drawn.Facing);
                    Renderer::GetStats().ShadowDrawCalls++;
                }
                s_Parts.Flush();
            }

            // MultiMesh: every batched instance cluster in a single call
            if (m_InstancedDepthShader && m_InstancedDepthShader->IsValid())
            {
                m_InstancedDepthShader->Bind();
                m_InstancedDepthShader->SetMat4("u_LightSpaceMatrix", m_LightSpaceMatrices[i]);
                // The instance clusters are culled with the cascade's light volume too
                MultiMesh::ForEachShadowBatch(*scene, cull ? planes : nullptr, [&](const Mesh& mesh, const glm::mat4& world, uint32_t buffer,
                                                                                   uint32_t first, uint32_t count, bool doubleSided, uint64_t) {
                    m_InstancedDepthShader->SetMat4("u_Transform", world);
                    if (doubleSided) glDisable(GL_CULL_FACE);
                    const ShadowMesh* shadow = shadowMeshOf(mesh);
                    const VertexArray& geometry = shadow ? *shadow->GetVertexArray() : *mesh.GetVertexArray();
                    Renderer3D::BindInstanceAttributes(geometry, buffer, first);
                    if (shadow)
                        shadow->DrawAll(count);   // (they stand in every direction)
                    else
                        glDrawElementsInstanced(GL_TRIANGLES, (GLsizei)mesh.GetIndexCount(), GL_UNSIGNED_INT, nullptr, (GLsizei)count);
                    Renderer3D::UnbindInstanceAttributes(geometry);
                    if (doubleSided) glEnable(GL_CULL_FACE);
                    Renderer::GetStats().ShadowDrawCalls++;
                });
            }

            // Virtual Geometry (Nanite-like, GPU-driven): the clusters are selected on the GPU with the cascade's light volume
            // and the shadow threshold, objects with the same cluster mesh in a single indirect draw
            if (m_InstancedDepthShader && m_InstancedDepthShader->IsValid())
            {
                glm::vec4 lightPlanes[6];
                Renderer3D::ExtractFrustum(m_LightSpaceMatrices[i], lightPlanes);
                ClusterRenderer::DrawShadows(lightPlanes, [&]() {
                    m_InstancedDepthShader->Bind();
                    m_InstancedDepthShader->SetMat4("u_LightSpaceMatrix", m_LightSpaceMatrices[i]);
                    m_InstancedDepthShader->SetMat4("u_Transform", glm::mat4(1.0f));
                });
            }
        }

        glDisable(GL_POLYGON_OFFSET_FILL);
        if (!cullWasEnabled)
            glDisable(GL_CULL_FACE);
        glCullFace(prevCullMode);
        glBindFramebuffer(GL_FRAMEBUFFER, prevFBO);
        glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    }

    void ShadowPass::BindShadowMapsToShader(std::shared_ptr<Shader> shader)
    {
        if (!shader || !m_DirectionalShadowMap)
            return;
        shader->Bind();
        glActiveTexture(GL_TEXTURE0 + TextureSlot::ShadowAtlas);
        glBindTexture(GL_TEXTURE_2D, m_DirectionalShadowMap->GetDepthTextureID());
        shader->SetInt("u_ShadowMap", (int)TextureSlot::ShadowAtlas);
    }

    void ShadowPass::CalculateCascadeSplits(float nearPlane, float farPlane, int count, float lambda)
    {
        const float range = farPlane - nearPlane;
        const float ratio = farPlane / nearPlane;
        for (int i = 0; i < count; ++i)
        {
            float p = (float)(i + 1) / (float)count;
            float logSplit = nearPlane * std::pow(ratio, p);
            float uniformSplit = nearPlane + range * p;
            m_CascadeSplits[i] = lambda * logSplit + (1.0f - lambda) * uniformSplit;
        }
        for (int i = count; i < kMaxCascades; ++i)
            m_CascadeSplits[i] = farPlane;
    }
}
