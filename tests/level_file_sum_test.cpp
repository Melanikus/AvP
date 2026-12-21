// The test of the log line that says which level file was loaded, and of the loader's reads that work it out. Written 2026-11-08 by
// Melanikus for the AvP port (#89).
//
// WHAT IT TESTS
//
// - level_file_sum.h on its own: which sizes a level file may be, the words of the line, with the sum the MD5 standard gives for
//   its own example, and the words for a file refused for its size.
// - sha256_stream.h on its own: the SHA-256 standard's answers, its input given in pieces of any size (added 2026-11-17 by Melanikus
//   for the AvP port); and the loader's SHA-256 of each file it loads is Windows' own SHA-256 of that file.
// - The game's real level loader (File_Chunk, in mishchnk.cpp), on real files this test writes in a folder of its own, which it makes
//   inside the folder it runs in and names by its own process number:
//   - a plain level and a packed level both load, and the size and sum each one gives are those of the file as it is on disk;
//   - a copy with one byte changed gives another sum;
//   - a file too short to hold a level's heading is refused, and so is a file larger than any level the game can use, even though
//     everything in it adds up; neither gives a size or a sum, and the log says why each was refused;
//   - a file with no level environment (REBENVDT) is refused, a level or a model alike, and the same model with one loads (added
//     2026-11-14 by Melanikus for the AvP port).
// - By reading the game's source: loading a level writes the line, once, after the level is in and before it's copied into the game,
//   naming the path it was loaded from; the loader reads the size as a 64-bit number, and every read it makes has to get all it asked
//   for and adds what it got to the sum; the custom maps list uses the loader's own largest size.
// - A model's name: a file that holds a hierarchy has to give its own name in its level environment, and one with none is refused; a
//   file with no hierarchy needs no name (added 2026-11-14 by Melanikus for the AvP port).
// - What a level sets aside: the memory a level's decals, lists of texture coordinates and texture names make the loader set aside
//   is held to 64 MB for the whole level, however many chunks it's spread over (added 2026-12-06 for the AvP port), with each shape's
//   place in the list that joins objects to their shapes (added 2026-12-12 for the AvP port, R-RIF-2 item 7).
//
// WHAT IT CAN'T SHOW: a file of 4 GB or more, whose size's lower 32 bits look small. Making one would fill the disk of the computer
// running the tests. The rule's own check below covers that size, and the source check shows the loader reads all 64 bits.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/level_file_sum_test.args, and the program gives back a non-zero result if any check
// failed. It needs no game files: it makes its own. tests/takeouts/level_file_sum_test.json proves each check can fail.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <exception>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "huffman.hpp"
#include "md5.h"
#include "sha256_stream.h"
#include "level_file_sum.h"

#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")   // Windows' own SHA-256, to hold sha256_stream.h to

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// ---- Stand-ins for the parts of the game the chunk code uses

