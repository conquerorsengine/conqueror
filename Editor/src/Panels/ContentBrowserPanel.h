#pragma once

#include <imgui.h>
#include "Scene/Entity.h"

#include <chrono>
#include <filesystem>
#include <set>
#include <functional>
#include <algorithm>
#include <future>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror { struct SpriteDef; }

namespace Conqueror
{
    class Texture2D;
}

namespace Conqueror::Editor
{
    // The project asset browser (the counterpart of the Unity Project window / Unreal Content
    // Browser): a folder tree, navigation with history, search, grid / list view, image previews,
    // moving with drag and drop, renaming in place, asset creation.
    class ContentBrowserPanel
    {
    public:
        uint64_t GetFileSystemReads() const { return m_FileSystemReads; }
        bool Lists(const std::filesystem::path& path) const   // the open folder shows it
        {
            return std::any_of(m_Entries.begin(), m_Entries.end(), [&](const Entry& e) { return e.Path == path; });
        }
        void SetListView(bool list) { m_ListView = list; }
        int GetDrawnItems() const { return m_DrawnItemsLastFrame; }   // of the last frame (items far out of view are only placed)
        void ResetFileSystemReads() { m_FileSystemReads = 0; }
        bool TreeLists(const std::filesystem::path& folder) const;   // automation: the folder tree has a row for this folder (its parent is open)
        ContentBrowserPanel();
        ~ContentBrowserPanel() = default;

        void OnImGuiRender();
        void RefreshContext();

        using FileOpenCallbackFn = std::function<void(const std::filesystem::path&)>;
        void SetFileOpenCallback(const FileOpenCallbackFn& callback) { m_FileOpenCallback = callback; }
        void SetSpriteEditorCallback(const FileOpenCallbackFn& callback) { m_SpriteEditorCallback = callback; }

        const std::filesystem::path& GetSelectedPath() const { return m_SelectedPath; }
        // Drops from the file manager: copied into the hovered folder or the open folder on the next draw (Unity Project)
        void QueueDroppedFiles(const std::vector<std::string>& paths) { m_DroppedFiles.insert(m_DroppedFiles.end(), paths.begin(), paths.end()); }
        // Files dropped while the panel is closed / its tab is not visible: imported at once into the current folder (into Assets
        // if it is not writable)
        void ImportPendingDrops();
        const std::filesystem::path& GetCurrentDirectory() const { return m_CurrentDirectory; }
        void NavigateTo(const std::filesystem::path& directory, bool recordHistory = true);
        // Go to the file's folder and select it (e.g. "Select Prefab Asset")
        void Reveal(const std::filesystem::path& file)
        {
            NavigateTo(file.parent_path());
            m_SelectedPath = file;
            m_ScrollToSelected = true;
        }
        // Automation (278): the mean colour (0-255) of the TOPMOST visible rows of the loaded thumbnail on the card; false if there is
        // no thumbnail
        bool ThumbnailTopColor(const std::filesystem::path& file, float rgb[3]) const;
        // Does the panel have keyboard focus (so the general shortcuts apply to the file instead of
        // the entity)
        bool IsFocused() const { return m_Focused; }
        // Create the same asset as the "<type>" entry in the right-click menu in the current folder (automation /
        // tests); the new path
        std::filesystem::path CreateAssetOfKind(const std::string& kind) { return CreateAsset(kind); }

        // ---- Unity Project menu (right click) operations: the menu, the shortcuts and the automation use the same path ----
        // EditorLayer bindings (scene and window jobs)
        static inline std::function<int(const std::string&)> s_FindReferencesInScene;   // selects the matching objects, returns the count
        // 394: an asset was moved / renamed in the editor (the project-relative old and new path): the open scene and the undo history are
        // updated
        static inline std::function<void(const std::string&, const std::string&)> s_OnAssetMoved;
        static inline std::function<bool(const std::string&)> s_OpenSceneAdditive;
        static inline std::function<void(const std::string&)> s_ReloadModelInScene;
        static inline std::function<void(const std::string&)> s_OpenAddonManager;       // addon ID
        static inline std::function<void()> s_OpenScriptProject;
        static inline std::function<void(const std::string&)> s_OpenImportActivity;    // filter (path)

