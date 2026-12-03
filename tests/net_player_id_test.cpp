// The test of the player's ID for one server (net_player_id.h): the same inputs give the same 48 bytes, known answers worked out by another
// HMAC-SHA-384 (Node's crypto) agree, one install id gives a different ID for each server, and anything it can't work from is refused with
// nothing left in the ID. Written 2026-12-03 for the AvP port (the player ID with no file).
//
// This test runs on the CI machines (a test program carrying the install id's strings was refused at start on one developer's PC).

#include <stdio.h>
#include <string.h>
#include <fstream>
#include <sstream>
#include <string>

#include "net_player_id.h"

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static bool AllZero(const uint8_t *bytes, size_t size)
{
	for (size_t i = 0; i < size; i++)
	{
		if (bytes[i] != 0)
		{
			return false;
		}
	}

	return true;
}

static bool IsHex(const uint8_t *bytes, const char *hex)
{
	for (size_t i = 0; i < kNetPlayerIdBytes; i++)
	{
		unsigned value = 0;

		if (sscanf(hex + 2 * i, "%2x", &value) != 1 || bytes[i] != value)
		{
			return false;
		}
	}

	return strlen(hex) == 2 * kNetPlayerIdBytes;
}

static std::string ReadSource(const char *name)
{
	for (const char *up : { "", "../", "../../", "../../../" })
	{
		std::ifstream file(std::string(up) + name, std::ios::binary);

		if (file)
		{
			std::stringstream all;
			all << file.rdbuf();
			return all.str();
		}
	}

	return std::string();
}

int main()
{
	printf("The player's ID for one server\n");

	// The install id of net_install_id_test's own good MachineGuid, 3f2504e0-4f89-11d3-9a0c-0305e82c3301, and two fingerprints
	uint8_t const installId[kNetInstallIdBytes] = { 0x3f, 0x25, 0x04, 0xe0, 0x4f, 0x89, 0x11, 0xd3, 0x9a, 0x0c, 0x03, 0x05, 0xe8, 0x2c, 0x33, 0x01 };
	uint8_t const otherInstall[kNetInstallIdBytes] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
	uint8_t const zeroInstall[kNetInstallIdBytes] = {};
	uint8_t serverA[kNetServerFingerprintBytes];
	uint8_t serverB[kNetServerFingerprintBytes];

	for (size_t i = 0; i < kNetServerFingerprintBytes; i++)
	{
		serverA[i] = static_cast<uint8_t>(i);
		serverB[i] = static_cast<uint8_t>(i + 32);
	}

	// Known answers: HMAC-SHA-384(install id, "AVPx player id 1" || 0x00 || fingerprint), worked out with Node's crypto.createHmac
	uint8_t id[kNetPlayerIdBytes];
	Check(NetPlayerId_For(installId, serverA, id) &&
		IsHex(id, "c73d387c20d334aacc547a0a13e5a3899add2894e71398b0db9d7c4f095d0977215c2ed5d9e3d392d4d10cddbbc14a0e"),
		"the ID for server A is the known answer");
	uint8_t idB[kNetPlayerIdBytes];
	Check(NetPlayerId_For(installId, serverB, idB) &&
		IsHex(idB, "6c23eed3df69103b8f98a6573892dbc8a783beb22576b29ec8be4cfe694899c56b3fd99bd3784d34f64db2e080e73c5f") &&
		memcmp(id, idB, sizeof(id)) != 0, "the same PC's ID for server B is another known answer: one ID for each server");
	uint8_t idOther[kNetPlayerIdBytes];
	Check(NetPlayerId_For(otherInstall, serverA, idOther) &&
		IsHex(idOther, "af132f763a655f6e3b6859c3db37a0a5a011912dc543106f6b5260d35fea9ca9589e1e0714ad34917e2061484e6bbd3d") &&
		memcmp(id, idOther, sizeof(id)) != 0, "another PC's ID for server A is its own known answer");
	uint8_t again[kNetPlayerIdBytes];
	Check(NetPlayerId_For(installId, serverA, again) && memcmp(id, again, sizeof(id)) == 0, "the same PC and server give the same ID every time");

	// Refused, with nothing left in the ID
	uint8_t refused[kNetPlayerIdBytes];
	memset(refused, 0xA5, sizeof(refused));
	Check(!NetPlayerId_For(zeroInstall, serverA, refused) && AllZero(refused, sizeof(refused)), "an install id of all zeros is refused, the ID all zero");
	memset(refused, 0xA5, sizeof(refused));
	Check(!NetPlayerId_For(NULL, serverA, refused) && AllZero(refused, sizeof(refused)), "no install id: refused, the ID all zero");
	memset(refused, 0xA5, sizeof(refused));
	Check(!NetPlayerId_For(installId, NULL, refused) && AllZero(refused, sizeof(refused)), "no fingerprint: refused, the ID all zero");
	Check(!NetPlayerId_For(installId, serverA, NULL), "nowhere to put it: refused");

	// Nothing of it is printed, logged or shown, by the header itself
	std::string const source = ReadSource("3dc/net_player_id.h");
	Check(source.size() > 1000, "net_player_id.h was found and read");
	Check(source.find("printf") == std::string::npos && source.find("LogString") == std::string::npos &&
		source.find("OutputDebugString") == std::string::npos && source.find("Con_Print") == std::string::npos,
		"and nothing of the ID is printed, logged or shown there");

	printf(checksFailed ? "Player ID: %d FAILED\n" : "Player ID: all passed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
