#include "AIManager.h"
#include "Core/Utils/ShellCompat.h"
#include "Core/Utils/Threads.h"
#include "AIPromptContext.h"
#include "AITools.h"
#include "Core/Project/Project.h"
#include "Core/Logging/Log.h"

#include <algorithm>
#include <thread>
#include <sstream>
#include <future>
#include <chrono>
#include <filesystem>
#include <vector>
#include <fstream>
#include <cctype>

namespace Conqueror::AI
{
    AIManager& AIManager::Get()
    {
        static AIManager instance;
        return instance;
    }

    void AIManager::Init()
    {
        if (m_Initialized) return;

        // Saved API connection (the key is not validated again; the model list refreshes in the
        // background)
        auto creds = AIAuth::LoadCredentials();
        ApiVendor vendor;
        if (creds.IsLoggedIn && creds.Mode == "api" && ApiVendorFromId(creds.ProviderName, vendor) && !creds.ApiKey.empty())
        {
            m_Provider = std::make_unique<ApiKeyProvider>(vendor, creds.BaseUrl);
            m_Provider->Authenticate(creds.ApiKey);
            m_Provider->SetSelectedModel(creds.SelectedModel);
            CQ_CORE_INFO("AI Manager: using your {0} API key.", ApiVendorDisplayName(vendor));
            if constexpr (Threads::Available)
            {
                ApiKeyProvider* provider = m_Provider.get();
                std::thread([provider]() { std::string err; provider->Verify(err); }).detach();
            }
        }

        m_ChosenExtension = creds.Extension;
        m_ChosenExtensionModel = creds.ExtensionModel;
        ActivateChosenExtension();

        m_History.push_back({ "system", AIPromptContext::GetSystemPrompt(), "", "", "" });
        m_Initialized = true;
    }

    void AIManager::Shutdown()
    {
        m_History.clear();
        m_ToolLogs.clear();
        m_Extensions.clear();
        m_Initialized = false;
    }

    AIProvider* AIManager::GetProvider()
    {
        if (m_ActiveSource >= 0 && m_ActiveSource < (int)m_Extensions.size())
            return m_Extensions[(size_t)m_ActiveSource].Provider.get();
        return m_Provider.get();
    }

    bool AIManager::IsLoggedIn() const
    {
        if (m_ActiveSource >= 0 && m_ActiveSource < (int)m_Extensions.size())
            return m_Extensions[(size_t)m_ActiveSource].Provider && m_Extensions[(size_t)m_ActiveSource].Provider->IsAuthenticated();
        return m_Provider && m_Provider->IsAuthenticated();
    }

    void AIManager::SaveSettings()
    {
        AIAuthCredentials creds;
        creds.Extension = m_ChosenExtension;
        creds.ExtensionModel = m_ChosenExtensionModel;
        if (m_Provider && m_Provider->IsAuthenticated())
        {
            creds.Mode = "api";
            creds.ProviderName = ApiVendorId(m_Provider->GetVendor());
            creds.ApiKey = m_Provider->GetApiKey();
            creds.BaseUrl = m_Provider->GetBaseUrl();
            creds.SelectedModel = m_Provider->GetSelectedModel();
            creds.IsLoggedIn = true;
        }
        if (creds.IsLoggedIn || !creds.Extension.empty())
            AIAuth::SaveCredentials(creds);
        else
            AIAuth::ClearCredentials();
    }

