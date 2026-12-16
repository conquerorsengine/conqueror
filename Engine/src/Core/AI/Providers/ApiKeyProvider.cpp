#include "ApiKeyProvider.h"
#include "../AIJson.h"
#include "Core/Logging/Log.h"
#include "Networking/WebClient.h"
#include <algorithm>
#include <cctype>

namespace Conqueror::AI
{
    const char* ApiVendorId(ApiVendor vendor)
    {
        switch (vendor)
        {
            case ApiVendor::Anthropic: return "anthropic";
            case ApiVendor::OpenAI: return "openai";
            case ApiVendor::Gemini: return "gemini";
            case ApiVendor::OpenRouter: return "openrouter";
            case ApiVendor::OpenAICompatible: return "openai-compatible";
        }
        return "anthropic";
    }

    const char* ApiVendorDisplayName(ApiVendor vendor)
    {
        switch (vendor)
        {
            case ApiVendor::Anthropic: return "Anthropic (Claude)";
            case ApiVendor::OpenAI: return "OpenAI";
            case ApiVendor::Gemini: return "Google Gemini";
            case ApiVendor::OpenRouter: return "OpenRouter";
            case ApiVendor::OpenAICompatible: return "OpenAI-compatible";
        }
        return "API";
    }

    bool ApiVendorFromId(const std::string& id, ApiVendor& out)
    {
        for (ApiVendor v : { ApiVendor::Anthropic, ApiVendor::OpenAI, ApiVendor::Gemini, ApiVendor::OpenRouter, ApiVendor::OpenAICompatible })
            if (id == ApiVendorId(v)) { out = v; return true; }
        return false;
    }

    namespace
    {
        struct Turn { std::string Role; std::string Text; };

        // Reduces the chat history to the form the provider expects: system messages into one text, empty / placeholder messages
        // skipped, tool results become user messages, consecutive messages of the same role are merged (Anthropic and Gemini
        // require alternation)
        void Flatten(const std::vector<ChatMessage>& messages, std::string& system, std::vector<Turn>& turns)
        {
            for (const auto& m : messages)
            {
                if (m.Content.empty() || m.Content == "..." || m.Content == "Thinking...")
                    continue;
                if (m.Role == "system")
                {
                    if (!system.empty()) system += "\n\n";
                    system += m.Content;
                    continue;
                }
                const std::string role = m.Role == "assistant" ? "assistant" : "user";
                const std::string text = m.Role == "tool" ? "Tool result" + (m.Name.empty() ? std::string() : " (" + m.Name + ")") + ":\n" + m.Content : m.Content;
                if (!turns.empty() && turns.back().Role == role)
                    turns.back().Text += "\n\n" + text;
                else
                    turns.push_back({ role, text });
            }
            // Anthropic and Gemini want the first message to come from the user
            while (!turns.empty() && turns.front().Role != "user")
                turns.erase(turns.begin());
        }

        std::string ErrorFromBody(const std::string& body)
        {
            JsonValue v;
            std::string text = body;
            const size_t brace = text.find('{');
            if (brace != std::string::npos && Json::Parse(text.substr(brace), v))
            {
                if (const JsonValue* m = v.Path("error.message"); m && m->IsString())
                    return m->String;
                if (const JsonValue* m = v.Get("message"); m && m->IsString())
                    return m->String;
            }
            if (text.size() > 300)
                text = text.substr(0, 300) + "...";
            return text;
        }

        std::string StatusMessage(int status, const std::string& body)
        {
            if (status == 0)
                return "Unable to reach the API. Check your network connection (curl is required).";
            std::string detail = ErrorFromBody(body);
            if (status == 401 || status == 403)
                return "The API key was rejected (" + std::to_string(status) + "): " + detail;
            if (status == 429)
                return "Rate limit or quota exceeded (429): " + detail;
            return "API error " + std::to_string(status) + ": " + detail;
        }
    }

    ApiKeyProvider::ApiKeyProvider(ApiVendor vendor, std::string baseUrl)
        : m_Vendor(vendor), m_BaseUrl(std::move(baseUrl))
    {
        while (!m_BaseUrl.empty() && (m_BaseUrl.back() == '/' || m_BaseUrl.back() == ' '))
            m_BaseUrl.pop_back();
    }

    std::string ApiKeyProvider::ApiRoot() const
    {
        switch (m_Vendor)
        {
            case ApiVendor::Anthropic: return "https://api.anthropic.com/v1";
            case ApiVendor::OpenAI: return "https://api.openai.com/v1";
            case ApiVendor::Gemini: return "https://generativelanguage.googleapis.com/v1beta";
            case ApiVendor::OpenRouter: return "https://openrouter.ai/api/v1";
            case ApiVendor::OpenAICompatible: return m_BaseUrl;
        }
        return m_BaseUrl;
    }

