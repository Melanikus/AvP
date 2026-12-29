// save_layout_convert.h: the conversion itself, for save_layout_map.h's maps. Written 2026-12-22 for the AvP port. It holds no type of the game's, so a test can
// try it on made-up kinds and hostile bytes (tests/save_layout_map_test.cpp).
//
// One block: SaveLayout_KindToFile / SaveLayout_KindToNative walk a kind's regions in order. A stretch between two regions is copied byte for byte (the
// file's length of it: the native stretch may be longer by padding, which is left out), a pointer is written as 4 zero bytes and left 0 when read, an
// integer is narrowed to 4 bytes or widened back (sign or zero extended), and a nested struct is converted by its own map.
//
// A whole body: SaveLayout_ConvertBody walks the blocks by their sizes (each block starts with the game's SAVE_BLOCK_HEADER: an int type and an int size,
// which counts the header), rewrites the ones that have a map and copies the others. A strategy block (type == strategyType) has its behaviour type, an
// int, 8 bytes in; that names its kind. Anything a block could be wrong in is a refusal in words (a size that does not cover the header, or runs past the
// body, or is not its kind's size) and nothing is handed back.
#ifndef SAVE_LAYOUT_CONVERT_H
#define SAVE_LAYOUT_CONVERT_H

#include "save_layout_map.h"

#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

// A signed or unsigned integer of 4 or 8 bytes read from where the native struct holds it (memcpy: the place may not be aligned in a hostile buffer)
inline int64_t SaveLayout_ReadNativeInt(const uint8_t *at, uint32_t size, bool isSigned)
{
	if (size == 4)
	{
		if (isSigned)
		{
			int32_t value;
			memcpy(&value, at, 4);
			return value;
		}

		uint32_t value;
		memcpy(&value, at, 4);
		return value;
	}

	int64_t value;
	memcpy(&value, at, 8);
	return value;
}

inline void SaveLayout_WriteNativeInt(uint8_t *at, uint32_t size, int64_t value)
{
	if (size == 4)
	{
		const int32_t narrow = (int32_t)value;
		memcpy(at, &narrow, 4);
		return;
	}

	memcpy(at, &value, 8);
}

inline void SaveLayout_KindToFile(const SaveLayoutKind &kind, const uint8_t *native, uint8_t *file)
{
	uint32_t nativeAt = 0;
	uint32_t fileAt = 0;

	for (uint32_t i = 0; i < kind.regionCount; i++)
	{
		const SaveLayoutRegion &r = kind.regions[i];

		// the stretch before the region: the file's length of it
		memcpy(file + fileAt, native + nativeAt, r.fileOffset - fileAt);

		switch (r.mode)
		{
			case kSaveLayoutPointer:
				memset(file + r.fileOffset, 0, 4);
				break;

			case kSaveLayoutSignedInt:
			case kSaveLayoutUnsignedInt:
			{
				// a long is four bytes in the file: the low four bytes of what it holds (the game's longs are 32-bit quantities)
				const int32_t value = (int32_t)SaveLayout_ReadNativeInt(native + r.nativeOffset, r.nativeSize, r.mode == kSaveLayoutSignedInt);
				memcpy(file + r.fileOffset, &value, 4);
				break;
			}

			case kSaveLayoutNested:
			{
				const uint32_t n = r.count == 0 ? 1 : r.count;

				for (uint32_t k = 0; k < n; k++)
				{
					SaveLayout_KindToFile(*r.inner, native + r.nativeOffset + k * (r.nativeSize / n), file + r.fileOffset + k * (r.fileSize / n));
				}
				break;
			}

			case kSaveLayoutBits:
			{
				uint32_t unit;
				memcpy(&unit, native + r.nativeOffset, 4);
				unit &= r.keepMask;
				memcpy(file + r.fileOffset, &unit, 4);
				break;
			}

			case kSaveLayoutPad:
				memset(file + r.fileOffset, 0, r.fileSize);
				break;
		}

		nativeAt = r.nativeOffset + r.nativeSize;
		fileAt = r.fileOffset + r.fileSize;
	}

	memcpy(file + fileAt, native + nativeAt, kind.fileSize - fileAt);
}