    void AIManager::ConnectApi(ApiVendor vendor, const std::string& apiKey, const std::string& baseUrl)
    {
        if (m_ConnectState == ConnectState::Connecting)
            return;
        if constexpr (!Threads::Available)
        {
            m_ConnectState = ConnectState::Failed;
            m_LastAuthMessage = "Connecting needs background threads, which this build does not have.";
            return;
        }
        m_ConnectState = ConnectState::Connecting;
        m_LastAuthMessage = std::string("Checking the key with ") + ApiVendorDisplayName(vendor) + "...";
        std::thread([this, vendor, apiKey, baseUrl]() {
            auto provider = std::make_shared<std::unique_ptr<ApiKeyProvider>>(std::make_unique<ApiKeyProvider>(vendor, baseUrl));
            std::string error;
            const bool ok = (*provider)->Authenticate(apiKey) && (*provider)->Verify(error);
            if (!ok && error.empty())
                error = "Enter an API key.";
            std::lock_guard<std::mutex> lock(m_QueueMutex);
            m_MainThreadQueue.push([this, provider, ok, error]() {
                if (ok)
                {
                    m_Provider = std::move(*provider);
                    m_ActiveSource = -1;
                    m_ChosenExtension.clear();
                    m_ChosenExtensionModel.clear();
                    m_ConnectState = ConnectState::Idle;
                    m_LastAuthMessage.clear();
                    SaveSettings();
                }
                else
                {
                    m_ConnectState = ConnectState::Failed;
                    m_LastAuthMessage = error;
                }
            });
        }).detach();
    }

    void AIManager::Logout()
    {
        m_ConnectState = ConnectState::Idle;
        m_LastAuthMessage.clear();
        if (m_ActiveSource >= 0 && m_ActiveSource < (int)m_Extensions.size())
        {
            // Only the extension is left; it used to delete the user's saved API key as well
            if (auto& provider = m_Extensions[(size_t)m_ActiveSource].Provider)
                provider->Logout();
        }
        else
        {
            if (m_Provider)
                m_Provider->Logout();
            m_Provider.reset();
        }
        m_ActiveSource = -1;
        m_ChosenExtension.clear();
        m_ChosenExtensionModel.clear();
        SaveSettings();
    }

    void AIManager::ActivateChosenExtension()
    {
        if (m_ChosenExtension.empty())
            return;
        for (size_t i = 0; i < m_Extensions.size(); ++i)
            if (m_Extensions[i].Name == m_ChosenExtension && m_Extensions[i].Provider)
            {
                m_Extensions[i].Provider->SetSelectedModel(m_ChosenExtensionModel);
                m_ActiveSource = (int)i;
            }
    }

    void AIManager::RegisterExtensionProvider(const std::string& name, std::unique_ptr<AIProvider> provider)
    {
        UnregisterExtensionProvider(name);
        m_Extensions.push_back({ name, std::move(provider) });
        if (name == m_ChosenExtension)
            ActivateChosenExtension();
    }

    void AIManager::UnregisterExtensionProvider(const std::string& name)
    {
        for (size_t i = 0; i < m_Extensions.size(); ++i)
            if (m_Extensions[i].Name == name)
            {
                if (m_ActiveSource == (int)i)
                    m_ActiveSource = -1;
                else if (m_ActiveSource > (int)i)
                    --m_ActiveSource;
                m_Extensions.erase(m_Extensions.begin() + (std::ptrdiff_t)i);
                return;
            }
    }

    void AIManager::SelectModel(int source, const std::string& model)
    {
        if (source >= 0 && source < (int)m_Extensions.size() && m_Extensions[(size_t)source].Provider)
        {
            m_ActiveSource = source;
            m_Extensions[(size_t)source].Provider->SetSelectedModel(model);
            m_ChosenExtension = m_Extensions[(size_t)source].Name;
            m_ChosenExtensionModel = model;
            SaveSettings();
            return;
        }
        m_ActiveSource = -1;
        m_ChosenExtension.clear();
        m_ChosenExtensionModel.clear();
        if (m_Provider)
            m_Provider->SetSelectedModel(model);
        SaveSettings();
    }

    void AIManager::ClearHistory()
    {
        m_History.clear();
        m_ToolLogs.clear();
        m_History.push_back({ "system", AIPromptContext::GetSystemPrompt(), "", "", "" });
    }

    void AIManager::Update()
    {
        std::vector<std::function<void()>> tasks;
        {
            std::lock_guard<std::mutex> lock(m_QueueMutex);
            while (!m_MainThreadQueue.empty())
            {
                tasks.push_back(std::move(m_MainThreadQueue.front()));
                m_MainThreadQueue.pop();
            }
        }
        for (auto& task : tasks)
        {
            if (task) task();
        }
    }

