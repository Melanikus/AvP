// net_install_id.cpp: reads this PC's install id from the operating system (net_install_id.h says what it is, and what's taken). One small
// read for each system; what's read is handed to the header's parse, which refuses anything but the system's own form. Nothing here
// writes, logs or shows the id. Added 2026-12-03 (the player id with no file).

#include "net_install_id.h"

#if defined(_WIN32)

#include <windows.h>

// Windows: MachineGuid, a text value under HKLM\SOFTWARE\Microsoft\Cryptography. Opened to read only. KEY_WOW64_64KEY because the game is a
// 32-bit program: without it, Windows sends a 32-bit program asking for this key to WOW6432Node, which usually has no MachineGuid at all.
NetInstallIdRefusal NetInstallId_Read(uint8_t out[kNetInstallIdBytes])
{
	memset(out, 0, kNetInstallIdBytes);
	HKEY key = NULL;

	if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS)
	{
		return kNetInstallIdMissing;
	}

	// Room for a little more than the form, so a longer value is seen as longer, and for a 0 after whatever comes
	wchar_t text[kNetInstallIdGuidLetters + 8] = {};
	DWORD type = 0;
	DWORD size = static_cast<DWORD>(sizeof(text) - sizeof(wchar_t));
	LONG const got = RegQueryValueExW(key, L"MachineGuid", NULL, &type, reinterpret_cast<BYTE *>(text), &size);
	RegCloseKey(key);

	if (got == ERROR_FILE_NOT_FOUND)
	{
		return kNetInstallIdMissing;
	}

	if (got == ERROR_MORE_DATA)
	{
		return kNetInstallIdWrongLength;
	}

	if (got != ERROR_SUCCESS || type != REG_SZ || size % sizeof(wchar_t) != 0)
	{
		return kNetInstallIdCantRead;
	}

	// A text value usually counts the 0 that ends it; any other 0 inside is refused by the parse
	size_t length = size / sizeof(wchar_t);

	if (length > 0 && text[length - 1] == 0)
	{
		length--;
	}

	// The form is ASCII: anything past it is refused here, so nothing is lost in making it 8-bit
	char narrow[kNetInstallIdGuidLetters + 8] = {};

	for (size_t i = 0; i < length; i++)
	{
		if (text[i] > 0x7E)
		{
			return kNetInstallIdNotHex;
		}

		narrow[i] = static_cast<char>(text[i]);
	}

	return NetInstallId_FromGuidText(narrow, length, out);
}

#elif defined(__linux__)

#include <stdio.h>

// Linux: /etc/machine-id, a small text file. Read to a little past its form's length, so a longer file is seen as longer.
NetInstallIdRefusal NetInstallId_Read(uint8_t out[kNetInstallIdBytes])
{
	memset(out, 0, kNetInstallIdBytes);
	FILE *file = fopen("/etc/machine-id", "rb");

	if (!file)
	{
		return kNetInstallIdMissing;
	}

	char text[kNetInstallIdMachineIdLetters + 8] = {};
	size_t const got = fread(text, 1, sizeof(text), file);
	bool const failed = ferror(file) != 0;
	fclose(file);

	if (failed)
	{
		return kNetInstallIdCantRead;
	}

	return NetInstallId_FromMachineIdText(text, got, out);
}

#endif
