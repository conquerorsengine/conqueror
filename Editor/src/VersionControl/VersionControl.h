#pragma once

#include "Core/Project/Project.h"

#include <string>
#include <vector>

namespace Conqueror::Editor::VersionControl
{
    // Unity Version Control (Project Settings > Version Control): Git (Git LFS file locks) or Perforce (Helix Core). The states are
    // queried in bulk in the background (Git: git status + git lfs locks, Perforce: p4 opened + p4 fstat) and read from a cache; the
    // Check Out / Lock / Unlock / Revert buttons in the Inspector header run the command at once and refresh the state.
    enum class State
    {
        Unknown = 0,
        NotVersioned,       // not under version control (Git: untracked, Perforce: not in the depot)
        Clean,              // the same as in the repository
        Modified,           // Git: modified
        Added,              // added (not submitted)
        CheckedOut,         // Perforce: open in this workspace (p4 edit)
        LockedLocal,        // locked by this user (Git LFS lock / p4 lock)
        LockedOther,        // locked by someone else (do not edit)
        CheckedOutOther,    // Perforce: open in another workspace
    };

    struct FileStatus
    {
        State Status = State::Unknown;
        std::string Owner;       // the user who locked / opened it (if someone else)
    };

    // The mode in the project setting: 0 None, 1 Git, 2 Perforce
    int Mode();
    bool IsEnabled();
    const char* ModeName();

    // The cached state (a background refresh every few seconds); a path outside the project:
    // Unknown
    FileStatus Get(const std::string& path);
    // Start a background refresh (after a change); wait = wait for the result (automation / tests)
    void Refresh(bool wait = false);
    // Every frame (EditorLayer): refreshes an expired cache
    void Update();

    // Operations (the command output into message); on success the state is refreshed
    bool CheckOut(const std::string& path, std::string* message = nullptr);   // Perforce: p4 edit (Git: not needed, true)
    bool Lock(const std::string& path, std::string* message = nullptr);       // Git: git lfs lock, Perforce: p4 lock (edit first if needed)
    bool Unlock(const std::string& path, std::string* message = nullptr);     // Git: git lfs unlock, Perforce: p4 unlock
    bool Revert(const std::string& path, std::string* message = nullptr);     // Git: git checkout --, Perforce: p4 revert
    bool Add(const std::string& path, std::string* message = nullptr);        // Git: git add, Perforce: p4 add
    // Connection test (Project Settings): git rev-parse / p4 info
    bool TestConnection(std::string* message);
    // Automation / tests: opens a Git repository in the project folder and makes the first commit
    bool InitGitRepository(std::string* message);

    const char* StateName(State state);
    // ------------------------------------------------------------------ The Version Control window (VersionControlOps.cpp)
    // Unity Version Control / Unreal Source Control: the change list + Commit / Submit, history, diff, Fetch / Pull / Push, branches,
    // Perforce Get Latest / Shelve. We have no version control of our own: the real git and p4 command line tools are run. These functions
    // are synchronous and do not touch ImGui: the window calls them on a background thread (the Context is taken on the main thread).
    struct Context
    {
        std::string ProjectDir;
        VersionControlSettings Settings;
        int Mode() const { return Settings.Mode; }
    };
    Context CurrentContext();

    struct Result
    {
        bool Ok = false;
        std::string Output;        // the command output / description (shown to the user)
        bool NeedsForce = false;   // Git: the branch is not merged (needs git branch -D)
    };

    // A change to submit (the Changes view)
    struct Change
    {
        std::string Path;          // the shown path: project-relative ('/' separated)
        std::string RepoPath;      // Git: the path relative to the repository root; Perforce: a local absolute path
        std::string OldRepoPath;   // Git: the old path of a rename
        char Kind = 'M';           // M modified, A added, D deleted, R renamed, ? untracked, U conflict
        std::string Changelist;    // Perforce: "default" or a number
        std::string DepotPath;     // Perforce
    };
    const char* ChangeKindName(char kind);
    std::vector<Change> ListChanges(const Context& ctx, std::string* error = nullptr);
    // Git: git add + git commit (only the given files); Perforce: the files move into a numbered changelist (a new list is opened if it
    // is default), the description is written, p4 submit -c
    Result Commit(const Context& ctx, const std::vector<Change>& files, const std::string& message, const std::string& changelist = "default");
    // Perforce: prepares the list like Commit, then p4 shelve -f -c (the files stay open)
    Result Shelve(const Context& ctx, const std::vector<Change>& files, const std::string& description, const std::string& changelist = "default");
    // Git: a modified file goes back to HEAD, an added file leaves tracking (not deleted), an untracked file is not touched; Perforce:
    // p4 revert
    Result RevertChanges(const Context& ctx, const std::vector<Change>& files);