    void AIManager::SendUserMessage(Scene* activeScene, const std::string& message, std::function<void(const std::string& response)> onComplete)
    {
        if constexpr (!Threads::Available)
        {
            if (onComplete)
                onComplete("The AI assistant is not available in this build (no background threads).");
            return;
        }
        if (message.empty()) return;

        // Dynamically update system prompt with current active project path if changed
        std::string activeProjPath = "";
        auto activeProj = Project::GetActive();
        if (activeProj)
        {
            activeProjPath = activeProj->GetProjectDirectory().string();
        }

        std::string systemPrompt = AIPromptContext::GetSystemPrompt(activeProjPath);
        if (!m_History.empty() && m_History[0].Role == "system")
        {
            m_History[0].Content = systemPrompt;
        }
        else
        {
            m_History.insert(m_History.begin(), { "system", systemPrompt, "", "", "" });
        }

        m_History.push_back({ "user", message, message, "", "" });

        // Add thinking placeholder assistant message until first token arrives
        m_History.push_back({ "assistant", "Thinking...", "Thinking...", "", "" });
        size_t assistantIndex = m_History.size() - 1;

        // Run network call on background thread to prevent UI freezing
        std::thread aiThread([this, activeScene, assistantIndex, onComplete]() {
            try
            {
                CQ_CORE_TRACE("AI Manager: Starting background generation thread...");
                auto streamCb = [this, assistantIndex](const std::string& chunk) {
                    if (assistantIndex < m_History.size())
                    {
                        if (m_History[assistantIndex].Content == "Thinking...")
                            m_History[assistantIndex].Content.clear();

                        m_History[assistantIndex].Content += chunk;
                        m_History[assistantIndex].DisplayContent = m_History[assistantIndex].Content;
                    }
                };

                CQ_CORE_TRACE("AI Manager: Sending chat request to Provider...");
                AIProvider* provider = GetProvider();
                std::string responseText = provider ? provider->SendChat(m_History, AITools::GetToolDefinitions(), streamCb)
                                                    : std::string("Not connected. Choose an API key or a subscription in the AI panel.");
                CQ_CORE_TRACE("AI Manager: Received full response length: {0} chars", responseText.size());

                std::string fullResponseText = responseText;

                CQ_CORE_INFO("AI Manager: Full response for tool parsing ({0} chars): {1}", responseText.size(), responseText.substr(0, std::min<size_t>(500, responseText.size())));

                // Log all [TOOL:] occurrences in the response
                {
                    size_t tmpSearch = 0;
                    int toolCount = 0;
                    while (true)
                    {
                        size_t pos = responseText.find("[TOOL:", tmpSearch);
                        if (pos == std::string::npos) break;
                        size_t endBracket = responseText.find(']', pos);
                        std::string toolSnippet = (endBracket != std::string::npos)
                            ? responseText.substr(pos, endBracket - pos + 1)
                            : responseText.substr(pos, std::min<size_t>(100, responseText.size() - pos));
                        CQ_CORE_INFO("[AI ToolScan] Tool call #{0} at pos {1}: {2}", toolCount, pos, toolSnippet);
                        toolCount++;
                        tmpSearch = pos + 1;
                    }
                    if (toolCount == 0)
                        CQ_CORE_WARN("[AI ToolScan] NO [TOOL:] calls found in response!");
                    else
                        CQ_CORE_INFO("[AI ToolScan] Total tool calls found: {0}", toolCount);
                }

                // Track tool results for this response to build display text if needed
                std::vector<std::pair<std::string, std::string>> currentToolResults;

                // Execute tool calls if requested by AI (supports multiple calls and nested JSON brackets)
                const std::string toolPrefix = "[TOOL:";
                size_t searchFrom = 0;
                while (true)
                {
                    size_t toolStart = responseText.find(toolPrefix, searchFrom);
                    if (toolStart == std::string::npos || !activeScene) break;

                    CQ_CORE_TRACE("AI Tools: Tool call detected at index {0}", toolStart);

                    size_t nameEnd = responseText.find(':', toolStart + toolPrefix.size());
                    if (nameEnd == std::string::npos) 
                    {
                        CQ_CORE_ERROR("AI Tools: Malformed tool call missing colon ':' delimiter.");
                        break;
                    }

                    std::string toolName = responseText.substr(toolStart + toolPrefix.size(), nameEnd - toolStart - toolPrefix.size());
                    CQ_CORE_TRACE("AI Tools: Extracted tool name: '{0}'", toolName);

                    // Find the matching ']' accounting for nested brackets in JSON
                    size_t payloadStart = nameEnd + 1;
                    int bracketDepth = 0;
                    int braceDepth = 0;
                    size_t payloadEnd = std::string::npos;
                    size_t lastBracketPos = std::string::npos; // fallback: last ']' seen even if braceDepth > 0
                    size_t nestedToolPos = std::string::npos; // truncated response: another [TOOL: inside this payload
                    for (size_t i = payloadStart; i < responseText.size(); ++i)
                    {
                        // Check for a nested [TOOL: marker — this means the model was truncated
                        // mid-response and we should split the tool calls here.
                        if (braceDepth > 0 && responseText.compare(i, toolPrefix.size(), toolPrefix) == 0)
                        {
                            nestedToolPos = i;
                            break;
                        }

                        char c = responseText[i];
                        if (c == '{') braceDepth++;
                        else if (c == '}') braceDepth--;
                        else if (c == '[' && braceDepth > 0) bracketDepth++;
                        else if (c == ']' && bracketDepth > 0) bracketDepth--;
                        else if (c == ']' && bracketDepth == 0 && braceDepth <= 0)
                        {
                            payloadEnd = i;
                            break;
                        }
                        else if (c == ']' && bracketDepth == 0)
                        {
                            // Found ']' but braceDepth > 0 — model likely truncated closing braces
                            lastBracketPos = i;
                        }
                    }

                    // Truncation fallback: another [TOOL: found inside this tool's payload
                    if (payloadEnd == std::string::npos && nestedToolPos != std::string::npos)
                    {
                        CQ_CORE_WARN("AI Tools: Tool '{0}' payload truncated — found nested [TOOL:] at offset {1}, splitting.", toolName, nestedToolPos);
                        payloadEnd = nestedToolPos;
                    }
                    // Fallback: if no clean ']' found, try the last ']' seen even with open braces
                    else if (payloadEnd == std::string::npos && lastBracketPos != std::string::npos)
                    {
                        CQ_CORE_WARN("AI Tools: Tool '{0}' has unclosed braces, using last ']' found as delimiter.", toolName);
                        payloadEnd = lastBracketPos;
                    }
                    // Fallback 2: response ended without any ']' — treat rest of text as payload
                    else if (payloadEnd == std::string::npos && !responseText.empty())
                    {
                        CQ_CORE_WARN("AI Tools: Tool '{0}' has no closing ']', using end of response as delimiter.", toolName);
                        payloadEnd = responseText.size();
                    }

                    if (payloadEnd == std::string::npos) 
                    {
                        CQ_CORE_ERROR("AI Tools: Failed to find matching ']' for tool '{0}'. Payload parsing aborted.", toolName);
                        break;
                    }

                    std::string payload = responseText.substr(payloadStart, payloadEnd - payloadStart);

                    // Auto-close any unclosed braces/brackets/strings in the payload
                    {
                        int bDepth = 0, kDepth = 0;
                        bool inString = false;
                        for (size_t i = 0; i < payload.size(); ++i)
                        {
                            char ch = payload[i];
                            if (inString)
                            {
                                if (ch == '\\' && i + 1 < payload.size()) { ++i; continue; }
                                if (ch == '"') inString = false;
                                continue;
                            }
                            if (ch == '"') inString = true;
                            else if (ch == '{') bDepth++;
                            else if (ch == '}') bDepth--;
                            else if (ch == '[' && bDepth > 0) kDepth++;
                            else if (ch == ']' && kDepth > 0) kDepth--;
                        }
                        // Close in reverse order: string, then brackets, then braces
                        if (inString) payload += '"';
                        while (kDepth > 0) { payload += ']'; kDepth--; }
                        while (bDepth > 0) { payload += '}'; bDepth--; }

                        // Trim stray whitespace around the payload
                        size_t ps = payload.find_first_not_of(" \t\r\n");
                        if (ps == std::string::npos) payload.clear();
                        else payload = payload.substr(ps, payload.find_last_not_of(" \t\r\n") - ps + 1);
                    }
                    
                    CQ_CORE_INFO("AI Tools: Dispatching tool '{0}' with payload: {1}", toolName, payload);
                    
                    std::promise<std::string> promise;
                    std::future<std::string> future = promise.get_future();

                    {
                        std::lock_guard<std::mutex> lock(m_QueueMutex);
                        m_MainThreadQueue.push([activeScene, toolName, payload, &promise]() {
                            try 
                            {
                                std::string res = AITools::ExecuteTool(activeScene, toolName, payload);
                                promise.set_value(res);
                            }
                            catch (const std::exception& e)
                            {
                                CQ_CORE_ERROR("AI Tools: Exception during execution of '{0}': {1}", toolName, e.what());
                                promise.set_value(toolName + " -> Execution Error: " + std::string(e.what()));
                            }
                            catch (...)
                            {
                                CQ_CORE_ERROR("AI Tools: Unknown exception during execution of '{0}'", toolName);
                                promise.set_value(toolName + " -> Unknown Execution Error.");
                            }
                        });
                    }

                    std::string result = future.get();
                    m_ToolLogs.push_back(toolName + " -> " + result);
                    currentToolResults.push_back({toolName, result});
                    CQ_CORE_INFO("AI Tools: Execution Result: {0}", result);

                    size_t eraseEnd = payloadEnd;
                    // When we split at a nested [TOOL:, payloadEnd points at the NEXT tool's '['.
                    // Keep that '[' intact so the next loop iteration can find the tool call.
                    bool splitAtNestedTool = (nestedToolPos != std::string::npos && payloadEnd == nestedToolPos);
                    if (!splitAtNestedTool)
                    {
                        while (eraseEnd + 1 < responseText.size() && (responseText[eraseEnd + 1] == '\n' || responseText[eraseEnd + 1] == '\r' || responseText[eraseEnd + 1] == ' ' || responseText[eraseEnd + 1] == '\t'))
                        {
                            eraseEnd++;
                        }
                        responseText.erase(toolStart, eraseEnd - toolStart + 1);
                    }
                    else
                    {
                        responseText.erase(toolStart, payloadEnd - toolStart);
                    }
                    // Don't advance searchFrom since we erased the text
                }

                CQ_CORE_INFO("AI Manager: Tool parsing done. Found {0} tools. Remaining responseText ({1} chars): {2}", currentToolResults.size(), responseText.size(), responseText.substr(0, std::min<size_t>(200, responseText.size())));

                if (assistantIndex < m_History.size())
                {
                    m_History[assistantIndex].Content = fullResponseText;
                    // If responseText is empty after removing tool calls, build a display message from tool results
                    if (responseText.empty() && !currentToolResults.empty())
                    {
                        for (const auto& [tName, tResult] : currentToolResults)
                        {
                            if (!responseText.empty()) responseText += "\n";
                            responseText += "[" + tName + "] " + tResult;
                        }
                    }
                    m_History[assistantIndex].DisplayContent = responseText;
                }

                if (onComplete)
                {
                    CQ_CORE_TRACE("AI Manager: Calling completion callback.");
                    onComplete(responseText);
                }
            }
            catch (const std::exception& e)
            {
                CQ_CORE_ERROR("AI Manager: Thread exception caught: {0}", e.what());
                if (assistantIndex < m_History.size())
                    m_History[assistantIndex].Content = "Error: " + std::string(e.what());
            }
            catch (...)
            {
                CQ_CORE_ERROR("AI Manager: Unknown thread exception caught.");
                if (assistantIndex < m_History.size())
                    m_History[assistantIndex].Content = "Unable to process request. Please try again.";
            }
        });

        aiThread.detach();
    }
}
