// The test of the save file's layout for EVERY kind of block that has a map: 27 kinds (31 behaviour types), in two groups. Written 2026-12-22 for the AvP port ("saves load everywhere",
// save_layout_map.h).
//
// GROUP 1, nine kinds (the predator's energy bolt and the frisbee's bolt, the predator's disc, the spear gun's bolt, the frisbee, the grappling hook, a piece of debris, a
// hierarchical piece of debris, an inanimate object, a platform lift), checked against a golden image: the sizes, the places of the dynamics block, its pointer and every unit
// of bit-fields were MEASURED with MSVC's and GCC's own layout reports (32- and 64-bit, both compilers), not read from the maps.
// GROUP 2, the other eighteen (the alien, the player, the light, the autogun, the corpse, the face hugger, the marine, the predator, the queen, the xenoborg and the eight
// grenade-like kinds): checked against the golden SIZES (the file's, and each 64-bit build's, from the structs' own static_asserts), the table, a golden count of the bits a
// conversion clears (measured on the Windows 32-bit build, where the layout of the file IS the memory: every 64-bit build must clear exactly as many), and the same hostile cases.
// The player has two cases more: the older block of when there were 11 weapon slots, and the row of 14 slots, whose animation state is never saved (0 in the file).
//
// WHAT IT TESTS, on the game's own maps (each kind's map is beside its struct in the game's .cpp files, and this test links those files):
//   - the numbers: each kind's size in the file and in this build's memory;
//   - the table: each behaviour type of a kind names its kind (the frisbee's bolt names the predator's bolt, the molotov the pulse grenade, the M79's three behaviours one kind);
//   - one block from memory to the file: a block of this build's size with every byte 0xAB (group 1) or 0xFF (both groups, where a unit keeps exactly its mask) becomes a block of
//     the file's size in which every byte is the fill except the header, the pointers, the padding, what is never saved and the bits that are no member;
//   - the file back to memory and again to the file: the same bytes, and the memory block has this build's size;
//   - hostile input: a block a byte short or a byte long, a body cut inside the header, a body of 0xFF (its size is -1), a good header over 0xFF (taken: it is only numbers), another
//     kind's behaviour at this size (refused), a behaviour with no map (copied as it is), and, for each kind, random bytes behind a good header: each is refused in words or
//     converted, never read past its end, and what is converted converts back to the same file.
//
// HOW IT RUNS. tests/build.ps1 compiles this with tests/save_layout_kinds_test.args (which compiles the game's own files with it and lets the linker leave out what the test never
// calls) and the program gives back a non-zero result if any check failed. It needs no game files. Each kind's map object (kSaveLayoutX) has to be a symbol the linker can find: a
// map written as `extern constexpr` is not one on MSVC without /Zc:externConstexpr, and every map here would be unresolved and read as zeros.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "dynblock.h"
#include "hmodel.h"
#include "equipment.h"
#include "weapon_slots.h"
#include "savegame.h"
#include "save_layout_map.h"
#include "save_layout_convert.h"

extern const SaveLayoutKind kSaveLayoutPredatorEnergyBolt;
extern const SaveLayoutKind kSaveLayoutPredatorDisc;
extern const SaveLayoutKind kSaveLayoutSpearBolt;
extern const SaveLayoutKind kSaveLayoutFrisbee;
extern const SaveLayoutKind kSaveLayoutGrapple;
extern const SaveLayoutKind kSaveLayoutDebris;
extern const SaveLayoutKind kSaveLayoutHierDebris;
extern const SaveLayoutKind kSaveLayoutInanimateObject;
extern const SaveLayoutKind kSaveLayoutPlatformLift;
extern const SaveLayoutKind kSaveLayoutAlien;
extern const SaveLayoutKind kSaveLayoutPlayer;
extern const SaveLayoutKind kSaveLayoutLightFx;
extern const SaveLayoutKind kSaveLayoutAutogun;
extern const SaveLayoutKind kSaveLayoutCorpse;
extern const SaveLayoutKind kSaveLayoutFaceHugger;
extern const SaveLayoutKind kSaveLayoutMarine;
extern const SaveLayoutKind kSaveLayoutPredator;
extern const SaveLayoutKind kSaveLayoutQueen;
extern const SaveLayoutKind kSaveLayoutXenoborg;
extern const SaveLayoutKind kSaveLayoutGrenade;
extern const SaveLayoutKind kSaveLayoutClusterGrenade;
extern const SaveLayoutKind kSaveLayoutFlareGrenade;
extern const SaveLayoutKind kSaveLayoutProxGrenade;
extern const SaveLayoutKind kSaveLayoutRocket;
extern const SaveLayoutKind kSaveLayoutPPPlasma;
extern const SaveLayoutKind kSaveLayoutPulseGrenade;
extern const SaveLayoutKind kSaveLayoutM79Grenade;

