#include "FileSystem.h"
#include "Core/Logging/Log.h"

#include <chrono>
#include <fstream>
#include <sstream>
#include <unordered_map>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <direct.h>
    #define getcwd _getcwd
    // windows.h macros clash with FileSystem members (DeleteFile->DeleteFileA etc.)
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
#else
    #include <unistd.h>
    #include <limits.h>
    #include "Core/Utils/SelfExecutable.h"
#endif

namespace Conqueror
{
    namespace FileSystem
    {
        bool Exists(const std::string& path)
        {
            return std::filesystem::exists(path);
        }

        bool IsFile(const std::string& path)
        {
            return std::filesystem::is_regular_file(path);
        }

        bool IsDirectory(const std::string& path)
        {
            return std::filesystem::is_directory(path);
        }

        bool ReadFile(const std::string& path, std::string& outContent)
        {
            std::ifstream file(path, std::ios::in);
            if (!file.is_open())
            {
                CQ_CORE_ERROR("Failed to open file: {0}", path);
                return false;
            }

            std::stringstream buffer;
            buffer << file.rdbuf();
            outContent = buffer.str();
            file.close();
            return true;
        }

        bool ReadFileBinary(const std::string& path, std::vector<uint8_t>& outData)
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (!file.is_open())
            {
                CQ_CORE_ERROR("Failed to open file: {0}", path);
                return false;
            }

            size_t size = file.tellg();
            file.seekg(0, std::ios::beg);

            outData.resize(size);
            file.read(reinterpret_cast<char*>(outData.data()), size);
            file.close();
            return true;
        }

        bool WriteFile(const std::string& path, const std::string& content)
        {
            std::ofstream file(path, std::ios::out | std::ios::trunc);
            if (!file.is_open())
            {
                CQ_CORE_ERROR("Failed to create file: {0}", path);
                return false;
            }

            file << content;
            file.close();
            return true;
        }

        bool WriteFileBinary(const std::string& path, const std::vector<uint8_t>& data)
        {
            std::ofstream file(path, std::ios::binary | std::ios::trunc);
            if (!file.is_open())
            {
                CQ_CORE_ERROR("Failed to create file: {0}", path);
                return false;
            }

            file.write(reinterpret_cast<const char*>(data.data()), data.size());
            file.close();
            return true;
        }

        bool CreateDirectory(const std::string& path)
        {
            return std::filesystem::create_directory(path);
        }

        bool CreateDirectories(const std::string& path)
        {
            return std::filesystem::create_directories(path);
        }

        bool DeleteFile(const std::string& path)
        {
            return std::filesystem::remove(path);
        }

        bool DeleteDirectory(const std::string& path, bool recursive)
        {
            if (recursive)
                return std::filesystem::remove_all(path) > 0;
            else
                return std::filesystem::remove(path);
        }

        bool CopyFile(const std::string& src, const std::string& dest, bool overwrite)
        {
            auto options = overwrite ? std::filesystem::copy_options::overwrite_existing 
                                     : std::filesystem::copy_options::none;
            
            try
            {
                std::filesystem::copy_file(src, dest, options);
                return true;
            }
            catch (const std::exception& e)
            {
                CQ_CORE_ERROR("Failed to copy file: {0}", e.what());
                return false;
            }
        }

        bool MoveFile(const std::string& src, const std::string& dest)
        {
            try
            {
                std::filesystem::rename(src, dest);
                return true;
            }
            catch (const std::exception& e)
            {
                CQ_CORE_ERROR("Failed to move file: {0}", e.what());
                return false;
            }
        }

        bool Rename(const std::string& oldPath, const std::string& newPath)
        {
            return MoveFile(oldPath, newPath);
        }

        uint64_t GetFileSize(const std::string& path)
        {
            try
            {
                return std::filesystem::file_size(path);
            }
            catch (...)
            {
                return 0;
            }
        }

