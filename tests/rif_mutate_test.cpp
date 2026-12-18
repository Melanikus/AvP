// A test of rif_mutate, the tool that makes broken copies of a level file for #229 (tools/rif_mutate/rif_mutate.h). Written 2026-11-27 by
// Melanikus (Drake) for the AvP port.
//
// WHAT IT TESTS, on small levels it makes itself, plain and packed with the game's own Huffman code:
//  1. the tool's list of chunks that hold chunks is exactly the game's: every class it registers that is a Chunk_With_Children (read from
//     the game's source, as the tool can't be);
//  2. a level is read into its tree, packed or not, and one that isn't a level, or is broken, is refused with why;
//  3. the changes are the same for the same seed, one chunk of each kind, with every name a custom map may have (custom_map_name.h), each
//     starting with the seed level's name, none twice;
//  4. each copy has exactly its one change: a size or a number in its 4 bytes, a name's end gone; a chunk dropped, doubled, swapped or
//     moved with every size above it made right, so the copy still reads as a tree; a packed copy unpacks to the same bytes as the plain
//     one; the package's own fields changed where asked;
//  5. a change that names chunks the level doesn't have is refused, never made;
//  6. a chunk's name a map's name can't hold (a tab, a line end) leaves the list one line a copy, and gives no two copies one name.
// It runs the tool's header, not its program. Stock levels are broken by the program itself, and read by rif_load (tools/rif_mutate/README.md).
//
// HOW IT RUNS: tests/build.ps1 compiles this file and avpx/engine/files/huffman.cpp with the settings in tests/rif_mutate_test.args; the game's custom
// map name rule comes in with its header (custom_map_name.h, header-only). /FC makes __FILE__ this file's whole path, which is how the game's
// source is found for part 1.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <windows.h>

#include "rif_mutate.h"

extern "C" void *AllocMem(size_t size)
{
	return malloc(size);
}

static int checks = 0;
static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	checks++;
	printf("%s: %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

typedef std::vector<uint8_t> Bytes;

static void PutInt(Bytes *to, int32_t value)
{
	uint8_t b[4];
	memcpy(b, &value, 4);
	to->insert(to->end(), b, b + 4);
}

// A chunk: its 8-letter name, its size (12 and what it holds) and what it holds
static Bytes Chunk(char const *id, Bytes const &holds)
{
	Bytes out(id, id + 8);
	PutInt(&out, (int32_t)(12 + holds.size()));
	out.insert(out.end(), holds.begin(), holds.end());
	return out;
}

static Bytes Join(std::vector<Bytes> const &parts)
{
	Bytes out;

	for (Bytes const &one : parts)
	{
		out.insert(out.end(), one.begin(), one.end());
	}

	return out;
}

static Bytes Numbers(std::vector<int32_t> const &values)
{
	Bytes out;

	for (int32_t const v : values)
	{
		PutInt(&out, v);
	}

	return out;
}

// A small level: its name, an environment holding two settings, an object holding a header and an empty module data, and an empty list of
// special objects
static Bytes MakeLevel()
{
	Bytes name = { 'T', 'e', 's', 't', 'L', 'e', 'v', 'e', 'l', 0, 0, 0 };
	return Chunk("REBINFF2", Join({
		Chunk("RIFFNAME", name),
		Chunk("REBENVDT", Join({ Chunk("ENVSDSCL", Numbers({ 0, 1072693248 })), Chunk("GLOGENDC", Numbers({ 0, 25, 4, 2, 60, 0, 0 })) })),
		Chunk("RBOBJECT", Join({ Chunk("OBJHEAD1", Numbers({ 1, 2, 3, 4, 5, 6, 7, 8 })), Chunk("MODULEDT", Bytes()) })),
		Chunk("SPECLOBJ", Bytes()),
	}));
}

static Bytes Packed(Bytes const &plain)
{
	Bytes out;
	RifMutate_Pack(plain, &out);
	return out;
}

static int CountOf(RifMutateLevel const &level, char const *id)
{
	int n = 0;

	for (RifMutateChunk const &c : level.chunks)
	{
		n += memcmp(c.id, id, 8) == 0 ? 1 : 0;
	}

	return n;
}

static int FirstOf(RifMutateLevel const &level, char const *id)
{
	for (size_t i = 0; i < level.chunks.size(); i++)
	{
		if (memcmp(level.chunks[i].id, id, 8) == 0)
		{
			return (int)i;
		}
	}

	return -1;
}

// ---- 1. the list of chunks that hold chunks is the game's

static std::string RepositoryRoot()
{
	std::string here = __FILE__;
	std::replace(here.begin(), here.end(), '\\', '/');
	size_t const tests = here.rfind("/tests/");
	return tests == std::string::npos ? std::string() : here.substr(0, tests);
}

static void AllSourceText(std::string const &folder, std::string *text)
{
	WIN32_FIND_DATAA found;
	HANDLE const h = FindFirstFileA((folder + "/*").c_str(), &found);

	if (h == INVALID_HANDLE_VALUE)
	{
		return;
	}

	do
	{
		std::string const name = found.cFileName;

		if (name == "." || name == "..")
		{
			continue;
		}

		std::string const path = folder + "/" + name;

		if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			AllSourceText(path, text);
		}
		else if (name.size() > 2 && (name.substr(name.size() - 4) == ".cpp" || name.substr(name.size() - 4) == ".hpp" || name.substr(name.size() - 2) == ".h"))
		{
			std::ifstream in(path, std::ios::binary);
			std::stringstream s;
			s << in.rdbuf();
			*text += s.str();
			*text += "\n";
		}
	} while (FindNextFileA(h, &found));

	FindClose(h);
}

