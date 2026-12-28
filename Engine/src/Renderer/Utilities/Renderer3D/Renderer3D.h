#pragma once

#include "Core/Base/Base.h"
#include "Mesh.h"
#include "Material.h"
#include "Renderer/RHI/Shader.h"
#include "Renderer/RHI/Cubemap.h"
#include "Renderer/RenderSettings.h"
#include "Renderer/Probe/AdaptiveProbeVolume.h"
#include "Renderer/IBL/EnvironmentMap.h"
#include "Scene/EditorCamera.h"
#include "Scene/Components.h"
#include "Renderer/Shadow/ShadowPass.h"

#include <glm/glm.hpp>

#include <array>
#include <memory>
#include <vector>

namespace Conqueror
{
    class Scene;
    struct LightsUBO;

    // Camera info for a frame (the editor camera or the game camera)
    struct RenderCamera
    {
        glm::mat4 View = glm::mat4(1.0f);
        glm::mat4 Projection = glm::mat4(1.0f);
        glm::vec3 Position = glm::vec3(0.0f);
        float NearClip = 0.1f;
        float FarClip = 1000.0f;
        uint32_t ViewportWidth = 1;
        uint32_t ViewportHeight = 1;
        bool Orthographic = false;

        static RenderCamera FromEditorCamera(const EditorCamera& camera, uint32_t width, uint32_t height);
        static RenderCamera FromSceneCamera(const SceneCamera& camera, const glm::mat4& worldTransform, uint32_t width, uint32_t height);
    };

    // The environment data passed from the scene to the renderer
    struct SceneEnvironment
    {
        int AmbientSource = 0;                  // 0 skybox, 1 colour, 2 gradient
        glm::vec3 AmbientColor = glm::vec3(0.3f);
        glm::vec3 SkyColor = glm::vec3(0.5f, 0.6f, 0.7f);
        glm::vec3 EquatorColor = glm::vec3(0.3f);
        glm::vec3 GroundColor = glm::vec3(0.2f, 0.15f, 0.1f);
        float AmbientIntensity = 1.0f;

        std::shared_ptr<Cubemap> Skybox;
        bool UseProceduralSky = true;           // a procedural sky if there is no skybox
        bool DrawSky = true;                    // false: the sky is not drawn (the lighting is kept)
        float SkyboxExposure = 1.0f;
        float SkyboxRotation = 0.0f;            // degrees
        glm::vec3 SkyboxTint = glm::vec3(1.0f);
        // A camera-specific background sky (the Skybox component): only in the drawing, not in IBL
        std::shared_ptr<Cubemap> BackgroundSkybox;
        uint32_t BackgroundTexture = 0;         // A 2D sRGB image (the AR camera feed): drawn to the whole screen instead of the sky
        float BackgroundExposure = 1.0f;
        glm::vec3 BackgroundTint = glm::vec3(1.0f);

        RenderSettings Settings;
        std::shared_ptr<Texture2D> Lightmap;
        std::shared_ptr<AdaptiveProbeVolume> APV;
        bool HDROutput = true;                  // false: tone mapping inside the shader (the old path)
        float Time = 0.0f;
    };

    // Terrain drawing (splat + 4 layers)
    struct TerrainDrawParams
    {
        std::shared_ptr<Texture2D> Splat;
        std::array<std::shared_ptr<Texture2D>, 4> Layers;
        std::array<glm::vec4, 4> Tint{};    // rgb colour, a = is there a texture
        std::array<glm::vec4, 4> Params{};  // x tiling, y roughness, z metallic
        glm::vec2 Size{ 100.0f };
        int LayerCount = 1;
        bool ReceiveShadows = true;
    };

    class CQ_API Renderer3D
    {
    public:
        static void Init();
        static void Shutdown();

