// Breaks copies of a level file, so the game's loader can be tried on each one: #229 (RIF-HOSTILE-1), step 1. Written 2026-11-27 by Melanikus
// (Drake) for the AvP port, the way save_mutate breaks saves (SAVE-HOSTILE-1, Fifth's).
//
// WHY. A level file is what players share most after the network: a custom map comes from anyone (AvP Tao 3: input is hostile). The loader
// checks what it reads (RIF-1, RIF-HOSTILE-1's checks), but no level broken on purpose had been put through it. This makes the levels to put
// through it: each copy has ONE thing wrong, and is named by what, so if the game falls over on a copy, the copy's name says what did it.
//
// WHAT A LEVEL FILE IS (chunk.hpp, mishchnk.cpp, huffman.cpp):
//   - either the chunks as they are, starting "REBINFF2", or "REBCRIF1" and the game's Huffman package of them;
//   - a chunk is an 8-letter name, its size (an int, counting its own 12-byte header), and what it holds;
//   - 32 kinds of chunk hold nothing but other chunks, one after another (kRifMutateContainers, below: every class the game registers
//     that is a Chunk_With_Children); every other kind holds its own data.
//
// HOW A COPY IS BROKEN, one change each, on ONE chunk of each kind the level has (its first), so a level of 60 kinds makes about a
// thousand copies rather than millions:
//   - its size: 0, 11 (one less than a header), one less, one more, the most an int holds, and -1;
//   - the chunk dropped, doubled, swapped with the next, or moved to the end of another chunk that holds chunks (every size above it made
//     right, so what's tried is the loader with a chunk missing, twice, out of order or in the wrong place, not only a size that's wrong);
//   - numbers inside what it holds, 4 bytes at a time, at places picked by a seeded random number, so two runs make the same copies: set to
//     0, -1, 1, the most and the least an int holds, and one more and one less than they were. That reaches the counts, list numbers,
//     indices and sizes a chunk holds without this knowing every chunk's layout;
//   - the end of a name it holds taken away: its zero byte, and every padding byte after it to the chunk's end, made letters;
//   - and, for a packed level, the package's own header: its mark, its packed size and its unpacked size.
// It changes the chunks BEFORE they're packed again, so each copy of a packed level is one the game will unpack: what's tried is the
// loader, not only the unpacking (which huffman_test tries on its own).
//
// NAMES: "<the seed's name>-<chunk>-<what>", at most 39 letters, as a custom map's name may be (custom_map_name.h, which checks every one),
// so each copy can be played as a map: Frost's -dev -riftest harness plays each one by its name.
//
// NOTHING HERE KNOWS ABOUT THE GAME but a level file's layout and the game's Huffman code (avpx/engine/files/huffman.cpp). A copy is made one at a
// time, by its number, so a list of thousands costs one copy's memory.
//
// HOW MUCH THIS CAN TAKE. A level given to it can be anything too: every size it reads is checked against what's there, and a level it can't
// make sense of is refused, with why.
#ifndef RIF_MUTATE_H
#define RIF_MUTATE_H

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "huffman.hpp"
#include "custom_map_name.h"

size_t const kRifMutateMostFile = 32u << 20;       // the game's own most for a level file (kLevelFileMostBytes, level_file_sum.h)
size_t const kRifMutateMostUnpacked = 32u << 20;   // and for a level unpacked (level_file_sum.h, A PACKED LEVEL IS HELD TO THE SAME SIZES UNPACKED)
size_t const kRifMutateMostChunks = 4000000;       // chunks in one level: Vaults, the biggest stock one, has about 120,000
int const kRifMutateMostDepth = 64;                // chunks inside chunks: the stock levels go 7 deep
size_t const kRifMutateHeader = 12;                // a chunk's name and size
size_t const kRifMutateNameMost = kCustomMapNameMost;

// The kinds of chunk that hold only other chunks: every class the game registers (RIF_IMPLEMENT_DYNCREATE...) that is a Chunk_With_Children,
// and the file's own top chunk. rif_mutate_test reads the game's source and checks this list is exactly that.
static char const *const kRifMutateContainers[] =
{
	"ANIMFRAM", "ANIMSEQU", "ASALTTEX", "AVPGENEX", "DUMMYOBJ", "FRAGTYPE", "GAMEMODE", "LIGHTSET", "MODULEDT", "OBANSEQC", "OBANSEQS",
	"OBJCHIER", "OBJPRJDT", "PARGENER", "PLACHIER", "RBOBJECT", "REBENUMS", "REBENVDT", "REBINFF2", "REBSHAPE", "RSPRITES", "SHPEXTFL",
	"SHPFRAGS", "SHPMORPH", "SOUNDEXD", "SPECLOBJ", "SPRIHEAD", "SPRITEPC", "SPRITEPS", "SPRITESA", "SUBSHAPE", "VIOBJECT",
};

