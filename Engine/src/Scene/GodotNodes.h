#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <memory>
#include <string>
#include <vector>

// Godot node equivalents:
//  - Remote Transform: pushes its own transform to another object (following outside the hierarchy; RemoteTransform3D/2D)
//  - Ray Cast: a persistent ray updated every frame (IsColliding / point / normal / the hit object; RayCast3D/2D)
//  - Visible On Screen Notifier: a signal and OnBecameVisible/Invisible when it enters / leaves the main camera's view
//  - Parallax 2D: scrolls the layer scaled as the camera moves, automatic scrolling and infinite repeat (Parallax2D)
//  - Timer: counts down, the "timeout" signal and OnTimeout when done; restarts if not one-shot (Timer)
//  - Shape Cast: sweeps a shape (sphere / box / capsule) toward the target, lists the hits from near to far (ShapeCast3D/2D)
//  - Visible On Screen Enabler: stops the target's processing while it is off screen (VisibleOnScreenEnabler3D/2D)
//  - Character Body 2D: a kinematic 2D character, move_and_slide (sliding along surfaces, slopes, snapping to the ground; CharacterBody2D)
namespace Conqueror
{
    class Scene;

    struct RemoteTransformComponent
    {
        uint64_t Target = 0;
        bool UseGlobalCoordinates = true;
        bool UpdatePosition = true;
        bool UpdateRotation = true;
        bool UpdateScale = true;
    };

    enum class RayCastSpace : int { Physics3D = 0, Physics2D };

    struct RayCastComponent
    {
        bool Enabled = true;
        RayCastSpace Space = RayCastSpace::Physics3D;
        glm::vec3 TargetPosition{ 0.0f, -1.0f, 0.0f };   // local end point (the ray goes from the root to here)
        uint32_t CollisionMask = 0xFFFFFFFFu;
        bool ExcludeParent = true;                         // ignore its own body / ancestor
        bool HitTriggers = false;

        // Runtime
        bool Colliding = false;
        glm::vec3 CollisionPoint{ 0.0f };
        glm::vec3 CollisionNormal{ 0.0f, 1.0f, 0.0f };
        float Distance = 0.0f;
        uint32_t ColliderEntity = 0xFFFFFFFFu;
        std::string Collider;                              // info: the name of the object hit
    };

    struct VisibleOnScreenNotifierComponent
    {
        bool AutoBounds = true;                            // From the Mesh / Model / Sprite bounds
        glm::vec3 BoundsCenter{ 0.0f };
        glm::vec3 BoundsSize{ 1.0f };

        // Runtime
        bool OnScreen = false;
        bool Initialized = false;
    };

    // Godot VisibleOnScreenEnabler3D / 2D: when the bounds leave the main camera's view, the processing of the target (the parent if
    // empty) stops — the scripts' Update / FixedUpdate, the Animator, particles, Timer (the object keeps being drawn); it continues
    // from where it left off when it comes into view
    struct VisibleOnScreenEnablerComponent
    {
        uint64_t Target = 0;                               // 0: the parent
        bool AutoBounds = true;
        glm::vec3 BoundsCenter{ 0.0f };
        glm::vec3 BoundsSize{ 1.0f };

        // Runtime
        bool OnScreen = false;
        bool Initialized = false;
        uint32_t AppliedTo = 0xFFFFFFFFu;
    };

    struct Parallax2DComponent
    {
        glm::vec2 ScrollScale{ 0.5f, 0.5f };               // 1 = with the world, 0 = stuck to the camera
        glm::vec2 ScrollOffset{ 0.0f };
        glm::vec2 Autoscroll{ 0.0f };                      // units / second
        glm::vec2 RepeatSize{ 0.0f };                      // > 0: the layer repeats next to the camera (the copies must be laid out at this interval)

        // Runtime
        bool HasBase = false;
        glm::vec3 BasePosition{ 0.0f };
        glm::vec2 CameraStart{ 0.0f };
        glm::vec2 AutoOffset{ 0.0f };
    };

    // Godot ShapeCast3D / ShapeCast2D: the shape is swept every frame from the object's position to Target Position (local); the
    // hit objects from near to far (one result per object, at most Max Results). Safe Fraction: the share the shape can travel
    // without touching (0..1)
    enum class ShapeCastShape : int { Sphere = 0, Box, Capsule };

    struct ShapeCastComponent
    {
        bool Enabled = true;
        RayCastSpace Space = RayCastSpace::Physics3D;
        ShapeCastShape Shape = ShapeCastShape::Sphere;
        float Radius = 0.5f;                               // sphere / capsule (2D: circle / capsule)
        glm::vec3 Size{ 1.0f };                            // box (full size)
        float Height = 2.0f;                               // the total capsule length (Y axis)
        glm::vec3 TargetPosition{ 0.0f, -1.0f, 0.0f };
        int MaxResults = 32;
        uint32_t CollisionMask = 0xFFFFFFFFu;
        bool ExcludeParent = true;
        bool HitTriggers = false;

        // Runtime
        struct Result { glm::vec3 Point{ 0.0f }, Normal{ 0.0f, 1.0f, 0.0f }; float Distance = 0.0f; uint32_t Entity = 0xFFFFFFFFu; };
        std::vector<Result> Results;
        bool Colliding = false;
        int CollisionCount = 0;
        float SafeFraction = 1.0f;
        std::string Collider;                              // info: the nearest
    };