        uint64_t GetLastWriteTime(const std::string& path)
        {
            try
            {
                auto ftime = std::filesystem::last_write_time(path);
                return ftime.time_since_epoch().count();
            }
            catch (...)
            {
                return 0;
            }
        }

        std::string GetExtension(const std::string& path)
        {
            return std::filesystem::path(path).extension().string();
        }

        std::string GetFileName(const std::string& path)
        {
            return std::filesystem::path(path).filename().string();
        }

        std::string GetFileNameWithoutExtension(const std::string& path)
        {
            return std::filesystem::path(path).stem().string();
        }

        std::string GetDirectoryPath(const std::string& path)
        {
            return std::filesystem::path(path).parent_path().string();
        }

        std::string ChangeExtension(const std::string& path, const std::string& extension)
        {
            std::filesystem::path p(path);
            return p.replace_extension(extension).string();
        }

        std::string GetAbsolutePath(const std::string& path)
        {
            return std::filesystem::absolute(path).string();
        }

        std::string GetRelativePath(const std::string& path, const std::string& base)
        {
            return std::filesystem::relative(path, base).generic_string();
        }

        namespace
        {
            struct Remembered
            {
                std::filesystem::path Path;
                std::chrono::steady_clock::time_point Until;
            };
            using RememberedPaths = std::unordered_map<std::filesystem::path::string_type, Remembered>;

            template<typename Ask>
            const std::filesystem::path& Remember(RememberedPaths& paths, const std::filesystem::path::string_type& key, Ask&& ask)
            {
                const auto now = std::chrono::steady_clock::now();
                if (paths.size() > 4096)
                    paths.clear();
                Remembered& r = paths[key];
                if (now >= r.Until)
                {
                    r.Path = ask();
                    r.Until = now + std::chrono::seconds(1);
                }
                return r.Path;
            }
        }

        std::filesystem::path CanonicalPath(const std::filesystem::path& path)
        {
            thread_local RememberedPaths s_Paths;
            return Remember(s_Paths, path.native(), [&] {
                std::error_code ec;
                std::filesystem::path p = std::filesystem::weakly_canonical(path, ec);
                return ec ? std::filesystem::path() : p;
            });
        }

        std::filesystem::path RelativePath(const std::filesystem::path& path, const std::filesystem::path& base)
        {
            thread_local RememberedPaths s_Paths;
            std::filesystem::path::string_type key = path.native();
            key += (std::filesystem::path::value_type)'\n';
            key += base.native();
            return Remember(s_Paths, key, [&] {
                std::error_code ec;
                std::filesystem::path p = std::filesystem::relative(path, base, ec);
                return ec ? std::filesystem::path() : p;
            });
        }

        std::string CombinePaths(const std::string& path1, const std::string& path2)
        {
            return (std::filesystem::path(path1) / path2).string();
        }

        std::string NormalizePath(const std::string& path)
        {
            return std::filesystem::path(path).lexically_normal().string();
        }

        bool IsRelativePath(const std::string& path)
        {
            return std::filesystem::path(path).is_relative();
        }

        bool IsAbsolutePath(const std::string& path)
        {
            return std::filesystem::path(path).is_absolute();
        }

        std::string ResolveResourcePath(const std::string& path)
        {
            if (path.empty())
                return path;

            std::string clean = path;
            // The "CQ:" virtual prefix is invalid on the filesystem, strip it.
            if (clean.rfind("CQ:", 0) == 0)
                clean = clean.substr(3);
            // Normalize Windows separators
            for (char& c : clean)
                if (c == '\\') c = '/';
            while (!clean.empty() && clean[0] == '/')
                clean.erase(clean.begin());

            std::error_code ec;
            std::filesystem::path direct(clean);
            if (std::filesystem::is_regular_file(direct, ec))
                return direct.string();

            std::vector<std::filesystem::path> bases;
            try { bases.push_back(std::filesystem::current_path()); } catch (...) {}
            std::string exeDir = GetExecutableDirectory();
            if (!exeDir.empty())
                bases.push_back(std::filesystem::path(exeDir));

            for (const auto& base : bases)
            {
                std::filesystem::path probe = base;
                for (int level = 0; level < 8; ++level)
                {
                    std::filesystem::path candidate = probe / clean;
                    std::error_code e2;
                    if (std::filesystem::is_regular_file(candidate, e2))
                        return candidate.string();
                    if (!probe.has_parent_path())
                        break;
                    auto parent = probe.parent_path();
                    if (parent == probe)
                        break;
                    probe = parent;
                }
            }
            return path;
        }