inline bool RifMutate_IsContainer(char const *id)
{
	for (char const *const one : kRifMutateContainers)
	{
		if (memcmp(one, id, 8) == 0)
		{
			return true;
		}
	}

	return false;
}

// One chunk of the level, unpacked: where it starts (its header), its size (header and all), and where it sits in the tree
struct RifMutateChunk
{
	char id[9];
	size_t at;
	size_t size;
	int parent;        // -1 for one at the top
	int depth;
	bool container;
	int firstChild;    // a container's first chunk, -1 when it holds none (the walk goes depth first, so it's the chunk right after it)
	int nextSibling;   // -1 when it's the last of its parent's
};

struct RifMutateLevel
{
	bool packed;                         // the file was "REBCRIF1" and a package; its copies are packed again
	std::vector<uint8_t> bytes;          // the chunks, unpacked
	std::vector<RifMutateChunk> chunks;  // in file order
};

enum RifMutateKind
{
	kRifMutateSize,       // value: the size written
	kRifMutateDrop,
	kRifMutateDouble,
	kRifMutateSwap,       // with its next sibling
	kRifMutateMove,       // to the end of chunk `other`, a container that isn't its own parent and isn't inside it
	kRifMutateNumber,     // the 4 bytes at `at` (from the chunk's start) set to value
	kRifMutateNameEnd,    // the zero byte at `at`, and every byte after it to the chunk's end, made letters
	kRifMutatePackMark,   // the package's "REBCRIF1" changed
	kRifMutatePackSize,   // its packed size: value
	kRifMutatePackUnpacked,   // its unpacked size: value
};

struct RifMutateChange
{
	RifMutateKind kind;
	int chunk;          // -1 for the package's own changes
	int other;          // kRifMutateMove's new parent
	size_t at;
	int64_t value;
	int valueIndex;     // which of the values its family tries, for its name
};

inline int32_t RifMutate_ReadInt(uint8_t const *at)
{
	int32_t value;
	memcpy(&value, at, sizeof(value));
	return value;
}

inline void RifMutate_WriteInt(uint8_t *at, int64_t value)
{
	int32_t const kept = (int32_t)(uint32_t)(uint64_t)value;   // a value past an int is written as its low 32 bits, as a file would hold it
	memcpy(at, &kept, sizeof(kept));
}

// Walks the chunks from `from` to `to` (the top, or what a container holds), putting each in out->chunks. Gives back why it can't, or 0.
inline char const *RifMutate_Walk(RifMutateLevel *out, size_t from, size_t to, int parent, int depth)
{
	if (depth > kRifMutateMostDepth)
	{
		return "its chunks go more than 64 deep";
	}

	int previous = -1;
	size_t at = from;

	while (at < to)
	{
		if (to - at < kRifMutateHeader)
		{
			return "a chunk ends before its own header does";
		}

		int32_t const size = RifMutate_ReadInt(&out->bytes[at + 8]);

		if (size < (int32_t)kRifMutateHeader || (size_t)size > to - at)
		{
			return "a chunk's size is less than its header, or more than there is";
		}

		if (out->chunks.size() >= kRifMutateMostChunks)
		{
			return "it has more chunks than any level could";
		}

		RifMutateChunk one;
		memcpy(one.id, &out->bytes[at], 8);
		one.id[8] = 0;
		one.at = at;
		one.size = (size_t)size;
		one.parent = parent;
		one.depth = depth;
		one.container = RifMutate_IsContainer(one.id);
		one.firstChild = -1;
		one.nextSibling = -1;

		int const index = (int)out->chunks.size();
		out->chunks.push_back(one);

		if (previous >= 0)
		{
			out->chunks[(size_t)previous].nextSibling = index;
		}

		previous = index;

		if (one.container)
		{
			char const *const why = RifMutate_Walk(out, at + kRifMutateHeader, at + one.size, index, depth + 1);

			if (why)
			{
				return why;
			}

			if (out->chunks.size() > (size_t)index + 1)
			{
				out->chunks[(size_t)index].firstChild = index + 1;
			}
		}

		at += one.size;
	}

	return 0;
}

