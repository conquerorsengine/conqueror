#include "ClaudeCodeProvider.h"
#include "../AIAuth.h"
#include "../AIJson.h"
#include "../MCPServer.h"
#include "Core/Logging/Log.h"
#include "Core/Project/Project.h"
#include "Core/Utils/ChildProcess.h"
#include <filesystem>
#include <fstream>

namespace Conqueror::AI
{
    void ClaudeCodeProvider::SetSelectedModel(const std::string& model)
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_Model = model.empty() ? "default" : model;
    }

    std::string ClaudeCodeProvider::GetSelectedModel() const
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        return m_Model;
    }

    void ClaudeCodeProvider::Logout()
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_SessionId.clear();
    }

    std::string ClaudeCodeProvider::SendChat(const std::vector<ChatMessage>& messages, const std::vector<ToolDefinition>& /*tools*/, StreamingCallback streamCb)
    {
        // Claude Code keeps its own session history: only the last user message is sent
        std::string prompt;
        for (auto it = messages.rbegin(); it != messages.rend(); ++it)
            if (it->Role == "user" && !it->Content.empty())
            {
                prompt = it->Content;
                break;
            }
        if (prompt.empty())
            return "No message to send.";

        std::string model, session;
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            model = m_Model;
            session = m_SessionId;
        }

        // The editor's MCP server is started if it is off (on the saved port); Claude Code edits the scene with
        // its tools
        auto& mcp = MCPServer::Get();
        if (!mcp.IsRunning())
        {
            bool enabled = false;
            uint16_t port = MCPServer::DefaultPort;
            mcp.LoadSettings(enabled, port);
            std::string error;
            if (!mcp.Start(port, error))
                CQ_CORE_WARN("Claude Code: MCP server could not start: {0}", error);
        }
        std::string mcpConfigPath;
        if (mcp.IsRunning())
        {
            // Keep the token off the command line: only in a file only the user can read
            const auto path = AIAuth::GetAuthFilePath().parent_path() / "claude_code_mcp.json";
            std::ofstream file(path, std::ios::trunc);
            if (file.is_open())
            {
                std::error_code ec;
                std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                             std::filesystem::perm_options::replace, ec);
                file << "{\"mcpServers\":{\"conqueror-engine\":{\"type\":\"http\",\"url\":" << Json::Quote(mcp.GetEndpoint())
                     << ",\"headers\":{\"Authorization\":" << Json::Quote("Bearer " + mcp.GetToken()) << "}}}}\n";
                file.close();
                mcpConfigPath = path.string();
            }
        }

#ifdef _WIN32
        std::vector<std::string> argv = { "claude.exe" };
#else
        std::vector<std::string> argv = { "claude" };
#endif
        argv.insert(argv.end(), { "--print", "--output-format", "stream-json", "--verbose" });
        if (!model.empty() && model != "default")
            argv.insert(argv.end(), { "--model", model });
        if (!session.empty())
            argv.insert(argv.end(), { "--resume", session });
        if (!mcpConfigPath.empty())
            argv.insert(argv.end(), { "--mcp-config", mcpConfigPath });
        argv.insert(argv.end(), { "--append-system-prompt",
            "You are running inside the Conqueror's Engine editor. Use the conqueror-engine MCP tools to inspect and change the open scene "
            "(entities, transforms, components, lights, materials, physics, cameras, UI, audio). Keep answers short." });
        // Allowed tools: the editor's MCP tools and read-only ones (no other tool runs without
        // approval)
        argv.insert(argv.end(), { "--allowedTools", "mcp__conqueror-engine", "Read", "Glob", "Grep" });

        std::string workDir;
        if (auto project = Project::GetActive())
            workDir = project->GetProjectDirectory().string();

        std::string pending, text, result, newSession, error;
        bool isError = false;
        auto handleLine = [&](const std::string& line) {
            JsonValue v;
            if (line.empty() || !Json::Parse(line, v) || !v.IsObject())
                return;
            const std::string type = v.GetString("type");
            const std::string sid = v.GetString("session_id");
            if (!sid.empty())
                newSession = sid;
            if (type == "assistant")
            {
                if (const JsonValue* content = v.Path("message.content"); content && content->IsArray())
                    for (const auto& block : content->Array)
                    {
                        std::string chunk;
                        const std::string blockType = block.GetString("type");
                        if (blockType == "text")
                            chunk = block.GetString("text");
                        else if (blockType == "tool_use")
                            chunk = "\n[" + block.GetString("name") + "]\n";
                        if (chunk.empty())
                            continue;
                        if (!text.empty() && blockType == "text" && text.back() != '\n')
                            chunk = "\n" + chunk;
                        text += chunk;
                        if (streamCb)
                            streamCb(chunk);
                    }
            }
            else if (type == "result")
            {
                result = v.GetString("result");
                if (const JsonValue* e = v.Get("is_error"); e && e->Kind == JsonValue::Type::Bool)
                    isError = e->Bool;
                if (isError && result.empty())
                    error = v.GetString("subtype");
            }
        };
        int exitCode = 0;
        const bool started = ChildProcess::Run(argv, prompt, workDir, [&](const char* d, size_t n) {
            pending.append(d, n);
            size_t nl;
            while ((nl = pending.find('\n')) != std::string::npos)
            {
                std::string line = pending.substr(0, nl);
                pending.erase(0, nl + 1);
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                handleLine(line);
            }
        }, &exitCode);
        if (!pending.empty())
            handleLine(pending);
        if (!started)
            return "Claude Code was not found. Install it from https://code.claude.com and run `claude` once in a terminal to sign in.";
        if (!newSession.empty())
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_SessionId = newSession;
        }
        if (isError)
            return "Claude Code reported an error: " + (result.empty() ? error : result);
        if (!text.empty())
            return text;
        if (!result.empty())
            return result;
        if (exitCode != 0)
            return "Claude Code exited with code " + std::to_string(exitCode) + ". Run `claude` once in a terminal to check that you are signed in.";
        return "Claude Code returned no answer.";
    }
}
