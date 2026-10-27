#pragma once

#include "Scene/Scene.h"
#include <memory>
#include <string>

namespace Conqueror::Editor
{
    class AIPanel
    {
    public:
        AIPanel();
        ~AIPanel() = default;

        void SetContext(const std::shared_ptr<Scene>& scene) { m_ActiveScene = scene; }
        void OnImGuiRender(bool* pOpen = nullptr);

    private:
        std::shared_ptr<Scene> m_ActiveScene;
        void DrawConnect();
        void DrawChat();
        void DrawMCP();
        std::string m_MCPError;

        enum class Page { Home, ApiKey, Subscription };
        Page m_Page = Page::Home;
        int m_Vendor = 0;                    // AI::ApiVendor order
        char m_InputBuffer[512] = "";
        char m_ApiKeyBuffer[256] = "";
        char m_BaseUrlBuffer[256] = "";
        bool m_AutoScroll = true;
    };
}
