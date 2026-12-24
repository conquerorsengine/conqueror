#pragma once

#include <map>
#include "Scripting/ScriptTypes.h"

#include "Terrain/TerrainComponent.h"
#include "Particles/ParticleSystem.h"
#include "UI/UIComponents.h"

#include "SceneCamera.h"
#include "Core/Base/Base.h"
#include "Core/Animation/AnimationController.h"
#include "Core/Animation/Animator.h"
#include "../AISystem/Components/NavComponents.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <entt/entt.hpp>
#include <string>
#include <memory>
#include <functional>
#include <vector>

namespace Conqueror
{
    class Texture2D;
    class ScriptableEntity;
    class Material;
    class Mesh;
    class EnvironmentMap;

    struct IDComponent
    {
        uint64_t ID;

        IDComponent() = default;
        IDComponent(const IDComponent&) = default;
        IDComponent& operator=(const IDComponent&) = default;
        IDComponent(uint64_t id) : ID(id) {}
    };

    struct TagComponent
    {
        std::string Tag;
        std::string GameTag = "Untagged";
        bool IsStatic = false;
        // Unity StaticEditorFlags (the same bit values): while Static is checked, which systems count the object as static.
        // Occluder Static: hides other objects; Occludee Static: can be hidden when behind (Occlusion Culling > Object)
        static constexpr uint32_t kOccluderStatic = 2u;
        static constexpr uint32_t kOccludeeStatic = 16u;
        static constexpr uint32_t kDefaultStaticFlags = kOccluderStatic | kOccludeeStatic;
        uint32_t StaticFlags = kDefaultStaticFlags;

        TagComponent() = default;
        TagComponent(const TagComponent&) = default;
        TagComponent& operator=(const TagComponent&) = default;
        TagComponent(const std::string& tag) : Tag(tag) {}
    };

    // Unity-style GameObject activeness: a closed object is drawn by neither
    // Viewport nor game camera, and casts no shadow. Absent component = visible.
    struct ActiveComponent
    {
        bool Active = true;

        ActiveComponent() = default;
        ActiveComponent(const ActiveComponent&) = default;
        ActiveComponent& operator=(const ActiveComponent&) = default;
        ActiveComponent(bool active) : Active(active) {}
    };

    struct TransformComponent
    {
        glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
        glm::vec3 Rotation = { 0.0f, 0.0f, 0.0f };
        glm::vec3 Scale = { 1.0f, 1.0f, 1.0f };
        
        glm::mat4 WorldTransform = glm::mat4(1.0f); // the world transform computed by the Hierarchy

        TransformComponent() = default;
        TransformComponent(const TransformComponent&) = default;
        TransformComponent& operator=(const TransformComponent&) = default;
        TransformComponent(const glm::vec3& position) : Position(position) {}

        glm::mat4 GetTransform() const
        {
            glm::mat4 rotation = glm::toMat4(glm::quat(Rotation));

            return glm::translate(glm::mat4(1.0f), Position)
                * rotation
                * glm::scale(glm::mat4(1.0f), Scale);
        }
    };

    enum class SpriteDrawMode : int { Simple = 0, Sliced, Tiled };

    // Interaction with a Sprite Mask (Unity SpriteRenderer.maskInteraction)
    enum class SpriteMaskInteraction : int { None = 0, VisibleInsideMask, VisibleOutsideMask };

    struct SpriteRendererComponent
    {
        glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
        std::shared_ptr<Texture2D> Texture;
        float TilingFactor = 1.0f;

        // Sprite sheet (Sprite Editor) — the whole texture is used if empty
        std::string SpriteName;
        // Without a SpriteName: a custom sub-rectangle (pixels, bottom-left origin). z==0 => the
        // whole texture
        glm::vec4 Rect{ 0.0f };
        glm::vec2 Pivot{ 0.5f, 0.5f };
        glm::vec4 Border{ 0.0f };          // 9-slice (pixels): left, bottom, right, top
        float PixelsPerUnit = 100.0f;      // if there is no sheet
        bool FlipX = false;
        bool FlipY = false;
        SpriteDrawMode DrawMode = SpriteDrawMode::Simple;
        glm::vec2 Size{ 1.0f, 1.0f };      // The world size in Sliced/Tiled mode
        SpriteMaskInteraction MaskInteraction = SpriteMaskInteraction::None;

        // Each sprite's own render resources
        std::shared_ptr<class VertexArray> VertexArray;
        std::shared_ptr<class VertexBuffer> VertexBuffer;
        std::shared_ptr<class IndexBuffer> IndexBuffer;
        bool RenderResourcesInitialized = false;