static int checksFailed = 0;
static int checksRun = 0;

static void Check(bool good, const std::string &what)
{
	checksRun++;

	if (!good)
	{
		checksFailed++;
		printf("FAILED: %s\n", what.c_str());
	}
}

static void Put32(std::vector<uint8_t> &bytes, size_t at, int32_t value) { memcpy(bytes.data() + at, &value, 4); }
static int32_t Get32(const std::vector<uint8_t> &bytes, size_t at) { int32_t v; memcpy(&v, bytes.data() + at, 4); return v; }

// one unit of bit-fields in the file: where it is and which of its bits are members
struct Unit
{
	uint32_t at;
	uint32_t keep;
};

// The numbers of one kind, from the layout reports (the 32-bit numbers are the file's; the 64-bit numbers are this build's when it is a 64-bit build)
struct Golden
{
	const char *name;
	const SaveLayoutKind *kind;
	int behaviours[2];     // the behaviour types saved in this block (the second is -1 when there is one)
	uint32_t fileSize;     // MSVC x86 and GCC -m32
	uint32_t nativeSize64; // MSVC x64 and GCC -m64
	uint32_t dynamicsAt;   // the dynamics block's place in the file (the x86 offset)
	uint32_t dynamicsAt64; // and in a 64-bit build's memory
	Unit units[4];         // the units of bit-fields outside the dynamics block (at is 0 when unused)
};

static const uint32_t kDynamicsPointerAt = 168;   // inside the dynamics block: CollisionReportPtr (4 bytes in the file)
static const uint32_t kDynamicsBitsAt = 208;      // inside the dynamics block: the unit of 18 flags
static const uint32_t kDynamicsKeep = 0x0003FFFFu;

static const Golden kGolden[] =
{
	{ "predator energy bolt", &kSaveLayoutPredatorEnergyBolt, { I_BehaviourPredatorEnergyBolt, I_BehaviourFrisbeeEnergyBolt }, 380, 392, 52, 56, { { 40, 0x7FFu } } },
	{ "predator disc", &kSaveLayoutPredatorDisc, { I_BehaviourPredatorDisc_SeekTrack, -1 }, 404, 416, 76, 80, { { 24, 0x7u }, { 68, 0x1u }, { 72, 0xFFu } } },
	{ "spear bolt", &kSaveLayoutSpearBolt, { I_BehaviourSpeargunBolt, -1 }, 420, 432, 92, 96, { { 88, 0x1u } } },
	{ "frisbee", &kSaveLayoutFrisbee, { I_BehaviourFrisbee, -1 }, 380, 392, 52, 56, { { 24, 0x1u }, { 44, 0x1u }, { 48, 0xFFu } } },
	{ "grapple", &kSaveLayoutGrapple, { I_BehaviourGrapplingHook, -1 }, 408, 416, 80, 80, { { 0, 0 } } },
	{ "debris", &kSaveLayoutDebris, { I_BehaviourFragment, -1 }, 392, 400, 64, 64, { { 56, 0x1u }, { 60, 0xFFu } } },
	{ "hierarchical debris", &kSaveLayoutHierDebris, { I_BehaviourHierarchicalFragment, -1 }, 400, 408, 72, 72, { { 64, 0x1u }, { 68, 0xFFu } } },
	{ "inanimate object", &kSaveLayoutInanimateObject, { I_BehaviourInanimateObject, -1 }, 384, 392, 56, 56, { { 48, 0x1u }, { 52, 0xFFu } } },
	{ "platform lift", &kSaveLayoutPlatformLift, { I_BehaviourPlatform, -1 }, 364, 376, 20, 24, { { 0, 0 } } },
};

