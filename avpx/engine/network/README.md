# avpx/engine/network: multiplayer and online play

This folder is everything a network game needs: connecting machines, the messages they send each other, drawing the other
machines' characters, and playing through a relay, a server that passes a game's packets between players who cannot reach
each other directly. One machine is the host, which runs the game; the others are joiners.

## The game's network

| File | What it does |
|---|---|
| `avpx/engine/network/networking.cpp`, `networking.h` | The core, built on ENet, the library that carries the messages. Starting and stopping the network (`Net_Initialise`), hosting (`Net_HostGame`), joining (`Net_ConnectToSession`), leaving (`Net_Disconnect`), and passing messages in and out (`Net_Send`, `Net_Receive`). WHO IS WHO, above `Net_HostPlayerID`, says how the host knows who sent what. The host's side of the request to join is here too. `networking.h` holds `kMultiplayerVersion`, the number two copies of the game must share to play together. |
| `avpx/engine/network/pldnet.cpp`, `pldnet.h` | The game's messages: one `AddNetMsg_...` function to send each kind (a player's state, a kill, the scores) and one `ProcessNetMsg_...` to read and check it. `kNetPartRules` is the table every message part is checked against. At about 15,000 lines it is the longest file in the engine. |
| `avpx/engine/network/net_version_check.h` | Stops the build when a message's size changes and `kMultiplayerVersion` does not, so two versions that would misread each other refuse to connect instead. |
| `avpx/engine/network/net_alone.h` | Whether nobody else can be in this game: the rule the developer's views ask before they show anything a wall hides. |

## Ghosts: the other machines' characters

| File | What it does |
|---|---|
| `avpx/engine/network/pldghost.cpp`, `pldghost.h` | Ghosts: the figures that stand for other players and their things on this machine, made, moved, animated and killed from the news that arrives. |
| `avpx/engine/network/ghost_guess.h` | How a figure is moved on between two messages, by its last speed, and when it stops. |
| `avpx/engine/network/npc_ghosts.cpp`, `npc_ghosts.h`, `npc_kinds.h` | Ghosts of the computer-run characters. The host alone runs them; every other machine only draws them where the host says. `npc_kinds.h` has the kinds and the checks on the numbers a message carries about them. |

## Rules kept apart so tests can run them

| File | What it does |
|---|---|
| `avpx/engine/network/net_checks.h` | Is each value in a message one the game can use: places in tables, a message's parts against `kNetPartRules`, what a client may send each second, and the log's count of refusals. |
| `avpx/engine/network/lift_checks.h` | The checks on what a message says about a platform lift. |
| `avpx/engine/network/level_events.h` | The things in a level that happen on one machine and must reach all of them, such as an item picked up, and who may report one. |
| `avpx/engine/network/coop_lobby.h` | The co-op campaign lobby: the host's choice, a joiner's answer about the map, the players the host removed, and the rows of the lobby's pages. |

## Around a connection

| File | What it does |
|---|---|
| `avpx/engine/network/net_host.cpp`, `net_host.h` | The one place an ENet host is made, with the game's own limits and a checksum on every packet. |
| `avpx/engine/network/net_close.cpp`, `net_close.h` | Leaving without losing the last messages: each connection closes once what's waiting has gone. |
| `avpx/engine/network/net_stats.h` | The log's lines every 10 seconds about each connection (round trip, loss, resends), by its number, never its address. |
| `avpx/engine/network/net_watch.h` | Two more lines for that report: how this machine's frames went, and how often the other figures waited for news. |

## Online play: the relay and its list

| File | What it does |
|---|---|
| `avpx/engine/network/relay_shared.h`, `net_relay.h` | The relay as the game sees it: why there is one, the messages the game sends it and hears from it, and what a host (`NetRelayHost`) and a joiner (`NetRelayJoiner`) do with them. Start here for online play. |
| `avpx/engine/network/relay_list.cpp`, `relay_list.h` | The server's list of games, read over HTTPS on a thread of its own, each server held to its pinned key: a host puts its game on it, a player picks one from it, and the relay's keys come from it. One model for every `servers.cfg` line. |
| `avpx/engine/network/relay_list_text.cpp`, `relay_list_text.h` | The words that go to the list and come back: the bodies sent, the answers read, each field held to the protocol's limits, and the one reader of a plain address. |
| `avpx/engine/network/relay_auto.cpp`, `relay_auto.h` | A copy of the game that hosts or joins through the relay by itself (`-dev -relayhost`, `-dev -relayjoin`), for tests with nobody at the keyboard. |

