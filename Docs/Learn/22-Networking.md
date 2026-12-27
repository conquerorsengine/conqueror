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

## Component fields

All defaults are the values a new component starts with.

**Network Manager**

| Field | Default | Meaning |
|-------|---------|---------|
| Transport | UDP (ENet) | The other option is Steam P2P. |
| Address, Port | 127.0.0.1, 7777 | Where clients connect. |
| Max Clients | 16 | How many players may join. |
| Auto Start | None | None, Host, Server or Client. |
| Tick Rate | 30 | How many times per second the state is sent. |
| Interpolation Delay | 0.1 | Seconds that remote objects are drawn in the past. |
| Player Prefab | none | The prefab spawned for every client. |
| Spawn Point, Spawn Spacing | 0 0 0, 2 | Where players appear and the gap between them. |

**Network Object**: Prefab (the prefab used to spawn it on other machines), Destroy With Owner (on by default: the object is
removed when its owner leaves), and the read-only Network ID and Owner Client.

**Network Transform** (needs a Network Object)

| Field | Default | Meaning |
|-------|---------|---------|
| Sync Position, Sync Rotation, Sync Scale | on, on, off | What is sent. |
| Authority | Server | Server, or Owner so the owning client drives the object. |
| Interpolate | on | Smooths the movement of remote copies. |
| Position Threshold, Rotation Threshold | 0.001, 0.1 | A change smaller than this is not sent, which saves bandwidth. |

**Network Rigidbody** (needs a Network Transform): Auto Update Kinematic State is on by default. Copies of the body on machines
without authority become kinematic and follow the Network Transform instead of simulating.

**Network Animator** (needs a Network Object): Floats, Ints, Bools and Triggers are each synchronized by default, and Float
Threshold (0.01) is the smallest change of a float that is sent.

## How a session runs

- **Host:** one machine is the server and also a player. Its client id is 0.
- **Server:** a dedicated server has no local player.
- **Client:** connects to the address and port. When the server accepts it, `OnClientConnected(clientId)` runs on the server
  and the Network Manager spawns the Player Prefab for that client.
- **Authority:** the server decides by default. For an object with Owner authority, the owning client moves it and the server
  passes the movement on.
- **Variables and RPCs:** a replicated variable reaches every machine. An RPC runs a method of the same object's scripts on
  the machine you name: the server, the clients, the owner or all.
- **Leaving:** `NetShutdown()` leaves or stops the session. Spawned network objects are removed.

To try it on one computer, start one instance as **Host** in the Multiplayer window and a second instance of the game with
`--connect 127.0.0.1`.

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

More functions:

| Function | What it does |
|----------|--------------|
| `NetLocalClientId()`, `NetGetOwner(entity?)` | This machine's client id (the host is 0) and the owner of an object |
| `NetClientCount()`, `NetGetClients()` | Connected players and their ids (server side) |
| `NetIsOnline()` | True while a session is running, connecting included |
| `NetGetEntityVar(entity, name, default?)`, `NetSetEntityVar(entity, name, value)` | Replicated variables of another object |
| `NetEnableEncryption()`, `NetIsEncryptionEnabled()` | Encrypts the connection (AES-256-GCM with an RSA-2048 key exchange) |
| `NetOpenNATPort(port)`, `NetCloseNATPort(port)`, `NetGetExternalIP()` | Open a UDP port in the router with UPnP so others can join |
| `NetHttpRequest(url, method, body)` | A blocking HTTP request (`http://` on port 80 only, no https) |
| `NetWebSocketConnect(url)`, `NetWebSocketSend(id, text)`, `NetWebSocketReceive(id)` | A text WebSocket (`ws://` on port 80 only) |

Callbacks: `OnClientConnected(clientId)` runs when a client is accepted.

## Steam

`SteamIsAvailable()` loads steam_api and connects to the running Steam client. Lobbies: `SteamCreateLobby(maxMembers, public)`,
`SteamRequestLobbyList()`, `SteamJoinLobby(lobbyId)`, `SteamLeaveLobby()`, lobby data, `SteamGetLobbyOwner` (connect to it with
the Steam P2P transport). The results arrive in `OnSteamLobbyCreated`, `OnSteamLobbyList` and `OnSteamLobbyEntered`.

The full list: [Scripting API](../Reference/ScriptingAPI.md#network).

## Related

- [Components](../Reference/Components.md#network): every network component field.
- [Prefabs & Scenes](05-PrefabsAndScenes.md): spawned network objects are prefabs.
