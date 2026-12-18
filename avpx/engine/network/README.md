# avpx/engine/network: multiplayer and online play

This folder is everything a network game needs: connecting machines, the messages they send each other, drawing the other
machines' characters, and playing through a relay, a server that passes a game's packets between players who cannot reach
each other directly. One machine is the host, which runs the game; the others are joiners.

| File | What it does |
|---|---|
| `avpx/engine/network/networking.cpp`, `networking.h` | The core, built on ENet, the library that carries the messages. Starting and stopping the network (`Net_Initialise`), hosting (`Net_HostGame`), joining, leaving (`Net_Disconnect`), and passing messages in and out. `networking.h` also holds `kMultiplayerVersion`, the number two copies of the game must share to play together. |
| `avpx/engine/network/pldnet.cpp`, `pldnet.h` | The game's messages: one `AddNetMsg_...` function to send each kind (a player's state, a kill, the scores) and one `ProcessNetMsg_...` to read and check it. At nearly 15,000 lines it is the longest file in the engine after the maths tables. |
| `avpx/engine/network/pldghost.cpp`, `pldghost.h`, `ghost_guess.h` | Ghosts: the figures that stand for other players and their things on this machine, made and moved from the news that arrives. `ghost_guess.h` is how a figure is moved on between two messages. |
| `avpx/engine/network/npc_ghosts.cpp`, `npc_ghosts.h`, `npc_kinds.h` | Ghosts of the computer-run characters. The host alone runs them; every other machine only draws them where the host says. |
| `avpx/engine/network/net_checks.h`, `lift_checks.h`, `level_events.h`, `coop_lobby.h` | Rules and checks kept apart from the game so tests can run them: is each value in a message one the game can use, which level events every machine must be told, and what is allowed in the co-op lobby. |
| `avpx/engine/network/net_host.cpp`, `net_close.cpp`, `net_stats.h`, `net_watch.h` | Around a connection: making an ENet end with the game's own limits, closing without losing the last messages, and the lines the log gets every 10 seconds about each connection and about lag. |
| `avpx/engine/network/relay_shared.h`, `net_relay.h` | The relay as the game sees it: why there is one, the messages the game sends it and hears from it, and what a host and a joiner do with them. Start here for online play. |
| `avpx/engine/network/relay_list.cpp`, `relay_list.h`, `relay_list_text.cpp` | The server's list of games, read over HTTPS on a thread of its own: a host puts its game on it and a player picks one from it. `relay_list_text.cpp` writes what is sent and reads the answers. |
| `avpx/engine/network/servers_cfg.cpp`, `servers_cfg_file.cpp`, `servers_trust.cpp`, `servers_yes_store.cpp` | `servers.cfg`, the plain text list of servers the game may play through, and the player's "yes" to a line, which the game needs before it uses that line and keeps between runs. |
| `avpx/engine/network/net_handshake_a.cpp`, `net_handshake_b.h`, `net_noise.h`, `net_relay_v2.h`, `net_peer_v2.h` | The handshakes: the opening messages in which two sides prove who they are and agree on secret keys. A is between the game and a relay, B between a joiner and its host. |
| `avpx/engine/network/net_sealed_control.h`, `net_sealed_game.h`, `net_v2_direction.h`, `net_v2_replay.h`, `net_v2_fragments.h` | After a handshake: sealing (encrypting, with proof that nothing was changed) every message to the relay and every game packet, the keys of each direction, refusing a message that comes twice, and cutting long handshake messages into small packets. |
| `avpx/engine/network/net_crypto.h`, `net_pq.h`, `net_pq_native.cpp`, `pq_key_exchange.cpp`, `pq_signature_check.cpp` | What the code above asks of cryptography, as two interfaces: the classical half (`net_crypto.h`) and the post-quantum half (`net_pq.h`), the kind meant to hold even against a future quantum computer. |

A good file to start with is `avpx/engine/network/networking.h`, then `avpx/engine/network/relay_shared.h`.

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
- `net_pq_none.cpp` is a body of `net_pq.h` that refuses everything. Only tests build it; the game uses `net_pq_native.cpp`.
- `net_relay.h` and `net_relay_v2.h` hold their code in the header and never send or read anything
  themselves: they are told the time and what arrived, and say what to send. That lets a test drive them without a network.
- `relay_auto.cpp` lets a copy of the game host or join through the relay by itself (`-dev -relayhost`, `-dev -relayjoin`),
  for tests with nobody at the keyboard.
