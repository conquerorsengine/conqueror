#pragma once

#include "Core/Base/Base.h"
#include "Core/Time/Timestep.h"
#include "AISystem/Navigation/NavMesh.h"
#include "Renderer/RenderSettings.h"

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include <unordered_map>
#include <unordered_set>

namespace Conqueror::CQS
{
    class Value;
}

namespace Conqueror::Scripting
{
    class ScriptRuntime;
}

namespace Conqueror
{
    class Entity;
    class EditorCamera;
    class Cubemap;
    struct IDComponent;
    struct TransformComponent;
    struct TagComponent;
    struct ActiveComponent;
    struct CameraComponent;
    struct SpriteRendererComponent;
    struct MeshRendererComponent;
    struct RigidBody2DComponent;
    struct BoxCollider2DComponent;
    struct CircleCollider2DComponent;
    struct RigidbodyComponent;
    struct BoxColliderComponent;
    struct SphereColliderComponent;
    struct CapsuleColliderComponent;
    struct MeshColliderComponent;
    struct TextRendererComponent;
    struct LayerComponent;
    struct ButtonComponent;
    struct CanvasComponent;
    struct CanvasScalerComponent;
    struct GraphicRaycasterComponent;
    struct AnimatorComponent;
    struct AnimationComponent;
    struct DirectionalLightComponent;
    struct PointLightComponent;
    struct SpotLightComponent;
    struct NativeScriptComponent;
    struct ConquerorScriptComponent;
    struct AudioSourceComponent;
    struct AudioListenerComponent;
    struct AudioChorusFilterComponent;
    struct AudioDistortionFilterComponent;
    struct AudioEchoFilterComponent;
    struct AudioHighPassFilterComponent;
    struct AudioLowPassFilterComponent;
    struct AudioReverbFilterComponent;
    struct AudioReverbZoneComponent;
    struct AudioGainComponent;
    struct AudioPanComponent;
    struct NavMeshAgentComponent;
    struct NavMeshObstacleComponent;
    struct NavMeshSurfaceComponent;
    struct ReflectionProbeComponent;
    struct AdaptiveProbeVolumeComponent;
    struct TerrainComponent;
    struct ParticleSystemComponent;
    struct CharacterControllerComponent; struct FixedJointComponent; struct HingeJointComponent; struct SliderJointComponent;
    struct SpringJointComponent; struct CharacterJointComponent; struct BallJointComponent; struct ConstantForceComponent;
    struct CapsuleCollider2DComponent; struct PolygonCollider2DComponent; struct EdgeCollider2DComponent; struct DistanceJoint2DComponent;
    struct SpringJoint2DComponent; struct HingeJoint2DComponent; struct SliderJoint2DComponent; struct WheelJoint2DComponent;
    struct FixedJoint2DComponent; struct PlatformEffector2DComponent; struct AreaEffector2DComponent; struct PointEffector2DComponent; struct CompositeCollider2DComponent; struct ClothComponent;
    struct SurfaceEffector2DComponent; struct BuoyancyEffector2DComponent; struct WheelColliderComponent; struct ConfigurableJointComponent;
    struct FrictionJoint2DComponent; struct RelativeJoint2DComponent; struct TargetJoint2DComponent; struct ConstantForce2DComponent;
    struct LineRendererComponent; struct TrailRendererComponent; struct LODGroupComponent; struct LookAtConstraintComponent;
    struct AimConstraintComponent; struct PositionConstraintComponent; struct RotationConstraintComponent; struct ScaleConstraintComponent;
    struct ParentConstraintComponent; struct WindZoneComponent; struct CameraFollowComponent; struct RotatorComponent;
    struct ParticleForceFieldComponent; struct SplineContainerComponent; struct SplineAnimateComponent; struct SplineExtrudeComponent; struct SplineInstantiateComponent;
    struct VirtualCameraComponent; struct CameraBrainComponent; struct ImpulseSourceComponent; struct PostProcessVolumeComponent; struct DecalProjectorComponent;
    struct Light2DComponent; struct ShadowCaster2DComponent; struct SpriteMaskComponent; struct PixelPerfectCameraComponent;
    struct BillboardRendererComponent; struct HaloComponent; struct LensFlareComponent; struct CameraSkyboxComponent; struct AreaLightComponent;
    struct PlayerInputComponent; struct PlayerInputManagerComponent;
    struct NavMeshModifierComponent; struct NavMeshModifierVolumeComponent; struct NavMeshLinkComponent;
    struct VideoPlayerComponent; struct FullScreenPassComponent;
    struct GameplayTagsComponent; struct AbilitySystemComponent;
    struct PlayerStartComponent; struct GameModeComponent; struct SpringArmComponent; struct BoneAttachmentComponent;
    struct StreamedLevelComponent; struct LevelStreamingVolumeComponent; struct AnimationPlayerComponent;
    struct AutoLODComponent;
    struct SoundOcclusionComponent; struct SoundConcurrencyComponent;
    struct VertexPaintComponent; struct FractureComponent; struct RagdollComponent; struct VirtualGeometryComponent; struct CharacterCustomizerComponent; struct SignalConnectionsComponent; struct SignalReceiverComponent; struct CSGShapeComponent; struct MultiMeshComponent; struct RemoteTransformComponent; struct RayCastComponent; struct VisibleOnScreenNotifierComponent; struct Parallax2DComponent; struct TimerComponent; struct UISpinBoxComponent; struct UIColorPickerComponent; struct UIColorPickerButtonComponent; struct UIMenuButtonComponent; struct UIPopupMenuComponent; struct UIMenuBarComponent; struct UITabContainerComponent; struct UITabBarComponent; struct UISplitContainerComponent; struct UIItemListComponent; struct UITreeComponent; struct UILinkButtonComponent; struct UIProgressBarComponent; struct UIDialogComponent; struct UIFileDialogComponent; struct UITextEditComponent; struct UIGraphEditComponent; struct UIGraphNodeComponent; struct ResourcePreloaderComponent; struct ShaderGlobalsOverrideComponent; struct ShapeCastComponent; struct VisibleOnScreenEnablerComponent; struct CharacterBody2DComponent; struct FogVolumeComponent; struct NavigationRegion2DComponent; struct NavigationAgent2DComponent; struct NavigationObstacle2DComponent; struct NavigationLink2DComponent; struct TileObjectComponent; struct RenderTargetComponent; struct Bone2DComponent; struct IK2DComponent;
    struct RigComponent; struct TwoBoneIKConstraintComponent; struct MultiAimConstraintComponent; struct ChainIKConstraintComponent; struct DampedTransformComponent;
    struct ProjectileMovementComponent; struct SortingGroupComponent; struct PrefabInstanceComponent;
    struct GridComponent; struct TilemapComponent; struct TilemapCollider2DComponent;
    struct NetworkManagerComponent; struct NetworkObjectComponent; struct NetworkTransformComponent; struct NetworkRigidbodyComponent; struct NetworkAnimatorComponent;
    struct PlayableDirectorComponent;
    struct RectTransformComponent; struct UIImageComponent; struct UITextComponent; struct UIButtonComponent; struct UIToggleComponent;
    struct UISliderComponent; struct UIInputFieldComponent; struct UIDropdownComponent; struct UIScrollRectComponent; struct UILayoutGroupComponent;
    struct UICanvasGroupComponent; struct UIRectMask2DComponent; struct UIMaskComponent; struct UIRawImageComponent; struct UIContentSizeFitterComponent;
    struct UIAspectRatioFitterComponent; struct UILayoutElementComponent; struct UIScrollbarComponent; struct UIEventTriggerComponent; struct UIEventSystemComponent; struct UIShadowComponent; struct UIOutlineComponent; struct UIPositionAsUV1Component;

