// The test of keeping a player's identity between runs (3dc/net_identity_store.cpp and net_identity.h's NetIdentity_FromKept, #21).
// Written 2026-11-09 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// That an identity kept in a file and read back is the same identity: the same public halves and fingerprint, and private halves that
// still agree the same secrets. That what's sealed is the private halves and nothing else, and opens only with the game's own words. Then
// each way the file can go wrong: none there, a folder where the file should be, laid out wrong, sealed bytes changed (Windows refuses to
// unseal them), sealed bytes that open to the wrong size, public halves changed (the private halves no longer belong to them), and a file
// too big. Each gives its own answer, and none leaves half an identity behind. Then that private halves from another identity are refused,
// and that keeping replaces a file whole, with nothing left beside it, or leaves the old one as it was. Then whose the file is: a kept one
// is this Windows user's, for them alone, and one owned by anyone else is refused (Primary's read, finding 3). Last, it reads the store's
// source for what can't be run here: that it never seals for the whole machine or lets Windows ask the player anything, that a new file is
// flushed to the disk before it's put in place (finding 1), and that it's kept in LocalAppData, not Documents (finding 2).
//
// HOW IT RUNS
//
// It uses Windows' own sealing (DPAPI, crypt32) and the game's real cryptography, so it's built and run on GitHub only, with the libraries
// net_v2b_test uses (tests/net_identity_store_test.args). Its files have fixed names in the folder it runs in, and are deleted at the end.
// It never touches the game's own file in LocalAppData: it uses only NetIdentityStore_LoadFrom and _KeepTo, with its own names. Giving a
// file to the Administrators group needs an administrator, which GitHub's runner is. The program gives back a non-zero result if anything
// failed.
//
// Modified 2026-11-09 by Melanikus for the AvP port: wide paths, and Primary's three findings.

#include <windows.h>
#include <wincrypt.h>
#include <aclapi.h>

#include <fstream>
#include <sstream>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "net_identity_store.h"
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

// Modified 2026-11-10 by Melanikus for the AvP port (#175's last part): a Hudson run's stand-in a test can turn on, to see the kept
// yeses' own two functions read and write nothing then. Off, they'd use the game's own file, which this test never does.
static bool hudsonRunStandIn = false;

bool SaveFolder_IsAHudsonRun()
{
	return hudsonRunStandIn;
}

static const wchar_t *const kKept = L"net_identity_store_test.bin";
static const wchar_t *const kTrustKept = L"net_identity_store_test_trusted.cfg";
static const wchar_t *const kTrustLink = L"net_identity_store_test_trusted_link.cfg";
static const wchar_t *const kMissing = L"net_identity_store_test_missing.bin";
static const wchar_t *const kFolder = L"net_identity_store_test_folder";
static const wchar_t *const kLink = L"net_identity_store_test_link.bin";

// CreateSymbolicLinkW's flag for making a link without being an administrator, in developer mode. Named by Windows' own headers only for
// Windows 10, newer than this test's settings ask for, so it's written out: its value is 2 there.
static DWORD const kLinkUnprivileged = 0x2;

// The words the store seals with, as CRYPTO.md section 4.1 gives them: written out here, not taken from the store, so a change there shows
static const char kWords[] = "AVPX identity v2";

static DATA_BLOB Words(void)
{
	DATA_BLOB words;
	words.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(kWords));
	words.cbData = static_cast<DWORD>(sizeof(kWords) - 1);
	return words;
}

// Seals bytes the way the store does, so the test can make a sealed part the store didn't write
static std::vector<uint8_t> Seal(std::vector<uint8_t> const &bytes)
{
	DATA_BLOB plain;
	plain.pbData = const_cast<BYTE *>(bytes.data());
	plain.cbData = static_cast<DWORD>(bytes.size());
	DATA_BLOB words = Words();
	DATA_BLOB sealed = { 0, NULL };
	std::vector<uint8_t> out;

	if (CryptProtectData(&plain, NULL, &words, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &sealed))
	{
		out.assign(sealed.pbData, sealed.pbData + sealed.cbData);
		LocalFree(sealed.pbData);
	}

	return out;
}

// An identity's two private halves side by side, as the store seals them: P-384 first, then ML-KEM
static std::vector<uint8_t> PrivateHalves(const NetIdentity &id)
{
	std::vector<uint8_t> halves(kNetIdentitySealedPlainBytes);
	NetIdentity_ExportP384Private(&id, halves.data());
	memcpy(halves.data() + kNetCryptoP384ScalarBytes, id.kemPrivate, kNetPqKemPrivateBytes);
	return halves;
}

// An identity filled with a byte that's never 0, so a refusal that doesn't empty it shows
static void Dirty(NetIdentity *id)
{
	memset(id, 0xEE, sizeof(*id));
}

