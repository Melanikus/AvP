// The test of this PC's install id's REAL read (net_install_id.cpp): it must give a good id, and the same 16 bytes as the 64-bit registry
// view read another way; a 32-bit program that forgot KEY_WOW64_64KEY would be sent to WOW6432Node. The id itself is never printed: only
// its length and whether it matched. Written 2026-12-03 for the AvP port, from the install-id test's own read, split off: this test reads the
// registry, so it runs only on the CI machines (a test program that reads it was refused at start on one developer's PC); the parse is
// net_install_id_test's, which runs anywhere.
// Run with NET_INSTALL_ID_EXPECTED set to what "reg query HKLM\SOFTWARE\Microsoft\Cryptography /v MachineGuid /reg:64" gives, it checks
// the read against that too.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "net_install_id.h"

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static bool AllZero(const uint8_t *bytes)
{
	for (size_t i = 0; i < kNetInstallIdBytes; i++)
	{
		if (bytes[i] != 0)
		{
			return false;
		}
	}

	return true;
}


int main()
{
	printf("This PC's install id, read\n");

	// ---- The read, on this PC: a good id, and the 64-bit view's, read another way
	uint8_t read[kNetInstallIdBytes];
	NetInstallIdRefusal const readWhy = NetInstallId_Read(read);
	Check(readWhy == kNetInstallIdGood && !AllZero(read), "this PC's install id is read, good, and not all zeros");

	wchar_t other[64] = {};
	DWORD otherSize = sizeof(other);
	LONG const otherGot = RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid",
		RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, other, &otherSize);
	char otherText[64] = {};
	size_t otherLength = 0;

	for (; otherGot == ERROR_SUCCESS && otherLength < 63 && other[otherLength] != 0; otherLength++)
	{
		otherText[otherLength] = static_cast<char>(other[otherLength] <= 0x7E ? other[otherLength] : '?');
	}

	uint8_t otherBytes[kNetInstallIdBytes];
	Check(otherGot == ERROR_SUCCESS && NetInstallId_FromGuidText(otherText, otherLength, otherBytes) == kNetInstallIdGood &&
		memcmp(read, otherBytes, sizeof(read)) == 0, "and it's the 64-bit registry view's, read another way (RRF_SUBKEY_WOW6464KEY)");

	// What a 32-bit program finds without KEY_WOW64_64KEY, said and not checked: it depends on the program and the PC
	wchar_t redirected[64] = {};
	DWORD redirectedSize = sizeof(redirected);
	LONG const redirectedGot = RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid",
		RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, NULL, redirected, &redirectedSize);
	printf("  (the 32-bit view %s a MachineGuid here: the read never looks there)\n", redirectedGot == ERROR_SUCCESS ? "has" : "has no");

	const char *const expected = getenv("NET_INSTALL_ID_EXPECTED");

	if (expected && expected[0])
	{
		uint8_t expectedBytes[kNetInstallIdBytes];
		bool const matched = NetInstallId_FromGuidText(expected, strlen(expected), expectedBytes) == kNetInstallIdGood &&
			memcmp(read, expectedBytes, sizeof(read)) == 0;
		printf("  (the value given was %u characters)\n", static_cast<unsigned>(strlen(expected)));
		Check(matched, "and it's the value reg query gives from the 64-bit view (/reg:64)");
	}

	printf(checksFailed ? "Install id read: %d FAILED\n" : "Install id read: all passed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