## servers.cfg and the player's yes

| File | What it does |
|---|---|
| `avpx/engine/network/servers_cfg.cpp`, `servers_cfg.h` | `servers.cfg`, the plain text list of servers the game may play through: every rule a line must keep, and the servers the game ships with. |
| `avpx/engine/network/servers_cfg_file.cpp`, `servers_cfg_file.h` | Finding `servers.cfg` in the game's folder beside `bin`, and reading it through one handle. |
| `avpx/engine/network/net_server_fingerprint.h` | A line's fingerprint: the one number that proves its server is the right one, made from the server's key and its relay's keys. |
| `avpx/engine/network/servers_trust.cpp`, `servers_trust.h` | The player's yes to a line: what it is the hash of, and the kept file's text. |
| `avpx/engine/network/servers_yes_store.cpp`, `servers_yes_store.h` | Keeping the yeses on this PC: only this Windows user's own plain file, read whole and written whole. |

## The handshakes and the sealing

| File | What it does |
|---|---|
| `avpx/engine/network/net_handshake_a.cpp`, `net_handshake_a.h` | Handshake A, between the game and a relay: the relay proves it holds the keys its line names, and the two agree on keys. |
| `avpx/engine/network/net_relay_v2.h` | The game's session with one relay: the cookie round, handshake A with its resends, then the sealed control channel; and timing relays by the cookie round. |
| `avpx/engine/network/net_relay_keys.h` | A relay's public keys, and their fingerprint, the relay's id. |
| `avpx/engine/network/net_handshake_b.h`, `net_peer_v2.h` | Handshake B, between a joiner and its host, end to end through the relay, and `net_peer_v2.h`'s running of it over a real network: datagrams, resends, timers, and the check code the two players can read to each other. |
| `avpx/engine/network/net_identity.h` | A game identity, made fresh for each game: the keys handshake B proves a host or a joiner by. |
| `avpx/engine/network/net_noise.h` | The Noise framework's state both handshakes run on: the transcript, the chaining key, and the keys it splits into. |
| `avpx/engine/network/net_sealed_control.h`, `net_sealed_game.h` | After a handshake: every message to the relay, and every game packet, sealed (encrypted, with proof that nothing was changed). |
| `avpx/engine/network/net_v2_direction.h`, `net_v2_replay.h`, `net_v2_fragments.h` | The keys of each direction and their epochs, refusing a message that comes twice, and cutting long handshake messages into 1,200-byte datagrams. |

## Cryptography