    struct Changelist
    {
        std::string Number;
        std::string Description;
    };
    std::vector<Changelist> PendingChangelists(const Context& ctx);   // Perforce: p4 changes -s pending -c <workspace>

    // History
    struct CommitInfo
    {
        std::string Id;            // Git: the full hash, Perforce: the change number
        std::string ShortId;
        std::string Author;
        std::string Email;
        std::string Date;          // local time, "YYYY-MM-DD HH:MM"
        std::string Message;       // the full message
        std::string Summary;       // the first line
        std::string FileRevision;  // Perforce file history: the file's revision (#n)
    };
    // path empty: the project's history; a file or folder (project-relative or absolute): only the commits that
    // change it
    std::vector<CommitInfo> Log(const Context& ctx, const std::string& path, int maxCount, std::string* error = nullptr);
    struct CommitFile
    {
        std::string Path;          // the shown path (Git: project-relative, "/repository path" if outside; Perforce: the depot path)
        std::string RepoPath;      // Git: relative to the repository root
        std::string OldRepoPath;   // Git: rename
        char Kind = 'M';
        std::string DepotPath;     // Perforce
        std::string Revision;      // Perforce: the revision in this change
        std::string Action;        // Perforce: edit / add / delete ...
    };
    std::vector<CommitFile> CommitFiles(const Context& ctx, const std::string& id, std::string* error = nullptr);

    // Diff (unified diff lines; the side-by-side view is built in the window)
    struct DiffLine
    {
        char Kind = ' ';           // ' ' context, '+' added, '-' deleted, '@' hunk header
        int OldLine = 0;
        int NewLine = 0;
        std::string Text;
    };
    struct Diff
    {
        bool Ok = false;
        bool Binary = false;
        bool Identical = false;
        long long OldSize = -1;    // binary file sizes (-1: not on that side)
        long long NewSize = -1;
        std::string Title;
        std::string OldLabel;
        std::string NewLabel;
        std::string Error;
        std::vector<DiffLine> Lines;
        int Added = 0;
        int Removed = 0;
    };
    // The working copy against HEAD (Git) / the have revision (Perforce)
    Diff DiffWorkingCopy(const Context& ctx, const Change& change);
    // Any file (Inspector / Content Browser): DiffWorkingCopy by its state
    Diff DiffWorkingFile(const Context& ctx, const std::string& path);
    // The file in a commit in the history against the commit's (first) parent / the previous
    // revision
    Diff DiffInCommit(const Context& ctx, const std::string& id, const CommitFile& file);
    // Parses unified diff text (tests / tools)
    void ParseUnifiedDiff(const std::string& text, Diff& diff);

    // Repository / workspace info and sync
    struct RepoInfo
    {
        bool IsRepo = false;
        std::string Error;
        // Git
        std::string Branch;        // a short hash on a detached HEAD
        bool Detached = false;
        std::string Upstream;      // e.g. origin/main (empty if none)
        int Ahead = 0;
        int Behind = 0;
        std::vector<std::string> Remotes;
        std::string Operation;     // an operation in progress: rebase / merge / cherry-pick (empty if none)
        std::vector<std::string> Conflicts;   // conflicting files (repository path)
        int UncommittedTracked = 0;           // the number of tracked but uncommitted files
        // Perforce
        std::string User, Workspace, Stream, Root, Server;
    };
    RepoInfo GetRepoInfo(const Context& ctx);

    struct Branch
    {
        std::string Name;          // local: main, remote: origin/main
        bool Current = false;
        bool Remote = false;
        std::string Upstream;
        std::string Track;         // "[ahead 1, behind 2]"
        std::string Date;
        std::string Subject;
    };
    std::vector<Branch> ListBranches(const Context& ctx, std::string* error = nullptr);
    Result Fetch(const Context& ctx);
    Result Pull(const Context& ctx, bool rebase);
    Result Push(const Context& ctx);
    Result CreateBranch(const Context& ctx, const std::string& name, bool switchTo);
    // Refuses while there are uncommitted changes (says why); a remote branch: a local tracking
    // branch is opened
    Result SwitchBranch(const Context& ctx, const Branch& branch);
    Result DeleteBranch(const Context& ctx, const std::string& name, bool force);
    Result AddRemote(const Context& ctx, const std::string& name, const std::string& url);
    enum class Resolve { Mine, Theirs, MarkResolved };
    Result ResolveConflict(const Context& ctx, const std::string& repoPath, Resolve how);
    Result ContinueOperation(const Context& ctx);   // rebase --continue / the merge commit
    Result AbortOperation(const Context& ctx);
    Result GetLatest(const Context& ctx);           // Perforce: p4 sync (Git: Pull)
}