static const bool kIs64 = sizeof(void *) == 8;

// a strategy block of this size: the game's header (type, size, behaviour type, the 8 letters of a name) and then `fill` in every byte
static std::vector<uint8_t> Block(size_t size, int behaviour, uint8_t fill)
{
	std::vector<uint8_t> b(size, fill);
	Put32(b, 0, (int32_t)SaveBlock_Strategy);
	Put32(b, 4, (int32_t)size);
	Put32(b, 8, behaviour);
	return b;
}

// ---- group 2 -----------------------------------------------------------------------------------------------------------------------------------

struct Other
{
	const char *name;
	const SaveLayoutKind *kind;
	int behaviours[3];        // -1 ends the list
	uint32_t fileSize;        // MSVC x86 and GCC -m32: the file's size
	uint32_t nativeWin64;     // a 64-bit build where a long is 4 bytes (MSVC x64)
	uint32_t nativeLinux64;   // a 64-bit build where a long is 8 bytes (GCC -m64)
	int zeroBits;             // the bits a conversion clears from a block of 0xFF, in the file's bytes from the 12th on: measured on the Windows 32-bit build (where the file's layout is the memory's) with the 0xFF run of this test; -1 says what it is instead of checking it
};

// the sizes are the ones in each struct's own static_assert (kept in a file: they are part of the format, and CI builds hold them on every build)
static const Other kOthers[] =
{
	{ "alien", &kSaveLayoutAlien, { I_BehaviourAlien, -1, -1 }, 480, 488, 488, 125 },
	{ "player", &kSaveLayoutPlayer, { I_BehaviourMarinePlayer, -1, -1 }, 2372, 2840, 3512, 9210 },
	{ "light", &kSaveLayoutLightFx, { I_BehaviourLightFX, -1, -1 }, 40, 40, 56, 0 },
	{ "autogun", &kSaveLayoutAutogun, { I_BehaviourAutoGun, -1, -1 }, 440, 448, 448, 127 },
	{ "corpse", &kSaveLayoutCorpse, { I_BehaviourNetCorpse, -1, -1 }, 432, 440, 440, 132 },
	{ "face hugger", &kSaveLayoutFaceHugger, { I_BehaviourFaceHugger, -1, -1 }, 400, 408, 408, 101 },
	{ "marine", &kSaveLayoutMarine, { I_BehaviourMarine, -1, -1 }, 640, 648, 648, 129 },
	{ "predator", &kSaveLayoutPredator, { I_BehaviourPredator, -1, -1 }, 616, 624, 624, 183 },
	{ "queen", &kSaveLayoutQueen, { I_BehaviourQueenAlien, -1, -1 }, 608, 632, 632, 196 },
	{ "xenoborg", &kSaveLayoutXenoborg, { I_BehaviourXenoborg, -1, -1 }, 692, 704, 704, 216 },
	{ "grenade", &kSaveLayoutGrenade, { I_BehaviourGrenade, -1, -1 }, 356, 368, 368, 46 },
	{ "cluster grenade", &kSaveLayoutClusterGrenade, { I_BehaviourClusterGrenade, -1, -1 }, 356, 368, 368, 46 },
	{ "flare grenade", &kSaveLayoutFlareGrenade, { I_BehaviourFlareGrenade, -1, -1 }, 356, 368, 368, 46 },
	{ "proximity grenade", &kSaveLayoutProxGrenade, { I_BehaviourProximityGrenade, -1, -1 }, 356, 368, 368, 46 },
	{ "rocket", &kSaveLayoutRocket, { I_BehaviourRocket, -1, -1 }, 356, 368, 368, 46 },
	{ "plasma bolt", &kSaveLayoutPPPlasma, { I_BehaviourPPPlasmaBolt, -1, -1 }, 356, 368, 368, 46 },
	{ "pulse grenade (and the molotov)", &kSaveLayoutPulseGrenade, { I_BehaviourPulseGrenade, I_BehaviourMolotov, -1 }, 356, 368, 368, 46 },
	{ "M79 grenade (three behaviours)", &kSaveLayoutM79Grenade, { I_BehaviourM79Grenade, I_BehaviourM79FireGrenade, I_BehaviourM79FragGrenade }, 356, 368, 368, 46 },
};