        std::vector<std::string> ListFiles(const std::string& directory, bool recursive)
        {
            std::vector<std::string> files;
            
            try
            {
                if (recursive)
                {
                    for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
                    {
                        if (entry.is_regular_file())
                            files.push_back(entry.path().string());
                    }
                }
                else
                {
                    for (const auto& entry : std::filesystem::directory_iterator(directory))
                    {
                        if (entry.is_regular_file())
                            files.push_back(entry.path().string());
                    }
                }
            }
            catch (const std::exception& e)
            {
                CQ_CORE_ERROR("Failed to list files: {0}", e.what());
            }
            
            return files;
        }

        std::vector<std::string> ListDirectories(const std::string& directory, bool recursive)
        {
            std::vector<std::string> directories;
            
            try
            {
                if (recursive)
                {
                    for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
                    {
                        if (entry.is_directory())
                            directories.push_back(entry.path().string());
                    }
                }
                else
                {
                    for (const auto& entry : std::filesystem::directory_iterator(directory))
                    {
                        if (entry.is_directory())
                            directories.push_back(entry.path().string());
                    }
                }
            }
            catch (const std::exception& e)
            {
                CQ_CORE_ERROR("Failed to list directories: {0}", e.what());
            }
            
            return directories;
        }

        std::vector<std::string> ListFilesWithExtension(const std::string& directory, const std::string& extension, bool recursive)
        {
            std::vector<std::string> files;
            
            try
            {
                if (recursive)
                {
                    for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
                    {
                        if (entry.is_regular_file() && entry.path().extension() == extension)
                            files.push_back(entry.path().string());
                    }
                }
                else
                {
                    for (const auto& entry : std::filesystem::directory_iterator(directory))
                    {
                        if (entry.is_regular_file() && entry.path().extension() == extension)
                            files.push_back(entry.path().string());
                    }
                }
            }
            catch (const std::exception& e)
            {
                CQ_CORE_ERROR("Failed to list files with extension: {0}", e.what());
            }
            
            return files;
        }

        std::string GetCurrentDirectory()
        {
            return std::filesystem::current_path().string();
        }

        bool SetCurrentDirectory(const std::string& path)
        {
            try
            {
                std::filesystem::current_path(path);
                return true;
            }
            catch (...)
            {
                return false;
            }
        }

        std::string GetExecutablePath()
        {
#ifdef _WIN32
            char buffer[MAX_PATH];
            GetModuleFileNameA(NULL, buffer, MAX_PATH);
            return std::string(buffer);
#else
            return SelfExecutablePath();
#endif
        }

        std::string GetExecutableDirectory()
        {
            return GetDirectoryPath(GetExecutablePath());
        }

        std::string GetTempDirectory()
        {
            return std::filesystem::temp_directory_path().string();
        }

        // FileWatcher implementation (basic stub)
        FileWatcher::FileWatcher(const std::string& path, FileWatchCallback callback)
            : m_Path(path), m_Callback(callback)
        {
        }

        FileWatcher::~FileWatcher()
        {
            Stop();
        }

        void FileWatcher::Start()
        {
            m_Watching = true;
            // Platform-specific implementation needed
        }

        void FileWatcher::Stop()
        {
            m_Watching = false;
        }
    }
}
