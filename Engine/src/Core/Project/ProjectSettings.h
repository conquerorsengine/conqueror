#pragma once

#include "Core/Base/Base.h"
#include "Core/Tiering/QualitySettings.h"

#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace YAML { class Emitter; class Node; }

// The project-level settings of the Unity Project Settings pages (stored in the .cqproj). The
// physics settings stay in PhysicsSettings, the player / build settings in ProjectConfig.
namespace Conqueror
{
    struct AudioProjectSettings
    {
        float GlobalVolume = 1.0f;
        float DopplerFactor = 1.0f;        // the Doppler multiplier of all 3D sounds
        float RolloffScale = 1.0f;         // the multiplier of the distance falloff
        bool DisableAudio = false;
    };

    // Unity Quality > Texture Streaming (Mipmap Streaming): textures with "Streaming Mipmaps" on at import are uploaded
    // to the GPU only down to the mip level the cameras need (Renderer/TextureStreaming)
    struct TextureStreamingSettings
    {
        bool Enabled = false;
        bool AddAllCameras = true;      // if off, only the cameras with a Streaming Controller (and the editor's scene view)
        float MemoryBudgetMB = 512.0f;  // all textures (including those not streamed)
        int RenderersPerFrame = 512;    // the number of Mesh Renderers examined in one frame (the rest in the following frames)
        int MaxLevelReduction = 2;      // at most how many mip levels a texture may shrink; it also starts from this level when loaded
        int MaxIORequests = 1024;       // the upper limit of pending decode requests at the same time
    };

    struct QualityProjectSettings
    {
        int Level = (int)QualityLevel::High;   // Low, Medium, High, Ultra, Custom
        QualityPreset Custom;
        int TargetFrameRate = 0;               // 0 = unlimited (bound to VSync)
        TextureStreamingSettings Streaming;
    };

    struct GraphicsProjectSettings
    {
        int DefaultTonemapper = 1;             // new scenes: 0 None, 1 Neutral, 2 ACES, 3 AgX, 4 Reinhard
        int DefaultSky = 0;                    // new scenes: 0 procedural sky, 1 solid colour
        // Preloaded Shaders: the Shader Variant Collections warmed up at game start
        // (.cqshadervariants)
        std::vector<std::string> PreloadedShaders;
    };

    struct NavAreaSetting
    {
        std::string Name;
        float Cost = 1.0f;
    };

    struct NavigationProjectSettings
    {
        std::array<NavAreaSetting, 32> Areas;
        NavigationProjectSettings();
    };

    struct EditorProjectSettings
    {
        int DefaultBehaviorMode = 0;           // 0 3D, 1 2D (the new scene template and the view)
        bool NewSceneWithCameraAndLight = true;
        int AutoSaveMinutes = 0;               // 0 = off (the saved scene, if there are changes)
        std::string ExternalScriptEditor;      // empty = the built-in code editor (e.g. "code", "kate", "notepad++")
    };

    struct ScriptOrderEntry
    {
        std::string ClassName;
        int Order = 0;
    };

    // Godot Autoload: global objects created before the scene when the game starts (Play / a built game) that stay when the scene
    // changes. Path is a prefab (.cqprefab) or a script; the object is created with the name Name, scripts reach it with
    // GetAutoload(Name) / FindEntity(Name)
    struct AutoloadEntry
    {
        std::string Name;
        std::string Path;      // project-relative
        bool Enabled = true;
    };

    class CQ_API ProjectSettings
    {
    public:
        static AudioProjectSettings& Audio();
        static QualityProjectSettings& Quality();
        static GraphicsProjectSettings& Graphics();
        static NavigationProjectSettings& Navigation();
        static EditorProjectSettings& Editor();
        static std::vector<ScriptOrderEntry>& ScriptOrder();
        static std::vector<AutoloadEntry>& Autoloads();
        // Scripting Define Symbols: for Native Script Module constraints and C/C++ scripts
        static std::vector<std::string>& ScriptDefines();
        // A project-specific input map (inside the .cqproj); if off, the engine's default map
        static bool& CustomInput();
        // Project-wide Actions (Unity 6): an Input Actions asset (.cqinputactions, project-relative). If set, the
        // scripts' general action queries (InputGetAction, InputActionVector ...) read every map from this asset.
        static std::string& ProjectWideActions();
        // Tags & Layers: the tags added to the project (after the built-in ones)
        static std::vector<std::string>& CustomTags();

        // The execution order of a script class (Unity Script Execution Order; smaller first,
        // default 0)
        static int GetScriptOrder(const std::string& className);
        static void InvalidateScriptOrderCache();

        static void Serialize(YAML::Emitter& out);
        static void Deserialize(const YAML::Node& root);
        static void ResetToDefaults();
        // Apply the audio / quality / navigation settings to the related systems
        static void Apply();
    };
}