        // ---- The new frame API
        static void BeginFrame(const RenderCamera& camera, const SceneEnvironment& environment);
        // The current frame's draw time (material animations; stops in the editor while Realtime is
        // off)
        static float GetFrameTime();
        static void RenderShadows(Scene* scene);
        // The band where the sun shadow fades with distance (the view depth): x the shadow distance (the boundary of the last
        // cascade), y the band width; (0, 0) if there are no shadows. TAA uses it so it does not keep the old state of a fading
        // shadow while the camera moves away and closer
        static glm::vec2 GetShadowFade();
        // The AR camera picture drawn behind this view (SceneEnvironment::BackgroundTexture); 0: none
        static uint32_t GetBackgroundImage();
        // The blending of a transparent surface / line in the scene. Over the AR camera picture the scene's alpha keeps the part of the
        // picture that is still seen (1: nothing in front of it), for PostProcessStack::KeepBackgroundImage
        // and TAAPicture.cqsh. Something additive leaves all of it: its shader writes an alpha of 0.01, enough to tell that it is there
        static void SetSceneBlend(bool additive = false);
        static void DrawEnvironment();          // skybox / procedural sky
        static void EndScene();                 // draws the transparent queue, closes the frame
        // The opaque queue: the opaque meshes gathered in the frame are drawn from near to far from the camera (the early
        // depth test skips the expensive lighting of surfaces behind). The scene calls it before the terrain / MultiMesh;
        // EndScene and the decals flush it too.
        static void FlushOpaque();
        // r.OpaqueSort: 1 (the default) opaques first, then alpha-tested ones (leaves, wire mesh: discard turns off the
        // early depth test), each group near to far (the Unity Geometry / AlphaTest queues); 0 at once in the order they
        // come
        static void SetOpaqueSorting(int mode);
        static int GetOpaqueSorting();

        // ---- The old API (for the gizmo pass and old code)
        static void BeginScene(EditorCamera& camera);
        static void BeginScene(const SceneCamera& camera, const glm::mat4& transform);

        // Lights
        static void SetDirectionalLight(const DirectionalLightComponent& light);
        static void ClearDirectionalLight();
        static void AddPointLight(const glm::vec3& position, const PointLightComponent& light);
        // The Light Profile samples of the last added light (8 samples, 2 vec4)
        static void SetLastPointLightProfile(const glm::vec4& p0, const glm::vec4& p1);
        // 354: the ID (entity) of the last added point / spot light: a short light change (a muzzle flash) is told apart from a
        // steady light
        static void SetLastPointLightId(uint64_t id);
        static void SetLastSpotLightId(uint64_t id);
        static void SetLastSpotLightProfile(const glm::vec4& p0, const glm::vec4& p1);
        static void AddSpotLight(const glm::vec3& position, const SpotLightComponent& light);
        static void AddSpotLight(const glm::vec3& position, const glm::vec3& direction, const SpotLightComponent& light);
        // A rectangle / disc area light (emits toward +Z = right x up); radiance = colour *
        // intensity
        static void AddAreaLight(const glm::vec3& center, const glm::vec3& halfRight, const glm::vec3& halfUp, const glm::vec3& radiance,
                                 float range, bool twoSided, bool disc);
        static void ClearLights();
        // This frame's lights for the ray tracers (Path Tracer): the sun (false if none), the point / spot / area light
        // arrays
        static bool GetSunLight(DirectionalLightComponent& out);
        static const LightsUBO& GetLightData(int& pointCount, int& spotCount, int& areaCount);

        // Shadows (the old access)
        static ShadowPass& GetShadowPass() { return s_ShadowPass; }

        // Reflection probes (box projected)
        static void AddReflectionProbe(const glm::vec3& position, const glm::vec3& boxMin,
                                       const glm::vec3& boxMax, std::shared_ptr<Cubemap> cubemap,
                                       float intensity = 1.0f, float blendDistance = 1.0f);
        static void AddReflectionProbe(const glm::vec3& position, uint32_t cubemapID, uint32_t mipCount,
                                       const glm::vec3& boxMin, const glm::vec3& boxMax,
                                       float intensity = 1.0f, float blendDistance = 1.0f);
        static void ClearReflectionProbes();

        // Backward compatibility (now set through the scene environment)
        static void SetLightmap(std::shared_ptr<Texture2D> lightmap);
        static void SetAdaptiveProbeVolume(std::shared_ptr<AdaptiveProbeVolume> apv);
        static std::shared_ptr<Texture2D> GetGlobalLightmap();
        static std::shared_ptr<AdaptiveProbeVolume> GetGlobalAPV();

