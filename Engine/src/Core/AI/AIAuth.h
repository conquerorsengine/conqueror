#pragma once

#include "Core/Base/Base.h"
#include <string>
#include <filesystem>

namespace Conqueror::AI
{
    struct AIAuthCredentials
    {
        std::string Mode;               // "api": the user's own API key (267); "subscription" later
        std::string ProviderName;       // The API provider's id (anthropic, openai, gemini, openai-compatible)
        std::string ApiKey;
        std::string BaseUrl;            // OpenAI-compatible endpoint
        std::string SelectedModel;
        bool IsLoggedIn = false;
        // The extension the panel was left on (Claude Code) and its model: chosen again when the extension is loaded. Independent of the API key
        std::string Extension;
        std::string ExtensionModel;
    };

    class CQ_API AIAuth
    {
    public:
        static void SaveCredentials(const AIAuthCredentials& creds);
        static AIAuthCredentials LoadCredentials();
        static std::filesystem::path GetAuthFilePath();
        static void ClearCredentials();
    };
}