static bool IsWordLetter(char c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

static std::string WordAt(std::string const &text, size_t *at)
{
	while (*at < text.size() && (text[*at] == ' ' || text[*at] == '\t' || text[*at] == '\r' || text[*at] == '\n'))
	{
		(*at)++;
	}

	size_t const from = *at;

	while (*at < text.size() && IsWordLetter(text[*at]))
	{
		(*at)++;
	}

	return text.substr(from, *at - from);
}

static void TestTheContainersAreTheGames()
{
	puts("1. the chunks that hold chunks are the game's");

	std::string text;
	AllSourceText(RepositoryRoot() + "/avpx", &text);
	Check(text.size() > 1000000, "the game's source is read (" + std::to_string(text.size()) + " bytes)");

	// "class X : public Y": each class's base
	std::vector<std::pair<std::string, std::string>> bases;

	for (size_t at = text.find("class "); at != std::string::npos; at = text.find("class ", at + 6))
	{
		size_t p = at + 6;
		std::string const name = WordAt(text, &p);

		while (p < text.size() && (text[p] == ' ' || text[p] == '\t'))
		{
			p++;
		}

		if (name.empty() || p >= text.size() || text[p] != ':')
		{
			continue;
		}

		p++;
		std::string const access = WordAt(text, &p);

		if (access == "public")
		{
			bases.push_back(std::make_pair(name, WordAt(text, &p)));
		}
	}

	auto baseOf = [&bases](std::string const &cls) {
		for (auto const &one : bases)
		{
			if (one.first == cls)
			{
				return one.second;
			}
		}

		return std::string();
	};

	auto isContainer = [&baseOf](std::string cls) {
		for (int depth = 0; depth < 20 && !cls.empty(); depth++)
		{
			if (cls == "Chunk_With_Children")
			{
				return true;
			}

			cls = baseOf(cls);
		}

		return false;
	};

	// RIF_IMPLEMENT_DYNCREATE...("ID", Class
	std::set<std::string> fromSource;
	std::string const macro = "RIF_IMPLEMENT_DYNCREATE";

	for (size_t at = text.find(macro); at != std::string::npos; at = text.find(macro, at + macro.size()))
	{
		size_t const open = text.find('(', at);
		size_t const quote = open == std::string::npos ? std::string::npos : text.find('"', open);

		if (open == std::string::npos || quote == std::string::npos || quote > open + 4 || quote + 10 > text.size() || text[quote + 9] != '"')
		{
			continue;
		}

		std::string const id = text.substr(quote + 1, 8);
		size_t p = text.find(',', quote);
		p = p == std::string::npos ? text.size() : p + 1;
		std::string const cls = WordAt(text, &p);

		if (isContainer(cls))
		{
			fromSource.insert(id);
		}
	}

	fromSource.insert("REBINFF2");

	std::set<std::string> fromTool;

	for (char const *const one : kRifMutateContainers)
	{
		fromTool.insert(one);
	}

	std::string missing, extra;

	for (std::string const &one : fromSource)
	{
		missing += fromTool.count(one) ? "" : one + " ";
	}

	for (std::string const &one : fromTool)
	{
		extra += fromSource.count(one) ? "" : one + " ";
	}

	Check(fromSource.size() >= 30 && missing.empty() && extra.empty(), "the tool's " + std::to_string(fromTool.size()) + " are exactly the source's " +
		std::to_string(fromSource.size()) + (missing.empty() ? "" : "; missing: " + missing) + (extra.empty() ? "" : "; not the game's: " + extra));
}

// ---- 2. reading a level

static void TestReading()
{
	puts("2. a level is read, packed or not, and a broken one refused");

	Bytes const plain = MakeLevel();
	RifMutateLevel level;

	// read first, then checked: the words are made from what it read (a check's words are worked out before its test is)
	bool const read = RifMutate_Open(plain, &level) == 0;
	Check(read && !level.packed && level.chunks.size() == 9, "the small level is read: 9 chunks (" + std::to_string(level.chunks.size()) + ")");
	Check(level.chunks[0].depth == 0 && level.chunks[0].container && level.chunks[0].firstChild == 1, "its top chunk holds the rest");

	int const env = FirstOf(level, "REBENVDT"), scale = FirstOf(level, "ENVSDSCL"), gen = FirstOf(level, "GLOGENDC"), special = FirstOf(level, "SPECLOBJ");
	Check(env >= 0 && level.chunks[(size_t)env].container && level.chunks[(size_t)scale].parent == env && level.chunks[(size_t)scale].nextSibling == gen &&
		level.chunks[(size_t)gen].nextSibling == -1 && level.chunks[(size_t)gen].depth == 2, "the environment holds its two settings, in order, 2 deep");
	Check(special >= 0 && level.chunks[(size_t)special].container && level.chunks[(size_t)special].firstChild == -1, "an empty container holds nothing");

	RifMutateLevel packed;
	Check(RifMutate_Open(Packed(plain), &packed) == 0 && packed.packed && packed.bytes == plain && packed.chunks.size() == 9, "packed, it's read to the same chunks");

	RifMutateLevel no;
	Check(RifMutate_Open(Bytes(), &no) != 0, "nothing at all is refused");
	Check(RifMutate_Open(Chunk("RIFFNAME", Bytes(4, 0)), &no) != 0, "a file that doesn't start with REBINFF2 is refused");

	Bytes shortSize = plain;
	int32_t const eleven = 11;
	memcpy(&shortSize[(size_t)level.chunks[1].at + 8], &eleven, 4);
	Check(RifMutate_Open(shortSize, &no) != 0, "a chunk whose size is less than its header is refused");

	Bytes big = plain;
	int32_t const tooMuch = (int32_t)level.chunks[(size_t)env].size + 1000;
	memcpy(&big[level.chunks[(size_t)scale].at + 8], &tooMuch, 4);
	Check(RifMutate_Open(big, &no) != 0, "a chunk longer than its parent is refused");

	Bytes deep = Chunk("SPECLOBJ", Bytes());

	for (int i = 0; i < 66; i++)
	{
		deep = Chunk("SPECLOBJ", deep);
	}

	Check(RifMutate_Open(Chunk("REBINFF2", deep), &no) != 0, "chunks more than 64 deep are refused");

	Bytes cut = Packed(plain);
	cut.resize(cut.size() - 8);
	Check(RifMutate_Open(cut, &no) != 0, "a package cut short is refused");

	Bytes huge = Packed(plain);
	int32_t const tooBig = (int32_t)kRifMutateMostUnpacked + 1;
	memcpy(&huge[offsetof(HuffmanPackage, UncompressedDataSize)], &tooBig, 4);
	Check(RifMutate_Open(huge, &no) != 0, "a package that says it unpacks to more than the game takes is refused");

	Check(RifMutate_Open(Bytes(kRifMutateMostFile + 1, 0), &no) != 0, "a file bigger than the game takes is refused");
}

// ---- 3. the changes and their names

static void TestTheChanges()
{
	puts("3. the changes and their names");

	RifMutateLevel level, packed;
	RifMutate_Open(MakeLevel(), &level);
	RifMutate_Open(Packed(MakeLevel()), &packed);

	std::vector<RifMutateChange> const a = RifMutate_Changes(level, 7, 2), b = RifMutate_Changes(level, 7, 2), c = RifMutate_Changes(level, 8, 2);
	bool same = a.size() == b.size();

	for (size_t i = 0; same && i < a.size(); i++)
	{
		same = a[i].kind == b[i].kind && a[i].chunk == b[i].chunk && a[i].at == b[i].at && a[i].value == b[i].value;
	}

	Check(!a.empty() && same, "the same seed gives the same " + std::to_string(a.size()) + " changes");

	bool differ = a.size() != c.size();

	for (size_t i = 0; !differ && i < a.size(); i++)
	{
		differ = a[i].at != c[i].at;
	}

	Check(differ, "another seed changes numbers at other places");

	int sizes = 0, tops = 0, packages = 0;

	for (RifMutateChange const &one : a)
	{
		sizes += one.kind == kRifMutateSize ? 1 : 0;
		tops += (one.chunk == 0 && one.kind != kRifMutateSize && one.kind != kRifMutateNumber) ? 1 : 0;
		packages += one.chunk < 0 ? 1 : 0;
	}

	Check(sizes == 9 * 6, "every kind of chunk has its 6 sizes tried, once each (" + std::to_string(sizes) + ")");
	Check(tops == 0, "the top chunk is never dropped, doubled, swapped or moved");
	Check(packages == 0, "a level that isn't packed has no package changes");

	int packagesPacked = 0;

	for (RifMutateChange const &one : RifMutate_Changes(packed, 7, 2))
	{
		packagesPacked += one.chunk < 0 ? 1 : 0;
	}

	Check(packagesPacked == 7, "a packed level has 7: its mark, 3 packed sizes and 3 unpacked sizes");

	std::set<std::string> names;
	bool allSafe = true, allStart = true;

	for (RifMutateChange const &one : RifMutate_Changes(packed, 7, 2))
	{
		std::string const name = RifMutate_Name("TestLevel", packed, one);
		allSafe = allSafe && !name.empty() && name.size() <= kCustomMapNameMost && CustomMapName_IsSafe(name.c_str(), name.size() + 1);
		allStart = allStart && name.compare(0, 9, "TestLevel") == 0;
		names.insert(name);
	}

	Check(allSafe, "every name is one a custom map may have: at most 39 letters a map's name may hold");
	Check(allStart, "and starts with the seed level's name");
	Check(names.size() == RifMutate_Changes(packed, 7, 2).size(), "and no two are the same");

	std::string const longSeed(60, 'L');
	std::string const cut = RifMutate_Name(longSeed, level, a[0]);
	Check(!cut.empty() && cut.size() <= kCustomMapNameMost && cut[0] == 'L', "a seed name too long is cut to fit: " + cut);
}

// ---- 4. each copy has its one change

static void TestTheCopies()
{
	puts("4. each copy has exactly its one change");

	Bytes const plain = MakeLevel();
	RifMutateLevel level, packed;
	RifMutate_Open(plain, &level);
	RifMutate_Open(Packed(plain), &packed);
	std::vector<RifMutateChange> const changes = RifMutate_Changes(level, 7, 2);

	int const head = FirstOf(level, "OBJHEAD1"), name = FirstOf(level, "RIFFNAME"), scale = FirstOf(level, "ENVSDSCL");
	bool sizeRight = false, numberRight = false, nameRight = false, dropRight = false, doubleRight = false, swapRight = false, moveRight = false;
	bool treesRead = true, packedSame = true;

	for (RifMutateChange const &c : changes)
	{
		Bytes copy;

		if (!RifMutate_Make(level, c, &copy))
		{
			treesRead = false;
			continue;
		}

		size_t differences = 0, first = copy.size();

		for (size_t i = 0; i < (std::min)(copy.size(), plain.size()); i++)
		{
			if (copy[i] != plain[i])
			{
				differences++;
				first = (std::min)(first, i);
			}
		}

		RifMutateChunk const &chunk = level.chunks[(size_t)c.chunk];
		RifMutateLevel reread;

		if (c.kind == kRifMutateSize && c.chunk == head && c.valueIndex == 0)
		{
			sizeRight = copy.size() == plain.size() && first >= chunk.at + 8 && RifMutate_ReadInt(&copy[chunk.at + 8]) == 0 && differences <= 4;
		}

		if (c.kind == kRifMutateNumber && c.chunk == head && c.valueIndex == 3)
		{
			numberRight = copy.size() == plain.size() && RifMutate_ReadInt(&copy[chunk.at + c.at]) == INT_MAX && differences <= 4;
		}

		if (c.kind == kRifMutateNameEnd && c.chunk == name)
		{
			nameRight = copy.size() == plain.size() && std::find(copy.begin() + (std::ptrdiff_t)(chunk.at + 12), copy.begin() + (std::ptrdiff_t)(chunk.at + chunk.size), 0) ==
				copy.begin() + (std::ptrdiff_t)(chunk.at + chunk.size);
		}

		bool const structural = c.kind == kRifMutateDrop || c.kind == kRifMutateDouble || c.kind == kRifMutateSwap || c.kind == kRifMutateMove;

		if (structural)
		{
			treesRead = treesRead && RifMutate_Open(copy, &reread) == 0;
		}

		if (c.kind == kRifMutateDrop && c.chunk == scale)
		{
			dropRight = RifMutate_Open(copy, &reread) == 0 && CountOf(reread, "ENVSDSCL") == 0 && reread.chunks.size() == 8;
		}

		if (c.kind == kRifMutateDouble && c.chunk == scale)
		{
			doubleRight = RifMutate_Open(copy, &reread) == 0 && CountOf(reread, "ENVSDSCL") == 2 && reread.chunks.size() == 10;
		}

		if (c.kind == kRifMutateSwap && c.chunk == scale)
		{
			bool const read = RifMutate_Open(copy, &reread) == 0;
			int const s = read ? FirstOf(reread, "ENVSDSCL") : -1, g = read ? FirstOf(reread, "GLOGENDC") : -1;
			swapRight = read && g >= 0 && s > g;
		}

		if (c.kind == kRifMutateMove && c.chunk == scale)
		{
			int const s = (RifMutate_Open(copy, &reread) == 0) ? FirstOf(reread, "ENVSDSCL") : -1;
			moveRight = s >= 0 && reread.chunks[(size_t)s].parent >= 0 && memcmp(reread.chunks[(size_t)reread.chunks[(size_t)s].parent].id, level.chunks[(size_t)c.other].id, 8) == 0 &&
				memcmp(level.chunks[(size_t)c.other].id, "REBENVDT", 8) != 0;
		}

		// the same change on the packed level unpacks to the same bytes
		Bytes packedCopy;
		RifMutateLevel unpacked;

		if (!RifMutate_Make(packed, c, &packedCopy) || packedCopy.size() < 8 || memcmp(packedCopy.data(), "REBCRIF1", 8) != 0)
		{
			packedSame = false;
		}
		else
		{
			HuffmanPackage header;
			memcpy(&header, packedCopy.data(), sizeof(header));
			char *const out = HuffmanDecompressChecked((HuffmanPackage const *)packedCopy.data(), (int)packedCopy.size());
			packedSame = packedSame && out && header.UncompressedDataSize == (int)copy.size() && memcmp(out, copy.data(), copy.size()) == 0;
			free(out);
		}
	}

	Check(treesRead, "every copy is made, and one with a chunk dropped, doubled, swapped or moved still reads as a tree: every size above it is right");
	Check(sizeRight, "a size: only its 4 bytes change, to the size asked (0)");
	Check(numberRight, "a number: only its 4 bytes change, to the number asked (the most an int holds)");
	Check(nameRight, "a name's end: no zero byte is left in the chunk");
	Check(dropRight, "a chunk dropped: the level has one chunk fewer, and none of its kind");
	Check(doubleRight, "a chunk doubled: the level has one more, two of its kind");
	Check(swapRight, "a chunk swapped: it comes after the one that was after it");
	Check(moveRight, "a chunk moved: it's held by another container, not its own parent");
	Check(packedSame, "every copy of the packed level unpacks to exactly the plain copy's bytes");

	// the package's own fields
	bool markRight = false, sizeFieldRight = false, unpackedRight = false;

	for (RifMutateChange const &c : RifMutate_Changes(packed, 7, 2))
	{
		Bytes copy;

		if (c.chunk >= 0 || !RifMutate_Make(packed, c, &copy) || copy.size() < sizeof(HuffmanPackage))
		{
			continue;
		}

		HuffmanPackage header;
		memcpy(&header, copy.data(), sizeof(header));
		markRight = markRight || (c.kind == kRifMutatePackMark && memcmp(copy.data(), "REBCRIF1", 8) != 0 && memcmp(copy.data(), "REBCRIF", 7) == 0);
		sizeFieldRight = sizeFieldRight || (c.kind == kRifMutatePackSize && c.valueIndex == 1 && header.CompressedDataSize == -1);
		unpackedRight = unpackedRight || (c.kind == kRifMutatePackUnpacked && c.valueIndex == 2 && header.UncompressedDataSize == (int)kRifMutateMostUnpacked + 1);
	}

	Check(markRight, "the package's mark changed: no longer REBCRIF1");
	Check(sizeFieldRight, "its packed size set (-1)");
	Check(unpackedRight, "its unpacked size set past the most the game takes");
}

// ---- 5. a change that doesn't fit

static void TestChangesThatDontFit()
{
	puts("5. a change that names chunks the level doesn't have is refused");

	RifMutateLevel level;
	RifMutate_Open(MakeLevel(), &level);
	Bytes copy;

	RifMutateChange c = {};
	c.kind = kRifMutateSize;
	c.chunk = 9;
	c.at = 8;
	Check(!RifMutate_Make(level, c, &copy) && RifMutate_Name("x", level, c).empty(), "a chunk past the last is refused");

	c.chunk = -1;
	Check(!RifMutate_Make(level, c, &copy), "and one before the first");

	c.chunk = 1;
	c.at = level.chunks[1].size - 3;
	c.kind = kRifMutateNumber;
	c.valueIndex = 0;
	Check(!RifMutate_Make(level, c, &copy), "a number that would run past its chunk is refused");

	c.at = 12;
	c.valueIndex = 7;
	Check(!RifMutate_Make(level, c, &copy), "a value the family doesn't have is refused");

	c.kind = kRifMutateMove;
	c.valueIndex = 0;
	c.other = 99;
	Check(!RifMutate_Make(level, c, &copy), "a move to a chunk the level doesn't have is refused");

	c.kind = kRifMutatePackMark;
	c.chunk = -1;
	Check(!RifMutate_Make(level, c, &copy), "a package change on a level that isn't packed is refused");
}

// ---- 6. chunk names a map's name can't hold (Vasquez, on 92c02b0d)

static void TestOddChunkNames()
{
	puts("6. chunk names with letters a map's name can't hold");

	// two kinds of chunk whose 8-letter names differ only in a tab and a line end: a map's name holds neither, so both are written alike in a
	// copy's name, and the list file is a line a copy with its fields between tabs
	RifMutateLevel level;
	Check(RifMutate_Open(Chunk("REBINFF2", Join({ Chunk("AB\tDEFGH", Numbers({ 1, 2 })), Chunk("AB\nDEFGH", Numbers({ 3, 4 })) })), &level) == 0,
		"a level with two such kinds is read");

	std::vector<RifMutateChange> const changes = RifMutate_Changes(level, 7, 2);
	std::string const notInAField("\t\r\n\0", 4);
	bool oneField = !changes.empty();
	std::set<std::string> names;
	size_t named = 0;
	bool noneTwice = true;

	for (RifMutateChange const &one : changes)
	{
		oneField = oneField && RifMutate_Words(level, one).find_first_of(notInAField) == std::string::npos;

		std::string const name = RifMutate_Name("Odd", level, one);

		if (!name.empty())
		{
			named++;
			noneTwice = noneTwice && names.insert(name).second;
		}
	}

	Check(oneField, "each change's words stay one field of one line in the list: no tab, line end or zero byte from a chunk's name");
	Check(named > 0 && noneTwice, "no two changes get the same copy's name, so no copy is written over another (" + std::to_string(named) + " named)");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	TestTheContainersAreTheGames();
	TestReading();
	TestTheChanges();
	TestTheCopies();
	TestChangesThatDontFit();
	TestOddChunkNames();

	printf("%d checks, %d failed\n", checks, checksFailed);
	printf("%s\n", checksFailed ? "The rif_mutate test FAILED" : "The rif_mutate test passed");
	return checksFailed ? 1 : 0;
}
