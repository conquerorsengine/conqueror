#include "AIPanel.h"
#include "Core/Base/Base.h"
#include "Core/AI/AIManager.h"
#include "Core/AI/MCPServer.h"
#include <imgui.h>
#include <cstring>
#include <algorithm>

namespace Conqueror::Editor
{
    AIPanel::AIPanel()
    {
    }

    void AIPanel::OnImGuiRender(bool* pOpen)
    {
        if (pOpen && !*pOpen) return;

        ImGui::SetNextWindowSize(ImVec2(400, 600), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("AI Assistant", pOpen))
        {
            ImGui::End();
            return;
        }
        // 267: a single AI panel. The choices at first: an installed AI extension (Claude Code: no API key), the user's own API key or the
        // Conqueror subscription (not yet available). Extensions do not open a separate panel, they are a card on the first page and a
        // group in the chat's model selector
        if (AI::AIManager::Get().IsLoggedIn())
            DrawChat();
        else
        {
            DrawConnect();
            ImGui::Spacing();
            ImGui::Separator();
            DrawMCP();
        }
        ImGui::End();
    }

    void AIPanel::DrawConnect()
    {
        auto& ai = AI::AIManager::Get();
        const float width = ImGui::GetContentRegionAvail().x;
        auto card = [&](const char* id, const char* title, const char* text, bool extension = false) {
            ImGui::PushID(id);
            const ImVec2 start = ImGui::GetCursorScreenPos();
            const float wrap = width - 24.0f;
            const ImVec2 textSize = ImGui::CalcTextSize(text, nullptr, false, wrap);
            const float height = ImGui::GetTextLineHeight() + textSize.y + 30.0f;
            const bool clicked = ImGui::InvisibleButton(extension ? (std::string("##card ") + title).c_str() : "##card", ImVec2(width, height));
            const bool hovered = ImGui::IsItemHovered();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(start, ImVec2(start.x + width, start.y + height),
                              ImGui::GetColorU32(hovered ? ImGuiCol_ButtonHovered : ImGuiCol_FrameBg), 6.0f);
            dl->AddText(ImVec2(start.x + 12.0f, start.y + 10.0f), ImGui::GetColorU32(ImGuiCol_Text), title);
            dl->AddText(nullptr, 0.0f, ImVec2(start.x + 12.0f, start.y + 16.0f + ImGui::GetTextLineHeight()),
                        ImGui::GetColorU32(ImGuiCol_TextDisabled), text, nullptr, wrap);
            ImGui::PopID();
            ImGui::Spacing();
            return clicked;
        };

        ImGui::Spacing();
        if (m_Page == Page::Home)
        {
            ImGui::TextUnformatted("Connect an AI model");
            ImGui::Spacing();
            // The installed and enabled extensions first: they were only in the chat's model list, which nobody could open without an API key
            const auto& extensions = ai.GetExtensionProviders();
            for (size_t e = 0; e < extensions.size(); ++e)
            {
                if (!extensions[e].Provider)
                    continue;
                const std::string summary = extensions[e].Provider->GetSummary();
                if (card(extensions[e].Name.c_str(), extensions[e].Name.c_str(), summary.empty() ? "Installed AI extension." : summary.c_str(), true))
                {
                    ai.SelectModel((int)e, extensions[e].Provider->GetSelectedModel());
                    return;
                }
            }
            if (card("api", "API key", "Use your own key from Anthropic (Claude), OpenAI, Google Gemini, OpenRouter or any OpenAI-compatible service. "
                                       "Requests go straight to that provider and are billed to your account there."))
                m_Page = Page::ApiKey;
            if (card("sub", "Conqueror subscription", "Plans are not available yet."))
                m_Page = Page::Subscription;
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("Installed AI extensions appear here and in the chat's model list.");
            ImGui::PopStyleColor();
            return;
        }

        if (ImGui::SmallButton("< Back"))
        {
            m_Page = Page::Home;
            return;
        }
        ImGui::Spacing();
        if (m_Page == Page::Subscription)
        {
            ImGui::TextUnformatted("Conqueror subscription");
            ImGui::Spacing();
            ImGui::TextWrapped("Subscription plans are not available yet.");
            return;
        }

        // API key
        const AI::ApiVendor vendors[] = { AI::ApiVendor::Anthropic, AI::ApiVendor::OpenAI, AI::ApiVendor::Gemini, AI::ApiVendor::OpenRouter, AI::ApiVendor::OpenAICompatible };
        constexpr int kVendorCount = (int)(sizeof(vendors) / sizeof(vendors[0]));
        m_Vendor = std::clamp(m_Vendor, 0, kVendorCount - 1);
        ImGui::TextUnformatted("Provider");
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##Vendor", AI::ApiVendorDisplayName(vendors[m_Vendor])))
        {
            for (int i = 0; i < kVendorCount; ++i)
                if (ImGui::Selectable(AI::ApiVendorDisplayName(vendors[i]), i == m_Vendor))
                    m_Vendor = i;
            ImGui::EndCombo();
        }
        const bool compatible = vendors[m_Vendor] == AI::ApiVendor::OpenAICompatible;
        if (compatible)
        {
            ImGui::TextUnformatted("Base URL");
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##BaseUrl", "https://openrouter.ai/api/v1  or  http://localhost:11434/v1", m_BaseUrlBuffer, sizeof(m_BaseUrlBuffer));
        }
        ImGui::TextUnformatted(compatible ? "API key (optional for local servers)" : "API key");
        ImGui::SetNextItemWidth(-1.0f);
        const bool enter = ImGui::InputText("##ApiKey", m_ApiKeyBuffer, sizeof(m_ApiKeyBuffer), ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::TextDisabled("The key is stored only on this computer, readable by your user account.");
        ImGui::Spacing();
        const bool busy = ai.GetConnectState() == AI::AIManager::ConnectState::Connecting;
        ImGui::BeginDisabled(busy);
        if (ImGui::Button(busy ? "Connecting..." : "Connect", ImVec2(-1.0f, 32.0f)) || (enter && !busy))
        {
            ai.ConnectApi(vendors[m_Vendor], m_ApiKeyBuffer, compatible ? std::string(m_BaseUrlBuffer) : std::string());
        }
        ImGui::EndDisabled();
        const std::string& message = ai.GetLastAuthMessage();
        if (!message.empty())
        {
            ImGui::Spacing();
            const bool failed = ai.GetConnectState() == AI::AIManager::ConnectState::Failed;
            ImGui::PushStyleColor(ImGuiCol_Text, failed ? ImVec4(0.95f, 0.45f, 0.40f, 1.0f) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", message.c_str());
            ImGui::PopStyleColor();
        }
        // Once connected the key is wiped from memory (so it does not stay on screen while the
        // panel is closed)
        if (ai.IsLoggedIn())
        {
            std::memset(m_ApiKeyBuffer, 0, sizeof(m_ApiKeyBuffer));
            m_Page = Page::Home;
        }
    }

    void AIPanel::DrawMCP()
    {
        // MCP server: external agents like Claude Code use the editor's tools (objects in the scene, components, lights, materials
        // ...)
        auto& mcp = AI::MCPServer::Get();
        if (!ImGui::CollapsingHeader("MCP server for external agents"))
            return;
        bool running = mcp.IsRunning();
        if (ImGui::Checkbox("Run on this computer only (127.0.0.1)", &running))
        {
            bool saved = false;
            uint16_t port = AI::MCPServer::DefaultPort;
            mcp.LoadSettings(saved, port);
            if (running)
            {
                std::string error;
                m_MCPError.clear();
                if (!mcp.Start(port, error))
                    m_MCPError = error;
            }
            else
                mcp.Stop();
            mcp.SaveSettings(mcp.IsRunning(), port);
        }
        if (!m_MCPError.empty())
            ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.40f, 1.0f), "%s", m_MCPError.c_str());
        if (mcp.IsRunning())
        {
            ImGui::TextDisabled("%s  (%llu tool calls)", mcp.GetEndpoint().c_str(), (unsigned long long)mcp.GetCallCount());
            if (ImGui::Button("Copy command for Claude Code"))
                ImGui::SetClipboardText(mcp.GetClaudeCodeCommand().c_str());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("claude mcp add --transport http ... with this editor's private token");
            ImGui::SameLine();
            if (ImGui::Button("Copy token"))
                ImGui::SetClipboardText(mcp.GetToken().c_str());
        }
        ImGui::TextWrapped("Agents such as Claude Code can read and edit the open scene through this server. Every request must carry "
                           "this editor's private token; it never leaves this computer.");
    }