        SpriteRendererComponent() = default;
        SpriteRendererComponent(const SpriteRendererComponent&) = default;
        SpriteRendererComponent& operator=(const SpriteRendererComponent&) = default;
        SpriteRendererComponent(const glm::vec4& color) : Color(color) {}
    };

    enum class MeshType : int { Cube = 0, Sphere, Plane, Cylinder };

    // Mesh Renderer (as in Unity): a mesh + a material slot + lighting. The colour, texture, metallic, emission ... are
    // inside the material. The "Color", "Texture" ... fields of scripts / tweens write into the material
    // (MeshRendererMaterial.h, Unity renderer.material): when a shared material is written to, an "(Instance)" copy
    // comes up for this object.
    struct MeshRendererComponent
    {
        MeshType Type = MeshType::Cube;

        // If a model file (.glb / .gltf / .fbx / .obj) is given in the Mesh field, the model is drawn instead of the
        // primitive mesh (assigning a model's mesh to a Mesh Filter in Unity; a Skinned Mesh Renderer for an animated
        // model). The materials are the model's own materials (with the mapping in the import settings). The old "Model"
        // component was merged here.
        std::string ModelPath;
        std::shared_ptr<struct Model> ModelData;
        // A per-instance colour multiplier (Unity MaterialPropertyBlock): multiplies this object's base colour without
        // changing the shared material (e.g. a different outfit colour for each pedestrian in a crowd)
        glm::vec3 Tint{ 1.0f };
        bool HasModel() const { return ModelData != nullptr; }
        bool IsModel() const { return !ModelPath.empty() || ModelData != nullptr; }

        // Material: the .cqmat asset if MaterialPath is set (shared, in the file); otherwise an instance specific
        // to this object (in the scene)
        std::shared_ptr<Material> MaterialInstance;
        std::string MaterialPath;

        // Lighting
        bool CastShadows = true;
        bool ReceiveShadows = true;
        bool RealtimeGI = false;
        // Lightmap Parameters (.cqlmparams): the default in Lighting Settings if empty
        std::string LightmapParameters;

        // A procedural mesh (not serialised; e.g. produced by Spline Extrude): drawn instead of
        // Type if present
        std::shared_ptr<Mesh> CustomMesh;

        MeshRendererComponent() = default;
        MeshRendererComponent(const MeshRendererComponent&) = default;
        MeshRendererComponent& operator=(const MeshRendererComponent&) = default;
    };

    struct CameraComponent
    {
        // Unity "Background Type": Auto = the sky in perspective, a solid colour in orthographic (the Unity 3D/2D template
        // defaults)
        enum class BackgroundMode : int { Auto = 0, Skybox, SolidColor };

        SceneCamera Camera;
        bool Primary = true;
        bool FixedAspectRatio = false;
        BackgroundMode Background = BackgroundMode::Auto;
        glm::vec4 BackgroundColor = { 0.192f, 0.302f, 0.475f, 1.0f };   // The Unity default (49, 77, 121), sRGB

        CameraComponent() = default;
        CameraComponent(const CameraComponent&) = default;
        CameraComponent& operator=(const CameraComponent&) = default;
    };

    struct RigidBody2DComponent
    {
        enum class BodyType { Static = 0, Dynamic, Kinematic };
        BodyType Type = BodyType::Dynamic;
        bool FixedRotation = false;
        bool UseAutoMass = false;          // mass from the collider densities
        float Mass = 1.0f;
        float LinearDrag = 0.0f;
        float AngularDrag = 0.05f;
        float GravityScale = 1.0f;
        bool Interpolate = true;
        bool ContinuousCollision = false;  // fast objects (bullets)
        bool AllowSleep = true;
        // Physics Material 2D (.cqphysmat2d): applied to colliders without their own material (Unity Rigidbody2D.sharedMaterial)
        std::string PhysicsMaterial;

        void* RuntimeBody = nullptr;

        RigidBody2DComponent() = default;
        RigidBody2DComponent(const RigidBody2DComponent&) = default;
        RigidBody2DComponent& operator=(const RigidBody2DComponent&) = default;
    };

    struct BoxCollider2DComponent
    {
        glm::vec2 Offset = { 0.0f, 0.0f };
        glm::vec2 Size = { 1.0f, 1.0f };   // full size (as in Unity)
        bool IsTrigger = false;
        float EdgeRadius = 0.0f;