// the player's weapon slots in the file (measured: the 32-bit layout of PLAYER_WEAPON_DATA, compile-checked here on the 32-bit build below): 128 bytes each, the first at 20;
// the animation state and the pointer after it (48 up to 124) are never saved and are 0 in the file, and a unit of two flags follows (124)
static const uint32_t kSlotsAt = 20;
static const uint32_t kSlotBytes = 128;
static const uint32_t kSlotNeverSavedFrom = 48;
static const uint32_t kSlotNeverSavedTo = 124;
#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(PLAYER_WEAPON_DATA) == kSlotBytes, "a weapon slot is 128 bytes in the file");
static_assert(offsetof(PLAYER_WEAPON_DATA, ShpAnimCtrl) == kSlotNeverSavedFrom, "the animation state starts at 48");
static_assert(offsetof(PLAYER_WEAPON_DATA, TxAnimCtrl) + sizeof(((PLAYER_WEAPON_DATA *)0)->TxAnimCtrl) == kSlotNeverSavedTo, "and the pointer after it ends at 124");
#endif

// the number of bits that are 0, in the bytes from the 12th on (the header's type, size and behaviour are the test's own)
static int ZeroBitsFrom12(const std::vector<uint8_t> &file)
{
	int zero = 0;

	for (size_t i = 12; i < file.size(); i++)
	{
		for (int bit = 0; bit < 8; bit++)
		{
			zero += ((file[i] >> bit) & 1) ? 0 : 1;
		}
	}

	return zero;
}

static uint32_t randomState = 20261222u;
static uint32_t RandomNumber() { randomState = randomState * 1664525u + 1013904223u; return randomState >> 8; }

// A kind's map object is there when it has a size and regions. The program is linked with the linker told to leave out what it never calls, so a map object that no file defined
// (an `extern constexpr` on MSVC without /Zc:externConstexpr) is not a link error but zeros: that is said here, and the kind is not tried
static bool MapIsThere(const SaveLayoutKind *kind)
{
	return kind != nullptr && kind->fileSize != 0 && kind->nativeSize != 0 && kind->regions != nullptr;
}

