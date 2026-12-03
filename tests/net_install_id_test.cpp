// The test of this PC's install id (net_install_id.h): what the operating system gives is hostile input, taken only in the system's own
// form, refused in words otherwise, and never shown. Added 2026-12-03 (the player id with no file).
//
// The parse is tried on both forms with every way a value can be wrong: none, empty, a character short or over, braces, a 0 byte inside,
// a dash out of place, a letter that isn't hex, all zeros, either case. Then the real read on this PC: it must give a good id, and the same
// 16 bytes as the 64-bit registry view read another way. A 32-bit program that forgot KEY_WOW64_64KEY would be sent to WOW6432Node. The
// id itself is never printed: only its length and whether it matched.
// Run with NET_INSTALL_ID_EXPECTED set to what "reg query HKLM\SOFTWARE\Microsoft\Cryptography /v MachineGuid /reg:64" gives, it checks
// the read against that too.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>
#include <sstream>
#include <string>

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

static const char *const kGood = "3f2504e0-4f89-11d3-9a0c-0305e82c3301";
static const uint8_t kGoodBytes[kNetInstallIdBytes] = { 0x3f, 0x25, 0x04, 0xe0, 0x4f, 0x89, 0x11, 0xd3, 0x9a, 0x0c, 0x03, 0x05, 0xe8, 0x2c, 0x33, 0x01 };

struct Row
{
	std::string text;
	NetInstallIdRefusal why;
	const char *what;
};

// Each row on one form's parse: the refusal it names, and nothing kept of a refused one (the 16 bytes all zero)
static void TryRows(const char *form, NetInstallIdRefusal (*parse)(const char *, size_t, uint8_t *), const Row *rows, size_t count)
{
	bool all = true;

	for (size_t i = 0; i < count; i++)
	{
		uint8_t out[kNetInstallIdBytes];
		memset(out, 0xA5, sizeof(out));
		NetInstallIdRefusal const why = parse(rows[i].text.data(), rows[i].text.size(), out);
		bool const right = why == rows[i].why && (why == kNetInstallIdGood ? memcmp(out, kGoodBytes, sizeof(out)) == 0 : AllZero(out));
		char what[200];
		snprintf(what, sizeof(what), "%s: %s", form, rows[i].what);
		Check(right, what);
		all = all && right;
	}

	(void)all;
}

static NetInstallIdRefusal FromGuid(const char *text, size_t length, uint8_t *out)
{
	return NetInstallId_FromGuidText(text, length, out);
}

static NetInstallIdRefusal FromMachineId(const char *text, size_t length, uint8_t *out)
{
	return NetInstallId_FromMachineIdText(text, length, out);
}