    void ApiKeyProvider::Headers(std::unordered_map<std::string, std::string>& h) const
    {
        h["Content-Type"] = "application/json";
        switch (m_Vendor)
        {
            case ApiVendor::Anthropic:
                h["x-api-key"] = m_ApiKey;
                h["anthropic-version"] = "2023-06-01";
                break;
            case ApiVendor::Gemini:
                h["x-goog-api-key"] = m_ApiKey;
                break;
            default:
                if (!m_ApiKey.empty())
                    h["Authorization"] = "Bearer " + m_ApiKey;
                break;
        }
    }

    bool ApiKeyProvider::Authenticate(const std::string& apiKey)
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_ApiKey = apiKey;
        // OpenAI-compatible local servers (Ollama, LM Studio) work without a key too
        if (m_ApiKey.empty() && m_Vendor == ApiVendor::OpenAICompatible && !m_BaseUrl.empty())
            m_ApiKey = "none";
        return !m_ApiKey.empty();
    }

    bool ApiKeyProvider::Verify(std::string& error)
    {
        if (ApiRoot().empty())
        {
            error = "Enter the base URL of the OpenAI-compatible API (for example https://openrouter.ai/api/v1).";
            return false;
        }
        std::unordered_map<std::string, std::string> h;
        Headers(h);
        const std::string url = ApiRoot() + (m_Vendor == ApiVendor::Gemini ? "/models?pageSize=200" : "/models");
        const auto resp = Networking::WebClient::HttpsRequest(url, "GET", "", h);
        if (resp.Status != 200)
        {
            error = StatusMessage(resp.Status, resp.Body);
            return false;
        }
        JsonValue v;
        std::vector<std::string> models;
        if (Json::Parse(resp.Body, v))
        {
            if (m_Vendor == ApiVendor::Gemini)
            {
                if (const JsonValue* list = v.Get("models"); list && list->IsArray())
                    for (const auto& m : list->Array)
                    {
                        bool generates = false;
                        if (const JsonValue* methods = m.Get("supportedGenerationMethods"); methods && methods->IsArray())
                            for (const auto& meth : methods->Array)
                                generates |= meth.IsString() && meth.String == "generateContent";
                        std::string name = m.GetString("name");
                        if (name.rfind("models/", 0) == 0)
                            name = name.substr(7);
                        if (generates && !name.empty())
                            models.push_back(name);
                    }
            }
            else if (const JsonValue* list = v.Get("data"); list && list->IsArray())
            {
                for (const auto& m : list->Array)
                {
                    const std::string id = m.GetString("id");
                    if (id.empty())
                        continue;
                    // OpenAI's list includes embedding / audio / image models too: chat models only
                    if (m_Vendor == ApiVendor::OpenAI)
                    {
                        const bool chat = id.rfind("gpt-", 0) == 0 || id.rfind("chatgpt", 0) == 0 ||
                                          (id.size() > 1 && id[0] == 'o' && std::isdigit((unsigned char)id[1]));
                        const bool other = id.find("embedding") != std::string::npos || id.find("tts") != std::string::npos ||
                                           id.find("whisper") != std::string::npos || id.find("dall-e") != std::string::npos ||
                                           id.find("image") != std::string::npos || id.find("audio") != std::string::npos ||
                                           id.find("realtime") != std::string::npos || id.find("transcribe") != std::string::npos;
                        if (!chat || other)
                            continue;
                    }
                    models.push_back(id);
                }
            }
        }
        if (models.empty() && m_Vendor != ApiVendor::OpenAICompatible)
        {
            error = "The API answered, but no chat models were listed for this key.";
            return false;
        }
        std::sort(models.begin(), models.end());
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_Models = models;
        if (m_SelectedModel.empty() || std::find(m_Models.begin(), m_Models.end(), m_SelectedModel) == m_Models.end())
        {
            // Default: the provider's current general-purpose model if it is in the list, otherwise
            // the first model
            const char* preferred = m_Vendor == ApiVendor::Anthropic ? "claude-opus-5-5" : m_Vendor == ApiVendor::Gemini ? "gemini-2.5-pro" : m_Vendor == ApiVendor::OpenRouter ? "openai/gpt-5" : "gpt-5";
            if (std::find(m_Models.begin(), m_Models.end(), preferred) != m_Models.end())
                m_SelectedModel = preferred;
            else if (!m_Models.empty())
                m_SelectedModel = m_Models.front();
        }
        return true;
    }

    std::vector<std::string> ApiKeyProvider::GetAvailableModels() const
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        if (m_Models.empty() && !m_SelectedModel.empty())
            return { m_SelectedModel };
        return m_Models;
    }

    void ApiKeyProvider::SetSelectedModel(const std::string& model)
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_SelectedModel = model;
    }

    std::string ApiKeyProvider::GetSelectedModel() const
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        return m_SelectedModel;
    }

    void ApiKeyProvider::Logout()
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_ApiKey.clear();
        m_Models.clear();
        m_SelectedModel.clear();
    }

    std::string ApiKeyProvider::SendChat(const std::vector<ChatMessage>& messages, const std::vector<ToolDefinition>& /*tools*/, StreamingCallback streamCb)
    {
        const std::string model = GetSelectedModel();
        if (!IsAuthenticated())
            return "Not connected. Enter an API key in the AI panel.";
        if (model.empty())
            return "No model selected.";

        std::string system;
        std::vector<Turn> turns;
        Flatten(messages, system, turns);
        if (turns.empty())
            return "No message to send.";

        std::unordered_map<std::string, std::string> h;
        Headers(h);
        h["Accept"] = "text/event-stream";
        std::string url, body;
        if (m_Vendor == ApiVendor::Anthropic)
        {
            url = ApiRoot() + "/messages";
            body = "{\"model\":" + Json::Quote(model) + ",\"max_tokens\":8192,\"stream\":true";
            if (!system.empty())
                body += ",\"system\":" + Json::Quote(system);
            body += ",\"messages\":[";
            for (size_t i = 0; i < turns.size(); ++i)
                body += (i ? "," : "") + std::string("{\"role\":") + Json::Quote(turns[i].Role) + ",\"content\":" + Json::Quote(turns[i].Text) + "}";
            body += "]}";
        }
        else if (m_Vendor == ApiVendor::Gemini)
        {
            url = ApiRoot() + "/models/" + model + ":streamGenerateContent?alt=sse";
            body = "{";
            if (!system.empty())
                body += "\"systemInstruction\":{\"parts\":[{\"text\":" + Json::Quote(system) + "}]},";
            body += "\"contents\":[";
            for (size_t i = 0; i < turns.size(); ++i)
                body += (i ? "," : "") + std::string("{\"role\":\"") + (turns[i].Role == "assistant" ? "model" : "user") +
                        "\",\"parts\":[{\"text\":" + Json::Quote(turns[i].Text) + "}]}";
            body += "]}";
        }
        else
        {
            url = ApiRoot() + "/chat/completions";
            body = "{\"model\":" + Json::Quote(model) + ",\"stream\":true,\"messages\":[";
            bool first = true;
            if (!system.empty())
            {
                body += "{\"role\":\"system\",\"content\":" + Json::Quote(system) + "}";
                first = false;
            }
            for (const auto& t : turns)
            {
                body += (first ? "" : ",") + std::string("{\"role\":") + Json::Quote(t.Role) + ",\"content\":" + Json::Quote(t.Text) + "}";
                first = false;
            }
            body += "]}";
        }

        std::string text, streamError;
        auto onLine = [&](const std::string& line) {
            if (line.rfind("data:", 0) != 0)
                return;
            std::string payload = line.substr(5);
            const size_t start = payload.find_first_not_of(' ');
            if (start == std::string::npos)
                return;
            payload = payload.substr(start);
            if (payload == "[DONE]")
                return;
            JsonValue v;
            if (!Json::Parse(payload, v))
                return;
            std::string chunk;
            if (m_Vendor == ApiVendor::Anthropic)
            {
                const std::string type = v.GetString("type");
                if (type == "content_block_delta")
                {
                    if (const JsonValue* d = v.Get("delta"); d && d->GetString("type") == "text_delta")
                        chunk = d->GetString("text");
                }
                else if (type == "error")
                {
                    if (const JsonValue* m = v.Path("error.message"); m && m->IsString())
                        streamError = m->String;
                }
            }
            else if (m_Vendor == ApiVendor::Gemini)
            {
                if (const JsonValue* parts = v.Path("candidates.0.content.parts"); parts && parts->IsArray())
                    for (const auto& p : parts->Array)
                        chunk += p.GetString("text");
            }
            else
            {
                if (const JsonValue* c = v.Path("choices.0.delta.content"); c && c->IsString())
                    chunk = c->String;
                if (const JsonValue* m = v.Path("error.message"); m && m->IsString())
                    streamError = m->String;
            }
            if (!chunk.empty())
            {
                text += chunk;
                if (streamCb)
                    streamCb(chunk);
            }
        };
        CQ_CORE_INFO("AI: {0} request (model {1})", ApiVendorDisplayName(m_Vendor), model);
        const auto resp = Networking::WebClient::HttpsStreamRequest(url, "POST", body, h, onLine);
        if (resp.Status != 200)
            return StatusMessage(resp.Status, resp.Body);
        if (!streamError.empty())
            return text.empty() ? "API error: " + streamError : text + "\n\n(API error: " + streamError + ")";
        if (text.empty())
            return "The model returned an empty answer.";
        return text;
    }
}
