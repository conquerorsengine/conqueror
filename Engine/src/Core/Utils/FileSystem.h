#pragma once

#include "Core/Base/Base.h"
#include <string>
#include <vector>
#include <functional>
#include <filesystem>

// If windows.h was included first, its macros (DeleteFile->DeleteFileA etc.) break the declarations
// here; keep the header macro-proof in every case
#ifdef DeleteFile
    #undef DeleteFile
#endif
#ifdef CopyFile
    #undef CopyFile
#endif
#ifdef MoveFile
    #undef MoveFile
#endif
#ifdef CreateDirectory
    #undef CreateDirectory
#endif
#ifdef RemoveDirectory
    #undef RemoveDirectory
#endif
#ifdef GetCurrentDirectory
    #undef GetCurrentDirectory
#endif
#ifdef SetCurrentDirectory
    #undef SetCurrentDirectory
#endif
#ifdef GetTempPath
    #undef GetTempPath
#endif

namespace Conqueror
{
    namespace FileSystem
    {
        // File existence check
        CQ_API bool Exists(const std::string& path);
        CQ_API bool IsFile(const std::string& path);
        CQ_API bool IsDirectory(const std::string& path);

        // File read / write
        CQ_API bool ReadFile(const std::string& path, std::string& outContent);
        CQ_API bool ReadFileBinary(const std::string& path, std::vector<uint8_t>& outData);
        CQ_API bool WriteFile(const std::string& path, const std::string& content);
        CQ_API bool WriteFileBinary(const std::string& path, const std::vector<uint8_t>& data);

        // File / directory operations
        CQ_API bool CreateDirectory(const std::string& path);
        // macOS: a path inside a signed .app (always false elsewhere). Files written into it break its signature and an update replaces it:
        // logs, modules, the shader cache and settings go to the user's own folders, as with an AppImage
        CQ_API bool InsideAppBundle(const std::string& path);
        // Writes and removes a small file: the access bits alone are wrong for read-only mounts and Windows' Program Files
        CQ_API bool IsWritableDirectory(const std::string& path, bool create = false);
        CQ_API bool CreateDirectories(const std::string& path);
        CQ_API bool DeleteFile(const std::string& path);
        CQ_API bool DeleteDirectory(const std::string& path, bool recursive = false);
        CQ_API bool CopyFile(const std::string& src, const std::string& dest, bool overwrite = false);
        CQ_API bool MoveFile(const std::string& src, const std::string& dest);
        CQ_API bool Rename(const std::string& oldPath, const std::string& newPath);

        // File info
        CQ_API uint64_t GetFileSize(const std::string& path);
        CQ_API uint64_t GetLastWriteTime(const std::string& path);
        // Whether a file was changed or replaced since the last look. The write time alone does not tell: a copy keeps the time of its source on Windows (and
        // in file managers), and the files of one archive or checkout have the same one. Change is the moment the system last changed the file itself,
        // no copy or program sets it (0: the file system has none). One question to the system; nanoseconds, only to be compared with each other
        struct FileStamp
        {
            int64_t Write = 0, Change = 0;
            uint64_t Size = 0;
            bool operator==(const FileStamp&) const = default;
        };
        // false: there is no such file. With the last known stamp it is a quick look: Windows tells Write and Size without opening the file, and Change (which
        // costs several times as much) is only asked when one of them differs. Other systems tell everything at once
        CQ_API bool GetFileStamp(const std::string& path, FileStamp& stamp, const FileStamp* known = nullptr);
        CQ_API bool ChangedWithin(const FileStamp& stamp, int milliseconds);   // changed in the last ... ms: perhaps still being written
        CQ_API std::string GetExtension(const std::string& path);
        CQ_API std::string GetFileName(const std::string& path);
        CQ_API std::string GetFileNameWithoutExtension(const std::string& path);
        CQ_API std::string GetDirectoryPath(const std::string& path);
        CQ_API std::string ChangeExtension(const std::string& path, const std::string& extension);
        CQ_API std::string GetDirectoryPath(const std::string& path);

        // Path operations
        CQ_API std::string GetAbsolutePath(const std::string& path);
        CQ_API std::string GetRelativePath(const std::string& path, const std::string& base);
        CQ_API std::string CombinePaths(const std::string& path1, const std::string& path2);
        CQ_API std::string NormalizePath(const std::string& path);
        // std::filesystem::weakly_canonical / relative for code that runs every frame: they ask the disk about every folder of the path (20 calls and
        // more). The answer is remembered for a second (per thread). Empty: an error
        CQ_API std::filesystem::path CanonicalPath(const std::filesystem::path& path);
        CQ_API std::filesystem::path RelativePath(const std::filesystem::path& path, const std::filesystem::path& base);
        CQ_API bool IsAbsolutePath(const std::string& path);
        CQ_API bool IsRelativePath(const std::string& path);
        // Locate a resource regardless of CWD/exe location (Engine/src/..., Resources/..., CQ:...)
        CQ_API std::string ResolveResourcePath(const std::string& path);

        // Directory listing
        CQ_API std::vector<std::string> ListFiles(const std::string& directory, bool recursive = false);
        CQ_API std::vector<std::string> ListDirectories(const std::string& directory, bool recursive = false);
        CQ_API std::vector<std::string> ListFilesWithExtension(const std::string& directory, const std::string& extension, bool recursive = false);

        // Special directories
        CQ_API std::string GetCurrentDirectory();
        CQ_API bool SetCurrentDirectory(const std::string& path);
        CQ_API std::string GetExecutablePath();
        CQ_API std::string GetExecutableDirectory();
        CQ_API std::string GetTempDirectory();

        // File watching
        using FileWatchCallback = std::function<void(const std::string& path, bool created, bool modified, bool deleted)>;
        
        class CQ_API FileWatcher
        {
        public:
            FileWatcher(const std::string& path, FileWatchCallback callback);
            ~FileWatcher();

            void Start();
            void Stop();
            bool IsWatching() const { return m_Watching; }

        private:
            std::string m_Path;
            FileWatchCallback m_Callback;
            bool m_Watching = false;
        };
    }
}