    class PhysicsWorld2D;
    class PhysicsWorld3D;
    class AdaptiveProbeVolume;
    struct OcclusionData;
    struct RenderCamera;
    struct SceneEnvironment;

    // Drawing options specific to the editor (Scene) view; they do not affect the game view.
    struct EditorViewOptions
    {
        bool Grid = true;
        bool Gizmos = true;        // light / camera icons
        bool Skybox = true;
        bool Fog = true;
        bool Shadows = true;
        bool PostEffects = true;
        bool Sprites2D = true;     // sprite / image / text
        bool UI = true;            // screen-space canvases (scene view)
        bool ScreenUIInScene = false;   // 199: draw the HUD canvases in the scene view too (off by default: designed in the UI Editor)
        bool Colliders = true;     // the collider / joint / character gizmos of the selected entities
        bool AllColliders = false; // all colliders (physics debugging)
        // Unreal "Realtime" / Unity "Always Refresh": all particles and time-dependent materials are live in the
        // editor. When off (the default) only the selected particle system is previewed, the material time stops.
        bool Realtime = false;
    };

    class CQ_API Scene
    {
    public:
        Scene();
        ~Scene();

        Entity CreateEntity(const std::string& name = std::string());
        Entity CreateEntityWithUUID(uint64_t uuid, const std::string& name = std::string());
        void DestroyEntity(Entity entity);
        // Copies the subtree (with the children); the copy becomes a sibling under the source's parent, the EntityRef
        // fields are mapped to the copy
        Entity DuplicateEntity(Entity source, const std::string& newName = "");
        // Copy all components (works across scenes too; runtime handles are not copied)
        void CopyEntityComponents(Entity source, Entity destination, bool shareRuntimeResources = false);
        // Copy the subtree into this scene (the name is kept, newName only for the root); uuidMap: old ->
        // new UUID
        Entity DuplicateEntityTree(Entity source, const std::string& newName, Entity parent, std::unordered_map<uint64_t, uint64_t>* uuidMap = nullptr);
        // Redirect the EntityRef fields in the subtree by the mapping table
        void RemapEntityReferences(Entity root, const std::unordered_map<uint64_t, uint64_t>& uuidMap);
        // A subtree created during play: mark its physics bodies to be set up
        void OnEntityTreeSpawned(Entity root);
        // Delete all entities (before restoring a scene snapshot; the environment settings are
        // kept)
        void ClearEntities();
        // Remove the components not in reference from target (restoring from a snapshot: added components are undone)
        void RemoveComponentsNotIn(Entity reference, Entity target);
        void CloneSceneFrom(const std::shared_ptr<Scene>& source);
        // 394: the persistent order of the objects (Hierarchy, the save file, the game copy, the script order): created ones are appended,
        // deleted ones leave without breaking the order. The tag storage's order used to be used; since EnTT moves the last object into a
        // deleted object's place, deleting an object in the middle made the most recently created object jump into its place in the
        // Hierarchy and the saved file (a large fake diff in Git)
        std::vector<entt::entity> GetEntityOrder() const;
        size_t GetEntityOrderIndex(entt::entity entity) const;          // SIZE_MAX if none
        void SetEntityOrderIndex(entt::entity entity, size_t index);   // an undone delete returns to its old place

        void OnUpdateRuntime(Timestep ts, bool renderOnly = false);
        // Play mode start / end (the script VM, OnDestroy)
        // newPlaySession=false: an in-game scene change (the script runtimes are not reset, the static state is kept)
        void OnRuntimeStart(bool newPlaySession = true);
        void OnRuntimeStop(bool endPlaySession = true);
        // When any component is removed (the physics re-evaluates)
        void OnComponentRemovedAny(Entity entity);
        // Call the method on all script instances of an entity (ignored if missing)
        void InvokeScriptMethod(uint32_t entity, const char* method, const CQS::Value* args, int argc);
        // The active script instances, in the Project Settings > Script Execution Order order
        void CollectScriptInstances(std::vector<std::pair<Scripting::ScriptRuntime*, void*>>& instances);
        // Unity OnMouseEnter/Over/Exit/Down/Drag/Up/UpAsButton: to entities with colliders through the mouse ray from the
        // game camera
        void UpdateMouseEvents();
        uint32_t GetMouseHoverEntity() const { return m_MouseHoverEntity; }
        void OnUpdateSimulation(Timestep ts);
        void OnUpdateEditor(Timestep ts, EditorCamera& camera);
        void OnUpdateEditor(Timestep ts, EditorCamera& camera, const glm::vec2* viewportBounds);
        // The systems running in the editor (the transform hierarchy, constraints, splines, wind, particle preview, audio):
        // every frame even if the scene view is not drawn (while the Game tab is in front)
        void UpdateEditorSystems(Timestep ts);
        // Drawing the scene view (the drawing part of OnUpdateEditor)
        void RenderEditorView(Timestep ts, EditorCamera& camera, const glm::vec2* viewportBounds);
        // The light / camera icons over the processed final image (viewport, after post-processing)
        void RenderEditorIcons(EditorCamera& camera, const glm::vec2* viewportBounds);
        // The editor selection (for the collider gizmos)
        void SetEditorSelection(std::vector<uint32_t> selection) { m_EditorSelection = std::move(selection); }
        // all: all colliders independent of the selection (Show All Colliders or Visible Collision Shapes in
        // the game)
        void DrawPhysicsGizmos(bool all = false);
        // The Godot Debug menu (Visible Collision Shapes / Visible Navigation / Visible Paths), Unreal "show collision": debug drawings
        // in the game view. The Game view calls DrawRuntimeDebug while drawing (the navigation mesh is drawn separately with the camera
        // matrix)
        struct RuntimeDebugView { bool CollisionShapes = false; bool Navigation = false; bool Paths = false; };
        static RuntimeDebugView& RuntimeDebug();
        void DrawRuntimeDebug();
        
        void StopAllAudio();

        void OnViewportResize(uint32_t width, uint32_t height);

