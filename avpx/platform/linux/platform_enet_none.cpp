// platform_enet_none.cpp: the network library's names, for a game with no network. Written 2026-12-15 for the AvP port (proof of concept: the
// headless game on Linux).
//
// networking.cpp, net_host.cpp and net_close.cpp call ENet (the library the game's network play is made with) for everything that goes between
// machines. The headless game on Linux plays no network game yet, and ENet is not built here yet (cmake/avp_sources.cmake says when its source is),
// so this file gives the names the game asks of it, and each answers what is true with no network: it can't start, it makes no host, no socket and no
// packet, it sends and receives nothing. The game's own check does the rest: networking.cpp asks enet_initialize first, and a refusal is "Failed to
// initialise ENet networking" and no online play, so the other calls here are not reached; they are written to refuse as well, in case one is.
//
// Not a pretend server and not a quiet success: every call that would have done something returns the library's own failure (NULL, -1, or
// ENET_SOCKET_NULL), so a caller that doesn't look can't think it worked. The two that say what is the case, the time and the checksum, say it as
// the library does.
//
// Built from ENet's own header, so a name or a type that doesn't match the library's is a compile error. When ENet is built here, this file goes:
// the linker will then say the names are defined twice.

#include <enet/enet.h>

#include <time.h>

// ---- Starting and stopping: the library can't start
int enet_initialize(void)
{
	return -1;
}

// Nothing to stop: ENet could not start
void enet_deinitialize(void)
{
}

// ---- The time, as the library gives it: milliseconds, from a steady clock (the game takes differences of it)
enet_uint32 enet_time_get(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return static_cast<enet_uint32>(static_cast<unsigned long long>(now.tv_sec) * 1000ull + static_cast<unsigned long long>(now.tv_nsec) / 1000000ull);
}

// ---- The checksum of a host's packets (net_host.cpp hands it to the host it makes, which there is none of here): CRC-32 as the library
// makes it, over the buffers one after another, in network byte order. Written out so that a call, if there is one, is not told something
// untrue.
enet_uint32 enet_crc32(const ENetBuffer *buffers, size_t bufferCount)
{
	static enet_uint32 table[256];
	static bool made = false;

	if (!made)
	{
		for (enet_uint32 byte = 0; byte < 256; byte++)
		{
			enet_uint32 crc = byte;

			for (int bit = 0; bit < 8; bit++)
			{
				crc = (crc & 1u) ? (crc >> 1) ^ 0xEDB88320u : (crc >> 1);
			}

			table[byte] = crc;
		}

		made = true;
	}

	enet_uint32 crc = 0xFFFFFFFFu;

	while (bufferCount-- > 0)
	{
		const enet_uint8 *data = static_cast<const enet_uint8 *>(buffers->data);
		const enet_uint8 *const end = data + buffers->dataLength;

		while (data < end)
		{
			crc = (crc >> 8) ^ table[(crc & 0xFF) ^ *data++];
		}

		++buffers;
	}

	return ENET_HOST_TO_NET_32(~crc);
}

// ---- Addresses
int enet_address_set_host_ip(ENetAddress *, const char *)
{
	return -1;
}

// ---- Hosts: none can be made
ENetHost *enet_host_create(const ENetAddress *, size_t, size_t, enet_uint32, enet_uint32)
{
	return NULL;
}

// Nothing to destroy: no host is ever made
void enet_host_destroy(ENetHost *)
{
}

// No connection: NULL
ENetPeer *enet_host_connect(ENetHost *, const ENetAddress *, size_t, enet_uint32)
{
	return NULL;
}

// Nothing is serviced: -1
int enet_host_service(ENetHost *, ENetEvent *, enet_uint32)
{
	return -1;
}

// No events are checked: -1
int enet_host_check_events(ENetHost *, ENetEvent *)
{
	return -1;
}

// Nothing to broadcast: no host is ever made
void enet_host_broadcast(ENetHost *, enet_uint8, ENetPacket *)
{
}

// ---- Packets: none can be made, and a NULL one is nothing to free
ENetPacket *enet_packet_create(const void *, size_t, enet_uint32)
{
	return NULL;
}

// Nothing to destroy: no packet is ever made
void enet_packet_destroy(ENetPacket *)
{
}

// ---- Peers: there are none, so there is nothing to disconnect, reset or time out, and nothing can be sent to one
void enet_peer_disconnect(ENetPeer *, enet_uint32)
{
}

// Nothing to disconnect: no peer is ever made
void enet_peer_disconnect_later(ENetPeer *, enet_uint32)
{
}

// Nothing to disconnect: no peer is ever made
void enet_peer_disconnect_now(ENetPeer *, enet_uint32)
{
}

// Nothing to reset: no peer is ever made
void enet_peer_reset(ENetPeer *)
{
}

// Nothing to set: no peer is ever made
void enet_peer_timeout(ENetPeer *, enet_uint32, enet_uint32, enet_uint32)
{
}

// Nothing is sent: -1
int enet_peer_send(ENetPeer *, enet_uint8, ENetPacket *)
{
	return -1;
}

// ---- Sockets: none can be made
ENetSocket enet_socket_create(ENetSocketType)
{
	return ENET_SOCKET_NULL;
}

// Nothing to destroy: no socket is ever made
void enet_socket_destroy(ENetSocket)
{
}

// No connection: -1
int enet_socket_connect(ENetSocket, const ENetAddress *)
{
	return -1;
}

// No address to give: -1
int enet_socket_get_address(ENetSocket, ENetAddress *)
{
	return -1;
}

// Nothing is received: -1
int enet_socket_receive(ENetSocket, ENetAddress *, ENetBuffer *, size_t)
{
	return -1;
}

// Nothing is sent: -1
int enet_socket_send(ENetSocket, const ENetAddress *, const ENetBuffer *, size_t)
{
	return -1;
}

// Nothing to wait for: -1
int enet_socket_wait(ENetSocket, enet_uint32 *, enet_uint32)
{
	return -1;
}