static void CheckOther(const Other &o)
{
	const std::string name = o.name;

	if (!MapIsThere(o.kind))
	{
		Check(false, name + ": its map object is not there (no file of the program defines it with external linkage)");
		return;
	}

	const uint32_t nativeSize = kIs64 ? (sizeof(long) == 8 ? o.nativeLinux64 : o.nativeWin64) : o.fileSize;
	const int behaviour = o.behaviours[0];

	Check(o.kind->fileSize == o.fileSize, name + ": the file's size is " + std::to_string(o.fileSize));
	Check(o.kind->nativeSize == nativeSize, name + ": this build's size is " + std::to_string(nativeSize));
	Check(SaveLayout_KindIsSound(*o.kind), name + ": the map is sound");

	for (int b : o.behaviours)
	{
		if (b >= 0)
		{
			Check(SaveLayout_KindOfStrategy(b) == o.kind, name + ": behaviour " + std::to_string(b) + " names this kind");
		}
	}

	std::string why;
	std::vector<uint8_t> file;

	// a block of 0xFF in memory: header, name and what is kept stay 0xFF, and the same number of bits are cleared on every build
	{
		std::vector<uint8_t> native = Block(nativeSize, behaviour, 0xFF);
		const bool made = SaveLayout_NativeToFile(native.data(), native.size(), &file, &why);
		Check(made && file.size() == o.fileSize, name + ": a block of this build's size becomes one of the file's size (" + why + ")");

		if (!made || file.size() != o.fileSize)
		{
			return;
		}

		Check(Get32(file, 0) == (int32_t)SaveBlock_Strategy && Get32(file, 4) == (int32_t)o.fileSize && Get32(file, 8) == behaviour, name + ": the header is right (type, the file's size, behaviour)");

		bool nameKept = true;

		for (size_t i = 12; i < kSaveLayoutStrategyHeaderBytes; i++)
		{
			nameKept = nameKept && file[i] == 0xFF;
		}

		Check(nameKept, name + ": the name in the header is copied");

		const int zero = ZeroBitsFrom12(file);

		if (o.zeroBits < 0)
		{
			printf("MEASURED %s: %d bits cleared\n", o.name, zero);
		}
		else
		{
			Check(zero == o.zeroBits, name + ": the bits cleared from a block of 0xFF are " + std::to_string(o.zeroBits) + " as on the 32-bit build (they are " + std::to_string(zero) + ")");
		}
	}

	// a block of 0 stays 0 (nothing is made from nothing)
	{
		std::vector<uint8_t> native = Block(nativeSize, behaviour, 0);
		std::vector<uint8_t> zeros;
		const bool made = SaveLayout_NativeToFile(native.data(), native.size(), &zeros, &why);
		bool allZero = made && zeros.size() == o.fileSize;

		for (size_t i = 12; allZero && i < zeros.size(); i++)
		{
			allZero = zeros[i] == 0;
		}

		Check(allZero, name + ": a block of 0 in memory is 0 in the file");
	}

	// the file -> memory -> file again: the same file; and the memory block has this build's size
	{
		std::vector<uint8_t> back, again;
		const bool read = SaveLayout_FileToNative(file.data(), file.size(), &back, &why);
		Check(read && back.size() == nativeSize && Get32(back, 4) == (int32_t)nativeSize, name + ": the file's block is read back to this build's size (" + why + ")");
		Check(read && SaveLayout_NativeToFile(back.data(), back.size(), &again, &why) && again == file, name + ": memory -> file -> memory -> file gives the same file");
	}

	// random bytes behind a good header: converted or refused, never read past the end, and what is converted converts back to the same file
	{
		int unstable = 0;

		for (int round = 0; round < 40; round++)
		{
			std::vector<uint8_t> exact(o.fileSize);

			for (uint8_t &b : exact)
			{
				b = (uint8_t)RandomNumber();
			}

			Put32(exact, 0, (int32_t)SaveBlock_Strategy);
			Put32(exact, 4, (int32_t)o.fileSize);
			Put32(exact, 8, behaviour);

			std::vector<uint8_t> n1, f1, n2, f2;

			if (SaveLayout_FileToNative(exact.data(), exact.size(), &n1, &why))
			{
				if (!SaveLayout_NativeToFile(n1.data(), n1.size(), &f1, &why) || !SaveLayout_FileToNative(f1.data(), f1.size(), &n2, &why) || !SaveLayout_NativeToFile(n2.data(), n2.size(), &f2, &why) || f1 != f2)
				{
					unstable++;
				}
			}
			else
			{
				unstable++;   // a block of exactly its kind's size is always taken
			}
		}

		Check(unstable == 0, name + ": 40 blocks of random bytes are taken, and each converts back to the same file");
	}

	// hostile input, as for the first nine
	{
		std::vector<uint8_t> out;
		std::vector<uint8_t> shorter(file.begin(), file.end() - 1);
		Put32(shorter, 4, (int32_t)shorter.size());
		std::vector<uint8_t> longer = file;
		longer.push_back(0);
		Put32(longer, 4, (int32_t)longer.size());
		std::vector<uint8_t> cut(file.begin(), file.begin() + 10);
		std::vector<uint8_t> ff(file.size(), 0xFF);
		std::vector<uint8_t> goodHeader = Block(o.fileSize, behaviour, 0xFF);
		const int other = behaviour == I_BehaviourPlatform ? I_BehaviourInanimateObject : I_BehaviourPlatform;
		std::vector<uint8_t> wrongKind = Block(o.fileSize, other, 0xAB);
		std::vector<uint8_t> unmapped = Block(o.fileSize, 99999, 0xAB);

		Check(!SaveLayout_FileToNative(shorter.data(), shorter.size(), &out, &why), name + ": a block a byte short is refused");
		Check(!SaveLayout_FileToNative(longer.data(), longer.size(), &out, &why), name + ": a block a byte long is refused");
		Check(!SaveLayout_FileToNative(cut.data(), cut.size(), &out, &why), name + ": a body that ends inside the header is refused");
		Check(!SaveLayout_FileToNative(ff.data(), ff.size(), &out, &why), name + ": a body of 0xFF (its size is -1) is refused");
		Check(SaveLayout_FileToNative(goodHeader.data(), goodHeader.size(), &out, &why) && out.size() == nativeSize, name + ": a good header over 0xFF is taken: it is only numbers");
		Check(!SaveLayout_FileToNative(wrongKind.data(), wrongKind.size(), &out, &why), name + ": a block with another kind's behaviour is refused (not that kind's size)");
		Check(SaveLayout_FileToNative(unmapped.data(), unmapped.size(), &out, &why) && out == unmapped, name + ": a block whose behaviour has no map is copied as it is");
	}
}

