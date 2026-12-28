#pragma once

#include "Core/Base/Base.h"
#include "AIProvider.h"
#include "AIAuth.h"
#include "Providers/ApiKeyProvider.h"
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <queue>
#include <mutex>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::AI
{
    class CQ_API AIManager
    {
    public:
        static AIManager& Get();

        void Init();
        void Shutdown();

        // Active provider: the selected extension's model or the provider connected with the user's API
        // key
        AIProvider* GetProvider();
        bool IsLoggedIn() const;

        // 267: the user's own API key. The key is verified in the background against the provider's model list; saved on success
        enum class ConnectState { Idle, Connecting, Failed };
        void ConnectApi(ApiVendor vendor, const std::string& apiKey, const std::string& baseUrl = "");
        ConnectState GetConnectState() const { return m_ConnectState; }
        ApiKeyProvider* GetApiProvider() { return m_Provider.get(); }
        // Leaves the active source: an extension (a saved API key stays connected) or the API key, which is deleted from this computer
        void Logout();

        // The extensions' providers (Claude Code, Antigravity ... downloadable extensions): they only show as a separate group in
        // the model selector of the same panel, they do not open a panel of their own. Billing is on the extension's own account
        struct ExtensionProvider { std::string Name; std::unique_ptr<AIProvider> Provider; };
        void RegisterExtensionProvider(const std::string& name, std::unique_ptr<AIProvider> provider);
        void UnregisterExtensionProvider(const std::string& name);
        const std::vector<ExtensionProvider>& GetExtensionProviders() const { return m_Extensions; }
        // source -1: the API provider, 0..: the extension index
        void SelectModel(int source, const std::string& model);
        int GetActiveSource() const { return m_ActiveSource; }

        void SendUserMessage(Scene* activeScene, const std::string& message, std::function<void(const std::string& response)> onComplete);
        void Update();
        
        const std::vector<ChatMessage>& GetHistory() const { return m_History; }
        void ClearHistory();

        const std::vector<std::string>& GetToolLogs() const { return m_ToolLogs; }
        const std::string& GetLastAuthMessage() const { return m_LastAuthMessage; }

    private:
        AIManager() = default;
        ~AIManager() = default;

        void SaveSettings();

        std::unique_ptr<ApiKeyProvider> m_Provider;
        std::vector<ExtensionProvider> m_Extensions;
        int m_ActiveSource = -1;
        // The chosen extension by name (saved): the extension is registered after Init and again whenever the add-ons are reloaded
        std::string m_ChosenExtension, m_ChosenExtensionModel;
        void ActivateChosenExtension();
        ConnectState m_ConnectState = ConnectState::Idle;
        std::vector<ChatMessage> m_History;
        std::vector<std::string> m_ToolLogs;
        std::string m_LastAuthMessage;
        bool m_Initialized = false;

        std::mutex m_QueueMutex;
        std::queue<std::function<void()>> m_MainThreadQueue;
    };
}