static std::string ReadSource(const char *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

int main()
{
	printf("This PC's install id\n");

	// ---- Windows' MachineGuid
	std::string const good(kGood);
	std::string withZero = good;
	withZero[10] = '\0';
	std::string dashMoved = good;
	dashMoved[8] = '4';
	dashMoved[9] = '-';
	std::string notHex = good;
	notHex[3] = 'g';
	std::string upper = good;

	for (char &c : upper)
	{
		c = static_cast<char>(c >= 'a' && c <= 'f' ? c - 'a' + 'A' : c);
	}

	std::string mixed = good;
	mixed[0] = 'F';
	mixed[35] = '1';

	Row const guids[] =
	{
		{ good, kNetInstallIdGood, "the system's own form is read, the digits in the order written, two to a byte" },
		{ upper, kNetInstallIdGood, "in capitals, the same 16 bytes" },
		{ mixed, kNetInstallIdGood, "in mixed case, the same 16 bytes" },
		{ "", kNetInstallIdMissing, "empty: none to read" },
		{ good.substr(0, 35), kNetInstallIdWrongLength, "35 characters: a character short" },
		{ good + "0", kNetInstallIdWrongLength, "37 characters: one over" },
		{ "{" + good + "}", kNetInstallIdWrongLength, "in braces, as some tools write a GUID: longer than the form" },
		{ "{" + good.substr(1, 34) + "}", kNetInstallIdNotHex, "braces in the form's own length: not hex" },
		{ withZero, kNetInstallIdNotHex, "a 0 byte inside: refused, never taken as the end" },
		{ dashMoved, kNetInstallIdNotHex, "a dash out of its place" },
		{ notHex, kNetInstallIdNotHex, "a letter that isn't a hex digit" },
		{ " " + good.substr(1), kNetInstallIdNotHex, "a space where a digit goes" },
		{ good + "\n", kNetInstallIdWrongLength, "a line feed after it: longer than the form" },
		{ "3f2504e04f8911d39a0c0305e82c3301", kNetInstallIdWrongLength, "Linux's form, with no dashes: not this one" },
		{ "00000000-0000-0000-0000-000000000000", kNetInstallIdAllZero, "all zeros: never one a system made" },
	};
	TryRows("MachineGuid", FromGuid, guids, sizeof(guids) / sizeof(guids[0]));

	uint8_t out[kNetInstallIdBytes];
	memset(out, 0xA5, sizeof(out));
	Check(NetInstallId_FromGuidText(NULL, 36, out) == kNetInstallIdMissing && AllZero(out), "MachineGuid: nothing at all: none to read");

	// ---- Linux's /etc/machine-id: the same id, its own form
	std::string const machineId = "3f2504e04f8911d39a0c0305e82c3301";
	std::string machineIdZero = machineId;
	machineIdZero[5] = '\0';
	std::string machineIdUpper = machineId;

	for (char &c : machineIdUpper)
	{
		c = static_cast<char>(c >= 'a' && c <= 'f' ? c - 'a' + 'A' : c);
	}

	Row const machineIds[] =
	{
		{ machineId, kNetInstallIdGood, "the system's own form: the same 16 bytes as the MachineGuid of the same digits" },
		{ machineId + "\n", kNetInstallIdGood, "with its one line feed, as the file ends" },
		{ machineIdUpper, kNetInstallIdGood, "in capitals, the same 16 bytes" },
		{ "", kNetInstallIdMissing, "an empty file: none to read" },
		{ machineId.substr(0, 31), kNetInstallIdWrongLength, "31 digits: one short" },
		{ machineId + "0", kNetInstallIdWrongLength, "33 digits: one over" },
		{ machineId + "\n\n", kNetInstallIdWrongLength, "two line feeds: longer than the form" },
		{ machineId + "\r\n", kNetInstallIdWrongLength, "a Windows line end: longer than the form" },
		{ good, kNetInstallIdWrongLength, "Windows' form, with dashes: not this one" },
		{ machineIdZero, kNetInstallIdNotHex, "a 0 byte inside: refused, never taken as the end" },
		{ machineId.substr(0, 31) + "z", kNetInstallIdNotHex, "a letter that isn't a hex digit" },
		{ std::string(32, '0') + "\n", kNetInstallIdAllZero, "all zeros: never one a system made" },
	};
	TryRows("machine-id", FromMachineId, machineIds, sizeof(machineIds) / sizeof(machineIds[0]));

	// ---- The words: one for each refusal, each its own, none a printf form
	bool wordsGood = true;

	for (int a = kNetInstallIdGood; a <= kNetInstallIdCantRead; a++)
	{
		const char *const words = NetInstallId_Words(static_cast<NetInstallIdRefusal>(a));
		wordsGood = wordsGood && words && words[0] && strchr(words, '%') == NULL;

		for (int b = kNetInstallIdGood; b < a; b++)
		{
			wordsGood = wordsGood && strcmp(words, NetInstallId_Words(static_cast<NetInstallIdRefusal>(b))) != 0;
		}
	}

	Check(wordsGood, "each refusal has words of its own, for the line that says why online play is off");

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

	// ---- The read, by reading it: only to read, from the 64-bit view, and never shown
	std::string const source = ReadSource("3dc/net_install_id.cpp");
	Check(source.size() > 1000, "net_install_id.cpp was found and read");
	Check(source.find("RegOpenKeyExW(HKEY_LOCAL_MACHINE, L\"SOFTWARE\\\\Microsoft\\\\Cryptography\", 0, KEY_READ | KEY_WOW64_64KEY, &key)") != std::string::npos &&
		source.find("KEY_WRITE") == std::string::npos && source.find("KEY_ALL_ACCESS") == std::string::npos &&
		source.find("KEY_SET_VALUE") == std::string::npos && source.find("RegSetValue") == std::string::npos,
		"the key is opened to read only, from the 64-bit view");
	Check(source.find("printf") == std::string::npos && source.find("LogString") == std::string::npos &&
		source.find("OutputDebugString") == std::string::npos && source.find("Con_Print") == std::string::npos,
		"and nothing of it is printed, logged or shown");
	Check(source.find("#elif defined(__linux__)") != std::string::npos && source.find("fopen(\"/etc/machine-id\", \"rb\")") != std::string::npos &&
		source.find("NetInstallId_FromMachineIdText(text, got, out)") != std::string::npos,
		"Linux's read is there to the same shape, compiled only for Linux, through the same parse");

	printf(checksFailed ? "Install id: %d FAILED\n" : "Install id: all passed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