        // Editor view modes
        enum class DebugView : int { Shaded = 0, Unlit, Normals, LightingOnly, MetallicRoughness, AmbientOcclusion, Metallic, Roughness };
        static void SetDebugView(DebugView view);
        static DebugView GetDebugView();
        static void SetWireframe(bool wireframe);   // wireframe only
        static bool GetWireframe();

        // Whether the next draws receive shadows (MeshRenderer.ReceiveShadows)
        static void SetReceiveShadows(bool receive);
        // Are the next draws static (baked into the lightmap): if not they take the ambient light from the light probes or the sky
        // (Unity)
        static void SetDrawLightmapped(bool lightmapped);
        // The base colour multiplier of the next draws (Model.Tint; returned to 1 after drawing)
        static void SetTint(const glm::vec3& tint);
        // Tree wind (Tree Creator + Wind Zone, Include/TreeWind.glsl): the vertices of the next draws sway with the weights
        // in the second UV channel; the motion vectors and the shadows are drawn with the same sway. wind: xyz direction *
        // strength, w turbulence; params: x leaf flutter, y tree height (m). Zero = off (turned off after drawing)
        static void SetDrawWind(const glm::vec4& wind, const glm::vec2& params);
        // The wind clock's value in this and the previous frame (game time; the motion vector from
        // the two times)
        static float GetWindTime();
        static float GetWindPrevTime();
        // Mesh Paint: instance-specific vertex colour buffers in the next draws (by the mesh order inside the model);
        // nullptr = none
        static void SetVertexColorBuffers(const std::vector<uint32_t>* buffers);

        // Drawing
        static void DrawMesh(const std::shared_ptr<Mesh>& mesh, const glm::mat4& transform, std::shared_ptr<Material> material, bool doubleSided = false);
        // MultiMesh (GPU instancing): the instance buffer holds a mat4 (local) + vec4 colour (80 bytes) per row, a
        // single draw call. A Shader Graph material does not know the instance attributes: drawn per instance with
        // fallbackTransforms. firstInstance: the first instance in the buffer (visible instance clusters are drawn
        // range by range)
        static void DrawMeshInstanced(const std::shared_ptr<Mesh>& mesh, const glm::mat4& transform, uint32_t instanceBuffer,
                                      uint32_t instanceCount, const std::shared_ptr<Material>& material,
                                      const std::vector<glm::mat4>* fallbackTransforms = nullptr, bool doubleSided = false,
                                      uint32_t firstInstance = 0);
        // Binds / unbinds the instance buffer to attributes 8..12 of the mesh's VAO (the shadow pass uses it too);
        // firstInstance is applied with the attribute offset (does not need base instance: works in the translation
        // layers too)
        static void BindInstanceAttributes(const Mesh& mesh, uint32_t instanceBuffer, uint32_t firstInstance = 0);
        static void BindInstanceAttributes(const VertexArray& geometry, uint32_t instanceBuffer, uint32_t firstInstance = 0);
        static void UnbindInstanceAttributes(const VertexArray& geometry);
        static void UnbindInstanceAttributes(const Mesh& mesh);

        // Decals (Decal Projector): called after the opaque drawing; rebuilds the surface from the
        // depth and projects the texture in the -Z direction onto the surfaces inside the unit box
        // (-1..1)
        struct DecalDraw
        {
            glm::mat4 Transform{ 1.0f };
            std::shared_ptr<Texture2D> Texture;
            glm::vec4 Color{ 1.0f };
            glm::vec2 Tiling{ 1.0f }, Offset{ 0.0f };
            float AngleFadeCos = 0.17f;       // the angle limit between the surface normal and the projection axis
            float Emission = 0.0f;
        };
        static void DrawDecals(const std::vector<DecalDraw>& decals);
        static void DrawCube(const glm::mat4& transform, std::shared_ptr<Material> material);
        static void DrawSphere(const glm::mat4& transform, std::shared_ptr<Material> material);
        static void DrawPlane(const glm::mat4& transform, std::shared_ptr<Material> material);
        static void DrawCylinder(const glm::mat4& transform, std::shared_ptr<Material> material);
        static void DrawModel(const glm::mat4& transform, std::shared_ptr<struct Model> model);
        // morphTextures: a blend shape delta texture per mesh (BlendShapes; 0 / nullptr: none)
        static void DrawSkinnedModel(const glm::mat4& transform, std::shared_ptr<struct Model> model,
            const std::vector<glm::mat4>& boneMatrices, const std::vector<uint32_t>* morphTextures = nullptr);
        // The animated vertex stage (Skinning.glsl): the bone palette (<= 128 a uniform array, more a texture) and the blend
        // shape delta texture
        static void SetBonePalette(const std::shared_ptr<Shader>& shader, const glm::mat4* bones, uint32_t count);
        // OWN-3: the previous frame's bones of every model for skinned motion vectors (texture u_PrevBonePalette). Fills up the last row of the list
        static void UploadPrevBones(const std::shared_ptr<Shader>& shader, std::vector<glm::mat4>& bones);
        static void SetMorphDeltas(const std::shared_ptr<Shader>& shader, uint32_t texture);
        static void DrawTerrain(const std::shared_ptr<Mesh>& mesh, const glm::mat4& transform, const TerrainDrawParams& params);

