// The test of the save file's one layout (avpx/game/levels/save_layout_map.h and save_layout_convert.h). Written 2026-12-22 for the AvP port ("saves load
// everywhere": one save file for every build).
//
// WHAT IT TESTS. The conversion itself, on made-up kinds whose native and file places are written out here as numbers, so every build (32-bit, 64-bit, Linux,
// Windows) runs the same cases and none depends on what the build's own structs look like:
//   - a pointer (8 bytes native, 4 in the file) is written as 0 and is 0 when read; the bytes around it and the stretches between regions keep their places;
//   - an integer (a long of 8 bytes native, 4 in the file) is narrowed and widened again, signed with its sign and unsigned without one;
//   - a unit of bit-fields keeps only its member bits: every other bit is 0 in the file, and a bit that is padding in a hostile file is never taken;
//   - padding bytes are 0 in the file and 0 when read, whatever the source held;
//   - a nested struct is converted by its own map, and a padding gap that a 64-bit struct has in front of it is left out;
//   - a whole body of blocks: blocks without a map are copied as they are, a block with a map is rewritten and its size says its new size, both ways, and
//     what comes back is what went in (except pointers and padding, which are 0);
//   - hostile input: a body that ends inside a header, a size below the header's, a size past the body, a mapped block of the wrong size (short, long, empty),
//     a size that is negative or huge, and 3,000 bodies of random bytes: each is refused in words or converted, never read past its end, and never hangs.
// And the soundness check of a map (SaveLayout_KindIsSound): what a good map is, and the faults that make a map unsound.
//
// HOW IT RUNS. tests/build.ps1 compiles this with tests/save_layout_map_test.args, and the program gives back a non-zero result if any check failed. It needs no
// game files. The real kinds' maps are tried in the game itself (SaveLayout_CheckKinds at its start, and a save made by one build and loaded by another).

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "save_layout_map.h"
#include "save_layout_convert.h"

// the shared maps are declared extern by save_layout_map.h and defined in save_layout_map.cpp, which this test does not link: stand-ins with the same names
static constexpr SaveLayoutRegion kStandInDynamicsRegions[] = { SaveLayoutRegion{ 8u, 8u, 8u, 4u, kSaveLayoutPointer, nullptr, 0 } };
extern constexpr SaveLayoutKind kSaveLayoutDynamicsKind = SaveLayoutKind{ 24u, 16u, kStandInDynamicsRegions, 1u };
extern constexpr SaveLayoutKind kSaveLayoutDamageKind = SaveLayoutKind{ 0u, 0u, nullptr, 0u };
extern constexpr SaveLayoutKind kSaveLayoutObstructionKind = SaveLayoutKind{ 0u, 0u, nullptr, 0u };

static int checksFailed = 0;
static int checksRun = 0;

static void Check(bool good, const char *what)
{
	checksRun++;

	if (!good)
	{
		checksFailed++;
		printf("FAILED: %s\n", what);
	}
}

static void Put32(std::vector<uint8_t> &bytes, size_t at, int32_t value) { memcpy(bytes.data() + at, &value, 4); }
static int32_t Get32(const std::vector<uint8_t> &bytes, size_t at) { int32_t v; memcpy(&v, bytes.data() + at, 4); return v; }

// ---- a made-up kind that has every kind of region: native 80 bytes (a 64-bit layout), file 56 bytes (the 32-bit one) -----------------------------------
//   native  0..20 header (the game's strategy header: type, size, behaviour 77, 8 letters of name)
//   native 20..24 an int that stays (file 20..24)
//   native 24..32 a pointer (file 24..28)                                   <- 8 bytes become 4
//   native 32..40 a long, signed (file 28..32)                              <- 8 bytes become 4
//   native 40..44 an int (file 32..36)
//   native 44..48 a unit of bit-fields keeping bits 0 to 2 (file 36..40)
//   native 48..50 two padding bytes (file 40..42)
//   native 50..52 a short (file 42..44)
//   native 52..56 an int (file 44..48)
//   native 56..64 an unsigned long (file 48..52)                            <- 8 bytes become 4
//   native 64..80 a nested block of 16 native bytes, 8 in the file (file 52..60) -> the file is 60 bytes
static constexpr SaveLayoutRegion kInnerRegions[] =
{
	SaveLayoutRegion{ 4u, 8u, 4u, 4u, kSaveLayoutPointer, nullptr, 0 },   // native 4..12 (8 bytes), file 4..8
};
static constexpr SaveLayoutKind kInner = SaveLayoutKind{ 16u, 8u, kInnerRegions, 1u };