// the player's two extra cases
static void CheckPlayer(const Other &o)
{
	const std::string name = "player";
	const uint32_t nativeSize = kIs64 ? (sizeof(long) == 8 ? o.nativeLinux64 : o.nativeWin64) : o.fileSize;
	const int behaviour = o.behaviours[0];
	std::string why;

	// the row of 14 weapon slots: from a block of 0xFF in memory, each slot in the file keeps 0xFF up to its animation state, holds 0 from there to 124, and keeps only its two flags after
	{
		std::vector<uint8_t> native = Block(nativeSize, behaviour, 0xFF), file;
		const bool made = SaveLayout_NativeToFile(native.data(), native.size(), &file, &why);
		Check(made && file.size() == o.fileSize, name + ": a block of 0xFF in memory is converted for the slots (" + why + ")");

		bool slotsRight = made && file.size() == o.fileSize;

		for (uint32_t i = 0; slotsRight && i < (uint32_t)MAX_NO_OF_WEAPON_SLOTS; i++)
		{
			const uint32_t base = kSlotsAt + i * kSlotBytes;

			for (uint32_t j = 0; j < kSlotBytes; j++)
			{
				const uint8_t want = j < kSlotNeverSavedFrom ? 0xFF : j < kSlotNeverSavedTo ? 0 : j == kSlotNeverSavedTo ? 0x03 : 0;
				slotsRight = slotsRight && file[base + j] == want;
			}
		}

		Check(slotsRight, name + ": each of the 14 weapon slots has 0xFF, then 76 bytes of 0 (never saved), then its two flags, in the file");
	}

	// the older block, from when there were 11 weapon slots: it reads to the older native size, which is today's less the new slots, and it is never written
	{
		const uint32_t olderFile = o.fileSize - (uint32_t)kSlotsAddedSinceOlderSaves * kSlotBytes;
		const uint32_t olderNative = nativeSize - (uint32_t)kSlotsAddedSinceOlderSaves * (uint32_t)sizeof(PLAYER_WEAPON_DATA);
		std::vector<uint8_t> olderBlock = Block(olderFile, behaviour, 0xFF), out;

		Check(o.kind->older != nullptr && o.kind->older->fileSize == olderFile && o.kind->older->nativeSize == olderNative, name + ": the older block is " + std::to_string(olderFile) + " bytes in a file and " + std::to_string(olderNative) + " in this build");
		Check(SaveLayout_FileToNative(olderBlock.data(), olderBlock.size(), &out, &why) && out.size() == olderNative && Get32(out, 4) == (int32_t)olderNative, name + ": an older block in a file is read to the older native size");

		std::vector<uint8_t> olderNativeBlock = Block(olderNative, behaviour, 0xFF), written;
		Check(!SaveLayout_NativeToFile(olderNativeBlock.data(), olderNativeBlock.size(), &written, &why), name + ": a block of the older native size is never written");

		std::vector<uint8_t> olderOfOtherKind = Block(olderFile, I_BehaviourPlatform, 0xAB);
		Check(!SaveLayout_FileToNative(olderOfOtherKind.data(), olderOfOtherKind.size(), &out, &why), name + ": another kind at the older size is refused");

		std::vector<uint8_t> betweenSizes = Block(olderFile + 1, behaviour, 0xFF);
		Check(!SaveLayout_FileToNative(betweenSizes.data(), betweenSizes.size(), &out, &why), name + ": a size between the older and today's is refused");
	}
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);   // a crash in the middle must not take the lines already printed with it

	// every byte 0xAB (some bits of a unit set, some not) and every byte 0xFF (every bit set: what a unit keeps is then exactly its mask)
	for (const uint8_t kFill : { (uint8_t)0xAB, (uint8_t)0xFF })
	for (const Golden &g : kGolden)
	{
		if (!MapIsThere(g.kind))
		{
			Check(false, std::string(g.name) + ": its map object is not there (no file of the program defines it with external linkage)");
			continue;
		}

		const uint32_t kFillWord = 0x01010101u * kFill;
		const std::string name = std::string(g.name) + (kFill == 0xFF ? " (0xFF)" : "");
		const uint32_t nativeSize = kIs64 ? g.nativeSize64 : g.fileSize;
		const uint32_t dynamicsNative = kIs64 ? g.dynamicsAt64 : g.dynamicsAt;

		// ---- the numbers
		Check(g.kind->fileSize == g.fileSize, name + ": the file's size is the 32-bit build's, " + std::to_string(g.fileSize));
		Check(g.kind->nativeSize == nativeSize, name + ": this build's size is " + std::to_string(nativeSize));
		Check(SaveLayout_KindIsSound(*g.kind), name + ": the map is sound");

		// ---- the table
		for (int behaviour : g.behaviours)
		{
			if (behaviour >= 0)
			{
				Check(SaveLayout_KindOfStrategy(behaviour) == g.kind, name + ": behaviour " + std::to_string(behaviour) + " names this kind");
			}
		}

		const int behaviour = g.behaviours[0];

		// ---- memory -> file
		std::vector<uint8_t> native = Block(nativeSize, behaviour, kFill);
		std::vector<uint8_t> file;
		std::string why;

		const bool made = SaveLayout_NativeToFile(native.data(), native.size(), &file, &why);
		Check(made, name + ": a block of this build's size is converted (" + why + ")");

		if (!made)
		{
			continue;
		}

		Check(file.size() == g.fileSize, name + ": the file's block has the file's size (" + std::to_string(file.size()) + ")");

		if (file.size() != g.fileSize)
		{
			continue;
		}

		// the golden file image: every byte the fill, except the header, the pointer and the units of bits
		std::vector<uint8_t> golden(g.fileSize, kFill);
		Put32(golden, 0, (int32_t)SaveBlock_Strategy);
		Put32(golden, 4, (int32_t)g.fileSize);
		Put32(golden, 8, behaviour);
		Put32(golden, g.dynamicsAt + kDynamicsPointerAt, 0);
		Put32(golden, g.dynamicsAt + kDynamicsBitsAt, (int32_t)(kFillWord & kDynamicsKeep));

		for (const Unit &unit : g.units)
		{
			if (unit.at != 0)
			{
				Put32(golden, unit.at, (int32_t)(kFillWord & unit.keep));
			}
		}

		size_t firstWrong = golden.size();

		for (size_t i = 0; i < golden.size(); i++)
		{
			if (golden[i] != file[i])
			{
				firstWrong = i;
				break;
			}
		}

		Check(firstWrong == golden.size(), name + ": the file's block is the golden image (first byte that is not: " + (firstWrong == golden.size() ? std::string("none") : std::to_string(firstWrong)) + ")");

		// ---- file -> memory -> file
		std::vector<uint8_t> back;
		const bool read = SaveLayout_FileToNative(file.data(), file.size(), &back, &why);
		Check(read, name + ": the file's block is read back (" + why + ")");

		if (read)
		{
			Check(back.size() == nativeSize, name + ": the block in memory has this build's size");

			std::vector<uint8_t> again;
			Check(SaveLayout_NativeToFile(back.data(), back.size(), &again, &why) && again == file, name + ": memory -> file -> memory -> file gives the same file");

			if (back.size() == nativeSize)
			{
				bool pointerIsZero = true;

				for (uint32_t i = 0; i < (kIs64 ? 8u : 4u); i++)
				{
					pointerIsZero = pointerIsZero && back[dynamicsNative + kDynamicsPointerAt + i] == 0;
				}

				Check(pointerIsZero, name + ": the collision pointer is 0 when read");
				Check(Get32(back, 4) == (int32_t)nativeSize, name + ": the block's size in memory is this build's");
			}
		}

		// ---- hostile input
		{
			std::vector<uint8_t> shorter(file.begin(), file.end() - 1);
			Put32(shorter, 4, (int32_t)shorter.size());
			std::vector<uint8_t> longer = file;
			longer.push_back(0);
			Put32(longer, 4, (int32_t)longer.size());
			std::vector<uint8_t> out;

			Check(!SaveLayout_FileToNative(shorter.data(), shorter.size(), &out, &why), name + ": a block a byte short is refused");
			Check(!SaveLayout_FileToNative(longer.data(), longer.size(), &out, &why), name + ": a block a byte long is refused");

			std::vector<uint8_t> cut(file.begin(), file.begin() + 10);
			Check(!SaveLayout_FileToNative(cut.data(), cut.size(), &out, &why), name + ": a body that ends inside the header is refused");

			std::vector<uint8_t> ff(file.size(), 0xFF);
			Check(!SaveLayout_FileToNative(ff.data(), ff.size(), &out, &why), name + ": a body of 0xFF (its size is -1) is refused");

			std::vector<uint8_t> goodHeader = Block(g.fileSize, behaviour, 0xFF);
			Check(SaveLayout_FileToNative(goodHeader.data(), goodHeader.size(), &out, &why) && out.size() == nativeSize, name + ": a good header over 0xFF is taken: it is only numbers");

			if (out.size() == nativeSize)
			{
				bool pointerIsZero = true;

				for (uint32_t i = 0; i < (kIs64 ? 8u : 4u); i++)
				{
					pointerIsZero = pointerIsZero && out[dynamicsNative + kDynamicsPointerAt + i] == 0;
				}

				Check(pointerIsZero, name + ": a pointer is 0 even when the file holds 0xFF there");
			}

			// the behaviour of another kind with a map, over this kind's size: not that kind's size, refused
			const int other = g.behaviours[0] == I_BehaviourPlatform ? I_BehaviourInanimateObject : I_BehaviourPlatform;
			std::vector<uint8_t> wrongKind = Block(g.fileSize, other, kFill);
			Check(!SaveLayout_FileToNative(wrongKind.data(), wrongKind.size(), &out, &why), name + ": a block with another kind's behaviour is refused (not that kind's size)");

			// a behaviour that has no map: the block is copied as it is
			std::vector<uint8_t> unmapped = Block(g.fileSize, 99999, kFill);
			Check(SaveLayout_FileToNative(unmapped.data(), unmapped.size(), &out, &why) && out == unmapped, name + ": a block whose behaviour has no map is copied as it is");
		}
	}

	for (const Other &o : kOthers)
	{
		CheckOther(o);

		if (o.kind == &kSaveLayoutPlayer)
		{
			CheckPlayer(o);
		}
	}

	// the table held to itself: every kind a row names is there, and every nested kind in it (the damage block, the dynamics block, the weapon slots, the obstruction report) has the sizes
	// its region says. The compiler cannot see this: the inner kind is another file's object.
	{
		std::string why;
		long long steps = 0;
		const bool consistent = SaveLayout_KindsAreConsistent(&why, &steps);   // first: the words are read after it
		Check(consistent, "the table of kinds is consistent: every row's kind is there, and every nested kind holds the sizes its region says" + (consistent ? std::string() : " (" + why + ")"));
		// THE WALK'S COST, the once-gate's at a run's first save or load (save_layout_map.cpp): the regions it looks at on the real table, inner kinds and older shapes too
		printf("the walk of the real table of kinds looks at %lld regions\n", steps);
		Check(steps > 0, "the walk of the real table looks at its regions (" + std::to_string(steps) + ")");
	}

	printf("save_layout_kinds_test: %d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
