#include "AIAuth.h"
#include "Core/Logging/Log.h"
#include "Core/Utils/Platform.h"
#include "AIJson.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <cstring>
#include <vector>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <aclapi.h>
#else
    #include <cerrno>
    #include <fcntl.h>
    #include <sys/stat.h>
    #include <unistd.h>
#endif

namespace Conqueror::AI
{
    namespace
    {
        bool WriteOwnerOnlyAtomic(const std::filesystem::path& path, const std::string& data, std::string& errOut)
        {
#if defined(_WIN32)
            const std::filesystem::path tmpPath = path.parent_path() /
                (path.filename().string() + ".tmp." + std::to_string(GetCurrentProcessId()));

            HANDLE token = nullptr;
            if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
            {
                errOut = "OpenProcessToken failed (" + std::to_string(GetLastError()) + ")";
                return false;
            }

            DWORD needed = 0;
            GetTokenInformation(token, TokenUser, nullptr, 0, &needed);
            if (needed == 0)
            {
                const DWORD err = GetLastError();
                CloseHandle(token);
                errOut = "GetTokenInformation size failed (" + std::to_string(err) + ")";
                return false;
            }

            std::vector<BYTE> tokenBuf(needed);
            if (!GetTokenInformation(token, TokenUser, tokenBuf.data(), needed, &needed))
            {
                const DWORD err = GetLastError();
                CloseHandle(token);
                errOut = "GetTokenInformation failed (" + std::to_string(err) + ")";
                return false;
            }
            CloseHandle(token);

            auto* tokenUser = reinterpret_cast<TOKEN_USER*>(tokenBuf.data());
            EXPLICIT_ACCESSW ea{};
            ea.grfAccessPermissions = FILE_ALL_ACCESS;
            ea.grfAccessMode = SET_ACCESS;
            ea.grfInheritance = NO_INHERITANCE;
            ea.Trustee.TrusteeForm = TRUSTEE_IS_SID;
            ea.Trustee.TrusteeType = TRUSTEE_IS_USER;
            ea.Trustee.ptstrName = reinterpret_cast<LPWSTR>(tokenUser->User.Sid);

            PACL dacl = nullptr;
            const DWORD aclErr = SetEntriesInAclW(1, &ea, nullptr, &dacl);
            if (aclErr != ERROR_SUCCESS)
            {
                errOut = "SetEntriesInAclW failed (" + std::to_string(aclErr) + ")";
                return false;
            }

            SECURITY_DESCRIPTOR sd{};
            if (!InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) ||
                !SetSecurityDescriptorDacl(&sd, TRUE, dacl, FALSE) ||
                !SetSecurityDescriptorControl(&sd, SE_DACL_PROTECTED, SE_DACL_PROTECTED))
            {
                const DWORD err = GetLastError();
                LocalFree(dacl);
                errOut = "Security descriptor setup failed (" + std::to_string(err) + ")";
                return false;
            }

            SECURITY_ATTRIBUTES sa{};
            sa.nLength = sizeof(sa);
            sa.lpSecurityDescriptor = &sd;
            sa.bInheritHandle = FALSE;

            DeleteFileW(tmpPath.c_str());
            HANDLE file = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, &sa, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            LocalFree(dacl);
            if (file == INVALID_HANDLE_VALUE)
            {
                errOut = "CreateFileW failed (" + std::to_string(GetLastError()) + ")";
                return false;
            }

