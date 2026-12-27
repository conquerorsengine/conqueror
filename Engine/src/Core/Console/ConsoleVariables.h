#pragma once

#include "Core/Base/Base.h"

#include <cmath>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// Unreal-style console variables (CVars) and console commands: "r.Bloom 0", "t.MaxFPS 60", "stat fps", "slomo 0.5".
// r.* variables do NOT CHANGE the scene's saved settings: they are applied during drawing as an override layer valid for
// the session (engine-wide as in Unreal; the scene is not dirtied, not saved).
// When a project opens, <project>/Config/ConsoleVariables.ini is read ("r.Bloom=0" lines).
namespace Conqueror
{
    class Scene;
    struct RenderSettings;
    struct PostProcessSettings;

    enum class CVarType : int { Int = 0, Float, Bool, String };

    struct ConsoleVariable
    {
        std::string Name;
        std::string Description;
        CVarType Type = CVarType::Float;
        std::function<std::string()> Get;                       // the current value (text)
        std::function<bool(const std::string&)> Set;            // set from text (false if invalid)
        std::function<void()> Reset;                            // back to the default (remove the override)
    };

    // Console command: arguments -> output text
    using ConsoleCommandFn = std::function<std::string(const std::vector<std::string>& args)>;

    // r.* override values: NaN / -1 = not overridden (the scene setting applies)
    struct RenderOverrides
    {
        int Shadows = -1, ShadowResolution = -1, ShadowCascades = -1;
        float ShadowDistance = NAN;
        int Fog = -1;
        float FogDensity = NAN;
        int PostProcess = -1, Bloom = -1, SSAO = -1, AntiAliasing = -1, Tonemapper = -1;
        int Upscaler = -1;
        float ScreenPercentage = NAN;   // the upscaler's internal resolution (%), like Unreal's r.ScreenPercentage
        int Vignette = -1, FilmGrain = -1, ChromaticAberration = -1, Sharpen = -1, ColorGrading = -1;
        float BloomIntensity = NAN, Exposure = NAN, Saturation = NAN, Contrast = NAN;
        int SSR = -1, VolumetricFog = -1, VolumetricClouds = -1, DepthOfField = -1, MotionBlur = -1, AutoExposure = -1;
        int SkyAtmosphere = -1, SSGI = -1;
        float SSGIIntensity = NAN;
        int RTGI = -1;                  // Ray Traced GI (Lumen-like) on / off
        float RTGIIntensity = NAN;
        int RTGIRays = -1;
        int RTReflections = -1, RTAO = -1;   // 316: ray-traced reflections / AO
        int SSAOFullRes = -1;                // SSAO at full resolution (Full Resolution)
        int PlainSurfaces = -1;   // 0: every surface is drawn with the whole surface program (Renderer3D::SurfaceShader)
        int TAAMoveRegions = -1;   // 0: TAA runs its whole program over the whole image while the camera moves, 2: a check of the short one (magenta: not the same)
        int ShadowMeshes = -1; // 0: the sun's shadow map draws the meshes themselves
        int ShadowReuse = -1;  // 0: every cascade of the sun's shadow map is drawn in every frame
        int ParallelAnimation = -1; // 0: the characters' poses are worked out one after the other
        int TAAQuiet = -1;     // 0: every frame runs the full TAA program, with the paths of all events
        int GeometryRegions = 1;     // 0: the occlusion, bounce light and reflection passes run over the whole image, also where nothing was drawn (the same picture)
        int SSGIFilterGroups = -1;   // the bounce light's spatial filter: 0 as a pixel shader, 1 in compute groups that share their reads, -1 the faster one here (FasterOf)
        int TAARegions = -1;   // 0: TAA runs its whole program over the whole image (1: only in the regions a moving object reaches, 2: checks the short one against it)
        int TAADebug = -1;   // 1: the TAA debug view (each pixel's history path in colour)
        int SeparateTranslucency = -1;   // 397: particles laid over TAA's result instead of accumulated in it (Unreal's r.SeparateTranslucency); 0 off
        int TemporalStability = -1;   // temporal stability for the single-frame methods (0 off, 1 on)
    };

    class CQ_API ConsoleSystem
    {
    public:
        static void RegisterVariable(ConsoleVariable variable);
        static void RegisterCommand(const std::string& name, const std::string& description, ConsoleCommandFn run);
        static ConsoleVariable* FindVariable(const std::string& name);       // case-insensitive
        // Is the first word of the line a known variable / command (the editor console asks before sending
        // it to the shell)
        static bool IsKnown(const std::string& line);
        // "r.Bloom 0" | "r.Bloom" (print the value) | "r.Bloom ?" (description) | "stat fps" | "help r." ...
        // Returns false on an unknown command and writes an error into output.
        static bool Execute(const std::string& line, std::string& output);
        static std::string ExecuteText(const std::string& line);
        // The names matching the prefix (auto-completion)
        static std::vector<std::string> Complete(const std::string& prefix, size_t max = 32);
        static std::vector<std::string> GetVariableNames();
        static std::vector<std::string> GetCommandNames();
        static std::string GetCommandDescription(const std::string& name);

        // Apply an ini / script file: [Section] headers and ';' '#' comments are ignored, "name=value" or "name value"
        static int ApplyFile(const std::filesystem::path& file);
        // When the project opens: <project>/Config/ConsoleVariables.ini
        static void OnProjectLoaded(const std::filesystem::path& projectDirectory);

        // The scene the r.* variables affect (bound by the editor / game layer)
        static void SetSceneProvider(std::function<Scene*()> provider);
        static Scene* GetScene();

        static RenderOverrides& Overrides();
        static void ApplyRenderOverrides(RenderSettings& settings);
        static void ApplyPostOverrides(PostProcessSettings& post);
        static void ClearOverrides();

        // The engine's built-in variables and commands (once on the first call)
        static void RegisterBuiltins();
    };
}