        // Editor gizmos (unlit)
        static void DrawLightGizmo(const glm::vec3& position, const glm::vec3& color, float size = 0.2f);
        // An editor icon (bulb, sun, camera...): facing the camera, at a constant screen size, on top of everything (as
        // in Unity)
        static void DrawGizmoIcon(const std::string& iconPath, const glm::vec3& position, const glm::vec3& cameraRight, const glm::vec3& cameraUp,
                                  float worldSize, const glm::vec3& color, float alpha = 1.0f);
        // An icon over the processed final image (after TAA / tone mapping, sRGB output): called outside the scene pass
        static void DrawGizmoIconOverlay(const std::string& iconPath, const glm::vec3& position, const glm::vec3& cameraRight, const glm::vec3& cameraUp,
                                         float worldSize, const glm::vec3& color, float alpha, const glm::mat4& viewProjection);
        static void DrawSpotLightGizmo(const glm::vec3& position, const glm::vec3& direction, const glm::vec3& color, float size = 0.2f);
        static void DrawDirectionalLightGizmo(const glm::vec3& position, const glm::vec3& direction, const glm::vec3& color, float size = 0.3f);

        // The old skybox call (uses the BeginFrame environment; the parameters override it)
        static void DrawSkybox(std::shared_ptr<Cubemap> skybox, float exposure = 1.0f, float rotation = 0.0f, const glm::vec3& tint = glm::vec3(1.0f));

        // Mesh access (shadow / bake passes)
        static std::shared_ptr<Mesh> GetCubeMesh() { return s_CubeMesh; }
        static std::shared_ptr<Mesh> GetSphereMesh() { return s_SphereMesh; }
        static std::shared_ptr<Mesh> GetPlaneMesh() { return s_PlaneMesh; }
        static std::shared_ptr<Mesh> GetCylinderMesh() { return s_CylinderMesh; }