// Reads a level file into *out: unpacked if it's packed, and walked. Gives back why it isn't one this can break, or 0.
inline char const *RifMutate_Open(std::vector<uint8_t> const &file, RifMutateLevel *out)
{
	out->packed = false;
	out->bytes.clear();
	out->chunks.clear();

	if (file.size() > kRifMutateMostFile)
	{
		return "it's bigger than the game takes a level file";
	}

	if (file.size() >= 8 && memcmp(file.data(), COMPRESSED_RIF_IDENTIFIER, 8) == 0)
	{
		if (file.size() < sizeof(HuffmanPackage))
		{
			return "it's packed, and ends inside its package's header";
		}

		HuffmanPackage header;
		memcpy(&header, file.data(), sizeof(header));

		if (header.UncompressedDataSize <= 0 || (size_t)header.UncompressedDataSize > kRifMutateMostUnpacked)
		{
			return "its package says it unpacks to nothing, or to more than the game takes";
		}

		char *const unpacked = HuffmanDecompressChecked((HuffmanPackage const *)file.data(), (int)file.size());

		if (!unpacked)
		{
			return "its package doesn't unpack";
		}

		out->bytes.assign((uint8_t const *)unpacked, (uint8_t const *)unpacked + header.UncompressedDataSize);
		free(unpacked);   // HuffmanDecompressChecked asks for it with malloc (huffman.cpp's AllocateMemory)
		out->packed = true;
	}
	else
	{
		out->bytes = file;
	}

	if (out->bytes.size() < kRifMutateHeader || memcmp(out->bytes.data(), "REBINFF2", 8) != 0)
	{
		return "it doesn't start with a level's top chunk (REBINFF2)";
	}

	return RifMutate_Walk(out, 0, out->bytes.size(), -1, 0);
}

// Packs the chunks into "REBCRIF1" and a package, as the game's own tools wrote them
inline bool RifMutate_Pack(std::vector<uint8_t> const &bytes, std::vector<uint8_t> *out)
{
	out->clear();

	if (bytes.empty() || bytes.size() > (size_t)INT_MAX)
	{
		return false;
	}

	// The compressor reads but never changes what it's given; it's declared without const, so it gets a copy
	std::vector<uint8_t> source(bytes);
	HuffmanPackage *const package = HuffmanCompression(source.data(), (int)source.size());

	if (!package)
	{
		return false;
	}

	if (package->CompressedDataSize < 0)
	{
		free(package);
		return false;
	}

	size_t const packageSize = sizeof(HuffmanPackage) + (size_t)package->CompressedDataSize;
	uint8_t const *const packed = (uint8_t const *)package;
	out->assign(packed, packed + packageSize);
	// The compressor asks for its memory through AllocateMem; a program using this header gives it plain malloc, so it goes back with free
	free(package);
	return true;
}

// A repeatable random number, so the same seed always makes the same copies (the C runtime's rand isn't the same on every machine)
struct RifMutateRandom
{
	uint32_t state;

	explicit RifMutateRandom(uint32_t seed) : state(seed ? seed : 0x9E3779B9u) {}

	uint32_t Next()
	{
		// xorshift32
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		return state;
	}
};

int64_t const kRifMutateSizes[] = { 0, 11, -2, -3, INT_MAX, -1 };   // -2 and -3 mean "one less" and "one more" than it was (RifMutate_SizeOf)
char const *const kRifMutateSizeNames[] = { "size0", "size11", "sizeless", "sizemore", "sizemax", "sizem1" };
int const kRifMutateNumberValues = 7;   // 0, -1, 1, the most, the least, one more, one less
char const *const kRifMutateNumberNames[] = { "0", "m1", "1", "max", "min", "up", "down" };

inline int64_t RifMutate_SizeOf(RifMutateChunk const &c, int index)
{
	int64_t const v = kRifMutateSizes[index];
	return v == -2 ? (int64_t)c.size - 1 : v == -3 ? (int64_t)c.size + 1 : v;
}