        // Draws the 3D scene from the given camera (shadows, sky, lights, meshes, transparents).
        // editorView: the editor camera (the gizmos are drawn separately)
        void RenderScene3D(const RenderCamera& camera, bool editorView);
        // Render target camera: draws the 3D scene from that camera (its background included) into the
        // bound framebuffer
        void RenderSceneFromCamera(entt::entity cameraEntity, uint32_t width, uint32_t height);
        // A secondary view (XR eyes): from the given camera, the background from backgroundCamera (GI is updated in the
        // main view)
        void RenderSceneSecondary(const RenderCamera& camera, entt::entity backgroundCamera);
        // Builds the renderer environment from the scene's environment settings
        SceneEnvironment BuildRenderEnvironment(bool hdrOutput) const;

        // The game view's background (Unity Camera "Background Type"): the sky or a solid colour.
        // Color is sRGB. If the environment setting is "Solid Color" it overrides every camera.
        struct CameraBackground { bool DrawSky = true; glm::vec3 Color{ 0.1f }; };
        CameraBackground ResolveCameraBackground(Entity cameraEntity);
        // Editor: no sky is drawn in the 2D view (a plain background like the Unity Scene view)
        static glm::vec3 EditorBackground2D() { return glm::vec3(0.278f); }
        // Capture the reflection probes again on the next frame
        void InvalidateReflectionProbes();
        // A render camera from the primary game camera (false if none)
        bool GetRuntimeRenderCamera(uint32_t width, uint32_t height, RenderCamera& out);
        bool HasRenderable3D() const;
        // Recompute all world matrices from the hierarchy
        void UpdateWorldTransforms();
        // The light's world forward direction (-Z)
        static glm::vec3 LightForward(const glm::mat4& world);
        void UpdateParticles(float dt, bool editorPreviewOnly);
        // Is it the play mode copy (the runtime scene created with CloneSceneFrom)
        bool IsRuntimeScene() const { return m_IsRuntimeScene; }
        // A fresh world matrix from the local transform chain (without waiting for the cache)
        glm::mat4 ComputeWorldMatrix(entt::entity entity) const;
        // Writes the world position (and optionally the rotation) by converting it into a local transform
        // relative to the parent; the scale is kept
        void SetEntityWorldPose(Entity entity, const glm::vec3& position, const glm::quat* rotation = nullptr);
        void SetRuntimeScene(bool runtime) { m_IsRuntimeScene = runtime; }
        // The screen size UI canvases use in the editor / game (the Game view resolution)
        void SetUIScreenSize(const glm::vec2& size) { m_UIScreenSize = glm::max(size, glm::vec2(1.0f)); }
        const glm::vec2& GetUIScreenSize() const { return m_UIScreenSize; }

        void SetAdaptiveProbeVolume(std::shared_ptr<AdaptiveProbeVolume> apv) { m_APV = apv; }
        // The baked Occlusion Culling data (saved with the scene)
        void SetOcclusionData(std::shared_ptr<OcclusionData> data) { m_OcclusionData = std::move(data); }
        std::shared_ptr<OcclusionData> GetOcclusionData() const { return m_OcclusionData; }
        // Cull in the editor scene view too (the Occlusion Culling window: Visualize)
        void SetOcclusionVisualize(bool on) { m_OcclusionVisualize = on; }
        bool GetOcclusionVisualize() const { return m_OcclusionVisualize; }
        size_t GetOcclusionHiddenCount() const { return m_OcclusionHidden.size(); }
        std::shared_ptr<AdaptiveProbeVolume> GetAdaptiveProbeVolume() const { return m_APV; }

        Entity GetPrimaryCameraEntity();

        // The tag system
        Entity FindEntityByTag(const std::string& tag);
        std::vector<Entity> FindEntitiesWithTag(const std::string& tag);
        Entity FindEntityByUUID(uint64_t uuid);
        static const std::vector<std::string>& GetAvailableTags();
        // Project tags: the built-in ones (Untagged, Player, ...) + those added in Project Settings > Tags &
        // Layers
        static void SetCustomTags(const std::vector<std::string>& custom);
        static size_t GetBuiltinTagCount();

        // The layer system
        struct LayerInfo
        {
            int32_t ID;
            std::string Name;
        };

        int32_t AddLayer(const std::string& name);
        void RemoveLayer(int32_t layerID);
        void RenameLayer(int32_t layerID, const std::string& newName);
        const std::vector<LayerInfo>& GetLayers() const { return m_Layers; }
        std::string GetLayerName(int32_t layerID) const;
        int32_t GetNextLayerID() const;

        // Hierarchy system
        // keepWorldTransform: keep the child's world position (drag and drop in the editor). false: the local values
        // are already relative to the new parent (scene loading, the play mode copy)
        void SetEntityParent(Entity entity, Entity parent, bool keepWorldTransform = true);
        // 394: the child's place among its siblings (an undone delete returns to its old place);
        // SIZE_MAX if none
        size_t GetChildIndex(Entity parent, Entity child) const;
        void SetChildIndex(Entity parent, Entity child, size_t index);
        void RemoveEntityParent(Entity entity);
        Entity GetEntityParent(Entity entity) const;
        std::vector<Entity> GetEntityChildren(Entity entity) const;
        bool HasChildren(Entity entity) const;
        // Visibility (Inspector eye toggle): visible when the component is absent
        bool IsEntityActive(entt::entity entity) const;
        // Godot process_mode = DISABLED (Visible On Screen Enabler): the object and its children are drawn but not processed (the
        // scripts' Update / FixedUpdate, the Animator, particles, Timer)
        void SetProcessDisabled(uint32_t entity, bool disabled);
        bool IsProcessDisabled(entt::entity entity) const;
        // Unity DontDestroyOnLoad / Godot Autoload: a root object carried with its subtree into the new scene on an in-game scene
        // change (LoadScene) (root objects only, as in Unity). The script instances (field values), playing sounds and the animation
        // state are kept
        bool SetPersistent(Entity entity, bool persistent = true);
        bool IsPersistent(entt::entity entity) const;
        // A new scene not loaded yet (before Deserialize): takes the previous scene's persistent objects with the same handles and
        // UUIDs, with their script instances and playing sounds (FinishAdoption if the load succeeds). The number carried over
        int AdoptPersistent(Scene& previous);
        // The load succeeded: releases the script / audio bindings of the copies in the previous scene and resolves the UUID clashes
        // (after Deserialize)
        void FinishAdoption(Scene& previous);
        // A scene object carrying the same UUID as a carried object (the same scene was reloaded) gets a
        // new UUID
        void ResolvePersistentDuplicates();

        // Environment
        void SetSkybox(std::shared_ptr<Cubemap> skybox) { m_Skybox = skybox; }
        std::shared_ptr<Cubemap> GetSkybox() const { return m_Skybox; }
        