| File | What it does |
|---|---|
| `avpx/engine/network/net_crypto.h` | The classical half the code above asks for (P-384, AES-GCM, SHA-2 and HMAC, the system's randomness), answered by Windows' own cryptography. |
| `avpx/engine/network/net_pq.h`, `net_pq_native.cpp`, `net_pq_none.cpp` | The post-quantum half (ML-KEM-1024, ML-DSA-87), the kind meant to hold even against a future quantum computer. `net_pq_native.cpp` is the game's; `net_pq_none.cpp` refuses everything, for the tests that need version 2 refused. |
| `avpx/engine/network/pq_key_exchange.cpp`, `pq_key_exchange.h`, `pq_signature_check.cpp`, `pq_signature_check.h` | The wrappers over the two libraries built from source, mlkem-native and mldsa-native: every size checked before a library is called. |

A good file to start with is `avpx/engine/network/networking.h`, then `avpx/engine/network/relay_shared.h`.

## How it runs

`Net_Initialise` (`avpx/engine/network/networking.cpp`) runs as the game starts: it reads the settings file's port and speeds and opens nothing. On the Online page, `avpx/engine/network/relay_list.cpp` reads `servers.cfg` (only in a build made to play online), asks the player's yes to each line, and its own thread asks each agreed line's server, over HTTPS held to the line's pinned key, for its games and its relay's keys. A host (`Net_HostGame`) makes its ENet host, opens a sealed channel to its line's relay (the cookie round, then handshake A, `avpx/engine/network/net_relay_v2.h`), asks it for a room, and puts the game on the list with the room's code. Each joiner the relay names gets a handshake B of its own on its port (`avpx/engine/network/net_peer_v2.h`), and from then on every ENet packet between the two goes sealed. A joiner (`Net_ConnectToSession`) does the same from its side: the channel to the relay, `JOIN` with the game's code, the hellos until `READY`, handshake B with the host the list named, then ENet's connection and its request to join, which a person at the host answers. Each frame `NetCollectMessages` (`avpx/engine/network/pldnet.cpp`) has `Net_Receive` hand over only the game messages that passed every check, and `ProcessNetMsg_...` reads each part; the game's own state goes out through `AddNetMsg_...` and `NetSendMessages`. `avpx/engine/network/pldghost.cpp` and `avpx/engine/network/npc_ghosts.cpp` draw the other machines' figures from that news. `Net_Disconnect` sends what's waiting, closes each connection with the other end told, closes the room and wipes every key.

```
start:    Net_Initialise: the settings read, nothing opened
Online:   servers.cfg -> the player's yes -> each server: games, relay keys   (HTTPS, pinned key)
host:     Net_HostGame -> ENet host -> to the relay: cookie, handshake A, sealed channel
          -> HOST_OPEN -> HOST_OPENED (code, pass) -> the game goes on the list
          -> NEW_JOINER -> handshake B on that joiner's port -> its packets sealed
join:     Net_ConnectToSession -> to the relay: cookie, handshake A -> JOIN (code)
          -> JOIN_PORT, hellos, READY -> handshake B with the host the list named
          -> ENet connects through the relay -> request to join -> the host's person says yes
          -> NET_SETPLAYERID
frame:    Net_Receive (WHO IS WHO, Net_GameMessageIsGood, the budget) -> ProcessNetMsg_*
          AddNetMsg_* -> the send buffer -> NetSendMessages -> Net_Send
          the ghosts drawn from the news   (pldghost.cpp, npc_ghosts.cpp)
leave:    Net_Disconnect: goodbyes, the room closed, every key wiped
```

## Good to know

- **Anything that arrives is hostile until checked.** Anyone on the network can send anything. A game message has to pass
  its checks (`Net_GameMessageIsGood`) before anyone reads it, and a client can only speak for itself. A new message needs the same.
- **Changing a message means raising `kMultiplayerVersion`.** `net_version_check.h` stops the build if a message's size
  changes and the number does not, so two versions that would misread each other refuse to connect instead.
- **Games are found on a server's list and played through its relay, sealed.** The change notes at the top of
  `networking.cpp` say so, and that the search for games on the local network was taken out; `Net_FindAvPSessions` there
  now only empties the list of games found.
- **No cryptography is invented here.** The classical half is answered by the system
  (`avpx/platform/windows/net_crypto_cng.cpp`), and the post-quantum half by two libraries built from their source
  (`vcpkg-overlay-ports/mlkem-native/`, `vcpkg-overlay-ports/mldsa-native/`) through the two `pq_*.cpp` wrappers.
- **Online play is a build's choice, and for Windows only today.** Only a build made with the define `AVPX_ONLINE_PLAY`
  reads `servers.cfg` (`ThisBuildPlaysOnline` in `relay_list.cpp`); any other build goes on as if there were no servers.
  `relay_list.cpp` (it uses WinHTTP) and `servers_yes_store.cpp` are in the Windows-only list of `cmake/avp_sources.cmake`,
  and on Linux `avpx/platform/linux/platform_crypto_none.cpp` answers the cryptography calls with a refusal.
- `net_relay.h` and `net_relay_v2.h` hold their code in the header and never send or read anything
  themselves: they are told the time and what arrived, and say what to send. That lets a test drive them without a network.
- A game started by a lobby (`-server`, `-client`) exits at once: `Net_InitLobbiedGame` has no lobby code behind it any more.