        // Virtual geometry (Nanite-like): pick and draw the clusters by the screen-space error; the number of
        // triangles drawn
        static uint32_t DrawClusterMesh(const class ClusterMesh& clusters, const glm::mat4& transform, const std::shared_ptr<Material>& material,
                                        float thresholdPixels, bool debugColors = false, uint32_t* outClusterCount = nullptr);
        // A GPU-driven virtual geometry batch (ClusterRenderer): all instances with the same cluster mesh + material in a single indirect multi-draw.
        // The commands (DrawElementsIndirectCommand, baseInstance = instance) and the counter were written on the GPU; the instance attributes are in instanceBuffer
        // (world matrix + colour). Not in the shadow pass (ClusterRenderer binds the depth shader)
        static void DrawClusterBatch(const class ClusterMesh& clusters, const std::shared_ptr<Material>& material, uint32_t instanceBuffer,
                                     uint32_t commandBuffer, uint32_t countBuffer, uint32_t countOffset, uint32_t maxDraws,
                                     bool lightmapped, bool receiveShadows);
        // Binds / removes the instance attributes (8..12) on a VAO (draws with baseInstance: the first
        // instance 0)
        static void BindInstanceAttributesVAO(uint32_t vertexArray, uint32_t instanceBuffer);
        static void UnbindInstanceAttributesVAO(uint32_t vertexArray);
        // 6 frustum planes from the view-projection matrix (point·xyz + w >= 0 inside)
        static void ExtractFrustum(const glm::mat4& viewProjection, glm::vec4 planes[6]);
        // Frustum culling (Unreal / Unity visibility culling): meshes outside the camera frustum are not drawn, and the shadow
        // cascades cull with their own light volumes. r.FrustumCulling 0: everything is drawn (debugging / measuring)
        // Temporal AA motion mask: the screen rectangles of the objects that moved in the last frame in this view (PostProcessStack)
        // (uv: minx, miny, maxx, maxy), together with the previous frame's rectangles
        static void GetMovingRects(const void* view, std::vector<glm::vec4>& out);
        // The world boxes of the moving opaque objects / animated models (this + the previous frame; pairs: min, max; enlarged by
        // the shadow softness margin) and the direction toward the sun. TAA casts a ray from the pixel's world point to the sun: if
        // it hits one of the boxes, the point is in a moving object's shadow volume. False if there is no sun
        // The w of the pair (min.w, max.w): how far the shadow slid on a level surface since the previous frame (world x, z);
        // kUnknownShadowShift for an object that turned, changed its size, sways, is animated or was deleted
        static constexpr float kUnknownShadowShift = 1e6f;
        static bool GetMovingShadowBoxes(const void* view, std::vector<glm::vec4>& minMax, glm::vec3& towardSun);
        // The boxes of shadow casters that slide too slowly on the screen to count as moving (less than a quarter pixel a frame), and of those that stopped a moment ago
        static void GetSlowShadowBoxes(const void* view, std::vector<glm::vec4>& minMax);
        // Liste 4 item 4: the world boxes (min, max pairs) of the opaque objects that moved this or the previous frame, with or without a
        // sun: the ambient occlusion around them changes (the SSAO blur widens there)
        static bool GetMovingOccluderBoxes(const void* view, std::vector<glm::vec4>& minMax);
        // Temporal AA object motion vectors: draws the opaque meshes / animated models moving in this view this frame into
        // the bound framebuffer (colour: RGBA16F velocity, depth: the scene depth; no depth writes). False if there is
        // nothing to draw
        static bool RenderVelocity(const void* view, const glm::mat4& jitteredViewProj, const glm::mat4& viewProj, const glm::mat4& prevViewProj);
        // 291: in this view's last drawing, is there an opaque object drawn in the previous frame and not drawn in this one
        // (deleted / hidden)
        static bool HasVanishedObjects(const void* view);
        // 368: is there an opaque object appearing this frame (not drawn in the previous frame: brought back with Ctrl+Z,
        // made visible again)
        static bool HasAppearedObjects(const void* view);
        static bool HasVelocityDraws(const void* view);
        // The screen rectangles (uv: minx, miny, maxx, maxy) the last RenderVelocity of this view could draw in. False: not known, a mesh had
        // vertex motion its box does not hold (a swaying tree, blend shapes)
        static bool GetVelocityRects(const void* view, std::vector<glm::vec4>& out);
        // Did an opaque object of this view's last drawing carry the motion flag (the normal attachment's w) in pixels the velocity buffer may miss
        static bool HasFlagWithoutVelocity(const void* view);
        // In a multisampled scene the moving transparent meshes are drawn late into the TAA reactive mask (the bound framebuffer:
        // mask + the resolved scene depth). False if there is nothing to draw
        static bool HasLateReactive(const void* view);
        static bool RenderLateReactive(const void* view, const glm::mat4& jitteredViewProj);
        // GBAA / SRAA: redraws this view's opaque (Opaque mode) mesh draws of this frame into the bound framebuffer.
        // GBAAEdges: RG16F edge distance (LEQUAL against the scene depth, no depth writes); SRAANormalDepth: multisampled
        // normal + depth (depth is written). False if there is nothing to draw
        enum class GeometryPass { GBAAEdges, SRAANormalDepth };
        static bool RenderGeometry(const void* view, GeometryPass pass, const glm::mat4& viewProj, const glm::vec2& viewportSize);
        // 355: the exact depth of the editor grid. Redraws this view's depth-writing opaque draws of this frame (meshes, trees with
        // wind, alpha-tested ones with object UVs clipped by the texture, opaque MultiMesh instances, skinned models, terrains) into
        // the depth of the bound framebuffer with the given view-projection; no colour is written, the depth test / write and the
        // target are the caller's. False if there are no records or in the wireframe view (the scene depth is lines only)
        static bool RenderGeometryDepth(const void* view, const glm::mat4& viewProj);
        // 314: the signature of this view's recorded depth draws (mesh, transform, face culling, alpha clip, instance buffer, bone
        // palette). With the same signature and the same view-projection RenderGeometryDepth gives the same depth. 0: cannot be cached
        // (no records, a tree with wind or a morph target: changes every frame)
        static uint64_t GetGeometryDepthSignature(const void* view);
        // Did the total power of the point / spot lights in this view change since the previous call (a muzzle flash light
        // flickers): only in such frames TAA trusts the history less in pixels whose brightness changes
        static bool ConsumeLightingChange(const void* view);
        // Did the light that lies on the whole scene (sun, sky light, ambient colours, fog) change noticeably since the last time this answered yes for the view? (Once per frame and view.)
        static bool ConsumeSceneLightChange(const void* view);
        // 354: this frame's short light changes: the difference of an identified point / spot light's colour x intensity from its steady
        // value. A newly visible light's steady value is 0 (if the view history is valid); the steady value of a light unchanged for 6
        // frames approaches it in 30 frames (a constantly lit light enters the temporal history without a step). The colour field
        // carries the difference (negative for a fading light). Called once per frame per view; historyValid false: every light counts
        // as steady
        static constexpr int kMaxTransientLights = 8;
        struct TransientLight
        {
            glm::vec4 PositionRange{ 0.0f }, Color{ 0.0f }, Attenuation{ 0.0f }, Direction{ 0.0f }, Profile0{ 1.0f }, Profile1{ 1.0f };
        };
        struct TransientLights
        {
            int PointCount = 0, SpotCount = 0;
            TransientLight Points[kMaxTransientLights], Spots[kMaxTransientLights];
        };
        static bool GetTransientLights(const void* view, bool historyValid, TransientLights& out);
        // Does the object of the next draws cast shadows (Mesh Renderer / Model Cast Shadows): one that does not has no
        // shadow box
        static void SetDrawCastsShadows(bool castsShadows);
        // Are the next draws a View Model (first person arms / weapon): rasterised with the position pulled toward the camera
        // by this ratio (1 = off)
        // For non-mesh draws (particles etc.): this world box is moving this frame (so TAA leaves no trail)
        static void MarkMovingBounds(const glm::vec3& center, const glm::vec3& extents);
        // TAA motion vectors: a quad (sprite) drawn in world space. quadCur / quadPrev move Renderer3D's plane mesh (XZ, -1..1; uv
        // grows with x, z) to the quad's place in this and the previous frame. replaced: a newly appearing surface / one whose
        // image changed: TAA drops those pixels' old history and starts accumulating from scratch (the old surface's colour does
        // not mix in and fade). cutout: where the texture alpha is below alphaClip nothing is written (uv = the plane uv x uvScale
        // + uvOffset)
        static void SubmitQuadVelocity(const glm::mat4& quadCur, const glm::mat4& quadPrev, bool replaced, const std::shared_ptr<Texture2D>& cutout,
                                       const glm::vec2& uvScale, const glm::vec2& uvOffset, float alphaClip);
        // TAA motion tracking: the stable object ID of the next draws (the entity's UUID). 0 = no ID (mesh + draw order)
        static void SetDrawIdentity(uint64_t identity);
        static void SetFrustumCulling(bool enabled);
        static bool GetFrustumCulling();
        // Is a world-space axis-aligned box (centre, half size) inside the planes or does it cut them
        static bool BoxInFrustum(const glm::vec4 planes[6], const glm::vec3& center, const glm::vec3& extents);
        // The world box enclosing a local box after the transform (exact with shear and non-uniform
        // scale too)
        static void TransformBox(const glm::mat4& transform, const glm::vec3& center, const glm::vec3& extents,
                                 glm::vec3& outCenter, glm::vec3& outExtents);
        // The local box enclosing a skinned model's pose in this bone palette (from the per-bone bind boxes,
        // conservative). Bone i < boneCount: bones[i]; boneCount <= i < palette: the identity matrix; false if a bone
        // outside the palette is used
        static bool SkinnedModelBounds(const struct Model& model, const glm::mat4* bones, uint32_t boneCount, uint32_t palette,
                                       glm::vec3& outCenter, glm::vec3& outExtents);