            size_t offset = 0;
            bool writeOk = true;
            while (offset < data.size())
            {
                DWORD written = 0;
                const DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size() - offset, 1u << 20));
                if (!WriteFile(file, data.data() + offset, chunk, &written, nullptr) || written == 0)
                {
                    errOut = "WriteFile failed (" + std::to_string(GetLastError()) + ")";
                    writeOk = false;
                    break;
                }
                offset += written;
            }
            const BOOL closed = CloseHandle(file);
            if (!writeOk || !closed)
            {
                if (writeOk && !closed)
                    errOut = "CloseHandle failed (" + std::to_string(GetLastError()) + ")";
                DeleteFileW(tmpPath.c_str());
                return false;
            }

            if (!MoveFileExW(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
            {
                errOut = "MoveFileExW failed (" + std::to_string(GetLastError()) + ")";
                DeleteFileW(tmpPath.c_str());
                return false;
            }
            return true;
#else
            const std::filesystem::path tmpPath = path.parent_path() /
                (path.filename().string() + ".tmp." + std::to_string(::getpid()));

            const int fd = ::open(tmpPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
            if (fd < 0)
            {
                errOut = std::string("open failed: ") + std::strerror(errno);
                return false;
            }
            if (::fchmod(fd, 0600) != 0)
            {
                errOut = std::string("fchmod failed: ") + std::strerror(errno);
                ::close(fd);
                ::unlink(tmpPath.c_str());
                return false;
            }

            size_t offset = 0;
            while (offset < data.size())
            {
                const ssize_t n = ::write(fd, data.data() + offset, data.size() - offset);
                if (n < 0)
                {
                    if (errno == EINTR)
                        continue;
                    errOut = std::string("write failed: ") + std::strerror(errno);
                    ::close(fd);
                    ::unlink(tmpPath.c_str());
                    return false;
                }
                if (n == 0)
                {
                    errOut = "write returned 0";
                    ::close(fd);
                    ::unlink(tmpPath.c_str());
                    return false;
                }
                offset += static_cast<size_t>(n);
            }
            if (::close(fd) != 0)
            {
                errOut = std::string("close failed: ") + std::strerror(errno);
                ::unlink(tmpPath.c_str());
                return false;
            }
            if (::rename(tmpPath.c_str(), path.c_str()) != 0)
            {
                errOut = std::string("rename failed: ") + std::strerror(errno);
                ::unlink(tmpPath.c_str());
                return false;
            }
            return true;
#endif
        }
    }

    std::filesystem::path AIAuth::GetAuthFilePath()
    {
        // On Windows HOME is often missing: the user folder from the Known Folder
        // (Platform::GetUserHomeDirectory)
        std::string homeDir = Platform::GetUserHomeDirectory();
        if (homeDir.empty())
            homeDir = ".";

        std::filesystem::path dir = std::filesystem::path(homeDir) / ".conqueror_engine";
        std::filesystem::create_directories(dir);
        return dir / "ai_auth.json";
    }

    void AIAuth::SaveCredentials(const AIAuthCredentials& creds)
    {
        try
        {
            auto path = GetAuthFilePath();
            std::ostringstream payload;
            payload << "{\n";
            payload << "  \"mode\": " << Json::Quote(creds.Mode) << ",\n";
            payload << "  \"provider\": " << Json::Quote(creds.ProviderName) << ",\n";
            payload << "  \"apiKey\": " << Json::Quote(creds.ApiKey) << ",\n";
            payload << "  \"baseUrl\": " << Json::Quote(creds.BaseUrl) << ",\n";
            payload << "  \"selectedModel\": " << Json::Quote(creds.SelectedModel) << ",\n";
            payload << "  \"isLoggedIn\": " << (creds.IsLoggedIn ? "true" : "false") << "\n";
            payload << "}\n";

            std::string err;
            if (!WriteOwnerOnlyAtomic(path, payload.str(), err))
            {
                CQ_CORE_ERROR("Failed to save AI credentials securely: {0}", err);
                return;
            }
            CQ_CORE_INFO("AI settings saved to {0}", path.string());
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("Failed to save AI credentials: {0}", e.what());
        }
    }

    AIAuthCredentials AIAuth::LoadCredentials()
    {
        AIAuthCredentials creds;
        try
        {
            auto path = GetAuthFilePath();
            if (!std::filesystem::exists(path)) return creds;
            std::ifstream file(path);
            if (!file.is_open()) return creds;
            std::stringstream ss;
            ss << file.rdbuf();
            JsonValue v;
            if (!Json::Parse(ss.str(), v) || !v.IsObject())
                return creds;
            creds.Mode = v.GetString("mode");
            creds.ProviderName = v.GetString("provider");
            creds.ApiKey = v.GetString("apiKey");
            creds.BaseUrl = v.GetString("baseUrl");
            creds.SelectedModel = v.GetString("selectedModel");
            const JsonValue* logged = v.Get("isLoggedIn");
            creds.IsLoggedIn = logged && logged->Kind == JsonValue::Type::Bool && logged->Bool;
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("Failed to load AI credentials: {0}", e.what());
        }
        return creds;
    }

    void AIAuth::ClearCredentials()
    {
        try
        {
            auto path = GetAuthFilePath();
            std::error_code ec;
            std::filesystem::remove(path, ec);
            if (ec)
                CQ_CORE_ERROR("Failed to clear AI credentials: {0}", ec.message());
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("Failed to clear AI credentials: {0}", e.what());
        }
    }
}
