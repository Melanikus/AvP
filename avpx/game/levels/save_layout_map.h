// save_layout_map.h: ONE SAVE FILE FOR EVERY BUILD. Written 2026-12-22 for the AvP port (the goal of 2026-12-15, "saves load everywhere").
//
// WHY. A save is the bytes of the game's structs, so a build with other types wrote another file: on a 64-bit build 28 kinds of block are bigger (a
// pointer is 8 bytes, a long on Linux is 8, and the padding after them moves what follows). Until now a 64-bit build refused the other builds' saves whole
// (a layout stamp, which only test builds wrote). Now every build writes and reads ONE layout, the Windows 32-bit one, which is what Rebellion's game and AvPx alpha.5 wrote: so
// their saves load here, and ours load there.
//
// HOW. The game's own save and load code is not touched. savegame.cpp keeps filling and reading its blocks in the build's own struct layout (the native
// one). Two passes at the edges change the layout of the whole body: when a save has been built (SaveLayout_NativeToFile) and when a save has been
// unpacked (SaveLayout_FileToNative). A block that has a map here is rewritten; every other block is copied as it is (it is the same bytes on every build:
// the static_asserts beside each struct hold its size, and the map tests hold its offsets).
//
// A MAP says, for one kind of block, where the pieces that differ are. The differences are only a pointer (a pointer is meaningless in a file: it is
// written as 0 and never read), a long (written as 4 bytes, read back as a long) and the padding that comes with them. So a kind is a short list of
// REGIONS in order, each with its place in the native struct (offsetof and sizeof, from the compiler) and its place in the file image (the Microsoft x86
// layout, from a real MSVC x86 probe: the save-layout probe tool (save-layout-probe.js)). Everything between two regions is copied byte for byte, and
// the map is held by a constexpr check (SaveLayout_KindIsSound) that the copies fit and that what is left out of a copy is only padding.
//
// HOSTILE INPUT (AvP Tao 3). A save file is input. The conversion walks blocks by their sizes and refuses, in words, a block that is shorter or longer
// than its kind's file size, a block that does not fit what is left of the body, and a size that does not advance. Nothing is ever converted or loaded half
// way. The maps hold no number that comes from the file.
#ifndef SAVE_LAYOUT_MAP_H
#define SAVE_LAYOUT_MAP_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

struct SaveLayoutKind;

// What a region is.
enum SaveLayoutMode : uint8_t
{
	kSaveLayoutPointer,        // a pointer: 4 bytes in the file, written as 0, left 0 when read (a loader never takes a pointer from a file)
	kSaveLayoutSignedInt,      // a signed integer that is 4 bytes in the file and the native size here (4 or 8: a long)
	kSaveLayoutUnsignedInt,    // the same, unsigned
	kSaveLayoutNested,         // a struct that has a map of its own (the dynamics block that every moving thing holds), or `count` of them in a row (the player's weapon slots)
	kSaveLayoutBits,           // four bytes of bit-fields: only the bits in keepMask are kept, every other bit is padding and is 0 in the file (and in the struct when read)
	kSaveLayoutPad,            // padding bytes, or members the save never writes or reads (a pointer, a struct of them): the file's count of bytes is 0, and 0 in the struct when read
};

// One region: where it is in the native struct and in the file image, and what it is.
struct SaveLayoutRegion
{
	uint32_t nativeOffset;
	uint32_t nativeSize;
	uint32_t fileOffset;
	uint32_t fileSize;
	SaveLayoutMode mode;
	const SaveLayoutKind *inner;   // for kSaveLayoutNested
	uint32_t keepMask;             // for kSaveLayoutBits
	uint32_t count;                // for kSaveLayoutNested: how many in a row (0 means one); nativeSize and fileSize are of all of them
};