inline int64_t RifMutate_NumberOf(int32_t was, int index)
{
	switch (index)
	{
	case 0: return 0;
	case 1: return -1;
	case 2: return 1;
	case 3: return INT_MAX;
	case 4: return INT_MIN;
	case 5: return (int64_t)was + 1;
	default: return (int64_t)was - 1;
	}
}

// Whether `inner` is `outer` or inside it
inline bool RifMutate_IsInside(RifMutateLevel const &level, int inner, int outer)
{
	for (int at = inner; at >= 0; at = level.chunks[(size_t)at].parent)
	{
		if (at == outer)
		{
			return true;
		}
	}

	return false;
}

// Where the end of a name the chunk holds is: the first zero byte after 3 or more letters a name may hold, inside what it holds. Gives back
// the zero byte's place from the chunk's start, or 0 when it holds none.
inline size_t RifMutate_NameEnd(RifMutateLevel const &level, RifMutateChunk const &c)
{
	size_t run = 0;

	for (size_t i = kRifMutateHeader; i < c.size; i++)
	{
		uint8_t const b = level.bytes[c.at + i];

		if (b == 0 && run >= 3)
		{
			return i;
		}

		run = (b >= 32 && b < 127) ? run + 1 : 0;
	}

	return 0;
}

// Every change this makes of the level, in a fixed order: ONE chunk of each kind (its first), and numbersPerKind seeded places in each
inline std::vector<RifMutateChange> RifMutate_Changes(RifMutateLevel const &level, uint32_t seed, int numbersPerKind)
{
	std::vector<RifMutateChange> changes;
	std::vector<std::string> seen;
	RifMutateRandom random(seed);

	auto add = [&changes](RifMutateKind kind, int chunk, int other, size_t at, int64_t value, int valueIndex) {
		RifMutateChange c;
		c.kind = kind;
		c.chunk = chunk;
		c.other = other;
		c.at = at;
		c.value = value;
		c.valueIndex = valueIndex;
		changes.push_back(c);
	};

	for (size_t i = 0; i < level.chunks.size(); i++)
	{
		RifMutateChunk const &c = level.chunks[i];
		std::string const id(c.id, 8);
		bool already = false;

		for (std::string const &one : seen)
		{
			already = already || one == id;
		}

		if (already)
		{
			continue;
		}

		seen.push_back(id);
		int const index = (int)i;

		for (int v = 0; v < (int)(sizeof(kRifMutateSizes) / sizeof(kRifMutateSizes[0])); v++)
		{
			add(kRifMutateSize, index, -1, 8, RifMutate_SizeOf(c, v), v);
		}

		// the file's top chunk can't be dropped, doubled or moved: there'd be no level
		if (c.parent >= 0)
		{
			add(kRifMutateDrop, index, -1, 0, 0, 0);
			add(kRifMutateDouble, index, -1, 0, 0, 0);

			if (c.nextSibling >= 0)
			{
				add(kRifMutateSwap, index, c.nextSibling, 0, 0, 0);
			}

			// the first container that isn't its own parent and isn't inside it
			for (size_t j = 0; j < level.chunks.size(); j++)
			{
				RifMutateChunk const &to = level.chunks[j];

				if (to.container && (int)j != c.parent && !RifMutate_IsInside(level, (int)j, index))
				{
					add(kRifMutateMove, index, (int)j, 0, 0, 0);
					break;
				}
			}
		}

		if (!c.container && c.size >= kRifMutateHeader + 4)
		{
			size_t const places = (c.size - kRifMutateHeader) / 4;

			// numbersPerKind places, never the same one twice (each copy's name says its place): every place when there are no more than that
			std::vector<size_t> chosen;

			for (int n = 0; n < numbersPerKind && chosen.size() < places; n++)
			{
				size_t pick = (size_t)(random.Next() % (uint32_t)places);

				while (std::find(chosen.begin(), chosen.end(), pick) != chosen.end())
				{
					pick = (pick + 1) % places;   // the next place free: there is one, as fewer than all are chosen
				}

				chosen.push_back(pick);
			}

			for (size_t const pick : chosen)
			{
				size_t const at = kRifMutateHeader + 4 * pick;
				int32_t const was = RifMutate_ReadInt(&level.bytes[c.at + at]);

				for (int v = 0; v < kRifMutateNumberValues; v++)
				{
					add(kRifMutateNumber, index, -1, at, RifMutate_NumberOf(was, v), v);
				}
			}

			size_t const nameEnd = RifMutate_NameEnd(level, c);

			if (nameEnd)
			{
				add(kRifMutateNameEnd, index, -1, nameEnd, 0, 0);
			}
		}
	}

	if (level.packed)
	{
		add(kRifMutatePackMark, -1, -1, 0, 0, 0);
		add(kRifMutatePackSize, -1, -1, 0, 0, 0);
		add(kRifMutatePackSize, -1, -1, 0, -1, 1);
		add(kRifMutatePackSize, -1, -1, 0, INT_MAX, 2);
		add(kRifMutatePackUnpacked, -1, -1, 0, 0, 0);
		add(kRifMutatePackUnpacked, -1, -1, 0, -1, 1);
		add(kRifMutatePackUnpacked, -1, -1, 0, (int64_t)kRifMutateMostUnpacked + 1, 2);
	}

	return changes;
}