        // Automatic LOD: the level of the mesh to draw with this transform (the camera distance / screen size,
        // the quality LOD Bias)
        static int SelectMeshLOD(const Mesh& mesh, const glm::mat4& transform);
        // r.ForceLOD: >= 0 this level on all meshes with LODs (debugging)
        static void SetForcedLOD(int level);
        static int GetForcedLOD();

        static std::shared_ptr<Shader> GetPBRShader() { return s_PBRShader; }
        static const SceneEnvironment& GetEnvironment();
        static const RenderCamera& GetCamera();
        static std::shared_ptr<EnvironmentMap> GetActiveEnvironmentMap();

        // Planar Reflection: the mirrored scene texture and the plane (n, d); params x on, y the distance limit to the plane (m), z distortion, w
        // the maximum roughness. Turned off while drawing the texture (so it does not reflect itself)
        static void SetPlanarReflection(uint32_t texture, const glm::vec4& plane, const glm::vec4& params);
        // The Ray Traced GI probe volume (RayTracedGI): the frame constants GIVolume0..2 and the atlas textures (units 23-25);
        // Volume0.w = 0 off
        struct DynamicGIBinding
        {
            glm::vec4 Volume0{ 0.0f }, Volume1{ 0.0f }, Volume2{ 0.0f };
            uint32_t Irradiance = 0, Distance = 0, ProbeData = 0;
        };
        static void SetDynamicGI(const DynamicGIBinding& binding);
        // The frame textures / UBO are rebound on the next draw (after compute passes change the texture units)
        static void InvalidateFrameBindings();
        // Custom draws (water, ...): the frame data (camera, sun, environment, fog) and the IBL / shadow / probe textures are
        // bound to this shader
        static void PrepareCustomShader(const std::shared_ptr<Shader>& shader);

