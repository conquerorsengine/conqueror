#pragma once

#include "Core/Base/Base.h"
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::AI
{
    // 267: the editor's MCP server (Model Context Protocol, the "Streamable HTTP" transport). External agents (Claude Code, Antigravity,
    // Copilot ...) call the editor's AI tools (creating objects, adding components, light / material / physics settings, the scene list ...)
    // through this server. It listens only on 127.0.0.1; every request must carry the random token in ~/.conqueror_engine/mcp_token
    // (Authorization: Bearer), requests from a browser (with a non-local Origin) are rejected. The tools run on the editor's main thread
    // (Pump)
    class CQ_API MCPServer
    {
    public:
        static MCPServer& Get();

        bool Start(uint16_t port, std::string& error);
        void Stop();
        bool IsRunning() const { return m_Running.load(); }
        uint16_t GetPort() const { return m_Port; }
        const std::string& GetToken();
        std::string GetEndpoint() const;
        // The command to add it to Claude Code (claude mcp add ...)
        std::string GetClaudeCodeCommand();

        // Persistent setting (on or not, the port): ~/.conqueror_engine/mcp.json
        void LoadSettings(bool& enabled, uint16_t& port);
        void SaveSettings(bool enabled, uint16_t port);

        // Every frame on the main thread: runs the pending tool calls in the active scene
        void Pump(Scene* activeScene);
        uint64_t GetCallCount() const { return m_Calls.load(); }

        static constexpr uint16_t DefaultPort = 47821;

    private:
        MCPServer() = default;
        ~MCPServer();
        void Loop();
        void HandleClient(int fd);
        std::string HandleMessage(const std::string& body, int& status);
        std::string RunOnMainThread(const std::string& tool, const std::string& args, bool& timedOut);

        struct PendingCall
        {
            std::string Tool, Args;
            std::promise<std::string> Result;
        };

        std::atomic<bool> m_Running{ false };
        std::atomic<bool> m_StopRequested{ false };
        std::atomic<uint64_t> m_Calls{ 0 };
        int m_ListenFd = -1;
        void* m_Socket = nullptr;   // TCPSocket (so the network types do not show in the header)
        uint16_t m_Port = DefaultPort;
        std::thread m_Thread;
        std::string m_Token;
        std::mutex m_QueueMutex;
        std::deque<std::shared_ptr<PendingCall>> m_Queue;
    };
}