    // Godot CharacterBody2D: a kinematic 2D character. A script sets Velocity and calls CharacterBody2DMoveAndSlide: the character
    // comes out of the shapes it overlaps, advances sliding along surfaces for velocity x time, climbs slopes (Floor Max Angle),
    // snaps to the ground going downhill (Floor Snap), and when it hits a wall / ceiling the part of the velocity going into it is
    // removed. The shape from the object's 2D collider (capsule / circle / box). Auto Move: without a script it advances by itself
    // every frame with Velocity + gravity
    enum class CharacterMotionMode : int { Grounded = 0, Floating };

    struct CharacterBody2DComponent
    {
        glm::vec2 Velocity{ 0.0f };                        // units / second (set by the script; clipped by the collisions after move_and_slide)
        CharacterMotionMode MotionMode = CharacterMotionMode::Grounded;
        glm::vec2 UpDirection{ 0.0f, 1.0f };
        float FloorMaxAngle = 45.0f;                       // degrees: a surface steeper than this is a wall
        float FloorSnapLength = 0.1f;                      // units: snapping to the ground down a slope / step
        bool FloorStopOnSlope = true;                      // does not slide down a slope when stopped
        int MaxSlides = 4;
        uint32_t CollisionMask = 0xFFFFFFFFu;
        bool AutoMove = false;                             // without a script: advance with Velocity every frame
        float GravityScale = 1.0f;                         // Auto Move: the project's 2D gravity multiplier (while in the air)

        // Runtime
        bool OnFloor = false, OnWall = false, OnCeiling = false;
        glm::vec2 FloorNormal{ 0.0f, 1.0f };
        glm::vec2 WallNormal{ 0.0f };
        glm::vec2 RealVelocity{ 0.0f };
        int SlideCollisionCount = 0;
    };

    // Godot Timer: counts down Wait Time seconds; when done it emits the "timeout" signal and OnTimeout is called in the
    // object's scripts. If not One Shot it restarts at once. Process Callback: Idle counts every frame, Physics on the fixed
    // physics step
    enum class TimerProcess : int { Idle = 0, Physics };

    struct TimerComponent
    {
        float WaitTime = 1.0f;
        bool OneShot = false;
        bool Autostart = false;
        bool Paused = false;
        bool IgnoreTimeScale = false;      // not affected by the time scale (slow motion / pause)
        TimerProcess ProcessCallback = TimerProcess::Idle;

        // Runtime
        float TimeLeft = 0.0f;
        bool Running = false;
        bool AutostartDone = false;
        int Timeouts = 0;                  // info: how many times it expired in this game
    };

    // Godot ResourcePreloader: a named asset list. Loaded when the game starts (textures to the GPU, sounds to memory, models
    // and prefabs to the cache) and kept in memory while the object lives: no hitch on first use. Scripts get the path by name
    // (get_resource)
    struct ResourcePreloaderComponent
    {
        struct Resource { std::string Name; std::string Path; };
        std::vector<Resource> Resources;
        // Runtime
        bool Loaded = false;
        int LoadedCount = 0;
        std::vector<std::shared_ptr<void>> Held;   // loaded textures / sounds (released with the object)
    };

    // Godot ShaderGlobalsOverride: while active it overrides the values of a Material Parameter Collection (general shader
    // parameters; Unity Shader.SetGlobal*, Unreal MPC); when disabled or deleted the values return to the asset's. Works in the
    // editor too (the scene view changes at once)
    struct ShaderGlobalsOverrideComponent
    {
        struct Entry { std::string Name; bool IsVector = false; glm::vec4 Value{ 0.0f, 0.0f, 0.0f, 1.0f }; };
        std::string Collection;            // .cqmpc
        std::vector<Entry> Entries;
    };

    namespace GodotNodes
    {
        // Resource Preloader: the path by name (empty if none) / names / add / remove (Godot get_resource, get_resource_list,
        // add_resource ...)
        CQ_API std::string PreloaderGet(Scene& scene, uint32_t entity, const std::string& name);
        CQ_API std::vector<std::string> PreloaderNames(Scene& scene, uint32_t entity);
        CQ_API bool PreloaderAdd(Scene& scene, uint32_t entity, const std::string& name, const std::string& path);
        CQ_API bool PreloaderRemove(Scene& scene, uint32_t entity, const std::string& name);
        // When the game stops: this scene's Shader Globals Override values are removed
        CQ_API void ForgetScene(Scene* scene);
        // runtime = game; in the editor only Remote Transform runs
        CQ_API void Update(Scene& scene, float dt, bool runtime);
        // Cast the ray again at once (RayCast.force_raycast_update)
        CQ_API bool ForceRayCast(Scene& scene, uint32_t entity);
        // CharacterBody2D.move_and_slide(): a dt-second move (dt <= 0: this frame's duration); true if it touched a
        // surface
        CQ_API bool MoveAndSlide2D(Scene& scene, uint32_t entity, float dt = -1.0f);
        // Sweep the shape again at once (ShapeCast.force_shapecast_update)
        CQ_API bool ForceShapeCast(Scene& scene, uint32_t entity);
        // The fixed physics step (Process Callback = Physics timers)
        CQ_API void FixedUpdate(Scene& scene, float dt);
        // Godot Autoload (Project Settings > Autoload): when the game starts it creates the prefabs / scripts in the list
        // with the name Name and makes them persistent (they stay when the scene changes); the number created
        CQ_API int InstantiateAutoloads(Scene& scene);
        // The ID of the Autoload / persistent object with the given name (UINT32_MAX if none)
        CQ_API uint32_t GetAutoload(Scene& scene, const std::string& name);
        // Timer.start(time_sec = -1) / stop()
        CQ_API bool TimerStart(Scene& scene, uint32_t entity, float time = -1.0f);
        CQ_API bool TimerStop(Scene& scene, uint32_t entity);
    }

    void RegisterGodotNodeComponents();
}
