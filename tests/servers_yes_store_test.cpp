// The test of the player's yeses kept between runs (avpx/engine/network/servers_yes_store.cpp), of the game identities made fresh for each game, and
// that no identity is kept. Written 2026-11-09 for the AvP port, as the test of the kept identity (#21). Modified 2026-12-03 for the AvP
// port, version 118: no identity is kept any more, so its tests went with it (REMOVED-CODE.md), and this tries the yeses' file. It
// was net_identity_store_test until the store took the yeses' name.
//
// WHAT IT TESTS
//
// Whose the yeses' file is (TestWhoseFile): a kept one is this Windows user's, for them alone, and one owned by anyone else is refused.
// The store's source, for what can't be run here (TestTheSource): a new file is flushed to the disk before it's put in place, it's kept in
// LocalAppData, not Documents, its owner is checked on the handle it's read through, and a link is refused as a link. The two functions
// the file's name is chosen by are in the game (TestTheFileNames). The yeses' file itself (TestTheKeptYeses): kept and read back, none
// there, a text the game didn't write, a file one byte too big, a folder at its place, a link, its names, and a Hudson run, which keeps
// none. The game identities made fresh for each game (TestTheGameIdentities), and that no identity is kept at all (TestNoIdentityIsKept).
//
// HOW IT RUNS
//
// It uses the game's real cryptography for the game identities, built with the libraries net_v2b_test uses (tests/servers_yes_store_test.args).
// Its files have fixed names in the folder it runs in, and are deleted at the end. It never touches the game's own files in LocalAppData:
// it uses only ServersYesStore_LoadFrom and _KeepTo, with its own names. Giving a file to the Administrators group, and making
// a link, need an administrator, which GitHub's runner is. The program gives back a non-zero result if anything failed.

#include <windows.h>
#include <aclapi.h>

#include <fstream>
#include <sstream>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "net_identity.h"        // the game identities, made fresh (TestTheGameIdentities)
#include "servers_yes_store.h"
#include "source_slice.h"

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

static void FailedSlice(std::string const &why)
{
	Check(false, why);
}

// The store asks whether this is the game's second copy, and whether it's a Hudson run, for the name of the game's own file, which this
// test never uses. The game's own are in utilities.cpp, which the test reads to check they're there (TestTheFileNames).
bool SaveFolder_IsTheSecondCopy()
{
	return false;
}

// Modified 2026-11-10 for the AvP port (#175's last part): a Hudson run's stand-in a test can turn on, to see the kept
// yeses' own two functions read and write nothing then. Off, they'd use the game's own file, which this test never does.
static bool hudsonRunStandIn = false;

bool SaveFolder_IsAHudsonRun()
{
	return hudsonRunStandIn;
}

static const wchar_t *const kTrustKept = L"servers_yes_store_test_trusted.cfg";
static const wchar_t *const kTrustLink = L"servers_yes_store_test_trusted_link.cfg";
static const wchar_t *const kTrustFolder = L"servers_yes_store_test_trusted_folder.cfg";

// CreateSymbolicLinkW's flag for making a link without being an administrator, in developer mode. Named by Windows' own headers only for
// Windows 10, newer than this test's settings ask for, so it's written out: its value is 2 there.
static DWORD const kLinkUnprivileged = 0x2;