        void CopyAssets(const std::vector<std::filesystem::path>& paths, bool cut);
        bool PasteInto(const std::filesystem::path& directory);
        // Automation: the same path as Rename (F2) and moving with drag and drop in the Content Browser (the references are
        // updated)
        bool RenameAsset(const std::filesystem::path& path, const std::string& newName);
        bool MoveAsset(const std::filesystem::path& path, const std::filesystem::path& directory) { return MoveInto(path, directory); }
        bool HasClipboard() const { return !m_Clipboard.empty(); }
        // Find References In Project: the project files containing this asset's path (scene, prefab, material,
        // script ...)
        std::vector<std::filesystem::path> FindReferencesInProject(const std::filesystem::path& asset) const;
        // Select Dependencies: the project files the asset uses (recursive; itself included)
        std::vector<std::filesystem::path> CollectDependencies(const std::filesystem::path& asset) const;
        // The result view (the Project window filter in Unity): a title + files; an empty title
        // closes it
        void ShowResults(const std::string& title, std::vector<std::filesystem::path> results);
        const std::vector<std::filesystem::path>& GetResults() const { return m_Results; }
        // Packages (.cqpackage: tar.gz; the paths relative to the project root)
        bool ExportPackage(const std::vector<std::filesystem::path>& files, const std::filesystem::path& file, std::string* error = nullptr);
        bool BeginImportPackage(const std::filesystem::path& file, std::string* error = nullptr);   // opens the "Import Package" window
        int CommitImportPackage();                                                                  // writes the selected files
        void BeginExportPackage(const std::vector<std::filesystem::path>& roots);                   // the "Exporting Package" window
        void Reimport(const std::filesystem::path& path);
        void ReimportAll();
        void OpenProperties(const std::filesystem::path& path);
        bool ExtractModelMaterials(const std::filesystem::path& model);
        void SelectAndReveal(const std::filesystem::path& path);

        // Asset type info (icon + colour + name)
        struct AssetTypeInfo
        {
            const char* Icon;
            ImU32 Color;
            const char* Label;
        };
        // Apply a saved search (a Search asset)
        void SetSearch(const std::string& query);
        const char* GetSearch() const { return m_Search; }

        // The engine packages (Packages/Core) are read-only
        static bool IsReadOnly(const std::filesystem::path& path);
        // The folder new assets are written into (the project Assets while inside a package)
        std::filesystem::path WritableDirectory() const;
        static AssetTypeInfo GetAssetTypeInfo(const std::filesystem::path& path, bool isDirectory);

    private:
        struct Entry
        {
            std::filesystem::path Path;
            std::string Name;      // the name without the extension (the full name for a folder)
            std::string Extension; // lower case
            bool IsDirectory = false;
            uintmax_t Size = 0;
            std::filesystem::file_time_type WriteTime{};
            bool HasContent = false;   // a folder that is not empty (read with the listing, not every frame)
            // Path and its file name as text, for drawing (converting a path every frame is slow on Windows)
            std::string Key, FileName;
            void SetPath(const std::filesystem::path& path)
            {
                Path = path;
                Key = path.string();
                FileName = path.filename().string();
            }
        };
        // An item that need not be drawn: more than a row out of view and nothing is held, dragged or open on the panel
        bool SkipItem(const Entry& entry, float height);

        void DrawToolbar();
        void DrawFolderTree(const std::filesystem::path& path, const std::string& self, int depth);
        void DrawContent();
        void DrawGridItem(const Entry& entry, float thumb);
        void DrawSliceItem(const Entry& entry, const SpriteDef& slice, float thumb);
        void DrawListItem(const Entry& entry);
        void DrawItemContextMenu(const Entry& entry);
        void DrawBackgroundContextMenu();
        void DrawCreateMenu();
        // The Create menu entries (category > submenu > entry); the search uses them too
        struct CreateItem
        {
            std::string Category;    // "" at the very top, "~" at the very bottom, the others Scene / 2D / Rendering ...
            std::string SubMenu;     // e.g. 2D > Sprites
            std::string Label;
            std::string Icon;
            std::string Kind;        // the CreateAsset type; empty: an info line
            std::string Tooltip;
            bool Enabled = true;
            bool SeparatorBefore = false;
        };
        std::vector<CreateItem> CollectCreateItems();
        void RunCreate(const std::string& kind);
        // The Unity Project menu: the search and the Asset Options icons at the very top, then the type-specific options
        // and the Project entries
        void DrawProjectMenu(const std::filesystem::path& target, bool isDirectory);
        // A menu operation: the same definition in the normal menu and in the search
        struct MenuAction
        {
            std::string Label;
            std::string Icon;
            std::string Shortcut;
            std::string SubMenu;     // e.g. "Import Package"
            bool Enabled = true;
            bool SeparatorBefore = false;
            std::string Tooltip;
            std::function<void()> Run;
        };
        std::vector<MenuAction> TypeActions(const std::filesystem::path& target, bool isDirectory);
        std::vector<MenuAction> ProjectActions(const std::filesystem::path& target, bool isDirectory);
        void DrawPackageWindows();
        void DrawPropertyWindows();
        Entry MakeEntry(const std::filesystem::path& path) const;
        static bool CopyWithSidecars(const std::filesystem::path& source, const std::filesystem::path& target);
        void DrawModals();
        void DrawStatusBar();
        void HandleItemInteraction(const Entry& entry);
        // A click on an empty area (Unity Project window): releases the file / slice selection and the file in
        // the Inspector
        void ClearSelection();
        void HandleKeyboard();