static constexpr SaveLayoutRegion kMadeUpRegions[] =
{
	SaveLayoutRegion{ 24u, 8u, 24u, 4u, kSaveLayoutPointer, nullptr, 0 },
	SaveLayoutRegion{ 32u, 8u, 28u, 4u, kSaveLayoutSignedInt, nullptr, 0 },
	SaveLayoutRegion{ 44u, 4u, 36u, 4u, kSaveLayoutBits, nullptr, 0x7u },
	SaveLayoutRegion{ 48u, 2u, 40u, 2u, kSaveLayoutPad, nullptr, 0 },
	SaveLayoutRegion{ 56u, 8u, 48u, 4u, kSaveLayoutUnsignedInt, nullptr, 0 },
	SaveLayoutRegion{ 64u, 16u, 52u, 8u, kSaveLayoutNested, &kInner, 0 },
};
static constexpr SaveLayoutKind kMadeUp = SaveLayoutKind{ 80u, 60u, kMadeUpRegions, 6u };
static_assert(sizeof(void *) == 4 || SaveLayout_KindIsSound(kMadeUp), "on a 64-bit build the made-up 64-bit kind is a sound map");

// a made-up kind whose native size is the same as the file's, for the cases that must hold on every build
static constexpr SaveLayoutRegion kSameRegions[] =
{
	SaveLayoutRegion{ 12u, 4u, 12u, 4u, kSaveLayoutPointer, nullptr, 0 },
	SaveLayoutRegion{ 20u, 4u, 20u, 4u, kSaveLayoutBits, nullptr, 0xFFu },
};
static constexpr SaveLayoutKind kSame = SaveLayoutKind{ 32u, 32u, kSameRegions, 2u };
static_assert(SaveLayout_KindIsSound(kSame), "the same-size made-up kind is sound");

// a made-up kind with bytes the save never writes (8 here, 4 in the file) and a row of three of the inner kind: native 20..28 zero (file 20..24), native 28..76 the row (file 24..48)
static constexpr SaveLayoutRegion kRowRegions[] =
{
	SaveLayoutRegion{ 20u, 8u, 20u, 4u, kSaveLayoutPad, nullptr, 0 },
	SaveLayoutRegion{ 28u, 48u, 24u, 24u, kSaveLayoutNested, &kInner, 0, 3u },
};
static constexpr SaveLayoutKind kRow = SaveLayoutKind{ 76u, 48u, kRowRegions, 2u };
static_assert(sizeof(void *) == 4 || SaveLayout_KindIsSound(kRow), "on a 64-bit build the made-up row kind is a sound map");
// THE ONCE-GATE's two walks (SaveLayout_TableIsSound): the real walk of a kind (SaveLayout_KindIsConsistent) over a table of one kind whose nested region has no
// inner kind, and over the sound made-up kind; each counts how often it runs
static constexpr SaveLayoutRegion kNoInnerRegions[] = { SaveLayoutRegion{ 64u, 16u, 52u, 8u, kSaveLayoutNested, nullptr, 0 } };
static constexpr SaveLayoutKind kNoInner = SaveLayoutKind{ 80u, 60u, kNoInnerRegions, 1u };
static int walksOfTheBadTable = 0, walksOfTheSoundTable = 0;

static bool WalkTheTableWithNoInner(std::string *why)
{
	walksOfTheBadTable++;
	return SaveLayout_KindIsConsistent(kNoInner, why);
}

