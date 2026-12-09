#include "WebClient.h"
#include "TCPSocket.h"
#include "Core/Utils/URLUtils.h"
#include "Core/Utils/Crypto.h"
#include "Core/Logging/Log.h"
#include <unordered_map>
#include <vector>
#include <sstream>

#include <functional>
#include <algorithm>
#include <cstring>
#include <cerrno>
#include "Core/Utils/ChildProcess.h"


namespace Conqueror::Networking {

    static std::unordered_map<int, TCPSocket*> s_WebSockets;
    static int s_NextWsID = 1;

    HttpResponse WebClient::HttpRequest(const std::string& url, const std::string& method, const std::string& body) {
        HttpResponse response;
        std::string host = URLUtils::GetHost(url);
        std::string path = URLUtils::GetPath(url);
        if (path.empty()) path = "/";
        
        TCPSocket socket;
        // Connect to port 80 (HTTPS not supported in this simple client yet)
        if (!socket.Connect(host, 80)) {
            response.Status = 0;
            return response;
        }
        
        std::string req = method + " " + path + " HTTP/1.1\r\n";
        req += "Host: " + host + "\r\n";
        req += "Connection: close\r\n";
        if (!body.empty()) {
            req += "Content-Length: " + std::to_string(body.length()) + "\r\n";
        }
        req += "\r\n";
        req += body;
        
        socket.Send((const uint8_t*)req.data(), req.size());
        
        std::string fullRes;
        uint8_t buf[4096];
        while (true) {
            int r = socket.Receive(buf, sizeof(buf));
            if (r <= 0) break;
            fullRes.append((char*)buf, r);
        }
        
        // Parse HTTP
        size_t headerEnd = fullRes.find("\r\n\r\n");
        if (headerEnd != std::string::npos) {
            response.Body = fullRes.substr(headerEnd + 4);
            size_t space1 = fullRes.find(' ');
            if (space1 != std::string::npos) {
                size_t space2 = fullRes.find(' ', space1 + 1);
                if (space2 != std::string::npos) {
                    try {
                        response.Status = std::stoi(fullRes.substr(space1 + 1, space2 - space1 - 1));
                    } catch (...) {}
                }
            }
        }
        
        socket.Close();
        return response;
    }

    int WebClient::WebSocketConnect(const std::string& url) {
        std::string host = URLUtils::GetHost(url);
        std::string path = URLUtils::GetPath(url);
        if (path.empty()) path = "/";
        
        TCPSocket* socket = new TCPSocket();
        if (!socket->Connect(host, 80)) {
            delete socket;
            return -1;
        }
        
        // WebSocket Handshake
        std::string key = "dGhlIHNhbXBsZSBub25jZQ=="; // mock key
        std::string req = "GET " + path + " HTTP/1.1\r\n";
        req += "Host: " + host + "\r\n";
        req += "Upgrade: websocket\r\n";
        req += "Connection: Upgrade\r\n";
        req += "Sec-WebSocket-Key: " + key + "\r\n";
        req += "Sec-WebSocket-Version: 13\r\n\r\n";
        
        socket->Send((const uint8_t*)req.data(), req.size());
        
        uint8_t buf[4096];
        int r = socket->Receive(buf, sizeof(buf));
        if (r <= 0) {
            delete socket;
            return -1;
        }
        
        std::string res((char*)buf, r);
        if (res.find("101 Switching Protocols") == std::string::npos) {
            delete socket;
            return -1;
        }
        
        int id = s_NextWsID++;
        s_WebSockets[id] = socket;
        return id;
    }

    bool WebClient::WebSocketSend(int wsId, const std::string& message) {
        if (s_WebSockets.find(wsId) == s_WebSockets.end()) return false;
        TCPSocket* socket = s_WebSockets[wsId];
        
        // Frame: FIN=1, Opcode=1 (text)
        std::vector<uint8_t> frame;
        frame.push_back(0x81); 
        
        size_t len = message.length();
        if (len <= 125) {
            frame.push_back((uint8_t)(len | 0x80)); // Mask bit = 1
        } else if (len <= 65535) {
            frame.push_back(126 | 0x80);
            frame.push_back((len >> 8) & 0xFF);
            frame.push_back(len & 0xFF);
        } else {
            return false; // too large for this simple client
        }
        
        // Masking key
        uint8_t mask[4] = { 0x12, 0x34, 0x56, 0x78 };
        frame.push_back(mask[0]); frame.push_back(mask[1]);
        frame.push_back(mask[2]); frame.push_back(mask[3]);
        
        for (size_t i = 0; i < len; ++i) {
            frame.push_back(message[i] ^ mask[i % 4]);
        }
        
        return socket->Send(frame.data(), frame.size());
    }

    std::string WebClient::WebSocketReceive(int wsId) {
        if (s_WebSockets.find(wsId) == s_WebSockets.end()) return "";
        TCPSocket* socket = s_WebSockets[wsId];
        
        // Very simple unmasked frame reading (servers don't mask)
        uint8_t header[2];
        int r = socket->Receive(header, 2);
        if (r < 2) return "";
        
        int len = header[1] & 0x7F;
        if (len == 126) {
            uint8_t ext[2];
            socket->Receive(ext, 2);
            len = (ext[0] << 8) | ext[1];
        } else if (len == 127) {
            return ""; // Not supported
        }
        
        if (len == 0) return "";
        
        std::vector<uint8_t> payload(len);
        int total = 0;
        while (total < len) {
            r = socket->Receive(payload.data() + total, len - total);
            if (r <= 0) return "";
            total += r;
        }
        
        return std::string(payload.begin(), payload.end());
    }
    