// Whether a change names only chunks the level has (a change from RifMutate_Changes always does; one made elsewhere is checked)
inline bool RifMutate_ChangeFits(RifMutateLevel const &level, RifMutateChange const &c)
{
	int const count = (int)level.chunks.size();
	bool const packageOnly = c.kind == kRifMutatePackMark || c.kind == kRifMutatePackSize || c.kind == kRifMutatePackUnpacked;
	bool const needsOther = c.kind == kRifMutateSwap || c.kind == kRifMutateMove;

	return (packageOnly ? c.chunk == -1 : (c.chunk >= 0 && c.chunk < count)) && (!needsOther || (c.other >= 0 && c.other < count)) &&
		(c.kind != kRifMutateSize || c.valueIndex >= 0) && (c.kind != kRifMutateSize || c.valueIndex < (int)(sizeof(kRifMutateSizeNames) / sizeof(kRifMutateSizeNames[0]))) &&
		(c.kind != kRifMutateNumber || (c.valueIndex >= 0 && c.valueIndex < kRifMutateNumberValues)) &&
		(!packageOnly || c.kind == kRifMutatePackMark || (c.valueIndex >= 0 && c.valueIndex < 3)) &&
		// a place inside the chunk: 4 bytes for a size or a number, one for a name's end
		((c.kind != kRifMutateSize && c.kind != kRifMutateNumber) || c.at + 4 <= level.chunks[(size_t)c.chunk].size) &&
		(c.kind != kRifMutateNameEnd || c.at < level.chunks[(size_t)c.chunk].size);
}

// One letter of a chunk's name as a map's name may hold it: a letter or a digit as it is, anything else '_'
inline char RifMutate_NameLetter(char c)
{
	return ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) ? c : '_';
}

// A chunk's name as a map's name may hold it (and as the list's words show it): its 8 letters, each by RifMutate_NameLetter
inline std::string RifMutate_IdForName(char const *id)
{
	std::string out;

	for (int i = 0; i < 8; i++)
	{
		out += RifMutate_NameLetter(id[i]);
	}

	return out;
}

// Whether another kind of chunk in the level (another 8-letter name) is written the same way in a map's name: the two kinds' copies would get
// one name, and one copy would be written over the other. Such a kind gets no copies (Vasquez, on 92c02b0d); no stock level has one
inline bool RifMutate_IdNameShared(RifMutateLevel const &level, char const *id)
{
	for (RifMutateChunk const &other : level.chunks)
	{
		if (memcmp(other.id, id, 8) == 0)
		{
			continue;   // the same kind
		}

		bool alike = true;

		for (int i = 0; i < 8 && alike; i++)
		{
			alike = RifMutate_NameLetter(other.id[i]) == RifMutate_NameLetter(id[i]);
		}

		if (alike)
		{
			return true;
		}
	}

	return false;
}

