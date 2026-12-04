// net_player_id.h: the player's ID for one server, worked out from this PC's install id and that server's servers.cfg line, with no file.
// Written 2026-12-03 for the AvP port (the player ID with no file).
//
// WHAT IT IS. ID = HMAC-SHA-384(key = the install id's 16 bytes, message = "AVPx player id 1", a 0 byte, then the line's fingerprint), all
// 48 bytes. The install id is the operating system's own (net_install_id.h). The fingerprint is the one thing the game holds in its own
// file for that server (servers.cfg's line, or the servers the game ships with): it covers both of the server's keys, and it's never taken
// from anything a server sends. So the ID is the same every time on this PC for that server, and a different one for every other server,
// which can't tell two of them came from one PC.
//
// WHAT IT ISN'T. Not a secret: any program on this PC can read the install id and work out the ID for every server. It's a name a game
// claims to its relay, sealed, after the relay has proven its keys. Nothing here writes, logs or shows it: whoever holds one wipes it
// (NetCrypto_Wipe) as soon as it's done with it.

#ifndef NET_PLAYER_ID_H
#define NET_PLAYER_ID_H

#include <stddef.h>
#include <stdint.h>

#include "net_crypto.h"
#include "net_install_id.h"
#include "net_server_fingerprint.h"

size_t const kNetPlayerIdBytes = kNetCryptoHashBytes;   // 48: SHA-384's size, as the ids the ban list and the alias already take

// The player's ID for the server whose servers.cfg line has this fingerprint. False, with id all zero, when there's nowhere to put it,
// nothing to work it out from, an install id of all zeros (never one a system made), or the HMAC failed.
inline bool NetPlayerId_For(const uint8_t installId[kNetInstallIdBytes], const uint8_t fingerprint[kNetServerFingerprintBytes],
	uint8_t id[kNetPlayerIdBytes])
{
	if (!id)
	{
		return false;
	}

	NetCrypto_Wipe(id, kNetPlayerIdBytes);

	if (!installId || !fingerprint)
	{
		return false;
	}

	uint8_t any = 0;

	for (size_t i = 0; i < kNetInstallIdBytes; i++)
	{
		any |= installId[i];
	}

	if (any == 0)
	{
		return false;
	}

	// The message: the label, a 0 byte so no label can run into the fingerprint, then the fingerprint's 32 bytes
	static const char kLabel[] = "AVPx player id 1";
	uint8_t const zero = 0;
	NetCryptoPiece const pieces[] =
	{
		{ reinterpret_cast<const uint8_t *>(kLabel), sizeof(kLabel) - 1 },
		{ &zero, 1 },
		{ fingerprint, kNetServerFingerprintBytes }
	};

	if (!NetCrypto_HmacSha384(installId, kNetInstallIdBytes, pieces, sizeof(pieces) / sizeof(pieces[0]), id))
	{
		NetCrypto_Wipe(id, kNetPlayerIdBytes);
		return false;
	}

	return true;
}

#endif
