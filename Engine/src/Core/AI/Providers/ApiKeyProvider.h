#pragma once

#include "../AIProvider.h"
#include <string>
#include <vector>
#include <mutex>
#include <unordered_map>

namespace Conqueror::AI
{
    // 267: the provider working with the user's own API key (the "API key" option in the AI panel). The key stays only on the user's
    // machine (~/.conqueror_engine, 0600) and the requests go straight to the provider; billing is on the user's own account
    enum class ApiVendor
    {
        Anthropic,          // Claude (api.anthropic.com, Messages API)
        OpenAI,             // api.openai.com, Chat Completions
        Gemini,             // Google AI Studio (generativelanguage.googleapis.com)
        OpenRouter,         // openrouter.ai (one key for models of many companies; OpenAI-compatible API with a fixed address)
        OpenAICompatible    // Any OpenAI-compatible endpoint (OpenRouter, Groq, a local LM Studio / Ollama ...)
    };

    const char* ApiVendorId(ApiVendor vendor);           // name in the saved file ("anthropic" ...)
    const char* ApiVendorDisplayName(ApiVendor vendor);  // name in the UI
    bool ApiVendorFromId(const std::string& id, ApiVendor& out);

    class CQ_API ApiKeyProvider : public AIProvider
    {
    public:
        ApiKeyProvider(ApiVendor vendor, std::string baseUrl = "");
        ~ApiKeyProvider() override = default;

        bool Authenticate(const std::string& apiKey) override;
        bool IsAuthenticated() const override { return !m_ApiKey.empty(); }
        std::string GetApiKey() const override { return m_ApiKey; }

        std::string SendChat(const std::vector<ChatMessage>& messages,
                             const std::vector<ToolDefinition>& tools,
                             StreamingCallback streamCb = nullptr) override;

        std::string GetProviderName() const override { return ApiVendorDisplayName(m_Vendor); }
        std::vector<std::string> GetAvailableModels() const override;
        void SetSelectedModel(const std::string& model) override;
        std::string GetSelectedModel() const override;
        void Logout() override;

        ApiVendor GetVendor() const { return m_Vendor; }
        const std::string& GetBaseUrl() const { return m_BaseUrl; }

        // Verifies the key against the provider's model list (a network request; called in the background). Returns an
        // error text on failure
        bool Verify(std::string& error);

    private:
        std::string ApiRoot() const;
        void Headers(std::unordered_map<std::string, std::string>& h) const;

        ApiVendor m_Vendor;
        std::string m_BaseUrl;
        std::string m_ApiKey;
        mutable std::mutex m_Mutex;
        std::vector<std::string> m_Models;
        std::string m_SelectedModel;
    };
}