        // Card drawing
        void DrawFolderGlyph(ImDrawList* dl, const ImVec2& min, float size, bool open, bool hasContent);
        void DrawFileGlyph(ImDrawList* dl, const ImVec2& min, float size, const Entry& entry);

        void RefreshEntries(bool force = false);
        // Create a prefab from an entity dropped from the hierarchy
        void CreatePrefabFrom(Entity entity, const std::filesystem::path& directory);
        std::shared_ptr<Texture2D> GetThumbnail(const Entry& entry);
        // The key of a file's thumbnail (Entry::Key): the path with the system's own separators ("Assets/a.png" of a project path is "Assets\\a.png" on Windows)
        static std::string ThumbnailKey(const std::filesystem::path& file);
        bool IsImage(const std::string& ext) const;

        // File operations
    public:
        void OpenFile(const std::filesystem::path& path);
    private:
        bool MoveInto(const std::filesystem::path& source, const std::filesystem::path& directory);
        void BeginRename(const std::filesystem::path& path);
        void CommitRename();
        void DuplicatePath(const std::filesystem::path& path);
        void DeletePath(const std::filesystem::path& path);
        std::filesystem::path MakeUniquePath(const std::filesystem::path& desired) const;
        std::filesystem::path CreateAsset(const std::string& kind);
        void ImportFile();
        void ImportDroppedFiles();
        std::vector<std::string> m_DroppedFiles;
        std::filesystem::path m_HoveredFolder;   // the folder under the mouse this frame
        int m_HoveredTreeFrame = -1;             // m_HoveredFolder came from the folder tree on the left in this ImGui frame (so the content does not clear it)
        void RevealInFileManager(const std::filesystem::path& path);

    private:
        std::filesystem::path m_NewScriptPath;     // a script created and still being named
        std::string m_NewScriptClass;
        std::filesystem::path m_CurrentDirectory;
        std::filesystem::path m_BaseDirectory;

        // Navigation history
        std::vector<std::filesystem::path> m_BackStack;
        std::vector<std::filesystem::path> m_ForwardStack;