        float Density = 1.0f;
        float Friction = 0.5f;
        float Restitution = 0.0f;
        float RestitutionThreshold = 0.5f;
        std::string PhysicsMaterial;      // .cqphysmat2d (empty = the Rigidbody 2D material or the values above)

        void* RuntimeFixture = nullptr;

        BoxCollider2DComponent() = default;
        BoxCollider2DComponent(const BoxCollider2DComponent&) = default;
        BoxCollider2DComponent& operator=(const BoxCollider2DComponent&) = default;
    };

    struct CircleCollider2DComponent
    {
        glm::vec2 Offset = { 0.0f, 0.0f };
        float Radius = 0.5f;
        bool IsTrigger = false;

        float Density = 1.0f;
        float Friction = 0.5f;
        float Restitution = 0.0f;
        float RestitutionThreshold = 0.5f;
        std::string PhysicsMaterial;      // .cqphysmat2d (empty = the Rigidbody 2D material or the values above)

        void* RuntimeFixture = nullptr;

        CircleCollider2DComponent() = default;
        CircleCollider2DComponent(const CircleCollider2DComponent&) = default;
        CircleCollider2DComponent& operator=(const CircleCollider2DComponent&) = default;
    };

    // 3D Physics Components
    struct RigidbodyComponent
    {
        enum class BodyType { Static = 0, Dynamic, Kinematic };
        enum class CollisionDetectionMode { Discrete = 0, Continuous };
        BodyType Type = BodyType::Dynamic;

        float Mass = 1.0f;
        float LinearDrag = 0.05f;
        float AngularDrag = 0.05f;
        float GravityScale = 1.0f;
        bool UseGravity = true;
        bool FreezeRotation = false;          // old: all rotation axes
        bool FreezePositionX = false, FreezePositionY = false, FreezePositionZ = false;
        bool FreezeRotationX = false, FreezeRotationY = false, FreezeRotationZ = false;
        bool Interpolate = true;              // smooth the visual transform between the fixed steps
        CollisionDetectionMode CollisionDetection = CollisionDetectionMode::Discrete;
        float MaxAngularVelocity = 50.0f;     // rad/s
        bool AllowSleep = true;

        float Friction = 0.5f;
        float Restitution = 0.0f;

        void* RuntimeBody = nullptr;

        RigidbodyComponent() = default;
        RigidbodyComponent(const RigidbodyComponent&) = default;
        RigidbodyComponent& operator=(const RigidbodyComponent&) = default;
    };

    struct BoxColliderComponent
    {
        glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
        glm::vec3 Size = { 1.0f, 1.0f, 1.0f };
        bool IsTrigger = false;
        std::string PhysicsMaterial;          // .cqphysmat (friction / bounce); the Rigidbody values if empty

        BoxColliderComponent() = default;
        BoxColliderComponent(const BoxColliderComponent&) = default;
        BoxColliderComponent& operator=(const BoxColliderComponent&) = default;
    };

    struct SphereColliderComponent
    {
        glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
        float Radius = 0.5f;
        bool IsTrigger = false;
        std::string PhysicsMaterial;          // .cqphysmat (friction / bounce); the Rigidbody values if empty

        SphereColliderComponent() = default;
        SphereColliderComponent(const SphereColliderComponent&) = default;
        SphereColliderComponent& operator=(const SphereColliderComponent&) = default;
    };

    struct CapsuleColliderComponent
    {
        glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
        float Radius = 0.5f;
        float Height = 2.0f;
        int Direction = 1;                    // 0 = X, 1 = Y, 2 = Z axis
        bool IsTrigger = false;
        std::string PhysicsMaterial;          // .cqphysmat (friction / bounce); the Rigidbody values if empty

        CapsuleColliderComponent() = default;
        CapsuleColliderComponent(const CapsuleColliderComponent&) = default;
        CapsuleColliderComponent& operator=(const CapsuleColliderComponent&) = default;
    };

    struct MeshColliderComponent
    {
        bool IsConvex = false;
        bool IsTrigger = false;
        std::string PhysicsMaterial;          // .cqphysmat (friction / bounce); the Rigidbody values if empty

        void* RuntimeShape = nullptr;

        MeshColliderComponent() = default;
        MeshColliderComponent(const MeshColliderComponent&) = default;
        MeshColliderComponent& operator=(const MeshColliderComponent&) = default;
    };

    struct LayerComponent
    {
        int32_t Layer = 0;
        int32_t OrderInLayer = 0;