    void AIPanel::DrawChat()
    {
        auto& aiManager = AI::AIManager::Get();
        AI::AIProvider* provider = aiManager.GetProvider();
        if (provider)
        {
            // Model selector: the API provider's models and the installed extensions' models (each in its own
            // group)
            const std::string currentModel = provider->GetSelectedModel();
            const int active = aiManager.GetActiveSource();
            std::string label = currentModel.empty() ? std::string("Select a model") : currentModel;
            if (active >= 0 && active < (int)aiManager.GetExtensionProviders().size())
                label = aiManager.GetExtensionProviders()[(size_t)active].Name + ": " + label;
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 100.0f);
            if (ImGui::BeginCombo("##ModelSelect", label.c_str(), ImGuiComboFlags_HeightLarge))
            {
                if (AI::ApiKeyProvider* api = aiManager.GetApiProvider())
                {
                    ImGui::SeparatorText(api->GetProviderName().c_str());
                    const auto models = api->GetAvailableModels();
                    if (models.empty())
                        ImGui::TextDisabled("Loading models...");
                    for (const auto& model : models)
                    {
                        ImGui::PushID(model.c_str());
                        if (ImGui::Selectable(model.c_str(), active < 0 && model == api->GetSelectedModel()))
                            aiManager.SelectModel(-1, model);
                        ImGui::PopID();
                    }
                }
                const auto& extensions = aiManager.GetExtensionProviders();
                for (size_t e = 0; e < extensions.size(); ++e)
                {
                    if (!extensions[e].Provider)
                        continue;
                    ImGui::PushID((int)e);
                    ImGui::SeparatorText(extensions[e].Name.c_str());
                    for (const auto& model : extensions[e].Provider->GetAvailableModels())
                    {
                        ImGui::PushID(model.c_str());
                        if (ImGui::Selectable(model.c_str(), active == (int)e && model == extensions[e].Provider->GetSelectedModel()))
                            aiManager.SelectModel((int)e, model);
                        ImGui::PopID();
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button("Disconnect", ImVec2(-1.0f, 0)))
            {
                aiManager.Logout();
                return;
            }
        }

        ImGui::Separator();

        // Chat History Area
        float footerHeight = ImGui::GetFrameHeightWithSpacing() * 2.0f + 35.0f;
        ImGui::BeginChild("ChatHistoryArea", ImVec2(0, -footerHeight), true, ImGuiWindowFlags_None);

        const auto& history = aiManager.GetHistory();
        float chatWidth = ImGui::GetContentRegionAvail().x;

        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto& msg = history[i];
            if (msg.Role == "system" || msg.Content.empty() || msg.Content == "...") continue;

            ImGui::Spacing();

            // Calculate text size to fit bubble dynamically
            float maxBubbleWidth = chatWidth * 0.85f;
            ImVec2 textSize = ImGui::CalcTextSize(msg.Content.c_str(), nullptr, false, maxBubbleWidth - 16.0f);
            float bubbleWidth = std::min(textSize.x + 20.0f, maxBubbleWidth);

            if (msg.Role == "user")
            {
                // Right-align user bubbles
                float indent = chatWidth - bubbleWidth;
                if (indent > 0) ImGui::Indent(indent);

                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.18f, 0.28f, 0.42f, 0.85f));
                ImGui::BeginChild((std::string("UB_") + std::to_string(i)).c_str(),
                    ImVec2(bubbleWidth, 0),
                    ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders,
                    ImGuiWindowFlags_NoScrollbar);

                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + bubbleWidth - 16.0f);
                ImGui::TextWrapped("%s", msg.Content.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();

                ImGui::EndChild();
                ImGui::PopStyleColor();

                if (indent > 0) ImGui::Unindent(indent);
            }
            else if (msg.Role == "assistant")
            {
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.15f, 0.17f, 0.22f, 0.85f));
                ImGui::BeginChild((std::string("AB_") + std::to_string(i)).c_str(),
                    ImVec2(bubbleWidth, 0),
                    ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders,
                    ImGuiWindowFlags_NoScrollbar);

                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + bubbleWidth - 16.0f);
                ImGui::TextWrapped("%s", msg.DisplayContent.empty() ? msg.Content.c_str() : msg.DisplayContent.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();

                ImGui::EndChild();
                ImGui::PopStyleColor();
            }
        }

        // Show loading indicator while waiting for response
        if (!history.empty() && history.back().Role == "assistant" && history.back().Content == "...")
        {
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Thinking...");
        }

        // Execution Tool Logs
        const auto& toolLogs = aiManager.GetToolLogs();
        if (!toolLogs.empty())
        {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "Executions:");
            for (const auto& log : toolLogs)
            {
                ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "[OK] %s", log.c_str());
            }
        }

        // Auto-scroll to bottom
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f)
            ImGui::SetScrollHereY(1.0f);

        ImGui::EndChild();

        // Message Input Line
        ImGui::Separator();
        bool reclaimFocus = false;
        ImGuiInputTextFlags inputFlags = ImGuiInputTextFlags_EnterReturnsTrue;
        
        ImGui::SetNextItemWidth(ImGui::GetWindowWidth() - 90);
        if (ImGui::InputText("##MessageInput", m_InputBuffer, sizeof(m_InputBuffer), inputFlags))
        {
            std::string userMsg = m_InputBuffer;
            m_InputBuffer[0] = '\0';

            aiManager.SendUserMessage(m_ActiveScene.get(), userMsg, [](const std::string&) {});
            reclaimFocus = true;
        }

        ImGui::SameLine();
        if (ImGui::Button("Send", ImVec2(75, 0)))
        {
            std::string userMsg = m_InputBuffer;
            m_InputBuffer[0] = '\0';

            aiManager.SendUserMessage(m_ActiveScene.get(), userMsg, [](const std::string&) {});
            reclaimFocus = true;
        }

        if (reclaimFocus) ImGui::SetKeyboardFocusHere(-1);
        DrawMCP();
    }
}
