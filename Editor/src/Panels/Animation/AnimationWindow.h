#pragma once

#include "Core/Animation/PropertyAnimation.h"
#include "Scene/Entity.h"

#include <imgui.h>

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::Editor
{
    // Window > Animation (Unity's Animation window): the Animation Clips (.cqanim) of the selected object (or of its
    // parent with an Animation component). The property list on the left (Add Property, the current values), the dopesheet
    // or the curve view on the right; preview with the playhead on the ruler (the objects return to their old values on
    // exit), record mode (a change made in the Inspector or in the scene becomes a key at that frame), Animation Events.
    // Every edit is undone with Ctrl+Z.
    class AnimationWindow
    {
    public:
        void SetContext(const std::shared_ptr<Scene>& scene);
        void OnImGuiRender(bool* open, bool playing);
        // Close the preview (before Play, before the scene is saved / changed): the animated values are written back
        void StopPreview();
        // A Content Browser double click / the Inspector's "Open Animation Window"
        void OpenClip(const std::string& assetPath);

        // Automation and external calls
        bool CreateClip(Entity e, std::string* error = nullptr);
        bool SelectClip(const std::string& assetPath, std::string* error = nullptr);
        bool AddProperty(const std::string& path, const std::string& component, const std::string& field, std::string* error = nullptr);
        bool AddKeyAt(int curve, float time, std::string* error = nullptr);   // curve < 0: all properties (Add Keyframe)
        bool AddEventAt(float time, const std::string& function, const std::string& argument, std::string* error = nullptr);
        void SetTime(float t);
        float GetTime() const { return m_Time; }
        void SetPreviewing(bool on);
        void SetRecording(bool on);
        void SetCurvesView(bool curves) { m_CurvesView = curves; }
        void SetPlaying(bool on);
        bool IsPreviewing() const { return m_Previewing; }
        bool IsRecording() const { return m_Recording; }
        const PropertyClip& GetClip() const { return m_Clip; }
        const std::string& GetClipPath() const { return m_ClipPath; }
        Entity GetRoot() const;
        // Automation: the screen point of a dopesheet row (curve; -1 summary) at the given time (by the
        // last draw)
        bool LanePoint(int curve, float time, ImVec2& out) const;

        // The clip file changed from the Inspector (Length / Samples): the window re-reads it
        void InvalidateClip() { m_ClipTime = {}; }
        // While the scene is saved the original values are written instead of the animated ones; the
        // preview continues afterwards
        void BeginSceneSave();
        void EndSceneSave();

    private:
        struct SelKey
        {
            int Curve = 0;
            float Time = 0.0f;   // identified by the key time (the selection is kept even if the order changes while dragging)
        };
        struct Prop
        {
            Entity Target;
            std::string Path, Component, Field;
        };
        struct Original
        {
            std::string Path, Component, Field;
            glm::vec4 Value{ 0.0f };
        };
        enum class Drag { None, Playhead, Keys, Box, Event, CurveKey, Pan, Splitter };

        // Target / clip
        void SyncTarget();
        void LoadClip(const std::string& assetPath);
        void ReloadIfChanged();
        std::vector<std::string> RootClips() const;
        void CollectProps(Entity root, std::vector<Prop>& out) const;
        int ComponentCount(const AnimCurveBinding& c) const;
        bool IsColorBinding(const AnimCurveBinding& c) const;
        std::string RowLabel(const AnimCurveBinding& c) const;
        Entity Resolve(const AnimCurveBinding& c) const;
        glm::vec4 CurrentValue(int curve) const;

        // Editing (undo: the previous / next text of the file)
        void BeginEdit();
        void MarkChanged();
        void CommitEdit(bool force);
        void SaveClip();
        float Snap(float t) const;
        float FrameTime() const;
        float ViewEnd() const;
        void SetKeyAt(int curve, float time, const glm::vec4& value);
        void DeleteSelection();
        void SetSelectedInterpolation(KeyInterpolation interp);
        void RemoveCurve(int curve);
        bool IsSelected(int curve, float time) const;
        void SelectKey(int curve, float time, bool additive);
        std::vector<float> AllKeyTimes() const;
        void CopySelection();
        void PasteAtTime();

        // Preview / record
        void StartPreview();
        void ApplyPreview(bool force);
        void RefreshWatch();
        void RecordChanges();
        static std::string Key(const std::string& path, const std::string& component, const std::string& field);

        // Drawing
        void DrawToolbar(bool playing);
        void DrawPrompt(Entity root);
        void DrawRuler(const ImVec2& pos, float width, float height);
        void DrawEventsRow(const ImVec2& pos, float width, float height);
        void DrawPropertyPane(const ImVec2& pos, const ImVec2& size);
        void DrawDopesheet(const ImVec2& pos, const ImVec2& size);
        void DrawCurves(const ImVec2& pos, const ImVec2& size);
        void DrawAddPropertyPopup();
        void DrawEventPopup();
        void DrawKeyContextMenu();
        void HandleDrags();
        void HandleShortcuts();
        std::string FormatTime(float t) const;
        std::vector<std::string> ScriptMethods() const;
        void FitCurves();

        float TimeToX(float t) const { return m_LanesX0 + (t - m_ScrollTime) * m_Zoom; }
        float XToTime(float x) const { return m_ScrollTime + (x - m_LanesX0) / m_Zoom; }
        float ValueToY(float v) const;
        float YToValue(float y) const;

        std::shared_ptr<Scene> m_Scene;
        uint64_t m_RootUUID = 0;
        uint64_t m_LastSelection = 0;
        bool m_Lock = false;
        bool m_PlayMode = false;

        std::string m_ClipPath;   // the asset path kept in the component
        std::string m_ClipFile;   // an absolute file
        PropertyClip m_Clip;
        bool m_ClipLoaded = false;
        std::filesystem::file_time_type m_ClipTime{};
        std::string m_LoadError;

        bool m_Previewing = false, m_Recording = false, m_Playing = false;
        float m_Time = 0.0f;
        float m_LastApplied = -1.0f;
        bool m_ApplyDirty = false;
        std::unordered_map<std::string, glm::vec4> m_Watch;       // record: the last known values
        std::unordered_map<std::string, Original> m_Originals;    // the values before the preview
        // The previewed object was deleted: if it comes back with undo, its original values are written instead of
        // the animated ones
        uint64_t m_PendingRestoreUUID = 0;
        std::unordered_map<std::string, Original> m_PendingRestore;

        bool m_EditOpen = false, m_Dirty = false;
        std::string m_EditBefore;

        // View
        bool m_CurvesView = false;
        float m_Zoom = 240.0f;          // pixels / second
        float m_ScrollTime = -0.05f;
        float m_LanesX0 = 0.0f;
        float m_LeftWidth = 300.0f;
        float m_RowsScroll = 0.0f;
        float m_BoxRowsTop = 0.0f;      // the top of the dopesheet rows (box selection)
        std::unordered_map<int, float> m_LaneCenterY;   // the middle y of the curve rows in the last draw (automation)
        ImVec2 m_AddPropertyAnchor{};                   // the top left of the Add Property button (the drop-down opens upward)
        // Operations that change the row list during drawing are done at the end of the frame (drawing continues with the
        // old rows in the same frame)
        std::string m_DeferredClip;
        bool m_DeferredCreate = false;
        int m_DeferredRemove = -1;
        float m_ValueMin = -1.0f, m_ValueMax = 1.0f;
        bool m_FitPending = true;
        ImVec2 m_CurveAreaMin{}, m_CurveAreaMax{};
        std::unordered_map<std::string, bool> m_Expanded;
        std::vector<SelKey> m_SelKeys;
        int m_SelRow = -1;
        int m_SelEvent = -1;
        bool m_OpenEventPopup = false;
        bool m_OpenKeyMenu = false;
        int m_MenuCurve = -1;           // the row of the context menu (-1: the summary row)
        float m_MenuTime = 0.0f;
        std::vector<std::pair<int, TimelineKey>> m_Clipboard;   // copied keys (curve, key; time relative to the first key)

        Drag m_Drag = Drag::None;
        ImVec2 m_DragStart{};
        float m_DragTime0 = 0.0f;
        std::vector<SelKey> m_DragSel;
        std::vector<AnimCurveBinding> m_DragBackup;
        std::vector<AnimEventDef> m_DragEventsBackup;
        int m_DragCurve = -1, m_DragComp = 0;
        float m_DragKeyTime = 0.0f, m_DragValue0 = 0.0f;
        bool m_DragMoved = false;
        std::string m_Status;
    };
}