        void SetSkyboxExposure(float exposure) { m_SkyboxExposure = exposure; }
        float GetSkyboxExposure() const { return m_SkyboxExposure; }
        
        void SetSkyboxRotation(float rotation) { m_SkyboxRotation = rotation; }
        float GetSkyboxRotation() const { return m_SkyboxRotation; }
        
        void SetSkyboxTint(const glm::vec3& tint) { m_SkyboxTint = tint; }
        glm::vec3 GetSkyboxTint() const { return m_SkyboxTint; }
        
        // Ambient Light
        enum class EnvironmentLightingSource { Skybox = 0, Color, Gradient };
        
        // Environment Reflections
        enum class ReflectionSource { Skybox = 0, Custom };

        void SetEnvironmentLightingSource(EnvironmentLightingSource source) { m_EnvironmentLightingSource = source; }
        EnvironmentLightingSource GetEnvironmentLightingSource() const { return m_EnvironmentLightingSource; }
        
        void SetAmbientColor(const glm::vec3& color) { m_AmbientColor = color; }
        glm::vec3 GetAmbientColor() const { return m_AmbientColor; }
        
        void SetAmbientSkyColor(const glm::vec3& color) { m_AmbientSkyColor = color; }
        glm::vec3 GetAmbientSkyColor() const { return m_AmbientSkyColor; }
        
        void SetAmbientEquatorColor(const glm::vec3& color) { m_AmbientEquatorColor = color; }
        glm::vec3 GetAmbientEquatorColor() const { return m_AmbientEquatorColor; }
        
        void SetAmbientGroundColor(const glm::vec3& color) { m_AmbientGroundColor = color; }
        glm::vec3 GetAmbientGroundColor() const { return m_AmbientGroundColor; }
        
        void SetAmbientIntensity(float intensity) { m_AmbientIntensity = intensity; }
        float GetAmbientIntensity() const { return m_AmbientIntensity; }
        
        // Render settings (shadows, fog, post-processing, environment)
        RenderSettings& GetRenderSettings() { return m_RenderSettings; }
        const RenderSettings& GetRenderSettings() const { return m_RenderSettings; }
        // Editor view options (set before every OnUpdateEditor call)
        void SetEditorViewOptions(const EditorViewOptions& options) { m_EditorViewOptions = options; }
        const EditorViewOptions& GetEditorViewOptions() const { return m_EditorViewOptions; }

        // Fog (routed to RenderSettings.Fog)
        void SetFogEnabled(bool enabled) { m_RenderSettings.Fog.Enabled = enabled; }
        bool IsFogEnabled() const { return m_RenderSettings.Fog.Enabled; }
        
        void SetFogColor(const glm::vec3& color) { m_RenderSettings.Fog.Color = color; }
        glm::vec3 GetFogColor() const { return m_RenderSettings.Fog.Color; }
        
        void SetFogDensity(float density) { m_RenderSettings.Fog.Density = density; }
        float GetFogDensity() const { return m_RenderSettings.Fog.Density; }
        
        void SetFogStart(float start) { m_RenderSettings.Fog.Start = start; }
        float GetFogStart() const { return m_RenderSettings.Fog.Start; }
        
        void SetFogEnd(float end) { m_RenderSettings.Fog.End = end; }
        float GetFogEnd() const { return m_RenderSettings.Fog.End; }
        
        // Sun Source
        void SetSunSource(uint64_t uuid) { m_SunSourceUUID = uuid; }
        uint64_t GetSunSource() const { return m_SunSourceUUID; }
        Entity GetSunSourceEntity();
        
        // Halo/Flare
        void SetHaloEnabled(bool enabled) { m_HaloEnabled = enabled; }
        bool IsHaloEnabled() const { return m_HaloEnabled; }
        
        void SetHaloTexture(std::shared_ptr<class Texture2D> texture) { m_HaloTexture = texture; }
        std::shared_ptr<class Texture2D> GetHaloTexture() const { return m_HaloTexture; }
        
        void SetHaloStrength(float strength) { m_HaloStrength = strength; }
        float GetHaloStrength() const { return m_HaloStrength; }
        
        void SetFlareEnabled(bool enabled) { m_FlareEnabled = enabled; }
        bool IsFlareEnabled() const { return m_FlareEnabled; }
        
        void SetFlareFadeSpeed(float speed) { m_FlareFadeSpeed = speed; }
        float GetFlareFadeSpeed() const { return m_FlareFadeSpeed; }
        
        void SetFlareStrength(float strength) { m_FlareStrength = strength; }
        float GetFlareStrength() const { return m_FlareStrength; }
        
        // Flare Elements
        struct FlareElement
        {
            glm::vec3 ColorMultiplier = glm::vec3(1.0f);
            float Size = 0.08f;
            float Offset = 0.3f; // 0=light, 1=center
            float Intensity = 1.0f;
        };
        
        void SetFlareElementCount(int count);
        int GetFlareElementCount() const { return (int)m_FlareElements.size(); }
        
        const std::vector<FlareElement>& GetFlareElements() const { return m_FlareElements; }
        void SetFlareElement(int index, const FlareElement& element);
        FlareElement GetFlareElement(int index) const;
        
        void SetSpotCookie(std::shared_ptr<class Texture2D> texture) { m_SpotCookie = texture; }
        std::shared_ptr<class Texture2D> GetSpotCookie() const { return m_SpotCookie; }

        // Shadow settings
        void SetShadowEnabled(bool enabled) { m_RenderSettings.Shadows.Enabled = enabled; }
        bool IsShadowEnabled() const { return m_RenderSettings.Shadows.Enabled; }
        
        void SetShadowIntensity(float intensity) { m_RenderSettings.Shadows.Strength = intensity; }
        float GetShadowIntensity() const { return m_RenderSettings.Shadows.Strength; }

        // Environment Reflections
        void SetReflectionSource(ReflectionSource source) { m_ReflectionSource = source; }
        ReflectionSource GetReflectionSource() const { return m_ReflectionSource; }
        
        void SetReflectionResolution(int resolution) { m_ReflectionResolution = resolution; }
        int GetReflectionResolution() const { return m_ReflectionResolution; }
        
        void SetReflectionCompression(int compression) { m_ReflectionCompression = compression; }
        int GetReflectionCompression() const { return m_ReflectionCompression; }
        
        void SetReflectionIntensityMultiplier(float multiplier) { m_RenderSettings.Environment.ReflectionIntensity = multiplier; }
        float GetReflectionIntensityMultiplier() const { return m_RenderSettings.Environment.ReflectionIntensity; }
        
        void SetReflectionBounces(int bounces) { m_ReflectionBounces = bounces; }
        int GetReflectionBounces() const { return m_ReflectionBounces; }

