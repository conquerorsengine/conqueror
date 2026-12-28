#pragma once

#include "../AIProvider.h"
#include <mutex>
#include <string>
#include <vector>

namespace Conqueror::AI
{
    // 267: the provider of the "Claude Code" extension. Runs the unmodified Claude Code program (claude) that the user installed themselves
    // in print mode (--print --output-format stream-json); the sign-in and billing are on the user's own Claude account, the engine sees no
    // credentials. Claude Code edits the scene through the editor's MCP server (only that server's tools and the read tools are allowed).
    // While the extension is enabled it shows as a separate group in the AI panel's model selector
    class CQ_API ClaudeCodeProvider : public AIProvider
    {
    public:
        bool Authenticate(const std::string&) override { return true; }
        bool IsAuthenticated() const override { return true; }
        std::string GetApiKey() const override { return std::string(); }

        std::string SendChat(const std::vector<ChatMessage>& messages, const std::vector<ToolDefinition>& tools,
                             StreamingCallback streamCb = nullptr) override;

        std::string GetProviderName() const override { return "Claude Code"; }
        std::string GetSummary() const override
        {
            return "Runs the Claude Code program installed on this computer, with your own Claude sign-in. No API key is needed.";
        }
        std::vector<std::string> GetAvailableModels() const override { return { "default", "opus", "sonnet", "fable", "haiku" }; }
        void SetSelectedModel(const std::string& model) override;
        std::string GetSelectedModel() const override;
        void Logout() override;

    private:
        mutable std::mutex m_Mutex;
        std::string m_Model = "default";
        std::string m_SessionId;   // the conversation continues in Claude Code's own session (--resume)
    };
}