// One kind of block (or one nested struct): its native size, its size in the file, and its regions in order.
struct SaveLayoutKind
{
	uint32_t nativeSize;
	uint32_t fileSize;
	const SaveLayoutRegion *regions;
	uint32_t regionCount;
	const SaveLayoutKind *older;   // the kind as an older save held it, when the game still reads that (the player's block, from when there were 11 weapon slots): used only to read
};

// A pointer and an integer that goes into 4 bytes, for the macros below.
#define SAVE_LAYOUT_PTR(Struct, member, fileOffset) \
	SaveLayoutRegion{ (uint32_t)offsetof(Struct, member), (uint32_t)sizeof(((Struct *)0)->member), (uint32_t)(fileOffset), 4u, kSaveLayoutPointer, nullptr, 0 }
#define SAVE_LAYOUT_SIGNED(Struct, member, fileOffset) \
	SaveLayoutRegion{ (uint32_t)offsetof(Struct, member), (uint32_t)sizeof(((Struct *)0)->member), (uint32_t)(fileOffset), 4u, kSaveLayoutSignedInt, nullptr, 0 }
#define SAVE_LAYOUT_UNSIGNED(Struct, member, fileOffset) \
	SaveLayoutRegion{ (uint32_t)offsetof(Struct, member), (uint32_t)sizeof(((Struct *)0)->member), (uint32_t)(fileOffset), 4u, kSaveLayoutUnsignedInt, nullptr, 0 }

// Where a unit of four bytes of bit-fields is, from the member before it and the member after it: the next member has to start where the unit ends, or after it
// by padding only (less than 8 bytes: a member that aligns to 8 on a 64-bit build). A next member that starts INSIDE the unit is what gcc does without
// -mms-bitfields (it packs a char array into the unit's spare bytes), and a map that says the unit is where the previous member ends would zero that member's
// bytes: that is a compile error. The throw is never run: it is only what makes a wrong place a compile error.
constexpr uint32_t SaveLayout_UnitBetween(size_t previousEnd, size_t nextStart)
{
	return nextStart >= previousEnd + 4 && nextStart - previousEnd - 4 < 8 ? (uint32_t)previousEnd : throw "a bit-field unit does not fit between its two neighbours";
}

// The same for the last unit of a struct: the struct ends in the unit and its own padding (less than its alignment)
constexpr uint32_t SaveLayout_UnitLast(size_t previousEnd, size_t structSize, size_t structAlign)
{
	return structSize >= previousEnd + 4 && structSize - previousEnd - 4 < structAlign ? (uint32_t)previousEnd : throw "a bit-field unit is not the last thing in its struct";
}

// A unit of four bytes of bit-fields that comes right after the member before it (an int or an enum: the native place is where that member ends) and right
// before the member after it (nextMember; checked, see above), and the bits of it that are members (keepMask); the others are padding, written as 0. MSVC
// and the other compilers put the bits of a unit the same way (the probe says where), so a kept bit has the same number in both.
#define SAVE_LAYOUT_BITS_AFTER(Struct, previousMember, nextMember, fileOffset, keepMaskBits) \
	SaveLayoutRegion{ SaveLayout_UnitBetween(offsetof(Struct, previousMember) + sizeof(((Struct *)0)->previousMember), offsetof(Struct, nextMember)), 4u, (uint32_t)(fileOffset), 4u, kSaveLayoutBits, nullptr, (uint32_t)(keepMaskBits) }

// The same for a unit that is the last thing in the struct
#define SAVE_LAYOUT_BITS_LAST(Struct, previousMember, fileOffset, keepMaskBits) \
	SaveLayoutRegion{ SaveLayout_UnitLast(offsetof(Struct, previousMember) + sizeof(((Struct *)0)->previousMember), sizeof(Struct), alignof(Struct)), 4u, (uint32_t)(fileOffset), 4u, kSaveLayoutBits, nullptr, (uint32_t)(keepMaskBits) }