        // Baked Lightmap
        void SetBakedLightmapPath(const std::string& path) { m_BakedLightmapPath = path; }
        const std::string& GetBakedLightmapPath() const { return m_BakedLightmapPath; }
        void SetBakedLightmapTexture(std::shared_ptr<class Texture2D> tex) { m_BakedLightmapTexture = tex; }
        std::shared_ptr<class Texture2D> GetBakedLightmapTexture() const { return m_BakedLightmapTexture; }
        void SetLightmapResolution(int r) { m_LightmapResolution = r; }
        int GetLightmapResolution() const { return m_LightmapResolution; }
        void SetMaxLightmapSize(int s) { m_MaxLightmapSize = s; }
        int GetMaxLightmapSize() const { return m_MaxLightmapSize; }
        void SetMaxBounces(int b) { m_MaxBounces = b; }
        int GetMaxBounces() const { return m_MaxBounces; }
        void SetDirectSamples(int s) { m_DirectSamples = s; }
        int GetDirectSamples() const { return m_DirectSamples; }
        void SetIndirectSamples(int s) { m_IndirectSamples = s; }
        int GetIndirectSamples() const { return m_IndirectSamples; }
        void SetAmbientOcclusion(bool ao) { m_AmbientOcclusion = ao; }
        bool IsAmbientOcclusion() const { return m_AmbientOcclusion; }
        void SetFiltering(int f) { m_Filtering = f; }
        int GetFiltering() const { return m_Filtering; }

        // Physics
        PhysicsWorld2D* GetPhysicsWorld2D() const { return m_PhysicsWorld2D.get(); }
        PhysicsWorld3D* GetPhysicsWorld3D() const { return m_PhysicsWorld3D.get(); }

        // AI Navigation
        NavMesh& GetNavMesh() { return m_NavMesh; }
        // Editor: show the baked navigation mesh in the scene view (while the Navigation window is
        // open)
        void SetShowNavMesh(bool show) { m_ShowNavMesh = show; }
        bool IsShowingNavMesh() const { return m_ShowNavMesh; }

    private:
        template<typename T>
        void OnComponentAdded(Entity entity, T& component);

        void UpdateTransformHierarchy(Entity entity, const glm::mat4& parentTransform);
        void UpdateButtonInput(class EditorCamera& camera, Timestep ts, const glm::vec2* viewportBounds);
        Entity FindNextButton(bool up, bool down, bool left, bool right);
        bool IsCanvasOrCanvasChild(Entity entity) const;
        void UpdateAudioSystem(Timestep ts);
        void UpdateAnimators(Timestep ts);
        // The draw pose of animated characters in the editor (while not playing): the idle state (as in Unreal,
        // instead of the T-pose)
        void UpdateEditorAnimationPreview(float dt);

    public:
        entt::registry m_Registry;
        std::unordered_set<uint32_t> m_ProcessDisabled;   // SetProcessDisabled
        std::unordered_set<entt::entity> m_Persistent;   // SetPersistent (root objects)
        std::vector<entt::entity> m_Adopted;             // taken with AdoptPersistent, waiting for FinishAdoption
        uint32_t m_ViewportWidth = 0, m_ViewportHeight = 0;

        // Viewport bounds for scripts (set by editor)
        glm::vec2 m_ViewportBoundsMin = { 0.0f, 0.0f };
        glm::vec2 m_ViewportBoundsMax = { 0.0f, 0.0f };
        bool m_ViewportHovered = false;
        glm::mat4 m_EditorViewProjection{1.0f};
        bool m_HasEditorCamera = false;
        EditorViewOptions m_EditorViewOptions;
        float m_EditorClock = 0.0f;   // the draw time in the editor (advances only while Realtime is on)
        uint32_t m_MouseHoverEntity = 0xFFFFFFFFu;  // OnMouse*: the collider the cursor is over
        uint32_t m_MouseDownEntity = 0xFFFFFFFFu;   // OnMouse*: the held one
        bool m_IsRuntimeScene = false;

        void DestroyScriptInstances(bool callOnDestroy);
        // The scripts of a deleted entity: OnDestroy + retire the instance to be destroyed at the end
        // of the frame
        void RetireEntityScripts(entt::entity entity);
        // Scripts whose instance was loaded but whose Awake/OnCreate/Start were not called (including entities added / created
        // during play)
        void StartPendingScripts();
        void DispatchUIEventsToScripts(const std::vector<std::pair<Scripting::ScriptRuntime*, void*>>& instances);
        void InvokeScriptsFixedUpdate(float dt);
        void DispatchPhysicsEvents();
        void DispatchPhysicsEvents2D();
        glm::vec2 m_UIScreenSize{ 1920.0f, 1080.0f };
        bool m_UseEditorCameraForScripts = true;

        void SetViewportBounds(const glm::vec2& min, const glm::vec2& max) { m_ViewportBoundsMin = min; m_ViewportBoundsMax = max; }
        void SetViewportHovered(bool hovered) { m_ViewportHovered = hovered; }
        bool IsViewportHovered() const { return m_ViewportHovered; }
        void SetEditorViewProjection(const glm::mat4& vp) { m_EditorViewProjection = vp; m_HasEditorCamera = true; }
        void SetUseEditorCameraForScripts(bool use) { m_UseEditorCameraForScripts = use; }
        bool GetUseEditorCameraForScripts() const { return m_UseEditorCameraForScripts; }
        
    private:
        static std::vector<std::string> s_AvailableTags;
        std::vector<LayerInfo> m_Layers;

        // Hierarchy data
        std::unordered_map<entt::entity, entt::entity> m_EntityParent; // child -> parent
        std::unordered_map<entt::entity, std::vector<entt::entity>> m_EntityChildren; // parent -> children
        std::vector<entt::entity> m_EntityOrder;   // 394: the persistent object order (GetEntityOrder)

        // UI Navigation
        entt::entity m_SelectedButton = entt::null; // The button selected with the keyboard
        std::vector<uint32_t> m_EditorSelection;
        std::unordered_set<uint32_t> m_LODHidden;
        // The entities inside DestroyEntity (against deleting again from inside OnDestroy)
        std::unordered_set<uint32_t> m_DestroyingEntities;

        // Environment
        std::shared_ptr<Cubemap> m_Skybox;
        float m_SkyboxExposure = 1.0f;
        float m_SkyboxRotation = 0.0f;
        glm::vec3 m_SkyboxTint = glm::vec3(1.0f);
        
        // Ambient Light
        EnvironmentLightingSource m_EnvironmentLightingSource = EnvironmentLightingSource::Skybox;
        glm::vec3 m_AmbientColor = glm::vec3(0.3f); // For the Skybox/Color mode
        glm::vec3 m_AmbientSkyColor = glm::vec3(0.5f, 0.6f, 0.7f); // Gradient: Sky
        glm::vec3 m_AmbientEquatorColor = glm::vec3(0.3f, 0.3f, 0.3f); // Gradient: Equator
        glm::vec3 m_AmbientGroundColor = glm::vec3(0.2f, 0.15f, 0.1f); // Gradient: Ground
        float m_AmbientIntensity = 1.0f;
        
