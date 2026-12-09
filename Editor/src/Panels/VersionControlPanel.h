#pragma once

#include "VersionControl/VersionControl.h"

#include <chrono>
#include <deque>
#include <filesystem>
#include <functional>
#include <future>
#include <set>
#include <string>
#include <vector>

namespace Conqueror::Editor
{
    // Window > Version Control (the counterpart of Unity's Version Control window / Unreal Source Control; Git and Perforce, the real git / p4 tools):
    //  - Changes: the changed files (status icon, path, include-in-submit box), description, Commit (Git) / Submit (Perforce: the default or a
    //    numbered changelist), Revert on the selected files, Perforce Shelve; a double click opens the diff
    //  - History: the project's or a single asset's history (author, date, message), the selected commit's files, double click on a file: the diff in the commit
    //  - Branches & Sync: Fetch / Pull (rebase or merge, conflict list) / Push (ahead / behind counts), branches (Create / Switch /
    //    Delete), remotes; Perforce: Get Latest, workspace / stream
    //  - Diff window: side by side or unified, coloured added / removed lines; sizes for a binary file
    // The commands run on a background thread (the editor does not freeze); the automation commands ("vcsui") run the same jobs synchronously.
    class VersionControlPanel
    {
    public:
        enum class Tab { Changes = 0, History, Sync };

        static VersionControlPanel& Get();
        // Every frame (also while the window is closed: the results of finished jobs are taken)
        void OnImGuiRender();
        bool& GetIsOpen() { return m_IsOpen; }
        void Open(Tab tab);
        // Content Browser / Inspector: the asset's history, the working copy diff
        void ShowHistory(const std::string& path);
        void ShowDiff(const std::string& path);
        void RegisterAutomation();

        // EditorLayer: the open scene's path and reloading (a notification button if Pull / Switch / Revert changed the scene file)
        std::function<std::string()> CurrentScenePath;
        std::function<void()> ReloadScene;

    private:
        using Apply = std::function<void()>;
        using Work = std::function<Apply()>;
        struct Job
        {
            std::string Label;
            Work Run;
        };
        struct SideRow
        {
            int Left = -1;
            int Right = -1;
            bool Header = false;
        };

        void Submit(const std::string& label, Work work);
        void Poll();
        void WaitIdle();
        bool Busy() const { return m_Job.valid() || !m_Queue.empty(); }

        void RefreshAll();
        void LoadHistory();
        void LoadCommitFiles(int index);
        // A job that writes its result into the status line; changesFiles: may change files (the scene reload notification), history:
        // refresh the history
        void RunOp(const std::string& label, std::function<VersionControl::Result(const VersionControl::Context&)> op, bool changesFiles, bool history,
                   std::function<void(const VersionControl::Result&)> done = {});
        void SetStatus(bool ok, const std::string& text);
        void SetDiff(VersionControl::Diff diff);

        std::vector<VersionControl::Change> VisibleChanges() const;
        std::vector<VersionControl::Change> CheckedChanges() const;
        std::vector<VersionControl::Change> SelectedChanges() const;
        void DoCommit();
        void DoShelve();
        void DoRevertSelected();
        void DoDiffChange(const VersionControl::Change& change);
        void DoDiffCommitFile(int fileIndex);
        void DoSwitch(const VersionControl::Branch& branch);
        void DoDelete(const std::string& name, bool force);

        void DrawToolbar();
        void DrawChanges();
        void DrawHistory();
        void DrawSync();
        void DrawDiffWindow();

        bool m_IsOpen = false;
        int m_RequestTab = -1;
        bool m_Sync = false;   // automation: the jobs run at once, on this thread

        std::future<Apply> m_Job;
        std::string m_JobLabel;
        std::deque<Job> m_Queue;
        std::chrono::steady_clock::time_point m_LastRefresh{};
        std::string m_ContextKey;   // project + mode: refreshed when they change

        std::string m_Status;
        bool m_StatusOk = true;
        bool m_LastOk = true;
        bool m_SceneChanged = false;

        // Changes
        std::vector<VersionControl::Change> m_Changes;
        std::string m_ChangesError;
        std::set<std::string> m_Unchecked;
        std::set<std::string> m_Selected;
        std::string m_LastClicked;
        char m_Message[4096] = "";
        std::vector<VersionControl::Changelist> m_Changelists;
        std::string m_Changelist = "default";
        bool m_ConfirmRevert = false;

        // History
        std::string m_HistoryPath;
        std::vector<VersionControl::CommitInfo> m_Commits;
        std::string m_HistoryError;
        bool m_HistoryLoaded = false;
        int m_SelectedCommit = -1;
        std::vector<VersionControl::CommitFile> m_CommitFiles;
        std::string m_CommitFilesError;
        int m_SelectedCommitFile = -1;
        char m_HistoryFilter[128] = "";
        int m_HistoryMax = 300;

        // Branches & Sync
        VersionControl::RepoInfo m_Info;
        std::vector<VersionControl::Branch> m_Branches;
        char m_NewBranch[128] = "";
        bool m_SwitchToNew = true;
        char m_RemoteName[64] = "origin";
        char m_RemoteUrl[512] = "";
        bool m_PullRebase = true;
        std::string m_DeleteBranch;
        bool m_DeleteNeedsForce = false;
        bool m_OpenDeletePopup = false;

        // Diff
        VersionControl::Diff m_Diff;
        std::vector<SideRow> m_SideRows;
        bool m_ShowDiff = false;
        bool m_FocusDiff = false;
        bool m_SideBySide = true;
    };
}