// The copy's name: "<seed>-<chunk>-<what>", cut at the seed's end to fit 39 letters. Empty if no name that fits can be made, or if another kind
// of chunk's name is written the same way (RifMutate_IdNameShared), so no two changes ever get one name.
inline std::string RifMutate_Name(std::string const &seedName, RifMutateLevel const &level, RifMutateChange const &c)
{
	if (!RifMutate_ChangeFits(level, c) || (c.chunk >= 0 && RifMutate_IdNameShared(level, level.chunks[(size_t)c.chunk].id)))
	{
		return std::string();
	}

	std::string what;

	switch (c.kind)
	{
	case kRifMutateSize: what = kRifMutateSizeNames[c.valueIndex]; break;
	case kRifMutateDrop: what = "drop"; break;
	case kRifMutateDouble: what = "double"; break;
	case kRifMutateSwap: what = "swap"; break;
	case kRifMutateMove: what = "move" + std::to_string(c.other); break;
	case kRifMutateNumber: what = "n" + std::to_string(c.at) + kRifMutateNumberNames[c.valueIndex]; break;
	case kRifMutateNameEnd: what = "nameend"; break;
	case kRifMutatePackMark: what = "mark"; break;
	case kRifMutatePackSize: what = std::string("packsize") + (c.valueIndex == 0 ? "0" : c.valueIndex == 1 ? "m1" : "max"); break;
	case kRifMutatePackUnpacked: what = std::string("unpacked") + (c.valueIndex == 0 ? "0" : c.valueIndex == 1 ? "m1" : "big"); break;
	}

	std::string const tail = "-" + (c.chunk >= 0 ? RifMutate_IdForName(level.chunks[(size_t)c.chunk].id) : std::string("PACKAGE")) + "-" + what;

	if (tail.size() >= kRifMutateNameMost)
	{
		return std::string();
	}

	// at most 39 of the seed's letters, then as many taken off its end as the whole needs to fit in 39
	std::string name = seedName.substr(0, kRifMutateNameMost);

	while (!name.empty() && name.size() + tail.size() > kRifMutateNameMost)
	{
		name.pop_back();
	}

	name += tail;
	return CustomMapName_IsSafe(name.c_str(), name.size() + 1) ? name : std::string();
}

// The change's family, one word, for the list file: Frost's queue (#229's runs in the game) takes a sample of each family
inline char const *RifMutate_Family(RifMutateKind kind)
{
	switch (kind)
	{
	case kRifMutateSize: return "size";
	case kRifMutateDrop: return "drop";
	case kRifMutateDouble: return "double";
	case kRifMutateSwap: return "swap";
	case kRifMutateMove: return "move";
	case kRifMutateNumber: return "number";
	case kRifMutateNameEnd: return "string";
	case kRifMutatePackMark:
	case kRifMutatePackSize:
	case kRifMutatePackUnpacked: return "package";
	}

	return "other";
}

// What the change is, in plain words, for the list file
inline std::string RifMutate_Words(RifMutateLevel const &level, RifMutateChange const &c)
{
	if (!RifMutate_ChangeFits(level, c))
	{
		return "a change that names chunks the level doesn't have";
	}

	// each chunk's name as a map's name shows it (RifMutate_IdForName): its raw bytes could hold a tab or a line end, and the list is a line a copy
	std::string const which = c.chunk >= 0 ? RifMutate_IdForName(level.chunks[(size_t)c.chunk].id) + " (the first one, at byte " +
		std::to_string(level.chunks[(size_t)c.chunk].at) + " unpacked)" : std::string("the package");

	switch (c.kind)
	{
	case kRifMutateSize: return "the size of " + which + " set to " + std::to_string(c.value);
	case kRifMutateDrop: return which + " taken out";
	case kRifMutateDouble: return which + " twice, one after the other";
	case kRifMutateSwap: return which + " swapped with the chunk after it, " + RifMutate_IdForName(level.chunks[(size_t)c.other].id);
	case kRifMutateMove: return which + " moved to the end of " + RifMutate_IdForName(level.chunks[(size_t)c.other].id) + " (chunk " + std::to_string(c.other) + ")";
	case kRifMutateNumber: return "the number at byte " + std::to_string(c.at) + " of " + which + " set to " + std::to_string(c.value);
	case kRifMutateNameEnd: return "the end of the name in " + which + " taken away (its zero byte and what's after it made letters)";
	case kRifMutatePackMark: return "the package's REBCRIF1 mark changed";
	case kRifMutatePackSize: return "the package's packed size set to " + std::to_string(c.value);
	case kRifMutatePackUnpacked: return "the package's unpacked size set to " + std::to_string(c.value);
	}

	return "a change this doesn't know";
}

