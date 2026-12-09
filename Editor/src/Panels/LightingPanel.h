#pragma once

#include "Scene/Scene.h"
#include "Scene/Entity.h"
#include "Renderer/Lightmap/LightmapBaker.h"
#include "Renderer/Probe/AdaptiveProbeVolume.h"
#include "Renderer/RHI/Texture.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Conqueror::Editor
{
    // The counterpart of Unity's "Lighting" window:
    //  Scene        : GI modes, lightmapper, sample counts, resolution, auto generate
    //  Environment  : sky (skybox / procedural / solid colour), sun, ambient light, reflections, fog, halo / flare
    //  Shadows      : quality, resolution, distance, cascades (with a preview), bias
    //  Post FX      : tone mapping, exposure, bloom, SSAO, colour grading, vignette, CA, grain, AA (+ presets)
    //  Lightmaps    : baked / real-time lightmap state and preview
    //  Probes       : Adaptive Probe Volume + reflection probes
    //  Light Explorer: editing all the lights in the scene in a table
    class LightingPanel
    {
    public:
        LightingPanel() = default;
        ~LightingPanel();

        void OnImGuiRender(bool* open = nullptr);
        void SetContext(std::shared_ptr<Scene> scene);
        void SetSelectionCallback(std::function<void(Entity)> callback) { m_SelectCallback = std::move(callback); }

        bool IsBaking() const { return m_Bake.Active; }
        // Automation / menu access
        void GenerateLighting();
        void ClearBakedData();
        void SelectTab(int tab) { m_RequestedTab = tab; }

    private:
        // The Bake Probe Volume button: the volume grid always (the volume in the Lighting settings if
        // there is no component)
        bool m_APVVolumeRequested = false;
        std::shared_ptr<struct LightBakeSettings> m_LightingAssetBefore;   // Lighting Settings asset: the settings at the start of the frame
        bool m_PendingLightingSave = false;
        enum class BakeKind { None, BakedLightmap, RealtimeLightmap, APV };

        struct BakeJob
        {
            bool Active = false;
            BakeKind Kind = BakeKind::None;
            std::thread Worker;
            std::atomic<bool> Done{ true };
            std::atomic<float> Progress{ 0.0f };
            std::mutex StepMutex;
            std::string Step;
            std::shared_ptr<Scene> Snapshot;           // the bake thread only reads this copy
            std::shared_ptr<LightmapBaker> Baker;
            std::shared_ptr<AdaptiveProbeVolume> APV;
            std::chrono::steady_clock::time_point Start;
            bool Silent = false;                       // an automatic (background) bake
        };

        struct BakeResultInfo
        {
            bool Valid = false;
            int AtlasWidth = 0;
            int AtlasHeight = 0;
            int Texels = 0;
            int Objects = 0;
            float Seconds = 0.0f;
            std::string When;
        };

        // Tabs
        void DrawToolbar();
        void DrawSceneTab();
        void DrawEnvironmentTab();
        void DrawShadowsTab();
        void DrawPostTab();
        void DrawLightmapsTab();
        void DrawProbesTab();
        void DrawLightExplorerTab();

        // Helpers
        void DrawSkyboxPicker();
        void DrawTexturePicker(const char* label, std::shared_ptr<Texture2D> texture, const std::function<void(std::shared_ptr<Texture2D>)>& setter);
        void DrawCascadePreview();
        void ApplyPostPreset(int preset);

        // Bake
        void StartBake(BakeKind kind, bool silent = false);
        void PollBake();
        void CancelBake();
        void FinishBake();
        void JoinWorker();
        void UpdateAutoGenerate();
        uint64_t ComputeLightingHash() const;
        std::shared_ptr<Scene> CreateSnapshot() const;
        LightmapSettings MakeLightmapSettings(bool realtime) const;

        std::shared_ptr<Scene> m_Context;
        std::function<void(Entity)> m_SelectCallback;
        int m_RequestedTab = -1;

        BakeJob m_Bake;
        BakeResultInfo m_BakedInfo;
        BakeResultInfo m_RealtimeInfo;
        BakeResultInfo m_APVInfo;
        int m_APVProbeCount = 0;
        int m_APVLevels = 0;
        std::shared_ptr<Texture2D> m_RealtimeLightmap;

        // Automatic generation
        uint64_t m_LastLightingHash = 0;
        bool m_AutoPending = false;
        std::chrono::steady_clock::time_point m_AutoChangeTime{};

        // Skybox
        int m_SkyboxResolutionIndex = 2; // 0 512, 1 1024, 2 2048, 3 4096, 4 source
        std::vector<std::string> m_SkyboxCandidates;
        std::chrono::steady_clock::time_point m_LastSkyboxScan{};

        // The Light Explorer filter
        char m_LightFilter[64] = {};
        std::string m_StatusMessage;
        std::chrono::steady_clock::time_point m_StatusTime{};
    };
}
