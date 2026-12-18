// The layout stamp in a saved game: which kind of build made the save, so a build of another kind never loads it half way. Written
// 2026-12-15 by Melanikus for the AvP port (the Linux build: a small stamp, so a build that doesn't match refuses the save whole, with a plain
// message). This file has only the rules, with nothing of the game's in them, so a
// test can try every case (save_layout_test). savegame.cpp writes the stamp and holds a load to it.
//
// WHY. A save is the bytes of the game's structs as they sit in memory, so a save's size and shape depend on the build that wrote it: on a
// 64-bit build 28 kinds of block are bigger than on the Windows 32-bit one (a pointer is 8 bytes there). Each block's loader checks its size
// and skips a block of the wrong size without a word, so a save from another kind of build would load with half its game missing. With the
// stamp it isn't loaded at all, and the log says why.
//
// WHAT'S IN IT. One 32-bit number, the layout id: what this build's own types are like. Whether a pointer and a long are 8 bytes, where a
// double sits in a struct, how bit-fields of mixed types are packed, whether a plain char is unsigned, how big an enum is. Two builds that
// answer these the same way lay the game's structs out the same way, so they read each other's saves. The number is made by the compiler
// from probe types below, not written by hand, so it can't be wrong for the build that has it.
//
// WHO WRITES IT. A build whose layout isn't the Windows 32-bit one (kSaveLayoutWindows32Id), right after the level record. The Windows
// 32-bit build writes none, so every save it makes is the very bytes it always was, and an older AvPx still loads it. A save with no
// stamp therefore is a Windows 32-bit save, and the build that loads it holds it to that: the Windows 32-bit build takes it, another kind
// of build refuses it.
//
// WHAT IT CAN'T DO. It doesn't make saves work from one kind of build to another; it makes them fail plainly instead of half. (Making the
// blocks the same bytes on every build, one kind at a time, is the next step, and when a kind is done its bits stop mattering.) And whoever
// edits a save can edit the stamp too: it stops the honest mistake. The loader's own checks stand against a save made to do harm.
//
// READ AS HOSTILE (AVP Tao 3). A stamp is exactly 4 bytes after its block's header. Any other size refuses the whole save. The numbers in
// the log are only hex digits made here, never text from the save.

#ifndef SAVE_LAYOUT_H
#define SAVE_LAYOUT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string>

// The first kind of layout id: made from the types below. If a later change makes the blocks the same on every build, that change is a
// new format number, and the new numbers say so.
uint32_t const kSaveLayoutFormat = 1;

// Types the compiler lays out the way it lays out the game's saved structs (a struct with a char then a double, bit-fields of two
// types), so the id comes from the compiler itself
namespace SaveLayoutProbe
{
	struct DoubleAfterChar
	{
		char c;
		double d;
	};

	// MSVC starts a new unit when a bit-field's type changes, and gcc doesn't unless it is given -mms-bitfields: 6 bytes against 2
	struct MixedBitFields
	{
		unsigned short a : 12;
		unsigned char b : 1;
		unsigned short c : 3;
	};

	enum PlainEnum
	{
		kOnlyOne
	};
}

// What this build's types are like, as one number: the format in the top half, one bit for each thing that can differ in the low half
constexpr uint32_t SaveLayout_ThisBuildsId()
{
	return (kSaveLayoutFormat << 16)
		| (sizeof(void *) == 8 ? 0x01u : 0u)                                          // a pointer is 8 bytes
		| (sizeof(long) == 8 ? 0x02u : 0u)                                            // a long is 8 bytes (4 on Windows, even 64-bit)
		| (offsetof(SaveLayoutProbe::DoubleAfterChar, d) == 8 ? 0x04u : 0u)          // a double sits on a multiple of 8 in a struct
		| (sizeof(SaveLayoutProbe::MixedBitFields) > 2 ? 0x08u : 0u)                  // bit-fields of two types are not packed together
		| (static_cast<char>(-1) > 0 ? 0x10u : 0u)                                    // a plain char is unsigned (the game is built with /J)
		| (sizeof(SaveLayoutProbe::PlainEnum) == 4 ? 0x20u : 0u);                    // an enum is 4 bytes
}

// The layout id of the Windows 32-bit game (MSVC x86), the one every save made before the stamp has
uint32_t const kSaveLayoutWindows32Id = (kSaveLayoutFormat << 16) | 0x3Cu;

#if defined(_MSC_VER) && defined(_M_IX86) && defined(_CHAR_UNSIGNED)
static_assert(SaveLayout_ThisBuildsId() == kSaveLayoutWindows32Id, "the Windows 32-bit layout id is what the compiler says it is");
#endif

