// The test of the save file's layout for nine kinds of block: the predator's energy bolt (the frisbee's bolt is saved in the same block), the predator's disc,
// the spear gun's bolt, the frisbee, the grappling hook, a piece of debris, a hierarchical piece of debris, an inanimate object and a platform lift. Written
// 2026-12-22 for the AvP port ("saves load everywhere", save_layout_map.h).
//
// WHAT IT TESTS, on the game's own maps (each kind's map is beside its struct in the game's .cpp files, and this test links those files):
//   - the numbers: each kind's size in the file (the Windows 32-bit one) and in this build's memory are the ones measured with MSVC's and GCC's own layout reports for
//     the 32-bit and the 64-bit builds (the table below is not read from the maps, so a wrong number in a map cannot hide behind itself);
//   - the table: each behaviour type of the nine kinds names its kind, and the frisbee's bolt names the predator's bolt;
//   - one block from memory to the file: a block of this build's size, every byte 0xAB (and again every byte 0xFF, where a unit keeps exactly its mask), becomes a block of the
//     file's size in which EVERY byte is the fill except the header (its size is the file's), the collision pointer of the dynamics block (0) and each unit of bit-fields,
//     which keeps only its member bits (golden table below);
//   - the file back to memory and again to the file: the same bytes (a pointer and padding are 0, and stay 0), and the memory block has this build's size;
//   - hostile input: the same block a byte short or a byte long, a body that ends in the middle of the header, a body of 0xFF (its size is -1), a block of the file's
//     size with every byte 0xFF after a good header (taken: it is only numbers, the pointer is 0 and the unused bits are 0), a block with the behaviour of another mapped
//     kind (its size is not that kind's: refused), and one with a behaviour that has no map (copied as it is): each is refused in words or converted, never read past its end.
//
// HOW IT RUNS. tests/build.ps1 compiles this with tests/save_layout_rest_test.args (which compiles the game's own files with it and lets the linker leave out what the
// test never calls) and the program gives back a non-zero result if any check failed. It needs no game files. Each kind's map object (kSaveLayoutX) has to be a symbol the
// linker can find: a map written as `extern constexpr` is not one on MSVC without /Zc:externConstexpr, and every map here would be unresolved and read as zeros.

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

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);   // a crash in the middle must not take the lines already printed with it

	// every byte 0xAB (some bits of a unit set, some not) and every byte 0xFF (every bit set: what a unit keeps is then exactly its mask)
	for (const uint8_t kFill : { (uint8_t)0xAB, (uint8_t)0xFF })
	for (const Golden &g : kGolden)
	{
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

	printf("save_layout_rest_test: %d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
