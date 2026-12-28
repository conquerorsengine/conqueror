#include "AIAuth.h"
#include "Core/Logging/Log.h"
#include "Core/Utils/Platform.h"
#include "AIJson.h"
#include <fstream>
#include <sstream>
#include <cstdlib>

namespace Conqueror::AI
{
    std::filesystem::path AIAuth::GetAuthFilePath()
    {
        // CQ_AI_SETTINGS_DIR: another folder for the AI settings (the tests never touch the user's own key)
        if (const char* dir = std::getenv("CQ_AI_SETTINGS_DIR"); dir && *dir)
        {
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            return std::filesystem::path(dir) / "ai_auth.json";
        }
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
            std::ofstream file(path, std::ios::trunc);
            if (!file.is_open()) return;
            // The key only in a file readable by the user alone (0600); the permission is narrowed before the
            // content is written
            std::error_code ec;
            std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                         std::filesystem::perm_options::replace, ec);
            file << "{\n";
            file << "  \"mode\": " << Json::Quote(creds.Mode) << ",\n";
            file << "  \"provider\": " << Json::Quote(creds.ProviderName) << ",\n";
            file << "  \"apiKey\": " << Json::Quote(creds.ApiKey) << ",\n";
            file << "  \"baseUrl\": " << Json::Quote(creds.BaseUrl) << ",\n";
            file << "  \"selectedModel\": " << Json::Quote(creds.SelectedModel) << ",\n";
            file << "  \"extension\": " << Json::Quote(creds.Extension) << ",\n";
            file << "  \"extensionModel\": " << Json::Quote(creds.ExtensionModel) << ",\n";
            file << "  \"isLoggedIn\": " << (creds.IsLoggedIn ? "true" : "false") << "\n";
            file << "}\n";
            file.close();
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
            creds.Extension = v.GetString("extension");
            creds.ExtensionModel = v.GetString("extensionModel");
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
            if (std::filesystem::exists(path))
            {
                std::filesystem::remove(path);
            }
        }
        catch (...) {}
    }
}