        LayerComponent() = default;
        LayerComponent(const LayerComponent&) = default;
        LayerComponent& operator=(const LayerComponent&) = default;
        LayerComponent(int32_t layer, int32_t order = 0) : Layer(layer), OrderInLayer(order) {}
    };

    // The horizontal alignment of the lines relative to the entity's position (Unity TextMesh
    // anchor / alignment)
    enum class TextAlignment : int { Left = 0, Center, Right };

    struct TextRendererComponent
    {
        std::string Text = "Text";
        glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
        float FontSize = 1.0f;
        TextAlignment Alignment = TextAlignment::Left;
        bool AutoTranslate = true;   // If Text is a translation key, its translation in the active language is drawn (Project Settings > Localization)
        // TODO: Font reference

        TextRendererComponent() = default;
        TextRendererComponent(const TextRendererComponent&) = default;
        TextRendererComponent& operator=(const TextRendererComponent&) = default;
        TextRendererComponent(const std::string& text) : Text(text) {}
    };

    struct ButtonComponent
    {
        enum class State { Normal = 0, Hover, Pressed, Disabled, Highlighted };
        enum class NavigationMode { None = 0, Horizontal, Vertical, Automatic, Explicit };
        
        // State
        State CurrentState = State::Normal;
        bool Interactable = true;
        bool IsHovered = false;
        bool IsPressed = false;
        bool IsHighlighted = false; // Set manually (the selected button, the default button, etc.)
        bool IsBlockedByDepth = false; // the state of being blocked by the depth test

        // Navigation
        NavigationMode Navigation = NavigationMode::Automatic;
        entt::entity NavigateUp = entt::null;    // Entity handle (for Explicit mode)
        entt::entity NavigateDown = entt::null;  // Entity handle (for Explicit mode)
        entt::entity NavigateLeft = entt::null;  // Entity handle (for Explicit mode)
        entt::entity NavigateRight = entt::null; // Entity handle (for Explicit mode)

        // Show / hide the colour details
        bool ShowColorDetails = false;

        // Background Colors
        glm::vec4 BackgroundNormalColor{ 0.7f, 0.7f, 0.7f, 1.0f };
        glm::vec4 BackgroundHoverColor{ 0.5f, 0.5f, 0.5f, 1.0f };
        glm::vec4 BackgroundPressedColor{ 0.3f, 0.3f, 0.3f, 1.0f };
        glm::vec4 BackgroundDisabledColor{ 0.2f, 0.2f, 0.2f, 0.5f };
        glm::vec4 BackgroundHighlightedColor{ 1.0f, 0.78f, 0.2f, 1.0f };

        // Text Colors
        glm::vec4 TextNormalColor{ 1.0f, 1.0f, 1.0f, 1.0f };
        glm::vec4 TextHoverColor{ 1.0f, 1.0f, 0.9f, 1.0f };
        glm::vec4 TextPressedColor{ 0.8f, 0.8f, 0.8f, 1.0f };
        glm::vec4 TextDisabledColor{ 0.5f, 0.5f, 0.5f, 0.5f };
        glm::vec4 TextHighlightedColor{ 1.0f, 1.0f, 0.4f, 1.0f };

        // Transition (smooth color change)
        glm::vec4 CurrentBackgroundColor{ 0.7f, 0.7f, 0.7f, 1.0f };
        glm::vec4 CurrentTextColor{ 1.0f, 1.0f, 1.0f, 1.0f };
        float ColorMultiplier = 1.0f; // 1.0 - 5.0
        float TransitionSpeed = 10.0f;

        // 9-Slice
        bool Use9Slice = false;
        float BorderSize = 10.0f;

        // Callback
        std::function<void()> OnClick;

        ButtonComponent() = default;
        ButtonComponent(const ButtonComponent&) = default;
        ButtonComponent& operator=(const ButtonComponent&) = default;
    };

    struct CanvasComponent
    {
        enum class RenderMode { ScreenSpaceOverlay = 0, ScreenSpaceCamera, WorldSpace };
        
        RenderMode Mode = RenderMode::ScreenSpaceOverlay;
        bool PixelPerfect = false;
        int32_t SortOrder = 0; // The render order between canvases
        
        CanvasComponent() = default;
        CanvasComponent(const CanvasComponent&) = default;
        CanvasComponent& operator=(const CanvasComponent&) = default;
    };

    struct CanvasScalerComponent
    {
        enum class UIScaleMode { ConstantPixelSize = 0, ScaleWithScreenSize, ConstantPhysicalSize };
        