        // Directory contents cache
        std::vector<Entry> m_Entries;
        std::filesystem::path m_EntriesDirectory;
        std::chrono::steady_clock::time_point m_LastRefresh{};
        bool m_Dirty = true;
        // Liste 4 (the laptop's CPU frame): what the panel read from the file system every frame (~100 calls a frame on an idle editor: every
        // folder card opened its folder, every tree node listed its folder) is read once a second with the listing, and at once after a file
        // operation in the panel (m_Dirty) or a new search
        struct TreeChild { std::filesystem::path Path; std::string Key; };   // Key: Path as text (converting it every frame is slow on Windows)
        struct TreeDir
        {
            std::filesystem::path Path;
            std::shared_ptr<const std::vector<TreeChild>> Subdirs = std::make_shared<std::vector<TreeChild>>();   // (drawing keeps it while a click changes the tree)
            std::string Label;
            bool ReadOnly = false, PackageRoot = false;
            bool IsDirectory = false;
            uint64_t Epoch = 0;
            uint64_t Drawn = 0;   // the listing it was last drawn with: folders closed since then are not read again
        };
        // What reading a tree node has to know (copied: the reading runs on a worker thread)
        struct TreeRoots { std::filesystem::path Packages, EnginePackages, ProjectPackages; };
        static std::vector<Entry> ListFolder(const std::filesystem::path& folder, uint64_t& reads);
        static std::vector<Entry> SearchFolder(const std::filesystem::path& folder, const std::string& lowerCaseFilter, uint64_t& reads);
        static void ReadTreeDir(TreeDir& node, const TreeRoots& roots, uint64_t& reads);
        TreeRoots GetTreeRoots() const;
        // The look at the disk once a second, on a worker thread: the open folder, the folders of the tree and the search. On the main thread a folder
        // of 400 files made one frame a second 30-50 ms long on Windows
        struct FolderScan
        {
            std::filesystem::path Folder, SearchRoot;
            std::string SearchFilter;   // empty: no search
            TreeRoots Roots;
            uint64_t Epoch = 0;         // the listing it was started from: a newer one makes the result useless
            bool Exists = false;
            std::vector<Entry> Entries, Found;
            std::vector<std::pair<std::string, TreeDir>> Tree;
            uint64_t Reads = 0;
        };
        static FolderScan RunScan(FolderScan scan);
        std::future<FolderScan> m_Scan;
        std::unordered_map<std::string, TreeDir> m_TreeCache;
        std::string m_CurrentKey;   // m_CurrentDirectory as text, this frame
        uint64_t m_TreeForcedEpoch = 1;   // folders read before this one are read again at once; later ones a few per frame
        int m_TreeReadsLeft = 0;
        uint64_t m_ListingEpoch = 1;   // advances with every listing refresh: tree nodes read before it are read again
        bool m_CurrentExists = true;
        std::string m_SearchCacheFilter;
        uint64_t m_SearchCacheEpoch = 0;
        std::vector<Entry> m_SearchCache;
        std::vector<Entry> m_ResultEntries;   // m_Results as entries, read again with every listing
        uint64_t m_ResultEntriesEpoch = 0;
        // The line below the assets: the selected asset, read with the listing
        std::filesystem::path m_StatusPath;
        AssetTypeInfo m_StatusInfo{};
        std::string m_StatusName, m_StatusSize;   // (no size: a folder)
        uint64_t m_StatusEpoch = 0;
        int m_DrawnItems = 0, m_DrawnItemsLastFrame = 0;
        uint64_t m_FileSystemReads = 0;   // folder listings / emptiness / existence reads (automation: content expect_scans)

        // Preview cache
        struct Thumbnail
        {
            std::shared_ptr<Texture2D> Texture;
            std::filesystem::file_time_type WriteTime{};
            uintmax_t Size = 0;   // a file replaced by another one of the same time (FileSystem::FileStamp)
            bool Failed = false;
        };
        std::unordered_map<std::string, Thumbnail> m_Thumbnails;
        int m_ThumbnailLoadsThisFrame = 0;

        // Selection / renaming
        std::filesystem::path m_SelectedPath;
        std::string m_SelectedSlice;                 // the selected slice of the image (> arrow)
        std::string m_PendingInspectorSlice;         // the slice that goes to the Inspector when the mouse is released
        std::set<std::string> m_ExpandedSheets;      // the images with the > arrow open
        std::filesystem::path m_PendingInspectorAsset;   // clicked, opens in the Inspector on release
        std::filesystem::path m_RenamingPath;
        char m_RenameBuffer[256] = {};
        int m_RenameFrame = 0;
        std::filesystem::path m_PendingDelete;
        bool m_OpenDeleteModal = false;

        // View
        float m_ThumbnailSize = 84.0f;
        bool m_ListView = false;
        char m_Search[128] = {};
        bool m_Focused = false;
        float m_TreeWidth = 210.0f;

        FileOpenCallbackFn m_FileOpenCallback;
        FileOpenCallbackFn m_SpriteEditorCallback;

        // Asset clipboard (Asset Options: Cut / Copy / Paste)
        std::vector<std::filesystem::path> m_Clipboard;
        bool m_ClipboardCut = false;
        // Menu search
        char m_MenuSearch[96] = {};
        // Result view
        std::string m_ResultsTitle;
        std::vector<std::filesystem::path> m_Results;
        // Package windows
        struct PackageItem
        {
            std::string Path;        // relative to the project root
            bool Selected = true;
            bool Exists = false;     // on import: already in the project (overwritten)
            size_t Size = 0;
        };
        bool m_ExportOpen = false;
        bool m_ExportDependencies = true;
        std::vector<std::filesystem::path> m_ExportRoots;
        std::vector<PackageItem> m_ExportItems;
        bool m_ImportOpen = false;
        std::string m_ImportFile;
        std::vector<PackageItem> m_ImportItems;
        std::vector<std::pair<std::string, std::vector<uint8_t>>> m_ImportData;
        // Properties windows (Alt+P)
        std::vector<std::filesystem::path> m_PropertyWindows;
        // Reveal / Select: scroll once so the selected asset is visible (Unity "ping")
        bool m_ScrollToSelected = false;
    };
}