// The same, for a unit that is a member of its own (a struct of bit-fields, 4 bytes): the native place is the member's
#define SAVE_LAYOUT_BITS_AT(Struct, member, fileOffset, keepMaskBits) \
	SaveLayoutRegion{ (uint32_t)offsetof(Struct, member), 4u, (uint32_t)(fileOffset), 4u, kSaveLayoutBits, nullptr, (uint32_t)(keepMaskBits) }

// A struct that has a map of its own as a member (its kind object is declared before the table that uses it): its native place and size from the compiler, its
// place and size in the file from the x86 probe
#define SAVE_LAYOUT_NEST(Struct, member, fileOffset, innerKindObject, innerFileSize) \
	SaveLayoutRegion{ (uint32_t)offsetof(Struct, member), (uint32_t)sizeof(((Struct *)0)->member), (uint32_t)(fileOffset), (uint32_t)(innerFileSize), kSaveLayoutNested, &(innerKindObject), 0 }

// Padding bytes at a place that is the same in both layouts (a struct inside a struct, padded the same by every compiler)
#define SAVE_LAYOUT_PAD(nativeOffsetExpr, fileOffset, bytes) \
	SaveLayoutRegion{ (uint32_t)(nativeOffsetExpr), (uint32_t)(bytes), (uint32_t)(fileOffset), (uint32_t)(bytes), kSaveLayoutPad, nullptr, 0 }

// Bytes the save never writes or reads (the pointers and the animation state of a weapon): they have one size here and another in the file, and are 0 in the file
#define SAVE_LAYOUT_ZERO(nativeOffsetExpr, nativeBytes, fileOffset, fileBytes) \
	SaveLayoutRegion{ (uint32_t)(nativeOffsetExpr), (uint32_t)(nativeBytes), (uint32_t)(fileOffset), (uint32_t)(fileBytes), kSaveLayoutPad, nullptr, 0 }

// A unit of four bytes of bit-fields at a place the compiler can't name (inside a member that is a struct)
#define SAVE_LAYOUT_BITS_PLAIN(nativeOffsetExpr, fileOffset, keepMaskBits) \
	SaveLayoutRegion{ (uint32_t)(nativeOffsetExpr), 4u, (uint32_t)(fileOffset), 4u, kSaveLayoutBits, nullptr, (uint32_t)(keepMaskBits) }

// Several of one kind in a row (an array member): the native size of the array from the compiler, the file's from the probe
#define SAVE_LAYOUT_NEST_ARRAY(Struct, member, fileOffset, innerKindObject, howMany, fileBytes) \
	SaveLayoutRegion{ (uint32_t)offsetof(Struct, member), (uint32_t)sizeof(((Struct *)0)->member), (uint32_t)(fileOffset), (uint32_t)(fileBytes), kSaveLayoutNested, &(innerKindObject), 0, (uint32_t)(howMany) }

// The dynamics block that most moving things hold (DYNAMICSBLOCK, avpx/engine/world/dynblock.h; it has one pointer, CollisionReportPtr), as a member of
// a kind: its native place from the compiler, its place in the file from the x86 probe. kSaveLayoutDynamicsKind is its own map (save_layout_map.cpp).
extern const SaveLayoutKind kSaveLayoutDynamicsKind;

// The size of the dynamics block in the file (MSVC x86, probed): every kind that holds one has this much of its image in it. save_layout_map_test holds that
// kSaveLayoutDynamicsKind says the same.
static const uint32_t kSaveLayoutDynamicsFileSize = 328;

#define SAVE_LAYOUT_DYNAMICS(Struct, member, fileOffset) \
	SaveLayoutRegion{ (uint32_t)offsetof(Struct, member), (uint32_t)sizeof(((Struct *)0)->member), (uint32_t)(fileOffset), kSaveLayoutDynamicsFileSize, kSaveLayoutNested, &kSaveLayoutDynamicsKind, 0 }