        UIScaleMode ScaleMode = UIScaleMode::ScaleWithScreenSize;
        float ScaleFactor = 1.0f;
        float ReferencePixelsPerUnit = 100.0f;
        glm::vec2 ReferenceResolution{ 1920.0f, 1080.0f };
        float MatchWidthOrHeight = 0.5f;       // 0 width, 1 height
        
        CanvasScalerComponent() = default;
        CanvasScalerComponent(const CanvasScalerComponent&) = default;
        CanvasScalerComponent& operator=(const CanvasScalerComponent&) = default;
    };

    struct GraphicRaycasterComponent
    {
        enum class BlockingObjects { None = 0, TwoD, ThreeD, All };
        
        bool IgnoreReversedGraphics = true;
        BlockingObjects Blocking = BlockingObjects::None;
        uint32_t BlockingMask = 0xFFFFFFFF;
        
        GraphicRaycasterComponent() = default;
        GraphicRaycasterComponent(const GraphicRaycasterComponent&) = default;
        GraphicRaycasterComponent& operator=(const GraphicRaycasterComponent&) = default;
    };


    struct AnimatorComponent
    {
        bool Playing = true;
        float Speed = 1.f;
        int ActiveClipIndex = 0;
        float CurrentTime = 0.f;
        std::string MultiplierParameter;
        std::string MotionTimeParameter;
        std::vector<glm::mat4> BoneMatricesGPU;
        Pose FinalPose;                   // the last frame's local node pose (the ragdoll start, tools)
        // Timeline transition (overlapping clips on an Animation track): the second clip, its time and weight (0 =
        // none)
        int BlendClipIndex = -1;
        float BlendClipTime = 0.f;
        float BlendWeight = 0.f;

        AnimatorComponent() = default;
        AnimatorComponent(const AnimatorComponent&) = default;
        AnimatorComponent& operator=(const AnimatorComponent&) = default;
    };

    struct AnimParameterRuntimeValue
    {
        std::string Name;
        AnimParameterType Type = AnimParameterType::Float;
        float FloatValue = 0.f;
        bool BoolValue = false;
        int IntValue = 0;
    };

    struct AnimationComponent
    {
        std::string ControllerFilePath;
        std::shared_ptr<AnimationController> Controller;

        float Speed = 1.f;
        bool PlayOnAwake = true;
        bool Playing = false;

        int ActiveLayerIndex = 0;
        std::string CurrentStateName;
        std::string nextStateName;
        float TransitionProgress = 0.f;
        float TransitionDuration = 0.f;
        bool IsTransitioning = false;

        float CurrentTime = 0.f;
        std::vector<AnimParameterRuntimeValue> Parameters;
        std::vector<glm::mat4> BoneMatricesGPU;

        // The per-layer runtime state (managed by AnimationStateMachine)
        std::vector<AnimLayerRuntime> LayerRuntime;
        bool ApplyRootMotion = false;
        int CullingMode = 0;              // 0 Always Animate, 1 Cull Update Transforms, 2 Cull Completely
        const AnimationController* RuntimeController = nullptr; // the state resets when it changes

        // Montage (AnimMontagePlay) + the notify / montage events produced this frame (Scene dispatches
        // them to the scripts)
        AnimMontageInstance Montage;
        std::vector<AnimNotifyEvent> PendingNotifies;
        uint32_t NotifyCount = 0;         // the total notifies fired (debugging / tests)
        Pose FinalPose;                   // the last frame's local node pose (the ragdoll start, tools)

        AnimationComponent() = default;
        AnimationComponent(const AnimationComponent&) = default;
        AnimationComponent& operator=(const AnimationComponent&) = default;
    };

    enum class LightMode { Realtime = 0, Mixed = 1, Baked = 2 };

    // Light Components
    struct DirectionalLightComponent
    {
        glm::vec3 Direction = glm::vec3(0.0f, -1.0f, 0.0f);
        glm::vec3 Color = glm::vec3(1.0f, 1.0f, 1.0f);
        float Intensity = 1.0f;
        bool CastShadows = true;
        LightMode Mode = LightMode::Realtime;

        DirectionalLightComponent() = default;
        DirectionalLightComponent(const DirectionalLightComponent&) = default;
        DirectionalLightComponent& operator=(const DirectionalLightComponent&) = default;
    };

    struct PointLightComponent
    {
        glm::vec3 Color = glm::vec3(1.0f, 1.0f, 1.0f);
        float Intensity = 1.0f;
        float Range = 10.0f;
        
        // Attenuation (falloff with distance)
        float Constant = 1.0f;
        float Linear = 0.09f;
        float Quadratic = 0.032f;
        
