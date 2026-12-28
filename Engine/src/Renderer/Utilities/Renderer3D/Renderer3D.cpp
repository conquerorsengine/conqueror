#include <functional>
#include "Renderer/SceneDepth.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Renderer/ExactDepth.h"
#include "Core/Utils/FrameMap.h"
#include "Core/Time/TimeManager.h"
#include "Renderer/LostFrames.h"
#include "Renderer/PassSplit.h"
#include "Renderer3D.h"
#include "Core/Console/ConsoleVariables.h"
#include "ClusterMesh.h"
#include "Renderer/PostProcess.h"
#include "Core/Tiering/QualitySettings.h"
#include "RendererUBO.h"
#include "Renderer/Renderer.h"
#include "Renderer/TextureSlots.h"
#include "ModelLoader.h"
#include "SkinnedMesh.h"
#include "Renderer/RHI/RenderCommand.h"
#include "Renderer/RHI/Cubemap.h"
#include "Scene/Scene.h"
#include "Core/Logging/Log.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#include "Renderer/DrawBufferGuard.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <array>
#include <cstring>
#include <filesystem>
#include <cstdlib>
#include <cstdio>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace Conqueror
{
    ShadowPass Renderer3D::s_ShadowPass;
    std::shared_ptr<Mesh> Renderer3D::s_CubeMesh = nullptr;
    std::shared_ptr<Mesh> Renderer3D::s_PlaneMesh = nullptr;
    std::shared_ptr<Mesh> Renderer3D::s_CylinderMesh = nullptr;
    std::shared_ptr<Mesh> Renderer3D::s_SphereMesh = nullptr;
    std::shared_ptr<Mesh> Renderer3D::s_ConeMesh = nullptr;
    std::shared_ptr<Mesh> Renderer3D::s_ArrowMesh = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_PBRShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_PBROpaqueShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_PBRPlainShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_PBRPlainMapsShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_PBRPlainLightsShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_PBRSkinnedPlainShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_PBRDisplayShaders[6];
    std::shared_ptr<Shader> Renderer3D::s_PBRSkinnedShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_UnlitShader = nullptr;
    std::shared_ptr<Shader> Renderer3D::s_TerrainShader = nullptr;
    // Released in Shutdown before the GL context closes (the static destructor order problem)
    static std::shared_ptr<Texture2D> s_TerrainWhite;
    // Editor icons (light / camera): released in Shutdown before the GL context closes (glDeleteTextures crashed in the static
    // destructor)
    static std::shared_ptr<Shader> s_IconShader, s_BackgroundShader;   // s_BackgroundShader: the AR camera picture
    static std::unordered_map<std::string, std::shared_ptr<Texture2D>> s_Icons;
    std::shared_ptr<Shader> Renderer3D::s_SkyboxShader = nullptr;

    namespace
    {
        struct ProbeEntry
        {
            glm::vec3 Position;
            glm::vec3 BoxMin;
            glm::vec3 BoxMax;
            uint32_t CubemapID;
            uint32_t MipCount;
            float Intensity;
            float BlendDistance;
            std::shared_ptr<Cubemap> Keepalive;
        };

        struct TransparentItem
        {
            std::shared_ptr<Mesh> MeshRef;
            glm::mat4 Transform;
            std::shared_ptr<Material> MaterialRef;
            bool DoubleSided;
            float Distance;
            uint32_t VertexColors = 0;   // the Mesh Paint buffer (0 = none)
            glm::vec3 Tint{ 1.0f };      // instance colour multiplier (Model.Tint)
            bool Moving = false;         // Temporal AA motion flag
            bool Lightmapped = true;     // a static (baked into the lightmap) object
        };

        // A queued opaque draw: the instance state at draw time (vertex colour, colour multiplier, shadow
        // receiving) is captured
        struct OpaqueItem
        {
            std::shared_ptr<Mesh> MeshRef;
            glm::mat4 Transform;
            std::shared_ptr<Material> MaterialRef;
            float Distance2;             // (the camera - bounds centre distance + the world radius)^2
            uint32_t SortKey;            // 0 opaque, 1 alpha-tested (after the opaques)
            uint32_t VertexColors;
            glm::vec3 Tint;
            bool DoubleSided;
            bool ReceiveShadows;
            bool Moving;                 // Temporal AA motion flag
            bool Lightmapped = true;     // a static (baked into the lightmap) object; otherwise the ambient light from the probes / the sky
            glm::vec4 Wind{ 0.0f };      // tree wind (SetDrawWind)
            glm::vec2 WindParams{ 0.0f };
        };

        // Mesh Paint: the vertex colour buffers of the next draws by mesh order
        const std::vector<uint32_t>* s_VertexColorBuffers = nullptr;
        size_t s_VertexColorMesh = 0;
        constexpr GLuint kVertexColorAttrib = 6;
        constexpr GLuint kInstanceAttrib = 8;            // 8..11 matrix columns, 12 colour
        constexpr GLsizei kInstanceStride = sizeof(float) * 20;

        struct State
        {
            RenderCamera Camera;
            SceneEnvironment Env;
            bool FrameActive = false;
            bool FrameDirty = true;
            float TextureLodBias = 0.0f;   // the material texture mip bias (taken in BeginScene, while the scene target is bound)
            float TextureDetailLodBias = 0.0f;   // 401: our TAAU's extra bias for strongly minified textures seen face-on
            bool TextureNearDetail = false;      // Liste 1 item 7: nearer textures take it too (our TAAU, not SGSR 2)
            float RawFrames = 0.0f;              // PostProcessStack::GetCurrentRawFrames
            glm::vec4 CameraMotion{ 0.0f };   // the camera's movement since this view's previous frame (GetCurrentCameraMotion)
            // Frustum culling: the camera's frustum planes (re-extracted when the camera changes)
            glm::vec4 Frustum[6]{};
            bool FrustumDirty = true;
            uint64_t FrameIndex = 1;

            FrameUBO Frame{};
            LightsUBO Lights{};
            int PointCount = 0;
            int SpotCount = 0;
            int AreaCount = 0;
            // 354: the lights' IDs (0: none) and whether the last Add call added the light
            uint64_t PointIds[kMaxPointLights]{};
            uint64_t SpotIds[kMaxSpotLights]{};
            bool LastPointAdded = false, LastSpotAdded = false;
            DirectionalLightComponent Sun;
            bool HasSun = false;

            std::vector<ProbeEntry> Probes;
            std::vector<TransparentItem> Transparent;
            std::vector<OpaqueItem> Opaque;
            std::unordered_map<const Shader*, uint64_t> ShaderFrame;

            uint32_t FrameUBOID = 0;
            uint32_t LightsUBOID = 0;
            uint32_t FallbackCube = 0;
            uint32_t FallbackBlack2D = 0;

            // IBL cache
            std::weak_ptr<Cubemap> CachedSkybox;
            uint32_t CachedSkyboxID = 0;
            std::shared_ptr<EnvironmentMap> EnvMap;
            bool EnvIsProcedural = false;
            ProceduralSkySettings LastSky;
            std::chrono::steady_clock::time_point LastProceduralUpdate{};
            // The next procedural sky, made in pieces while the sun moves (UpdateEnvironmentMap)
            std::shared_ptr<EnvironmentMap> NextEnv;
            ProceduralSkySettings NextSky;
            uint64_t NextEnvFrame = 0;
            // 300: generated environment maps per sky (a procedural setting or a skybox texture). With a single slot, scenes asking
            // for different skies (the material preview in the Inspector + the open scene) regenerated the map from scratch 8 times a
            // second and took it from each other; the preview sphere went back and forth between the lighting of the two skies and
            // flickered
            struct EnvCacheEntry
            {
                bool Procedural = false;
                ProceduralSkySettings Sky;
                std::weak_ptr<Cubemap> Skybox;
                uint32_t SkyboxID = 0;
                std::shared_ptr<EnvironmentMap> Map;
                uint64_t LastUse = 0;
            };
            std::vector<EnvCacheEntry> EnvCache;
            uint64_t EnvCacheTick = 0;

            // Backward compatibility
            std::shared_ptr<Texture2D> GlobalLightmap;
            std::shared_ptr<AdaptiveProbeVolume> GlobalAPV;

            // APV textures
            uint32_t APVPositionTex = 0;
            uint32_t APVSHTex = 0;
            int APVLastProbeCount = 0;
            const AdaptiveProbeVolume* APVUploaded = nullptr;
            int APVProbeCount = 0;

            uint64_t EnvCheckedFrame = 0;
            bool ReceiveShadows = true;
            bool Lightmapped = true;
            bool SimpleFrame = false;   // no shadow map and no fog
            bool PlainFrame = false;   // nothing in the frame that only the whole surface program can draw but local lights (SurfaceShader)
            std::vector<glm::vec4> LightReach;   // the frame's point, spot and area lights: the place and how far they light something
            uint32_t PlanarTexture = 0;
            glm::vec4 PlanarPlane{ 0.0f, 1.0f, 0.0f, 0.0f };
            glm::vec4 PlanarParams{ 0.0f };
            Renderer3D::DynamicGIBinding GI;
            glm::vec3 Tint{ 1.0f };
            glm::vec4 Wind{ 0.0f };      // tree wind (SetDrawWind): xyz direction * strength, w turbulence
            glm::vec2 WindParams{ 0.0f };// x leaf flutter, y tree height
            int DebugView = 0;
            bool Wireframe = false;
            glm::mat4 GizmoViewProjection = glm::mat4(1.0f);
            // The decal depth copy (MSAA resolved, sampleable)
            uint32_t DecalDepthTex = 0, DecalDepthFBO = 0;
            int DecalW = 0, DecalH = 0;
            int DecalFormat = 0;
            std::shared_ptr<Shader> DecalShader;
            std::chrono::steady_clock::time_point LastHotReloadCheck{};
        };

        State* s = nullptr;

        uint32_t CreateFallbackCube()
        {
            uint32_t id = 0;
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_CUBE_MAP, id);
            const float black[4] = { 0, 0, 0, 1 };
            for (int f = 0; f < 6; ++f)
                glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGBA16F, 1, 1, 0, GL_RGBA, GL_FLOAT, black);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            return id;
        }

        uint32_t CreateFallback2D()
        {
            uint32_t id = 0;
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_2D, id);
            const float black[4] = { 0, 0, 0, 0 };
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 1, 1, 0, GL_RGBA, GL_FLOAT, black);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            return id;
        }

        bool SceneHasLightmap()
        {
            return s->Env.Lightmap != nullptr;
        }

        bool LightIsBakedAway(LightMode mode)
        {
            return mode == LightMode::Baked && SceneHasLightmap();
        }

        glm::mat4 OrientationFromDirection(const glm::vec3& direction)
        {
            glm::vec3 dir = glm::normalize(direction);
            glm::vec3 up = std::abs(dir.y) > 0.999f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
            glm::vec3 right = glm::normalize(glm::cross(up, dir));
            glm::vec3 newUp = glm::cross(dir, right);
            return glm::mat4(glm::vec4(right, 0.0f), glm::vec4(dir, 0.0f), glm::vec4(newUp, 0.0f), glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        }
    }

    // ------------------------------------------------------------------ RenderCamera

    RenderCamera RenderCamera::FromEditorCamera(const EditorCamera& camera, uint32_t width, uint32_t height)
    {
        RenderCamera rc;
        rc.View = camera.GetViewMatrix();
        rc.Projection = camera.GetProjectionMatrix();
        rc.Position = camera.GetPosition();
        rc.ViewportWidth = std::max(width, 1u);
        rc.ViewportHeight = std::max(height, 1u);
        rc.Orthographic = camera.Is2D();
        return rc;
    }

    RenderCamera RenderCamera::FromSceneCamera(const SceneCamera& camera, const glm::mat4& worldTransform, uint32_t width, uint32_t height)
    {
        RenderCamera rc;
        rc.View = glm::inverse(worldTransform);
        rc.Projection = camera.GetProjection();
        rc.Position = glm::vec3(worldTransform[3]);
        rc.Orthographic = camera.GetProjectionType() == SceneCamera::ProjectionType::Orthographic;
        rc.NearClip = rc.Orthographic ? camera.GetOrthographicNearClip() : camera.GetPerspectiveNearClip();
        rc.FarClip = rc.Orthographic ? camera.GetOrthographicFarClip() : camera.GetPerspectiveFarClip();
        rc.ViewportWidth = std::max(width, 1u);
        rc.ViewportHeight = std::max(height, 1u);
        return rc;
    }

    // ------------------------------------------------------------------ Init / Shutdown

    void Renderer3D::Init()
    {
        s = new State();

        s->Sun.Direction = glm::vec3(-0.5f, -1.0f, -0.3f);
        s->Sun.Intensity = 0.5f;

        s_CubeMesh = Mesh::CreateCube();
        s_PlaneMesh = Mesh::CreatePlane(2.0f, 1);
        s_CylinderMesh = Mesh::CreateCylinder(1.0f, 2.0f, 32);
        s_SphereMesh = Mesh::CreateSphere(1.0f, 64);
        s_ConeMesh = Mesh::CreateCone(0.5f, 1.0f, 64);
        s_ArrowMesh = Mesh::CreateArrow(0.05f, 0.7f, 0.2f, 0.3f, 32);

        s_PBRShader = Shader::Create("Engine/src/Shaders/3D/Forward/PBR.cqsh");
        s_PBROpaqueShader = Shader::Create("Engine/src/Shaders/3D/Forward/PBROpaque.cqsh");
        s_PBRPlainShader = Shader::Create("Engine/src/Shaders/3D/Forward/PBRPlain.cqsh");
        s_PBRPlainMapsShader = Shader::Create("Engine/src/Shaders/3D/Forward/PBRPlainMaps.cqsh");
        s_PBRPlainLightsShader = Shader::Create("Engine/src/Shaders/3D/Forward/PBRPlainLights.cqsh");
        s_PBRSkinnedPlainShader = Shader::Create("Engine/src/Shaders/3D/Forward/PBRSkinnedPlain.cqsh");
        s_PBRSkinnedShader = Shader::Create("Engine/src/Shaders/3D/Forward/PBRSkinned.cqsh");
        s_UnlitShader = Shader::Create("Engine/src/Shaders/3D/Forward/Unlit.cqsh");
        s_TerrainShader = Shader::Create("Engine/src/Shaders/3D/Forward/Terrain.cqsh");
        s_SkyboxShader = Shader::Create("Engine/src/Shaders/3D/Skybox.cqsh");

        glGenBuffers(1, &s->FrameUBOID);
        glBindBuffer(GL_UNIFORM_BUFFER, s->FrameUBOID);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(FrameUBO), nullptr, GL_DYNAMIC_DRAW);
        glGenBuffers(1, &s->LightsUBOID);
        glBindBuffer(GL_UNIFORM_BUFFER, s->LightsUBOID);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(LightsUBO), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
        glBindBufferBase(GL_UNIFORM_BUFFER, UniformBinding::Frame, s->FrameUBOID);
        glBindBufferBase(GL_UNIFORM_BUFFER, UniformBinding::Lights, s->LightsUBOID);

        s->FallbackCube = CreateFallbackCube();
        s->FallbackBlack2D = CreateFallback2D();
        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

        s_ShadowPass.Init();
        EnvironmentMap::GetBRDFLUT();
    }

    namespace
    {
        void ReleaseVelocityResources();
    }

    void Renderer3D::Shutdown()
    {
        s_ShadowPass.Shutdown();
        if (s)
        {
            if (s->FrameUBOID) glDeleteBuffers(1, &s->FrameUBOID);
            if (s->LightsUBOID) glDeleteBuffers(1, &s->LightsUBOID);
            if (s->FallbackCube) glDeleteTextures(1, &s->FallbackCube);
            if (s->FallbackBlack2D) glDeleteTextures(1, &s->FallbackBlack2D);
            if (s->APVPositionTex) glDeleteTextures(1, &s->APVPositionTex);
            if (s->APVSHTex) glDeleteTextures(1, &s->APVSHTex);
            if (s->DecalDepthTex) glDeleteTextures(1, &s->DecalDepthTex);
            if (s->DecalDepthFBO) glDeleteFramebuffers(1, &s->DecalDepthFBO);
            s->EnvMap.reset();
            s->EnvCache.clear();
            s->NextEnv.reset();
            delete s;
            s = nullptr;
        }
        EnvironmentMap::Shutdown();
        s_PBRShader.reset();
        s_PBROpaqueShader.reset();
        s_PBRPlainShader.reset();
        s_PBRPlainMapsShader.reset();
        s_PBRPlainLightsShader.reset();
        s_PBRSkinnedPlainShader.reset();
        for (auto& shader : s_PBRDisplayShaders)
            shader.reset();
        s_PBRSkinnedShader.reset();
        ReleaseVelocityResources();   // the motion records keep the meshes / models alive: released before the GL context closes
        s_UnlitShader.reset();
        s_TerrainShader.reset();
        s_TerrainWhite.reset();
        s_IconShader.reset();
        s_BackgroundShader.reset();
        s_Icons.clear();
        s_SkyboxShader.reset();
        // Static meshes must be released before the GL context closes (otherwise a crash on exit)
        s_CubeMesh.reset();
        s_PlaneMesh.reset();
        s_CylinderMesh.reset();
        s_SphereMesh.reset();
        s_ConeMesh.reset();
        s_ArrowMesh.reset();
    }

    // ------------------------------------------------------------------ Motion mask (Temporal AA)
    // TAA knows motion only from the camera. The opaque meshes and animated models whose transform changed this frame write a
    // pixel-exact "moving" flag into the G-buffer (the normal attachment's w is 4 + metallic instead of 2); since transparent objects and
    // particles do not write into the G-buffer, their screen rectangles are given separately. Where there is motion TAA clips the history
    // tightly (a moving object leaves no trail), where there is none it trusts the history (subpixel lines do not
    // flicker). Tracked per view (scene target); the object ID = the entity's UUID + the mesh + which draw it is inside the entity
    // (for a draw without an ID, the mesh + which draw it is in this frame).
    namespace
    {
        struct MotionTrack
        {
            FrameMap<glm::mat4> Prev, Cur;
            FrameMap<uint32_t> Occurrence, IdentityOccurrence;   // (Occurrence: by the mesh's address)
            std::vector<glm::vec4> LastRects;   // the previous frame's rectangles (where the object left)
            std::vector<glm::vec4> Rects;       // this frame
            // The world boxes of the moving opaque objects (this and the previous frame; min, max pairs): TAA does not trust
            // the history in the shadowed pixels inside their shadow volume (the shadow leaves no trail in its old place and
            // moves to its new place without delay)
            std::vector<glm::vec4> LastShadowBoxes;
            std::vector<glm::vec4> ShadowBoxes;
            // Liste 4 item 4: the world boxes of the moving opaque objects for the ambient occlusion (with or without a sun): where their
            // occlusion moves, the SSAO blur is the wide one (SSAOBlur.cqsh)
            std::vector<glm::vec4> LastOccluderBoxes;
            std::vector<glm::vec4> OccluderBoxes;
            // 291: the box of a deleted / hidden shadow caster is given for a few more frames: the shadow map may update a frame or two
            // late, and the old shadow stays on screen in those frames; TAAU / TAA restart that pixel's accumulation only while there is
            // a box (otherwise the edge of the shadow a deleted cube cast on the wall faded as thin lines for half a second with the high
            // accumulation)
            struct VanishedCaster
            {
                uint64_t Key = 0;
                glm::vec4 Lo{ 0.0f }, Hi{ 0.0f };
                int FramesLeft = 0;
            };
            std::vector<VanishedCaster> Vanished;
            // The object motion vector draws (this frame): rigid meshes with their previous transforms, animated models with
            // this frame's bones
            struct VelocityDraw
            {
                std::shared_ptr<Mesh> MeshRef;   // keeps the LOD mesh alive
                const Mesh* Draw = nullptr;
                glm::mat4 Cur{ 1.0f }, Prev{ 1.0f };
                int Cull = 1;                    // 0 off, 1 back, 2 front
                bool Exact = true;
                // Tree wind (the vertices sway at two times) and an alpha-tested material (so the transparent part of a leaf
                // card does not write motion onto what is behind)
                glm::vec4 Wind{ 0.0f };
                glm::vec2 WindParams{ 0.0f };
                std::shared_ptr<Texture2D> Cutout;
                float AlphaClip = 0.5f;
                glm::vec2 UVScale{ 1.0f }, UVOffset{ 0.0f };
                bool SubPixel = false;           // it moved less than a quarter pixel on screen: the old place is not marked
                glm::mat4 Cover{ 1.0f };         // the transform the old place is marked with (CoverageTransform: for a camera-attached object, the screen place in the previous frame)
                bool Replaced = false;           // a newly appearing sprite / one whose image changed: w = 3 (TAA drops the history), the old place is not marked
            };
            struct SkinnedVelocityDraw
            {
                std::shared_ptr<Model> ModelRef;
                glm::mat4 Cur{ 1.0f }, Prev{ 1.0f };
                glm::mat4 Cover{ 1.0f };   // the transform the old place is marked with (CoverageTransform)
                std::vector<glm::mat4> Bones;
                std::vector<glm::mat4> PrevBones;   // OWN-3: the previous frame's palette (empty: not known, the motion is approximate)
                std::vector<uint32_t> Morph;   // a blend shape delta texture per mesh
                glm::vec3 BoundsCenter{ 0.0f }, BoundsExtents{ 0.0f };   // the box of this pose
                bool HasBounds = false;
            };
            std::vector<VelocityDraw> Velocity;
            std::vector<SkinnedVelocityDraw> SkinnedVelocity;
            // Where RenderVelocity drew (screen rectangles, uv), for TAA's regions. Not known when a mesh has vertex motion its box does not hold
            std::vector<glm::vec4> VelocityRects;
            bool VelocityRectsKnown = false;
            // An opaque object of this frame has the motion flag in pixels that may be missing in the velocity buffer: it has no previous place
            // yet, a graph material (its own vertex motion) or cut-out holes
            bool FlagWithoutVelocity = false;
            FrameMap<glm::mat4> PrevSkinned, CurSkinned;
            FrameMap<std::vector<glm::mat4>> PrevSkinnedBones, CurSkinnedBones;   // OWN-3: bone palettes by the same key
            // The opaque meshes drawn in this and the previous frame: the old place of an object present in the previous frame
            // and missing in this one (deleted, hidden) is marked as the "previous position" in the motion vector pass; TAA
            // does not trust the history there (when a cube is deleted its old image does not fade like a ghost)
            struct Footprint
            {
                std::shared_ptr<Mesh> MeshRef;
                glm::mat4 Transform{ 1.0f };
            };
            FrameMap<Footprint> PrevFoot, CurFoot;
            // A transparent mesh that appears / moves writes into the reactive mask in that frame (it does not go into the history: a
            // bullet trail visible for a single frame leaves no trail). If it stays in place in the next frame (a bullet hole, a hole
            // moved from the pool to a new place), its place is marked as an "opened area" in that frame and its history is renewed.
            // Otherwise the hole under smoke / sparks never entered the history, and when the smoke cleared it appeared faintly for
            // about a second
            std::unordered_set<uint64_t> PrevMovedTransparent, CurMovedTransparent;
            std::vector<Footprint> SettledTransparent;
            // An opaque mesh that moved in one of the last 3 frames and stays in place now: the frames since its last move. It is drawn
            // into the motion vector pass with zero motion (exact): TAA tells an object that paused (moved by a script every other frame,
            // a fixed-step physics body between two steps, one that stopped) from one its samples missed. Without a sample in a frame,
            // native TAA's sub-pixel offset history went on with the stored motion: a target moved every other frame slid twice as far
            // on screen, its board shown 2 pixels ahead of its place with the left edge gone
            FrameMap<int> PrevRecentMove, CurRecentMove;
            // A far object can slide by less than the quarter pixel a frame that counts as moving: a wiggle stays around its place, a slow slide gets away from it. Every opaque
            // object that moves at all is compared with where it was when it had last come a quarter pixel further
            struct SlowMove
            {
                glm::mat4 Anchor{ 1.0f };
                int Left = 0;   // for so many more frames it counts as sliding
                int Age = 0;    // since the anchor
            };
            FrameMap<SlowMove> PrevSlow, CurSlow;
            std::vector<glm::vec4> SlowShadowBoxes;   // ... the world boxes of those that ShadowBoxes does not hold (Renderer3D::GetSlowShadowBoxes)
            // In a multisampled scene (MSAA / EQAA / CSAA / TXAA) the reactive mask cannot be written while the scene is drawn: the moving
            // transparent meshes are gathered here and drawn into the mask right before TAA against the resolved depth. The screen rectangle
            // used to be marked: the rectangle of a flying bullet trail was a wide area whose history was dropped when firing over a cube,
            // and its edges showed as thin lines
            std::vector<Footprint> LateReactive;
            FrameMap<uint32_t> SkinnedOccurrence, SkinnedIdentityOccurrence;
            // The view matrix of this and the previous draw (for the old place of a camera-attached object,
            // CoverageTransform)
            glm::mat4 View{ 1.0f }, LastView{ 1.0f };
            bool HasView = false, HasLastView = false;
        };
        std::unordered_map<const void*, MotionTrack> s_Motion;
        MotionTrack* s_MotionCur = nullptr;
        glm::mat4 s_MotionViewProj{ 1.0f };
        glm::mat4 s_MotionView{ 1.0f }, s_MotionPrevView{ 1.0f };   // the view matrix of this and the previous draw (CoverageTransform)
        bool s_MotionHasPrevView = false;
        // The GBAA / SRAA geometry pass and the editor grid's exact depth (355): this frame's opaque draws per view (gathered only
        // when asked for). GBAA / SRAA draw only the Edge records (Opaque mode, no wind, single-sample mesh); the grid's depth pass
        // draws every depth-writing opaque / alpha-tested draw (a tree with wind, MultiMesh instances, a skinned model, terrain)
        struct GeometryDraw
        {
            enum class Kind : uint8_t { Mesh, Instanced, Skinned };
            std::shared_ptr<Mesh> MeshRef;
            const Mesh* Draw = nullptr;
            glm::mat4 Transform{ 1.0f };
            int Cull = 1;   // 0 off, 1 back, 2 front
            bool Edge = true;
            Kind Type = Kind::Mesh;
            glm::vec4 Wind{ 0.0f };         // tree wind (u_TreeWind) and its parameters (WindParams.y > 0: on)
            glm::vec2 WindParams{ 0.0f };
            std::shared_ptr<Texture2D> Cutout;   // alpha-tested: texture alpha x Alpha < AlphaClip is discarded
            float AlphaClip = 0.0f, Alpha = 1.0f;
            glm::vec2 UVScale{ 1.0f }, UVOffset{ 0.0f };
            uint32_t InstanceBuffer = 0, FirstInstance = 0, InstanceCount = 0;
            std::shared_ptr<std::vector<glm::mat4>> Bones;   // skinned: the model's bone palette this frame (shares the meshes)
            std::shared_ptr<SkinnedMesh> SkinnedRef;
            uint32_t Morph = 0;
            glm::vec3 BoxCenter{ 0.0f }, BoxExtents{ -1.0f };   // skinned: the world box of the pose (x < 0: not known)
        };
        std::unordered_map<const void*, std::vector<GeometryDraw>> s_Geometry;
        std::vector<GeometryDraw>* s_GeometryCur = nullptr;
        std::shared_ptr<Shader> s_GBAAShader, s_SRAAShader;
        // GBAA without a geometry stage (GBAAEdgesPlain.cqsh): the triangles of a mesh with all three corners in every vertex. Made when GBAA first draws
        // the mesh, released when it no longer does
        struct EdgeTriangles
        {
            std::shared_ptr<VertexArray> Array;
            uint64_t Content = 0;
            uint32_t Vertices = 0, LastPass = 0;
        };
        std::unordered_map<const Mesh*, EdgeTriangles> s_EdgeTriangles;
        uint32_t s_EdgePass = 0, s_ScenesWithoutEdges = 0;
        bool s_GBAAPlain = false;
        bool s_QueuedMoving = false;   // the motion flag of the item drawn from the queue
        // What the previous draw of the opaque queue left in the program (compared only, never read)
        const Material* s_QueuedMaterial = nullptr;
        const Shader* s_QueuedShader = nullptr;
        uint64_t s_DrawIdentity = 0;   // the entity ID of the next draws (0 = none)

        // A frame-to-frame stable key of the draw. With an entity ID: entity + mesh + which draw inside the entity. Mesh + the
        // order in the frame alone was unstable: when an object using the same mesh appeared and disappeared (a bullet trail
        // cube activated from the pool) the order of all following cubes shifted, all of them counted as "moved" with another
        // cube's previous transform, and the TAA history was dropped on the whole screen (when firing and when the trail
        // faded, the gaps and lines between the cubes blurred and then sharpened)
        uint64_t MotionKey(FrameMap<uint32_t>& occurrences, FrameMap<uint32_t>& identityOccurrences, const void* mesh)
        {
            const uint64_t m = (uint64_t)(uintptr_t)mesh * 0x9E3779B97F4A7C15ull;
            if (s_DrawIdentity != 0)
            {
                const uint64_t base = m ^ (s_DrawIdentity * 0xD6E8FEB86659FD93ull) ^ 0xA5A5A5A5A5A5A5A5ull;
                const uint32_t occurrence = identityOccurrences[base]++;
                return base ^ ((uint64_t)occurrence * 0xC2B2AE3D27D4EB4Full);
            }
            const uint32_t occurrence = occurrences[(uint64_t)(uintptr_t)mesh]++;
            return m ^ ((uint64_t)occurrence * 0xC2B2AE3D27D4EB4Full);
        }
        bool s_DrawCastsShadows = true;   // does the drawn object cast shadows (a shadow box only for those that do)

        // The screen rectangle of the part of the box in front of the near plane (the edges are clipped
        // at the near plane)
        bool ScreenRect(const glm::mat4& viewProj, const glm::vec3& c, const glm::vec3& e, glm::vec4& rect)
        {
            constexpr float kNearW = 0.01f;
            glm::vec4 clip[8];
            for (int i = 0; i < 8; ++i)
            {
                const glm::vec3 p = c + e * glm::vec3((i & 1) ? 1.0f : -1.0f, (i & 2) ? 1.0f : -1.0f, (i & 4) ? 1.0f : -1.0f);
                clip[i] = viewProj * glm::vec4(p, 1.0f);
            }
            glm::vec2 lo(1e9f), hi(-1e9f);
            bool any = false;
            auto include = [&](const glm::vec4& q) {
                const glm::vec2 uv = glm::vec2(q) / q.w * 0.5f + 0.5f;
                lo = glm::min(lo, uv);
                hi = glm::max(hi, uv);
                any = true;
            };
            for (int i = 0; i < 8; ++i)
                if (clip[i].w > kNearW)
                    include(clip[i]);
            // 12 edges: the intersection with the near plane of an edge with one end in front and
            // one behind
            for (int i = 0; i < 8; ++i)
                for (int bit = 1; bit < 8; bit <<= 1)
                {
                    const int j = i | bit;
                    if (j == i)
                        continue;
                    const glm::vec4& a = clip[i];
                    const glm::vec4& b = clip[j];
                    if ((a.w > kNearW) == (b.w > kNearW))
                        continue;
                    const float t = (kNearW - a.w) / (b.w - a.w);
                    include(a + (b - a) * t);
                }
            if (!any)
                return false;
            lo = glm::clamp(lo, glm::vec2(0.0f), glm::vec2(1.0f));
            hi = glm::clamp(hi, glm::vec2(0.0f), glm::vec2(1.0f));
            if (hi.x <= lo.x || hi.y <= lo.y)
                return false;
            rect = glm::vec4(lo, hi);
            return true;
        }

        void AddMotionBox(const glm::vec3& c, const glm::vec3& e)
        {
            glm::vec4 rect;
            if (s_MotionCur && ScreenRect(s_MotionViewProj, c, e, rect))
                s_MotionCur->Rects.push_back(rect);
        }

        // A moving box casts a shadow: the world box is stored with the edge margin the shadow filter softens. Where the
        // shadow falls is found pixel by pixel in TAA (does the ray from the point to the sun hit this box); the ground
        // height is not guessed.
        void AddOccluderBox(const glm::vec3& c, const glm::vec3& e)
        {
            if (!s_MotionCur)
                return;
            s_MotionCur->OccluderBoxes.push_back(glm::vec4(c - e, 0.0f));
            s_MotionCur->OccluderBoxes.push_back(glm::vec4(c + e, 0.0f));
        }

        // moved: how far the box moved since the previous frame, for an object that only slid (no turning, scaling, swaying). Its shadow
        // slides with it, and TAA takes the shadow's history from where the shadow was. A shift along the sun's rays does not move a
        // shadow, so the same shift without its height fits into the two free w's (x in the min corner, z in the max corner). Unknown:
        // Renderer3D::kUnknownShadowShift
        void AddShadowBox(const glm::vec3& c, const glm::vec3& e, const glm::vec3* moved = nullptr)
        {
            if (!s_MotionCur || !s || !s->HasSun || !s_DrawCastsShadows)
                return;
            const float margin = 0.15f + 0.1f * std::max(e.x, std::max(e.y, e.z));
            glm::vec2 shift(Renderer3D::kUnknownShadowShift);
            const glm::vec3& L = s->Sun.Direction;
            if (moved && std::abs(L.y) > 0.05f * glm::length(L))
                shift = { moved->x - L.x / L.y * moved->y, moved->z - L.z / L.y * moved->y };
            s_MotionCur->ShadowBoxes.push_back(glm::vec4(c - e - margin, shift.x));
            s_MotionCur->ShadowBoxes.push_back(glm::vec4(c + e + margin, shift.y));
        }

        // The shift of an object that only slid between two transforms (false when it also turned or changed its size)
        bool SlidOnly(const glm::mat4& now, const glm::mat4& before, const glm::vec3& centre, float radius, glm::vec3& moved)
        {
            moved = glm::vec3(now * glm::vec4(centre, 1.0f)) - glm::vec3(before * glm::vec4(centre, 1.0f));
            float turned = 0.0f;
            for (int col = 0; col < 3; ++col)
                turned = std::max(turned, glm::length(glm::vec3(now[col]) - glm::vec3(before[col])) * radius);
            return turned <= 0.1f * glm::length(moved) + 0.0005f;
        }

        // Did the object move this frame relative to the previous frame (a newly appearing object counts as moving
        // too). prevOut: the previous transform (none for a newly appearing object)
        bool TrackMeshMotion(const void* mesh, const glm::mat4& transform, const glm::mat4** prevOut = nullptr, uint64_t* keyOut = nullptr)
        {
            if (prevOut)
                *prevOut = nullptr;
            if (!s_MotionCur)
                return false;
            const uint64_t key = MotionKey(s_MotionCur->Occurrence, s_MotionCur->IdentityOccurrence, mesh);
            if (keyOut)
                *keyOut = key;
            s_MotionCur->Cur[key] = transform;
            auto it = s_MotionCur->Prev.find(key);
            if (it == s_MotionCur->Prev.end())
                return true;
            const glm::mat4& prev = it->second;
            if (prevOut)
                *prevOut = &prev;
            for (int col = 0; col < 3; ++col)
                for (int row = 0; row < 3; ++row)
                    if (std::abs(prev[col][row] - transform[col][row]) > 1e-5f)
                        return true;
            for (int row = 0; row < 3; ++row)
                if (std::abs(prev[3][row] - transform[3][row]) > 1e-4f)
                    return true;
            return false;
        }

        // The on-screen equivalent of only the object's own motion (pixels): the 8 corners of the bounding box with the two transforms
        // in the same view-projection
        float ScreenMotionPx(const Mesh& mesh, const glm::mat4& cur, const glm::mat4& prev)
        {
            const glm::vec3 c = mesh.GetBoundsCenter(), e = mesh.GetBoundsExtents();
            const glm::vec2 half(0.5f * (float)s->Camera.ViewportWidth, 0.5f * (float)s->Camera.ViewportHeight);
            float maxPx = 0.0f;
            for (int i = 0; i < 8; ++i)
            {
                const glm::vec4 p(c + glm::vec3((i & 1) ? e.x : -e.x, (i & 2) ? e.y : -e.y, (i & 4) ? e.z : -e.z), 1.0f);
                const glm::vec4 a = s_MotionViewProj * (cur * p), b = s_MotionViewProj * (prev * p);
                if (a.w <= 1e-4f || b.w <= 1e-4f)
                    return 1e9f;
                maxPx = std::max(maxPx, glm::length((glm::vec2(a) / a.w - glm::vec2(b) / b.w) * half));
            }
            return maxPx;
        }

        // 334 / 351: the transform the moving object's old place (the opened area mark, w = 2) is drawn with. The old place is marked with this frame's camera
        // at the object's previous world transform: correct while the camera is still. A camera-attached object (first person arms and weapon)
        // moves in the world together with the camera but barely moves on screen; when the previous world transform was drawn with this frame's camera,
        // the nearby arms looked like an "old place" over a large part of the screen: while jumping / walking TAA and TAAU dropped the history
        // there every frame, and the raw internal resolution frame (a stair-stepped shadow edge, broken lines, doubled targets) showed.
        // If the object's displacement relative to the camera is less than half its displacement in the world (the object goes along with the camera) the old place
        // is the object's previous-frame pose relative to the camera expressed in this frame's camera (the screen place in the previous frame)
        glm::mat4 CoverageTransform(const glm::vec3& c, const glm::vec3& e, const glm::mat4& cur, const glm::mat4& prev)
        {
            if (!s_MotionHasPrevView)
                return prev;
            // In camera space (metres): if the displacement relative to the camera is less than half the one in the world the
            // object goes along with the camera. Not measured with the projection: the corners of the box of the arms very close
            // to the camera ended up behind the camera
            float worldD = 0.0f, viewD = 0.0f;
            for (int i = 0; i < 8; ++i)
            {
                const glm::vec4 p(c + glm::vec3((i & 1) ? e.x : -e.x, (i & 2) ? e.y : -e.y, (i & 4) ? e.z : -e.z), 1.0f);
                const glm::vec4 wc = cur * p, wp = prev * p;
                worldD = std::max(worldD, glm::length(glm::vec3(wc) - glm::vec3(wp)));
                viewD = std::max(viewD, glm::length(glm::vec3(s_MotionView * wc) - glm::vec3(s_MotionPrevView * wp)));
            }
            if (worldD > 1e-5f && viewD < 0.5f * worldD)
                return glm::inverse(s_MotionView) * s_MotionPrevView * prev;
            return prev;
        }
    }

    void Renderer3D::MarkMovingBounds(const glm::vec3& center, const glm::vec3& extents)
    {
        // Particles are drawn after the scene ends (EndScene): the motion record is closed, the record of the view being
        // drawn now (with the view-projection of BeginScene) is used
        if (!s_MotionCur && PostProcessStack::WantsMotionData())
        {
            auto it = s_Motion.find(PostProcessStack::GetCurrentStack());
            if (it != s_Motion.end())
            {
                s_MotionCur = &it->second;
                AddMotionBox(center, extents);
                s_MotionCur = nullptr;
            }
            return;
        }
        AddMotionBox(center, extents);
    }

    void Renderer3D::SubmitQuadVelocity(const glm::mat4& quadCur, const glm::mat4& quadPrev, bool replaced, const std::shared_ptr<Texture2D>& cutout,
                                        const glm::vec2& uvScale, const glm::vec2& uvOffset, float alphaClip)
    {
        // Sprites are drawn after the scene ends (EndScene): like MarkMovingBounds the record of the view being drawn now is
        // used
        MotionTrack* track = s_MotionCur;
        if (!track)
        {
            if (!PostProcessStack::WantsMotionData())
                return;
            auto it = s_Motion.find(PostProcessStack::GetCurrentStack());
            if (it == s_Motion.end())
                return;
            track = &it->second;
        }
        if (!s_PlaneMesh)
            return;
        MotionTrack::VelocityDraw v;
        v.MeshRef = s_PlaneMesh;
        v.Draw = s_PlaneMesh.get();
        v.Cur = quadCur;
        v.Prev = replaced ? quadCur : quadPrev;
        v.Cover = v.Prev;
        v.Cull = 0;
        v.Exact = !replaced;
        v.Replaced = replaced;
        if (cutout)
        {
            v.Cutout = cutout;
            v.AlphaClip = alphaClip;
            v.UVScale = uvScale;
            v.UVOffset = uvOffset;
        }
        track->Velocity.push_back(std::move(v));
    }

    void Renderer3D::SetDrawIdentity(uint64_t identity)
    {
        s_DrawIdentity = identity;
    }

    bool Renderer3D::HasVelocityDraws(const void* view)
    {
        auto it = s_Motion.find(view);
        if (it == s_Motion.end())
            return false;
        if (!it->second.Velocity.empty() || !it->second.SkinnedVelocity.empty() || !it->second.SettledTransparent.empty())
            return true;
        // The old place of a deleted / hidden object is marked in this pass too
        for (const auto& [key, f] : it->second.PrevFoot)
            if (!it->second.Cur.count(key))
                return true;
        return false;
    }

    namespace
    {
        // The last consumed point / spot light energy per view (the TAA light change) and the trace of short changes (a
        // muzzle flash)
        struct LightEnergy
        {
            float Sum = 0.0f;
            int Count = 0;
            bool Valid = false;
            int ChangeRun = 0;          // the number of consecutive changing frames
            int LastRun = 0;            // the length of the last change that ended
            int SinceChange = 1 << 20;  // frames since the last change
        };
        std::unordered_map<const void*, LightEnergy>& LightEnergies()
        {
            static std::unordered_map<const void*, LightEnergy> s_LightEnergy;
            return s_LightEnergy;
        }

        bool LightingDiffers(const LightEnergy& last, float& sum, int& count)
        {
            sum = 0.0f;
            for (int i = 0; i < s->PointCount; ++i)
            {
                const glm::vec4& c = s->Lights.PointLights[i].ColorIntensity;
                sum += c.r + c.g + c.b;
            }
            for (int i = 0; i < s->SpotCount; ++i)
            {
                const glm::vec4& c = s->Lights.SpotLights[i].ColorIntensity;
                sum += c.r + c.g + c.b;
            }
            count = s->PointCount + s->SpotCount;
            return last.Valid && (count != last.Count || std::abs(sum - last.Sum) > 0.02f * std::max(sum, last.Sum) + 1e-3f);
        }

        // The sharp mip bias (-1) of temporal anti-aliasing at native resolution is turned off during a short light change (a
        // muzzle flash): TAA does not write the flash frames into the history, it only shows them; in these frames sampling the
        // jittered single-frame thin texture lines (stairs, a ramp) a mip sharper made the lines flicker when firing (measured: 20
        // % more with a bias of -1). After the flash the bias returns slowly in ~10 frames (so the history does not sharpen all at
        // once); for a change lasting longer than 45 frames (a flickering torch, continuous fire) the sharpness comes back on
        // Not where the change is taken out of what is accumulated (TAAU): nothing flickers there, and every shot and every brake light made all the textures in view soft for a third of a
        // second (the grain of the asphalt behind a starting car 0.43 of SSAA's contrast)
        float LightingLodScale(const void* view)
        {
            if (PostProcessStack::AreLightChangesSplit(view))
                return 1.0f;
            auto& map = LightEnergies();
            auto it = map.find(view);
            if (it == map.end())
                return 1.0f;
            const LightEnergy& last = it->second;
            float sum = 0.0f;
            int count = 0;
            const bool changing = LightingDiffers(last, sum, count);
            constexpr int kShortChange = 45;   // ~0.75 s: a muzzle flash fades quickly, a longer change counts as a continuous light
            // For a long change the sharpness comes back on smoothly in 10 frames (no sudden sharpening jump)
            auto longRun = [](int run) { return glm::clamp((float)(run - kShortChange) / 10.0f, 0.0f, 1.0f); };
            if (changing)
                return longRun(last.ChangeRun + 1);
            if (last.ChangeRun > 0)
                return longRun(last.ChangeRun);   // the change ended this frame
            if (last.LastRun == 0 || last.LastRun > kShortChange + 10)
                return 1.0f;
            return glm::clamp((float)(last.SinceChange - 2) / 10.0f, 0.0f, 1.0f);
        }
    }

    namespace
    {
        struct TransientRecord
        {
            glm::vec3 Stable{ 0.0f }, Last{ 0.0f };
            int SameRun = 0;
            uint64_t Seen = 0;
        };
        struct TransientTracker
        {
            std::unordered_map<uint64_t, TransientRecord> Lights;
            uint64_t Frame = 0;
        };
        std::unordered_map<const void*, TransientTracker>& TransientTrackers()
        {
            static std::unordered_map<const void*, TransientTracker> s_Trackers;
            return s_Trackers;
        }
    }

    bool Renderer3D::GetTransientLights(const void* view, bool historyValid, TransientLights& out)
    {
        out.PointCount = out.SpotCount = 0;
        if (!s)
            return false;
        TransientTracker& t = TransientTrackers()[view];
        if (!historyValid)
            t.Lights.clear();
        const bool fresh = t.Lights.empty() && t.Frame == 0;
        ++t.Frame;
        // A short change: shorter than 6 frames (a muzzle flash burns for one to a few frames and its intensity fades); after
        // that the steady value approaches in 30 frames
        constexpr int kSteadyFrames = 6;
        constexpr int kRampFrames = 30;
        auto update = [&](uint64_t id, const glm::vec3& color) -> glm::vec3 {
            auto it = t.Lights.find(id);
            if (it == t.Lights.end())
            {
                TransientRecord r;
                // A light existing while there is no view history is steady; with a history a newly visible
                // light is a short change
                r.Stable = (!historyValid || fresh) ? color : glm::vec3(0.0f);
                r.Last = color;
                it = t.Lights.emplace(id, r).first;
            }
            else
            {
                TransientRecord& r = it->second;
                const float scale = std::max(std::max(std::abs(color.r), std::abs(color.g)), std::max(std::abs(color.b), 1e-3f));
                const bool same = glm::all(glm::lessThanEqual(glm::abs(color - r.Last), glm::vec3(0.01f * scale + 1e-4f)));
                r.SameRun = same ? r.SameRun + 1 : 0;
                r.Last = color;
            }
            TransientRecord& r = it->second;
            r.Seen = t.Frame;
            if (r.SameRun >= kSteadyFrames)
            {
                const int left = std::max(1, kSteadyFrames + kRampFrames - r.SameRun);
                r.Stable += (color - r.Stable) / (float)left;
            }
            return color - r.Stable;
        };
        auto significant = [](const glm::vec3& d) { return std::max(std::max(std::abs(d.r), std::abs(d.g)), std::abs(d.b)) > 1e-3f; };
        for (int i = 0; i < s->PointCount; ++i)
        {
            if (!s->PointIds[i])
                continue;
            const auto& gpu = s->Lights.PointLights[i];
            const glm::vec3 d = update(s->PointIds[i], glm::vec3(gpu.ColorIntensity));
            if (!significant(d) || out.PointCount >= kMaxTransientLights)
                continue;
            TransientLight& l = out.Points[out.PointCount++];
            l.PositionRange = gpu.PositionRange;
            l.Color = glm::vec4(d, 0.0f);
            l.Attenuation = gpu.Attenuation;
            l.Profile0 = gpu.Profile0;
            l.Profile1 = gpu.Profile1;
        }
        for (int i = 0; i < s->SpotCount; ++i)
        {
            if (!s->SpotIds[i])
                continue;
            const auto& gpu = s->Lights.SpotLights[i];
            // Spot and point light IDs may be on the same entity: separate records
            const glm::vec3 d = update(s->SpotIds[i] ^ (1ull << 63), glm::vec3(gpu.ColorIntensity));
            if (!significant(d) || out.SpotCount >= kMaxTransientLights)
                continue;
            TransientLight& l = out.Spots[out.SpotCount++];
            l.PositionRange = gpu.PositionRange;
            l.Color = glm::vec4(d, 0.0f);
            l.Direction = gpu.DirectionCosOuter;
            l.Attenuation = gpu.AttenuationCosInner;
            l.Profile0 = gpu.Profile0;
            l.Profile1 = gpu.Profile1;
        }
        for (auto it = t.Lights.begin(); it != t.Lights.end();)
            it = it->second.Seen == t.Frame ? std::next(it) : t.Lights.erase(it);
        return out.PointCount + out.SpotCount > 0;
    }

    bool Renderer3D::ConsumeLightingChange(const void* view)
    {
        if (!s)
            return false;
        float sum = 0.0f;
        int count = 0;
        LightEnergy& last = LightEnergies()[view];
        const bool changed = LightingDiffers(last, sum, count);
        if (changed)
        {
            ++last.ChangeRun;
            last.SinceChange = 0;
        }
        else
        {
            if (last.ChangeRun > 0)
                last.LastRun = last.ChangeRun;
            last.ChangeRun = 0;
            last.SinceChange = std::min(last.SinceChange + 1, 1 << 20);
        }
        last.Sum = sum;
        last.Count = count;
        last.Valid = true;
        return changed;
    }

    bool Renderer3D::ConsumeSceneLightChange(const void* view)
    {
        if (!s)
            return false;
        // Compared with the values of the last yes and not with the previous frame's: a sun that moves slowly answers yes now and then, not in every frame and not never
        struct SceneLight
        {
            glm::vec3 Direction{ 0.0f };
            std::array<glm::vec4, 6> Values{};   // (w: the sun is on, the ambient light's strength, the fog is on)
            bool Valid = false;
        };
        static std::unordered_map<const void*, SceneLight> s_SceneLights;
        const FrameUBO& f = s->Frame;
        SceneLight now;
        now.Direction = glm::vec3(f.SunDirection);
        now.Values = { glm::vec4(glm::vec3(f.SunColor), f.SunDirection.w), f.AmbientSkyColor, f.AmbientEquatorColor, f.AmbientGroundColor, f.IrradianceSH[0], f.FogColor };
        now.Valid = true;
        SceneLight& last = s_SceneLights[view];
        bool changed = !last.Valid || glm::length(now.Direction - last.Direction) > 0.01f;   // 0.6 degrees
        for (size_t i = 0; i < now.Values.size() && !changed; ++i)
        {
            const auto differs = [](float a, float b, float scale) { return std::abs(a - b) > 0.03f * scale + 1e-3f; };
            const glm::vec4 &a = now.Values[i], &b = last.Values[i];
            const float brightest = std::max({ a.r, a.g, a.b, b.r, b.g, b.b });
            changed = differs(a.r, b.r, brightest) || differs(a.g, b.g, brightest) || differs(a.b, b.b, brightest) || differs(a.a, b.a, std::max(a.a, b.a));
        }
        if (changed)
            last = now;
        return changed;
    }

    namespace
    {
        std::shared_ptr<Shader> s_VelocityShader, s_VelocitySkinnedShader, s_ReactiveMeshShader;

        void ReleaseVelocityResources()
        {
            s_VelocityShader.reset();
            s_VelocitySkinnedShader.reset();
            s_ReactiveMeshShader.reset();
            s_Motion.clear();
            s_MotionCur = nullptr;
            // The GBAA / SRAA geometry lists keep the meshes alive, the shaders are GL objects: released before the context
            // closes
            s_Geometry.clear();
            s_GeometryCur = nullptr;
            s_GBAAShader.reset();
            s_SRAAShader.reset();
            s_EdgeTriangles.clear();
        }

        const EdgeTriangles& GetEdgeTriangles(const Mesh& mesh)
        {
            EdgeTriangles& e = s_EdgeTriangles[&mesh];
            e.LastPass = s_EdgePass;
            if (e.Array && e.Content == mesh.GetContentId())
                return e;
            const auto& vertices = mesh.GetVertices();
            const auto& indices = mesh.GetIndices();
            std::vector<glm::vec3> corners;
            corners.reserve(indices.size() * 3);
            for (size_t i = 0; i + 2 < indices.size(); i += 3)
                for (int corner = 0; corner < 3; ++corner)
                    for (int k = 0; k < 3; ++k)
                        corners.push_back(vertices[indices[i + k]].Position);
            e.Content = mesh.GetContentId();
            e.Vertices = (uint32_t)(corners.size() / 3);
            e.Array = VertexArray::Create();
            if (!corners.empty())
            {
                auto buffer = VertexBuffer::Create(&corners[0].x, (uint32_t)(corners.size() * sizeof(glm::vec3)));
                buffer->SetLayout({ { ShaderDataType::Float3, "a_Corner0" }, { ShaderDataType::Float3, "a_Corner1" }, { ShaderDataType::Float3, "a_Corner2" } });
                e.Array->AddVertexBuffer(buffer);
            }
            return e;
        }

        // The pixels covered by a moving transparent mesh are written into the TAA reactive mask (LEQUAL against this view's
        // scene depth, no depth writes, max blending). False if the mask cannot be used in this view
        bool DrawReactiveMesh(const Mesh& mesh, const glm::mat4& transform, const Material* material)
        {
            if (!mesh.GetVertexArray() || mesh.GetIndexCount() == 0)
                return false;
            if (!s_ReactiveMeshShader)
                s_ReactiveMeshShader = Shader::Create("Engine/src/Shaders/3D/ReactiveMask.cqsh");
            if (!s_ReactiveMeshShader || !s_ReactiveMeshShader->IsValid())
                return false;
            if (!PostProcessStack::BeginReactiveDraw())
                return false;
            const GLboolean blend = glIsEnabled(GL_BLEND), depthTest = glIsEnabled(GL_DEPTH_TEST), cull = glIsEnabled(GL_CULL_FACE);
            GLboolean depthMask = GL_TRUE;
            glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
            GLint depthFunc = GL_LESS;
            glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
            glEnable(GL_BLEND);
            glBlendEquation(GL_MAX);
            glBlendFunc(GL_ONE, GL_ONE);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LEQUAL);
            glDepthMask(GL_FALSE);
            glDisable(GL_CULL_FACE);
            s_ReactiveMeshShader->Bind();
            s_ReactiveMeshShader->SetMat4("u_ViewProjection", s_MotionViewProj);
            s_ReactiveMeshShader->SetMat4("u_Transform", transform);
            // The coverage is the alpha in the transparent draw (texture alpha x opacity): what is behind the transparent part of
            // the texture is not marked. For a world-aligned / graph material the alpha is computed differently: every pixel it
            // covers, as before
            const bool textured = material && material->AlbedoMap && !material->WorldAligned && !material->MaterialShader;
            s_ReactiveMeshShader->SetInt("u_UseTexture", textured ? 1 : 0);
            if (textured)
            {
                material->AlbedoMap->Bind(0);
                s_ReactiveMeshShader->SetInt("u_AlbedoMap", 0);
                s_ReactiveMeshShader->SetFloat("u_Opacity", material->Opacity);
                s_ReactiveMeshShader->SetFloat2("u_UVScale", material->Tiling);
                s_ReactiveMeshShader->SetFloat2("u_UVOffset", material->Offset);
            }
            RenderCommand::DrawIndexed(mesh.GetVertexArray(), mesh.GetIndexCount());
            glBlendEquation(GL_FUNC_ADD);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            if (!blend)
                glDisable(GL_BLEND);
            if (!depthTest)
                glDisable(GL_DEPTH_TEST);
            if (cull)
                glEnable(GL_CULL_FACE);
            glDepthFunc((GLenum)depthFunc);
            glDepthMask(depthMask);
            PostProcessStack::EndReactiveDraw();
            return true;
        }
    }

    bool Renderer3D::HasLateReactive(const void* view)
    {
        auto it = s_Motion.find(view);
        return it != s_Motion.end() && !it->second.LateReactive.empty();
    }

    // The moving transparent meshes of a multisampled scene: into the bound framebuffer (reactive mask + the resolved scene depth)
    // LEQUAL, no depth writes, max blending
    bool Renderer3D::RenderLateReactive(const void* view, const glm::mat4& jitteredViewProj)
    {
        auto it = s_Motion.find(view);
        if (it == s_Motion.end() || it->second.LateReactive.empty())
            return false;
        if (!s_ReactiveMeshShader)
            s_ReactiveMeshShader = Shader::Create("Engine/src/Shaders/3D/ReactiveMask.cqsh");
        if (!s_ReactiveMeshShader || !s_ReactiveMeshShader->IsValid())
            return false;
        const GLboolean blend = glIsEnabled(GL_BLEND), depthTest = glIsEnabled(GL_DEPTH_TEST), cull = glIsEnabled(GL_CULL_FACE);
        GLboolean depthMask = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        GLint depthFunc = GL_LESS;
        glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
        glEnable(GL_BLEND);
        glBlendEquation(GL_MAX);
        glBlendFunc(GL_ONE, GL_ONE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        s_ReactiveMeshShader->Bind();
        s_ReactiveMeshShader->SetMat4("u_ViewProjection", jitteredViewProj);
        s_ReactiveMeshShader->SetInt("u_UseTexture", 0);   // the material is unknown in a multisampled scene: every pixel it covers
        bool drew = false;
        for (const auto& f : it->second.LateReactive)
        {
            if (!f.MeshRef || !f.MeshRef->GetVertexArray() || f.MeshRef->GetIndexCount() == 0)
                continue;
            s_ReactiveMeshShader->SetMat4("u_Transform", f.Transform);
            RenderCommand::DrawIndexed(f.MeshRef->GetVertexArray(), f.MeshRef->GetIndexCount());
            drew = true;
        }
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (!blend)
            glDisable(GL_BLEND);
        if (!depthTest)
            glDisable(GL_DEPTH_TEST);
        if (cull)
            glEnable(GL_CULL_FACE);
        glDepthFunc((GLenum)depthFunc);
        glDepthMask(depthMask);
        return drew;
    }

    bool Renderer3D::RenderGeometry(const void* view, GeometryPass pass, const glm::mat4& viewProj, const glm::vec2& viewportSize)
    {
        auto it = s_Geometry.find(view);
        if (it == s_Geometry.end() || it->second.empty())
            return false;
        const bool edges = pass == GeometryPass::GBAAEdges;
        std::shared_ptr<Shader>& sh = edges ? s_GBAAShader : s_SRAAShader;
        if (!sh && !edges)
            sh = Shader::Create("Engine/src/Shaders/3D/SRAAGeometry.cqsh");
        if (!sh && edges)
        {
            // Only OpenGL has a geometry stage here: the layers for the other graphics APIs draw with a vertex and a fragment shader (OpenGL ES 3.2 has
            // one too, but no "noperspective")
            s_GBAAPlain = RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL || GLProfile::Current().ES;
            if (!s_GBAAPlain)
                sh = Shader::Create("Engine/src/Shaders/3D/GBAAEdges.cqsh");
            if (!sh || !sh->IsValid())
            {
                s_GBAAPlain = true;
                sh = Shader::Create("Engine/src/Shaders/3D/GBAAEdgesPlain.cqsh");
            }
        }
        if (!sh || !sh->IsValid())
            return false;
        GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), cullFace = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
        GLboolean offsetFill = glIsEnabled(GL_POLYGON_OFFSET_FILL);
        GLint depthFunc = GL_LESS, cullMode = GL_BACK;
        GLboolean depthMask = GL_TRUE;
        glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
        glGetIntegerv(GL_CULL_FACE_MODE, &cullMode);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        if (pass == GeometryPass::GBAAEdges)
        {
            // LEQUAL against the scene depth (pulled forward a little): only the edge info of the visible
            // surface is written
            glDepthFunc(GL_LEQUAL);
            glDepthMask(GL_FALSE);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-1.0f, -1.0f);
        }
        else
        {
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
            glDisable(GL_POLYGON_OFFSET_FILL);
        }
        sh->Bind();
        sh->SetMat4("u_ViewProj", viewProj);
        sh->SetFloat2("u_ViewportSize", viewportSize);
        if (edges)
        {
            ++s_EdgePass;
            s_ScenesWithoutEdges = 0;
        }
        bool drew = false;
        for (const auto& d : it->second)
        {
            if (!d.Edge || d.Type != GeometryDraw::Kind::Mesh || !d.Draw || !d.Draw->GetVertexArray())
                continue;
            if (d.Cull == 0)
                glDisable(GL_CULL_FACE);
            else
            {
                glEnable(GL_CULL_FACE);
                glCullFace(d.Cull == 2 ? GL_FRONT : GL_BACK);
            }
            sh->SetMat4("u_Transform", d.Transform);
            if (edges && s_GBAAPlain)
            {
                const EdgeTriangles& triangles = GetEdgeTriangles(*d.Draw);
                if (triangles.Vertices == 0)
                    continue;
                triangles.Array->Bind();
                glDrawArrays(GL_TRIANGLES, 0, (GLsizei)triangles.Vertices);
            }
            else
                RenderCommand::DrawIndexed(d.Draw->GetVertexArray(), d.Draw->GetIndexCount());
            drew = true;
        }
        if (edges && s_EdgePass % 256 == 0)   // meshes that were not drawn for a while (a deleted one leaves its address behind)
            std::erase_if(s_EdgeTriangles, [](const auto& e) { return s_EdgePass - e.second.LastPass > 256; });
        if (depthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
        if (cullFace) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
        if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        if (offsetFill) glEnable(GL_POLYGON_OFFSET_FILL); else glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthFunc((GLenum)depthFunc);
        glCullFace((GLenum)cullMode);
        glDepthMask(depthMask);
        return drew;
    }

    uint64_t Renderer3D::GetGeometryDepthSignature(const void* view) { return GetExactDepthDraws(view, nullptr); }

    bool ExactDepthScreenRect(const glm::mat4& viewProj, const glm::vec3& center, const glm::vec3& extents, glm::vec4& rect) { return ScreenRect(viewProj, center, extents, rect); }

    uint64_t GetExactDepthDraws(const void* view, std::vector<ExactDepthDraw>* draws)
    {
        if (draws)
            draws->clear();
        auto it = s_Geometry.find(view);
        if (it == s_Geometry.end() || it->second.empty() || (s && s->Wireframe))
            return 0;
        uint64_t h = 0xCBF29CE484222325ull;
        auto mix = [&h](const void* data, size_t size) {
            const unsigned char* p = (const unsigned char*)data;
            for (size_t i = 0; i < size; ++i)
            {
                h ^= p[i];
                h *= 0x100000001B3ull;
            }
        };
        auto mixValue = [&mix](const auto& v) { mix(&v, sizeof(v)); };
        uint64_t all = 0xCBF29CE484222325ull ^ it->second.size();
        for (const auto& d : it->second)
        {
            if (d.WindParams.y > 0.0f || d.Morph != 0)
                return 0;
            h = 0xCBF29CE484222325ull;
            mixValue(d.Type);
            mixValue(d.Draw);
            mixValue(d.Transform);
            mixValue(d.Cull);
            const Texture2D* cutout = d.Cutout.get();
            mixValue(cutout);
            mixValue(d.AlphaClip);
            mixValue(d.Alpha);
            mixValue(d.UVScale);
            mixValue(d.UVOffset);
            mixValue(d.InstanceBuffer);
            mixValue(d.FirstInstance);
            mixValue(d.InstanceCount);
            const SkinnedMesh* skinned = d.SkinnedRef.get();
            mixValue(skinned);
            if (d.Bones && !d.Bones->empty())
                mix(d.Bones->data(), d.Bones->size() * sizeof(glm::mat4));
            all = (all ^ h) * 0x100000001B3ull;
            if (draws)
            {
                ExactDepthDraw one;
                one.Signature = h;
                if (d.Type == GeometryDraw::Kind::Skinned)
                {
                    one.Center = d.BoxCenter;
                    one.Extents = d.BoxExtents;
                }
                else if (d.Type == GeometryDraw::Kind::Mesh && d.Draw && d.Draw->GetBoundsRadius() > 0.0f)
                    Renderer3D::TransformBox(d.Transform, d.Draw->GetBoundsCenter(), d.Draw->GetBoundsExtents(), one.Center, one.Extents);
                draws->push_back(one);
            }
        }
        return all == 0 ? 1 : all;
    }

    bool Renderer3D::RenderGeometryDepth(const void* view, const glm::mat4& viewProj)
    {
        auto it = s_Geometry.find(view);
        if (it == s_Geometry.end() || it->second.empty() || (s && s->Wireframe))
            return false;
        const std::shared_ptr<Shader> depth = s_ShadowPass.GetDepthShader();
        const std::shared_ptr<Shader> skinned = s_ShadowPass.GetSkinnedDepthShader();
        const std::shared_ptr<Shader> instanced = s_ShadowPass.GetInstancedDepthShader();
        if (!depth)
            return false;
        const GLboolean cullFace = glIsEnabled(GL_CULL_FACE);
        GLint cullMode = GL_BACK;
        glGetIntegerv(GL_CULL_FACE_MODE, &cullMode);
        auto setCull = [](int c) {
            if (c == 0)
                glDisable(GL_CULL_FACE);
            else
            {
                glEnable(GL_CULL_FACE);
                glCullFace(c == 2 ? GL_FRONT : GL_BACK);
            }
        };
        // The program is bound only when it changes; an alpha-tested draw binds its own program
        const Shader* bound = nullptr;
        auto use = [&](const std::shared_ptr<Shader>& sh) {
            if (bound == sh.get())
                return;
            sh->Bind();
            sh->SetMat4("u_LightSpaceMatrix", viewProj);
            bound = sh.get();
        };
        const float windTime = GetWindTime();
        const std::vector<glm::mat4>* lastBones = nullptr;
        bool drew = false;
        for (const auto& d : it->second)
        {
            if (d.Type == GeometryDraw::Kind::Mesh)
            {
                if (!d.Draw || !d.Draw->GetVertexArray())
                    continue;
                setCull(d.Cull);
                // As in the main draw: while wind is on (time, 1, parameters)
                const glm::vec4 windUniform = d.WindParams.y > 0.0f ? glm::vec4(windTime, 1.0f, d.WindParams.x, d.WindParams.y) : glm::vec4(0.0f);
                if (d.Cutout && s_ShadowPass.CutoutReady())
                {
                    s_ShadowPass.DrawCutout(*d.Draw, d.Transform, viewProj, *d.Cutout, d.AlphaClip, d.Alpha, d.UVScale, d.UVOffset, d.Wind, windUniform);
                    bound = nullptr;
                }
                else
                {
                    use(depth);
                    depth->SetMat4("u_Transform", d.Transform);
                    depth->SetFloat4("u_TreeWind", d.Wind);
                    depth->SetFloat4("u_TreeWindParams", windUniform);
                    RenderCommand::DrawIndexed(d.Draw->GetVertexArray(), d.Draw->GetIndexCount());
                }
                drew = true;
            }
            else if (d.Type == GeometryDraw::Kind::Instanced)
            {
                if (!instanced || !d.Draw || !d.Draw->GetVertexArray() || !d.InstanceBuffer || d.InstanceCount == 0)
                    continue;
                setCull(d.Cull);
                use(instanced);
                instanced->SetMat4("u_Transform", d.Transform);
                BindInstanceAttributes(*d.Draw, d.InstanceBuffer, d.FirstInstance);
                glDrawElementsInstanced(GL_TRIANGLES, (GLsizei)d.Draw->GetIndexCount(), GL_UNSIGNED_INT, nullptr, (GLsizei)d.InstanceCount);
                UnbindInstanceAttributes(*d.Draw);
                drew = true;
            }
            else if (d.Type == GeometryDraw::Kind::Skinned)
            {
                if (!skinned || !d.SkinnedRef || !d.SkinnedRef->GetVertexArray() || !d.Bones || d.Bones->empty())
                    continue;
                setCull(d.Cull);
                use(skinned);
                skinned->SetMat4("u_Transform", d.Transform);
                if (lastBones != d.Bones.get())
                {
                    SetBonePalette(skinned, d.Bones->data(), (uint32_t)d.Bones->size());
                    lastBones = d.Bones.get();
                }
                SetMorphDeltas(skinned, d.Morph);
                RenderCommand::DrawIndexed(d.SkinnedRef->GetVertexArray(), d.SkinnedRef->GetIndexCount());
                drew = true;
            }
        }
        // Uniforms are written to the bound program: the blend shape is turned off only while the skinned program is still bound
        // (writing to its location while another program is bound gives GL_INVALID_OPERATION; the next skinned draw writes its own
        // value anyway)
        if (skinned && bound == skinned.get())
            SetMorphDeltas(skinned, 0u);
        glBindVertexArray(0);
        if (cullFace) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
        glCullFace((GLenum)cullMode);
        return drew;
    }

    bool Renderer3D::HasAppearedObjects(const void* view)
    {
        auto it = s_Motion.find(view);
        // In a view's first frame everything "appears": the startup warm-up is in
        // TakeTemporalWarmup
        if (it == s_Motion.end() || it->second.Prev.empty())
            return false;
        for (const auto& [key, f] : it->second.CurFoot)
            if (!it->second.Prev.count(key))
                return true;
        return false;
    }

    bool Renderer3D::HasVanishedObjects(const void* view)
    {
        auto it = s_Motion.find(view);
        if (it == s_Motion.end())
            return false;
        for (const auto& [key, f] : it->second.PrevFoot)
            if (!it->second.Cur.count(key))
                return true;
        return false;
    }

    bool Renderer3D::RenderVelocity(const void* view, const glm::mat4& jitteredViewProj, const glm::mat4& viewProj, const glm::mat4& prevViewProj)
    {
        auto it = s_Motion.find(view);
        if (it == s_Motion.end())
            return false;
        // Is there a deleted / hidden opaque object (its old place must be marked even without a
        // moving object)
        bool vanished = false;
        for (const auto& [key, f] : it->second.PrevFoot)
            if (!it->second.Cur.count(key))
            {
                vanished = true;
                break;
            }
        it->second.VelocityRects.clear();
        it->second.VelocityRectsKnown = true;
        if (it->second.Velocity.empty() && it->second.SkinnedVelocity.empty() && !vanished && it->second.SettledTransparent.empty())
            return false;
        // Where the draws below can reach
        {
            MotionTrack& track = it->second;
            const auto add = [&](const glm::mat4& transform, const glm::vec3& center, const glm::vec3& extents)
            {
                glm::vec3 c, e;
                TransformBox(transform, center, extents, c, e);
                glm::vec4 rect;
                if (ScreenRect(jitteredViewProj, c, e, rect))
                    track.VelocityRects.push_back(rect);
            };
            const auto addMesh = [&](const Mesh* mesh, const glm::mat4& transform)
            {
                if (!mesh)
                    return;
                if (mesh->GetBoundsRadius() > 0.0f)
                    add(transform, mesh->GetBoundsCenter(), mesh->GetBoundsExtents());
                else
                    track.VelocityRectsKnown = false;
            };
            for (const auto& d : track.Velocity)
            {
                if (d.WindParams.y > 0.0f)
                    track.VelocityRectsKnown = false;   // a swaying tree leaves its box
                addMesh(d.Draw, d.Cur);
                addMesh(d.Draw, d.Cover);
            }
            for (const auto& d : track.SkinnedVelocity)
            {
                if (!d.HasBounds || std::any_of(d.Morph.begin(), d.Morph.end(), [](uint32_t texture) { return texture != 0; }))
                    track.VelocityRectsKnown = false;
                else
                {
                    add(d.Cur, d.BoundsCenter, d.BoundsExtents);
                    add(d.Cover, d.BoundsCenter, d.BoundsExtents);
                }
            }
            for (const auto& [key, f] : track.PrevFoot)
                if (!track.Cur.count(key))
                    addMesh(f.MeshRef.get(), f.Transform);
            for (const auto& f : track.SettledTransparent)
                addMesh(f.MeshRef.get(), f.Transform);
        }
        if (!s_VelocityShader)
            s_VelocityShader = Shader::Create("Engine/src/Shaders/3D/Velocity.cqsh");
        if (!s_VelocitySkinnedShader)
            s_VelocitySkinnedShader = Shader::Create("Engine/src/Shaders/3D/VelocitySkinned.cqsh");
        // State: LEQUAL against the scene depth (pulled forward a little), no depth / blend writes; the caller binds the
        // framebuffer
        GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), cullFace = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
        GLboolean offsetFill = glIsEnabled(GL_POLYGON_OFFSET_FILL);
        GLint depthFunc = GL_LESS, cullMode = GL_BACK;
        GLboolean depthMask = GL_TRUE;
        glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
        glGetIntegerv(GL_CULL_FACE_MODE, &cullMode);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glDisable(GL_BLEND);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1.0f, -1.0f);
        bool drew = false;
        auto setCull = [](int cull) {
            if (cull == 0)
                glDisable(GL_CULL_FACE);
            else
            {
                glEnable(GL_CULL_FACE);
                glCullFace(cull == 2 ? GL_FRONT : GL_BACK);
            }
        };
        if (s_VelocityShader && s_VelocityShader->IsValid())
        {
            auto& sh = s_VelocityShader;
            sh->Bind();
            sh->SetMat4("u_ViewProjJittered", jitteredViewProj);
            sh->SetMat4("u_ViewProj", viewProj);
            sh->SetMat4("u_PrevViewProj", prevViewProj);
            for (const auto& d : it->second.Velocity)
            {
                if (!d.Draw || !d.Draw->GetVertexArray())
                    continue;
                setCull(d.Cull);
                sh->SetMat4("u_Transform", d.Cur);
                sh->SetMat4("u_PrevTransform", d.Prev);
                sh->SetFloat("u_Exact", d.Exact ? 1.0f : 0.5f);
                sh->SetInt("u_Replaced", d.Replaced ? 1 : 0);
                // Tree wind: vertices swaying at the current and previous frame's time (the motion vector contains
                // the sway)
                sh->SetFloat4("u_TreeWind", d.Wind);
                sh->SetFloat4("u_TreeWindParams", glm::vec4(GetWindTime(), d.WindParams.y > 0.0f ? 1.0f : 0.0f, d.WindParams.x, d.WindParams.y));
                sh->SetFloat("u_TreeWindPrevTime", GetWindPrevTime());
                // Alpha-tested (a leaf card): the transparent part does not write motion onto the
                // surface behind
                sh->SetInt("u_Cutout", d.Cutout ? 1 : 0);
                if (d.Cutout)
                {
                    d.Cutout->Bind(0);
                    sh->SetInt("u_AlbedoMap", 0);
                    sh->SetFloat("u_AlphaClip", d.AlphaClip);
                    sh->SetFloat2("u_UVScale", d.UVScale);
                    sh->SetFloat2("u_UVOffset", d.UVOffset);
                }
                RenderCommand::DrawIndexed(d.Draw->GetVertexArray(), d.Draw->GetIndexCount());
                drew = true;
            }
        }
        if (s_VelocitySkinnedShader && s_VelocitySkinnedShader->IsValid())
        {
            auto& sh = s_VelocitySkinnedShader;
            sh->Bind();
            sh->SetMat4("u_ViewProjJittered", jitteredViewProj);
            sh->SetMat4("u_ViewProj", viewProj);
            sh->SetMat4("u_PrevViewProj", prevViewProj);
            // The previous bones of every model in one upload before the draws: an upload between two draws made the driver end the drawing and start it again,
            // for each of a hundred walking characters
            static std::vector<glm::mat4> s_PrevBones;
            s_PrevBones.clear();
            for (const auto& d : it->second.SkinnedVelocity)
                if (d.ModelRef && !d.Bones.empty())
                    s_PrevBones.insert(s_PrevBones.end(), d.PrevBones.begin(), d.PrevBones.end());
            UploadPrevBones(sh, s_PrevBones);
            int prevFirst = 0;
            for (const auto& d : it->second.SkinnedVelocity)
            {
                if (!d.ModelRef || d.Bones.empty())
                    continue;
                sh->SetMat4("u_Transform", d.Cur);
                sh->SetMat4("u_PrevTransform", d.Prev);
                SetBonePalette(sh, d.Bones.data(), (uint32_t)d.Bones.size());
                // OWN-3: with the previous frame's bones the vector is exact (TAA keeps the history inside the animated surface); without
                // them the bones' motion is unknown and the vector approximate, as before
                const bool exact = !d.PrevBones.empty();
                sh->SetInt("u_HasPrevBones", exact ? 1 : 0);
                sh->SetInt("u_PrevBoneFirst", prevFirst);
                sh->SetInt("u_PrevBoneCount", (int)d.PrevBones.size());
                prevFirst += (int)d.PrevBones.size();
                sh->SetFloat("u_Exact", exact ? 1.0f : 0.5f);
                for (size_t i = 0; i < d.ModelRef->SkinnedMeshes.size(); ++i)
                {
                    const auto& mesh = d.ModelRef->SkinnedMeshes[i];
                    if (!mesh || !mesh->GetVertexArray())
                        continue;
                    SetMorphDeltas(sh, i < d.Morph.size() ? d.Morph[i] : 0u);
                    const auto& material = i < d.ModelRef->Materials.size() ? d.ModelRef->Materials[i] : nullptr;
                    const Material::CullMode cull = material ? material->Culling : Material::CullMode::Back;
                    setCull(cull == Material::CullMode::Off ? 0 : (cull == Material::CullMode::Front ? 2 : 1));
                    RenderCommand::DrawIndexed(mesh->GetVertexArray(), mesh->GetIndexCount());
                    drew = true;
                }
            }
        }
        // The opened area: the objects' previous positions (with this frame's camera) are marked as 2 in the w channel only. On the
        // first frame an object at rest started moving, its old place did not count as "moved in the previous frame", and its image
        // left in the history (a target plate lying on the ground) left a trail on the opened ground for a while. With a depth test
        // (LEQUAL, pulled forward): the old place is marked only on pixels where the surface behind it is now visible. Without the test
        // a moving object with another object in front of it (the target behind the pyramid) marked its old silhouette on top of the
        // cubes in front: TAA counted the inside of that shape as an opened area and left it out of the smoke and the muzzle flash, and
        // when aiming and firing from afar, sharp-edged bright patches in the target's shape stayed on the cubes
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_CULL_FACE);
        glColorMaski(0, GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
        if (s_VelocityShader && s_VelocityShader->IsValid())
        {
            auto& sh = s_VelocityShader;
            sh->Bind();
            sh->SetInt("u_PrevCoverage", 1);
            sh->SetInt("u_Replaced", 0);
            // The wind / alpha clip state of earlier draws is not carried into this pass (the old place is marked
            // with a solid silhouette)
            sh->SetInt("u_Cutout", 0);
            sh->SetFloat4("u_TreeWindParams", glm::vec4(0.0f));
            for (const auto& d : it->second.Velocity)
            {
                if (!d.Draw || !d.Draw->GetVertexArray())
                    continue;
                // A tree staying in place and only swaying in the wind: its old place is not marked (the sway is a few
                // centimetres; if it were marked TAA would drop the history over the whole silhouette of the tree every
                // frame, the leaves would flicker)
                if (d.WindParams.y > 0.0f && d.Cur == d.Prev)
                    continue;
                // A subpixel wiggle: the old place overlaps the new one, if it were marked the whole silhouette would count as
                // an opened area every frame
                if (d.SubPixel)
                    continue;
                // A newly appearing sprite: it has no previous position (so the w = 3 mark is not
                // overwritten with 2 here)
                if (d.Replaced)
                    continue;
                sh->SetMat4("u_Transform", d.Cover);
                sh->SetMat4("u_PrevTransform", d.Cover);
                RenderCommand::DrawIndexed(d.Draw->GetVertexArray(), d.Draw->GetIndexCount());
            }
            // The old place of the opaque objects drawn in the previous frame and not drawn in this one (deleted / hidden). With a depth test:
            // only the pixels where the surface behind is now visible (the place of an object with another object in front of it, hidden by
            // occlusion culling, is not marked)
            for (const auto& [key, f] : it->second.PrevFoot)
            {
                if (it->second.Cur.count(key) || !f.MeshRef || !f.MeshRef->GetVertexArray())
                    continue;
                sh->SetMat4("u_Transform", f.Transform);
                sh->SetMat4("u_PrevTransform", f.Transform);
                RenderCommand::DrawIndexed(f.MeshRef->GetVertexArray(), f.MeshRef->GetIndexCount());
                drew = true;
            }
            // A transparent mesh that appeared last frame and stays in place this frame (a bullet hole): its
            // history is renewed this frame
            for (const auto& f : it->second.SettledTransparent)
            {
                if (!f.MeshRef || !f.MeshRef->GetVertexArray())
                    continue;
                sh->SetMat4("u_Transform", f.Transform);
                sh->SetMat4("u_PrevTransform", f.Transform);
                RenderCommand::DrawIndexed(f.MeshRef->GetVertexArray(), f.MeshRef->GetIndexCount());
                drew = true;
            }
            sh->SetInt("u_PrevCoverage", 0);
        }
        if (s_VelocitySkinnedShader && s_VelocitySkinnedShader->IsValid())
        {
            auto& sh = s_VelocitySkinnedShader;
            sh->Bind();
            sh->SetInt("u_PrevCoverage", 1);
            sh->SetInt("u_HasPrevBones", 0);   // (only the mark is written)
            for (const auto& d : it->second.SkinnedVelocity)
            {
                if (!d.ModelRef || d.Bones.empty())
                    continue;
                sh->SetMat4("u_Transform", d.Cover);
                sh->SetMat4("u_PrevTransform", d.Cover);
                SetBonePalette(sh, d.Bones.data(), (uint32_t)d.Bones.size());
                for (size_t i = 0; i < d.ModelRef->SkinnedMeshes.size(); ++i)
                {
                    const auto& mesh = d.ModelRef->SkinnedMeshes[i];
                    if (!mesh || !mesh->GetVertexArray())
                        continue;
                    SetMorphDeltas(sh, i < d.Morph.size() ? d.Morph[i] : 0u);
                    RenderCommand::DrawIndexed(mesh->GetVertexArray(), mesh->GetIndexCount());
                }
            }
            SetMorphDeltas(sh, 0u);
            sh->SetInt("u_PrevCoverage", 0);
        }
        glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glPolygonOffset(0.0f, 0.0f);
        if (!offsetFill) glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(depthMask);
        glDepthFunc((GLenum)depthFunc);
        if (!depthTest) glDisable(GL_DEPTH_TEST);
        if (cullFace) { glEnable(GL_CULL_FACE); glCullFace((GLenum)cullMode); } else glDisable(GL_CULL_FACE);
        if (blend) glEnable(GL_BLEND);
        return drew;
    }

    void Renderer3D::GetMovingRects(const void* view, std::vector<glm::vec4>& out)
    {
        out.clear();
        auto it = s_Motion.find(view);
        if (it == s_Motion.end())
            return;
        out = it->second.Rects;
        out.insert(out.end(), it->second.LastRects.begin(), it->second.LastRects.end());
    }

    bool Renderer3D::GetVelocityRects(const void* view, std::vector<glm::vec4>& out)
    {
        out.clear();
        auto it = s_Motion.find(view);
        if (it == s_Motion.end() || !it->second.VelocityRectsKnown)
            return false;
        out = it->second.VelocityRects;
        return true;
    }

    bool Renderer3D::HasFlagWithoutVelocity(const void* view)
    {
        auto it = s_Motion.find(view);
        return it == s_Motion.end() || it->second.FlagWithoutVelocity;
    }

    void Renderer3D::SetDrawCastsShadows(bool castsShadows)
    {
        s_DrawCastsShadows = castsShadows;
    }

    bool Renderer3D::GetMovingShadowBoxes(const void* view, std::vector<glm::vec4>& minMax, glm::vec3& towardSun)
    {
        minMax.clear();
        if (!s || !s->HasSun)
            return false;
        const glm::vec3 L = glm::normalize(s->Sun.Direction);
        if (L.y > -0.05f)
            return false;   // the sun on / below the horizon
        towardSun = -L;
        auto it = s_Motion.find(view);
        if (it == s_Motion.end())
            return true;
        minMax = it->second.ShadowBoxes;
        // A deleted / hidden shadow caster: its old shadow goes away too (so the old place of the shadow leaves no trail in the
        // history). Its box is kept for 8 frames (the delayed update of the shadow map, 291)
        auto& vanished = it->second.Vanished;
        for (const auto& [key, f] : it->second.PrevFoot)
        {
            if (it->second.Cur.count(key) || !f.MeshRef || f.MeshRef->GetBoundsRadius() <= 0.0f)
                continue;
            // A structured binding cannot be captured in a lambda (C++17; the OpenHarmony NDK clang
            // rejects it): a copy
            const auto vanishedKey = key;
            if (std::any_of(vanished.begin(), vanished.end(), [&](const auto& v) { return v.Key == vanishedKey; }))
                continue;
            glm::vec3 c, e;
            TransformBox(f.Transform, f.MeshRef->GetBoundsCenter(), f.MeshRef->GetBoundsExtents(), c, e);
            const float margin = 0.15f + 0.1f * std::max(e.x, std::max(e.y, e.z));
            vanished.push_back({ key, glm::vec4(c - e - margin, kUnknownShadowShift), glm::vec4(c + e + margin, kUnknownShadowShift), 8 });
        }
        for (const auto& v : vanished)
        {
            minMax.push_back(v.Lo);
            minMax.push_back(v.Hi);
        }
        minMax.insert(minMax.end(), it->second.LastShadowBoxes.begin(), it->second.LastShadowBoxes.end());
        return true;
    }

    void Renderer3D::GetSlowShadowBoxes(const void* view, std::vector<glm::vec4>& minMax)
    {
        minMax.clear();
        if (const auto it = s_Motion.find(view); s && s->HasSun && it != s_Motion.end())
            minMax = it->second.SlowShadowBoxes;
    }

    bool Renderer3D::GetMovingOccluderBoxes(const void* view, std::vector<glm::vec4>& minMax)
    {
        minMax.clear();
        if (!s)
            return false;
        auto it = s_Motion.find(view);
        if (it == s_Motion.end())
            return false;
        minMax = it->second.OccluderBoxes;
        minMax.insert(minMax.end(), it->second.LastOccluderBoxes.begin(), it->second.LastOccluderBoxes.end());
        return !minMax.empty();
    }

    // ------------------------------------------------------------------ Frame

    float Renderer3D::GetFrameTime()
    {
        return s ? s->Env.Time : 0.0f;
    }

    void Renderer3D::BeginFrame(const RenderCamera& camera, const SceneEnvironment& environment)
    {
        s->Camera = camera;
        s->Env = environment;
        // If the resolution was not given (a game scene copy), from the current draw area: for the screen-space error /
        // LOD computations
        if (s->Camera.ViewportHeight <= 1 || s->Camera.ViewportWidth <= 1)
        {
            GLint viewport[4] = { 0, 0, 1, 1 };
            glGetIntegerv(GL_VIEWPORT, viewport);
            s->Camera.ViewportWidth = (uint32_t)std::max(viewport[2], 1);
            s->Camera.ViewportHeight = (uint32_t)std::max(viewport[3], 1);
        }
        // GBAA / SRAA: this view's opaque draws are gathered this frame (redrawn with a special shader in the last pass)
        s_GeometryCur = nullptr;
        if (PostProcessStack::WantsGeometry())
        {
            s_GeometryCur = &s_Geometry[PostProcessStack::GetCurrentStack()];
            s_GeometryCur->clear();
        }
        if (!s_EdgeTriangles.empty() && ++s_ScenesWithoutEdges > 600)   // GBAA is no longer the method
            s_EdgeTriangles.clear();
        // Temporal AA: the subpixel jitter (an NDC offset) if drawing into this view's scene target
        glm::vec2 jitter;
        s->CameraMotion = PostProcessStack::GetCurrentCameraMotion(s->Camera.Projection * s->Camera.View);   // before the jitter
        s_MotionCur = nullptr;
        if (PostProcessStack::GetCurrentJitter(jitter))
        {
            for (int c = 0; c < 4; ++c)
            {
                s->Camera.Projection[c][0] += jitter.x * s->Camera.Projection[c][3];
                s->Camera.Projection[c][1] += jitter.y * s->Camera.Projection[c][3];
            }
        }
        // Motion data (the temporal methods and the temporal stability layer of the single-frame methods): the object motion vectors,
        // the motion flag, the previous place of a moving object
        // If the upscaler draws at an internal resolution, the mip bias of the material textures (now, before the shadow pass binds another target)
        s->TextureLodBias = PostProcessStack::GetCurrentTextureLodBias();
        s->TextureDetailLodBias = PostProcessStack::GetCurrentTemporalDetailLodBias();
        s->TextureNearDetail = PostProcessStack::GetCurrentNearDetailLod();
        s->RawFrames = PostProcessStack::GetCurrentRawFrames(s->CameraMotion);
        PostProcessStack::PrepareCurrentScene();
        s->FrameDirty = true;
        if (PostProcessStack::WantsMotionData())
        {
            // The motion mask for this view: the previous frame's boxes / rectangles are kept
            MotionTrack& track = s_Motion[PostProcessStack::GetCurrentStack()];
            std::swap(track.Prev, track.Cur);
            track.Cur.clear();
            track.Occurrence.clear();
            track.IdentityOccurrence.clear();
            track.LastRects.swap(track.Rects);
            track.Rects.clear();
            track.LastShadowBoxes.swap(track.ShadowBoxes);
            track.ShadowBoxes.clear();
            track.LastOccluderBoxes.swap(track.OccluderBoxes);
            track.OccluderBoxes.clear();
            for (auto& v : track.Vanished)
                --v.FramesLeft;
            track.Vanished.erase(std::remove_if(track.Vanished.begin(), track.Vanished.end(), [](const auto& v) { return v.FramesLeft <= 0; }),
                                 track.Vanished.end());
            track.Velocity.clear();
            track.SkinnedVelocity.clear();
            track.FlagWithoutVelocity = false;
            std::swap(track.PrevSkinned, track.CurSkinned);
            track.CurSkinned.clear();
            std::swap(track.PrevSkinnedBones, track.CurSkinnedBones);
            track.CurSkinnedBones.clear();
            std::swap(track.PrevFoot, track.CurFoot);
            track.CurFoot.clear();
            std::swap(track.PrevMovedTransparent, track.CurMovedTransparent);
            track.CurMovedTransparent.clear();
            std::swap(track.PrevRecentMove, track.CurRecentMove);
            track.CurRecentMove.clear();
            std::swap(track.PrevSlow, track.CurSlow);
            track.CurSlow.clear();
            track.SlowShadowBoxes.clear();
            track.SettledTransparent.clear();
            track.LateReactive.clear();
            track.SkinnedOccurrence.clear();
            track.SkinnedIdentityOccurrence.clear();
            s_MotionCur = &track;
            track.LastView = track.View;
            track.HasLastView = track.HasView;
            track.View = s->Camera.View;
            track.HasView = true;
            s_MotionViewProj = s->Camera.Projection * s->Camera.View;
            s_MotionView = track.View;
            s_MotionPrevView = track.LastView;
            s_MotionHasPrevView = track.HasLastView;
        }
        // The project quality level: the shadow atlas / cascade / distance limit (Unity Quality
        // Settings)
        {
            const QualityPreset& q = QualitySettings::GetPreset();
            auto& sh = s->Env.Settings.Shadows;
            sh.Resolution = std::min(sh.Resolution, std::max(q.ShadowResolution * 2, 256));
            sh.CascadeCount = std::clamp(std::min(sh.CascadeCount, q.ShadowCascades), 1, 4);
            sh.Distance = std::min(sh.Distance, std::max(q.ShadowDistance, 1.0f));
        }
        if (!s->Env.Lightmap)
            s->Env.Lightmap = s->GlobalLightmap;
        if (!s->Env.APV)
            s->Env.APV = s->GlobalAPV;

        s->FrameActive = true;
        s->FrameDirty = true;
        s->FrustumDirty = true;
        ++s->FrameIndex;
        s->Transparent.clear();
        s->Opaque.clear();
        s->GizmoViewProjection = camera.Projection * camera.View;
        ClearLights();
        ClearReflectionProbes();
        s->HasSun = false;
        s->EnvCheckedFrame = 0; // the environment map is updated on the first draw (after the sun is known)
    }

    void Renderer3D::BeginScene(EditorCamera& camera)
    {
        s->GizmoViewProjection = camera.GetViewProjection();
        if (!s->FrameActive)
        {
            s->Camera = RenderCamera::FromEditorCamera(camera, 1, 1);
            s->FrameDirty = true;
            s->FrustumDirty = true;
        }
    }

    void Renderer3D::BeginScene(const SceneCamera& camera, const glm::mat4& transform)
    {
        s->GizmoViewProjection = camera.GetProjection() * glm::inverse(transform);
        if (!s->FrameActive)
        {
            s->Camera = RenderCamera::FromSceneCamera(camera, transform, 1, 1);
            s->FrameDirty = true;
            s->FrustumDirty = true;
        }
    }

    void Renderer3D::UpdateEnvironmentMap()
    {
        auto& env = s->Env;
        bool wantSkyIBL = env.Settings.Environment.ImageBasedLighting && env.AmbientSource == 0;
        if (!wantSkyIBL && !env.Skybox)
            return; // keep the old map (for reflections), no cost
        static uint32_t s_LostFrames = 0;
        if (const uint32_t lost = LostFrames::Count(); lost != s_LostFrames)
        {
            // A stopped frame may have been the one that drew them
            s_LostFrames = lost;
            s->EnvCache.clear();
            s->EnvMap.reset();
            EnvironmentMap::ReleaseBRDFLUT();
            EnvironmentMap::GetBRDFLUT();   // here, not in the middle of the scene pass that binds it
        }

        // Use it from the cache (nullptr if missing); the least recently used one is dropped (at most
        // 4 skies)
        auto useCached = [](const std::function<bool(const State::EnvCacheEntry&)>& match) -> std::shared_ptr<EnvironmentMap> {
            for (auto& e : s->EnvCache)
                if (e.Map && match(e))
                {
                    e.LastUse = ++s->EnvCacheTick;
                    return e.Map;
                }
            return nullptr;
        };
        auto store = [](State::EnvCacheEntry entry) {
            entry.LastUse = ++s->EnvCacheTick;
            if (s->EnvCache.size() >= 4)
                s->EnvCache.erase(std::min_element(s->EnvCache.begin(), s->EnvCache.end(),
                                                   [](const auto& a, const auto& b) { return a.LastUse < b.LastUse; }));
            s->EnvCache.push_back(std::move(entry));
        };

        if (env.Skybox && env.Skybox->GetRendererID() != 0)
        {
            auto cached = s->CachedSkybox.lock();
            if (!s->EnvMap || s->EnvIsProcedural || cached != env.Skybox || s->CachedSkyboxID != env.Skybox->GetRendererID())
            {
                const uint32_t id = env.Skybox->GetRendererID();
                auto map = useCached([&](const State::EnvCacheEntry& e) { return !e.Procedural && e.SkyboxID == id && e.Skybox.lock() == env.Skybox; });
                if (!map)
                {
                    map = EnvironmentMap::FromCubemap(id, std::max(env.Skybox->GetWidth(), 64u));
                    State::EnvCacheEntry entry;
                    entry.Skybox = env.Skybox;
                    entry.SkyboxID = id;
                    entry.Map = map;
                    store(std::move(entry));
                }
                s->EnvMap = map;
                s->CachedSkybox = env.Skybox;
                s->CachedSkyboxID = id;
                s->EnvIsProcedural = false;
                s->FrameDirty = true;
            }
            return;
        }

        if (!env.UseProceduralSky)
            return;

        // The procedural sky follows the sun (regenerated at most 8 times a second)
        ProceduralSkySettings sky;
        sky.SunDirection = s->HasSun ? s->Sun.Direction : glm::vec3(-0.4f, -0.8f, -0.3f);
        if (glm::dot(sky.SunDirection, sky.SunDirection) < 1e-6f)
            sky.SunDirection = glm::vec3(-0.4f, -0.8f, -0.3f);
        sky.SunColor = s->HasSun ? s->Sun.Color : glm::vec3(1.0f, 0.96f, 0.9f);
        sky.SunIntensity = 1.0f;
        const auto& es = env.Settings.Environment;
        if (es.Sky == SkyMode::Atmosphere)
        {
            sky.Physical = true;
            sky.SunIntensity = std::max(es.AtmosphereIntensity, 0.0f);
            sky.Rayleigh = std::max(es.AtmosphereRayleigh, 0.0f);
            sky.Mie = std::max(es.AtmosphereMie, 0.0f);
            sky.MieAnisotropy = es.AtmosphereMieAnisotropy;
            sky.Ozone = std::max(es.AtmosphereOzone, 0.0f);
            sky.SunDisk = es.AtmosphereSunDisk;
            sky.GroundAlbedo = es.AtmosphereGroundAlbedo;
        }

        auto now = std::chrono::steady_clock::now();
        bool changed = !s->EnvMap || !s->EnvIsProcedural || !(sky == s->LastSky);
        if (!changed)
            return;
        // If this sky was generated before (another scene came in between): the same map without
        // waiting
        if (auto map = useCached([&](const State::EnvCacheEntry& e) { return e.Procedural && e.Sky == sky; }))
        {
            s->EnvMap = map;
            s->EnvIsProcedural = true;
            s->LastSky = sky;
            s->CachedSkybox.reset();
            s->FrameDirty = true;
            return;
        }
        auto finished = [&](const std::shared_ptr<EnvironmentMap>& map, const ProceduralSkySettings& made) {
            State::EnvCacheEntry entry;
            entry.Procedural = true;
            entry.Sky = made;
            entry.Map = map;
            store(std::move(entry));
            s->EnvMap = map;
            s->EnvIsProcedural = true;
            s->LastSky = made;
            s->LastProceduralUpdate = now;
            s->CachedSkybox.reset();
            s->FrameDirty = true;
        };
        // A sky that changes little by little (the sun moves, a colour is dragged): the next map is made in pieces over a tenth of a second, the one shown
        // stays until it is ready. In one go it stops a frame for 10 to 30 ms, eight times a second. A jump (a cut to another scene) is shown at once
#if !defined(__EMSCRIPTEN__)   // the web reads the ambient light back over several frames of its own (EnvironmentMap::RetrySH)
        if (s->EnvMap && s->EnvIsProcedural && sky.SmallStep(s->LastSky))
        {
            if (s->NextEnv && !sky.SmallStep(s->NextSky))
                s->NextEnv.reset();
            if (!s->NextEnv)
            {
                s->NextEnv = EnvironmentMap::StartProceduralSky(sky, sky.Physical ? 256u : 128u);
                s->NextSky = sky;
            }
            const uint64_t frame = TimeManager::GetFrameCount();   // several views in a frame: the pieces are for the frame
            if (s->NextEnv && s->NextEnvFrame != frame)
            {
                s->NextEnvFrame = frame;
                const float pieces = (float)EnvironmentMap::kPieces * std::clamp(TimeManager::GetUnscaledDeltaTime() / 0.1f, 0.01f, 1.0f);
                if (s->NextEnv->Continue(pieces) <= 0.0f)
                    finished(std::exchange(s->NextEnv, nullptr), s->NextSky);
            }
            if (s->NextEnv)
                return;
            // (it could not be started: in one go)
            if (s->LastSky == s->NextSky)
                return;
        }
#endif
        s->NextEnv.reset();
        bool throttled = std::chrono::duration<float>(now - s->LastProceduralUpdate).count() < 0.125f;
        if (!throttled || !s->EnvMap || !s->EnvIsProcedural)
        {
            auto map = EnvironmentMap::FromProceduralSky(sky, sky.Physical ? 256u : 128u);
            if (map)
                finished(map, sky);
        }
    }

    void Renderer3D::SetDirectionalLight(const DirectionalLightComponent& light)
    {
        s->Sun = light;
        s->HasSun = true;
        s->FrameDirty = true;
    }

    void Renderer3D::ClearDirectionalLight()
    {
        s->HasSun = false;
        s->FrameDirty = true;
    }

    void Renderer3D::SetLastPointLightId(uint64_t id)
    {
        if (s && s->LastPointAdded && s->PointCount > 0)
            s->PointIds[s->PointCount - 1] = id;
    }

    void Renderer3D::SetLastSpotLightId(uint64_t id)
    {
        if (s && s->LastSpotAdded && s->SpotCount > 0)
            s->SpotIds[s->SpotCount - 1] = id;
    }

    void Renderer3D::SetLastPointLightProfile(const glm::vec4& p0, const glm::vec4& p1)
    {
        if (s->PointCount <= 0)
            return;
        auto& gpu = s->Lights.PointLights[s->PointCount - 1];
        gpu.Profile0 = p0;
        gpu.Profile1 = p1;
        s->FrameDirty = true;
    }

    void Renderer3D::SetLastSpotLightProfile(const glm::vec4& p0, const glm::vec4& p1)
    {
        if (s->SpotCount <= 0)
            return;
        auto& gpu = s->Lights.SpotLights[s->SpotCount - 1];
        gpu.Profile0 = p0;
        gpu.Profile1 = p1;
        s->FrameDirty = true;
    }

    void Renderer3D::AddPointLight(const glm::vec3& position, const PointLightComponent& light)
    {
        s->LastPointAdded = false;
        if (s->PointCount >= kMaxPointLights || LightIsBakedAway(light.Mode))
            return;
        s->PointIds[s->PointCount] = 0;
        s->LastPointAdded = true;
        auto& gpu = s->Lights.PointLights[s->PointCount++];
        gpu.PositionRange = glm::vec4(position, std::max(light.Range, 0.01f));
        gpu.ColorIntensity = glm::vec4(light.Color * light.Intensity, 0.0f);
        gpu.Attenuation = glm::vec4(light.Constant, light.Linear, light.Quadratic, 0.0f);
        gpu.Profile0 = gpu.Profile1 = glm::vec4(1.0f);
        s->FrameDirty = true;
    }

    void Renderer3D::AddSpotLight(const glm::vec3& position, const SpotLightComponent& light)
    {
        AddSpotLight(position, light.Direction, light);
    }

    void Renderer3D::AddSpotLight(const glm::vec3& position, const glm::vec3& direction, const SpotLightComponent& light)
    {
        s->LastSpotAdded = false;
        if (s->SpotCount >= kMaxSpotLights || LightIsBakedAway(light.Mode))
            return;
        s->SpotIds[s->SpotCount] = 0;
        s->LastSpotAdded = true;
        glm::vec3 dir = glm::dot(direction, direction) > 1e-8f ? glm::normalize(direction) : glm::vec3(0.0f, -1.0f, 0.0f);
        float inner = std::min(light.InnerConeAngle, light.OuterConeAngle);
        float outer = std::max(light.InnerConeAngle, light.OuterConeAngle);
        auto& gpu = s->Lights.SpotLights[s->SpotCount++];
        gpu.PositionRange = glm::vec4(position, std::max(light.Range, 0.01f));
        gpu.ColorIntensity = glm::vec4(light.Color * light.Intensity, 0.0f);
        gpu.DirectionCosOuter = glm::vec4(dir, std::cos(glm::radians(outer)));
        gpu.AttenuationCosInner = glm::vec4(light.Constant, light.Linear, light.Quadratic, std::cos(glm::radians(inner)));
        gpu.Profile0 = gpu.Profile1 = glm::vec4(1.0f);
        s->FrameDirty = true;
    }

    void Renderer3D::AddAreaLight(const glm::vec3& center, const glm::vec3& halfRight, const glm::vec3& halfUp, const glm::vec3& radiance,
                                  float range, bool twoSided, bool disc)
    {
        if (s->AreaCount >= kMaxAreaLights)
            return;
        auto& gpu = s->Lights.AreaLights[s->AreaCount++];
        gpu.PositionRange = glm::vec4(center, std::max(range, 0.01f));
        gpu.ColorIntensity = glm::vec4(radiance, twoSided ? 1.0f : 0.0f);
        gpu.Right = glm::vec4(halfRight, disc ? 1.0f : 0.0f);
        gpu.Up = glm::vec4(halfUp, 0.0f);
        s->FrameDirty = true;
    }

    void Renderer3D::ClearLights()
    {
        s->PointCount = 0;
        s->SpotCount = 0;
        s->AreaCount = 0;
        s->FrameDirty = true;
    }

    bool Renderer3D::GetSunLight(DirectionalLightComponent& out)
    {
        if (!s || !s->HasSun)
            return false;
        out = s->Sun;
        return true;
    }

    const LightsUBO& Renderer3D::GetLightData(int& pointCount, int& spotCount, int& areaCount)
    {
        pointCount = s->PointCount;
        spotCount = s->SpotCount;
        areaCount = s->AreaCount;
        return s->Lights;
    }

    void Renderer3D::AddReflectionProbe(const glm::vec3& position, const glm::vec3& boxMin,
                                        const glm::vec3& boxMax, std::shared_ptr<Cubemap> cubemap,
                                        float intensity, float blendDistance)
    {
        if (!cubemap || s->Probes.size() >= TextureSlot::MaxReflectionProbes)
            return;
        uint32_t mips = 1;
        for (uint32_t sz = std::max(cubemap->GetWidth(), 1u); sz > 1; sz >>= 1) ++mips;
        ProbeEntry p{ position, glm::min(boxMin, boxMax), glm::max(boxMin, boxMax), cubemap->GetRendererID(), mips, intensity, blendDistance, cubemap };
        s->Probes.push_back(p);
        s->FrameDirty = true;
    }

    void Renderer3D::AddReflectionProbe(const glm::vec3& position, uint32_t cubemapID, uint32_t mipCount,
                                        const glm::vec3& boxMin, const glm::vec3& boxMax,
                                        float intensity, float blendDistance)
    {
        if (!cubemapID || s->Probes.size() >= TextureSlot::MaxReflectionProbes)
            return;
        ProbeEntry p{ position, glm::min(boxMin, boxMax), glm::max(boxMin, boxMax), cubemapID, std::max(mipCount, 1u), intensity, blendDistance, nullptr };
        s->Probes.push_back(p);
        s->FrameDirty = true;
    }

    void Renderer3D::ClearReflectionProbes()
    {
        s->Probes.clear();
        s->FrameDirty = true;
    }

    void Renderer3D::SetLightmap(std::shared_ptr<Texture2D> lightmap)
    {
        s->GlobalLightmap = lightmap;
        s->FrameDirty = true;
    }

    void Renderer3D::SetAdaptiveProbeVolume(std::shared_ptr<AdaptiveProbeVolume> apv)
    {
        s->GlobalAPV = apv;
        s->FrameDirty = true;
    }

    std::shared_ptr<Texture2D> Renderer3D::GetGlobalLightmap() { return s->GlobalLightmap; }
    std::shared_ptr<AdaptiveProbeVolume> Renderer3D::GetGlobalAPV() { return s->GlobalAPV; }
    const SceneEnvironment& Renderer3D::GetEnvironment() { return s->Env; }
    const RenderCamera& Renderer3D::GetCamera() { return s->Camera; }
    std::shared_ptr<EnvironmentMap> Renderer3D::GetActiveEnvironmentMap() { return s->EnvMap; }

    void Renderer3D::RenderShadows(Scene* scene)
    {
        const auto& settings = s->Env.Settings.Shadows;
        bool sunCasts = s->HasSun && s->Sun.CastShadows && !LightIsBakedAway(s->Sun.Mode);
        if (!scene || !settings.Enabled || !sunCasts)
        {
            s_ShadowPass.Execute(nullptr, glm::vec3(0.0f), glm::mat4(1.0f), glm::mat4(1.0f), glm::vec3(0.0f), settings);
            s->FrameDirty = true;
            return;
        }
        s_ShadowPass.Execute(scene, s->Sun.Direction, s->Camera.View, s->Camera.Projection, s->Camera.Position, settings);
        Renderer::GetStats().ShadowCascades = (uint32_t)s_ShadowPass.GetActiveCascadeCount();
        s->FrameDirty = true;
    }

    // ------------------------------------------------------------------ UBO upload

    static glm::vec2 s_ShadowFade = glm::vec2(0.0f);
    glm::vec2 Renderer3D::GetShadowFade() { return s_ShadowFade; }

    uint32_t Renderer3D::GetBackgroundImage() { return s ? s->Env.BackgroundTexture : 0; }

    void Renderer3D::SetSceneBlend(bool additive)
    {
        const GLenum source = additive ? GL_ONE : GL_SRC_ALPHA, destination = additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA;
        if (GetBackgroundImage())
            glBlendFuncSeparate(source, destination, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
        else
            glBlendFunc(source, destination);
    }

    void Renderer3D::UploadFrameData()
    {
        if (s->FrameActive && s->EnvCheckedFrame == 0)
        {
            s->EnvCheckedFrame = 1;
            UpdateEnvironmentMap();
        }
        if (!s->FrameDirty)
            return;
        s->FrameDirty = false;

        const auto& cam = s->Camera;
        const auto& env = s->Env;
        const auto& rs = env.Settings;
        FrameUBO& f = s->Frame;

        f.View = cam.View;
        f.Projection = cam.Projection;
        f.ViewProjection = cam.Projection * cam.View;
        SceneDepth::SetProjection(cam.Projection);
        f.InvView = glm::inverse(cam.View);
        f.InvProjection = glm::inverse(cam.Projection);
        f.CameraPosTime = glm::vec4(cam.Position, env.Time);
        f.ScreenSize = glm::vec4((float)cam.ViewportWidth, (float)cam.ViewportHeight, 1.0f / (float)cam.ViewportWidth, 1.0f / (float)cam.ViewportHeight);

        // Environment
        const bool hasIBL = s->EnvMap && rs.Environment.ImageBasedLighting;
        glm::vec3 skyRGB = env.AmbientSource == 2 ? env.SkyColor : env.AmbientColor;
        float ambientScale = env.AmbientIntensity * (env.AmbientSource == 0 ? rs.Environment.SkyboxIntensity : 1.0f);
        f.AmbientSkyColor = glm::vec4(skyRGB, ambientScale);
        f.AmbientEquatorColor = glm::vec4(env.EquatorColor, 0.0f);
        f.AmbientGroundColor = glm::vec4(env.GroundColor, 0.0f);
        // A light without intensity (a muzzle flash between two shots), or whose range ends before anything on screen, adds exactly nothing: it is left out
        // here, so the pixels do not go through it. (It stays in s->Lights: the TAA follows it by its ID)
        static thread_local LightsUBO s_Lit;
        int litPoints = 0, litSpots = 0, litAreas = 0;
        s->LightReach.clear();
        glm::vec4 view[6];
        ExtractFrustum(f.ViewProjection, view);
        auto adds = [&](const glm::vec4& positionRange, const glm::vec4& color) {
            if (glm::vec3(color) == glm::vec3(0.0f))
                return false;
            const glm::vec3 position(positionRange);
            // The margin: a pixel at a triangle's edge can be shaded a little outside it, by a pixel's size at that distance
            const float reach = positionRange.w + 0.1f + 0.01f * (glm::distance(position, cam.Position) + positionRange.w);
            if (s->FrameActive && !BoxInFrustum(view, position, glm::vec3(reach)))
                return false;
            s->LightReach.push_back(glm::vec4(position, reach));
            return true;
        };
        for (int i = 0; i < s->PointCount; ++i)
            if (adds(s->Lights.PointLights[i].PositionRange, s->Lights.PointLights[i].ColorIntensity))
                s_Lit.PointLights[litPoints++] = s->Lights.PointLights[i];
        for (int i = 0; i < s->SpotCount; ++i)
            if (adds(s->Lights.SpotLights[i].PositionRange, s->Lights.SpotLights[i].ColorIntensity))
                s_Lit.SpotLights[litSpots++] = s->Lights.SpotLights[i];
        for (int i = 0; i < s->AreaCount; ++i)
            if (adds(s->Lights.AreaLights[i].PositionRange, s->Lights.AreaLights[i].ColorIntensity))
                s_Lit.AreaLights[litAreas++] = s->Lights.AreaLights[i];
        f.AmbientParams = glm::ivec4(env.AmbientSource, hasIBL ? 1 : 0, litPoints, litSpots);
        if (hasIBL)
        {
            const auto& sh = s->EnvMap->GetIrradianceSH();
            for (int i = 0; i < 9; ++i)
                f.IrradianceSH[i] = glm::vec4(sh[i], 0.0f);
        }
        else
        {
            for (int i = 0; i < 9; ++i)
                f.IrradianceSH[i] = glm::vec4(0.0f);
        }
        float rot = glm::radians(env.Skybox ? env.SkyboxRotation : 0.0f);
        float skyExposure = env.Skybox ? env.SkyboxExposure : 1.0f;
        f.IBLParams = glm::vec4(rs.Environment.ReflectionIntensity * skyExposure, hasIBL ? s->EnvMap->GetPrefilteredMaxMip() : 0.0f, std::cos(rot), std::sin(rot));
        if (hasIBL && env.Skybox)
            f.AmbientSkyColor.a *= skyExposure;

        // Fog
        f.FogColor = glm::vec4(rs.Fog.Color, rs.Fog.Enabled ? 1.0f : 0.0f);
        f.FogParams = glm::vec4((float)rs.Fog.Mode, rs.Fog.Density, rs.Fog.Start, rs.Fog.End);
        const auto* display = env.HDROutput ? nullptr : static_cast<const PostProcessStack*>(PostProcessStack::GetCurrentStack());
        f.FogParams2 = glm::vec4(rs.Fog.HeightFalloff, rs.Fog.BaseHeight, display ? display->GetDisplayExposure() : 1.0f, display ? (float)display->GetDisplayTonemapper() : 0.0f);

        // Sun
        bool sunActive = s->HasSun && !LightIsBakedAway(s->Sun.Mode) && s->Sun.Intensity > 0.0f;
        glm::vec3 sunDir = glm::dot(s->Sun.Direction, s->Sun.Direction) > 1e-8f ? glm::normalize(s->Sun.Direction) : glm::vec3(0.0f, -1.0f, 0.0f);
        f.SunDirection = glm::vec4(sunDir, sunActive ? 1.0f : 0.0f);
        f.SunColor = glm::vec4(s->Sun.Color * s->Sun.Intensity, 0.0f);

        // Shadows
        int cascades = s_ShadowPass.GetActiveCascadeCount();
        bool shadowsOn = cascades > 0 && rs.Shadows.Enabled && s->Sun.CastShadows;
        s->SimpleFrame = !shadowsOn && !rs.Fog.Enabled;
        f.ShadowParams = glm::vec4(shadowsOn ? 1.0f : 0.0f, rs.Shadows.Strength, (float)rs.Shadows.Quality, rs.Shadows.Softness);
        float fadeBand = ShadowPass::FadeBand(rs.Shadows);
        f.ShadowParams2 = glm::vec4(rs.Shadows.DepthBias, rs.Shadows.NormalBias, (float)cascades, fadeBand);
        f.ShadowColor = glm::vec4(rs.Shadows.Color, 0.0f);
        const auto& lsm = s_ShadowPass.GetLightSpaceMatrices();
        const auto& splits = s_ShadowPass.GetCascadeSplits();
        const auto& texel = s_ShadowPass.GetCascadeTexelWorld();
        const auto& rects = s_ShadowPass.GetCascadeRects();
        for (int i = 0; i < kMaxCascades; ++i)
        {
            f.LightSpace[i] = i < (int)lsm.size() ? lsm[i] : glm::mat4(1.0f);
            f.CascadeRects[i] = i < (int)rects.size() ? rects[i] : glm::vec4(0, 0, 1, 1);
            f.CascadeSplits[i] = i < (int)splits.size() ? splits[i] : 0.0f;
            f.CascadeTexelWorld[i] = i < (int)texel.size() ? texel[i] : 0.05f;
        }
        // At the boundary of the last cascade the shadow fades out fully along the band
        // (Lighting.glsl CQ_SunShadow)
        s_ShadowFade = (shadowsOn && cascades <= (int)splits.size()) ? glm::vec2(splits[cascades - 1], fadeBand) : glm::vec2(0.0f);

        bool apvOn = env.APV && env.APV->IsBaked();
        f.FeatureFlags = glm::ivec4(env.HDROutput ? 1 : 0, env.Lightmap ? 1 : 0, apvOn ? 1 : 0, (int)s->Probes.size());
        f.DebugParams = glm::ivec4(s->DebugView, litAreas, 0, 0);
        // If the upscaler draws at an internal resolution the textures are sampled from the mip suiting the output resolution (otherwise everything is blurry from the scale too)
        // The sharp mip bias (TAA) turns off during short light changes like a muzzle flash (LightingLodScale)
        const float lodScale = LightingLodScale(PostProcessStack::GetCurrentStack());
        const float lodBias = s->TextureLodBias < 0.0f ? s->TextureLodBias * lodScale : s->TextureLodBias;
        f.RenderParams = glm::vec4(lodBias, s->TextureDetailLodBias * lodScale, s->TextureNearDetail ? 1.0f : 0.0f, s->RawFrames);
        f.CameraMotion = s->CameraMotion;
        const bool giOn = s->GI.Volume0.w > 0.0f && s->GI.Irradiance && s->GI.Distance && s->GI.ProbeData;
        f.GIVolume0 = giOn ? s->GI.Volume0 : glm::vec4(0.0f);
        f.GIVolume1 = giOn ? s->GI.Volume1 : glm::vec4(0.0f);
        f.GIVolume2 = giOn ? s->GI.Volume2 : glm::vec4(0.0f);

        glBindBuffer(GL_UNIFORM_BUFFER, s->FrameUBOID);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(FrameUBO), &f);
        glBindBuffer(GL_UNIFORM_BUFFER, s->LightsUBOID);
        // As many as the scene has, also when some were left out above. On AMD Polaris (radeonsi) the upload makes the GPU finish the pass before it; without
        // it the driver's Hyper-Z fault (Liste 1 item 8) reached 1022 more pixels in the car configurator, whose two headlights are off (7 of 10 runs;
        // with AMD_DEBUG=nohyperz the image is the same with and without the upload)
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(GPUPointLight) * s->PointCount, s_Lit.PointLights);
        glBufferSubData(GL_UNIFORM_BUFFER, offsetof(LightsUBO, SpotLights), sizeof(GPUSpotLight) * s->SpotCount, s_Lit.SpotLights);
        if (s->AreaCount > 0)
            glBufferSubData(GL_UNIFORM_BUFFER, offsetof(LightsUBO, AreaLights), sizeof(GPUAreaLight) * s->AreaCount, s_Lit.AreaLights);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
        glBindBufferBase(GL_UNIFORM_BUFFER, UniformBinding::Frame, s->FrameUBOID);
        glBindBufferBase(GL_UNIFORM_BUFFER, UniformBinding::Lights, s->LightsUBOID);

        // Global texture units
        glActiveTexture(GL_TEXTURE0 + TextureSlot::ShadowAtlas);
        glBindTexture(GL_TEXTURE_2D, s_ShadowPass.GetAtlasTextureID());
        glActiveTexture(GL_TEXTURE0 + TextureSlot::IBLPrefiltered);
        glBindTexture(GL_TEXTURE_CUBE_MAP, hasIBL ? s->EnvMap->GetPrefilteredID() : s->FallbackCube);
        glActiveTexture(GL_TEXTURE0 + TextureSlot::BRDFLut);
        glBindTexture(GL_TEXTURE_2D, EnvironmentMap::GetBRDFLUT());
        glActiveTexture(GL_TEXTURE0 + TextureSlot::Lightmap);
        glBindTexture(GL_TEXTURE_2D, env.Lightmap ? env.Lightmap->GetRendererID() : s->FallbackBlack2D);
        for (uint32_t i = 0; i < TextureSlot::MaxReflectionProbes; ++i)
        {
            glActiveTexture(GL_TEXTURE0 + TextureSlot::ReflectionProbeFirst + i);
            glBindTexture(GL_TEXTURE_CUBE_MAP, i < s->Probes.size() ? s->Probes[i].CubemapID : s->FallbackCube);
        }

        // APV
        s->APVProbeCount = 0;
        if (apvOn)
        {
            auto& apv = env.APV;
            int numProbes = std::min(apv->GetTotalProbeCount(), APV_MAX_PROBES);
            if (numProbes > 0)
            {
                if (s->APVLastProbeCount != numProbes || !s->APVPositionTex)
                {
                    if (s->APVPositionTex) glDeleteTextures(1, &s->APVPositionTex);
                    if (s->APVSHTex) glDeleteTextures(1, &s->APVSHTex);
                    glGenTextures(1, &s->APVPositionTex);
                    glGenTextures(1, &s->APVSHTex);
                    glBindTexture(GL_TEXTURE_2D, s->APVPositionTex);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, numProbes, 1, 0, GL_RGBA, GL_FLOAT, nullptr);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                    glBindTexture(GL_TEXTURE_2D, s->APVSHTex);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, APV_SH_COEFFS, numProbes, 0, GL_RGBA, GL_FLOAT, nullptr);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                    s->APVLastProbeCount = numProbes;
                    s->APVUploaded = nullptr;
                }
                if (s->APVUploaded != apv.get())
                {
                    std::vector<float> pos((size_t)numProbes * 4);
                    std::vector<float> sh((size_t)numProbes * APV_SH_COEFFS * 4, 0.0f);
                    for (int i = 0; i < numProbes; ++i)
                    {
                        const auto& probe = apv->GetProbes()[i];
                        pos[i * 4 + 0] = probe.Position.x;
                        pos[i * 4 + 1] = probe.Position.y;
                        pos[i * 4 + 2] = probe.Position.z;
                        pos[i * 4 + 3] = probe.Valid ? 1.0f : 0.0f;
                        for (int c = 0; c < APV_SH_COEFFS; ++c)
                        {
                            size_t idx = ((size_t)i * APV_SH_COEFFS + c) * 4;
                            sh[idx + 0] = probe.SH.Coeffs[c].x;
                            sh[idx + 1] = probe.SH.Coeffs[c].y;
                            sh[idx + 2] = probe.SH.Coeffs[c].z;
                        }
                    }
                    glBindTexture(GL_TEXTURE_2D, s->APVPositionTex);
                    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, numProbes, 1, GL_RGBA, GL_FLOAT, pos.data());
                    glBindTexture(GL_TEXTURE_2D, s->APVSHTex);
                    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, APV_SH_COEFFS, numProbes, GL_RGBA, GL_FLOAT, sh.data());
                    s->APVUploaded = apv.get();
                }
                s->APVProbeCount = numProbes;
            }
        }
        glActiveTexture(GL_TEXTURE0 + TextureSlot::APVPositions);
        glBindTexture(GL_TEXTURE_2D, s->APVProbeCount ? s->APVPositionTex : s->FallbackBlack2D);
        glActiveTexture(GL_TEXTURE0 + TextureSlot::APVSH);
        glBindTexture(GL_TEXTURE_2D, s->APVProbeCount ? s->APVSHTex : s->FallbackBlack2D);
        glActiveTexture(GL_TEXTURE0 + TextureSlot::PlanarReflection);
        glBindTexture(GL_TEXTURE_2D, (s->PlanarTexture && s->PlanarParams.x > 0.5f) ? s->PlanarTexture : s->FallbackBlack2D);
        glActiveTexture(GL_TEXTURE0 + TextureSlot::GIIrradiance);
        glBindTexture(GL_TEXTURE_2D, giOn ? s->GI.Irradiance : s->FallbackBlack2D);
        glActiveTexture(GL_TEXTURE0 + TextureSlot::GIDistance);
        glBindTexture(GL_TEXTURE_2D, giOn ? s->GI.Distance : s->FallbackBlack2D);
        glActiveTexture(GL_TEXTURE0 + TextureSlot::GIProbeData);
        glBindTexture(GL_TEXTURE_2D, giOn ? s->GI.ProbeData : s->FallbackBlack2D);
        glActiveTexture(GL_TEXTURE0);

        s->PlainFrame = s->Probes.empty() && s->APVProbeCount == 0 && !giOn && !env.Lightmap
                        && !s->PlanarTexture && s->DebugView == 0;

        // So the per-shader sampler / probe uniforms are sent again
        ++s->FrameIndex;
    }

    // Whether a short surface program (PBRPlain.cqsh ...) can draw the material in this frame: neither has anything they leave out. The image is the same
    bool Renderer3D::PlainSurface(const Material& material)
    {
        return s->PlainFrame && ConsoleSystem::Overrides().PlainSurfaces != 0 && material.Rendering == Material::RenderMode::Opaque
               && material.Shading == Material::ShadingModel::DefaultLit;
    }

    bool Renderer3D::LightsReach(const glm::vec3* center, const glm::vec3* extents)
    {
        if (!center || !extents)
            return !s->LightReach.empty();
        for (const glm::vec4& light : s->LightReach)
        {
            const glm::vec3 away = glm::max(glm::abs(glm::vec3(light) - *center) - *extents, glm::vec3(0.0f));
            if (!(glm::dot(away, away) > light.w * light.w))
                return true;
        }
        return false;
    }

    // The program an object is drawn with: its material's own (Shader Graph / code shader), a short one if that is enough, the whole one otherwise. After
    // UploadFrameData
    const std::shared_ptr<Shader>& Renderer3D::SurfaceShader(const Material& material, const glm::vec3* center, const glm::vec3* extents)
    {
        if (material.MaterialShader && material.MaterialShader->IsValid())
            return material.MaterialShader;
        const bool plainSurface = PlainSurface(material);
        const bool lights = (plainSurface || !s->Env.HDROutput) && LightsReach(center, extents);
        const bool maps = material.NormalMap || material.MetallicMap || material.RoughnessMap || material.AOMap || material.EmissionMap;
        if (!s->Env.HDROutput && s->PlainFrame && ConsoleSystem::Overrides().PlainSurfaces != 0)
        {
            // Post.HDR off: the same programs with the display's colour as their one output. Made when a view first asks for them. In a frame without a sun
            // shadow and fog the code for them is left out: on a phone (Mali-G57) it kept so many values that they went to memory and back, 45 cycles a
            // pixel although it did not run, 15 without it
            static const char* const files[6] = { "PBRDisplay", "PBRDisplayMaps", "PBRDisplayLights", "PBRDisplaySimple", "PBRDisplaySimpleAlpha", "PBRDisplayUnlit" };
            const bool ownUV = material.WorldAligned == 0;
            int which = -1;
            if (material.Shading == Material::ShadingModel::Unlit && ownUV)
                which = 5;
            else if (material.Shading == Material::ShadingModel::DefaultLit && !lights && s->SimpleFrame && ownUV)
                which = material.Rendering == Material::RenderMode::Opaque ? 3 : 4;
            else if (plainSurface)
                which = lights ? 2 : maps ? 1 : 0;
            if (which >= 0)
            {
                std::shared_ptr<Shader>& shader = s_PBRDisplayShaders[which];
                if (!shader)
                    shader = Shader::Create(std::string("Engine/src/Shaders/3D/Forward/") + files[which] + ".cqsh");
                if (shader && shader->IsValid())
                {
                    Renderer::GetStats().PlainSurfaceDraws++;
                    return shader;
                }
            }
        }
        if (plainSurface)
        {
            const std::shared_ptr<Shader>& plain = !s->Env.HDROutput ? s_PBROpaqueShader : lights ? s_PBRPlainLightsShader : (maps ? s_PBRPlainMapsShader : s_PBRPlainShader);
            if (plain && plain->IsValid())
            {
                Renderer::GetStats().PlainSurfaceDraws++;
                return plain;
            }
        }
        if (material.Rendering == Material::RenderMode::Opaque && ConsoleSystem::Overrides().PlainSurfaces != 0 && s_PBROpaqueShader && s_PBROpaqueShader->IsValid())
            return s_PBROpaqueShader;
        return s_PBRShader;
    }

    void Renderer3D::BindFrameResources(const std::shared_ptr<Shader>& shader)
    {
        if (!shader)
            return;
        auto& last = s->ShaderFrame[shader.get()];
        if (last == s->FrameIndex)
            return;
        last = s->FrameIndex;

        shader->SetInt("u_ShadowMap", (int)TextureSlot::ShadowAtlas);
        shader->SetInt("u_IBLPrefiltered", (int)TextureSlot::IBLPrefiltered);
        shader->SetInt("u_BRDFLUT", (int)TextureSlot::BRDFLut);
        shader->SetInt("u_Lightmap", (int)TextureSlot::Lightmap);
        shader->SetInt("u_APVPositionTex", (int)TextureSlot::APVPositions);
        shader->SetInt("u_APVSHTex", (int)TextureSlot::APVSH);
        shader->SetInt("u_APVNumProbes", s->APVProbeCount);
        shader->SetInt("u_PlanarReflection", (int)TextureSlot::PlanarReflection);
        shader->SetInt("u_GIIrradiance", (int)TextureSlot::GIIrradiance);
        shader->SetInt("u_GIDistance", (int)TextureSlot::GIDistance);
        shader->SetInt("u_GIProbeData", (int)TextureSlot::GIProbeData);
        shader->SetFloat4("u_PlanarPlane", s->PlanarPlane);
        shader->SetFloat4("u_PlanarParams", (s->PlanarTexture ? s->PlanarParams : glm::vec4(0.0f)));
        int probeUnits[TextureSlot::MaxReflectionProbes];
        for (uint32_t i = 0; i < TextureSlot::MaxReflectionProbes; ++i)
            probeUnits[i] = (int)(TextureSlot::ReflectionProbeFirst + i);
        shader->SetIntArray("u_ReflectionProbes", probeUnits, TextureSlot::MaxReflectionProbes);
        for (size_t i = 0; i < s->Probes.size(); ++i)
        {
            const auto& p = s->Probes[i];
            std::string idx = "[" + std::to_string(i) + "]";
            shader->SetFloat4("u_ProbePositionIntensity" + idx, glm::vec4(p.Position, p.Intensity));
            shader->SetFloat4("u_ProbeBoxMin" + idx, glm::vec4(p.BoxMin, p.BlendDistance));
            shader->SetFloat4("u_ProbeBoxMax" + idx, glm::vec4(p.BoxMax, (float)p.MipCount));
        }
    }

    // ------------------------------------------------------------------ Sky

    void Renderer3D::DrawEnvironment()
    {
        UploadFrameData();
        auto& env = s->Env;
        // AR: the device camera's image as the background (depth at the farthest; the exposure multiplier is undone so
        // the colour does not change)
        if (env.BackgroundTexture)
        {
            if (!s_BackgroundShader)
                s_BackgroundShader = Shader::Create("ARCameraBackground", R"(
                    #version 450 core
                    out vec2 v_UV;
                    void main()
                    {
                        vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
                        v_UV = p;
                        gl_Position = vec4(p * 2.0 - 1.0, 1.0, 1.0);
                    }
                )", R"(
                    #version 450 core
                    in vec2 v_UV;
                    layout(location = 0) out vec4 o_Color;
                    uniform sampler2D u_Image;
                    uniform float u_InvExposure;
                    uniform vec2 u_JitterUV;
                    void main()
                    {
                        vec3 c = texture(u_Image, v_UV - u_JitterUV).rgb;
                        o_Color = vec4(u_InvExposure == 0.0 ? c : pow(c, vec3(2.2)) * u_InvExposure, 1.0);   // 0: Post.HDR off, the picture as it is
                    }
                )");
            if (s_BackgroundShader && s_BackgroundShader->IsValid())
            {
                GLint prevDepthFunc = GL_LESS;
                glGetIntegerv(GL_DEPTH_FUNC, &prevDepthFunc);
                const GLboolean cull = glIsEnabled(GL_CULL_FACE);
                glDepthFunc(GL_LEQUAL);
                glDepthMask(GL_FALSE);
                glDisable(GL_CULL_FACE);
                s_BackgroundShader->Bind();
                s_BackgroundShader->SetInt("u_Image", 0);
                s_BackgroundShader->SetFloat("u_InvExposure", env.HDROutput ? 1.0f / std::max(1e-4f, std::exp2(env.Settings.Post.Exposure)) : 0.0f);
                // With the temporal methods' subpixel offset, like everything else in the frame (without it the picture wobbled by the offset)
                glm::vec2 jitter(0.0f);
                s_BackgroundShader->SetFloat2("u_JitterUV", PostProcessStack::GetCurrentJitter(jitter) ? jitter * 0.5f : glm::vec2(0.0f));
                glBindTextureUnit(0, env.BackgroundTexture);
                static uint32_t s_BgVAO = 0;
                if (!s_BgVAO)
                    glGenVertexArrays(1, &s_BgVAO);
                glBindVertexArray(s_BgVAO);
                glDrawArrays(GL_TRIANGLES, 0, 3);
                glBindVertexArray(0);
                glDepthMask(GL_TRUE);
                glDepthFunc(prevDepthFunc);
                if (cull) glEnable(GL_CULL_FACE);
                Renderer::GetStats().DrawCalls++;
                return;
            }
        }
        if (!env.DrawSky)
            return;
        uint32_t cube = 0;
        float exposure = 1.0f;
        glm::vec3 tint(1.0f);
        if (env.BackgroundSkybox && env.BackgroundSkybox->GetRendererID())
        {
            cube = env.BackgroundSkybox->GetRendererID();
            exposure = env.BackgroundExposure;
            tint = env.BackgroundTint;
        }
        else if (env.Skybox && env.Skybox->GetRendererID())
        {
            cube = env.Skybox->GetRendererID();
            exposure = env.SkyboxExposure;
            tint = env.SkyboxTint;
        }
        else if (env.UseProceduralSky && s->EnvMap && s->EnvIsProcedural)
        {
            cube = s->EnvMap->GetSkyCubemapID();
        }
        if (!cube || !s_SkyboxShader || !s_SkyboxShader->IsValid())
            return;

        GLint prevDepthFunc = GL_LESS;
        glGetIntegerv(GL_DEPTH_FUNC, &prevDepthFunc);
        GLboolean cull = glIsEnabled(GL_CULL_FACE);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        // The sky projection: the camera's field of view (60° in orthographic), small near / far planes (a
        // well-conditioned inverse)
        const RenderCamera& cam = s->Camera;
        const float p00 = cam.Projection[0][0], p11 = cam.Projection[1][1];
        const float aspect = std::abs(p00) > 1e-6f ? std::abs(p11 / p00) : 1.0f;
        float fovY = glm::radians(60.0f);
        if (!cam.Orthographic && std::abs(p11) > 1e-6f)
            fovY = 2.0f * std::atan(1.0f / std::abs(p11));
        glm::mat4 skyProj = glm::perspective(fovY, std::max(aspect, 1e-3f), 0.1f, 10.0f);
        if (!cam.Orthographic)
        {
            // An off-centre projection (jitter / a shifted view) is kept
            skyProj[2][0] = cam.Projection[2][0];
            skyProj[2][1] = cam.Projection[2][1];
        }
        const glm::mat4 skyInvViewProj = glm::inverse(skyProj * glm::mat4(glm::mat3(cam.View)));

        s_SkyboxShader->Bind();
        s_SkyboxShader->SetInt("u_Skybox", 0);
        s_SkyboxShader->SetFloat("u_Exposure", exposure);
        s_SkyboxShader->SetFloat3("u_Tint", tint);
        s_SkyboxShader->SetMat4("u_SkyInvViewProj", skyInvViewProj);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cube);
        static uint32_t s_SkyVAO = 0;
        if (!s_SkyVAO)
            glGenVertexArrays(1, &s_SkyVAO);
        glBindVertexArray(s_SkyVAO);
        {
            // The sky shader writes the colour only; the scene target's other attachments (normal, albedo, sun shadow, indirect light) keep
            // the clear values (see DrawBufferGuard)
            DrawBufferGuard colourOnly(0x1);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);
        }

        glDepthMask(GL_TRUE);
        glDepthFunc(prevDepthFunc);
        if (cull) glEnable(GL_CULL_FACE);
        Renderer::GetStats().DrawCalls++;
    }

    void Renderer3D::DrawSkybox(std::shared_ptr<Cubemap> skybox, float exposure, float rotation, const glm::vec3& tint)
    {
        if (skybox && skybox != s->Env.Skybox)
        {
            s->Env.Skybox = skybox;
            UpdateEnvironmentMap();
        }
        s->Env.SkyboxExposure = exposure;
        s->Env.SkyboxRotation = rotation;
        s->Env.SkyboxTint = tint;
        s->FrameDirty = true;
        DrawEnvironment();
    }

    // ------------------------------------------------------------------ Drawing

    void Renderer3D::ApplyCulling(const std::shared_ptr<Material>& material, bool doubleSided)
    {
        Material::CullMode mode = material ? material->Culling : Material::CullMode::Back;
        if (doubleSided || mode == Material::CullMode::Off)
        {
            glDisable(GL_CULL_FACE);
            return;
        }
        glEnable(GL_CULL_FACE);
        glCullFace(mode == Material::CullMode::Front ? GL_FRONT : GL_BACK);
    }

    namespace
    {
        int s_ForcedLOD = -1;
        bool s_FrustumCulling = true;
        int s_OpaqueSorting = 1;
        uint32_t s_QueuedVertexColors = 0;

        uint32_t CurrentVertexColors()
        {
            if (!s_VertexColorBuffers || s_VertexColorMesh >= s_VertexColorBuffers->size())
                return 0;
            return (*s_VertexColorBuffers)[s_VertexColorMesh];
        }

        // In the active frame a draw outside the camera frustum is skipped (in draws outside the frame the camera is
        // unknown: drawn)
        bool CameraSees(const glm::vec3& worldCenter, const glm::vec3& worldExtents)
        {
            if (!s_FrustumCulling || !s->FrameActive)
                return true;
            if (s->FrustumDirty)
            {
                Renderer3D::ExtractFrustum(s->Camera.Projection * s->Camera.View, s->Frustum);
                s->FrustumDirty = false;
            }
            if (Renderer3D::BoxInFrustum(s->Frustum, worldCenter, worldExtents))
                return true;
            Renderer::GetStats().CulledObjects++;
            return false;
        }

        // A mesh with unknown bounds (empty / a single point) is always drawn
        bool CameraSeesMesh(const Mesh& mesh, const glm::mat4& transform)
        {
            if (!s_FrustumCulling || !s->FrameActive || !(mesh.GetBoundsRadius() > 0.0f))
                return true;
            glm::vec3 center, extents;
            Renderer3D::TransformBox(transform, mesh.GetBoundsCenter(), mesh.GetBoundsExtents(), center, extents);
            return CameraSees(center, extents);
        }
    }

    void Renderer3D::SetForcedLOD(int level) { s_ForcedLOD = level; }
    int Renderer3D::GetForcedLOD() { return s_ForcedLOD; }
    void Renderer3D::SetFrustumCulling(bool enabled) { s_FrustumCulling = enabled; }
    bool Renderer3D::GetFrustumCulling() { return s_FrustumCulling; }
    void Renderer3D::SetOpaqueSorting(int mode) { s_OpaqueSorting = std::clamp(mode, 0, 1); }
    int Renderer3D::GetOpaqueSorting() { return s_OpaqueSorting; }

    bool Renderer3D::BoxInFrustum(const glm::vec4 planes[6], const glm::vec3& center, const glm::vec3& extents)
    {
        for (int i = 0; i < 6; ++i)
        {
            const glm::vec3 n(planes[i]);
            // The box's half thickness along the plane normal: if the centre is further than this outside the plane the
            // box is fully outside
            const float r = extents.x * std::abs(n.x) + extents.y * std::abs(n.y) + extents.z * std::abs(n.z);
            if (glm::dot(n, center) + planes[i].w < -r)
                return false;
        }
        return true;
    }

    void Renderer3D::TransformBox(const glm::mat4& m, const glm::vec3& center, const glm::vec3& extents, glm::vec3& outCenter,
                                  glm::vec3& outExtents)
    {
        outCenter = glm::vec3(m * glm::vec4(center, 1.0f));
        outExtents = glm::abs(glm::vec3(m[0])) * extents.x + glm::abs(glm::vec3(m[1])) * extents.y + glm::abs(glm::vec3(m[2])) * extents.z;
    }

    bool Renderer3D::SkinnedModelBounds(const Model& model, const glm::mat4* bones, uint32_t boneCount, uint32_t palette,
                                        glm::vec3& outCenter, glm::vec3& outExtents)
    {
        // A skin vertex is the weighted mean of its positions moved by the matrices of the affecting bones (the shader
        // normalises the weights): the union of the bind boxes each bone carries encloses it in every pose
        glm::vec3 mn(std::numeric_limits<float>::max()), mx(-std::numeric_limits<float>::max());
        bool any = false;
        for (const auto& mesh : model.SkinnedMeshes)
        {
            if (!mesh)
                continue;
            for (const auto& box : mesh->GetBoneBoxes())
            {
                glm::vec3 c = box.Center, e = box.Extents;
                if (box.Bone >= 0)
                {
                    const uint32_t b = (uint32_t)box.Bone;
                    if (bones && b < boneCount)
                        TransformBox(bones[b], box.Center, box.Extents, c, e);
                    else if (b >= palette)
                        return false;   // a bone not uploaded to the shader: its position is unknown, the model is not culled
                }
                mn = glm::min(mn, c - e);
                mx = glm::max(mx, c + e);
                any = true;
            }
        }
        if (!any)
            return false;
        outCenter = (mn + mx) * 0.5f;
        outExtents = (mx - mn) * 0.5f;
        return true;
    }

    int Renderer3D::SelectMeshLOD(const Mesh& mesh, const glm::mat4& transform)
    {
        if (!mesh.HasLODs())
            return 0;
        if (s_ForcedLOD >= 0)
            return std::min(s_ForcedLOD, mesh.GetLODCount() - 1);
        const RenderCamera& cam = s->Camera;
        const glm::vec3 center = glm::vec3(transform * glm::vec4(mesh.GetBoundsCenter(), 1.0f));
        const float scale = std::max({ glm::length(glm::vec3(transform[0])), glm::length(glm::vec3(transform[1])), glm::length(glm::vec3(transform[2])) });
        const float radius = mesh.GetBoundsRadius() * scale;
        float screen = radius * std::abs(cam.Projection[1][1]);
        if (!cam.Orthographic)
            screen /= std::max(glm::distance(center, cam.Position), 1e-3f);
        screen *= std::max(QualitySettings::GetPreset().LODBias, 0.01f);
        return mesh.SelectLOD(screen);
    }

    void Renderer3D::ExtractFrustum(const glm::mat4& vp, glm::vec4 planes[6])
    {
        // Gribb-Hartmann: row combinations, normalised (point·xyz + w >= 0 inside)
        const glm::vec4 r0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
        const glm::vec4 r1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
        const glm::vec4 r2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
        const glm::vec4 r3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);
        planes[0] = r3 + r0; planes[1] = r3 - r0;
        planes[2] = r3 + r1; planes[3] = r3 - r1;
        planes[4] = r3 + r2; planes[5] = r3 - r2;
        for (int i = 0; i < 6; ++i)
            planes[i] /= std::max(glm::length(glm::vec3(planes[i])), 1e-9f);
    }

    uint32_t Renderer3D::DrawClusterMesh(const ClusterMesh& clusters, const glm::mat4& transform, const std::shared_ptr<Material>& materialIn,
                                         float thresholdPixels, bool debugColors, uint32_t* outClusterCount)
    {
        if (!clusters.IsUploaded())
            return 0;
        std::shared_ptr<Material> material = materialIn ? materialIn : Material::CreateDefault();
        const RenderCamera& cam = s->Camera;
        // Selection: the camera in object space, the error is converted into pixels
        const glm::mat4 inv = glm::inverse(transform);
        const glm::vec3 cameraLocal = glm::vec3(inv * glm::vec4(cam.Position, 1.0f));
        const float scale = std::max({ glm::length(glm::vec3(transform[0])), glm::length(glm::vec3(transform[1])), glm::length(glm::vec3(transform[2])) });
        const float pixelScale = std::abs(cam.Projection[1][1]) * (float)std::max(cam.ViewportHeight, 1u) * 0.5f;
        glm::vec4 frustum[6];
        ExtractFrustum(cam.Projection * cam.View, frustum);
        static thread_local std::vector<uint32_t> s_Selected;
        clusters.Select(cameraLocal, scale, pixelScale, thresholdPixels, cam.Orthographic, transform, frustum, s_Selected);
        if (outClusterCount)
            *outClusterCount = (uint32_t)s_Selected.size();
        if (s_Selected.empty())
            return 0;

        UploadFrameData();
        const std::shared_ptr<Shader> shader = SurfaceShader(*material);
        if (!shader || !shader->IsValid())
            return 0;
        shader->Bind();
        BindFrameResources(shader);
        shader->SetMat4("u_Transform", transform);
        shader->SetMat4("u_NormalMatrix", glm::mat4(glm::inverseTranspose(glm::mat3(transform))));
        shader->SetInt("u_ReceiveShadows", s->ReceiveShadows ? 1 : 0);
        shader->SetInt("u_Lightmapped", s->Lightmapped ? 1 : 0);
        shader->SetFloat3("u_Tint", s->Tint);
        shader->SetInt("u_UseVertexColor", 0);
        // Tree wind only in DrawMeshInternal (so it does not stay in the program from a previous
        // tree draw)
        shader->SetFloat4("u_TreeWindParams", glm::vec4(0.0f));
        material->Bind(shader);
        if (material->MaterialShader)
            material->BindGraphUniforms(shader);
        ApplyCulling(material, false);
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        uint32_t triangles = 0;
        if (debugColors)
        {
            // The Nanite "Clusters" visualisation: every cluster in its own colour (drawn one by
            // one)
            static thread_local std::vector<uint32_t> s_One(1);
            for (uint32_t c : s_Selected)
            {
                uint32_t h = c * 2654435761u;
                const glm::vec3 color(((h >> 0) & 255) / 255.0f, ((h >> 8) & 255) / 255.0f, ((h >> 16) & 255) / 255.0f);
                shader->SetFloat3("u_Material.Albedo", glm::mix(color, glm::vec3(1.0f), 0.15f));
                s_One[0] = c;
                triangles += clusters.Draw(s_One);
            }
        }
        else
            triangles = clusters.Draw(s_Selected);
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDisable(GL_CULL_FACE);
        auto& stats = Renderer::GetStats();
        stats.DrawCalls++;
        stats.MeshCount++;
        stats.Triangles += triangles;
        return triangles;
    }

    void Renderer3D::BindInstanceAttributesVAO(uint32_t vertexArray, uint32_t instanceBuffer)
    {
        glBindVertexArray(vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
        for (GLuint i = 0; i < 5; ++i)
        {
            glEnableVertexAttribArray(kInstanceAttrib + i);
            glVertexAttribPointer(kInstanceAttrib + i, 4, GL_FLOAT, GL_FALSE, kInstanceStride, (const void*)(uintptr_t)(i * 16));
            glVertexAttribDivisor(kInstanceAttrib + i, 1);
        }
    }

    void Renderer3D::UnbindInstanceAttributesVAO(uint32_t vertexArray)
    {
        glBindVertexArray(vertexArray);
        for (GLuint i = 0; i < 5; ++i)
        {
            glVertexAttribDivisor(kInstanceAttrib + i, 0);
            glDisableVertexAttribArray(kInstanceAttrib + i);
        }
    }

    void Renderer3D::DrawClusterBatch(const ClusterMesh& clusters, const std::shared_ptr<Material>& materialIn, uint32_t instanceBuffer,
                                      uint32_t commandBuffer, uint32_t countBuffer, uint32_t countOffset, uint32_t maxDraws,
                                      bool lightmapped, bool receiveShadows)
    {
        if (!clusters.IsUploaded() || !instanceBuffer || !commandBuffer || maxDraws == 0 || !glMultiDrawElementsIndirectCount)
            return;
        std::shared_ptr<Material> material = materialIn ? materialIn : Material::CreateDefault();
        UploadFrameData();
        const std::shared_ptr<Shader> shader = SurfaceShader(*material);
        if (!shader || !shader->IsValid())
            return;
        shader->Bind();
        BindFrameResources(shader);
        // The instance matrix in the attributes (u_Transform identity): the normal matrix from the
        // instance in the shader
        shader->SetMat4("u_Transform", glm::mat4(1.0f));
        shader->SetMat4("u_NormalMatrix", glm::mat4(1.0f));
        shader->SetInt("u_Instanced", 1);
        shader->SetInt("u_ReceiveShadows", receiveShadows ? 1 : 0);
        shader->SetInt("u_Lightmapped", lightmapped ? 1 : 0);
        shader->SetFloat3("u_Tint", glm::vec3(1.0f));   // carries the instance colour (a_InstanceColor)
        shader->SetInt("u_UseVertexColor", 0);
        shader->SetFloat4("u_TreeWindParams", glm::vec4(0.0f));
        material->Bind(shader);
        if (material->MaterialShader)
            material->BindGraphUniforms(shader);
        ApplyCulling(material, false);
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        clusters.GetVertexArray()->Bind();
        GLint boundVao = 0;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &boundVao);
        const uint32_t vao = (uint32_t)boundVao;
        BindInstanceAttributesVAO(vao, instanceBuffer);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, commandBuffer);
        glBindBuffer(GL_PARAMETER_BUFFER, countBuffer);
        PassSplit::BeforeDraw();
        glMultiDrawElementsIndirectCount(GL_TRIANGLES, GL_UNSIGNED_INT, nullptr, (GLintptr)countOffset, (GLsizei)maxDraws, 0);
        glBindBuffer(GL_PARAMETER_BUFFER, 0);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
        UnbindInstanceAttributesVAO(vao);
        shader->SetInt("u_Instanced", 0);
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDisable(GL_CULL_FACE);
        auto& stats = Renderer::GetStats();
        stats.DrawCalls++;
        stats.MeshCount++;
    }

    namespace
    {
        // MotionTrack::SlowMove; boxed: the object's shadow box is in ShadowBoxes already
        void TrackSlowMove(const Mesh& mesh, uint64_t key, const glm::mat4& now, const glm::mat4& before, bool moved, bool boxed)
        {
            constexpr float kStep = 0.25f;     // pixels, as for the motion flag
            constexpr int kKeep = 64;          // frames after the last step (longer than SunNow.cqsh gives the accumulated picture to settle)
            constexpr int kForget = 240;       // frames without a step: a wiggle, its next movement starts anew
            const auto known = s_MotionCur->PrevSlow.find(key);
            const bool has = known != s_MotionCur->PrevSlow.end();
            if (!moved && !has)
                return;
            MotionTrack::SlowMove m;
            if (has)
                m = known->second;
            else
                m.Anchor = before;
            m.Left = std::max(m.Left - 1, 0);
            ++m.Age;
            if (ScreenMotionPx(mesh, now, m.Anchor) >= kStep)
            {
                m.Anchor = now;
                m.Left = kKeep;
                m.Age = 0;
            }
            if (m.Left == 0 && m.Age > kForget)
                return;
            s_MotionCur->CurSlow[key] = m;
            if (m.Left == 0 || boxed || !s || !s->HasSun || !s_DrawCastsShadows)
                return;
            glm::vec3 c, e;
            Renderer3D::TransformBox(now, mesh.GetBoundsCenter(), mesh.GetBoundsExtents(), c, e);
            const float margin = 0.15f + 0.1f * std::max(e.x, std::max(e.y, e.z));
            s_MotionCur->SlowShadowBoxes.push_back(glm::vec4(c - e - margin, 0.0f));
            s_MotionCur->SlowShadowBoxes.push_back(glm::vec4(c + e + margin, 0.0f));
        }
    }

    void Renderer3D::DrawMeshInternal(const std::shared_ptr<Mesh>& meshIn, const glm::mat4& transform,
                                      const std::shared_ptr<Material>& materialIn, bool doubleSided, bool fromQueue)
    {
        if (!meshIn)
            return;
        // Motion (TAA): before culling so the ID stays stable; a graph material may change over time -> moving
        const glm::mat4* prevTransform = nullptr;
        uint64_t motionKey = 0;
        const bool transformMoved = !fromQueue && TrackMeshMotion(meshIn.get(), transform, &prevTransform, &motionKey);
        if (!fromQueue && s_MotionCur && (!materialIn || materialIn->Rendering != Material::RenderMode::Transparent))
            s_MotionCur->CurFoot[motionKey] = { meshIn, transform };
        const glm::mat4 prevCopy = prevTransform ? *prevTransform : transform;   // the map may change in later draws
        // Moved in one of the last 3 frames, in place now: drawn into the motion vector pass with zero motion (MotionTrack::CurRecentMove)
        bool pausedMover = false;
        if (!fromQueue && s_MotionCur && prevTransform && (!materialIn || materialIn->Rendering != Material::RenderMode::Transparent))
        {
            if (transformMoved)
                s_MotionCur->CurRecentMove[motionKey] = 0;
            else
            {
                auto recent = s_MotionCur->PrevRecentMove.find(motionKey);
                if (recent != s_MotionCur->PrevRecentMove.end() && recent->second < 3)
                {
                    s_MotionCur->CurRecentMove[motionKey] = recent->second + 1;
                    pausedMover = true;
                }
            }
        }
        // Tree wind: the vertices sway every frame (moving even if the transform stays the same)
        const bool windy = s->WindParams.y > 0.0f;
        // A subpixel wiggle (a physics cube shaking when a bullet hits or while falling asleep): the motion vector is still written
        // (the history settles exactly into place) but the object does not count as "moving". Even a 0.1 mm wiggle used to mark the
        // whole silhouette as moving in TAA and its old place as an opened area: when firing at the cubes the dark lines between them
        // flickered for more than half a second
        const bool subPixel = transformMoved && prevTransform && !windy && !(materialIn && materialIn->MaterialShader) && s_MotionCur
                              && meshIn->GetBoundsRadius() > 0.0f && ScreenMotionPx(*meshIn, transform, *prevTransform) < 0.25f;
        const bool moving = fromQueue ? s_QueuedMoving : ((transformMoved && !subPixel) || windy || (s_MotionCur && materialIn && materialIn->MaterialShader));
        // The shadow of a displaced (or wind-swayed) object moves too (even if the camera does not see it, its shadow may fall into
        // view)
        if (((transformMoved && !subPixel) || windy) && !fromQueue && s_MotionCur && meshIn->GetBoundsRadius() > 0.0f && (!materialIn || materialIn->Rendering != Material::RenderMode::Transparent))
        {
            glm::vec3 c, e;
            TransformBox(transform, meshIn->GetBoundsCenter(), meshIn->GetBoundsExtents(), c, e);
            glm::vec3 moved;
            const bool slid = prevTransform && !windy && !(materialIn && materialIn->MaterialShader)
                              && SlidOnly(transform, *prevTransform, meshIn->GetBoundsCenter(), meshIn->GetBoundsRadius(), moved);
            AddShadowBox(c, e, slid ? &moved : nullptr);
            AddOccluderBox(c, e);
        }
        if (!fromQueue && s_MotionCur && prevTransform && !windy && meshIn->GetBoundsRadius() > 0.0f && (!materialIn || materialIn->Rendering != Material::RenderMode::Transparent))
            TrackSlowMove(*meshIn, motionKey, transform, prevCopy, transformMoved, transformMoved && !subPixel);
        // Frustum culling: a mesh outside the camera frustum is not drawn and not added to the
        // transparent queue
        if (!fromQueue && !CameraSeesMesh(*meshIn, transform))
            return;
        // Mesh Paint: instance-specific vertex colours (for a draw from the queue, the buffer captured when
        // it was queued)
        const uint32_t vertexColors = fromQueue ? s_QueuedVertexColors : CurrentVertexColors();
        // Automatic LOD: a simplified level on distant objects (a painted object LOD0: the vertex order is
        // kept)
        const Mesh* mesh = (meshIn->HasLODs() && !vertexColors) ? meshIn->GetLOD(SelectMeshLOD(*meshIn, transform)) : meshIn.get();
        std::shared_ptr<Material> material = materialIn ? materialIn : Material::CreateDefault();

        if (material->Rendering == Material::RenderMode::Transparent && !fromQueue && s->FrameActive)
        {
            // A transparent mesh that appears / moves, and one that appeared (moved) last frame and stays in place now (permanent:
            // its history is renewed)
            if (s_MotionCur && transformMoved)
                s_MotionCur->CurMovedTransparent.insert(motionKey);
            else if (s_MotionCur && !transformMoved && prevTransform && s_MotionCur->PrevMovedTransparent.count(motionKey))
                s_MotionCur->SettledTransparent.push_back({ meshIn, transform });
            float dist = glm::length(glm::vec3(transform[3]) - s->Camera.Position);
            s->Transparent.push_back({ meshIn, transform, material, doubleSided, dist, CurrentVertexColors(), s->Tint, moving, s->Lightmapped });
            // Transparents do not write into the G-buffer: if moving, the pixels they cover are written into the TAA reactive
            // mask while drawing (below); in a multisampled scene against the resolved depth before TAA (RenderLateReactive),
            // failing that the screen rectangle
            if (moving && meshIn->GetBoundsRadius() > 0.0f && !PostProcessStack::CanDrawReactive() && s_MotionCur && PostProcessStack::WantsMotionData())
                s_MotionCur->LateReactive.push_back({ meshIn, transform });
            else if (moving && meshIn->GetBoundsRadius() > 0.0f && !PostProcessStack::CanDrawReactive())
            {
                glm::vec3 c, e;
                TransformBox(transform, meshIn->GetBoundsCenter(), meshIn->GetBoundsExtents(), c, e);
                AddMotionBox(c, e);
            }
            return;
        }
        // The GBAA / SRAA geometry list (Opaque mode only: the visible edge of an alpha-tested surface is not a triangle edge;
        // tree geometry swaying in the wind is not added since it does not sway in this pass)
        if (!fromQueue && s_GeometryCur && material->Rendering != Material::RenderMode::Transparent)
        {
            const Material::CullMode cull = material->Culling;
            GeometryDraw g;
            g.MeshRef = meshIn;
            g.Draw = mesh;
            g.Transform = transform;
            g.Cull = (doubleSided || cull == Material::CullMode::Off) ? 0 : (cull == Material::CullMode::Front ? 2 : 1);
            g.Edge = material->Rendering == Material::RenderMode::Opaque && !windy;
            if (windy)
            {
                g.Wind = s->Wind;
                g.WindParams = s->WindParams;
            }
            // An alpha-tested surface is clipped with the object UVs (as in the shadow pass); the hole of an alpha-tested surface
            // with world-aligned UVs or a graph material cannot be built in the depth pass: not recorded (the grid is found from the
            // scene depth there)
            bool replayable = true;
            if (material->Rendering == Material::RenderMode::Cutout)
            {
                if (material->AlbedoMap && !material->WorldAligned && !material->MaterialShader)
                {
                    g.Cutout = material->AlbedoMap;
                    g.AlphaClip = material->AlphaClip;
                    g.Alpha = material->Opacity;
                    g.UVScale = material->Tiling;
                    g.UVOffset = material->Offset;
                }
                else
                    replayable = false;
            }
            if (replayable)
                s_GeometryCur->push_back(std::move(g));
        }
        if (!fromQueue && moving && s_MotionCur && material->Rendering != Material::RenderMode::Transparent
            && (!((transformMoved && prevTransform) || windy || pausedMover) || material->MaterialShader || material->Rendering == Material::RenderMode::Cutout))
            s_MotionCur->FlagWithoutVelocity = true;
        // A moving opaque object: drawn with its own motion in the TAA motion vector pass (if its previous position is known). A
        // tree swaying in the wind every frame even if its transform does not change (the vertices sway at two times)
        if (!fromQueue && ((transformMoved && prevTransform) || windy || pausedMover) && s_MotionCur && material->Rendering != Material::RenderMode::Transparent)
        {
            MotionTrack::VelocityDraw v;
            v.MeshRef = meshIn;
            v.Draw = mesh;
            v.Cur = transform;
            v.Prev = prevCopy;
            const Material::CullMode cull = material->Culling;
            v.Cull = (doubleSided || cull == Material::CullMode::Off) ? 0 : (cull == Material::CullMode::Front ? 2 : 1);
            v.Exact = !material->MaterialShader;   // a graph material may have vertex motion: approximate
            v.Wind = windy ? s->Wind : glm::vec4(0.0f);
            v.WindParams = windy ? s->WindParams : glm::vec2(0.0f);
            v.SubPixel = subPixel || pausedMover;   // a paused mover has no old place to mark
            v.Cover = (meshIn->GetBoundsRadius() > 0.0f && !windy) ? CoverageTransform(meshIn->GetBoundsCenter(), meshIn->GetBoundsExtents(), transform, prevCopy) : prevCopy;
            if (material->Rendering == Material::RenderMode::Cutout && material->AlbedoMap)
            {
                v.Cutout = material->AlbedoMap;
                // As in PBR: discarded if texture alpha x Opacity < Alpha Clip
                v.AlphaClip = material->AlphaClip / std::max(material->Opacity, 1e-3f);
                v.UVScale = material->Tiling;
                v.UVOffset = material->Offset;
            }
            s_MotionCur->Velocity.push_back(std::move(v));
            // The "previous position" draw of the motion vector pass marks the old place (a teleport, a respawn, a fast
            // object) pixel by pixel. The coarse screen rectangle additionally added here was removed: a world-axis-aligned
            // box covered a wide strip from the muzzle to the top of the screen for a thin bullet flying diagonally (a scaled
            // cube from the pool), and TAA dropped three frames of history there: when firing over the cube the lines were
            // erased and the corners became jagged
        }
        // Opaque: into the queue (FlushOpaque draws near to far)
        if (!fromQueue && s->FrameActive && s_OpaqueSorting)
        {
            const glm::vec3 center = glm::vec3(transform * glm::vec4(meshIn->GetBoundsCenter(), 1.0f));
            const glm::vec3 d = center - s->Camera.Position;
            // The sort distance: centre + world radius. A large floor / wall / ceiling (even if its centre looks near)
            // is drawn after small objects; its pixels under the items on it are rejected without shading
            const float scale = std::sqrt(std::max({ glm::dot(glm::vec3(transform[0]), glm::vec3(transform[0])),
                                                     glm::dot(glm::vec3(transform[1]), glm::vec3(transform[1])),
                                                     glm::dot(glm::vec3(transform[2]), glm::vec3(transform[2])) }));
            const float far = std::sqrt(glm::dot(d, d)) + meshIn->GetBoundsRadius() * scale;
            const float dist2 = far * far;
            // Alpha-tested (discard): no early depth test possible, drawn after the opaques' depth is written
            const uint32_t key = material->Rendering == Material::RenderMode::Cutout ? 1u : 0u;
            s->Opaque.push_back({ meshIn, transform, material, dist2, key, vertexColors, s->Tint, doubleSided, s->ReceiveShadows, moving, s->Lightmapped,
                                  s->Wind, s->WindParams });
            return;
        }

        UploadFrameData();

        glm::vec3 worldCenter(0.0f), worldExtents(0.0f);
        const bool boxKnown = !windy && meshIn->GetBoundsRadius() > 0.0f && !s->LightReach.empty();
        if (boxKnown)
            TransformBox(transform, meshIn->GetBoundsCenter(), meshIn->GetBoundsExtents(), worldCenter, worldExtents);
        const std::shared_ptr<Shader> shader = SurfaceShader(*material, boxKnown ? &worldCenter : nullptr, boxKnown ? &worldExtents : nullptr);
        if (!shader || !shader->IsValid())
            return;
        shader->Bind();
        BindFrameResources(shader);

        shader->SetMat4("u_Transform", transform);
        shader->SetMat4("u_NormalMatrix", glm::mat4(glm::inverseTranspose(glm::mat3(transform))));
        shader->SetInt("u_ReceiveShadows", s->ReceiveShadows ? 1 : 0);
        shader->SetInt("u_Lightmapped", s->Lightmapped ? 1 : 0);
        shader->SetFloat3("u_Tint", s->Tint);
        // Tree wind (Include/TreeWind.glsl): y = 0 when off
        shader->SetFloat4("u_TreeWind", s->Wind);
        shader->SetFloat4("u_TreeWindParams", glm::vec4(GetWindTime(), s->WindParams.y > 0.0f ? 1.0f : 0.0f, s->WindParams.x, s->WindParams.y));
        // Opaque objects in the queue one after another with the same material: its ~45 values and 6 textures are already in the program and nothing
        // between two draws of the queue changes them. (A graph material has values that change with time: always sent)
        const bool sameMaterial = fromQueue && !material->MaterialShader && s_QueuedMaterial == material.get() && s_QueuedShader == shader.get();
        if (sameMaterial)
            PassSplit::MaterialBound(shader->GetRendererID(), true);
        else
        {
            material->Bind(shader);
            if (material->MaterialShader)
                material->BindGraphUniforms(shader);
        }
        s_QueuedMaterial = fromQueue ? material.get() : nullptr;
        s_QueuedShader = fromQueue ? shader.get() : nullptr;

        ApplyCulling(material, doubleSided);
        bool transparent = material->Rendering == Material::RenderMode::Transparent;
        if (transparent)
        {
            glEnable(GL_BLEND);
            SetSceneBlend();
            glDepthMask(GL_FALSE);
        }

        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        // A colour stream is bound to the shared VAO for this draw and turned off after the draw (the other
        // instances read white)
        const bool painted = vertexColors && mesh->GetVertexArray();
        shader->SetInt("u_UseVertexColor", painted ? 1 : 0);
        if (painted)
        {
            mesh->GetVertexArray()->Bind();
            glBindBuffer(GL_ARRAY_BUFFER, vertexColors);
            glEnableVertexAttribArray(kVertexColorAttrib);
            glVertexAttribPointer(kVertexColorAttrib, 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, nullptr);
        }
        if (moving)
            shader->SetFloat("u_MotionFlag", 2.0f);
        RenderCommand::DrawIndexed(mesh->GetVertexArray(), mesh->GetIndexCount());
        if (moving)
            shader->SetFloat("u_MotionFlag", 0.0f);   // later draws using the same program start without motion
        if (painted)
        {
            mesh->GetVertexArray()->Bind();
            glDisableVertexAttribArray(kVertexColorAttrib);
        }
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        if (transparent)
        {
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            Renderer::GetStats().TransparentDraws++;
            // A moving transparent mesh (a bullet trail, a muzzle flash): only the pixels it covers are written into the TAA
            // reactive mask. If the mask cannot be written (the scene target is not bound) it falls back to the screen
            // rectangle
            if (moving && PostProcessStack::CanDrawReactive() && !DrawReactiveMesh(*mesh, transform, material.get())
                && meshIn->GetBoundsRadius() > 0.0f)
            {
                glm::vec3 c, e;
                TransformBox(transform, meshIn->GetBoundsCenter(), meshIn->GetBoundsExtents(), c, e);
                AddMotionBox(c, e);
            }
        }
        glDisable(GL_CULL_FACE);

        auto& stats = Renderer::GetStats();
        stats.DrawCalls++;
        stats.MeshCount++;
        stats.Vertices += mesh->GetVertexCount();
        stats.Triangles += mesh->GetIndexCount() / 3;
    }

    void Renderer3D::BindInstanceAttributes(const Mesh& mesh, uint32_t instanceBuffer, uint32_t firstInstance)
    {
        BindInstanceAttributes(*mesh.GetVertexArray(), instanceBuffer, firstInstance);
    }
    void Renderer3D::UnbindInstanceAttributes(const Mesh& mesh) { UnbindInstanceAttributes(*mesh.GetVertexArray()); }

    void Renderer3D::BindInstanceAttributes(const VertexArray& geometry, uint32_t instanceBuffer, uint32_t firstInstance)
    {
        geometry.Bind();
        glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
        const uintptr_t base = (uintptr_t)firstInstance * (uintptr_t)kInstanceStride;
        for (GLuint i = 0; i < 5; ++i)
        {
            glEnableVertexAttribArray(kInstanceAttrib + i);
            glVertexAttribPointer(kInstanceAttrib + i, 4, GL_FLOAT, GL_FALSE, kInstanceStride, (const void*)(base + i * 16));
            glVertexAttribDivisor(kInstanceAttrib + i, 1);
        }
    }

    void Renderer3D::UnbindInstanceAttributes(const VertexArray& geometry)
    {
        geometry.Bind();
        for (GLuint i = 0; i < 5; ++i)
        {
            glVertexAttribDivisor(kInstanceAttrib + i, 0);
            glDisableVertexAttribArray(kInstanceAttrib + i);
        }
    }

    void Renderer3D::DrawMeshInstanced(const std::shared_ptr<Mesh>& mesh, const glm::mat4& transform, uint32_t instanceBuffer,
                                       uint32_t instanceCount, const std::shared_ptr<Material>& materialIn,
                                       const std::vector<glm::mat4>* fallbackTransforms, bool doubleSided, uint32_t firstInstance)
    {
        if (!mesh || !mesh->GetVertexArray() || !instanceBuffer || instanceCount == 0)
            return;
        std::shared_ptr<Material> material = materialIn ? materialIn : Material::CreateDefault();
        if (material->MaterialShader && material->MaterialShader->IsValid())
        {
            if (fallbackTransforms)
                for (const glm::mat4& local : *fallbackTransforms)
                    DrawMeshInternal(mesh, transform * local, material, doubleSided, false);
            return;
        }
        if (!s_PBRShader || !s_PBRShader->IsValid())
            return;
        // The exact depth of the editor grid (355): the opaque instance set is recorded too (GBAA / SRAA do not use it). Alpha-tested
        // instances (grass / leaf cards) are not recorded: the hole of a card cannot be built in the instanced depth pass, the grid is
        // found from the scene depth there
        if (s_GeometryCur && material->Rendering == Material::RenderMode::Opaque)
        {
            const Material::CullMode cull = material->Culling;
            GeometryDraw g;
            g.MeshRef = mesh;
            g.Draw = mesh.get();
            g.Transform = transform;
            g.Cull = (doubleSided || cull == Material::CullMode::Off) ? 0 : (cull == Material::CullMode::Front ? 2 : 1);
            g.Edge = false;
            g.Type = GeometryDraw::Kind::Instanced;
            g.InstanceBuffer = instanceBuffer;
            g.FirstInstance = firstInstance;
            g.InstanceCount = instanceCount;
            s_GeometryCur->push_back(std::move(g));
        }
        UploadFrameData();
        const std::shared_ptr<Shader> shader = SurfaceShader(*material);
        shader->Bind();
        BindFrameResources(shader);
        shader->SetMat4("u_Transform", transform);
        shader->SetMat4("u_NormalMatrix", glm::mat4(glm::inverseTranspose(glm::mat3(transform))));
        shader->SetInt("u_ReceiveShadows", s->ReceiveShadows ? 1 : 0);
        shader->SetInt("u_Lightmapped", s->Lightmapped ? 1 : 0);
        shader->SetFloat3("u_Tint", s->Tint);
        shader->SetInt("u_UseVertexColor", 0);
        shader->SetFloat4("u_TreeWindParams", glm::vec4(0.0f));   // the instanced draw without wind (so it does not stay from the previous tree)
        shader->SetInt("u_Instanced", 1);
        material->Bind(shader);
        ApplyCulling(material, doubleSided);
        const bool transparent = material->Rendering == Material::RenderMode::Transparent;
        if (transparent)
        {
            glEnable(GL_BLEND);
            SetSceneBlend();
            glDepthMask(GL_FALSE);
        }
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        BindInstanceAttributes(*mesh, instanceBuffer, firstInstance);
        PassSplit::BeforeDraw();
        glDrawElementsInstanced(GL_TRIANGLES, (GLsizei)mesh->GetIndexCount(), GL_UNSIGNED_INT, nullptr, (GLsizei)instanceCount);
        UnbindInstanceAttributes(*mesh);
        shader->SetInt("u_Instanced", 0);
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        if (transparent)
        {
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        glDisable(GL_CULL_FACE);

        auto& stats = Renderer::GetStats();
        stats.DrawCalls++;
        stats.MeshCount += instanceCount;
        stats.Vertices += mesh->GetVertexCount() * instanceCount;
        stats.Triangles += mesh->GetIndexCount() / 3 * instanceCount;
    }

    void Renderer3D::DrawTerrain(const std::shared_ptr<Mesh>& mesh, const glm::mat4& transform, const TerrainDrawParams& params)
    {
        if (!mesh || !s_TerrainShader || !s_TerrainShader->IsValid())
            return;
        if (s_GeometryCur)
        {
            GeometryDraw g;
            g.MeshRef = mesh;
            g.Draw = mesh.get();
            g.Transform = transform;
            g.Cull = 1;
            g.Edge = false;
            s_GeometryCur->push_back(std::move(g));
        }
        UploadFrameData();
        auto& shader = s_TerrainShader;
        shader->Bind();
        BindFrameResources(shader);
        shader->SetMat4("u_Transform", transform);
        shader->SetMat4("u_NormalMatrix", glm::mat4(glm::inverseTranspose(glm::mat3(transform))));
        shader->SetInt("u_ReceiveShadows", (params.ReceiveShadows && s->ReceiveShadows) ? 1 : 0);
        shader->SetInt("u_Lightmapped", 1);
        shader->SetFloat3("u_Tint", glm::vec3(1.0f));
        shader->SetInt("u_LayerCount", params.LayerCount);
        shader->SetFloat2("u_TerrainSize", params.Size);

        // Textures: 6 = splat, 7..10 = layers (8..11 normally reserved for Shader Graph; terrain does not use a
        // graph)
        if (!s_TerrainWhite)
        {
            s_TerrainWhite = Texture2D::Create(1, 1);
            uint32_t white = 0xffffffff;
            s_TerrainWhite->SetData(&white, 4);
        }
        const auto& s_White = s_TerrainWhite;
        (params.Splat ? params.Splat : s_White)->Bind(6);
        shader->SetInt("u_Splat", 6);
        for (int i = 0; i < 4; ++i)
        {
            const auto& tex = params.Layers[(size_t)i];
            (tex ? tex : s_White)->Bind((uint32_t)(7 + i));
            char name[32];
            snprintf(name, sizeof(name), "u_Layer%d", i);
            shader->SetInt(name, 7 + i);
            snprintf(name, sizeof(name), "u_LayerTint[%d]", i);
            shader->SetFloat4(name, params.Tint[(size_t)i]);
            snprintf(name, sizeof(name), "u_LayerParams[%d]", i);
            shader->SetFloat4(name, params.Params[(size_t)i]);
        }

        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        RenderCommand::DrawIndexed(mesh->GetVertexArray(), mesh->GetIndexCount());
        if (s->Wireframe)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDisable(GL_CULL_FACE);

        auto& stats = Renderer::GetStats();
        stats.DrawCalls++;
        stats.MeshCount++;
        stats.Vertices += mesh->GetVertexCount();
        stats.Triangles += mesh->GetIndexCount() / 3;
    }

    void Renderer3D::SetDebugView(DebugView view) { s->DebugView = (int)view; s->FrameDirty = true; }
    Renderer3D::DebugView Renderer3D::GetDebugView() { return (DebugView)s->DebugView; }
    void Renderer3D::SetWireframe(bool wireframe) { s->Wireframe = wireframe; }
    bool Renderer3D::GetWireframe() { return s->Wireframe; }

    void Renderer3D::SetPlanarReflection(uint32_t texture, const glm::vec4& plane, const glm::vec4& params)
    {
        if (s->PlanarTexture == texture && s->PlanarPlane == plane && s->PlanarParams == params)
            return;
        s->PlanarTexture = texture;
        s->PlanarPlane = plane;
        s->PlanarParams = params;
        s->FrameDirty = true;
        // So the per-shader uniforms are sent again this frame
        s->ShaderFrame.clear();
    }

    void Renderer3D::SetDynamicGI(const DynamicGIBinding& gi)
    {
        const auto& c = s->GI;
        if (c.Volume0 == gi.Volume0 && c.Volume1 == gi.Volume1 && c.Volume2 == gi.Volume2 && c.Irradiance == gi.Irradiance &&
            c.Distance == gi.Distance && c.ProbeData == gi.ProbeData)
            return;
        s->GI = gi;
        s->FrameDirty = true;
    }

    void Renderer3D::InvalidateFrameBindings()
    {
        s->FrameDirty = true;
    }

    void Renderer3D::PrepareCustomShader(const std::shared_ptr<Shader>& shader)
    {
        if (!shader || !shader->IsValid())
            return;
        UploadFrameData();
        shader->Bind();
        BindFrameResources(shader);
    }

    void Renderer3D::SetDrawLightmapped(bool lightmapped)
    {
        s->Lightmapped = lightmapped;
    }

    void Renderer3D::SetReceiveShadows(bool receive)
    {
        s->ReceiveShadows = receive;
    }

    void Renderer3D::SetTint(const glm::vec3& tint)
    {
        s->Tint = tint;
    }

    void Renderer3D::SetDrawWind(const glm::vec4& wind, const glm::vec2& params)
    {
        s->Wind = wind;
        s->WindParams = params;
    }

    float Renderer3D::GetWindTime()
    {
        return TimeManager::GetTime();
    }

    float Renderer3D::GetWindPrevTime()
    {
        return TimeManager::GetTime() - TimeManager::GetDeltaTime();
    }

    void Renderer3D::DrawMesh(const std::shared_ptr<Mesh>& mesh, const glm::mat4& transform, std::shared_ptr<Material> material, bool doubleSided)
    {
        DrawMeshInternal(mesh, transform, material, doubleSided, false);
    }

    void Renderer3D::DrawDecals(const std::vector<DecalDraw>& decals)
    {
        if (decals.empty() || !s)
            return;
        // Decals read the opaque depth: the queued opaques are drawn first
        FlushOpaque();
        if (!s->DecalShader)
            s->DecalShader = Shader::Create("Engine/src/Shaders/3D/Decal.cqsh");
        if (!s->DecalShader)
            return;

        GLint drawFbo = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
        if (drawFbo == 0)
            return;   // the depth cannot be read in the default window buffer
        GLint vp[4];
        glGetIntegerv(GL_VIEWPORT, vp);
        if (vp[2] <= 0 || vp[3] <= 0)
            return;

        // The format of the current depth attachment (the copy must have the same format for the
        // blit)
        GLint objType = GL_NONE, objName = 0, format = 0;
        GLenum attachment = GL_DEPTH_ATTACHMENT;
        glGetNamedFramebufferAttachmentParameteriv(drawFbo, attachment, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &objType);
        if (objType == GL_NONE)
        {
            attachment = GL_DEPTH_STENCIL_ATTACHMENT;
            glGetNamedFramebufferAttachmentParameteriv(drawFbo, attachment, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &objType);
        }
        if (objType == GL_NONE)
            return;
        glGetNamedFramebufferAttachmentParameteriv(drawFbo, attachment, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &objName);
        if (objType == GL_TEXTURE)
            glGetTextureLevelParameteriv((GLuint)objName, 0, GL_TEXTURE_INTERNAL_FORMAT, &format);
        else if (objType == GL_RENDERBUFFER)
            glGetNamedRenderbufferParameteriv((GLuint)objName, GL_RENDERBUFFER_INTERNAL_FORMAT, &format);
        if (format == 0 || vp[2] < 1 || vp[3] < 1)
            return;

        if (!s->DecalDepthTex || s->DecalW != vp[2] || s->DecalH != vp[3] || s->DecalFormat != format)
        {
            if (s->DecalDepthTex) glDeleteTextures(1, &s->DecalDepthTex);
            if (s->DecalDepthFBO) glDeleteFramebuffers(1, &s->DecalDepthFBO);
            glCreateTextures(GL_TEXTURE_2D, 1, &s->DecalDepthTex);
            glTextureStorage2D(s->DecalDepthTex, 1, (GLenum)format, vp[2], vp[3]);
            glTextureParameteri(s->DecalDepthTex, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(s->DecalDepthTex, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(s->DecalDepthTex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(s->DecalDepthTex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glCreateFramebuffers(1, &s->DecalDepthFBO);
            bool hasStencil = format == GL_DEPTH24_STENCIL8 || format == GL_DEPTH32F_STENCIL8;
            glNamedFramebufferTexture(s->DecalDepthFBO, hasStencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, s->DecalDepthTex, 0);
            s->DecalW = vp[2];
            s->DecalH = vp[3];
            s->DecalFormat = format;
        }
        glBlitNamedFramebuffer((GLuint)drawFbo, s->DecalDepthFBO, vp[0], vp[1], vp[0] + vp[2], vp[1] + vp[3], 0, 0, vp[2], vp[3],
                               GL_DEPTH_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)drawFbo);
        glViewport(vp[0], vp[1], vp[2], vp[3]);

        UploadFrameData();
        // No writes into the other colour targets (normals, GI, the entity ID: the selection buffer is not broken)
        DrawBufferGuard colourOnly(0x1);
        GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
        GLboolean depthMask;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        // Back faces: drawn while the camera is inside the box too
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);

        auto& shader = s->DecalShader;
        shader->Bind();
        BindFrameResources(shader);
        glBindTextureUnit(0, s->DecalDepthTex);
        shader->SetInt("u_Depth", 0);
        shader->SetInt("u_Albedo", 1);
        shader->SetFloat2("u_ViewportOrigin", glm::vec2((float)vp[0], (float)vp[1]));
        shader->SetFloat2("u_ViewportSize", glm::vec2((float)vp[2], (float)vp[3]));
        shader->SetMat4("u_ViewProjection", s->Frame.ViewProjection);
        for (const auto& d : decals)
        {
            shader->SetMat4("u_Transform", d.Transform);
            shader->SetMat4("u_InvTransform", glm::inverse(d.Transform));
            shader->SetFloat4("u_Color", d.Color);
            shader->SetFloat2("u_Tiling", d.Tiling);
            shader->SetFloat2("u_Offset", d.Offset);
            shader->SetFloat("u_AngleFadeCos", d.AngleFadeCos);
            shader->SetFloat("u_Emission", d.Emission);
            shader->SetInt("u_UseTexture", d.Texture ? 1 : 0);
            if (d.Texture)
                d.Texture->Bind(1);
            s_CubeMesh->Bind();
            PassSplit::BeforeDraw();
            glDrawElements(GL_TRIANGLES, (GLsizei)s_CubeMesh->GetIndexCount(), GL_UNSIGNED_INT, nullptr);
        }

        glCullFace(GL_BACK);
        if (!cull) glDisable(GL_CULL_FACE);
        if (!blend) glDisable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (depthTest) glEnable(GL_DEPTH_TEST);
        glDepthMask(depthMask);
    }

    void Renderer3D::DrawCube(const glm::mat4& transform, std::shared_ptr<Material> material) { DrawMeshInternal(s_CubeMesh, transform, material, false, false); }
    void Renderer3D::DrawSphere(const glm::mat4& transform, std::shared_ptr<Material> material) { DrawMeshInternal(s_SphereMesh, transform, material, false, false); }
    void Renderer3D::DrawPlane(const glm::mat4& transform, std::shared_ptr<Material> material) { DrawMeshInternal(s_PlaneMesh, transform, material, false, false); }
    void Renderer3D::DrawCylinder(const glm::mat4& transform, std::shared_ptr<Material> material) { DrawMeshInternal(s_CylinderMesh, transform, material, false, false); }

    void Renderer3D::DrawModel(const glm::mat4& transform, std::shared_ptr<Model> model)
    {
        if (!model)
            return;
        for (size_t i = 0; i < model->Meshes.size(); ++i)
        {
            auto material = (i < model->Materials.size()) ? model->Materials[i] : nullptr;
            s_VertexColorMesh = i;
            DrawMeshInternal(model->Meshes[i], transform, material, false, false);
        }
        s_VertexColorMesh = 0;
    }

    void Renderer3D::SetVertexColorBuffers(const std::vector<uint32_t>* buffers)
    {
        s_VertexColorBuffers = buffers;
        s_VertexColorMesh = 0;
    }

    namespace
    {
        // > 128 bones: RGBA32F palette textures (the next one per draw; the texture of an earlier draw in the same
        // frame is not changed)
        struct BonePaletteTexture
        {
            GLuint Id = 0;
            int Rows = 0;
        };
        std::array<BonePaletteTexture, 32> s_BonePalettes;
        uint32_t s_BonePaletteNext = 0;
    }

    void Renderer3D::SetBonePalette(const std::shared_ptr<Shader>& shader, const glm::mat4* bones, uint32_t count)
    {
        if (!shader)
            return;
        if (count <= 128)
        {
            shader->SetInt("u_BoneTexture", 0);
            shader->SetInt("u_BoneCount", (int)count);
            if (count > 0)
                shader->SetMat4Array("u_BoneTransforms", bones, count);
            return;
        }
        BonePaletteTexture& t = s_BonePalettes[s_BonePaletteNext++ % s_BonePalettes.size()];
        const int rows = (int)((count * 4 + 1023) / 1024);
        if (!t.Id || t.Rows < rows)
        {
            if (t.Id) glDeleteTextures(1, &t.Id);
            glCreateTextures(GL_TEXTURE_2D, 1, &t.Id);
            glTextureStorage2D(t.Id, 1, GL_RGBA32F, 1024, rows);
            glTextureParameteri(t.Id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(t.Id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            t.Rows = rows;
        }
        static std::vector<glm::vec4> s_Staging;
        s_Staging.assign((size_t)rows * 1024, glm::vec4(0.0f));
        std::memcpy(s_Staging.data(), bones, sizeof(glm::mat4) * count);
        glTextureSubImage2D(t.Id, 0, 0, 0, 1024, rows, GL_RGBA, GL_FLOAT, s_Staging.data());
        glBindTextureUnit(24, t.Id);
        shader->SetInt("u_BonePalette", 24);
        shader->SetInt("u_BoneTexture", 1);
        shader->SetInt("u_BoneCount", (int)count);
    }

    namespace
    {
        // OWN-3: the previous frame's bones for the skinned motion vectors, always as an RGBA32F texture (u_PrevBonePalette; a
        // second uniform array of 128 matrices would not fit the smaller GL profiles)
        std::array<BonePaletteTexture, 3> s_PrevBonePalettes;
        uint32_t s_PrevBonePaletteNext = 0;
    }

    void Renderer3D::UploadPrevBones(const std::shared_ptr<Shader>& shader, std::vector<glm::mat4>& bones)
    {
        shader->SetInt("u_PrevBonePalette", 25);
        if (bones.empty())
            return;
        constexpr size_t kRow = 256;   // bones in a row of 1024 texels
        const int rows = (int)((bones.size() + kRow - 1) / kRow);
        bones.resize((size_t)rows * kRow, glm::mat4(0.0f));
        BonePaletteTexture& t = s_PrevBonePalettes[s_PrevBonePaletteNext++ % s_PrevBonePalettes.size()];
        if (!t.Id || t.Rows < rows)
        {
            if (t.Id) glDeleteTextures(1, &t.Id);
            t.Rows = (rows + 7) / 8 * 8;
            glCreateTextures(GL_TEXTURE_2D, 1, &t.Id);
            glTextureStorage2D(t.Id, 1, GL_RGBA32F, 1024, t.Rows);
            glTextureParameteri(t.Id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(t.Id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        }
        glTextureSubImage2D(t.Id, 0, 0, 0, 1024, rows, GL_RGBA, GL_FLOAT, bones.data());
        glBindTextureUnit(25, t.Id);
    }

    void Renderer3D::SetMorphDeltas(const std::shared_ptr<Shader>& shader, uint32_t texture)
    {
        if (!shader)
            return;
        if (texture)
        {
            glBindTextureUnit(23, texture);
            shader->SetInt("u_MorphDeltas", 23);
        }
        shader->SetInt("u_HasMorph", texture ? 1 : 0);
    }

    void Renderer3D::DrawSkinnedModel(const glm::mat4& transform, std::shared_ptr<Model> model,
                                      const std::vector<glm::mat4>& boneMatrices, const std::vector<uint32_t>* morphTextures)
    {
        if (!model || !model->IsSkinned || !model->SkeletonData || model->SkinnedMeshes.empty())
            return;
        if (!s_PBRSkinnedShader || !s_PBRSkinnedShader->IsValid())
            return;

        const uint32_t boneCount = model->SkeletonData->GetBoneCount();
        if (boneCount == 0)
            return;
        const uint32_t palette = boneCount;   // > 128: the texture palette (SetBonePalette)
        static std::vector<glm::mat4> s_Scratch;
        s_Scratch.resize(palette);
        for (uint32_t i = 0; i < palette; ++i)
            s_Scratch[i] = (i < boneMatrices.size()) ? boneMatrices[i] : glm::mat4(1.0f);

        // Frustum culling: if the box enclosing the animated pose is outside the camera, the model
        // is not drawn
        glm::vec3 poseCenter(0.0f), poseExtents(0.0f), worldCenter(0.0f), worldExtents(0.0f);
        const bool boxKnown = (s->FrameActive || s_MotionCur) && SkinnedModelBounds(*model, s_Scratch.data(), palette, palette, poseCenter, poseExtents);
        if (boxKnown)
        {
            TransformBox(transform, poseCenter, poseExtents, worldCenter, worldExtents);
            if (s->FrameActive && s_FrustumCulling && !CameraSees(worldCenter, worldExtents))
                return;
        }

        UploadFrameData();
        // One program for the whole model: the short one if it can draw every material (a missing one is the default: opaque, no maps)
        bool plain = s->Env.HDROutput && s->PlainFrame && ConsoleSystem::Overrides().PlainSurfaces != 0 && s_PBRSkinnedPlainShader && s_PBRSkinnedPlainShader->IsValid()
                     && !LightsReach(boxKnown ? &worldCenter : nullptr, boxKnown ? &worldExtents : nullptr);
        for (size_t i = 0; i < model->SkinnedMeshes.size() && i < model->Materials.size() && plain; ++i)
            plain = !model->Materials[i] || PlainSurface(*model->Materials[i]);
        const auto& shader = plain ? s_PBRSkinnedPlainShader : s_PBRSkinnedShader;
        if (plain)
            Renderer::GetStats().PlainSurfaceDraws++;
        shader->Bind();
        BindFrameResources(shader);
        shader->SetMat4("u_Transform", transform);
        shader->SetMat4("u_NormalMatrix", glm::mat4(glm::inverseTranspose(glm::mat3(transform))));
        SetBonePalette(shader, s_Scratch.data(), palette);
        shader->SetFloat3("u_Tint", s->Tint);
        // An animated model is moving every frame (the bones move even without a transform change): TAA leaves no trail
        // on these pixels
        shader->SetFloat("u_MotionFlag", s_MotionCur ? 2.0f : 0.0f);
        // Motion vector: the previous model transform (by the entity ID, otherwise by which draw of the same model it is); the bones are
        // this frame's
        if (s_MotionCur)
        {
            const uint64_t key = MotionKey(s_MotionCur->SkinnedOccurrence, s_MotionCur->SkinnedIdentityOccurrence, model.get());
            s_MotionCur->CurSkinned[key] = transform;
            auto prev = s_MotionCur->PrevSkinned.find(key);
            if (prev != s_MotionCur->PrevSkinned.end())
            {
                MotionTrack::SkinnedVelocityDraw v;
                v.ModelRef = model;
                v.Cur = transform;
                v.Prev = prev->second;
                v.Cover = v.Prev;
                if (boxKnown)
                {
                    v.Cover = CoverageTransform(poseCenter, poseExtents, transform, v.Prev);
                    v.BoundsCenter = poseCenter;
                    v.BoundsExtents = poseExtents;
                    v.HasBounds = true;
                }
                v.Bones.assign(s_Scratch.begin(), s_Scratch.begin() + palette);
                // OWN-3: the bones of the previous frame (same draw key, same palette size): the motion vector follows each vertex's
                // own motion, as Unreal's and Unity's skinned motion vectors do
                auto prevBones = s_MotionCur->PrevSkinnedBones.find(key);
                if (prevBones != s_MotionCur->PrevSkinnedBones.end() && prevBones->second.size() == v.Bones.size())
                    v.PrevBones = std::move(prevBones->second);   // (every draw has its own key)
                if (morphTextures)
                    v.Morph = *morphTextures;
                s_MotionCur->SkinnedVelocity.push_back(std::move(v));
            }
            else
                s_MotionCur->FlagWithoutVelocity = true;
            s_MotionCur->CurSkinnedBones[key].assign(s_Scratch.begin(), s_Scratch.begin() + palette);
        }
        // Its shadow changes every frame too
        if (s_MotionCur && boxKnown)
        {
            AddShadowBox(worldCenter, worldExtents);
            AddOccluderBox(worldCenter, worldExtents);
        }

        std::shared_ptr<std::vector<glm::mat4>> replayBones;
        if (s_GeometryCur)
            replayBones = std::make_shared<std::vector<glm::mat4>>(s_Scratch.begin(), s_Scratch.begin() + palette);
        for (size_t i = 0; i < model->SkinnedMeshes.size(); ++i)
        {
            auto& mesh = model->SkinnedMeshes[i];
            auto material = (i < model->Materials.size() && model->Materials[i]) ? model->Materials[i] : Material::CreateDefault();
            if (replayBones && mesh && mesh->GetVertexArray())
            {
                GeometryDraw g;
                g.Draw = nullptr;
                g.Transform = transform;
                const Material::CullMode cull = material->Culling;
                g.Cull = cull == Material::CullMode::Off ? 0 : (cull == Material::CullMode::Front ? 2 : 1);
                g.Edge = false;
                g.Type = GeometryDraw::Kind::Skinned;
                g.Bones = replayBones;
                g.Morph = morphTextures && i < morphTextures->size() ? (*morphTextures)[i] : 0u;
                g.SkinnedRef = mesh;
                if (boxKnown)
                {
                    g.BoxCenter = worldCenter;
                    g.BoxExtents = worldExtents;
                }
                s_GeometryCur->push_back(std::move(g));
            }
            material->Bind(shader);
            SetMorphDeltas(shader, morphTextures && i < morphTextures->size() ? (*morphTextures)[i] : 0u);
            ApplyCulling(material, false);
            if (s->Wireframe)
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            RenderCommand::DrawIndexed(mesh->GetVertexArray(), mesh->GetIndexCount());
            if (s->Wireframe)
                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

            auto& stats = Renderer::GetStats();
            stats.DrawCalls++;
            stats.MeshCount++;
            stats.Vertices += mesh->GetVertexCount();
            stats.Triangles += mesh->GetIndexCount() / 3;
        }
        shader->SetFloat("u_MotionFlag", 0.0f);
        SetMorphDeltas(shader, 0u);
        glDisable(GL_CULL_FACE);
    }

    void Renderer3D::FlushOpaque()
    {
        if (!s || s->Opaque.empty())
            return;
        // Front to back: the near surface writes the depth first, the fragments of those behind are rejected without
        // shading; the alpha-tested ones after the opaques
        std::sort(s->Opaque.begin(), s->Opaque.end(), [](const OpaqueItem& a, const OpaqueItem& b) {
            if (a.SortKey != b.SortKey)
                return a.SortKey < b.SortKey;
            return a.Distance2 < b.Distance2;
        });
        const glm::vec3 tint = s->Tint;
        const bool receive = s->ReceiveShadows, lightmapped = s->Lightmapped;
        // Liste 1 item 8: in the first frame after the scene targets changed (a new allocation or a set taken back from the pool), a memory
        // barrier before every opaque draw (framebuffer + texture fetch: each draw waits for the previous draws' writes). On AMD Polaris
        // (radeonsi, Mesa 25.3 and 26.1) the depth test of some opaque draws failed in screen tiles / bands in the first frame after the
        // targets changed: switching the anti-aliasing back and forth, cubes, stairs and the pistol were missing for a frame
        // (aa_switch_no_missing_frames: 23105 / 19175 / 19181 pixels changed between frames without it, 9-10 with it); r.RebuildSync's wait
        // after the scene did not cover it. With all barrier bits / 3 frames / framebuffer only: the same 10 pixels. Measured without it at
        // the end of BeginScene, before the first opaque draw or after the last one: the frames stayed broken. Ordinary frames do not pay
        // anything; Maximize On Play's frames stay as without it (maximize_play_no_freeze)
        const bool drawSync = PostProcessStack::WantsOpaqueDrawSync() && glMemoryBarrier != nullptr;   // GL 4.2 / ES 3.1
        s_QueuedMaterial = nullptr;
        for (auto& item : s->Opaque)
        {
            if (drawSync)
                glMemoryBarrier(GL_FRAMEBUFFER_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
            s_QueuedVertexColors = item.VertexColors;
            s->Tint = item.Tint;
            s->ReceiveShadows = item.ReceiveShadows;
            s->Lightmapped = item.Lightmapped;
            s_QueuedMoving = item.Moving;
            s->Wind = item.Wind;
            s->WindParams = item.WindParams;
            DrawMeshInternal(item.MeshRef, item.Transform, item.MaterialRef, item.DoubleSided, true);
        }
        s->Wind = glm::vec4(0.0f);
        s->WindParams = glm::vec2(0.0f);
        s->Tint = tint;
        s->ReceiveShadows = receive;
        s->Lightmapped = lightmapped;
        s_QueuedVertexColors = 0;
        s_QueuedMoving = false;
        s->Opaque.clear();
    }

    void Renderer3D::EndScene()
    {
        FlushOpaque();
        if (!s->Transparent.empty())
        {
            std::sort(s->Transparent.begin(), s->Transparent.end(),
                [](const TransparentItem& a, const TransparentItem& b) { return a.Distance > b.Distance; });
            const glm::vec3 tint = s->Tint;
            const bool lightmapped = s->Lightmapped;
            for (auto& item : s->Transparent)
            {
                s_QueuedVertexColors = item.VertexColors;
                s->Tint = item.Tint;
                s->Lightmapped = item.Lightmapped;
                s_QueuedMoving = item.Moving;
                s_QueuedMaterial = nullptr;   // (the reactive mask of the previous one used the same texture units)
                DrawMeshInternal(item.MeshRef, item.Transform, item.MaterialRef, item.DoubleSided, true);
            }
            s->Tint = tint;
            s->Lightmapped = lightmapped;
            s_QueuedVertexColors = 0;
            s_QueuedMoving = false;
            s->Transparent.clear();
        }
        s->FrameActive = false;
        s_MotionCur = nullptr;
        // The view's opaque draw record (GBAA / SRAA, the exact depth of the grid and of TAAU) closes here: so later draws (preview
        // / panel draws made in the same frame before another view's BeginFrame) do not mix into this view's record
        s_GeometryCur = nullptr;
    }

    // ------------------------------------------------------------------ Gizmos

    static void DrawUnlit(const std::shared_ptr<Shader>& shader, const std::shared_ptr<Mesh>& mesh, const glm::mat4& viewProj,
                          const glm::mat4& transform, const glm::vec3& color, bool linearOutput)
    {
        if (!shader || !shader->IsValid() || !mesh)
            return;
        shader->Bind();
        shader->SetMat4("u_ViewProjection", viewProj);
        const SceneDepth::Matrix depth(viewProj);
        shader->SetMat4("u_Transform", transform);
        shader->SetFloat3("u_Color", color);
        shader->SetInt("u_UseTexture", 0);
        shader->SetInt("u_LinearOutput", linearOutput ? 1 : 0);
        RenderCommand::DrawIndexed(mesh->GetVertexArray(), mesh->GetIndexCount());
        Renderer::GetStats().DrawCalls++;
    }

    void Renderer3D::DrawLightGizmo(const glm::vec3& position, const glm::vec3& color, float size)
    {
        glm::mat4 transform = glm::scale(glm::translate(glm::mat4(1.0f), position), glm::vec3(size));
        DrawUnlit(s_UnlitShader, s_SphereMesh, s->GizmoViewProjection, transform, color, s->Env.HDROutput);
    }

    namespace
    {
        // Icon drawing: the view-projection and the output (linear HDR scene / sRGB final image)
        // depend on the caller
        void DrawIconQuad(const std::string& iconPath, const glm::vec3& position, const glm::vec3& cameraRight, const glm::vec3& cameraUp,
                          float worldSize, const glm::vec3& color, float alpha, const glm::mat4& viewProjection, bool linearOutput,
                          const std::shared_ptr<Mesh>& plane);
    }

    void Renderer3D::DrawGizmoIcon(const std::string& iconPath, const glm::vec3& position, const glm::vec3& cameraRight, const glm::vec3& cameraUp,
                                   float worldSize, const glm::vec3& color, float alpha)
    {
        DrawIconQuad(iconPath, position, cameraRight, cameraUp, worldSize, color, alpha, s->GizmoViewProjection, s->Env.HDROutput, s_PlaneMesh);
    }

    void Renderer3D::DrawGizmoIconOverlay(const std::string& iconPath, const glm::vec3& position, const glm::vec3& cameraRight, const glm::vec3& cameraUp,
                                          float worldSize, const glm::vec3& color, float alpha, const glm::mat4& viewProjection)
    {
        // The second attachment of the final image (the object ID, mouse picking) does not change
        glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        DrawIconQuad(iconPath, position, cameraRight, cameraUp, worldSize, color, alpha, viewProjection, false, s_PlaneMesh);
        glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }

    namespace
    {
    void DrawIconQuad(const std::string& iconPath, const glm::vec3& position, const glm::vec3& cameraRight, const glm::vec3& cameraUp,
                      float worldSize, const glm::vec3& color, float alpha, const glm::mat4& viewProjection, bool linearOutput,
                      const std::shared_ptr<Mesh>& plane)
    {
        if (!s_IconShader)
            s_IconShader = Shader::Create("Engine/src/Shaders/Editor/GizmoIcon.cqsh");
        if (!s_IconShader || !s_IconShader->IsValid() || !plane)
            return;
        auto& tex = s_Icons[iconPath];
        if (!tex)
            tex = Texture2D::Create(iconPath);
        if (!tex)
            return;
        // The plane mesh in XZ (-1..1, u = x, v = z): x -> camera right, z -> camera up, y -> toward
        // the camera
        const glm::vec3 toCamera = glm::normalize(glm::cross(cameraRight, cameraUp));
        const float h = worldSize * 0.5f;
        glm::mat4 transform(1.0f);
        transform[0] = glm::vec4(cameraRight * h, 0.0f);
        transform[1] = glm::vec4(toCamera, 0.0f);
        transform[2] = glm::vec4(-cameraUp * h, 0.0f);
        transform[3] = glm::vec4(position, 1.0f);
        const GLboolean depth = glIsEnabled(GL_DEPTH_TEST);
        const GLboolean blend = glIsEnabled(GL_BLEND);
        const GLboolean cull = glIsEnabled(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        s_IconShader->Bind();
        s_IconShader->SetMat4("u_ViewProjection", viewProjection);
        const SceneDepth::Matrix scope(viewProjection);
        s_IconShader->SetMat4("u_Transform", transform);
        s_IconShader->SetFloat3("u_Color", color);
        s_IconShader->SetFloat("u_Alpha", alpha);
        s_IconShader->SetInt("u_LinearOutput", linearOutput ? 1 : 0);
        tex->Bind(0);
        s_IconShader->SetInt("u_Icon", 0);
        RenderCommand::DrawIndexed(plane->GetVertexArray(), plane->GetIndexCount());
        Renderer::GetStats().DrawCalls++;
        if (depth) glEnable(GL_DEPTH_TEST);
        if (!blend) glDisable(GL_BLEND);
        if (cull) glEnable(GL_CULL_FACE);
    }
    }

    void Renderer3D::DrawSpotLightGizmo(const glm::vec3& position, const glm::vec3& direction, const glm::vec3& color, float size)
    {
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) * OrientationFromDirection(direction);
        transform = glm::scale(transform, glm::vec3(size));
        DrawUnlit(s_UnlitShader, s_ConeMesh, s->GizmoViewProjection, transform, color, s->Env.HDROutput);
    }

    void Renderer3D::DrawDirectionalLightGizmo(const glm::vec3& position, const glm::vec3& direction, const glm::vec3& color, float size)
    {
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) * OrientationFromDirection(direction);
        transform = glm::scale(transform, glm::vec3(size));
        DrawUnlit(s_UnlitShader, s_ArrowMesh, s->GizmoViewProjection, transform, color, s->Env.HDROutput);
    }

    // ------------------------------------------------------------------ Hot reload

    void Renderer3D::ReloadShaders()
    {
        for (auto* sh : { &s_PBRShader, &s_PBROpaqueShader, &s_PBRPlainShader, &s_PBRPlainMapsShader, &s_PBRPlainLightsShader, &s_PBRSkinnedShader, &s_PBRSkinnedPlainShader, &s_PBRDisplayShaders[0], &s_PBRDisplayShaders[1], &s_PBRDisplayShaders[2], &s_PBRDisplayShaders[3], &s_PBRDisplayShaders[4], &s_PBRDisplayShaders[5], &s_UnlitShader, &s_SkyboxShader, &s_TerrainShader })
            if (*sh)
                (*sh)->Reload();
        s->ShaderFrame.clear();
        s->FrameDirty = true;
    }

    void Renderer3D::CheckShaderHotReload()
    {
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration<float>(now - s->LastHotReloadCheck).count() < 1.0f)
            return;
        s->LastHotReloadCheck = now;
        bool reloaded = false;
        for (auto* sh : { &s_PBRShader, &s_PBROpaqueShader, &s_PBRPlainShader, &s_PBRPlainMapsShader, &s_PBRPlainLightsShader, &s_PBRSkinnedShader, &s_PBRSkinnedPlainShader, &s_PBRDisplayShaders[0], &s_PBRDisplayShaders[1], &s_PBRDisplayShaders[2], &s_PBRDisplayShaders[3], &s_PBRDisplayShaders[4], &s_PBRDisplayShaders[5], &s_UnlitShader, &s_SkyboxShader, &s_TerrainShader })
        {
            if (*sh && (*sh)->IsSourceModified())
            {
                (*sh)->Reload();
                reloaded = true;
            }
        }
        if (reloaded)
        {
            s->ShaderFrame.clear();
            s->FrameDirty = true;
        }
    }
}