static std::vector<uint8_t> ReadAll(const wchar_t *path)
{
	std::ifstream file(path, std::ios::binary);
	return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

static void WriteAll(const wchar_t *path, std::vector<uint8_t> const &bytes)
{
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	file.write(reinterpret_cast<const char *>(bytes.data()), (std::streamsize)bytes.size());
}

// Whether two identities agree the same secret with a third party's key, and open the same sealed secret: the same private halves
static bool SameKeys(NetIdentity *a, NetIdentity *b)
{
	uint8_t otherPublic[kNetCryptoP384PublicBytes];
	NetEcdhKey *const other = NetCrypto_EcdhNew(otherPublic);
	uint8_t one[kNetCryptoP384ScalarBytes];
	uint8_t two[kNetCryptoP384ScalarBytes];
	bool same = other && NetCrypto_EcdhAgree(a->p384, otherPublic, one) && NetCrypto_EcdhAgree(b->p384, otherPublic, two) &&
		memcmp(one, two, sizeof(one)) == 0;
	NetCrypto_EcdhFree(other);

	uint8_t ciphertext[kNetPqKemCiphertextBytes];
	uint8_t sealed[kNetPqKemSecretBytes];
	uint8_t opened[kNetPqKemSecretBytes];
	same = same && NetPq_KemEncapsulate(NetIdentity_KemPublic(a), ciphertext, sealed) && NetPq_KemDecapsulate(b->kemPrivate, ciphertext, opened) &&
		memcmp(sealed, opened, sizeof(sealed)) == 0;
	return same;
}

static bool NothingLeft(const NetIdentity &id)
{
	static NetIdentity const empty = {};
	return !id.made && id.p384 == NULL && memcmp(&id, &empty, sizeof(id)) == 0;
}

static void TestKeepAndRead()
{
	puts("Kept, then read back");

	NetIdentity made;
	Check(NetIdentity_Make(&made), "an identity is made");
	DeleteFileW(kKept);
	Check(NetIdentityStore_KeepTo(kKept, &made), "and kept");

	std::vector<uint8_t> const file = ReadAll(kKept);
	NetIdentityFileView view;
	Check(NetIdentityFile_Read(file.data(), file.size(), &view) == kNetIdentityFileGood &&
		memcmp(view.statics, made.statics, kNetIdentityStaticBytes) == 0, "the file is laid out right, with its public halves as they are");

	bool privateInTheClear = false;

	for (size_t i = 0; i + 32 <= file.size(); i++)
	{
		privateInTheClear = privateInTheClear || memcmp(file.data() + i, made.kemPrivate, 32) == 0;
	}

	Check(!privateInTheClear, "and nothing of the private halves can be found in it unsealed");

	NetIdentity read;
	const char *why = "not set";
	Check(NetIdentityStore_LoadFrom(kKept, &read, &why) == kNetIdentityStoreLoaded && why == NULL, "it's read back");
	Check(read.made && memcmp(read.statics, made.statics, kNetIdentityStaticBytes) == 0 &&
		memcmp(read.fingerprint, made.fingerprint, kNetIdentityFingerprintBytes) == 0, "with the same public halves and fingerprint");
	// Added 2026-11-10 by Melanikus for the AvP port (SERVER-BLOCKERS item 6): and the same whole id, which a new identity is made with and a
	// kept one has worked out again as it's read, the one its public halves make
	uint8_t idOfMade[kNetIdentityIdBytes];
	Check(NetIdentity_Id(NetIdentity_P384Public(&made), NetIdentity_KemPublic(&made), idOfMade) && memcmp(made.id, idOfMade, sizeof(idOfMade)) == 0 &&
		memcmp(read.id, made.id, kNetIdentityIdBytes) == 0, "and the same whole id, the one its public halves make");
	Check(SameKeys(&made, &read), "and private halves that agree the same secrets as the ones made");

	NetIdentity_Free(&read);
	NetIdentity_Free(&made);
}

static void TestTheSealing()
{
	puts("What's sealed, and what opens it");

	NetIdentity made;
	NetIdentity_Make(&made);
	DeleteFileW(kKept);
	NetIdentityStore_KeepTo(kKept, &made);
	std::vector<uint8_t> const file = ReadAll(kKept);
	NetIdentityFileView view;
	bool const laidOut = NetIdentityFile_Read(file.data(), file.size(), &view) == kNetIdentityFileGood;

	DATA_BLOB sealed = { 0, NULL };
	sealed.pbData = laidOut ? const_cast<BYTE *>(view.sealed) : NULL;
	sealed.cbData = laidOut ? static_cast<DWORD>(view.sealedBytes) : 0;

	DATA_BLOB words = Words();
	DATA_BLOB plain = { 0, NULL };
	bool const opened = laidOut && CryptUnprotectData(&sealed, NULL, &words, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &plain);
	std::vector<uint8_t> halves = PrivateHalves(made);
	Check(opened && plain.cbData == kNetIdentitySealedPlainBytes && memcmp(plain.pbData, halves.data(), halves.size()) == 0,
		"the sealed part opens, with CRYPTO.md's words, to the private halves and nothing else: P-384 first, then ML-KEM");

	if (plain.pbData)
	{
		SecureZeroMemory(plain.pbData, plain.cbData);
		LocalFree(plain.pbData);
		plain.pbData = NULL;
	}

	bool const openedBare = laidOut && CryptUnprotectData(&sealed, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &plain);
	Check(laidOut && !openedBare, "and without the words, it doesn't open");

	if (plain.pbData)
	{
		SecureZeroMemory(plain.pbData, plain.cbData);
		LocalFree(plain.pbData);
	}

	SecureZeroMemory(halves.data(), halves.size());
	NetIdentity_Free(&made);
}

static void TestFilesThatCantBeUsed()
{
	puts("Files that can't be used, each with its own answer");

	NetIdentity made;
	NetIdentity_Make(&made);
	DeleteFileW(kKept);
	NetIdentityStore_KeepTo(kKept, &made);
	std::vector<uint8_t> const good = ReadAll(kKept);

	NetIdentity read;
	const char *why = NULL;

	DeleteFileW(kMissing);
	Dirty(&read);
	Check(NetIdentityStore_LoadFrom(kMissing, &read, &why) == kNetIdentityStoreNoFile && NothingLeft(read), "no file is no identity kept yet");

	// A folder can't be opened as a file, but it's there: never taken for no file, which would make a new identity in its place
	CreateDirectoryW(kFolder, NULL);
	Dirty(&read);
	Check(NetIdentityStore_LoadFrom(kFolder, &read, &why) == kNetIdentityStoreCantRead && NothingLeft(read),
		"something there that can't be opened is a file that can't be read, never no file");

	std::vector<uint8_t> notOurs = good;
	notOurs[0] = 'B';
	WriteAll(kKept, notOurs);
	Dirty(&read);
	Check(NetIdentityStore_LoadFrom(kKept, &read, &why) == kNetIdentityStoreRefused && NothingLeft(read) && why &&
		strcmp(why, NetIdentityFile_Words(kNetIdentityFileNotOurs)) == 0, "a file laid out wrong is refused, saying how");

	std::vector<uint8_t> sealedChanged = good;
	sealedChanged[kNetIdentityFileHeadBytes + 40] ^= 0x01;
	WriteAll(kKept, sealedChanged);
	Dirty(&read);
	Check(NetIdentityStore_LoadFrom(kKept, &read, &why) == kNetIdentityStoreCantUnseal && NothingLeft(read),
		"a sealed part with one bit changed isn't opened by Windows");

	// Sealed parts the store didn't write, sealed the same way: the private halves with a byte more, and with a byte fewer
	std::vector<uint8_t> halves = PrivateHalves(made);
	std::vector<uint8_t> longer = halves;
	longer.push_back(0);
	std::vector<uint8_t> shorter(halves.begin(), halves.end() - 1);
	std::vector<uint8_t> const sealedLonger = Seal(longer);
	std::vector<uint8_t> const sealedShorter = Seal(shorter);
	std::vector<uint8_t> wrongSize(kNetIdentityFileMostBytes);
	bool refusedBoth = !sealedLonger.empty() && !sealedShorter.empty();

	for (std::vector<uint8_t> const *sealed : { &sealedLonger, &sealedShorter })
	{
		size_t const size = NetIdentityFile_Write(made.statics, sealed->data(), sealed->size(), wrongSize.data(), wrongSize.size());
		WriteAll(kKept, std::vector<uint8_t>(wrongSize.begin(), wrongSize.begin() + size));
		Dirty(&read);
		refusedBoth = refusedBoth && size > 0 && NetIdentityStore_LoadFrom(kKept, &read, &why) == kNetIdentityStoreRefused && NothingLeft(read) &&
			why && strstr(why, "wrong size") != NULL;
	}

	Check(refusedBoth, "a sealed part that opens to a byte more or a byte fewer than the private halves is refused, saying so");
	SecureZeroMemory(halves.data(), halves.size());
	SecureZeroMemory(longer.data(), longer.size());
	SecureZeroMemory(shorter.data(), shorter.size());

	std::vector<uint8_t> kemPublicChanged = good;
	kemPublicChanged[12 + kNetCryptoP384PublicBytes + 100] ^= 0x01;
	WriteAll(kKept, kemPublicChanged);
	Dirty(&read);
	Check(NetIdentityStore_LoadFrom(kKept, &read, &why) == kNetIdentityStoreRefused && NothingLeft(read) && why &&
		strstr(why, "don't belong") != NULL, "public halves changed by a bit are refused: the private halves no longer belong to them");

	std::vector<uint8_t> tooBig(kNetIdentityFileMostBytes + 1, 0);
	WriteAll(kKept, tooBig);
	Dirty(&read);
	Check(NetIdentityStore_LoadFrom(kKept, &read, &why) == kNetIdentityStoreRefused && NothingLeft(read) && why &&
		strcmp(why, NetIdentityFile_Words(kNetIdentityFileTooBig)) == 0, "a file bigger than any this game writes is refused");

	Dirty(&read);
	Check(NetIdentityStore_LoadFrom(L"", &read, &why) == kNetIdentityStoreCantRead && NothingLeft(read), "no path is no identity read");

	NetIdentity_Free(&made);
}

static void TestHalvesFromAnother()
{
	puts("Private halves from another identity");

	NetIdentity a;
	NetIdentity b;
	NetIdentity_Make(&a);
	NetIdentity_Make(&b);

	uint8_t bP384[kNetCryptoP384ScalarBytes];
	Check(NetIdentity_ExportP384Private(&b, bP384), "an identity's P-384 private number can be taken, to be sealed");

	NetIdentity mixed;
	Check(!NetIdentity_FromKept(a.statics, bP384, b.kemPrivate, &mixed) && NothingLeft(mixed),
		"a's public halves with b's private halves are refused, with nothing left");

	uint8_t aP384[kNetCryptoP384ScalarBytes];
	NetIdentity_ExportP384Private(&a, aP384);
	Check(!NetIdentity_FromKept(a.statics, aP384, b.kemPrivate, &mixed) && NothingLeft(mixed), "and so is a's P-384 half with b's ML-KEM half");

	NetIdentity whole;
	Check(NetIdentity_FromKept(a.statics, aP384, a.kemPrivate, &whole) && whole.made &&
		memcmp(whole.fingerprint, a.fingerprint, kNetIdentityFingerprintBytes) == 0, "a's own halves make a whole again, with a's fingerprint");

	// Halves swapped in memory, past anything Windows checks when a key is brought in: only NetIdentity_HalvesMatch can see these
	Check(NetIdentity_HalvesMatch(&a), "an identity's own halves match");
	NetIdentity swapped = a;
	swapped.p384 = b.p384;
	bool const p384Refused = !NetIdentity_HalvesMatch(&swapped);
	swapped.p384 = a.p384;
	memcpy(swapped.kemPrivate, b.kemPrivate, kNetPqKemPrivateBytes);
	bool const kemRefused = !NetIdentity_HalvesMatch(&swapped);
	SecureZeroMemory(&swapped, sizeof(swapped));
	Check(p384Refused, "another identity's P-384 private key doesn't match a's public halves");
	Check(kemRefused, "nor does its ML-KEM private key");

	uint8_t same[16];
	uint8_t other[16];
	memset(same, 0x5A, sizeof(same));
	memcpy(other, same, sizeof(other));
	bool const sameIsSame = NetIdentity_SameSecret(same, other, sizeof(same));
	other[0] ^= 0x01;
	bool const firstDiffers = !NetIdentity_SameSecret(same, other, sizeof(same));
	other[0] = same[0];
	other[15] ^= 0x80;
	bool const lastDiffers = !NetIdentity_SameSecret(same, other, sizeof(same));
	Check(sameIsSame && firstDiffers && lastDiffers, "two secrets are the same only when every byte is, the first and the last too");

	NetIdentity none = {};
	uint8_t out[kNetCryptoP384ScalarBytes];
	memset(out, 0xEE, sizeof(out));
	Check(!NetIdentity_ExportP384Private(&none, out) && out[0] == 0 && out[47] == 0, "an identity never made gives nothing, and out is wiped");
	memset(out, 0xEE, sizeof(out));
	Check(!NetCrypto_EcdhExportPrivate(NULL, out) && out[0] == 0 && out[47] == 0, "and CNG's own export, given no key, wipes out too");

	SecureZeroMemory(aP384, sizeof(aP384));
	SecureZeroMemory(bP384, sizeof(bP384));
	NetIdentity_Free(&whole);
	NetIdentity_Free(&a);
	NetIdentity_Free(&b);
}

static void TestReplacing()
{
	puts("Keeping again");

	NetIdentity first;
	NetIdentity second;
	NetIdentity_Make(&first);
	NetIdentity_Make(&second);
	DeleteFileW(kKept);
	NetIdentityStore_KeepTo(kKept, &first);
	Check(NetIdentityStore_KeepTo(kKept, &second), "a second identity is kept in place of the first");

	NetIdentity read;
	Check(NetIdentityStore_LoadFrom(kKept, &read, NULL) == kNetIdentityStoreLoaded &&
		memcmp(read.fingerprint, second.fingerprint, kNetIdentityFingerprintBytes) == 0, "and it's the second that's read back");
	Check(GetFileAttributesW((std::wstring(kKept) + L".new").c_str()) == INVALID_FILE_ATTRIBUTES, "with nothing left beside it");

	NetIdentity none = {};
	Check(!NetIdentityStore_KeepTo(kKept, &none), "an identity never made isn't kept");
	NetIdentity_Free(&read);
	Check(NetIdentityStore_LoadFrom(kKept, &read, NULL) == kNetIdentityStoreLoaded &&
		memcmp(read.fingerprint, second.fingerprint, kNetIdentityFingerprintBytes) == 0, "and the file is left as it was");

	// A file can't be put in a folder's place, so keeping there fails at the last step: what was written for it mustn't be left behind
	CreateDirectoryW(kFolder, NULL);
	std::wstring const folderNew = std::wstring(kFolder) + L".new";
	DeleteFileW(folderNew.c_str());
	bool const keptInFolder = NetIdentityStore_KeepTo(kFolder, &second);
	DWORD const folderNow = GetFileAttributesW(kFolder);
	Check(!keptInFolder && folderNow != INVALID_FILE_ATTRIBUTES && (folderNow & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
		GetFileAttributesW(folderNew.c_str()) == INVALID_FILE_ATTRIBUTES,
		"keeping that can't put its file in place says no, leaves what was there, and leaves nothing beside it");

	NetIdentity_Free(&read);
	NetIdentity_Free(&first);
	NetIdentity_Free(&second);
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

static void TestTheSource()
{
	puts("What the store must never do, by reading it");

	std::string const store = ReadSource("3dc/net_identity_store.cpp");
	Check(store.size() > 3000, "the store's source was found and read");

	// Its code, not its comments, which say it never does it (Modified 2026-11-09 by Melanikus for the AvP port: the check read the comments
	// too, and failed on the line saying "never CRYPTPROTECT_LOCAL_MACHINE")
	Check(CodeOnly(store).find("CRYPTPROTECT_LOCAL_MACHINE") == std::string::npos && CodeOnly(store).size() > 3000,
		"it never seals for the whole machine: only this Windows user can open it");
	Check(store.find("CryptProtectData(&plain, NULL, &entropy, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &sealed)") != std::string::npos &&
		store.find("CryptUnprotectData(&sealed, NULL, &entropy, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &plain)") != std::string::npos,
		"both ways go with the game's own words, and Windows is never let ask the player anything");
	Check(store.find("const char kSealWords[] = \"AVPX identity v2\";") != std::string::npos, "the game's own words are CRYPTO.md section 4.1's");

	std::string const unseal = SourceSlice(store, "if (plain.pbData)\n\t{", "\n\t}\n", kSliceEndAfterTheStart, FailedSlice);
	Check(unseal.find("SecureZeroMemory(plain.pbData, plain.cbData);") != std::string::npos && unseal.find("SecureZeroMemory") < unseal.find("LocalFree"),
		"the unsealed private halves are wiped before Windows gets their memory back");
	Check(store.find("MoveFileExW(fresh.c_str(), path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)") != std::string::npos,
		"a new file is put in place in one step, never written over the old one");

	// Primary's read, finding 1: a power cut can't be tested, so the source is read for it. The new file's data is flushed to the disk
	// itself, in the writer the keeping calls, before the keeping puts it in place.
	// Modified 2026-11-10 by Melanikus for the AvP port (#175's last part): the putting in place is KeepWholeFile's, which the identity and
	// the kept yeses both keep through
	std::string const writer = SourceSlice(store, "bool WriteWholeFile(const wchar_t *path, const uint8_t *bytes, size_t size)", "\n\t}\n", kSliceEndAfterTheStart, FailedSlice);
	std::string const keeping = SourceSlice(store, "bool KeepWholeFile(const wchar_t *path, const uint8_t *bytes, size_t size)", "\n\t}\n", kSliceEndAfterTheStart, FailedSlice);
	size_t const written = keeping.find("WriteWholeFile(fresh.c_str(), bytes, size) &&");
	Check(writer.find("ok = ok && FlushFileBuffers(file) != FALSE;") != std::string::npos && writer.find("FlushFileBuffers") < writer.find("CloseHandle(file)") &&
		written != std::string::npos && written < keeping.find("MoveFileExW("),
		"the new file is made sure of on the disk itself, not only in Windows' cache, before it's put in place");
	Check(store.find("\treturn KeepWholeFile(path, file, size);") != std::string::npos &&
		store.find("\treturn KeepWholeFile(path, reinterpret_cast<const uint8_t *>(text), size);") != std::string::npos,
		"and the identity and the kept yeses are both kept that one way");

	// Added 2026-11-10 by Melanikus for the AvP port (#175's last part): a Hudson run reads and keeps no yes, before any file is even looked
	// for. TestTheKeptYeses tries it, but with no file of the player's on the machine a read that went ahead would say the same, so it's
	// read in the code as well.
	Check(store.find("NetTrustStoreResult NetIdentityStore_LoadTrust(ServersTrustYeses *out, const char **why)\n{\n\tif (SaveFolder_IsAHudsonRun())") != std::string::npos &&
		store.find("\treturn !SaveFolder_IsAHudsonRun() && NetIdentityStore_KeepTrustTo(") != std::string::npos,
		"SOURCE: a Hudson run reads no yes and keeps none, before any file is looked for");

	// Finding 2: never in Documents, which can roam to the player's other PCs, where a DPAPI seal won't open
	Check(store.find("SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &local)") != std::string::npos &&
		store.find("GetSaveFolderPath") == std::string::npos,
		"the file is kept in this PC's own LocalAppData, never the save folder");
	// Modified 2026-11-10 by Melanikus for the AvP port (#175's last part): the folder is found in one place, for the identity and the kept
	// yeses alike, and the identity's name is the one that says which run it is
	Check(store.find("return KeptPath(NetIdentityStore_FileName(SaveFolder_IsAHudsonRun(), SaveFolder_IsTheSecondCopy()), makeFolder);") != std::string::npos &&
		store.find("return folder + L\"\\\\\" + name;") != std::string::npos,
		"and its name says whether this is a Hudson run, and whether it's the second copy (TestTheFileNames)");

	// Finding 3: the owner is checked through the same handle the file is read through
	std::string const reader = SourceSlice(store, "bool ReadWholeFile(const wchar_t *path,", "\n\t}\n", kSliceEndAfterTheStart, FailedSlice);
	Check(reader.find("if (!OwnedByThisUser(file))") != std::string::npos && reader.find("OwnedByThisUser") < reader.find("ReadFile(file,") &&
		store.find("GetSecurityInfo(file, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION,") != std::string::npos,
		"the file's owner is checked on the handle it's read through, before a byte of it is read");

	// Primary's read of caddf2d1: a link is opened as itself, never followed, and refused as a link before its owner or a byte is looked at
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
	puts("Whose the file is (Primary's read, finding 3)");

	NetIdentity made;
	NetIdentity_Make(&made);
	DeleteFileW(kKept);
	NetIdentityStore_KeepTo(kKept, &made);

	std::vector<BYTE> user = ThisUserSid();
	PSID owner = NULL;
	PACL list = NULL;
	PSECURITY_DESCRIPTOR descriptor = NULL;
	bool const asked = !user.empty() && GetNamedSecurityInfoW(kKept, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &owner,
		NULL, &list, NULL, &descriptor) == ERROR_SUCCESS;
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

	// Added 2026-11-10 by Melanikus for the AvP port (Take-outs, #191): Windows protects a new file's list of who may use it when the file is
	// made with a list of its own, whether the game asks for that or not, so the check above can't tell that it asked. It must still ask:
	// a file made some other way later (written over in place, its list set after) would take the folder's list. So it's read as written.
	std::string const writer = SourceSlice(ReadSource("3dc/net_identity_store.cpp"), "bool WriteWholeFile(const wchar_t *path,", "\n\t}\n",
		kSliceEndAfterTheStart, FailedSlice);
	Check(writer.find("!SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED))") != std::string::npos,
		"SOURCE: the file is made with its list marked protected, so nothing from the folder is ever added to it");

	// Given to the Administrators group, as a file someone else had put there would be: refused, though its keys hold together
	SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
	PSID administrators = NULL;
	bool const madeSid = AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &administrators) != FALSE;
	bool const given = madeSid && SetNamedSecurityInfoW(const_cast<wchar_t *>(kKept), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, administrators, NULL,
		NULL, NULL) == ERROR_SUCCESS;
	Check(given, "the test could give the file to the Administrators group (GitHub's runner is an administrator, so it can)");

	NetIdentity read;
	Dirty(&read);
	const char *why = NULL;
	Check(given && NetIdentityStore_LoadFrom(kKept, &read, &why) == kNetIdentityStoreRefused && NothingLeft(read) && why &&
		strstr(why, "isn't owned by this Windows user") != NULL, "a file owned by anyone else is refused, even with keys that hold together");

	if (administrators)
	{
		FreeSid(administrators);
	}

	// Back to this user, so the file can be deleted at the end like the others
	if (!user.empty())
	{
		SetNamedSecurityInfoW(const_cast<wchar_t *>(kKept), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, user.data(), NULL, NULL, NULL);
	}

	// A link at the file's place, pointing at a good file of this user's: refused as a link, never followed (Primary's read of caddf2d1).
	// Making a link needs an administrator, or Windows' developer mode. GitHub's runner is an administrator, so it can.
	DeleteFileW(kLink);
	bool const linked = CreateSymbolicLinkW(kLink, kKept, kLinkUnprivileged) != FALSE;
	Check(linked, "the test could make a link to the kept file (GitHub's runner is an administrator, so it can)");
	Dirty(&read);
	why = NULL;
	Check(linked && NetIdentityStore_LoadFrom(kLink, &read, &why) == kNetIdentityStoreRefused && NothingLeft(read) && why &&
		strstr(why, "is a link") != NULL, "a link at the file's place is refused as a link, even one to a good file of this user's");
	Check(NetIdentityStore_LoadFrom(kKept, &read, NULL) == kNetIdentityStoreLoaded, "while the file it points at is read as before");
	NetIdentity_Free(&read);
	DeleteFileW(kLink);

	NetIdentity_Free(&made);
}

// The kept file's name, and the game's own answers to what it's named by (added 2026-11-09 by Melanikus for the AvP port). A Hudson run
// has files of its own, so the test marine never reads, replaces or sends the player's identity and its approvals (Fifth's read). And the
// two functions the store asks are really in the game: the first had no definition there at all, only this test's stand-in, so the game
// couldn't link, and nothing else would have said so.
static void TestTheFileNames()
{
	puts("The kept file's name");

	Check(wcscmp(NetIdentityStore_FileName(false, false), L"identity-v2.bin") == 0 &&
		wcscmp(NetIdentityStore_FileName(false, true), L"identity-v2-second-copy.bin") == 0, "the player's own file, and the second copy's");
	Check(wcscmp(NetIdentityStore_FileName(true, false), L"identity-v2-hudson.bin") == 0 &&
		wcscmp(NetIdentityStore_FileName(true, true), L"identity-v2-hudson-second-copy.bin") == 0, "a Hudson run's own two");

	bool allApart = true;
	const wchar_t *const names[] = {NetIdentityStore_FileName(false, false), NetIdentityStore_FileName(false, true),
		NetIdentityStore_FileName(true, false), NetIdentityStore_FileName(true, true)};

	for (size_t a = 0; a < 4; a++)
	{
		for (size_t b = a + 1; b < 4; b++)
		{
			allApart = allApart && _wcsicmp(names[a], names[b]) != 0;
		}
	}

	Check(allApart, "no two of them are the same file, whatever the letters' case, so a Hudson run never opens the player's");

	std::string const utilities = CodeOnly(ReadSource("3dc/utilities.cpp"));
	Check(utilities.find("bool SaveFolder_IsTheSecondCopy()\n{\n\treturn saveFolderIsTheSecondCopy;\n}") != std::string::npos,
		"the game itself says whether it's the second copy (utilities.cpp), so the store links");
	Check(utilities.find("bool SaveFolder_IsAHudsonRun()\n{\n\treturn HudsonRunIsOn;\n}") != std::string::npos,
		"and whether this is a Hudson run");
}

// Added 2026-11-10 by Melanikus for the AvP port (#175's last part): the player's yeses to servers.cfg lines, kept beside the identity
// with the same reading and writing (net_identity_store.h). What's in the file, and each way its text is refused, is servers_trust_test's;
// this tries the file itself: kept and read back, none, a text the game didn't write, a link, the names, and a Hudson run, which keeps none.
static void TestTheKeptYeses()
{
	puts("The player's yeses to servers.cfg lines, kept beside the identity (#175)");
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
	Check(NetIdentityStore_LoadTrustFrom(kTrustKept, &read, &why) == kNetTrustStoreNoFile && read.count == 0, "with none kept yet, there's no file and no yes");
	Check(NetIdentityStore_KeepTrustTo(kTrustKept, yeses), "two yeses are kept");
	Check(NetIdentityStore_LoadTrustFrom(kTrustKept, &read, &why) == kNetTrustStoreRead && read.count == 2 &&
		memcmp(read.hashes, yeses.hashes, 2 * kServersTrustHashBytes) == 0, "and they read back, the same and in the same order");
	Check(GetFileAttributesW((std::wstring(kTrustKept) + L".new").c_str()) == INVALID_FILE_ATTRIBUTES, "and nothing is left under the new file's name");

	memset(hash, 0x99, sizeof(hash));
	ServersTrust_Add(&yeses, hash);
	Check(NetIdentityStore_KeepTrustTo(kTrustKept, yeses) && NetIdentityStore_LoadTrustFrom(kTrustKept, &read, NULL) == kNetTrustStoreRead &&
		read.count == 3, "a third is kept by writing the file whole again, in place of the old one");

	std::string const notTheGames = "yes 5e5e\nadd 203.0.113.7\n";
	WriteAll(kTrustKept, std::vector<uint8_t>(notTheGames.begin(), notTheGames.end()));
	read.count = 99;
	why = NULL;
	Check(NetIdentityStore_LoadTrustFrom(kTrustKept, &read, &why) == kNetTrustStoreRefused && read.count == 0 && why &&
		strcmp(why, ServersTrust_Words(kServersTrustBadLine)) == 0, "a text the game didn't write is refused whole, with no yes taken from it, saying why");

	// A link at the file's place, pointing at a good file of this user's: refused as a link, never followed. GitHub's runner can make one.
	NetIdentityStore_KeepTrustTo(kTrustKept, yeses);
	bool const linked = CreateSymbolicLinkW(kTrustLink, kTrustKept, kLinkUnprivileged) != FALSE;
	Check(linked, "the test could make a link to the kept yeses (GitHub's runner is an administrator, so it can)");
	read.count = 99;
	why = NULL;
	Check(linked && NetIdentityStore_LoadTrustFrom(kTrustLink, &read, &why) == kNetTrustStoreRefused && read.count == 0 && why &&
		strstr(why, "servers-trusted.cfg is a link") != NULL, "a link at the file's place is refused as a link, in the yeses' own words");
	DeleteFileW(kTrustLink);

	Check(wcscmp(NetIdentityStore_TrustFileName(false), L"servers-trusted.cfg") == 0 &&
		wcscmp(NetIdentityStore_TrustFileName(true), L"servers-trusted-second-copy.cfg") == 0, "the player's own file, and the second copy's");
	Check(_wcsicmp(NetIdentityStore_TrustFileName(false), NetIdentityStore_FileName(false, false)) != 0 &&
		_wcsicmp(NetIdentityStore_TrustFileName(true), NetIdentityStore_FileName(false, true)) != 0, "neither is the identity's");

	// A Hudson run keeps none and reads none: the two answer before any file is looked for, so this never reaches the game's own
	hudsonRunStandIn = true;
	read.count = 99;
	Check(NetIdentityStore_LoadTrust(&read, NULL) == kNetTrustStoreNoFile && read.count == 0, "a Hudson run reads no yes");
	Check(!NetIdentityStore_KeepTrust(yeses), "and keeps none");
	hudsonRunStandIn = false;

	DeleteFileW(kTrustKept);
}

// (The kept pick, servers-picked.cfg, went 2026-11-11 with the player's choice of a line, R-SRV-4: REMOVED-CODE.md has the row.)

// A FRESH IDENTITY FOR EACH GAME (#213, added 2026-12-03: players are anonymous to each other). The lasting identity proves the player to
// a relay, in handshake A. Handshake B, from game to game, proves a game identity made fresh for each game (a host's for each room, a
// joiner's for each join) from the operating system's randomness, never kept on disk, and wiped when the game ends. So nobody reading the
// games list, and no host or joiner, can follow a player from game to game. networking.cpp needs the whole game, so it's read; the
// function it makes them with, NetIdentity_Make, is tried here.
static size_t CountIn(const std::string &text, const char *what)
{
	size_t count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

static void TestTheGameIdentities()
{
	puts("A fresh identity for each game: handshake B's, never the lasting one, never kept");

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

	std::string const net = ReadSource("3dc/networking.cpp");
	std::string const code = CodeOnly(net);
	Check(code.size() > 50000, "networking.cpp was found and read");
	Check(code.find("static NetIdentity hostGameIdentity;") != std::string::npos && code.find("static NetIdentity joinGameIdentity;") != std::string::npos,
		"the game has a game identity for a host and one for a joiner");
	Check(CountIn(code, "NetIdentity_Make(&hostGameIdentity)") == 1 && CountIn(code, "NetIdentity_Make(&joinGameIdentity)") == 1,
		"each made fresh, from the operating system's randomness, in one place");
	Check(code.find("RelayList_HostIdentity(hostGameIdentity.id);") != std::string::npos && code.find("RelayList_HostIdentity(runIdentity") == std::string::npos,
		"the games list carries the host's game identity, never its lasting one");
	Check(code.find("unused->Start(relayRegion, port, &hostGameIdentity, now)") != std::string::npos &&
		code.find("relayEndToEndJoiner.Start(region, port, hostId, &joinGameIdentity, started)") != std::string::npos,
		"handshake B proves the game identity, the host's to each joiner and the joiner's to its host");
	Check(code.find("&runIdentity, now)") == std::string::npos && code.find("&runIdentity, started)") == std::string::npos,
		"handshake B never proves the lasting identity");
	// Modified 2026-12-03 for the AvP port (the player ID with no file, version 118): handshake A's player keys are made fresh for each
	// handshake too, never the lasting identity, so they name nobody; the relay knows a player by the sealed PLAYER_ID instead. Made in one
	// place, and wiped as the session is forgotten, after the session that borrows them.
	std::string const relayForget = SourceSlice(net, "static void RelayV2Forget()\n{", "\n}\n", kSliceEndAfterTheStart, FailedSlice);
	size_t const sessionWiped = relayForget.find("relayV2Session.Wipe();");
	size_t const keysWiped = relayForget.find("NetIdentity_Free(&relayV2Identity);");
	Check(code.find("static NetIdentity relayV2Identity;") != std::string::npos && CountIn(code, "NetIdentity_Make(&relayV2Identity)") == 1 &&
		code.find("NetHandshakeAPlayer const me = { relayV2Identity.p384, relayV2Identity.statics, relayV2Identity.kemPrivate };") != std::string::npos &&
		code.find("NetHandshakeAPlayer const me = { runIdentity.") == std::string::npos,
		"handshake A's player keys are made fresh for each handshake, in one place, never the lasting identity");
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
			neverKept = neverKept && line.find("NetIdentityStore_") == std::string::npos && line.find("LogString") == std::string::npos &&
				line.find("Con_Print") == std::string::npos && line.find("Write") == std::string::npos && line.find("fopen") == std::string::npos;
		}

		lineStart = lineEnd == std::string::npos ? code.size() : lineEnd + 1;
	}

	Check(neverKept, "and neither ever reaches the disk or the log: no line that names them keeps, writes or prints anything");
}

// NO IDENTITY IS KEPT (added 2026-12-03 for the AvP port, version 118). A relay knows a player by an ID worked out from this PC and the
// line as it's sent (net_player_id.h), and handshake A's keys are made fresh for each handshake (TestTheGameIdentities), so nothing needs
// a lasting identity any more. So none is made, kept, sealed or read: networking.cpp holds none, the store keeps only the player's yeses,
// and the identity file's layout, its sealing, and the pages' way to it (net_identity_run.h) are gone. What isn't there can't be run,
// so the game's code is read for it.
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

	std::string const net = CodeOnly(ReadSource("3dc/networking.cpp"));
	Check(net.size() > 50000 && net.find("runIdentity") == std::string::npos && net.find("RelayIdentityReady") == std::string::npos &&
		net.find("NetIdentityStore_") == std::string::npos && net.find("net_identity_run.h") == std::string::npos,
		"networking.cpp makes, keeps and reads no lasting identity");
	Check(net.find("Net_KeptIdentityResult") == std::string::npos && net.find("Net_OurIdentity") == std::string::npos &&
		net.find("Net_MakeNewIdentity") == std::string::npos, "and offers the pages none, nor a way to make a new one");

	std::string const header = ReadSource("3dc/net_identity_store.h");
	std::string const store = CodeOnly(ReadSource("3dc/net_identity_store.cpp"));
	Check(header.size() > 1000 && store.size() > 3000 && header.find("NetIdentityStoreResult") == std::string::npos &&
		header.find("NetIdentityStore_LoadFrom") == std::string::npos && header.find("NetIdentityStore_KeepTo") == std::string::npos &&
		header.find("NetIdentityStore_MakeAndKeep") == std::string::npos && header.find("NetIdentityStore_FileName") == std::string::npos &&
		header.find("net_identity_file.h") == std::string::npos,
		"the store keeps only the player's yeses: no identity, and no identity's file");
	Check(store.find("CryptProtectData") == std::string::npos && store.find("CryptUnprotectData") == std::string::npos &&
		store.find("identity-v2") == std::string::npos, "so nothing is sealed, and no identity's file is named");

	std::string const identity = ReadSource("3dc/net_identity.h");
	Check(identity.size() > 3000 && identity.find("NetIdentity_FromKept") == std::string::npos &&
		identity.find("NetIdentity_ExportP384Private") == std::string::npos,
		"no identity is made from kept halves, and no private half is handed out to be kept");

	Check(!SourceIsThere("3dc/net_identity_run.h") && !SourceIsThere("3dc/net_identity_file.h") &&
		!SourceIsThere("tests/net_identity_file_test.cpp"), "the pages' way to the identity, the identity file's layout and its test are gone");
	std::string const project = ReadSource("win32/VS2026/AvP.vcxproj") + ReadSource("win32/VS2026/AvP.vcxproj.filters");
	Check(project.size() > 10000 && project.find("net_identity_run.h") == std::string::npos && project.find("net_identity_file.h") == std::string::npos,
		"and the game's project names neither");
	// The positive control: the same look finds files that are there, so a "gone" above isn't a look that sees nothing
	Check(SourceIsThere("3dc/net_identity_store.h") && SourceIsThere("3dc/net_player_id.h"), "while the yeses' store and the player ID are found");
}

int main()
{
	TestKeepAndRead();
	TestTheSealing();
	TestFilesThatCantBeUsed();
	TestHalvesFromAnother();
	TestReplacing();
	TestWhoseFile();
	TestTheSource();
	TestTheFileNames();
	TestTheKeptYeses();
	TestTheGameIdentities();
	TestNoIdentityIsKept();

	DeleteFileW(kTrustKept);
	DeleteFileW(kTrustLink);
	DeleteFileW(kKept);
	DeleteFileW(kMissing);
	DeleteFileW((std::wstring(kFolder) + L".new").c_str());
	RemoveDirectoryW(kFolder);
	DeleteFileW(kLink);

	if (checksFailed)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