inline void SaveLayout_KindToNative(const SaveLayoutKind &kind, const uint8_t *file, uint8_t *native)
{
	memset(native, 0, kind.nativeSize);

	uint32_t nativeAt = 0;
	uint32_t fileAt = 0;

	for (uint32_t i = 0; i < kind.regionCount; i++)
	{
		const SaveLayoutRegion &r = kind.regions[i];

		memcpy(native + nativeAt, file + fileAt, r.fileOffset - fileAt);

		switch (r.mode)
		{
			case kSaveLayoutPointer:
				break;   // stays 0

			case kSaveLayoutSignedInt:
			{
				int32_t value;
				memcpy(&value, file + r.fileOffset, 4);
				SaveLayout_WriteNativeInt(native + r.nativeOffset, r.nativeSize, value);
				break;
			}

			case kSaveLayoutUnsignedInt:
			{
				uint32_t value;
				memcpy(&value, file + r.fileOffset, 4);
				SaveLayout_WriteNativeInt(native + r.nativeOffset, r.nativeSize, (int64_t)value);
				break;
			}

			case kSaveLayoutNested:
			{
				const uint32_t n = r.count == 0 ? 1 : r.count;

				for (uint32_t k = 0; k < n; k++)
				{
					SaveLayout_KindToNative(*r.inner, file + r.fileOffset + k * (r.fileSize / n), native + r.nativeOffset + k * (r.nativeSize / n));
				}
				break;
			}

			case kSaveLayoutBits:
			{
				uint32_t unit;
				memcpy(&unit, file + r.fileOffset, 4);
				unit &= r.keepMask;   // a bit that is padding is never taken from a file
				memcpy(native + r.nativeOffset, &unit, 4);
				break;
			}

			case kSaveLayoutPad:
				break;   // stays 0
		}

		nativeAt = r.nativeOffset + r.nativeSize;
		fileAt = r.fileOffset + r.fileSize;
	}

	memcpy(native + nativeAt, file + fileAt, kind.fileSize - fileAt);
}

// Whether a kind's nested regions agree with the kinds they hold: each has an inner kind, and its native and file sizes, times how many there are, are the region's own
// sizes (the compiler can check a kind's own regions, but not the inner kind of a nested one, which is another file's object: not even that there is one, under the
// undefined-behaviour sanitizer, save_layout_map.h SaveLayout_RegionIsSound), and the same all the way in. A kind's older
// shape has to be a shorter block. Says what is wrong, in words, for a test (or a start-up check) to show. *steps (when given) counts the regions it looks at, the older
// shapes' and the inner kinds' too: the walk's cost
inline bool SaveLayout_KindIsConsistent(const SaveLayoutKind &kind, std::string *why, int depth = 0, long long *steps = nullptr)
{
	if (depth > 6)
	{
		*why = "kinds nest too deeply (or one holds itself)";
		return false;
	}

	for (uint32_t i = 0; i < kind.regionCount; i++)
	{
		const SaveLayoutRegion &r = kind.regions[i];

		if (steps)
		{
			(*steps)++;
		}

		if (r.mode != kSaveLayoutNested)
		{
			continue;
		}

		const uint32_t n = r.count == 0 ? 1 : r.count;

		if (!r.inner)
		{
			*why = "region " + std::to_string(i) + " of a kind of " + std::to_string(kind.fileSize) + " bytes is nested and has no inner kind";
			return false;
		}

		if (r.inner->nativeSize * n != r.nativeSize || r.inner->fileSize * n != r.fileSize)
		{
			*why = "region " + std::to_string(i) + " of a kind of " + std::to_string(kind.fileSize) + " bytes holds " + std::to_string(n) + " of a kind whose sizes are not its own";
			return false;
		}

		if (!SaveLayout_KindIsConsistent(*r.inner, why, depth + 1, steps))
		{
			return false;
		}
	}

	if (kind.older)
	{
		if (kind.older->fileSize >= kind.fileSize || kind.older->nativeSize >= kind.nativeSize)
		{
			*why = "the older shape of a kind of " + std::to_string(kind.fileSize) + " bytes is not shorter than it";
			return false;
		}

		if (!SaveLayout_KindIsConsistent(*kind.older, why, depth + 1, steps))
		{
			return false;
		}
	}

	return true;
}

// THE TABLE HELD TO ITSELF ONCE A RUN, IN EVERY BUILD: the state of the one walk of the table of kinds that the game makes before its first save or load
// (save_layout_map.cpp keeps one, and asks it at both of its doors). The walk runs at the first ask only; a failed walk's words are kept, and every later ask is refused
// with them, so a map mistake the compiler cannot see refuses every save and load of the run, in words, rather than being followed into memory that is not its own
struct SaveLayoutTableCheck
{
	int asked = 0;      // 0: not walked yet; 1: the table is sound; 2: it is not
	std::string said;   // what a failed walk said
	int walks = 0;      // how many times the walk ran: once at most
};

// ASKS THE TABLE (above): runs walk at the first ask, then gives its answer at every ask. False for a table that is not sound, with *why "the save layout's table of kinds
// is not consistent: " and the walk's words; *firstRefusal is true on the one ask that walked and found it so (its caller says so once in the log)
inline bool SaveLayout_TableIsSound(SaveLayoutTableCheck *check, bool (*walk)(std::string *), std::string *why, bool *firstRefusal = nullptr)
{
	if (firstRefusal)
	{
		*firstRefusal = false;
	}

	if (check->asked == 0)
	{
		check->walks++;
		check->asked = walk(&check->said) ? 1 : 2;

		if (firstRefusal)
		{
			*firstRefusal = check->asked == 2;
		}
	}

	if (check->asked == 2)
	{
		*why = "the save layout's table of kinds is not consistent: " + check->said;
		return false;
	}

	return true;
}