        // Render settings (fog, shadows, post, environment)
        RenderSettings m_RenderSettings;
        
        // Sun Source
        uint64_t m_SunSourceUUID = 0; // 0 = None (the first directional light is used)
        
        // Halo/Flare
        bool m_ShowNavMesh = false;
        bool m_HaloEnabled = false;
        std::shared_ptr<class Texture2D> m_HaloTexture;
        float m_HaloStrength = 0.5f;
        bool m_FlareEnabled = false;
        float m_FlareFadeSpeed = 3.0f;
        float m_FlareStrength = 1.0f;
        std::vector<FlareElement> m_FlareElements;
        std::shared_ptr<class Texture2D> m_SpotCookie;


        // Environment Reflections
        ReflectionSource m_ReflectionSource = ReflectionSource::Skybox;
        int m_ReflectionResolution = 128;
        int m_ReflectionCompression = 0; // Auto
        int m_ReflectionBounces = 1;

        // Baked Lightmap
        std::string m_BakedLightmapPath;
        std::shared_ptr<class Texture2D> m_BakedLightmapTexture;
        int m_LightmapResolution = 40;
        int m_MaxLightmapSize = 1024;
        int m_MaxBounces = 2;
        int m_DirectSamples = 32;
        int m_IndirectSamples = 512;
        bool m_AmbientOcclusion = true;
        int m_Filtering = 0;

        // Physics
        std::unique_ptr<PhysicsWorld2D> m_PhysicsWorld2D;
        std::unique_ptr<PhysicsWorld3D> m_PhysicsWorld3D;
        bool m_PhysicsWarmedUp = false;

        // AI
        NavMesh m_NavMesh;

        // Light data (tied to the scene; no old lightmap stays when the scene changes)
        std::shared_ptr<AdaptiveProbeVolume> m_APV;
        std::shared_ptr<OcclusionData> m_OcclusionData;
        bool m_OcclusionVisualize = false;
        std::unordered_set<uint32_t> m_OcclusionHidden;
        bool m_RenderingPlanar = false;          // drawing from the mirrored camera is in progress (no nested reflections)
        void RenderPlanarReflection(const RenderCamera& camera);
        bool m_CapturingProbes = false;
        uint32_t m_LostFrames = 0;   // LostFrames::Count() at the last look (CaptureReflectionProbes)
        bool m_EditorView2D = false;                     // the editor camera is in 2D mode
        entt::entity m_BackgroundCamera = entt::null;    // the camera that sets the game view's background
        void CaptureReflectionProbes();
        void CaptureSceneCubes();

        friend class Entity;
        friend class SceneSerializer;
    };

