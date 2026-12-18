// Reading a saved game's file into memory, with every size checked before it is used. Written 2026-12-06 for the AvP port.
//
// A save file is input from outside the game: anyone can put a file in the save folder, or change one that's there. The loader
// (LoadSavedGame, savegame.cpp) used to take the file's size from GetFileSize, which gives only the lower 32 bits of it, keep that in an
// int, ask for that much memory, and read the file without looking at how much it got. So:
//   - a file of 4 GB or more was read as only its first few bytes, the rest of its size lost;
//   - a file of 2 GB to 4 GB gave a size below zero, which asked for more memory than there is, and that stops the game;
//   - any size up to that was taken, because nothing said how big a save may be;
//   - a read that came back short left the rest of the memory unset, and the loader read those bytes as if they were the save.
// None of these read or wrote outside the memory set aside for the file (the loader's own checks keep it inside), but a file could stop
// the game, or be loaded from bytes it never had.
//
// Now the size is a 64-bit number, held to the sizes a save may be before any memory is set aside, and every byte has to be read. What a
// save's packed part says it unpacks to is held to the same sizes, before the unpacker sets memory aside for that. A save refused for
// any of these says why in the log, and the player is told it couldn't be loaded, as for any other broken save. The list of saves reads
// each one's first block the same way (GetHeaderInfoForSaveSlot, menus.cpp).
//
// It's on its own, beside save_file_write.h, so that a test can try it on real files (tests/save_file_read_test.cpp).
#ifndef SAVE_FILE_READ_H
#define SAVE_FILE_READ_H

#include "os_header.h"
#include <stdio.h>
#include <string>

// The largest a save file may be, and the most its packed part may say it unpacks to. The largest save the game made on this PC
// (measured 2026-12-06, 10 saves the game wrote) is 151,244 bytes, and it unpacks to 350,459 bytes; none unpacks to more than 2.67 times
// its file. 32 MB, the number level files are held to (level_file_sum.h), is over 90 times that: room for any save the game makes, and
// none for a file made to fill the computer's memory.
static const long long kSaveFileMostBytes = 32LL << 20;

// Whether a save file, or what its packed part unpacks to, of this many bytes may be loaded: more than none, and no more than the most
// above. The size is a 64-bit number, so that a file of 4 GB or more can't pass for a small one.
static inline bool SaveFile_SizeIsUsable(long long bytes)
{
	return bytes > 0 && bytes <= kSaveFileMostBytes;
}

// The file's size, from Windows, as a 64-bit number, or -1 if Windows can't say
static inline long long SaveFile_SizeOf(HANDLE file)
{
	LARGE_INTEGER size;

	return ::GetFileSizeEx(file, &size) ? size.QuadPart : -1;
}

// Reads bytes bytes of the file into memory, and says whether it got every one of them. Windows can read fewer than it was asked for and
// still say it worked, so the amount is checked as well (as SaveFile_WriteOnePart does for writing, save_file_write.h).
static inline bool SaveFile_ReadAll(HANDLE file, void *memory, DWORD bytes)
{
	DWORD got = 0;

	return ::ReadFile(file, memory, bytes, &got, NULL) != 0 && got == bytes;
}

// The line for the log when a save is refused for its file's size. bytes is -1 when the size couldn't be found. The line never names
// the file: it's in the player's own folders.
static inline std::string SaveFile_SizeRefusalLine(long long bytes)
{
	char size[32];

	snprintf(size, sizeof(size), "%lld", bytes);

	if (bytes < 0)
	{
		return "save: not loaded: its file's size can't be found";
	}

	if (bytes == 0)
	{
		return "save: not loaded: its file is empty";
	}

	return std::string("save: not loaded: its file is ") + size + " bytes, larger than any save the game makes";
}

// The line for the log when a save's file couldn't be read whole
static inline std::string SaveFile_ShortReadLine(long long bytes)
{
	char size[32];

	snprintf(size, sizeof(size), "%lld", bytes);

	return std::string("save: not loaded: its file of ") + size + " bytes couldn't be read whole";
}

// The line for the log when a save is refused for what its packed part says it unpacks to. Nothing has been unpacked then: bytes is
// only what the package says.
static inline std::string SaveFile_UnpackedRefusalLine(long long bytes)
{
	char size[32];

	snprintf(size, sizeof(size), "%lld", bytes);

	return std::string("save: not loaded: it says it unpacks to ") + size + " bytes, " +
		((bytes <= 0) ? "which no save does" : "larger than any save the game makes");
}

#endif