// The loader opens its file through this. Here it's Windows' own CreateFile, as it is in the game (utilities.cpp), so the loader
// reads real files, with the same settings the game gives.
HANDLE avp_CreateFile(const char *name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE model)
{
	return CreateFileA(name, access, share, security, creation, flags, model);
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

// The memory code stops the game through these if the computer runs out of memory. Here that stops the test.
void avp_MessageBox(const char *message, int)
{
	puts(message);
}

void avp_exit(int code)
{
	exit(code);
}

// What the loader writes in the log as an error, kept so the test can read it
static std::vector<std::string> errorLines;

void LogErrorStringC(const char *line)
{
	errorLines.push_back(line ? line : "");
}

// The memory code tells the game's sounds about memory that's about to go. There are no sounds in this test.
void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// ---- Making level files

typedef std::vector<unsigned char> Bytes;

// The first count bytes of some text. Both ends of the range come from the one pointer: two copies of the same words in quotes needn't
// be the same place in memory, so a range from the start of one copy to the end of another can be any length, even running backwards.
// (The test's first run on GitHub stopped with "vector too long" that way.)
static Bytes BytesOf(const char *text, size_t count)
{
	return Bytes(text, text + count);
}

static void PutNumber(Bytes &out, unsigned int value)
{
	for (int i = 0; i < 4; i++)
	{
		out.push_back((unsigned char)(value >> (8 * i)));
	}
}

// A chunk: its 8-letter name, its size in bytes with this 12-byte heading included, then what it holds. A whole level file is one
// of these, named REBINFF2.
static Bytes MakeChunk(const char *name, const Bytes &body)
{
	Bytes out(name, name + 8);

	PutNumber(out, (unsigned int)(12 + body.size()));
	out.insert(out.end(), body.begin(), body.end());

	return out;
}

// Two parts of a file, one after the other
static Bytes Joined(const Bytes &first, const Bytes &second)
{
	Bytes out(first);

	out.insert(out.end(), second.begin(), second.end());

	return out;
}

// A level environment (REBENVDT) with nothing in it. Every file the game loads has to hold one.
static Bytes Environment()
{
	return MakeChunk("REBENVDT", Bytes());
}

// A model's level environment, which gives the file's own name (RIFFNAME: 5 letters and three 0s), as a model's has to
static Bytes ModelEnvironment()
{
	return MakeChunk("REBENVDT", MakeChunk("RIFFNAME", BytesOf("model\0\0", 8)));
}

// A model's one hierarchy, the smallest a model file can hold: its outermost chunk, with one section inside, whose only chunk is
// its name (a count of 0 extra numbers, then the 7 letters and their 0). A section with no animations is left out when the model is
// built, so it needs nothing more to load.
static Bytes OneHierarchy()
{
	Bytes name;

	PutNumber(name, 0);
	Bytes const letters = BytesOf("section", 8);
	name.insert(name.end(), letters.begin(), letters.end());

	return MakeChunk("OBJCHIER", MakeChunk("OBJCHIER", MakeChunk("OBJHIERD", name)));
}

// The level, packed the way the game packs its levels, as one file: the package and what follows it
static Bytes Packed(const Bytes &level)
{
	Bytes copy(level);
	HuffmanPackage *const package = HuffmanCompression(copy.data(), (int)copy.size());
	unsigned char const *const start = (unsigned char const *)package;
	Bytes out(start, start + sizeof(HuffmanPackage) + package->CompressedDataSize);

	free(package);

	return out;
}

static void Write(const std::string &name, const Bytes &data)
{
	FILE *const file = fopen(name.c_str(), "wb");

	if (!file || fwrite(data.data(), 1, data.size(), file) != data.size())
	{
		printf("  FAILED  the test couldn't write %s\n", name.c_str());
		exit(1);
	}

	fclose(file);
}

// A level file of the given size that adds up: its heading, then one chunk of a kind the game doesn't know, which it keeps as plain
// bytes, filling the rest. Only the two headings are written. Then the file is made longer, and Windows fills what's added with zeros.
static void WriteLongLevel(const std::string &name, unsigned int size)
{
	Bytes start = BytesOf("REBINFF2", 8);

	PutNumber(start, size);
	Bytes const partName = BytesOf("LONGPART", 8);
	start.insert(start.end(), partName.begin(), partName.end());
	PutNumber(start, size - 12);

	FILE *const file = fopen(name.c_str(), "wb");

	if (!file || fwrite(start.data(), 1, start.size(), file) != start.size() || _fseeki64(file, (long long)size - 1, SEEK_SET) != 0 ||
		fputc(0, file) == EOF)
	{
		printf("  FAILED  the test couldn't write %s\n", name.c_str());
		exit(1);
	}

	fclose(file);
}

// ---- Sums

struct Sum
{
	unsigned char md5[16];
};

static Sum SumOf(const Bytes &bytes)
{
	Sum sum;
	MD5Context context;

	MD5Init(&context);
	MD5Update(&context, bytes.data(), (unsigned int)bytes.size());
	MD5Final(sum.md5, &context);

	return sum;
}

static bool Same(const unsigned char a[16], const Sum &b)
{
	return memcmp(a, b.md5, 16) == 0;
}

// SHA-256 of some bytes by Windows' own CNG, a second implementation the loader's (sha256_stream.h) is held to. All zeros if CNG failed,
// which no loaded file's sum equals.
struct Sha256
{
	unsigned char sum[32];
};

static Sha256 Sha256ByWindows(const Bytes &bytes)
{
	Sha256 out = {};
	BCRYPT_ALG_HANDLE algorithm = NULL;

	if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0)
	{
		BCRYPT_HASH_HANDLE hash = NULL;
		bool made = false;

		if (BCryptCreateHash(algorithm, &hash, NULL, 0, NULL, 0, 0) == 0)
		{
			made = BCryptHashData(hash, (PUCHAR)bytes.data(), (ULONG)bytes.size(), 0) == 0 && BCryptFinishHash(hash, out.sum, sizeof(out.sum), 0) == 0;
			BCryptDestroyHash(hash);
		}

		if (!made)
		{
			memset(out.sum, 0, sizeof(out.sum));
		}

		BCryptCloseAlgorithmProvider(algorithm, 0);
	}

	return out;
}

static bool SameSha256(const unsigned char a[32], const Sha256 &b)
{
	static const unsigned char none[32] = {};
	return memcmp(b.sum, none, 32) != 0 && memcmp(a, b.sum, 32) == 0;
}

// sha256_stream.h on some text, fed in pieces of the given size, written as hex
static std::string StreamSha256(const std::string &text, size_t piece)
{
	static const char kHex[] = "0123456789abcdef";
	Sha256Stream stream;
	unsigned char sum[32];
	std::string hex;

	Sha256_Start(&stream);

	for (size_t at = 0; at < text.size(); at += piece)
	{
		Sha256_Add(&stream, text.data() + at, text.size() - at < piece ? text.size() - at : piece);
	}

	Sha256_Finish(&stream, sum);

	for (int i = 0; i < 32; i++)
	{
		hex += kHex[sum[i] >> 4];
		hex += kHex[sum[i] & 15];
	}

	return hex;
}