        // Editor: recompile if the shader files changed
        static void ReloadShaders();
        static void CheckShaderHotReload();

    private:
        static void UploadFrameData();
        static void BindFrameResources(const std::shared_ptr<Shader>& shader);
        static void UpdateEnvironmentMap();
        static void DrawMeshInternal(const std::shared_ptr<Mesh>& mesh, const glm::mat4& transform,
                                     const std::shared_ptr<Material>& material, bool doubleSided,
                                     bool fromQueue);
        static void ApplyCulling(const std::shared_ptr<Material>& material, bool doubleSided);

        static ShadowPass s_ShadowPass;
        static std::shared_ptr<Mesh> s_CubeMesh;
        static std::shared_ptr<Mesh> s_PlaneMesh;
        static std::shared_ptr<Mesh> s_CylinderMesh;
        static std::shared_ptr<Mesh> s_SphereMesh;
        static std::shared_ptr<Mesh> s_ConeMesh;
        static std::shared_ptr<Mesh> s_ArrowMesh;
        // center / extents: the world box of what is drawn with it, if known (a light that does not reach it is no reason for the whole program)
        static const std::shared_ptr<Shader>& SurfaceShader(const Material& material, const glm::vec3* center = nullptr, const glm::vec3* extents = nullptr);
        static std::shared_ptr<Shader> s_PBRShader, s_PBROpaqueShader;   // the whole program; the same for opaque materials
        static bool PlainSurface(const Material& material);
        // Whether a point, spot or area light of the frame can reach the box (without one: whether there is any)
        static bool LightsReach(const glm::vec3* center, const glm::vec3* extents);
        static std::shared_ptr<Shader> s_PBRPlainShader, s_PBRPlainMapsShader, s_PBRPlainLightsShader, s_PBRSkinnedPlainShader;   // the short programs (PBRPlain.cqsh)
        static std::shared_ptr<Shader> s_PBRDisplayShaders[6];   // Post.HDR off: PBRDisplay.cqsh, PBRDisplayMaps, PBRDisplayLights, PBRDisplaySimple, PBRDisplaySimpleAlpha, PBRDisplayUnlit
        static std::shared_ptr<Shader> s_PBRSkinnedShader;
        static std::shared_ptr<Shader> s_UnlitShader;
        static std::shared_ptr<Shader> s_SkyboxShader;
        static std::shared_ptr<Shader> s_TerrainShader;
    };
}
