#include "MCPServer.h"
#include "AIJson.h"
#include "AIAuth.h"
#include "AITools.h"
#include "Core/Base/Version.h"
#include "Core/Logging/Log.h"
#include "Networking/TCPSocket.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <random>
#include <sstream>
#include <unordered_map>
#include <filesystem>


namespace Conqueror::AI
{
    namespace
    {
        std::filesystem::path SettingsDir()
        {
            return AIAuth::GetAuthFilePath().parent_path();
        }

        void WriteUserOnlyFile(const std::filesystem::path& path, const std::string& content)
        {
            std::ofstream file(path, std::ios::trunc);
            if (!file.is_open())
                return;
            std::error_code ec;
            std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                         std::filesystem::perm_options::replace, ec);
            file << content;
        }

        std::string ToLower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            return s;
        }

        bool SendAll(Conqueror::TCPSocket& sock, int fd, const std::string& data)
        {
            return sock.Send(reinterpret_cast<const uint8_t*>(data.data()), data.size(), fd);
        }

        std::string HttpResponse(int status, const std::string& body, const std::string& extraHeaders = "")
        {
            const char* reason = status == 200 ? "OK" : status == 202 ? "Accepted" : status == 400 ? "Bad Request" : status == 401 ? "Unauthorized"
                               : status == 403 ? "Forbidden" : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed"
                               : status == 413 ? "Payload Too Large" : "Internal Server Error";
            std::string r = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n";
            if (!body.empty())
                r += "Content-Type: application/json\r\n";
            r += "Content-Length: " + std::to_string(body.size()) + "\r\n";
            r += extraHeaders;
            r += "Connection: close\r\n\r\n";
            r += body;
            return r;
        }

        std::string RpcError(const std::string& id, int code, const std::string& message)
        {
            return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"error\":{\"code\":" + std::to_string(code) + ",\"message\":" + Json::Quote(message) + "}}";
        }

        std::string RpcResult(const std::string& id, const std::string& result)
        {
            return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"result\":" + result + "}";
        }

        std::string ToolsListJson()
        {
            std::string out = "{\"tools\":[";
            const auto tools = AITools::GetToolDefinitions();
            for (size_t i = 0; i < tools.size(); ++i)
            {
                const auto& t = tools[i];
                std::string props, required;
                for (const auto& p : t.Parameters)
                {
                    std::string type = p.Type.empty() ? "string" : p.Type;
                    if (type != "string" && type != "number" && type != "boolean" && type != "object" && type != "integer" && type != "array")
                        type = "string";
                    if (!props.empty()) props += ",";
                    props += Json::Quote(p.Name) + ":{\"type\":" + Json::Quote(type) + ",\"description\":" + Json::Quote(p.Description) + "}";
                    if (p.Required)
                    {
                        if (!required.empty()) required += ",";
                        required += Json::Quote(p.Name);
                    }
                }
                if (i) out += ",";
                out += "{\"name\":" + Json::Quote(t.Name) + ",\"description\":" + Json::Quote(t.Description) +
                       ",\"inputSchema\":{\"type\":\"object\",\"properties\":{" + props + "},\"required\":[" + required + "]}}";
            }
            out += "]}";
            return out;
        }
    }

    MCPServer& MCPServer::Get()
    {
        static MCPServer instance;
        return instance;
    }

    MCPServer::~MCPServer()
    {
        Stop();
    }

    const std::string& MCPServer::GetToken()
    {
        if (!m_Token.empty())
            return m_Token;
        const auto path = SettingsDir() / "mcp_token";
        {
            std::ifstream in(path);
            std::string t;
            if (in >> t && t.size() == 64)
            {
                m_Token = t;
                return m_Token;
            }
        }
        std::random_device rd;
        static const char* hex = "0123456789abcdef";
        std::string t;
        for (int i = 0; i < 32; ++i)
        {
            const unsigned v = rd() & 0xFFu;
            t += hex[v >> 4];
            t += hex[v & 15];
        }
        WriteUserOnlyFile(path, t + "\n");
        m_Token = t;
        return m_Token;
    }

    std::string MCPServer::GetEndpoint() const
    {
        return "http://127.0.0.1:" + std::to_string(m_Port) + "/mcp";
    }

    std::string MCPServer::GetClaudeCodeCommand()
    {
        return "claude mcp add --transport http conqueror-engine " + GetEndpoint() + " --header \"Authorization: Bearer " + GetToken() + "\"";
    }

    void MCPServer::LoadSettings(bool& enabled, uint16_t& port)
    {
        enabled = false;
        port = DefaultPort;
        std::ifstream in(SettingsDir() / "mcp.json");
        if (!in.is_open())
            return;
        std::stringstream ss;
        ss << in.rdbuf();
        JsonValue v;
        if (!Json::Parse(ss.str(), v))
            return;
        if (const JsonValue* e = v.Get("enabled"); e && e->Kind == JsonValue::Type::Bool)
            enabled = e->Bool;
        if (const JsonValue* p = v.Get("port"); p && p->Kind == JsonValue::Type::Number && p->Number >= 1024 && p->Number <= 65535)
            port = (uint16_t)p->Number;
    }

    void MCPServer::SaveSettings(bool enabled, uint16_t port)
    {
        WriteUserOnlyFile(SettingsDir() / "mcp.json", std::string("{\"enabled\":") + (enabled ? "true" : "false") + ",\"port\":" + std::to_string(port) + "}\n");
    }

    bool MCPServer::Start(uint16_t port, std::string& error)
    {
        if (m_Running.load())
            return true;
        GetToken();
        auto* sock = new Conqueror::TCPSocket();
        if (!sock->Listen(port, 8, true))
        {
            delete sock;
            error = "Port " + std::to_string(port) + " is not available on 127.0.0.1.";
            return false;
        }
        sock->SetNonBlocking(true);
        m_Socket = sock;
        m_Port = port;
        m_StopRequested = false;
        m_Running = true;
        m_Thread = std::thread([this]() { Loop(); });
        CQ_CORE_INFO("MCP server listening on {0}", GetEndpoint());
        return true;
    }

    void MCPServer::Stop()
    {
        if (!m_Running.load())
            return;
        m_StopRequested = true;
        if (m_Thread.joinable())
            m_Thread.join();
        auto* sock = static_cast<Conqueror::TCPSocket*>(m_Socket);
        if (sock)
        {
            sock->Close();
            delete sock;
        }
        m_Socket = nullptr;
        m_Running = false;
        // Pending calls do not stay unanswered
        std::lock_guard<std::mutex> lock(m_QueueMutex);
        for (auto& c : m_Queue)
            c->Result.set_value("The editor stopped the MCP server.");
        m_Queue.clear();
        CQ_CORE_INFO("MCP server stopped");
    }

    void MCPServer::Loop()
    {
        auto* sock = static_cast<Conqueror::TCPSocket*>(m_Socket);
        while (!m_StopRequested.load())
        {
            const int fd = sock->Accept();
            if (fd < 0)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                continue;
            }
            sock->SetNonBlocking(fd, false);
            Conqueror::TCPSocket::SetReceiveTimeout(fd, 10000);
            HandleClient(fd);
            Conqueror::TCPSocket::CloseFd(fd);
        }
    }

    void MCPServer::HandleClient(int fd)
    {
        auto* sock = static_cast<Conqueror::TCPSocket*>(m_Socket);
        std::string data;
        size_t headerEnd = std::string::npos;
        uint8_t buf[8192];
        while (headerEnd == std::string::npos)
        {
            const int n = sock->Receive(buf, sizeof(buf), fd);
            if (n <= 0)
                return;
            data.append(reinterpret_cast<const char*>(buf), (size_t)n);
            headerEnd = data.find("\r\n\r\n");
            if (data.size() > 65536 && headerEnd == std::string::npos)
                return;
        }
        std::istringstream head(data.substr(0, headerEnd));
        std::string requestLine;
        std::getline(head, requestLine);
        std::istringstream rl(requestLine);
        std::string method, path;
        rl >> method >> path;
        std::unordered_map<std::string, std::string> headers;
        for (std::string line; std::getline(head, line);)
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            const size_t colon = line.find(':');
            if (colon == std::string::npos)
                continue;
            std::string value = line.substr(colon + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            headers[ToLower(line.substr(0, colon))] = value;
        }

        // A browser page sending requests to the local server (DNS rebinding) is blocked: the Origin can only be local
        if (auto it = headers.find("origin"); it != headers.end())
        {
            const std::string o = ToLower(it->second);
            const bool local = o.rfind("http://127.0.0.1", 0) == 0 || o.rfind("http://localhost", 0) == 0 || o.rfind("https://localhost", 0) == 0;
            if (!local)
            {
                SendAll(*sock, fd, HttpResponse(403, ""));
                return;
            }
        }
        auto auth = headers.find("authorization");
        if (auth == headers.end() || auth->second != "Bearer " + GetToken())
        {
            SendAll(*sock, fd, HttpResponse(401, RpcError("null", -32001, "Missing or wrong token. Copy the command from the editor's AI panel."),
                                            "WWW-Authenticate: Bearer\r\n"));
            return;
        }
        if (path != "/mcp" && path != "/")
        {
            SendAll(*sock, fd, HttpResponse(404, ""));
            return;
        }
        if (method != "POST")
        {
            // No server-to-client stream (GET / SSE): replies come back in the POST's own body
            SendAll(*sock, fd, HttpResponse(405, "", "Allow: POST\r\n"));
            return;
        }
        size_t length = 0;
        if (auto it = headers.find("content-length"); it != headers.end())
            length = (size_t)std::strtoull(it->second.c_str(), nullptr, 10);
        if (length > 8u * 1024u * 1024u)
        {
            SendAll(*sock, fd, HttpResponse(413, ""));
            return;
        }
        std::string body = data.substr(headerEnd + 4);
        while (body.size() < length)
        {
            const int n = sock->Receive(buf, sizeof(buf), fd);
            if (n <= 0)
                return;
            body.append(reinterpret_cast<const char*>(buf), (size_t)n);
        }
        body.resize(std::min(body.size(), length));
        int status = 200;
        const std::string reply = HandleMessage(body, status);
        SendAll(*sock, fd, HttpResponse(status, reply));
    }

    std::string MCPServer::HandleMessage(const std::string& body, int& status)
    {
        JsonValue msg;
        std::string parseError;
        if (!Json::Parse(body, msg, &parseError))
        {
            status = 400;
            return RpcError("null", -32700, "Parse error: " + parseError);
        }
        auto handleOne = [&](const JsonValue& req, bool& notification) -> std::string {
            const JsonValue* idv = req.Get("id");
            notification = idv == nullptr;
            const std::string id = idv ? Json::Serialize(*idv) : "null";
            const std::string method = req.GetString("method");
            const JsonValue* params = req.Get("params");
            if (method.empty())
                return notification ? std::string() : RpcError(id, -32600, "Invalid request");
            if (method == "initialize")
            {
                std::string version = "2025-06-18";
                if (params)
                {
                    const std::string asked = params->GetString("protocolVersion");
                    if (asked == "2025-06-18" || asked == "2025-03-26" || asked == "2024-11-05")
                        version = asked;
                }
                return RpcResult(id, "{\"protocolVersion\":" + Json::Quote(version) +
                                     ",\"capabilities\":{\"tools\":{\"listChanged\":false}}" +
                                     ",\"serverInfo\":{\"name\":\"conqueror-engine\",\"title\":\"Conqueror's Engine editor\",\"version\":" + Json::Quote(CQ_ENGINE_VERSION) + "}" +
                                     ",\"instructions\":" + Json::Quote("Tools that read and edit the scene open in the Conqueror's Engine editor (entities, transforms, components, lights, materials, physics, cameras, UI, audio) and create project assets. Changes happen live in the editor.") + "}");
            }
            if (notification)
                return std::string();   // notifications/initialized, notifications/cancelled ...
            if (method == "ping")
                return RpcResult(id, "{}");
            if (method == "tools/list")
                return RpcResult(id, ToolsListJson());
            if (method == "tools/call")
            {
                const std::string name = params ? params->GetString("name") : std::string();
                bool known = false;
                for (const auto& t : AITools::GetToolDefinitions())
                    known |= t.Name == name;
                if (!known)
                    return RpcError(id, -32602, "Unknown tool: " + name);
                const JsonValue* args = params ? params->Get("arguments") : nullptr;
                const std::string argsJson = args ? Json::Serialize(*args) : "{}";
                bool timedOut = false;
                const std::string result = RunOnMainThread(name, argsJson, timedOut);
                m_Calls.fetch_add(1);
                return RpcResult(id, "{\"content\":[{\"type\":\"text\",\"text\":" + Json::Quote(result) + "}],\"isError\":" + (timedOut ? "true" : "false") + "}");
            }
            return RpcError(id, -32601, "Method not found: " + method);
        };

        if (msg.IsArray())
        {
            std::string out;
            for (const auto& req : msg.Array)
            {
                bool notification = false;
                const std::string r = handleOne(req, notification);
                if (!r.empty())
                    out += (out.empty() ? "" : ",") + r;
            }
            if (out.empty())
            {
                status = 202;
                return std::string();
            }
            return "[" + out + "]";
        }
        bool notification = false;
        std::string r = handleOne(msg, notification);
        if (r.empty())
            status = 202;
        return r;
    }

    std::string MCPServer::RunOnMainThread(const std::string& tool, const std::string& args, bool& timedOut)
    {
        auto call = std::make_shared<PendingCall>();
        call->Tool = tool;
        call->Args = args;
        auto future = call->Result.get_future();
        {
            std::lock_guard<std::mutex> lock(m_QueueMutex);
            m_Queue.push_back(call);
        }
        if (future.wait_for(std::chrono::seconds(60)) != std::future_status::ready)
        {
            timedOut = true;
            return "The editor did not run the tool within 60 seconds (is it paused or busy?).";
        }
        return future.get();
    }

    void MCPServer::Pump(Scene* activeScene)
    {
        std::deque<std::shared_ptr<PendingCall>> calls;
        {
            std::lock_guard<std::mutex> lock(m_QueueMutex);
            calls.swap(m_Queue);
        }
        for (auto& c : calls)
        {
            std::string result;
            try
            {
                result = activeScene ? AITools::ExecuteTool(activeScene, c->Tool, c->Args) : std::string("No scene is open in the editor.");
            }
            catch (const std::exception& e)
            {
                result = std::string("Tool failed: ") + e.what();
            }
            c->Result.set_value(result);
        }
    }
}