// Loads a file through the game's loader, as load_rif does, and gives back whether it loaded, and the size and sum it worked out
static bool Loads(const std::string &path, LevelFileSum *sum)
{
	File_Chunk *const file = new File_Chunk(path.c_str());
	bool const loaded = file->error_code == 0;

	*sum = file->file_sum;
	delete file;

	return loaded;
}

// ---- Reading the game's source

static std::string ReadWholeFile(const std::string &name)
{
	std::ifstream file(name.c_str(), std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

static bool Has(const std::string &text, const char *what)
{
	return text.find(what) != std::string::npos;
}

static int Count(const std::string &text, const char *what)
{
	int count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

// Does first come before second in text, with both there?
static bool ComesBefore(const std::string &text, const char *first, const char *second)
{
	size_t const a = text.find(first);
	size_t const b = a == std::string::npos ? std::string::npos : text.find(second, a);
	return a != std::string::npos && b != std::string::npos;
}

// The part of text from start up to end, or nothing if either isn't there
static std::string Between(const std::string &text, const char *start, const char *end)
{
	size_t const a = text.find(start);
	size_t const b = a == std::string::npos ? std::string::npos : text.find(end, a);
	return (a == std::string::npos || b == std::string::npos) ? std::string() : text.substr(a, b - a);
}

// ---- The tests

// sha256_stream.h gives the SHA-256 standard's own answers (FIPS 180-2 appendix B and its examples), however its input is cut into pieces
static void TestTheSha256()
{
	Check(StreamSha256("abc", 1) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of \"abc\" is the standard's");
	Check(StreamSha256("", 1) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "and of nothing");
	Check(StreamSha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 7) ==
		"248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "and of the standard's 56 letters, given 7 at a time");
	Check(StreamSha256(std::string(1000000, 'a'), 997) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
		"and of a million a's, given 997 at a time");
	Check(StreamSha256(std::string(1000000, 'a'), 1000000) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "or all at once");
}

static void TestTheRule()
{
	printf("The sizes a level file may be, and the line:\n");

	Check(!LevelFile_SizeIsUsable(11), "a file one byte shorter than a level's heading may not be read as a level");
	Check(LevelFile_SizeIsUsable(12), "a file just as long as the heading may");
	Check(LevelFile_SizeIsUsable(32LL << 20), "and so may one of 32 MB, the most a level may be");
	Check(!LevelFile_SizeIsUsable((32LL << 20) + 1), "but not one byte more");
	Check(!LevelFile_SizeIsUsable((4LL << 30) + 12), "nor a file of 4 GB and 12 bytes, though the lower 32 bits of its size say 12");
	Check(!LevelFile_SizeIsUsable(-1), "nor a size that couldn't be found");

	// The MD5 standard's own example (RFC 1321, appendix A.5): the sum of the three letters "abc"
	LevelFileSum abc;
	abc.bytes = 3;
	memcpy(abc.md5, SumOf(BytesOf("abc", 3)).md5, 16);
	Check(LevelFileSum_Line("avp_rifs/Test.rif", abc) == "level: avp_rifs/Test.rif is 3 bytes, MD5 900150983cd24fb0d6963f7d28e17f72",
		"the line names the file, its size and its sum, written as md5sum writes a sum");

	LevelFileSum most;
	most.bytes = 4294967295u;
	memset(most.md5, 0xff, 16);
	Check(LevelFileSum_Line("x", most) == "level: x is 4294967295 bytes, MD5 ffffffffffffffffffffffffffffffff",
		"the largest size there is, and the highest digits, are written in full");

	LevelFileSum const none = LevelFileSum();
	Check(LevelFileSum_Line("x", none) == "level: x is 0 bytes, MD5 00000000000000000000000000000000", "a sum never worked out is all zeros");

	Check(LevelFile_SizeRefusalLine("x", 11) == "level: x can't be read: it's 11 bytes, too short to be a level file", "a file too short is refused in words that say so");
	Check(LevelFile_SizeRefusalLine("x", (4LL << 30) + 12) == "level: x can't be read: it's 4294967308 bytes, larger than any level the game can use",
		"and so is a file too large, with its whole size");
	Check(LevelFile_SizeRefusalLine("x", -1) == "level: x can't be read: its size can't be found", "and a file whose size can't be found");
}

static void TestTheLoader(const std::string &folder)
{
	printf("The game's level loader, on real files:\n");

	// The last chunk is the one the test's own bytes are in, so that changing the file's last byte changes one of them
	Bytes const level = MakeChunk("REBINFF2", Joined(Environment(), MakeChunk("SUMTESTS", Bytes(40, 'x'))));
	Bytes changed = level;
	changed.back() = 'y';
	Bytes const packed = Packed(level);
	printf("  (the level is packed: %u bytes)\n", (unsigned int)packed.size());
	Bytes const tooShort = BytesOf("REBINFF2abc", 11);
	Bytes const noEnvironment = MakeChunk("REBINFF2", MakeChunk("SUMTESTS", Bytes(40, 'x')));
	Bytes const model = MakeChunk("REBINFF2", Joined(ModelEnvironment(), OneHierarchy()));
	Bytes const modelNoEnvironment = MakeChunk("REBINFF2", OneHierarchy());

	std::string const plainFile = folder + "Plain.rif";
	std::string const changedFile = folder + "Changed.rif";
	std::string const packedFile = folder + "Packed.rif";
	std::string const shortFile = folder + "Short.rif";
	std::string const longFile = folder + "Long.rif";
	std::string const noEnvironmentFile = folder + "NoEnvironment.rif";
	std::string const modelFile = folder + "Model.rif";
	std::string const modelNoEnvironmentFile = folder + "ModelNoEnvironment.rif";

	Write(plainFile, level);
	Write(changedFile, changed);
	Write(packedFile, packed);
	Write(shortFile, tooShort);
	WriteLongLevel(longFile, (unsigned int)kLevelFileMostBytes + 1);
	Write(noEnvironmentFile, noEnvironment);
	Write(modelFile, model);
	Write(modelNoEnvironmentFile, modelNoEnvironment);
	printf("  (the test's files are written, in %s)\n", folder.c_str());

	LevelFileSum got;

	Check(Loads(plainFile, &got), "a plain level loads");
	Check(got.bytes == level.size() && Same(got.md5, SumOf(level)), "and its size and sum are those of the file");
	Check(SameSha256(got.sha256, Sha256ByWindows(level)), "and its SHA-256 is the file's, as Windows' own SHA-256 gives it");

	Check(Loads(changedFile, &got), "a copy with its last byte changed loads");
	Check(got.bytes == changed.size() && Same(got.md5, SumOf(changed)) && !Same(got.md5, SumOf(level)), "and its sum is its own, not the first file's");
	Check(SameSha256(got.sha256, Sha256ByWindows(changed)) && !SameSha256(got.sha256, Sha256ByWindows(level)), "and so is its SHA-256");

	Check(Loads(packedFile, &got), "a packed level loads");
	Check(got.bytes == packed.size() && Same(got.md5, SumOf(packed)), "and its size and sum are those of the file as it is on disk, still packed");
	Check(SameSha256(got.sha256, Sha256ByWindows(packed)), "and its SHA-256 too, of the file still packed");

	Check(errorLines.empty(), "none of those writes an error in the log");

	got.bytes = 1;
	Check(!Loads(shortFile, &got) && got.bytes == 0, "a file too short to hold a level's heading is refused, and has no size or sum");
	Check(errorLines.size() == 1 && errorLines.back() == LevelFile_SizeRefusalLine(shortFile.c_str(), 11), "and the log says why, naming the file");

	got.bytes = 1;
	Check(!Loads(longFile, &got), "a file one byte larger than any level the game can use is refused, though everything in it adds up");
	Check(got.bytes == 0, "and none of it was read: it has no size or sum");
	Check(errorLines.size() == 2 && errorLines.back() == LevelFile_SizeRefusalLine(longFile.c_str(), kLevelFileMostBytes + 1), "and the log says why");

	got.bytes = 1;
	Check(!Loads(folder + "Missing.rif", &got) && got.bytes == 0, "a file that isn't there is refused, and has no size or sum");

	// Every file the game loads has to hold a level environment. A level and a model go through this same loader (load_rif and
	// load_rif_non_env), so the rule is the same for both. The model that loads shows the refusal is for the missing environment alone.
	Check(!Loads(noEnvironmentFile, &got), "a level file with no level environment is refused");
	Check(Loads(modelFile, &got), "a model file with a hierarchy and a level environment loads");
	Check(!Loads(modelNoEnvironmentFile, &got), "and the same model with no level environment is refused, as a level would be");

	remove(plainFile.c_str());
	remove(changedFile.c_str());
	remove(packedFile.c_str());
	remove(shortFile.c_str());
	remove(longFile.c_str());
	remove(noEnvironmentFile.c_str());
	remove(modelFile.c_str());
	remove(modelNoEnvironmentFile.c_str());
}

// A packed level may unpack to no more than a level file may be (level_file_sum.h, LevelFile_SizeIsUsable): the package says how much it
// unpacks to, and the unpacker alone would let that be eight times its packed data, about 256 MB for a file of 32 MB. A level of
// zeros packs small, so a file of a few MB can say it unpacks to more than 32 MB and still add up. Added 2026-12-06 for the AvP port.
static void TestTheUnpackedSize(const std::string &folder)
{
	printf("What a packed level unpacks to:\n");

	// A whole level of exactly this many bytes unpacked: its heading, a level environment, and one chunk of a kind the game doesn't
	// know, which it keeps as plain bytes, filling the rest with zeros
	auto const levelOf = [](long long bytes)
	{
		Bytes const environment = Environment();

		return MakeChunk("REBINFF2", Joined(environment, MakeChunk("LONGPART", Bytes((size_t)(bytes - 24 - (long long)environment.size()), 0))));
	};

	Bytes const most = Packed(levelOf(kLevelFileMostBytes));
	Bytes const past = Packed(levelOf(kLevelFileMostBytes + 1));
	Bytes const tiny = Packed(BytesOf("REBIN", 5));

	printf("  (packed: %u bytes for the most a level may be, %u for one byte more)\n", (unsigned int)most.size(), (unsigned int)past.size());
	Check(LevelFile_SizeIsUsable((long long)past.size()), "the file that unpacks to one byte more is itself small enough to be read as a level");

	std::string const mostFile = folder + "UnpacksToTheMost.rif";
	std::string const pastFile = folder + "UnpacksPastTheMost.rif";
	std::string const tinyFile = folder + "UnpacksToFive.rif";

	Write(mostFile, most);
	Write(pastFile, past);
	Write(tinyFile, tiny);

	LevelFileSum got;
	size_t const linesBefore = errorLines.size();

	Check(Loads(mostFile, &got), "a packed level that unpacks to the most a level may be, 32 MB, loads");
	Check(errorLines.size() == linesBefore, "and writes no error in the log");

	got.bytes = 1;
	Check(!Loads(pastFile, &got) && got.bytes == 0, "one that unpacks to one byte more is refused, though everything in it adds up, and has no size or sum");
	Check(errorLines.size() == linesBefore + 1 && errorLines.back() == "level: " + pastFile + " can't be read: it unpacks to 33554433 bytes, larger than any level the game can use",
		"and the log says why, naming the file and what it would unpack to");

	got.bytes = 1;
	Check(!Loads(tinyFile, &got) && got.bytes == 0, "one that unpacks to 5 bytes, less than a level's heading, is refused");
	Check(errorLines.size() == linesBefore + 2 && errorLines.back() == "level: " + tinyFile + " can't be read: it unpacks to 5 bytes, too short to be a level",
		"and the log says why");

	remove(mostFile.c_str());
	remove(pastFile.c_str());
	remove(tinyFile.c_str());
}

// WHAT ONE LEVEL MAY SET ASIDE (chunk.hpp, SetAsideForTheLevel). Three kinds of chunk make lists whose sizes the file gives, and each
// takes more memory than the file does: a decal 1 byte long in the file is kept as a whole decal of 60 bytes (AVPDECAL), a list of
// texture coordinates with no corners takes 4 bytes in the file and 36 in memory (SHPUVCRD), and each texture name, even an empty one,
// is a block of memory of its own (SHPTEXFN). A level can hold any number of these chunks, so a limit on each chunk wouldn't hold the
// level: what they all set aside is held to 64 MB for the level. The most any of the game's own levels sets aside is 1,217,592 bytes
// (Vaults, measured 2026-12-06). Added 2026-12-06 for the AvP port.
static void TestWhatALevelSetsAside(const std::string &folder)
{
	printf("What a level sets aside for its lists:\n");

	long long const most = 64LL << 20;

	// A decal chunk of count decals, each 1 byte long in the file, which the chunk keeps as 60 bytes each
	auto const decals = [](long long count)
	{
		Bytes body;

		PutNumber(body, (unsigned int)count);
		PutNumber(body, 1);
		body.resize(body.size() + (size_t)count, 0);

		return MakeChunk("AVPDECAL", body);
	};

	// A shape's chunk of count lists of texture coordinates, each with no corners: only its count of 0, 4 bytes
	auto const lists = [](long long count)
	{
		Bytes body;

		PutNumber(body, (unsigned int)count);
		body.resize(body.size() + 4 * (size_t)count, 0);

		return MakeChunk("SHPUVCRD", body);
	};

	// A shape's chunk of count texture names, each empty: only the zero that ends it, 1 byte
	auto const names = [](long long count)
	{
		Bytes body;

		PutNumber(body, (unsigned int)count);
		body.resize(body.size() + (size_t)count, 0);

		return MakeChunk("SHPTEXFN", body);
	};

	// A shape the loader takes, holding these chunks: first its heading (SHPHEAD1), 68 bytes of zeros, which make it shape number 0,
	// with no points and no polygons
	auto const shape = [](const Bytes &holds)
	{
		return MakeChunk("REBSHAPE", Joined(MakeChunk("SHPHEAD1", Bytes(68, 0)), holds));
	};

	// Writes a level of these chunks after its level environment, loads it, and deletes it. Gives back whether it loaded, and keeps the
	// lines it added to the log.
	std::vector<std::string> lines;

	auto const load = [&folder, &lines](const Bytes &chunks)
	{
		std::string const file = folder + "SetsAside.rif";
		size_t const linesBefore = errorLines.size();
		LevelFileSum got;

		Write(file, MakeChunk("REBINFF2", Joined(Environment(), chunks)));

		bool const loaded = Loads(file, &got);

		remove(file.c_str());
		lines.assign(errorLines.begin() + linesBefore, errorLines.end());

		return loaded;
	};

	// The one line the log gets when what of the level needs bytes, and had were set aside for the level already
	auto const refusedOnce = [&lines, most](const char *what, long long bytes, long long had)
	{
		std::string const line = std::string("level: ") + what + " need " + std::to_string(bytes) + " bytes of memory, which with the " +
		                         std::to_string(had) + " already set aside for the level is more than the " + std::to_string(most) +
		                         " one level may have, so the level is refused";

		return lines.size() == 1 && lines[0] == line;
	};

	long long const mostDecals = most / 60;
	long long const mostLists = most / 36;

	// A shape also takes a place in the list that joins objects to their shapes, counted when the list is made, after the shape's own
	// lists (mishchnk.cpp): 8 bytes in the game, which is 32-bit. So a level of one shape loads 8 bytes short of 64 MB at most. (Added
	// 2026-12-12 for the AvP port, R-RIF-2 item 7.)
	long long const joinPlace = (long long)sizeof(std::pair<int, void *>);
	long long const mostListsWithJoin = (most - joinPlace) / 36;

	Check(load(decals(mostDecals)) && lines.empty(), "a level whose decals take 67,108,860 bytes, the most whole decals in 64 MB, loads");
	Check(load(decals(mostDecals)) && lines.empty(), "and so does the next level the same, so what's set aside is counted for each level");
	Check(!load(decals(mostDecals + 1)) && refusedOnce("an AVPDECAL chunk's decals", (mostDecals + 1) * 60, 0),
	      "one decal more is refused, and the log says why, once");
	Check(!load(Joined(Joined(decals(600000), decals(600000)), decals(600000))) &&
	      refusedOnce("an AVPDECAL chunk's decals", 36000000, 36000000),
	      "three decal chunks of 36,000,000 bytes each, each one less than 64 MB, are refused together at the second, said once");

	Check(load(shape(lists(mostListsWithJoin))) && lines.empty(),
	      "a shape whose lists of texture coordinates take 67,108,824 bytes, with 8 for its place in the join list, loads");
	Check(!load(shape(lists(mostLists))) && refusedOnce("the list that joins objects to their shapes", joinPlace, mostLists * 36),
	      "lists of 67,108,860 bytes leave no room for its 8: refused as the join list is made, and the log says why, once");
	Check(!load(shape(lists(mostLists + 1))) && refusedOnce("a SHPUVCRD chunk's lists of texture coordinates", (mostLists + 1) * 36, 0),
	      "one list more is refused, and the log says why, once");

	// Each name costs a place in the shape's list of names (4 bytes in the game, which is 32-bit), then its own block: its 1 byte, and
	// 16 for what the memory system keeps with every block. With one name more than 64 MB has room for, the list and all but the last
	// name come to exactly 64 MB.
	long long const place = (long long)sizeof(char *);
	long long const mostNames = most / (place + 17);
	long long const listOfOneMore = place * (mostNames + 1);
	long long const mostNamesWithJoin = (most - joinPlace) / (place + 17);

	Check(load(shape(names(mostNamesWithJoin))) && lines.empty(),
	      "a shape whose texture names take 67,108,839 bytes, with 8 for its place in the join list, loads");
	Check(!load(shape(names(mostNames + 1))) && refusedOnce("a SHPTEXFN chunk's texture names", 17, listOfOneMore + 17 * ((most - listOfOneMore) / 17)),
	      "one name more is refused at its last name, when exactly 64 MB is set aside, and the log says why, once");

	Check(!load(Joined(decals(mostDecals), shape(lists(1)))) && refusedOnce("a SHPUVCRD chunk's lists of texture coordinates", 36, mostDecals * 60),
	      "decals and lists of texture coordinates are counted together");
	// What leaves room for the LIST of one name (its place, 4 bytes in the 32-bit game and 8 in the 64-bit one) but not for its block (17 more): lists of 36 bytes each, and when 36 alone
	// cannot leave a room of that size (in the 64-bit game it leaves 40, or 4 + 36), a few decals of 60 with them. Room is `most` less what they take; it has to be from the place to the
	// place + 16. In the 32-bit game it is lists alone, 4 bytes of room, as this row always was; in the 64-bit one a list less and a decal gives 16. (found by the 64-bit sanitizer run, 2026-12-21)
	long long fillLists = -1, fillDecals = -1;
	for (long long d = 0; d <= 2 && fillLists < 0; d++)
	{
		long long const l = (most - 60 * d - place) / 36;
		long long const room = most - 36 * l - 60 * d;

		if (l > 0 && room >= place && room < place + 17)
		{
			fillLists = l;
			fillDecals = d;
		}
	}

	Check(fillLists > 0, "there is a mix of lists and decals that leaves room for the list of one name and not for its name");
	Check(!load(fillDecals ? Joined(decals(fillDecals), shape(Joined(lists(fillLists), names(1)))) : shape(Joined(lists(fillLists), names(1)))) &&
	      refusedOnce("a SHPTEXFN chunk's texture names", 17, fillLists * 36 + fillDecals * 60 + place),
	      "and so are lists of texture coordinates and texture names: the list of one name fits, its name doesn't");
}

// A file that holds a hierarchy is a model, and has to give its own name in its level environment (RIFFNAME), as all 18 of the game's
// own models do. A file with no hierarchy needs none. Added 2026-11-14 by Melanikus for the AvP port.
static void TestAModelGivesItsName(const std::string &folder)
{
	printf("A model's name:\n");

	// A model's one hierarchy, the smallest a model file can hold: its outermost chunk, with one section inside, whose only chunk is
	// its name (a count of 0 extra numbers, then the 7 letters and their 0). A section with no animations is left out when the model is
	// built, so it needs nothing more to load.
	Bytes sectionName;
	PutNumber(sectionName, 0);
	Bytes const letters = BytesOf("section", 8);
	sectionName.insert(sectionName.end(), letters.begin(), letters.end());
	Bytes const hierarchy = MakeChunk("OBJCHIER", MakeChunk("OBJCHIER", MakeChunk("OBJHIERD", sectionName)));

	// A level environment that gives the file's name (5 letters and three 0s), and one that gives none
	Bytes const named = MakeChunk("REBENVDT", MakeChunk("RIFFNAME", BytesOf("model\0\0", 8)));
	Bytes const unnamed = MakeChunk("REBENVDT", Bytes());

	// A whole file: its heading, then these two parts, one after the other
	auto const wholeFile = [](const Bytes &first, const Bytes &second)
	{
		Bytes inside(first);
		inside.insert(inside.end(), second.begin(), second.end());
		return MakeChunk("REBINFF2", inside);
	};

	std::string const namedFile = folder + "NamedModel.rif";
	std::string const unnamedFile = folder + "UnnamedModel.rif";
	std::string const levelFile = folder + "UnnamedLevel.rif";

	Write(namedFile, wholeFile(named, hierarchy));
	Write(unnamedFile, wholeFile(unnamed, hierarchy));
	Write(levelFile, wholeFile(unnamed, MakeChunk("SUMTESTS", Bytes(40, 'x'))));

	LevelFileSum got;

	Check(Loads(namedFile, &got), "a model that gives its name loads");
	Check(!Loads(unnamedFile, &got), "the same model with no name is refused");
	Check(Loads(levelFile, &got), "and a file with no hierarchy loads with no name");

	remove(namedFile.c_str());
	remove(unnamedFile.c_str());
	remove(levelFile.c_str());
}

static void TestTheGameUsesIt()
{
	printf("Where the game uses it, by reading:\n");

	std::string const system = ReadWholeFile("avpx/game/levels/system.cpp");
	// every level comes through LoadTheLevel with the loader it is given: the game's LoadRifFile with avp_load_rif, the editor's TryLoadRifFile with avp_try_load_rif
	std::string const loading = Between(system, "static bool LoadTheLevel(RIFFHANDLE (*load)(const char *))", "textureRelief.LogWhatIsHeld();");
	char const *const line = "LogString(LevelFileSum_Line(file_and_path, avp_rif_file_sum(env_rif)));";

	Check(ComesBefore(loading, "env_rif = load((const char*)&file_and_path[0]);", "return false;") && ComesBefore(loading, "return false;", line) &&
		ComesBefore(loading, line, "copy_rif_data(env_rif, CCF_ENVIRONMENT") && Has(system, "if (!LoadTheLevel(avp_load_rif))"),
		"a level that loads says which file it was, by the path it was loaded from, before it's copied into the game");
	Check(Count(system, "LevelFileSum_Line(") == 1, "once for each level");

	std::string const handleSum = Between(ReadWholeFile("avpx/game/levels/projload.cpp"), "LevelFileSum avp_rif_file_sum(RIFFHANDLE h)", "RIFFHANDLE avp_load_rif_non_env(");
	Check(Has(handleSum, "if (h == INVALID_RIFFHANDLE || !h->fc)") && Has(handleSum, "return h->fc->file_sum;"),
		"the sum a level's handle gives is that of the file its loader read");

	std::string const loader = Between(ReadWholeFile("avpx/engine/files/mishchnk.cpp"), "File_Chunk::File_Chunk(const char * file_name)", "File_Chunk::File_Chunk()");
	Check(Has(loader, "long long const bytes_on_disk = GetFileSizeEx(rif_file, &size_on_disk) ? size_on_disk.QuadPart : -1;") &&
		Has(loader, "if (!LevelFile_SizeIsUsable(bytes_on_disk))") && Has(loader, "file_size = (DWORD)bytes_on_disk;") && !Has(loader, "GetFileSize("),
		"the loader reads the file's size as a 64-bit number, and checks it before using it");
	Check(Count(loader, "ReadFile(") == 4 && Count(loader, ", &bytes_read, 0) || bytes_read != ") == 4,
		"each of the loader's four reads has to get every byte it asked for");
	Check(Count(loader, "MD5Update(&sum_so_far, ") == 4, "and each one adds what it read to the sum");
	Check(Count(loader, "Sha256_Add(&sha256_so_far, ") == 4 && Has(loader, "Sha256_Finish(&sha256_so_far, file_sum.sha256);"),
		"and to the SHA-256, which is finished with the MD5");

	std::string const loaders = ReadWholeFile("avpx/engine/files/chunk_load.cpp");
	// the level's: load_rif reads through try_load_rif (the editor's, which shows nothing on a refusal), and only that one makes the file's chunk
	std::string const levelLoad = Between(loaders, "RIFFHANDLE load_rif(const char *fname)", "RIFFHANDLE load_rif_non_env(");

	Check(Count(Between(loaders, "RIFFHANDLE try_load_rif(const char *fname)", "RIFFHANDLE load_rif(const char *fname)"), "new File_Chunk(fname);") == 1 &&
		Has(levelLoad, "RIFFHANDLE const h = try_load_rif(fname);") && Count(levelLoad, "File_Chunk") == 0 &&
		Count(Between(loaders, "RIFFHANDLE load_rif_non_env(const char *fname)", "void undo_rif_load("), "new File_Chunk(fname);") == 1,
		"a level's loader and a model's both read their file through that loader, so a model with no level environment is refused too");

	std::string const customMaps = ReadWholeFile("avpx/game/levels/custom_maps.cpp");
	Check(Has(customMaps, "static const long long kCustomMapMostFileBytes = kLevelFileMostBytes;"),
		"the custom maps list never lists a file larger than the loader reads");
}

// Two ways a program can be stopped with no word of why, both with Windows' code 0xC0000409: an exception nobody catches (the C++
// library then calls abort), and a C library function given an argument it can't take. Each of these says which it was, and what, then
// ends the test as failed.
static void SayAnExceptionStoppedIt()
{
	std::string what = "one that isn't a standard exception";

	try
	{
		std::exception_ptr const thrown = std::current_exception();

		if (thrown)
		{
			std::rethrow_exception(thrown);
		}

		what = "none: something called std::terminate";
	}
	catch (const std::exception &e)
	{
		what = e.what();
	}
	catch (...)
	{
	}

	printf("  FAILED  the test was stopped by an exception nobody caught: %s\n", what.c_str());
	_exit(1);
}

static void SayABadArgumentStoppedIt(const wchar_t *, const wchar_t *, const wchar_t *, unsigned int, uintptr_t)
{
	printf("  FAILED  the test was stopped because a C library function was given an argument it can't take\n");
	_exit(1);
}

// The folder for this run's files, ending in a backslash. It's inside the folder the test runs in, and named by nothing but this program's
// number, as level_log_test's is: no setting from outside, and nothing the program was started with, can point it anywhere else. So every
// file the test writes, reads and deletes is a name it built itself, inside a folder it made itself.
static std::string TestFolder()
{
	return "level_file_sum_test_files_" + std::to_string(GetCurrentProcessId()) + "\\";
}

int main()
{
	// Every line goes out as soon as it's printed. The checks' output goes through a pipe, which would otherwise hold it back and lose it
	// if the program were stopped by a crash, so the last line shown is always the last step reached.
	setvbuf(stdout, NULL, _IONBF, 0);
	std::set_terminate(SayAnExceptionStoppedIt);
	_set_invalid_parameter_handler(SayABadArgumentStoppedIt);

	std::string const folder = TestFolder();

	if (!CreateDirectoryA(folder.c_str(), NULL))
	{
		printf("  FAILED  the test couldn't make its own folder %s (a folder of that name may be left from an earlier run)\n", folder.c_str());
		return 1;
	}

	TestTheRule();
	TestTheSha256();
	TestTheLoader(folder);
	TestTheUnpackedSize(folder);
	TestWhatALevelSetsAside(folder);
	TestAModelGivesItsName(folder);
	TestTheGameUsesIt();

	RemoveDirectoryA(folder.c_str());

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