        bool CastShadows = false;
        LightMode Mode = LightMode::Realtime;

        PointLightComponent() = default;
        PointLightComponent(const PointLightComponent&) = default;
        PointLightComponent& operator=(const PointLightComponent&) = default;
    };

    struct SpotLightComponent
    {
        glm::vec3 Direction = glm::vec3(0.0f, -1.0f, 0.0f);
        glm::vec3 Color = glm::vec3(1.0f, 1.0f, 1.0f);
        float Intensity = 1.0f;
        float Range = 10.0f;
        
        // Spot angles (degrees)
        float InnerConeAngle = 12.5f;
        float OuterConeAngle = 17.5f;
        
        // Attenuation
        float Constant = 1.0f;
        float Linear = 0.09f;
        float Quadratic = 0.032f;
        
        bool CastShadows = false;
        LightMode Mode = LightMode::Realtime;

        SpotLightComponent() = default;
        SpotLightComponent(const SpotLightComponent&) = default;
        SpotLightComponent& operator=(const SpotLightComponent&) = default;
    };

    // Reflection Probe Component
    struct ReflectionProbeComponent
    {
        glm::vec3 BoxOffset = glm::vec3(-1.0f, -1.0f, -1.0f);
        glm::vec3 BoxSize = glm::vec3(1.0f, 1.0f, 1.0f);
        uint32_t Resolution = 128;
        float Intensity = 1.0f;
        int Bounces = 1;
        bool RealtimeUpdate = false;

        // Captured cubemap path
        std::string CubemapPath;

        // Box blend distance (a soft transition to the sky at the edges)
        float BlendDistance = 1.0f;
        float UpdateInterval = 0.5f; // if RealtimeUpdate is on (seconds)

        // Runtime (not serialised)
        std::shared_ptr<EnvironmentMap> Captured;
        bool NeedsCapture = true;
        float TimeSinceCapture = 0.0f;

        ReflectionProbeComponent() = default;
        ReflectionProbeComponent(const ReflectionProbeComponent&) = default;
        ReflectionProbeComponent& operator=(const ReflectionProbeComponent&) = default;
    };

    // Adaptive Probe Volume Component
    struct AdaptiveProbeVolumeComponent
    {
        glm::vec3 ProbeOffset = glm::vec3(0.0f);
        float MinSpacing = 1.0f;
        float MaxSpacing = 9.0f;
        int BakingMode = 0; // 0 = Single Scene, 1 = Multi Scene

        // Probe invalidity settings
        bool Dilation = false;
        bool VirtualOffset = true;
        float ValidityThreshold = 0.75f;
        float SearchDistanceMultiplier = 0.2f;
        float GeometryBias = 0.01f;
        float RayOriginBias = -0.001f;

        AdaptiveProbeVolumeComponent() = default;
        AdaptiveProbeVolumeComponent(const AdaptiveProbeVolumeComponent&) = default;
        AdaptiveProbeVolumeComponent& operator=(const AdaptiveProbeVolumeComponent&) = default;
    };

    struct NativeScriptData
    {
        ScriptableEntity* Instance = nullptr;
        std::string ModuleName; // DLL name (e.g. "libPlayerScript")
        std::string ClassName;  // Script class name (e.g. "PlayerController")
        std::string ScriptPath; // DLL file path (e.g. "/path/to/libPlayerScript.so")

        // Script life cycle management
        std::function<ScriptableEntity*()> InstantiateScript;
        std::function<void(NativeScriptData*)> DestroyScript;
        // Defined in Scene.cpp, where ScriptableEntity is a complete class: a delete here, with only its forward declaration known, would not run the
        // script's destructor
        CQ_API static void DeleteInstance(NativeScriptData* script);

        template<typename T>
        void Bind()
        {
            InstantiateScript = []() { return static_cast<ScriptableEntity*>(new T()); };
            DestroyScript = &NativeScriptData::DeleteInstance;
        }
    };

    struct NativeScriptComponent
    {
        std::vector<NativeScriptData> Scripts;

        NativeScriptComponent() = default;
        NativeScriptComponent(const NativeScriptComponent&) = default;
        NativeScriptComponent& operator=(const NativeScriptComponent&) = default;
    };

    // A script field value edited from the inspector (saved with the scene)
    using ScriptFieldOverride = Scripting::ScriptValue;

    struct ConquerorScriptData
    {
        std::string ScriptPath;
        std::string ClassName;
        std::map<std::string, ScriptFieldOverride> FieldOverrides;
        
