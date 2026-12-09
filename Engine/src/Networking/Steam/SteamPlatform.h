#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Conqueror
{
    // Steamworks integration. The steam_api library (libsteam_api.so / steam_api64.dll / libsteam_api.dylib)
    // is loaded at run time; there is no SDK build dependency. If the Steam client is not running or the
    // library is not found, everything is harmlessly disabled (IsAvailable() == false).
    //
    // During development steam_appid.txt (e.g. 480 = the Spacewar test app) must be put into the game folder.
    class CQ_API SteamPlatform
    {
    public:
        // Loads the library and starts SteamAPI (may be called again)
        static bool Initialize();
        static void Shutdown();
        static bool IsAvailable();
        static const std::string& GetLastError();

        // Every frame: processes the callbacks (lobby results, P2P session requests)
        static void RunCallbacks();

        static uint64_t GetSteamID();
        static std::string GetPersonaName();

        // ── Lobbies ──
        // The result comes with a callback: the lobby ID (0 on failure)
        static bool CreateLobby(int maxMembers, bool publicLobby);
        static bool JoinLobby(uint64_t lobbyId);
        static void LeaveLobby();
        static bool RequestLobbyList();
        static uint64_t GetCurrentLobby();
        static uint64_t GetLobbyOwner(uint64_t lobbyId);
        static bool SetLobbyData(const std::string& key, const std::string& value);
        static std::string GetLobbyData(uint64_t lobbyId, const std::string& key);

        struct Events
        {
            std::function<void(uint64_t lobbyId)> LobbyCreated;
            std::function<void(uint64_t lobbyId, uint64_t ownerId)> LobbyEntered;
            std::function<void(const std::vector<uint64_t>& lobbies)> LobbyList;
            std::function<void(uint64_t lobbyId)> JoinRequested;   // friend invite / overlay "Join game"
        };
        static Events& GetEvents();

        // ── P2P messages (ISteamNetworkingMessages) - used by NetTransportSteam ──
        static bool SendP2P(uint64_t steamId, const void* data, uint32_t size, bool reliable, int channel);
        // Receives the pending messages on a channel: (sender, data)
        static void ReceiveP2P(int channel, std::vector<std::pair<uint64_t, std::vector<uint8_t>>>& out);
        static void AcceptP2PSession(uint64_t steamId);
        static void CloseP2PSession(uint64_t steamId);
        static float GetP2PPing(uint64_t steamId);
        // Session request / error notifications (the transport turns them into connection events)
        static std::function<void(uint64_t steamId)>& OnSessionRequest();
        static std::function<void(uint64_t steamId)>& OnSessionFailed();
    };
}