// The body this build's loaders read: the converted bytes, and after them `spare` bytes of zeros (HUFFMAN_SPARE_BYTES, huffman.hpp: what the decoder's own output has, so that a
// loader that reads a name or a number past its block's end stays in the memory and finds a zero). dest has room for bytes + spare. savegame.cpp makes its buffer with this.
inline void SaveLayout_CopyWithSpare(const uint8_t *source, size_t bytes, uint8_t *dest, size_t spare)
{
	if (bytes)
	{
		memcpy(dest, source, bytes);
	}

	memset(dest + bytes, 0, spare);
}

// A block, once converted, may be at most this many times its own size: the biggest real growth is the player's, 2372 bytes in a file and 3512 in a Linux 64-bit build's memory
// (1.5 times). A kind that would give more is a mistake in its map or a hostile size, and is refused in words rather than made.
static const uint32_t kSaveLayoutMostGrowth = 2;

// ---- a whole body -------------------------------------------------------------------------------------------------------------------------------

// the numbers of the game's block header and strategy header, which this file does not include: an int type, then an int size that counts the header
static const size_t kSaveLayoutBlockHeaderBytes = 8;
static const size_t kSaveLayoutStrategyHeaderBytes = 20;   // type, size, behaviour type, and the 8-letter name: SAVE_BLOCK_STRATEGY_HEADER
static const size_t kSaveLayoutBehaviourTypeAt = 8;

typedef const SaveLayoutKind *(*SaveLayoutKindOf)(int behaviourType);

// toFile true: the body is native and becomes the file's; false: the other way. strategyType is the block type that names a strategy block.
// Gives false, with words, for a block that cannot be what it says, and then hands back nothing. On success out holds the converted body.
inline bool SaveLayout_ConvertBody(bool toFile, int strategyType, SaveLayoutKindOf kindOf, const uint8_t *body, size_t bodyBytes, std::vector<uint8_t> *out, std::string *why)
{
	out->clear();
	out->reserve(bodyBytes + bodyBytes / 8 + 64);

	size_t at = 0;
	unsigned blocks = 0;

	while (at < bodyBytes)
	{
		const size_t left = bodyBytes - at;

		if (left < kSaveLayoutBlockHeaderBytes)
		{
			*why = "the save ends inside a block's header, " + std::to_string((unsigned long long)left) + " bytes from the end of its body";
			return false;
		}

		int32_t type;
		int32_t size;
		memcpy(&type, body + at, 4);
		memcpy(&size, body + at + 4, 4);

		if (size < (int32_t)kSaveLayoutBlockHeaderBytes || (uint64_t)size > left)
		{
			*why = "block " + std::to_string(blocks) + " of the save has a size of " + std::to_string(size) + ", which is not a size a block can have here (" +
				std::to_string((unsigned long long)left) + " bytes are left)";
			return false;
		}

		const SaveLayoutKind *kind = nullptr;

		if (type == strategyType && (size_t)size < kSaveLayoutStrategyHeaderBytes)
		{
			*why = "block " + std::to_string(blocks) + " of the save is a strategy block of " + std::to_string(size) + " bytes, which cannot hold a strategy block's own header";
			return false;
		}

		if (type == strategyType)
		{
			int32_t behaviour;
			memcpy(&behaviour, body + at + kSaveLayoutBehaviourTypeAt, 4);
			kind = kindOf(behaviour);

			if (kind)
			{
				const uint32_t wanted = toFile ? kind->nativeSize : kind->fileSize;

				// a save from an older version, which the game still reads, holds the block at its older size: it is read with the older map
				if ((uint32_t)size != wanted && !toFile && kind->older && (uint32_t)size == kind->older->fileSize)
				{
					kind = kind->older;
				}
				else if ((uint32_t)size != wanted)
				{
					*why = "block " + std::to_string(blocks) + " of the save (behaviour " + std::to_string(behaviour) + ") is " + std::to_string(size) + " bytes, and a block of its kind is " +
						std::to_string(wanted) + " bytes " + (toFile ? "in this build" : "in a save");
					return false;
				}
			}
		}

		const size_t from = out->size();

		if (kind)
		{
			const uint32_t made = toFile ? kind->fileSize : kind->nativeSize;

			if ((uint64_t)made > (uint64_t)size * kSaveLayoutMostGrowth)
			{
				*why = "block " + std::to_string(blocks) + " of the save would be " + std::to_string(made) + " bytes made from " + std::to_string(size) + ", more than " + std::to_string(kSaveLayoutMostGrowth) + " times as many";
				return false;
			}

			out->resize(from + made);

			if (toFile)
			{
				SaveLayout_KindToFile(*kind, body + at, out->data() + from);
			}
			else
			{
				SaveLayout_KindToNative(*kind, body + at, out->data() + from);
			}

			// the block's own size says the size it has now
			const int32_t newSize = (int32_t)made;
			memcpy(out->data() + from + 4, &newSize, 4);
		}
		else
		{
			out->insert(out->end(), body + at, body + at + size);
		}

		at += (size_t)size;
		blocks++;
	}

	return true;
}

#endif
