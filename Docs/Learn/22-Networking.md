# Networking
<!-- icon: network | summary: Multiplayer sessions (host, server, client), network objects, synchronized transforms and variables, RPCs, the Multiplayer window, Steam lobbies. -->

## Setting up a session

1. Add a **Network Manager** to the scene (GameObject > Create Empty, then Add Component). Its fields:

   | Field | What it does |
   |-------|--------------|
   | Transport | **UDP (ENet)**, or **Steam P2P** (needs the Steam client and steam_api next to the game; the address is then the host's SteamID) |
   | Address, Port | Where clients connect (default 127.0.0.1 : 7777) |
   | Max Clients | How many players may join |
   | Auto Start | Starts the session when the game starts; built games also accept `--host`, `--server` and `--connect <address>` |
   | Interpolation Delay | Clients draw remote objects this far in the past so movement stays smooth despite jitter |
   | Spawn Point, Spawn Spacing | Where the player prefab of every client appears |

2. Give every object that must exist on every machine a **Network Object**. Scene objects are matched automatically; objects
   spawned at run time need a prefab (`NetSpawn`).
3. Add **Network Transform** to objects that move (server authority by default; **Owner** authority lets the owning client drive
   it, for player characters), **Network Rigidbody** to physics bodies (copies without authority follow the Network Transform) and
   **Network Animator** to animated characters (state machine parameters follow the authority).

## The Multiplayer window

**Window > Multiplayer > Multiplayer** starts a session while testing: choose the Transport and Port, then **Host**, **Server** or
**Join** (Play starts first if needed), and **Stop Session**. It shows the status, the local client, ping, upload / download,
messages, the network objects and the connected clients, and has a **Steam** section (Connect to Steam, Create Lobby, Join, Copy
Lobby Id, Leave Lobby).

## Scripting

```cqs
using nativebridge;

script Door : ConquerorScript
{
    func Update(dt)
    {
        if (NetIsOwner() && IsKeyDown("E")) { NetRpcServer("Interact"); }
    }

    // Runs on the server; the replicated variable reaches every machine
    func Interact() { NetSetVar("doorOpen", true); }
}
```

| Function | What it does |
|----------|--------------|
| `NetStartHost(port?)`, `NetStartServer(port?)`, `NetStartClient(address?, port?)`, `NetShutdown()` | Sessions |
| `NetIsServer()`, `NetIsClient()`, `NetIsHost()`, `NetIsOwner(entity?)`, `NetIsConnected()` | Where this code runs |
| `NetSpawn(prefab, x, y, z, owner?)`, `NetDespawn(entity?)`, `NetChangeOwner(entity, clientId)` | Server: network objects |
| `NetSetVar / NetGetVar(name, ...)` | Replicated variables of this object; `OnNetworkVariableChanged(name, value)` fires on change |
| `NetRpcServer / NetRpcClients / NetRpcOwner / NetRpcAll(method, args...)` | Call a method of this object's scripts on other machines |
| `NetEntityRpc(entity, target, method, args...)` | RPC on another object |
| `NetSend(name, value)` | A broadcast message: `OnNetMessage(name, value, senderId)` |
| `NetGetNetworkId(entity?)`, `NetFindEntity(networkId)` | The id that is the same on every machine |
| `NetGetPing()`, `NetGetStats()`, `NetGetStatus()`, `NetGetLastError()` | Diagnostics |

Callbacks: `OnClientConnected(clientId)` runs when a client is accepted.

## Steam

`SteamIsAvailable()` loads steam_api and connects to the running Steam client. Lobbies: `SteamCreateLobby(maxMembers, public)`,
`SteamRequestLobbyList()`, `SteamJoinLobby(lobbyId)`, `SteamLeaveLobby()`, lobby data, `SteamGetLobbyOwner` (connect to it with
the Steam P2P transport). The results arrive in `OnSteamLobbyCreated`, `OnSteamLobbyList` and `OnSteamLobbyEntered`.

The full list: [Scripting API](../Reference/ScriptingAPI.md#network).

## Related

- [Components](../Reference/Components.md#network): every network component field.
- [Prefabs & Scenes](05-PrefabsAndScenes.md): spawned network objects are prefabs.