    // Explicit specialization declarations — so the Editor imports them from Engine.dll (MSVC
    // LNK2019). The definitions are in Scene.cpp with CQ_API (dllexport).
    template<> void Scene::OnComponentAdded<IDComponent>(Entity entity, IDComponent& component);
    template<> void Scene::OnComponentAdded<TransformComponent>(Entity entity, TransformComponent& component);
        template<> void Scene::OnComponentAdded<TagComponent>(Entity entity, TagComponent& component);
        template<> void Scene::OnComponentAdded<ActiveComponent>(Entity entity, ActiveComponent& component);
    template<> void Scene::OnComponentAdded<CameraComponent>(Entity entity, CameraComponent& component);
    template<> void Scene::OnComponentAdded<SpriteRendererComponent>(Entity entity, SpriteRendererComponent& component);
    template<> void Scene::OnComponentAdded<MeshRendererComponent>(Entity entity, MeshRendererComponent& component);
    template<> void Scene::OnComponentAdded<RigidBody2DComponent>(Entity entity, RigidBody2DComponent& component);
    template<> void Scene::OnComponentAdded<BoxCollider2DComponent>(Entity entity, BoxCollider2DComponent& component);
    template<> void Scene::OnComponentAdded<CircleCollider2DComponent>(Entity entity, CircleCollider2DComponent& component);
    template<> void Scene::OnComponentAdded<RigidbodyComponent>(Entity entity, RigidbodyComponent& component);
    template<> void Scene::OnComponentAdded<BoxColliderComponent>(Entity entity, BoxColliderComponent& component);
    template<> void Scene::OnComponentAdded<SphereColliderComponent>(Entity entity, SphereColliderComponent& component);
    template<> void Scene::OnComponentAdded<CapsuleColliderComponent>(Entity entity, CapsuleColliderComponent& component);
    template<> void Scene::OnComponentAdded<MeshColliderComponent>(Entity entity, MeshColliderComponent& component);
    template<> void Scene::OnComponentAdded<TextRendererComponent>(Entity entity, TextRendererComponent& component);
    template<> void Scene::OnComponentAdded<LayerComponent>(Entity entity, LayerComponent& component);
    template<> void Scene::OnComponentAdded<ButtonComponent>(Entity entity, ButtonComponent& component);
    template<> void Scene::OnComponentAdded<CanvasComponent>(Entity entity, CanvasComponent& component);
    template<> void Scene::OnComponentAdded<CanvasScalerComponent>(Entity entity, CanvasScalerComponent& component);
    template<> void Scene::OnComponentAdded<GraphicRaycasterComponent>(Entity entity, GraphicRaycasterComponent& component);
    template<> void Scene::OnComponentAdded<AnimatorComponent>(Entity entity, AnimatorComponent& component);
    template<> void Scene::OnComponentAdded<AnimationComponent>(Entity entity, AnimationComponent& component);
    template<> void Scene::OnComponentAdded<DirectionalLightComponent>(Entity entity, DirectionalLightComponent& component);
    template<> void Scene::OnComponentAdded<PointLightComponent>(Entity entity, PointLightComponent& component);
    template<> void Scene::OnComponentAdded<SpotLightComponent>(Entity entity, SpotLightComponent& component);
    template<> void Scene::OnComponentAdded<NativeScriptComponent>(Entity entity, NativeScriptComponent& component);
    template<> void Scene::OnComponentAdded<ConquerorScriptComponent>(Entity entity, ConquerorScriptComponent& component);
    template<> void Scene::OnComponentAdded<AudioSourceComponent>(Entity entity, AudioSourceComponent& component);
    template<> void Scene::OnComponentAdded<AudioListenerComponent>(Entity entity, AudioListenerComponent& component);
    template<> void Scene::OnComponentAdded<AudioChorusFilterComponent>(Entity entity, AudioChorusFilterComponent& component);
    template<> void Scene::OnComponentAdded<AudioDistortionFilterComponent>(Entity entity, AudioDistortionFilterComponent& component);
    template<> void Scene::OnComponentAdded<AudioEchoFilterComponent>(Entity entity, AudioEchoFilterComponent& component);
    template<> void Scene::OnComponentAdded<AudioHighPassFilterComponent>(Entity entity, AudioHighPassFilterComponent& component);
    template<> void Scene::OnComponentAdded<AudioLowPassFilterComponent>(Entity entity, AudioLowPassFilterComponent& component);
    template<> void Scene::OnComponentAdded<AudioReverbFilterComponent>(Entity entity, AudioReverbFilterComponent& component);
    template<> void Scene::OnComponentAdded<AudioReverbZoneComponent>(Entity entity, AudioReverbZoneComponent& component);
    template<> void Scene::OnComponentAdded<AudioGainComponent>(Entity entity, AudioGainComponent& component);
    template<> void Scene::OnComponentAdded<AudioPanComponent>(Entity entity, AudioPanComponent& component);
    template<> void Scene::OnComponentAdded<NavMeshAgentComponent>(Entity entity, NavMeshAgentComponent& component);
    template<> void Scene::OnComponentAdded<NavMeshObstacleComponent>(Entity entity, NavMeshObstacleComponent& component);
    template<> void Scene::OnComponentAdded<NavMeshSurfaceComponent>(Entity entity, NavMeshSurfaceComponent& component);
    template<> void Scene::OnComponentAdded<ReflectionProbeComponent>(Entity entity, ReflectionProbeComponent& component);
    template<> void Scene::OnComponentAdded<AdaptiveProbeVolumeComponent>(Entity entity, AdaptiveProbeVolumeComponent& component);
    template<> void Scene::OnComponentAdded<TerrainComponent>(Entity entity, TerrainComponent& component);
    template<> void Scene::OnComponentAdded<ParticleSystemComponent>(Entity entity, ParticleSystemComponent& component);
    template<> void Scene::OnComponentAdded<CharacterControllerComponent>(Entity, CharacterControllerComponent&);
    template<> void Scene::OnComponentAdded<FixedJointComponent>(Entity, FixedJointComponent&);
    template<> void Scene::OnComponentAdded<HingeJointComponent>(Entity, HingeJointComponent&);
    template<> void Scene::OnComponentAdded<SliderJointComponent>(Entity, SliderJointComponent&);
    template<> void Scene::OnComponentAdded<SpringJointComponent>(Entity, SpringJointComponent&);
    template<> void Scene::OnComponentAdded<CharacterJointComponent>(Entity, CharacterJointComponent&);
    template<> void Scene::OnComponentAdded<BallJointComponent>(Entity, BallJointComponent&);
    template<> void Scene::OnComponentAdded<ConstantForceComponent>(Entity, ConstantForceComponent&);
#define CQ_DECL_ADDED(T) template<> void Scene::OnComponentAdded<T>(Entity, T&);
    CQ_DECL_ADDED(CapsuleCollider2DComponent) CQ_DECL_ADDED(PolygonCollider2DComponent) CQ_DECL_ADDED(EdgeCollider2DComponent)
    CQ_DECL_ADDED(DistanceJoint2DComponent) CQ_DECL_ADDED(SpringJoint2DComponent) CQ_DECL_ADDED(HingeJoint2DComponent)
    CQ_DECL_ADDED(SliderJoint2DComponent) CQ_DECL_ADDED(WheelJoint2DComponent) CQ_DECL_ADDED(FixedJoint2DComponent)
    CQ_DECL_ADDED(PlatformEffector2DComponent) CQ_DECL_ADDED(AreaEffector2DComponent) CQ_DECL_ADDED(PointEffector2DComponent) CQ_DECL_ADDED(CompositeCollider2DComponent) CQ_DECL_ADDED(ClothComponent)
    CQ_DECL_ADDED(SurfaceEffector2DComponent) CQ_DECL_ADDED(BuoyancyEffector2DComponent)
    CQ_DECL_ADDED(LineRendererComponent) CQ_DECL_ADDED(TrailRendererComponent) CQ_DECL_ADDED(LODGroupComponent)
    CQ_DECL_ADDED(LookAtConstraintComponent) CQ_DECL_ADDED(AimConstraintComponent) CQ_DECL_ADDED(PositionConstraintComponent)
    CQ_DECL_ADDED(RotationConstraintComponent) CQ_DECL_ADDED(ScaleConstraintComponent) CQ_DECL_ADDED(ParentConstraintComponent)
    CQ_DECL_ADDED(WindZoneComponent) CQ_DECL_ADDED(CameraFollowComponent) CQ_DECL_ADDED(RotatorComponent) CQ_DECL_ADDED(ParticleForceFieldComponent)
    CQ_DECL_ADDED(SplineContainerComponent) CQ_DECL_ADDED(SplineAnimateComponent) CQ_DECL_ADDED(SplineExtrudeComponent) CQ_DECL_ADDED(SplineInstantiateComponent)
    CQ_DECL_ADDED(VirtualCameraComponent) CQ_DECL_ADDED(CameraBrainComponent) CQ_DECL_ADDED(ImpulseSourceComponent) CQ_DECL_ADDED(PostProcessVolumeComponent) CQ_DECL_ADDED(DecalProjectorComponent)
    CQ_DECL_ADDED(Light2DComponent) CQ_DECL_ADDED(ShadowCaster2DComponent) CQ_DECL_ADDED(SpriteMaskComponent) CQ_DECL_ADDED(PixelPerfectCameraComponent)
    CQ_DECL_ADDED(BillboardRendererComponent) CQ_DECL_ADDED(HaloComponent) CQ_DECL_ADDED(LensFlareComponent) CQ_DECL_ADDED(CameraSkyboxComponent)
    CQ_DECL_ADDED(AreaLightComponent) CQ_DECL_ADDED(PlayerInputComponent) CQ_DECL_ADDED(PlayerInputManagerComponent)
    CQ_DECL_ADDED(NavMeshModifierComponent) CQ_DECL_ADDED(NavMeshModifierVolumeComponent) CQ_DECL_ADDED(NavMeshLinkComponent)
    CQ_DECL_ADDED(VideoPlayerComponent)
    CQ_DECL_ADDED(GameplayTagsComponent)
    CQ_DECL_ADDED(AbilitySystemComponent)
    CQ_DECL_ADDED(PlayerStartComponent)
    CQ_DECL_ADDED(GameModeComponent)
    CQ_DECL_ADDED(SpringArmComponent)
    CQ_DECL_ADDED(StreamedLevelComponent)
    CQ_DECL_ADDED(AnimationPlayerComponent)
    CQ_DECL_ADDED(LevelStreamingVolumeComponent)
    CQ_DECL_ADDED(AutoLODComponent)
    CQ_DECL_ADDED(SoundOcclusionComponent)
    CQ_DECL_ADDED(SoundConcurrencyComponent)
    CQ_DECL_ADDED(VertexPaintComponent)
    CQ_DECL_ADDED(FractureComponent)
    CQ_DECL_ADDED(RagdollComponent)
    CQ_DECL_ADDED(VirtualGeometryComponent)
    CQ_DECL_ADDED(CharacterCustomizerComponent)
    CQ_DECL_ADDED(SignalConnectionsComponent)
    CQ_DECL_ADDED(CSGShapeComponent)
    CQ_DECL_ADDED(MultiMeshComponent)
    CQ_DECL_ADDED(RemoteTransformComponent)
    CQ_DECL_ADDED(RayCastComponent)
    CQ_DECL_ADDED(VisibleOnScreenNotifierComponent)
    CQ_DECL_ADDED(Parallax2DComponent)
    CQ_DECL_ADDED(TimerComponent)
    CQ_DECL_ADDED(UISpinBoxComponent) CQ_DECL_ADDED(UIColorPickerComponent) CQ_DECL_ADDED(UIColorPickerButtonComponent) CQ_DECL_ADDED(UIMenuButtonComponent) CQ_DECL_ADDED(UIPopupMenuComponent) CQ_DECL_ADDED(UIMenuBarComponent) CQ_DECL_ADDED(UITabContainerComponent) CQ_DECL_ADDED(UITabBarComponent) CQ_DECL_ADDED(UISplitContainerComponent) CQ_DECL_ADDED(UIItemListComponent) CQ_DECL_ADDED(UITreeComponent) CQ_DECL_ADDED(UILinkButtonComponent) CQ_DECL_ADDED(UIProgressBarComponent) CQ_DECL_ADDED(UIDialogComponent) CQ_DECL_ADDED(UIFileDialogComponent) CQ_DECL_ADDED(UITextEditComponent) CQ_DECL_ADDED(UIGraphEditComponent) CQ_DECL_ADDED(UIGraphNodeComponent)
    CQ_DECL_ADDED(ResourcePreloaderComponent)
    CQ_DECL_ADDED(ShaderGlobalsOverrideComponent)
    CQ_DECL_ADDED(ShapeCastComponent)
    CQ_DECL_ADDED(VisibleOnScreenEnablerComponent)
    CQ_DECL_ADDED(CharacterBody2DComponent)
    CQ_DECL_ADDED(FogVolumeComponent)
    CQ_DECL_ADDED(NavigationRegion2DComponent)
    CQ_DECL_ADDED(NavigationAgent2DComponent)
    CQ_DECL_ADDED(NavigationObstacle2DComponent)
    CQ_DECL_ADDED(NavigationLink2DComponent)
    CQ_DECL_ADDED(TileObjectComponent)
    CQ_DECL_ADDED(RenderTargetComponent)
    CQ_DECL_ADDED(Bone2DComponent)
    CQ_DECL_ADDED(IK2DComponent)
    CQ_DECL_ADDED(RigComponent) CQ_DECL_ADDED(TwoBoneIKConstraintComponent) CQ_DECL_ADDED(MultiAimConstraintComponent) CQ_DECL_ADDED(ChainIKConstraintComponent) CQ_DECL_ADDED(DampedTransformComponent)
    CQ_DECL_ADDED(ProjectileMovementComponent) CQ_DECL_ADDED(SortingGroupComponent) CQ_DECL_ADDED(PrefabInstanceComponent)
    CQ_DECL_ADDED(GridComponent) CQ_DECL_ADDED(TilemapComponent) CQ_DECL_ADDED(TilemapCollider2DComponent)
    CQ_DECL_ADDED(NetworkManagerComponent) CQ_DECL_ADDED(NetworkObjectComponent) CQ_DECL_ADDED(NetworkTransformComponent) CQ_DECL_ADDED(NetworkRigidbodyComponent) CQ_DECL_ADDED(NetworkAnimatorComponent)
    CQ_DECL_ADDED(PlayableDirectorComponent) CQ_DECL_ADDED(WheelColliderComponent) CQ_DECL_ADDED(ConfigurableJointComponent)
    CQ_DECL_ADDED(FrictionJoint2DComponent) CQ_DECL_ADDED(RelativeJoint2DComponent) CQ_DECL_ADDED(TargetJoint2DComponent) CQ_DECL_ADDED(ConstantForce2DComponent)
#undef CQ_DECL_ADDED
    template<> void Scene::OnComponentAdded<RectTransformComponent>(Entity, RectTransformComponent&);
    template<> void Scene::OnComponentAdded<UIImageComponent>(Entity, UIImageComponent&);
    template<> void Scene::OnComponentAdded<UITextComponent>(Entity, UITextComponent&);
    template<> void Scene::OnComponentAdded<UIButtonComponent>(Entity, UIButtonComponent&);
    template<> void Scene::OnComponentAdded<UIToggleComponent>(Entity, UIToggleComponent&);
    template<> void Scene::OnComponentAdded<UISliderComponent>(Entity, UISliderComponent&);
    template<> void Scene::OnComponentAdded<UIInputFieldComponent>(Entity, UIInputFieldComponent&);
    template<> void Scene::OnComponentAdded<UIDropdownComponent>(Entity, UIDropdownComponent&);
    template<> void Scene::OnComponentAdded<UIScrollRectComponent>(Entity, UIScrollRectComponent&);
    template<> void Scene::OnComponentAdded<UILayoutGroupComponent>(Entity, UILayoutGroupComponent&);
    template<> void Scene::OnComponentAdded<UICanvasGroupComponent>(Entity, UICanvasGroupComponent&);
    template<> void Scene::OnComponentAdded<UIRectMask2DComponent>(Entity, UIRectMask2DComponent&);
    template<> void Scene::OnComponentAdded<UIMaskComponent>(Entity, UIMaskComponent&);
    template<> void Scene::OnComponentAdded<UIRawImageComponent>(Entity, UIRawImageComponent&);
    template<> void Scene::OnComponentAdded<UIContentSizeFitterComponent>(Entity, UIContentSizeFitterComponent&);
    template<> void Scene::OnComponentAdded<UIAspectRatioFitterComponent>(Entity, UIAspectRatioFitterComponent&);
    template<> void Scene::OnComponentAdded<UILayoutElementComponent>(Entity, UILayoutElementComponent&);
    template<> void Scene::OnComponentAdded<UIScrollbarComponent>(Entity, UIScrollbarComponent&);
    template<> void Scene::OnComponentAdded<UIEventTriggerComponent>(Entity, UIEventTriggerComponent&);
    template<> void Scene::OnComponentAdded<UIEventSystemComponent>(Entity, UIEventSystemComponent&);
    template<> void Scene::OnComponentAdded<UIShadowComponent>(Entity, UIShadowComponent&);
    template<> void Scene::OnComponentAdded<UIOutlineComponent>(Entity, UIOutlineComponent&);
    template<> void Scene::OnComponentAdded<UIPositionAsUV1Component>(Entity, UIPositionAsUV1Component&);
}