static bool WalkTheSoundTable(std::string *why)
{
	walksOfTheSoundTable++;
	return SaveLayout_KindIsConsistent(kMadeUp, why);
}

static const int kBehaviourRow = 79;

static const int kBehaviourMadeUp = 77;
static const int kBehaviourSame = 78;
static const int kStrategyType = 5;
static const int kOtherType = 9;

static const SaveLayoutKind *KindOf(int behaviour)
{
	return behaviour == kBehaviourMadeUp ? &kMadeUp : behaviour == kBehaviourSame ? &kSame : nullptr;
}

static std::vector<uint8_t> StrategyBlock(const SaveLayoutKind &kind, bool nativeSide, int behaviour, uint8_t fill)
{
	std::vector<uint8_t> b(nativeSide ? kind.nativeSize : kind.fileSize, fill);
	Put32(b, 0, kStrategyType);
	Put32(b, 4, (int32_t)b.size());
	Put32(b, 8, behaviour);
	return b;
}

int main()
{
	// ---- the body this build's loaders read has zeros after it
	{
		std::vector<uint8_t> source(100);

		for (size_t i = 0; i < source.size(); i++)
		{
			source[i] = (uint8_t)(i + 1);
		}

		const size_t spare = 65536;
		std::vector<uint8_t> room(source.size() + spare + 16, 0xAB);   // dirty, with 16 more bytes that must stay as they are
		SaveLayout_CopyWithSpare(source.data(), source.size(), room.data(), spare);

		bool bodyKept = memcmp(room.data(), source.data(), source.size()) == 0;
		bool spareZero = true;

		for (size_t i = source.size(); i < source.size() + spare; i++)
		{
			spareZero = spareZero && room[i] == 0;
		}

		bool beyondUntouched = true;

		for (size_t i = source.size() + spare; i < room.size(); i++)
		{
			beyondUntouched = beyondUntouched && room[i] == 0xAB;
		}

		Check(bodyKept, "the converted body is copied as it is");
		Check(spareZero, "and 65536 bytes of zeros follow it, over whatever the room held");
		Check(beyondUntouched, "and nothing after those is written");

		std::vector<uint8_t> none(spare + 4, 0xAB);
		SaveLayout_CopyWithSpare(nullptr, 0, none.data(), spare);
		bool emptyOk = true;

		for (size_t i = 0; i < spare; i++)
		{
			emptyOk = emptyOk && none[i] == 0;
		}

		Check(emptyOk && none[spare] == 0xAB, "an empty body is zeros the same");
	}

	// ---- a block does not grow past kSaveLayoutMostGrowth times its own size
	{
		std::string why;
		std::vector<uint8_t> out;
		static constexpr SaveLayoutKind huge = SaveLayoutKind{ 200u, 40u, nullptr, 0u };   // a map that makes 200 bytes of 40 (not a sound kind: the cap does not ask)
		auto hugeKindOf = [](int behaviour) -> const SaveLayoutKind * { return behaviour == kBehaviourMadeUp ? &huge : nullptr; };
		std::vector<uint8_t> block(40, 0);
		Put32(block, 0, kStrategyType);
		Put32(block, 4, 40);
		Put32(block, 8, kBehaviourMadeUp);
		Check(!SaveLayout_ConvertBody(false, kStrategyType, hugeKindOf, block.data(), block.size(), &out, &why) && why.find("times as many") != std::string::npos && out.empty(), "a block that would be made more than twice its size is refused, in words");
	}

	// ---- the consistency of nested kinds (what the compiler cannot see: the inner kind is another file's object)
	{
		std::string why;
		Check(SaveLayout_KindIsConsistent(kMadeUp, &why), "a kind whose nested region has the inner kind's sizes is consistent");
		Check(SaveLayout_KindIsConsistent(kRow, &why), "a kind with a row of an inner kind, sizes times the count, is consistent");

		static constexpr SaveLayoutRegion wrongInner[] = { SaveLayoutRegion{ 64u, 16u, 52u, 9u, kSaveLayoutNested, &kInner, 0 } };   // the file size says 9, the inner kind's is 8
		static constexpr SaveLayoutRegion wrongRow[] = { SaveLayoutRegion{ 28u, 48u, 24u, 16u, kSaveLayoutNested, &kInner, 0, 3u } };   // three of 8 bytes in the file are 24, not 16
		static constexpr SaveLayoutRegion noInner[] = { SaveLayoutRegion{ 64u, 16u, 52u, 8u, kSaveLayoutNested, nullptr, 0 } };
		Check(!SaveLayout_KindIsConsistent(SaveLayoutKind{ 80u, 60u, wrongInner, 1u }, &why) && !why.empty(), "a nested region with the wrong file size is not consistent, in words");
		Check(!SaveLayout_KindIsConsistent(SaveLayoutKind{ 80u, 60u, wrongRow, 1u }, &why), "a row whose sizes are not the inner kind's times the count is not consistent");
		Check(!SaveLayout_KindIsConsistent(SaveLayoutKind{ 80u, 60u, noInner, 1u }, &why) && why.find("has no inner kind") != std::string::npos, "a nested region with no inner kind is not consistent, and the words say it has none");
		Check(!SaveLayout_KindIsConsistent(SaveLayoutKind{ 80u, 60u, kMadeUpRegions, 6u, &kMadeUp }, &why), "an older shape that is not shorter is not consistent");
	}

	// ---- the soundness check
	{
		Check(SaveLayout_KindIsSound(kSame), "a kind whose regions sit where they say is sound");

		static constexpr SaveLayoutRegion outOfOrder[] = { SaveLayoutRegion{ 20u, 4u, 20u, 4u, kSaveLayoutBits, nullptr, 1u }, SaveLayoutRegion{ 12u, 4u, 12u, 4u, kSaveLayoutPointer, nullptr, 0 } };
		static constexpr SaveLayoutRegion past[] = { SaveLayoutRegion{ 30u, 4u, 30u, 4u, kSaveLayoutPointer, nullptr, 0 } };
		static constexpr SaveLayoutRegion overlap[] = { SaveLayoutRegion{ 12u, 4u, 12u, 4u, kSaveLayoutPointer, nullptr, 0 }, SaveLayoutRegion{ 14u, 4u, 14u, 4u, kSaveLayoutPointer, nullptr, 0 } };
		static constexpr SaveLayoutRegion badPointer[] = { SaveLayoutRegion{ 12u, 4u, 12u, 3u, kSaveLayoutPointer, nullptr, 0 } };
		static constexpr SaveLayoutRegion noBits[] = { SaveLayoutRegion{ 12u, 4u, 12u, 4u, kSaveLayoutBits, nullptr, 0 } };

		Check(!SaveLayout_KindIsSound(SaveLayoutKind{ 32u, 32u, outOfOrder, 2u }), "regions out of order are unsound");
		Check(!SaveLayout_KindIsSound(SaveLayoutKind{ 32u, 32u, past, 1u }), "a region past the struct's end is unsound");
		Check(!SaveLayout_KindIsSound(SaveLayoutKind{ 32u, 32u, overlap, 2u }), "regions that overlap are unsound");
		Check(!SaveLayout_KindIsSound(SaveLayoutKind{ 32u, 32u, badPointer, 1u }), "a pointer that is not 4 bytes in the file is unsound");
		Check(!SaveLayout_KindIsSound(SaveLayoutKind{ 32u, 32u, noBits, 1u }), "a unit of bits that keeps no bit is unsound");
		Check(!SaveLayout_KindIsSound(SaveLayoutKind{ 40u, 32u, kSameRegions, 2u }), "a stretch that is 8 bytes longer in the struct than in the file is more than padding");

		// WHERE A NESTED REGION'S INNER KIND IS ASKED FOR: not by the constant check (under the undefined-behaviour sanitizer gcc will not take "another file's
		// object is not at address 0" as a constant), but where the table is walked, by the consistency check. A nested region with no inner kind is
		// therefore sound to the first and refused by the second
		// (the same places and sizes in both layouts, as a 32-bit build asks of every region: only the missing inner kind is wrong with it)
		static constexpr SaveLayoutRegion noInnerKind[] = { SaveLayoutRegion{ 8u, 8u, 8u, 8u, kSaveLayoutNested, nullptr, 0 } };
		std::string why;
		Check(SaveLayout_KindIsSound(SaveLayoutKind{ 32u, 32u, noInnerKind, 1u }) && !SaveLayout_KindIsConsistent(SaveLayoutKind{ 32u, 32u, noInnerKind, 1u }, &why) && !why.empty(),
			"a nested region with no inner kind passes the constant check, which asks only its sizes, and the consistency check refuses it in words");
	}

	// ---- one block, native -> file -> native, on the made-up 64-bit kind (it needs no 64-bit build: only numbers)
	{
		std::vector<uint8_t> native = StrategyBlock(kMadeUp, true, kBehaviourMadeUp, 0xAB);

		memset(native.data() + 20, 0xCD, 4);   // the int that stays
		memset(native.data() + 24, 0xEE, 8);   // the pointer: a live address
		int64_t signedLong = -5;
		memcpy(native.data() + 32, &signedLong, 8);
		Put32(native, 40, 0x12345678);
		Put32(native, 44, (int32_t)0xFFFFFFFFu);   // every bit of the unit set
		native[48] = 0x99;   // padding: old heap bytes
		native[49] = 0x98;
		native[50] = 0x11;
		native[51] = 0x22;
		Put32(native, 52, 0x0A0B0C0D);
		uint64_t unsignedLong = 0xFFFFFFFFull;
		memcpy(native.data() + 56, &unsignedLong, 8);
		memset(native.data() + 64, 0x77, 16);   // the nested block
		memset(native.data() + 68, 0xEE, 8);    // its pointer

		std::vector<uint8_t> file(kMadeUp.fileSize, 0x5A);
		SaveLayout_KindToFile(kMadeUp, native.data(), file.data());

		Check(Get32(file, 0) == kStrategyType && Get32(file, 8) == kBehaviourMadeUp, "the header's type and behaviour are copied");
		Check(file[20] == 0xCD && file[23] == 0xCD, "the int that stays is copied");
		Check(Get32(file, 24) == 0, "a pointer is written as 0, not as the address it held");
		Check(Get32(file, 28) == -5, "a signed long is narrowed with its sign");
		Check(Get32(file, 32) == 0x12345678, "an int after them is where the file puts it");
		Check(Get32(file, 36) == 0x7, "a unit of bit-fields keeps only the bits that are members");
		Check(file[40] == 0 && file[41] == 0, "padding bytes are 0 in the file, whatever the struct held");
		Check(file[42] == 0x11 && file[43] == 0x22, "a short after the padding is copied");
		Check(Get32(file, 44) == 0x0A0B0C0D, "the int after it is copied");
		Check(Get32(file, 48) == (int32_t)0xFFFFFFFFu, "an unsigned long is narrowed to its low 32 bits");
		Check(file[52] == 0x77 && file[55] == 0x77 && Get32(file, 56) == 0, "a nested block's stretch is copied and its pointer is 0");

		std::vector<uint8_t> back(kMadeUp.nativeSize, 0xAA);
		SaveLayout_KindToNative(kMadeUp, file.data(), back.data());

		Check(back[20] == 0xCD && Get32(back, 40) == 0x12345678 && Get32(back, 52) == 0x0A0B0C0D, "what is copied comes back where the struct has it");
		Check(Get32(back, 24) == 0 && Get32(back, 28) == 0, "a pointer is 0 when read");
		memcpy(&signedLong, back.data() + 32, 8);
		Check(signedLong == -5, "a signed long is widened with its sign");
		memcpy(&unsignedLong, back.data() + 56, 8);
		Check(unsignedLong == 0xFFFFFFFFull, "an unsigned long is widened without one");
		Check(Get32(back, 44) == 0x7, "a unit of bit-fields comes back with only its member bits");
		Check(back[48] == 0 && back[49] == 0, "padding is 0 in a struct that was read");
		Check(back[64] == 0x77 && back[67] == 0x77 && Get32(back, 68) == 0, "a nested block comes back with its pointer 0");

		// a hostile file: every bit of every unit set, all padding set
		std::vector<uint8_t> hostile(kMadeUp.fileSize, 0xFF);
		std::vector<uint8_t> into(kMadeUp.nativeSize, 0x33);
		SaveLayout_KindToNative(kMadeUp, hostile.data(), into.data());
		Check(Get32(into, 44) == 0x7 && into[48] == 0 && into[49] == 0 && Get32(into, 24) == 0 && Get32(into, 28) == 0 && Get32(into, 32) == -1 && Get32(into, 36) == -1, "a bit or a pad byte the file has in the wrong place is not taken");
	}

	// ---- a whole body
	{
		std::vector<uint8_t> body;
		const std::vector<uint8_t> plain = [] { std::vector<uint8_t> b(24, 0x11); Put32(b, 0, kOtherType); Put32(b, 4, 24); return b; }();
		const std::vector<uint8_t> mapped = StrategyBlock(kMadeUp, true, kBehaviourMadeUp, 0x22);
		const std::vector<uint8_t> same = StrategyBlock(kSame, true, kBehaviourSame, 0x33);
		const std::vector<uint8_t> unknown = []{ std::vector<uint8_t> b(40, 0x44); Put32(b, 0, kStrategyType); Put32(b, 4, 40); Put32(b, 8, 99); return b; }();

		for (const std::vector<uint8_t> *b : { &plain, &mapped, &same, &unknown, &plain })
		{
			body.insert(body.end(), b->begin(), b->end());
		}

		std::vector<uint8_t> file;
		std::string why;

		Check(SaveLayout_ConvertBody(true, kStrategyType, &KindOf, body.data(), body.size(), &file, &why), "a body of five blocks converts to the file's layout");
		Check(file.size() == 24 + kMadeUp.fileSize + kSame.fileSize + 40 + 24, "the file's body has each block at its file size");
		Check(Get32(file, 24 + 4) == (int32_t)kMadeUp.fileSize, "a rewritten block's own size says its new size");
		Check(Get32(file, 4) == 24 && Get32(file, 24 + kMadeUp.fileSize + kSame.fileSize + 4) == 40, "a block with no map keeps its size");

		std::vector<uint8_t> back;
		Check(SaveLayout_ConvertBody(false, kStrategyType, &KindOf, file.data(), file.size(), &back, &why), "and back to this build's layout");
		Check(back.size() == body.size(), "the body is as long as it was");
		Check(Get32(back, 24 + 4) == (int32_t)kMadeUp.nativeSize, "a block read back has its native size");
		Check(memcmp(back.data(), body.data(), 24) == 0 && memcmp(back.data() + back.size() - 24, body.data() + body.size() - 24, 24) == 0 && memcmp(back.data() + back.size() - 24 - 40, unknown.data(), 40) == 0, "the blocks that have no map are the same bytes");
	}

	// ---- hostile bodies
	{
		std::vector<uint8_t> out;
		std::string why;
		const std::vector<uint8_t> good = StrategyBlock(kMadeUp, true, kBehaviourMadeUp, 0);

		Check(SaveLayout_ConvertBody(true, kStrategyType, &KindOf, nullptr, 0, &out, &why) && out.empty(), "an empty body converts to an empty body");

		for (size_t cut : { (size_t)1, (size_t)4, (size_t)7 })
		{
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, good.data(), cut, &out, &why) && !why.empty() && out.empty(), "a body that ends inside a header is refused, in words, and gives nothing");
		}

		{
			std::vector<uint8_t> b = good;
			Put32(b, 4, 4);
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, b.data(), b.size(), &out, &why), "a size below the header's own is refused");
			Put32(b, 4, 0);
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, b.data(), b.size(), &out, &why), "a size of 0 is refused (it would never advance)");
			Put32(b, 4, -1);
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, b.data(), b.size(), &out, &why), "a negative size is refused");
			Put32(b, 4, 0x7FFFFFFF);
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, b.data(), b.size(), &out, &why), "a size past the body is refused");
			Put32(b, 4, (int32_t)b.size() + 1);
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, b.data(), b.size(), &out, &why), "a size one byte past the body is refused");
		}

		{
			std::vector<uint8_t> file = StrategyBlock(kMadeUp, false, kBehaviourMadeUp, 0);
			std::vector<uint8_t> shorter(file.begin(), file.end() - 4);
			std::vector<uint8_t> longer = file;
			longer.insert(longer.end(), 4, 0);
			Put32(shorter, 4, (int32_t)shorter.size());
			Put32(longer, 4, (int32_t)longer.size());

			Check(!SaveLayout_ConvertBody(false, kStrategyType, &KindOf, shorter.data(), shorter.size(), &out, &why) && why.find("bytes") != std::string::npos, "a block shorter than its kind's file size is refused, in words");
			Check(!SaveLayout_ConvertBody(false, kStrategyType, &KindOf, longer.data(), longer.size(), &out, &why), "a block longer than its kind's file size is refused");
			Check(SaveLayout_ConvertBody(false, kStrategyType, &KindOf, file.data(), file.size(), &out, &why), "a block of exactly its kind's file size is taken");
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, file.data(), file.size(), &out, &why), "a file-sized block is refused when it is a struct's to be (the two sizes differ here)");
		}

		{
			// a strategy block too short to hold its own header (and so its behaviour type) is refused, in words, and nothing is handed back
			std::vector<uint8_t> b(12, 0);
			Put32(b, 0, kStrategyType);
			Put32(b, 4, 12);
			Check(!SaveLayout_ConvertBody(true, kStrategyType, &KindOf, b.data(), b.size(), &out, &why) && why.find("strategy block") != std::string::npos && out.empty(), "a strategy block with no room for its own header is refused, in words");
		}

		// the row kind (64-bit layouts only: on a 32-bit build native and file are one, and this kind has two sizes)
		if (sizeof(void *) == 8)
		{
			std::vector<uint8_t> native(kRow.nativeSize, 0xFF);
			Put32(native, 0, kStrategyType);
			Put32(native, 4, (int32_t)native.size());
			Put32(native, 8, kBehaviourRow);
			auto rowKindOf = [](int behaviour) -> const SaveLayoutKind * { return behaviour == kBehaviourRow ? &kRow : nullptr; };
			std::vector<uint8_t> toFile;
			std::vector<uint8_t> back;

			Check(SaveLayout_ConvertBody(true, kStrategyType, rowKindOf, native.data(), native.size(), &toFile, &why) && toFile.size() == 48 && Get32(toFile, 4) == 48, "a kind with a row converts to its file size");

			bool zeroed = toFile.size() == 48 && toFile[20] == 0 && toFile[21] == 0 && toFile[22] == 0 && toFile[23] == 0;
			bool rowKept = toFile.size() == 48;

			for (size_t k = 0; rowKept && k < 3; k++)
			{
				const size_t at = 24 + k * 8;
				rowKept = toFile[at] == 0xFF && toFile[at + 1] == 0xFF && toFile[at + 2] == 0xFF && toFile[at + 3] == 0xFF && toFile[at + 4] == 0 && toFile[at + 5] == 0 && toFile[at + 6] == 0 && toFile[at + 7] == 0;
			}

			Check(zeroed, "bytes the save never writes are 0 in the file");
			Check(rowKept, "each member of a row is converted by the inner map: its int kept, its pointer 0");

			Check(SaveLayout_ConvertBody(false, kStrategyType, rowKindOf, toFile.data(), toFile.size(), &back, &why) && back.size() == 76, "a file of the row kind converts back to the native size");

			bool backGood = back.size() == 76 && Get32(back, 4) == 76;

			for (size_t i = 20; backGood && i < 28; i++)
			{
				backGood = back[i] == 0;
			}

			for (size_t k = 0; backGood && k < 3; k++)
			{
				const size_t at = 28 + k * 16;
				backGood = back[at] == 0xFF && back[at + 3] == 0xFF;

				for (size_t i = 4; backGood && i < 16; i++)
				{
					backGood = back[at + i] == 0;
				}
			}

			Check(backGood, "read back, the row has its ints and 0 in every pointer and every byte the file does not hold");

			std::vector<uint8_t> shortRow(toFile.begin(), toFile.end() - 8);
			Put32(shortRow, 4, (int32_t)shortRow.size());
			Check(!SaveLayout_ConvertBody(false, kStrategyType, rowKindOf, shortRow.data(), shortRow.size(), &back, &why), "a row cut short is refused");
		}

		// random bytes: refused or converted, never read past the end (the sanitizers watch this), and never a hang
		uint32_t state = 12345u;
		auto next = [&state]() { state = state * 1664525u + 1013904223u; return state >> 8; };

		for (int round = 0; round < 3000; round++)
		{
			std::vector<uint8_t> noise((size_t)(next() % 400));

			for (uint8_t &b : noise)
			{
				b = (uint8_t)next();
			}

			if (noise.size() >= 12 && (next() & 1))
			{
				Put32(noise, 0, kStrategyType);
				Put32(noise, 4, (int32_t)(next() % (noise.size() + 8)));
				Put32(noise, 8, (next() & 1) ? kBehaviourMadeUp : kBehaviourSame);
			}

			std::vector<uint8_t> result;
			std::string reason;
			SaveLayout_ConvertBody(round & 1, kStrategyType, &KindOf, noise.data(), noise.size(), &result, &reason);
		}

		Check(true, "3,000 bodies of random bytes were all refused or converted without a crash");
	}

	// THE TABLE HELD TO ITSELF ONCE A RUN, IN EVERY BUILD (save_layout_convert.h SaveLayout_TableIsSound; this test is built without AVP_DEBUG_VERSION, as a release is): a
	// table with a nested region that has no inner kind is refused at the gate with the walk's words at every ask, and walked once; a sound table passes at every ask,
	// and is walked once
	{
		SaveLayoutTableCheck bad, sound;
		std::string why1, why2;
		bool first1 = false, first2 = true;
		bool const ask1 = SaveLayout_TableIsSound(&bad, &WalkTheTableWithNoInner, &why1, &first1);
		bool const ask2 = SaveLayout_TableIsSound(&bad, &WalkTheTableWithNoInner, &why2, &first2);

		Check(!ask1 && !ask2 && why1 == why2 && why1.find("not consistent") != std::string::npos && why1.find("has no inner kind") != std::string::npos,
			"the gate: a table with a nested region that has no inner kind is refused, with the walk's words, at the first ask and the second");
		Check(walksOfTheBadTable == 1 && bad.walks == 1 && first1 && !first2, "and it was walked once; the first refusal is the one said in the log");

		std::string unused;
		bool const pass1 = SaveLayout_TableIsSound(&sound, &WalkTheSoundTable, &unused);
		bool const pass2 = SaveLayout_TableIsSound(&sound, &WalkTheSoundTable, &unused);

		Check(pass1 && pass2 && walksOfTheSoundTable == 1 && sound.walks == 1, "the gate: a sound table passes at the first ask and the second, and is walked once");
#ifdef AVP_DEBUG_VERSION
		Check(false, "this test is built as a release is (no AVP_DEBUG_VERSION)");
#endif
	}

	printf("save_layout_map_test: %d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