// The stamp, exactly as it's stored in the save after its block's header. Only bytes, so it's the same on every machine and compiler.
struct SaveLayoutRecord
{
	uint8_t id[4];   // the layout id, its lowest byte first
};

static_assert(sizeof(SaveLayoutRecord) == 4, "a layout stamp is 4 bytes, with nothing between its parts");

// Whether a build with this id writes a stamp: every one but the Windows 32-bit one, whose saves have none
inline bool SaveLayout_WritesAStamp(uint32_t mine)
{
	return mine != kSaveLayoutWindows32Id;
}

inline void SaveLayout_Make(uint32_t id, SaveLayoutRecord *out)
{
	if (!out)
	{
		return;
	}

	out->id[0] = static_cast<uint8_t>(id);
	out->id[1] = static_cast<uint8_t>(id >> 8);
	out->id[2] = static_cast<uint8_t>(id >> 16);
	out->id[3] = static_cast<uint8_t>(id >> 24);
}

// Why a stamp read from a save was refused, or that it wasn't
enum SaveLayoutRefusal
{
	kSaveLayoutRead,
	kSaveLayoutWrongSize   // the block isn't exactly a stamp's size
};

// Reads a stamp from a save: the bytes of it, the block after its header. id is the number only for kSaveLayoutRead, and 0 otherwise.
inline SaveLayoutRefusal SaveLayout_Read(const void *bytes, size_t size, uint32_t *id)
{
	if (id)
	{
		*id = 0;
	}

	if (!bytes || size != sizeof(SaveLayoutRecord) || !id)
	{
		return kSaveLayoutWrongSize;
	}

	const uint8_t *b = static_cast<const uint8_t *>(bytes);
	*id = static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) | (static_cast<uint32_t>(b[2]) << 16) | (static_cast<uint32_t>(b[3]) << 24);
	return kSaveLayoutRead;
}

inline std::string SaveLayout_RefusalWords(SaveLayoutRefusal refusal)
{
	switch (refusal)
	{
		case kSaveLayoutRead:
			return "its layout stamp was read";

		case kSaveLayoutWrongSize:
			return "its layout stamp isn't the size a stamp is";
	}

	return "its layout stamp was refused";
}

// A number as 8 hex digits, made here: the log's words never hold text from a save
inline std::string SaveLayout_Hex(uint32_t number)
{
	static const char digits[] = "0123456789ABCDEF";
	std::string out(8, '0');

	for (int i = 7; i >= 0; i--)
	{
		out[i] = digits[number & 0xF];
		number >>= 4;
	}

	return out;
}

// What the load does with a save, as far as its layout goes
struct SaveLayoutVerdict
{
	bool loads;        // false: the whole save is refused, and nothing of it is loaded
	size_t consumed;   // the bytes of the stamp's block, to be passed over (0 when there was none)
	std::string words; // the log's line
};

// The decision, for the load. stampIsNext: the next block in the save, after the level record, is a stamp. blockBytes: that block's whole
// size, its header too. body and bodyBytes: what's after the header, as far as the save really holds it. mine: this build's layout id.
// A save with no stamp is a Windows 32-bit save: this build takes it when it is one too, and refuses it when it isn't.
inline SaveLayoutVerdict SaveLayout_Judge(bool stampIsNext, size_t blockBytes, const void *body, size_t bodyBytes, uint32_t mine)
{
	SaveLayoutVerdict verdict;
	verdict.loads = false;
	verdict.consumed = 0;

	uint32_t saved = kSaveLayoutWindows32Id;
	bool hadStamp = false;

	if (stampIsNext)
	{
		SaveLayoutRefusal const read = SaveLayout_Read(body, bodyBytes, &saved);

		if (read != kSaveLayoutRead)
		{
			verdict.words = std::string("save: not loaded: ") + SaveLayout_RefusalWords(read);
			return verdict;
		}

		hadStamp = true;
		verdict.consumed = blockBytes;
	}

	if (saved == mine)
	{
		verdict.loads = true;
		verdict.words = hadStamp ? std::string("save: its layout stamp is this build's (") + SaveLayout_Hex(mine) + ")"
			: std::string("save: this save has no layout stamp, so it is a Windows 32-bit save, and this build reads those (") + SaveLayout_Hex(mine) + ")";
		return verdict;
	}

	verdict.consumed = 0;
	verdict.words = std::string("save: not loaded: it was made by a build with another layout (the save's is ") + SaveLayout_Hex(saved) +
		(hadStamp ? "" : ", the Windows 32-bit one, as it has no stamp") + ", this build's is " + SaveLayout_Hex(mine) +
		"), and a save from another kind of build can't be read by this one yet";
	return verdict;
}

#endif