    void WebClient::WebSocketDisconnect(int wsId) {
        if (s_WebSockets.find(wsId) != s_WebSockets.end()) {
            s_WebSockets[wsId]->Close();
            delete s_WebSockets[wsId];
            s_WebSockets.erase(wsId);
        }
    }

    namespace
    {
        // A quoted value in curl config file syntax (\\ \" \n \r \t escapes)
        std::string CurlQuote(const std::string& v)
        {
            std::string out = "\"";
            out.reserve(v.size() + 8);
            for (char c : v)
            {
                switch (c)
                {
                    case '\\': out += "\\\\"; break;
                    case '"': out += "\\\""; break;
                    case '\n': out += "\\n"; break;
                    case '\r': out += "\\r"; break;
                    case '\t': out += "\\t"; break;
                    default: out += c; break;
                }
            }
            out += "\"";
            return out;
        }

        const char* kStatusMarker = "__CQ_HTTP_STATUS__";

        // The request is given to curl as configuration on standard input, not on the command line: the API key / authorization header does
        // not show in the process list (ps), the header and body never go to a shell (the old version ran a "curl -H \"...\"" command through
        // the shell: a $( ) or backquote in a value ran in the shell). The body goes with data-raw (no file is read even if it starts with @)
        std::string BuildCurlConfig(const std::string& url, const std::string& method, const std::string& body,
                                    const std::unordered_map<std::string, std::string>& headers, bool stream)
        {
            std::string cfg;
            cfg += "silent\n";
            if (stream)
                cfg += "no-buffer\n";
            cfg += "request = " + CurlQuote(method) + "\n";
            cfg += "url = " + CurlQuote(url) + "\n";
            for (const auto& [key, value] : headers)
                cfg += "header = " + CurlQuote(key + ": " + value) + "\n";
            if (!body.empty())
                cfg += "data-raw = " + CurlQuote(body) + "\n";
            cfg += std::string("write-out = ") + CurlQuote(std::string("\n") + kStatusMarker + "%{http_code}\n") + "\n";
            return cfg;
        }

        // Starts curl without a shell, writes the configuration to its standard input, hands its output to onData
        // piece by piece
        bool RunCurl(const std::string& config, const std::function<void(const char*, size_t)>& onData)
        {
#ifdef _WIN32
            const char* exe = "curl.exe";
#else
            const char* exe = "curl";
#endif
            return ChildProcess::Run({ exe, "--config", "-" }, config, std::string(), onData);
        }
    }

    HttpResponse WebClient::HttpsRequest(const std::string& url,
                                          const std::string& method,
                                          const std::string& body,
                                          const std::unordered_map<std::string, std::string>& headers)
    {
        HttpResponse response;
        std::string raw;
        if (!RunCurl(BuildCurlConfig(url, method, body, headers, false), [&](const char* d, size_t n) { raw.append(d, n); }))
        {
            response.Body = "Failed to run curl binary";
            return response;
        }
        const size_t marker = raw.rfind(kStatusMarker);
        if (marker != std::string::npos)
        {
            try { response.Status = std::stoi(raw.substr(marker + std::strlen(kStatusMarker))); } catch (...) {}
            size_t end = marker;
            if (end > 0 && raw[end - 1] == '\n')
                --end;
            response.Body = raw.substr(0, end);
        }
        else
            response.Body = raw;
        return response;
    }

    HttpResponse WebClient::HttpsStreamRequest(const std::string& url,
                                                 const std::string& method,
                                                 const std::string& body,
                                                 const std::unordered_map<std::string, std::string>& headers,
                                                 std::function<void(const std::string& line)> onLineReceived)
    {
        HttpResponse response;
        std::string currentLine;
        std::string fullBody;
        auto emit = [&](std::string line) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.rfind(kStatusMarker, 0) == 0)
            {
                try { response.Status = std::stoi(line.substr(std::strlen(kStatusMarker))); } catch (...) {}
                return;
            }
            fullBody += line;
            fullBody += '\n';
            if (onLineReceived)
                onLineReceived(line);
        };
        const bool ok = RunCurl(BuildCurlConfig(url, method, body, headers, true), [&](const char* d, size_t n) {
            currentLine.append(d, n);
            size_t nl;
            while ((nl = currentLine.find('\n')) != std::string::npos)
            {
                std::string line = currentLine.substr(0, nl);
                currentLine.erase(0, nl + 1);
                emit(std::move(line));
            }
        });
        if (!ok)
        {
            response.Status = 0;
            response.Body = "Failed to run curl binary";
            return response;
        }
        if (!currentLine.empty())
            emit(currentLine);
        // The empty line before the last line separates the status code marker
        if (fullBody.size() >= 2 && fullBody.compare(fullBody.size() - 2, 2, "\n\n") == 0)
            fullBody.pop_back();
        response.Body = fullBody;
        return response;
    }

}
