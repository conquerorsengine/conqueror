#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <string>
#include <unordered_set>
#include <vector>

// Counterparts of Unreal's Place Actors:
// - Environment: Exponential Height Fog, Sky Atmosphere, Volumetric Cloud, Sky Light (replace the Lighting settings while in the scene)
// - Volumes: Kill Z, Pain Causing, Physics, Cull Distance
// - Radial Force, Arrow, Note, Target Point
namespace Conqueror
{
    class Scene;
    struct SceneEnvironment;

    struct ExponentialHeightFogComponent
    {
        float FogDensity = 0.02f;
        float HeightFalloff = 0.2f;           // thinning as it goes up (the height = this object's Y)
        glm::vec3 InscatteringColor{ 0.45f, 0.55f, 0.7f };
        float StartDistance = 0.0f;
        bool VolumetricFog = false;           // light shafts (sun)
        float ScatteringIntensity = 1.0f;
        glm::vec3 Albedo{ 1.0f };
        float ViewDistance = 80.0f;
    };

    struct SkyAtmosphereComponent
    {
        float RayleighScale = 1.0f;
        float MieScale = 1.0f;
        float MieAnisotropy = 0.8f;
        float OzoneScale = 1.0f;
        float SunDiskScale = 1.0f;
        float Intensity = 1.0f;
        glm::vec3 GroundAlbedo{ 0.12f };
    };

    struct VolumetricCloudComponent
    {
        float Coverage = 0.45f;
        float Density = 1.0f;
        float LayerBottomAltitude = 1500.0f;  // m
        float LayerHeight = 1800.0f;          // m
        float Scale = 1.0f;
        float WindSpeed = 12.0f;              // m/s
        float WindDirection = 30.0f;          // degrees
        glm::vec3 Color{ 1.0f };
    };

    struct SkyLightComponent
    {
        float Intensity = 1.0f;               // ambient (diffuse) light
        float ReflectionIntensity = 1.0f;     // reflections
    };

    struct KillZVolumeComponent
    {
        glm::vec3 Size{ 200.0f, 10.0f, 200.0f };   // local box (multiplied by the scale)
    };

    struct PainCausingVolumeComponent
    {
        glm::vec3 Size{ 4.0f };
        bool PainCausing = true;
        float DamagePerSec = 10.0f;
        float PainInterval = 1.0f;            // s
        std::string DamageType = "Pain";
        float Timer = 0.0f;                   // runtime
    };

    struct PhysicsVolumeComponent
    {
        glm::vec3 Size{ 4.0f };
        float FluidFriction = 0.3f;           // the velocity of the bodies inside decreases by this share per second
        float TerminalVelocity = 40.0f;       // m/s
        bool WaterVolume = false;             // scripts ask with IsInWaterVolume; also a buoyancy force
        float Buoyancy = 0.0f;                // m/s² upward (WaterVolume)
    };

    struct CullDistanceVolumeComponent
    {
        glm::vec3 Size{ 100.0f, 50.0f, 100.0f };
        // (object size m, maximum draw distance m); a distance of 0 = never hide
        std::vector<glm::vec2> CullDistances{ { 1.0f, 40.0f }, { 4.0f, 120.0f }, { 10.0f, 300.0f } };
    };

    enum class RadialFalloff : int { Constant = 0, Linear };

    struct RadialForceComponent
    {
        float Radius = 5.0f;
        RadialFalloff Falloff = RadialFalloff::Constant;
        float ImpulseStrength = 10.0f;        // FireImpulse: N·s (m/s if Impulse Vel Change is on)
        bool ImpulseVelChange = false;
        float ForceStrength = 0.0f;           // continuous force (N); 0 = none
        bool FireOnStart = false;
        bool FireRequested = false;           // script / Inspector button
    };

    struct ArrowComponent
    {
        glm::vec4 Color{ 1.0f, 0.2f, 0.2f, 1.0f };
        float Size = 1.0f;
    };

    struct NoteComponent
    {
        std::string Text = "Note";
    };

    struct TargetPointComponent
    {
        float Size = 0.5f;
    };

    namespace WorldActors
    {
        // The environment components replace the Lighting settings (every frame before drawing)
        CQ_API void ApplyEnvironment(const Scene& scene, SceneEnvironment& env);
        // Volumes and forces (in the game, before the physics)
        CQ_API void BeginPlay(Scene& scene);
        CQ_API void Update(Scene& scene, float dt);
        // Every fixed physics step: Physics Volume and the continuous radial force
        CQ_API void FixedUpdate(Scene& scene, float dt);
        // Cull Distance Volume: small static objects far from the camera
        CQ_API void ComputeCullHidden(Scene& scene, const glm::vec3& cameraPosition, std::unordered_set<uint32_t>& hidden);
        // Scripts: is a point in the water volume of a Physics Volume
        CQ_API bool IsInWaterVolume(Scene& scene, const glm::vec3& point);
        CQ_API void FireImpulse(Scene& scene, uint32_t entity);
        // Editor drawings (arrow, target point, note, volume boxes)
        CQ_API void DrawEditorGizmos(Scene& scene, const std::vector<uint32_t>& selection);
    }

    void RegisterWorldActorComponents();
}