        // Runtime: the language's instance handle and the Scripting::ScriptRuntime managing it
        void* Instance = nullptr;
        void* Runtime = nullptr;
        bool bLoaded = false;
    };

    struct ConquerorScriptComponent
    {
        std::vector<ConquerorScriptData> Scripts;

        ConquerorScriptComponent() = default;
        ConquerorScriptComponent(const ConquerorScriptComponent&) = default;
        ConquerorScriptComponent& operator=(const ConquerorScriptComponent&) = default;
    };

    // Audio Graph definitions
    enum class AudioGraphNodeType
    {
        Source, Master, LowPass, HighPass, Echo, Reverb, Chorus, Distortion, Gain, Pan
    };

    struct AudioGraphNode
    {
        int ID;
        AudioGraphNodeType Type;
        glm::vec2 EditorPosition;
        bool Bypassed = false;

        AudioGraphNode(int id, AudioGraphNodeType type, const glm::vec2& pos = {0.0f, 0.0f})
            : ID(id), Type(type), EditorPosition(pos) {}
    };

    struct AudioGraphLink
    {
        int ID;
        int FromNodeID;
        int ToNodeID;

        AudioGraphLink(int id, int from, int to)
            : ID(id), FromNodeID(from), ToNodeID(to) {}
    };

    // Audio Components
    struct AudioSourceComponent
    {
        std::string FilePath;
        bool PlayOnAwake = false;
        bool Loop = false;
        bool Mute = false;
        
        float Volume = 1.0f;      // 0.0 - 1.0
        float Pitch = 1.0f;       // 0.5 - 2.0
        float Pan = 0.0f;         // -1.0 (left) - 1.0 (right)
        
        // 3D sound settings
        bool Is3D = true;
        float MinDistance = 1.0f;  // The distance at which the sound is at full volume
        float MaxDistance = 100.0f; // The distance at which the sound becomes inaudible
        float DopplerLevel = 1.0f; // Doppler effect strength
        
        // Attenuation model
        enum class AttenuationModel { None = 0, Inverse, Linear, Exponential };
        AttenuationModel Attenuation = AttenuationModel::Inverse;
        float RolloffFactor = 1.0f;
        
        // Mixer output (the AudioMixer group name)
        std::string OutputGroup = "Master";

        // Runtime data
        std::string LoadedPath;           // runtime: the path of the loaded clip (reloaded when Clip changes)
        void* RuntimeSound = nullptr;
        // Audio Random Container (Clip = .cqaudiorandom): the chosen clip's volume / pitch multiplier, automatic
        // triggering
        float ContainerVolume = 1.0f, ContainerPitch = 1.0f;
        bool ContainerRequest = false;    // choose and play a new clip on the next frame
        float ContainerTimer = 0.0f, ContainerInterval = 0.0f;
        int ContainerPlays = 0;
        std::string ContainerClip;        // the currently chosen clip
        bool IsPlaying = false;
        uint32_t RoutingGeneration = 0;
        
        // Node Graph Data
        std::vector<AudioGraphNode> GraphNodes;
        std::vector<AudioGraphLink> GraphLinks;
        int NextGraphNodeID = 1;
        int NextGraphLinkID = 1;
        bool GraphInitialized = false;
        bool NeedsReconnection = false;
        
        AudioSourceComponent() = default;
        AudioSourceComponent(const AudioSourceComponent&) = default;
        AudioSourceComponent& operator=(const AudioSourceComponent&) = default;
    };

    struct AudioListenerComponent
    {
        // There must be only one active listener
        bool IsActive = true;
        
        AudioListenerComponent() = default;
        AudioListenerComponent(const AudioListenerComponent&) = default;
        AudioListenerComponent& operator=(const AudioListenerComponent&) = default;
    };

    // Audio Filter Components
    struct AudioChorusFilterComponent
    {
        bool Enabled = true;
        float WetMix = 0.5f;      // 0.0 - 1.0
        float DryMix = 0.5f;      // 0.0 - 1.0
        float Delay = 40.0f;      // ms
        float Depth = 0.03f;      // 0.0 - 1.0
        float Rate = 0.8f;        // Hz
        
        void* RuntimeFilter = nullptr;
        
        AudioChorusFilterComponent() = default;
        AudioChorusFilterComponent(const AudioChorusFilterComponent&) = default;
        AudioChorusFilterComponent& operator=(const AudioChorusFilterComponent&) = default;
    };

    struct AudioDistortionFilterComponent
    {
        bool Enabled = true;
        float Level = 0.5f;       // 0.0 - 1.0
        