static void WriteAll(const wchar_t *path, std::vector<uint8_t> const &bytes)
{
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	file.write(reinterpret_cast<const char *>(bytes.data()), (std::streamsize)bytes.size());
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
	std::string text = all.str();
	std::string plain;

	for (char c : text)
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

// The source with every // comment taken out, to the end of its line, so a check of what the code does isn't fooled by a comment
// that names the very thing the code mustn't do. The store has no // inside a string, so nothing of its code goes with them.
static std::string CodeOnly(const std::string &text)
{
	std::string code;
	size_t at = 0;

	while (at < text.size())
	{
		size_t const comment = text.find("//", at);

		if (comment == std::string::npos)
		{
			code += text.substr(at);
			break;
		}

		code += text.substr(at, comment - at);
		size_t const lineEnd = text.find('\n', comment);

		if (lineEnd == std::string::npos)
		{
			break;
		}

		at = lineEnd;
	}

	return code;
}

// How many times what is in text
static size_t CountIn(const std::string &text, const char *what)
{
	size_t count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

static void TestTheSource()
{
	puts("What the store must never do, by reading it");

	std::string const store = ReadSource("avpx/engine/network/servers_yes_store.cpp");
	Check(store.size() > 3000, "the store's source was found and read");
	Check(store.find("MoveFileExW(fresh.c_str(), path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)") != std::string::npos,
		"a new file is put in place in one step, never written over the old one");

	// A power cut can't be tested, so the source is read for it: the new file's data is flushed to the disk itself, in the writer the
	// keeping calls, before the keeping puts it in place
	std::string const writer = SourceSlice(store, "bool WriteWholeFile(const wchar_t *path, const uint8_t *bytes, size_t size)", "\n\t}\n", kSliceEndAfterTheStart, FailedSlice);
	std::string const keeping = SourceSlice(store, "bool KeepWholeFile(const wchar_t *path, const uint8_t *bytes, size_t size)", "\n\t}\n", kSliceEndAfterTheStart, FailedSlice);
	size_t const written = keeping.find("WriteWholeFile(fresh.c_str(), bytes, size) &&");
	Check(writer.find("ok = ok && FlushFileBuffers(file) != FALSE;") != std::string::npos && writer.find("FlushFileBuffers") < writer.find("CloseHandle(file)") &&
		written != std::string::npos && written < keeping.find("MoveFileExW("),
		"the new file is made sure of on the disk itself, not only in Windows' cache, before it's put in place");
	Check(store.find("\treturn KeepWholeFile(path, reinterpret_cast<const uint8_t *>(text), size);") != std::string::npos,
		"and the kept yeses are kept that way");

	// A Hudson run reads and keeps no yes, before any file is even looked for. TestTheKeptYeses tries it, but with no file of the player's
	// on the machine a read that went ahead would say the same, so it's read in the code as well.
	Check(store.find("NetTrustStoreResult ServersYesStore_Load(ServersTrustYeses *out, const char **why)\n{\n\tif (SaveFolder_IsAHudsonRun())") != std::string::npos &&
		store.find("\treturn !SaveFolder_IsAHudsonRun() && ServersYesStore_KeepTo(") != std::string::npos,
		"SOURCE: a Hudson run reads no yes and keeps none, before any file is looked for");

	// Never in Documents, which can roam to the player's other PCs
	Check(store.find("SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &local)") != std::string::npos &&
		store.find("GetSaveFolderPath") == std::string::npos,
		"the file is kept in this PC's own LocalAppData, never the save folder");
	Check(CountIn(store, "KeptPath(ServersYesStore_FileName(SaveFolder_IsTheSecondCopy()), ") == 2 &&
		store.find("return folder + L\"\\\\\" + name;") != std::string::npos,
		"and its name says whether it's the second copy, for reading and for keeping (TestTheKeptYeses)");

	// The owner is checked through the same handle the file is read through
	std::string const reader = SourceSlice(store, "bool ReadWholeFile(const wchar_t *path,", "\n\t}\n", kSliceEndAfterTheStart, FailedSlice);
	Check(reader.find("if (!OwnedByThisUser(file))") != std::string::npos && reader.find("OwnedByThisUser") < reader.find("ReadFile(file,") &&
		store.find("GetSecurityInfo(file, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION,") != std::string::npos,
		"the file's owner is checked on the handle it's read through, before a byte of it is read");

	// A link is opened as itself, never followed, and refused as a link before its owner or a byte is looked at
	size_t const linkCheck = reader.find("if ((about.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)");
	Check(reader.find("FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);") != std::string::npos && linkCheck != std::string::npos &&
		linkCheck < reader.find("if (!OwnedByThisUser(file))") && linkCheck < reader.find("ReadFile(file,"),
		"a link is opened as itself and refused as a link, before anything else is looked at");
}

// This Windows user's SID, from the test's own token
static std::vector<BYTE> ThisUserSid(void)
{
	std::vector<BYTE> sid;
	HANDLE token = NULL;

	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
	{
		return sid;
	}

	std::vector<BYTE> answer(sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE + 16);
	DWORD got = 0;

	if (GetTokenInformation(token, TokenUser, answer.data(), static_cast<DWORD>(answer.size()), &got))
	{
		PSID const user = reinterpret_cast<TOKEN_USER *>(answer.data())->User.Sid;
		sid.assign(static_cast<BYTE *>(user), static_cast<BYTE *>(user) + GetLengthSid(user));
	}

	CloseHandle(token);
	return sid;
}

static void TestWhoseFile()
{
	puts("Whose the yeses' file is");

	ServersTrustYeses yeses;
	yeses.count = 0;
	uint8_t hash[kServersTrustHashBytes];
	memset(hash, 0x5e, sizeof(hash));
	ServersTrust_Add(&yeses, hash);
	DeleteFileW(kTrustKept);
	Check(ServersYesStore_KeepTo(kTrustKept, yeses), "a yes is kept");

	std::vector<BYTE> user = ThisUserSid();
	PSID owner = NULL;
	PACL list = NULL;
	PSECURITY_DESCRIPTOR descriptor = NULL;
	bool const asked = !user.empty() && GetNamedSecurityInfoW(kTrustKept, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
		&owner, NULL, &list, NULL, &descriptor) == ERROR_SUCCESS;
	Check(asked && owner && EqualSid(owner, user.data()), "a kept file is owned by this Windows user");

	SECURITY_DESCRIPTOR_CONTROL control = 0;
	DWORD revision = 0;
	bool onlyThisUser = false;

	if (asked && list && list->AceCount == 1 && GetSecurityDescriptorControl(descriptor, &control, &revision))
	{
		void *entry = NULL;

		if (GetAce(list, 0, &entry))
		{
			ACCESS_ALLOWED_ACE const *const allowed = static_cast<ACCESS_ALLOWED_ACE *>(entry);
			onlyThisUser = allowed->Header.AceType == ACCESS_ALLOWED_ACE_TYPE && EqualSid(const_cast<DWORD *>(&allowed->SidStart), user.data());
		}
	}

	Check(onlyThisUser && (control & SE_DACL_PROTECTED) != 0, "and only this user may read or change it, with nothing added from the folder it's in");
	LocalFree(descriptor);

	// Windows protects a new file's list of who may use it when the file is made with a list of its own, whether the game asks for that or
	// not, so the check above can't tell that it asked. It must still ask: a file made some other way later (written over in place, its list
	// set after) would take the folder's list. So it's read as written.
	std::string const writer = SourceSlice(ReadSource("avpx/engine/network/servers_yes_store.cpp"), "bool WriteWholeFile(const wchar_t *path,", "\n\t}\n",
		kSliceEndAfterTheStart, FailedSlice);
	Check(writer.find("!SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED))") != std::string::npos,
		"SOURCE: the file is made with its list marked protected, so nothing from the folder is ever added to it");

	// Given to the Administrators group, as a file someone else had put there would be: refused, though its text is the game's own
	SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
	PSID administrators = NULL;
	bool const madeSid = AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &administrators) != FALSE;
	bool const given = madeSid && SetNamedSecurityInfoW(const_cast<wchar_t *>(kTrustKept), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, administrators,
		NULL, NULL, NULL) == ERROR_SUCCESS;
	Check(given, "the test could give the file to the Administrators group (GitHub's runner is an administrator, so it can)");

	ServersTrustYeses read;
	read.count = 99;
	const char *why = NULL;
	Check(given && ServersYesStore_LoadFrom(kTrustKept, &read, &why) == kNetTrustStoreRefused && read.count == 0 && why &&
		strstr(why, "isn't owned by this Windows user") != NULL, "a file owned by anyone else is refused, with no yes taken from it");

	if (administrators)
	{
		FreeSid(administrators);
	}

	// Back to this user: read as before, and deleted at the end like the others
	if (!user.empty())
	{
		SetNamedSecurityInfoW(const_cast<wchar_t *>(kTrustKept), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, user.data(), NULL, NULL, NULL);
	}

	read.count = 99;
	Check(ServersYesStore_LoadFrom(kTrustKept, &read, NULL) == kNetTrustStoreRead && read.count == 1, "while this user's own is read as before");
	DeleteFileW(kTrustKept);
}

// The game's own answers to what the kept file is named by (added 2026-11-09 for the AvP port): the two functions the store asks are
// really in the game. The first had no definition there at all, only this test's stand-in, so the game couldn't link, and nothing else
// would have said so. (Modified 2026-12-03 for the AvP port, version 118: the kept identity's four names went with it; the yeses' two
// are TestTheKeptYeses'.)
static void TestTheFileNames()
{
	puts("What the kept file's name is chosen by");

	std::string const utilities = CodeOnly(ReadSource("avpx/engine/files/utilities.cpp"));
	Check(utilities.find("bool SaveFolder_IsTheSecondCopy()\n{\n\treturn saveFolderIsTheSecondCopy;\n}") != std::string::npos,
		"the game itself says whether it's the second copy (utilities.cpp), so the store links");
	Check(utilities.find("bool SaveFolder_IsAHudsonRun()\n{\n\treturn HudsonRunIsOn;\n}") != std::string::npos,
		"and whether this is a Hudson run");
}

// Added 2026-11-10 for the AvP port (#175's last part): the player's yeses to servers.cfg lines, kept in a file of their own
// (servers_yes_store.h). What's in the file, and each way its text is refused, is servers_trust_test's;
// this tries the file itself: kept and read back, none, a text the game didn't write, a file one byte too big, a folder at its place, a
// link, the names, and a Hudson run, which keeps none.
static void TestTheKeptYeses()
{
	puts("The player's yeses to servers.cfg lines, kept (#175)");
	DeleteFileW(kTrustKept);
	DeleteFileW(kTrustLink);

	ServersTrustYeses yeses;
	yeses.count = 0;
	uint8_t hash[kServersTrustHashBytes];
	memset(hash, 0x5e, sizeof(hash));
	ServersTrust_Add(&yeses, hash);
	memset(hash, 0x17, sizeof(hash));
	ServersTrust_Add(&yeses, hash);

	ServersTrustYeses read;
	read.count = 99;
	const char *why = "not asked";
	Check(ServersYesStore_LoadFrom(kTrustKept, &read, &why) == kNetTrustStoreNoFile && read.count == 0, "with none kept yet, there's no file and no yes");
	Check(ServersYesStore_KeepTo(kTrustKept, yeses), "two yeses are kept");
	Check(ServersYesStore_LoadFrom(kTrustKept, &read, &why) == kNetTrustStoreRead && read.count == 2 &&
		memcmp(read.hashes, yeses.hashes, 2 * kServersTrustHashBytes) == 0, "and they read back, the same and in the same order");
	Check(GetFileAttributesW((std::wstring(kTrustKept) + L".new").c_str()) == INVALID_FILE_ATTRIBUTES, "and nothing is left under the new file's name");

	memset(hash, 0x99, sizeof(hash));
	ServersTrust_Add(&yeses, hash);
	Check(ServersYesStore_KeepTo(kTrustKept, yeses) && ServersYesStore_LoadFrom(kTrustKept, &read, NULL) == kNetTrustStoreRead &&
		read.count == 3, "a third is kept by writing the file whole again, in place of the old one");

	std::string const notTheGames = "yes 5e5e\nadd 203.0.113.7\n";
	WriteAll(kTrustKept, std::vector<uint8_t>(notTheGames.begin(), notTheGames.end()));
	read.count = 99;
	why = NULL;
	Check(ServersYesStore_LoadFrom(kTrustKept, &read, &why) == kNetTrustStoreRefused && read.count == 0 && why &&
		strcmp(why, ServersTrust_Words(kServersTrustBadLine)) == 0, "a text the game didn't write is refused whole, with no yes taken from it, saying why");

	// A file one byte bigger than the most a good one can be, though all it holds before that byte is a good text: refused as too big,
	// never cut to fit and read. The same text with no byte more is read, so it's that one byte that's refused. (Added 2026-12-03 for the
	// AvP port, version 118: the kept identity's tests tried this on the reading the yeses share, and they went.)
	std::string good;

	while (good.size() < static_cast<size_t>(kServersTrustMostBytes))
	{
		good += "# " + std::string(61, 'n') + "\n";
	}

	WriteAll(kTrustKept, std::vector<uint8_t>(good.begin(), good.end()));
	read.count = 99;
	Check(good.size() == static_cast<size_t>(kServersTrustMostBytes) && ServersYesStore_LoadFrom(kTrustKept, &read, NULL) == kNetTrustStoreRead &&
		read.count == 0, "a file of notes as big as a good file can be is read");
	std::string const tooBig = good + "#";
	WriteAll(kTrustKept, std::vector<uint8_t>(tooBig.begin(), tooBig.end()));
	read.count = 99;
	why = NULL;
	Check(ServersYesStore_LoadFrom(kTrustKept, &read, &why) == kNetTrustStoreRefused && read.count == 0 && why &&
		strcmp(why, ServersTrust_Words(kServersTrustTooBig)) == 0, "and one byte bigger is refused as too big, never cut to fit and read");

	// A folder where the file should be: never taken for no file (which the next yes would replace), and keeping there says no, leaves
	// the folder, and leaves nothing beside it. (Added 2026-12-03 for the AvP port, version 118, as above.)
	RemoveDirectoryW(kTrustFolder);
	bool const folderMade = CreateDirectoryW(kTrustFolder, NULL) != FALSE;
	read.count = 99;
	Check(folderMade && ServersYesStore_LoadFrom(kTrustFolder, &read, NULL) == kNetTrustStoreCantRead && read.count == 0,
		"a folder where the file should be can't be read, and is never taken for no file");
	Check(folderMade && !ServersYesStore_KeepTo(kTrustFolder, yeses) &&
		(GetFileAttributesW(kTrustFolder) & FILE_ATTRIBUTE_DIRECTORY) != 0 && GetFileAttributesW(kTrustFolder) != INVALID_FILE_ATTRIBUTES &&
		GetFileAttributesW((std::wstring(kTrustFolder) + L".new").c_str()) == INVALID_FILE_ATTRIBUTES,
		"and keeping there says no, leaves the folder as it was, and leaves nothing beside it");
	RemoveDirectoryW(kTrustFolder);

	// A link at the file's place, pointing at a good file of this user's: refused as a link, never followed. GitHub's runner can make one.
	ServersYesStore_KeepTo(kTrustKept, yeses);
	bool const linked = CreateSymbolicLinkW(kTrustLink, kTrustKept, kLinkUnprivileged) != FALSE;
	Check(linked, "the test could make a link to the kept yeses (GitHub's runner is an administrator, so it can)");
	read.count = 99;
	why = NULL;
	Check(linked && ServersYesStore_LoadFrom(kTrustLink, &read, &why) == kNetTrustStoreRefused && read.count == 0 && why &&
		strstr(why, "servers-trusted.cfg is a link") != NULL, "a link at the file's place is refused as a link, in the yeses' own words");
	DeleteFileW(kTrustLink);

	Check(wcscmp(ServersYesStore_FileName(false), L"servers-trusted.cfg") == 0 &&
		wcscmp(ServersYesStore_FileName(true), L"servers-trusted-second-copy.cfg") == 0, "the player's own file, and the second copy's");

	// A Hudson run keeps none and reads none: the two answer before any file is looked for, so this never reaches the game's own
	hudsonRunStandIn = true;
	read.count = 99;
	Check(ServersYesStore_Load(&read, NULL) == kNetTrustStoreNoFile && read.count == 0, "a Hudson run reads no yes");
	Check(!ServersYesStore_Keep(yeses), "and keeps none");
	hudsonRunStandIn = false;

	DeleteFileW(kTrustKept);
}

// (The kept pick, servers-picked.cfg, went 2026-11-11 with the player's choice of a line, R-SRV-4: REMOVED-CODE.md has the row.)

// A FRESH IDENTITY FOR EACH GAME (#213, added 2026-12-03: players are anonymous to each other). Handshake B, from game to game, proves a
// game identity made fresh for each game (a host's for each room, a joiner's for each join) from the operating system's randomness,
// never kept on disk, and wiped when the game ends. So nobody reading the games list, and no host or joiner, can follow a player from
// game to game. networking.cpp needs the whole game, so it's read; the function it makes them with, NetIdentity_Make, is tried here.
// (Modified 2026-12-03 for the AvP port, version 118: there's no lasting identity beside them any more, TestNoIdentityIsKept.)
static void TestTheGameIdentities()
{
	puts("A fresh identity for each game: handshake B's, never kept");

	NetIdentity first;
	NetIdentity second;
	bool const made = NetIdentity_Make(&first) && NetIdentity_Make(&second);
	Check(made && memcmp(first.id, second.id, sizeof(first.id)) != 0 && memcmp(first.statics, second.statics, sizeof(first.statics)) != 0 &&
		memcmp(first.kemPrivate, second.kemPrivate, sizeof(first.kemPrivate)) != 0, "two identities made fresh share no key and no id");
	NetIdentity_Free(&first);
	bool wiped = !first.made && first.p384 == NULL;

	for (size_t i = 0; i < sizeof(first.id); i++)
	{
		wiped = wiped && first.id[i] == 0 && first.fingerprint[i % sizeof(first.fingerprint)] == 0;
	}

	Check(wiped, "and a freed one keeps nothing of itself: no id, no fingerprint, no key");
	NetIdentity_Free(&second);

	std::string const net = ReadSource("avpx/engine/network/networking.cpp");
	std::string const code = CodeOnly(net);
	Check(code.size() > 50000, "networking.cpp was found and read");
	Check(code.find("static NetIdentity hostGameIdentity;") != std::string::npos && code.find("static NetIdentity joinGameIdentity;") != std::string::npos,
		"the game has a game identity for a host and one for a joiner");
	Check(CountIn(code, "NetIdentity_Make(&hostGameIdentity)") == 1 && CountIn(code, "NetIdentity_Make(&joinGameIdentity)") == 1,
		"each made fresh, from the operating system's randomness, in one place");
	Check(code.find("RelayList_HostIdentity(hostGameIdentity.id);") != std::string::npos, "the games list carries the host's game identity");
	Check(code.find("unused->Start(relayRegion, port, &hostGameIdentity, now)") != std::string::npos &&
		code.find("relayEndToEndJoiner.Start(region, port, hostId, &joinGameIdentity, started)") != std::string::npos,
		"handshake B proves the game identity, the host's to each joiner and the joiner's to its host");
	// Modified 2026-12-03 for the AvP port (the player ID with no file, version 118): handshake A's player keys are made fresh for each
	// handshake too, so they name nobody; the relay is to know a player by the sealed PLAYER_ID instead, which isn't sent yet
	// (networking.cpp's PlayerIdForTheLine; modified 2026-12-04 for the AvP port). Made in one place, and wiped as the session is
	// forgotten, after the session that borrows them.
	std::string const relayForget = SourceSlice(net, "static void RelayV2Forget()\n{", "\n}\n", kSliceEndAfterTheStart, FailedSlice);
	size_t const sessionWiped = relayForget.find("relayV2Session.Wipe();");
	size_t const keysWiped = relayForget.find("NetIdentity_Free(&relayV2Identity);");
	Check(code.find("static NetIdentity relayV2Identity;") != std::string::npos && CountIn(code, "NetIdentity_Make(&relayV2Identity)") == 1 &&
		code.find("NetHandshakeAPlayer const me = { relayV2Identity.p384, relayV2Identity.statics, relayV2Identity.kemPrivate };") != std::string::npos,
		"handshake A's player keys are made fresh for each handshake, in one place");
	Check(sessionWiped != std::string::npos && keysWiped != std::string::npos && sessionWiped < keysWiped,
		"and wiped as the session is forgotten, after the session that borrows them");
	std::string const forget = SourceSlice(net, "static void RelayEndToEndForget()", "\n}\n", kSliceEndAfterTheStart, FailedSlice);
	size_t const sidesReset = forget.find("relayEndToEndHosts[i].Reset();");
	size_t const joinerReset = forget.find("relayEndToEndJoiner.Reset();");
	size_t const hostWiped = forget.find("NetIdentity_Free(&hostGameIdentity);");
	size_t const joinWiped = forget.find("NetIdentity_Free(&joinGameIdentity);");
	Check(sidesReset != std::string::npos && joinerReset != std::string::npos && hostWiped != std::string::npos && joinWiped != std::string::npos &&
		hostWiped > sidesReset && joinWiped > joinerReset,
		"both are wiped when the game ends, as every end and every failed join forgets, after the handshakes that point at them");
	bool neverKept = true;
	size_t lineStart = 0;

	while (lineStart < code.size())
	{
		size_t const lineEnd = code.find('\n', lineStart);
		std::string const line = code.substr(lineStart, lineEnd == std::string::npos ? std::string::npos : lineEnd - lineStart);

		if (line.find("GameIdentity") != std::string::npos)
		{
			neverKept = neverKept && line.find("ServersYesStore_") == std::string::npos && line.find("LogString") == std::string::npos &&
				line.find("Con_Print") == std::string::npos && line.find("Write") == std::string::npos && line.find("fopen") == std::string::npos;
		}

		lineStart = lineEnd == std::string::npos ? code.size() : lineEnd + 1;
	}

	Check(neverKept, "and neither ever reaches the disk or the log: no line that names them keeps, writes or prints anything");
}

// NO IDENTITY IS KEPT (added 2026-12-03 for the AvP port, version 118). A relay is to know a player by an ID worked out from this PC and
// the line as it's sent (not sent yet: networking.cpp's PlayerIdForTheLine), and handshake A's keys are made fresh for each handshake
// (TestTheGameIdentities), so nothing needs a lasting identity any more. So none is made, kept, sealed or read: networking.cpp holds
// none, the store keeps only the player's yeses, and the identity file's layout, its sealing, and the pages' way to it
// (net_identity_run.h) are gone. What isn't there can't be run, so the game's code is read for it.
static bool SourceIsThere(const char *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return false;
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	return file.good();
}

static void TestNoIdentityIsKept()
{
	puts("No identity is kept (version 118)");

	std::string const net = CodeOnly(ReadSource("avpx/engine/network/networking.cpp"));
	Check(net.size() > 50000 && net.find("runIdentity") == std::string::npos && net.find("RelayIdentityReady") == std::string::npos &&
		net.find("NetIdentityStore_") == std::string::npos && net.find("net_identity_run.h") == std::string::npos,
		"networking.cpp makes, keeps and reads no lasting identity");
	Check(net.find("Net_KeptIdentityResult") == std::string::npos && net.find("Net_OurIdentity") == std::string::npos &&
		net.find("Net_MakeNewIdentity") == std::string::npos, "and offers the pages none, nor a way to make a new one");

	std::string const header = ReadSource("avpx/engine/network/servers_yes_store.h");
	std::string const store = CodeOnly(ReadSource("avpx/engine/network/servers_yes_store.cpp"));
	Check(header.size() > 1000 && store.size() > 3000 && header.find("NetIdentityStoreResult") == std::string::npos &&
		header.find("NetIdentityStore_LoadFrom") == std::string::npos && header.find("NetIdentityStore_KeepTo") == std::string::npos &&
		header.find("NetIdentityStore_MakeAndKeep") == std::string::npos && header.find("NetIdentityStore_FileName") == std::string::npos &&
		header.find("net_identity_file.h") == std::string::npos,
		"the store keeps only the player's yeses: no identity, and no identity's file");
	Check(store.find("CryptProtectData") == std::string::npos && store.find("CryptUnprotectData") == std::string::npos &&
		store.find("identity-v2") == std::string::npos, "so nothing is sealed, and no identity's file is named");

	std::string const identity = ReadSource("avpx/engine/network/net_identity.h");
	Check(identity.size() > 3000 && identity.find("NetIdentity_FromKept") == std::string::npos &&
		identity.find("NetIdentity_ExportP384Private") == std::string::npos,
		"no identity is made from kept halves, and no private half is handed out to be kept");

	Check(!SourceIsThere("3dc/net_identity_run.h") && !SourceIsThere("3dc/net_identity_file.h") &&
		!SourceIsThere("tests/net_identity_file_test.cpp"), "the pages' way to the identity, the identity file's layout and its test are gone");
	std::string const project = ReadSource("projects/windows/AvP.vcxproj") + ReadSource("projects/windows/AvP.vcxproj.filters");
	Check(project.size() > 10000 && project.find("net_identity_run.h") == std::string::npos && project.find("net_identity_file.h") == std::string::npos,
		"and the game's project names neither");
	// The positive control: the same look finds files that are there, so a "gone" above isn't a look that sees nothing
	Check(SourceIsThere("avpx/engine/network/servers_yes_store.h") && SourceIsThere("avpx/engine/network/net_identity.h"), "while the yeses' store and the game's identities are found");
	Check(!SourceIsThere("3dc/net_identity_store.h") && !SourceIsThere("3dc/net_identity_store.cpp"), "and the store has the yeses' name: net_identity_store is gone");
}

int main()
{
	TestWhoseFile();
	TestTheSource();
	TestTheFileNames();
	TestTheKeptYeses();
	TestTheGameIdentities();
	TestNoIdentityIsKept();

	DeleteFileW(kTrustKept);
	DeleteFileW(kTrustLink);
	DeleteFileW((std::wstring(kTrustFolder) + L".new").c_str());
	RemoveDirectoryW(kTrustFolder);

	if (checksFailed)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