// The chunks written again from the tree, with one change to the tree: `drop` left out, `doubled` written twice, `swapA` and `swapB` in each
// other's places, `moved` written at the end of `movedTo` and not where it was. Every container's size is made right.
inline void RifMutate_WriteTree(RifMutateLevel const &level, int parent, int drop, int doubled, int swapA, int swapB, int moved, int movedTo,
	std::vector<uint8_t> *out)
{
	auto writeOne = [&](int index) {
		RifMutateChunk const &c = level.chunks[(size_t)index];

		if (!c.container)
		{
			out->insert(out->end(), level.bytes.begin() + (std::ptrdiff_t)c.at, level.bytes.begin() + (std::ptrdiff_t)(c.at + c.size));
			return;
		}

		size_t const start = out->size();
		out->insert(out->end(), level.bytes.begin() + (std::ptrdiff_t)c.at, level.bytes.begin() + (std::ptrdiff_t)(c.at + kRifMutateHeader));
		RifMutate_WriteTree(level, index, drop, doubled, swapA, swapB, moved, movedTo, out);
		RifMutate_WriteInt(&(*out)[start + 8], (int64_t)(out->size() - start));
	};

	// the children of `parent` (-1: the top, whose first chunk is the file's first), in order
	int const first = parent >= 0 ? level.chunks[(size_t)parent].firstChild : (level.chunks.empty() ? -1 : 0);

	for (int child = first; child >= 0; child = level.chunks[(size_t)child].nextSibling)
	{
		if (child == drop || child == moved)
		{
			continue;
		}

		int const here = child == swapA ? swapB : child == swapB ? swapA : child;
		writeOne(here);

		if (child == doubled)
		{
			writeOne(here);
		}
	}

	if (parent >= 0 && parent == movedTo && moved >= 0)
	{
		writeOne(moved);
	}
}

// Makes the copy the change says, as a whole file (packed again when the level was). False when it can't be made.
inline bool RifMutate_Make(RifMutateLevel const &level, RifMutateChange const &c, std::vector<uint8_t> *file)
{
	std::vector<uint8_t> bytes;

	if (!RifMutate_ChangeFits(level, c))
	{
		return false;
	}

	switch (c.kind)
	{
	case kRifMutateDrop:
	case kRifMutateDouble:
	case kRifMutateSwap:
	case kRifMutateMove:
		RifMutate_WriteTree(level, -1, c.kind == kRifMutateDrop ? c.chunk : -1, c.kind == kRifMutateDouble ? c.chunk : -1,
			c.kind == kRifMutateSwap ? c.chunk : -1, c.kind == kRifMutateSwap ? c.other : -1,
			c.kind == kRifMutateMove ? c.chunk : -1, c.kind == kRifMutateMove ? c.other : -1, &bytes);
		break;
	case kRifMutateSize:
	case kRifMutateNumber:
		bytes = level.bytes;

		if (c.chunk < 0 || level.chunks[(size_t)c.chunk].at + c.at + 4 > bytes.size())
		{
			return false;
		}

		RifMutate_WriteInt(&bytes[level.chunks[(size_t)c.chunk].at + c.at], c.value);
		break;
	case kRifMutateNameEnd:
	{
		bytes = level.bytes;

		if (c.chunk < 0)
		{
			return false;
		}

		RifMutateChunk const &one = level.chunks[(size_t)c.chunk];

		for (size_t i = c.at; i < one.size; i++)
		{
			bytes[one.at + i] = 'A';
		}

		break;
	}
	case kRifMutatePackMark:
	case kRifMutatePackSize:
	case kRifMutatePackUnpacked:
		bytes = level.bytes;
		break;
	}

	if (!level.packed)
	{
		if (c.kind == kRifMutatePackMark || c.kind == kRifMutatePackSize || c.kind == kRifMutatePackUnpacked)
		{
			return false;   // a level that isn't packed has no package to change
		}

		file->swap(bytes);
		return true;
	}

	if (!RifMutate_Pack(bytes, file))
	{
		return false;
	}

	switch (c.kind)
	{
	case kRifMutatePackMark:
		(*file)[7] = '2';   // "REBCRIF2": a mark the game doesn't know
		break;
	case kRifMutatePackSize:
		RifMutate_WriteInt(&(*file)[offsetof(HuffmanPackage, CompressedDataSize)], c.value);
		break;
	case kRifMutatePackUnpacked:
		RifMutate_WriteInt(&(*file)[offsetof(HuffmanPackage, UncompressedDataSize)], c.value);
		break;
	default:
		break;
	}

	return true;
}

#endif