// A whole kind from its regions: the native size is the struct's own, the file size is the x86 one (probed).
#define SAVE_LAYOUT_KIND(Struct, fileSizeBytes, regionsArray) \
	SaveLayoutKind{ (uint32_t)sizeof(Struct), (uint32_t)(fileSizeBytes), regionsArray, (uint32_t)(sizeof(regionsArray) / sizeof((regionsArray)[0])) }

// The one-line kind, for a block that differs only by its dynamics block: the map, the check, and the object the table in save_layout_map.cpp names.
// A kind is a local constexpr (what the check reads) and an object made from it with an explicit extern: MSVC gives an extern constexpr internal linkage unless a
// switch the game's projects do not set is on, and the table could not find it. Write every kind that way (the export-kinds script in the save-layout tools does it).
#define SAVE_LAYOUT_DYNAMICS_ONLY(Name, Struct, fileSizeBytes, member, fileOffset) \
	static constexpr SaveLayoutRegion Name##Regions[] = { SAVE_LAYOUT_DYNAMICS(Struct, member, fileOffset) }; \
	static constexpr SaveLayoutKind kSaveLayout##Name##Local = SAVE_LAYOUT_KIND(Struct, fileSizeBytes, Name##Regions); \
	static_assert(SaveLayout_KindIsSound(kSaveLayout##Name##Local), #Struct "'s save layout map is not sound"); \
	extern const SaveLayoutKind kSaveLayout##Name = kSaveLayout##Name##Local

// ---- the check: a map is sound or the program does not build (every kind's own file asserts it) ---------------------------------------------------

// The padding that may be left out of a copy: a struct is padded up to the most any of its members aligns to (8 bytes on a 64-bit build), so what a native
// copy has over the file's is always less than that.
static const uint32_t kSaveLayoutMostPad = 8;

constexpr bool SaveLayout_RegionIsSound(const SaveLayoutRegion &region)
{
	switch (region.mode)
	{
		case kSaveLayoutPointer:
			return region.fileSize == 4 && (region.nativeSize == 4 || region.nativeSize == 8);

		case kSaveLayoutSignedInt:
		case kSaveLayoutUnsignedInt:
			return region.fileSize == 4 && (region.nativeSize == 4 || region.nativeSize == 8);

		case kSaveLayoutNested:
			// the inner map is checked on its own, and its two sizes are matched by the map's test; a row of them splits evenly. WHETHER THE REGION HAS AN INNER MAP is
			// not asked here: the inner kind is another file's object (extern), and under the undefined-behaviour sanitizer gcc will not take "its address is not
			// 0" as a constant, so every static_assert over a map that nests one stops the build. A nested region is made by SAVE_LAYOUT_NEST,
			// SAVE_LAYOUT_NEST_ARRAY or SAVE_LAYOUT_DYNAMICS, each with the address of a named kind; one with none is refused where the table is walked, by
			// SaveLayout_KindIsConsistent (save_layout_convert.h): in the unit test of every kind (tests/save_layout_kinds_test.cpp), and in every build at the
			// game's first save or load, which a failed walk refuses (save_layout_map.cpp)
			return region.count == 0 || (region.nativeSize % region.count == 0 && region.fileSize % region.count == 0);

		case kSaveLayoutBits:
			return region.nativeSize == 4 && region.fileSize == 4 && region.keepMask != 0;

		case kSaveLayoutPad:
			return region.nativeSize >= region.fileSize && region.fileSize > 0;
	}

	return false;
}

// Whether the regions are in order in both places, inside both sizes, never overlap, and every stretch between two of them (and the stretch before the
// first and after the last) is one a copy can make: the file's stretch is no longer than the native one, and the native one has at most kSaveLayoutMostPad
// bytes more (padding, which is left out).
constexpr bool SaveLayout_KindIsSound(const SaveLayoutKind &kind)
{
	uint32_t nativeAt = 0;
	uint32_t fileAt = 0;

	for (uint32_t i = 0; i < kind.regionCount; i++)
	{
		const SaveLayoutRegion &r = kind.regions[i];

		if (!SaveLayout_RegionIsSound(r))
		{
			return false;
		}

		if (r.nativeOffset < nativeAt || r.fileOffset < fileAt)
		{
			return false;   // out of order or overlapping
		}

		// ON THE WINDOWS 32-BIT BUILD THE TWO LAYOUTS ARE ONE: every place and size in the map is the compiler's own there. That is the proof of the numbers taken from the x86
		// probe, on the very build they describe (the 32-bit unit tests and the 32-bit game fail to build if one is wrong)
		if (sizeof(void *) == 4 && sizeof(long) == 4 && (r.nativeOffset != r.fileOffset || r.nativeSize != r.fileSize))
		{
			return false;
		}

		if ((uint64_t)r.nativeOffset + r.nativeSize > kind.nativeSize || (uint64_t)r.fileOffset + r.fileSize > kind.fileSize)
		{
			return false;   // outside the struct or the image
		}

		const uint32_t nativeRun = r.nativeOffset - nativeAt;
		const uint32_t fileRun = r.fileOffset - fileAt;

		if (fileRun > nativeRun || nativeRun - fileRun >= kSaveLayoutMostPad)
		{
			return false;
		}

		nativeAt = r.nativeOffset + r.nativeSize;
		fileAt = r.fileOffset + r.fileSize;
	}

	const uint32_t nativeRun = kind.nativeSize - nativeAt;
	const uint32_t fileRun = kind.fileSize - fileAt;

	return (sizeof(void *) != 4 || sizeof(long) != 4 || kind.nativeSize == kind.fileSize) && kind.nativeSize >= nativeAt && kind.fileSize >= fileAt && fileRun <= nativeRun && nativeRun - fileRun < kSaveLayoutMostPad;
}

// The maps shared by kinds (save_layout_map.cpp): a damage block (16 bytes in the file), a report of what a walking creature ran into (4 bytes) and the
// dynamics block above. Each is a struct that holds bit-fields with unused bits.
extern const SaveLayoutKind kSaveLayoutDamageKind;
extern const SaveLayoutKind kSaveLayoutObstructionKind;
static const uint32_t kSaveLayoutDamageFileSize = 16;
static const uint32_t kSaveLayoutObstructionFileSize = 4;

// ---- the whole body -----------------------------------------------------------------------------------------------------------------------------

// The kind of block that a strategy block with this behaviour type is, or nullptr when it has no map (it is the same bytes on every build). The
// behaviour type is the int that follows the block's type and size (SAVE_BLOCK_STRATEGY_HEADER.bhvr_type).
const SaveLayoutKind *SaveLayout_KindOfStrategy(int behaviourType);

// The whole body of a save (the blocks after the level header, before it is packed and after it is unpacked), converted from the native layout to the
// file's and back (save_layout_convert.h). Gives false, with words, when a block's size is not one a block can have, and then hands back nothing.
// Whether every kind the table names is there (an object with a size and regions) and consistent with the kinds it holds (SaveLayout_KindIsConsistent in
// save_layout_convert.h: the compiler cannot see another file's kind object, so this is the one place all of them are held to each other). Says what is wrong,
// in words. A test calls it (tests/save_layout_kinds_test.cpp links every kind), and every build of the game calls it once, at its first save or load, and refuses
// that save or load, and every later one, when it fails (save_layout_map.cpp).
bool SaveLayout_KindsAreConsistent(std::string *why);
bool SaveLayout_KindsAreConsistent(std::string *why, long long *steps);   // the same, with *steps counting the regions looked at (the walk's cost)

bool SaveLayout_NativeToFile(const uint8_t *native, size_t nativeBytes, std::vector<uint8_t> *file, std::string *why);
bool SaveLayout_FileToNative(const uint8_t *file, size_t fileBytes, std::vector<uint8_t> *native, std::string *why);

#endif