        void* RuntimeFilter = nullptr;
        
        AudioDistortionFilterComponent() = default;
        AudioDistortionFilterComponent(const AudioDistortionFilterComponent&) = default;
        AudioDistortionFilterComponent& operator=(const AudioDistortionFilterComponent&) = default;
    };

    struct AudioEchoFilterComponent
    {
        bool Enabled = true;
        float Delay = 500.0f;     // ms
        float Decay = 0.5f;       // 0.0 - 1.0
        float WetMix = 1.0f;      // 0.0 - 1.0
        float DryMix = 1.0f;      // 0.0 - 1.0
        
        void* RuntimeFilter = nullptr;
        
        AudioEchoFilterComponent() = default;
        AudioEchoFilterComponent(const AudioEchoFilterComponent&) = default;
        AudioEchoFilterComponent& operator=(const AudioEchoFilterComponent&) = default;
    };

    struct AudioHighPassFilterComponent
    {
        bool Enabled = true;
        float CutoffFrequency = 5000.0f; // Hz
        float Resonance = 1.0f;          // Q factor
        
        void* RuntimeFilter = nullptr;
        
        AudioHighPassFilterComponent() = default;
        AudioHighPassFilterComponent(const AudioHighPassFilterComponent&) = default;
        AudioHighPassFilterComponent& operator=(const AudioHighPassFilterComponent&) = default;
    };

    struct AudioLowPassFilterComponent
    {
        bool Enabled = true;
        float CutoffFrequency = 5000.0f; // Hz
        float Resonance = 1.0f;          // Q factor
        
        void* RuntimeFilter = nullptr;
        
        AudioLowPassFilterComponent() = default;
        AudioLowPassFilterComponent(const AudioLowPassFilterComponent&) = default;
        AudioLowPassFilterComponent& operator=(const AudioLowPassFilterComponent&) = default;
    };

    struct AudioReverbFilterComponent
    {
        bool Enabled = true;
        float DryLevel = 0.0f;           // dB
        float Room = -1000.0f;           // dB
        float RoomHF = -100.0f;          // dB
        float DecayTime = 1.49f;         // seconds
        float DecayHFRatio = 0.83f;
        float ReflectionsLevel = -2602.0f; // dB
        float ReflectionsDelay = 0.007f;   // seconds
        float ReverbLevel = 200.0f;        // dB
        float ReverbDelay = 0.011f;        // seconds
        float Diffusion = 100.0f;          // %
        float Density = 100.0f;            // %
        float HFReference = 5000.0f;       // Hz
        
        void* RuntimeFilter = nullptr;
        
        AudioReverbFilterComponent() = default;
        AudioReverbFilterComponent(const AudioReverbFilterComponent&) = default;
        AudioReverbFilterComponent& operator=(const AudioReverbFilterComponent&) = default;
    };

    struct AudioReverbZoneComponent
    {
        bool Enabled = true;
        float MinDistance = 10.0f;
        float MaxDistance = 15.0f;
        
        // Reverb preset
        enum class ReverbPreset { 
            Generic = 0, PaddedCell, Room, Bathroom, LivingRoom, 
            StoneRoom, Auditorium, ConcertHall, Cave, Arena, 
            Hangar, CarpetedHallway, Hallway, StoneCorridor, 
            Alley, Forest, City, Mountains, Quarry, Plain, 
            ParkingLot, SewerPipe, Underwater, Custom 
        };
        ReverbPreset Preset = ReverbPreset::Generic;
        
        AudioReverbZoneComponent() = default;
        AudioReverbZoneComponent(const AudioReverbZoneComponent&) = default;
        AudioReverbZoneComponent& operator=(const AudioReverbZoneComponent&) = default;
    };

    struct AudioGainComponent
    {
        bool Enabled = true;
        float Gain = 1.0f;
        void* RuntimeFilter = nullptr;
        AudioGainComponent() = default;
        AudioGainComponent(const AudioGainComponent&) = default;
        AudioGainComponent& operator=(const AudioGainComponent&) = default;
    };

    struct AudioPanComponent
    {
        bool Enabled = true;
        float Pan = 0.0f; // -1.0 to 1.0
        void* RuntimeFilter = nullptr;
        AudioPanComponent() = default;
        AudioPanComponent(const AudioPanComponent&) = default;
        AudioPanComponent& operator=(const AudioPanComponent&) = default;
    };
}

#include "Scene/PhysicsComponents.h"
#include "Scene/GameplayComponents.h"
#include "Grid/GridComponents.h"
