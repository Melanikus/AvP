// The game's half of the level editor's Link with AVP: the module links the editor sends while the game runs. Moved here from projload.cpp
// on 2026-12-06 for the AvP port, so that a unit test can build it without the rest of the level loader (tests/module_link_game_test.cpp).
//
// Only a Debug build has it. All of it is inside #if debug, and screenshot.cpp turns it on with Shift and the save-camera key (F7), under
// AVP_DEBUG_VERSION; from then on it runs every frame. The editor's side is in the level editor's src/host/module_link_avp.h.
//
// HOW IT WORKS. Every frame it writes where the camera is to avp_rifs/module.bbb, for the editor. If the editor has written
// avp_rifs/module.aaa, it reads it, puts the links it holds in place, and deletes it. The file holds the level's file name in 60 bytes, then
// for each module with links its object's index number and how many links it has, then for each link the linked object's index number and
// its branch number. Every number is 4 bytes.
//
// module.aaa comes from outside the game, so nothing in it is trusted, even though the level editor writes it. Every read is checked
// against the file's size, every index number must name a module of this level, every branch must go forward and no further than the end
// of its list, as a level's own lists must, and the last module must end where the file does. A file that breaks any of that is
// refused whole: it changes no module, the screen says why, and it is deleted, so it isn't read again next frame. Until 2026-12-06
// such a file could make the game read and write outside its memory.
//
// A module's new links replace its old list, which is freed, so that list must be the game's own memory (AllocateMem), not the level's
// pool. The level loader makes every module's list that way when a Debug build runs with -keeprif (projload.cpp, copy_rif_data), and
// only then does this read the file.

#include <stdio.h>
#include <string.h>

#include "3dc.h"
#include "module.h"
#include "chunk_load.hpp"
#include "mishchnk.hpp"
#include "chunk_object.hpp"
#include "ourasert.h"
#include "utilities.h"

extern RIFFHANDLE env_rif;
extern void NewOnScreenMessage(char *messagePtr);

#if debug

extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;
extern BOOL KeepMainRifFile;

// The level's file name, at the start of the file
static DWORD const NameBytes = 60;

// The most the file may hold after the name: room for 65,536 modules with 31 links each, at 8 bytes a module and 8 a link
static DWORD const MostLinkBytes = 16 * 1024 * 1024;

// Says on the screen why module.aaa was refused. NewOnScreenMessage takes a char *, so the words are copied into a buffer of this file's,
// which stays as it is while the message is shown.
static void SayRefused(char const * why)
{
	static char message[128];
	_snprintf_s(message, sizeof(message), _TRUNCATE, "MODULE LINKS REFUSED: %s", why);
	NewOnScreenMessage(message);
}

// Whether the file is for the level that is running: the name in its first 60 bytes and the level's file name are the same, leaving out
// any folders in front of either (up to the last / or :), and with no difference between capital and small letters
static bool ForThisLevel(unsigned char const * bytes)
{
	// the 60-byte name field, and one more byte, always 0, to end it
	char name[NameBytes + 1] = { 0 };
	memcpy(name, bytes, NameBytes);

	char const * const levelFile = env_rif->fc->filename;

	// a level read from no file can't be the one the editor has open
	if (!levelFile)
	{
		return false;
	}

	char const * fileName = name;
	char const * levelName = levelFile;

	for (char const * c = name; *c; c++)
	{
		if (*c == '/' || *c == ':')
		{
			fileName = c + 1;
		}
	}

	for (char const * c = levelFile; *c; c++)
	{
		if (*c == '/' || *c == ':')
		{
			levelName = c + 1;
		}
	}

	return _stricmp(fileName, levelName) == 0;
}

// One 4-byte number from the file's bytes, at place, if the file holds all 4 of them. place then moves on past it.
static bool ReadNumber(unsigned char const * bytes, DWORD size, DWORD & place, int & number)
{
	// place is never past the end of the file, so this can't wrap round
	if (size - place < 4)
	{
		return false;
	}

	memcpy(&number, bytes + place, 4);
	place += 4;
	return true;
}

// The module of the object with this index number in the level's file, or 0 if there isn't one: no object has the number, the object
// isn't a module, or it is the infinite module. MainScene.sm_marray lists the infinite module first, then the module of each object whose
// program_object_index is 0, 1, 2 and so on, and ends with a 0; listCount counts the entries before that 0.
static MODULE * ModuleOfObject(int indexNumber, int listCount)
{
	Object_Chunk * const object = env_rif->fc->get_object_by_index(indexNumber);

	if (!object || object->program_object_index < 0 || object->program_object_index >= listCount - 1)
	{
		return 0;
	}

	MODULE * const module = MainScene.sm_marray[object->program_object_index + 1];
	return (module && module->m_type == mtype_module && !(module->m_flags & m_flag_infinite)) ? module : 0;
}

// Why the modules after the name can't be used, or 0 if they can: each number is read from inside the file, each index number names a
// module of this level, each count of links fits the file and the level's list of modules, each branch goes forward and no further than
// the end of its list, and the last module ends where the file does
static char const * WhyModulesRefused(unsigned char const * bytes, DWORD size, int listCount)
{
	DWORD place = NameBytes;

	while (place < size)
	{
		int indexNumber = 0;
		int linkCount = 0;

		if (!ReadNumber(bytes, size, place, indexNumber) || !ReadNumber(bytes, size, place, linkCount))
		{
			return "THE FILE ENDS PART OF THE WAY THROUGH A MODULE";
		}

		if (!ModuleOfObject(indexNumber, listCount))
		{
			return "IT NAMES A MODULE THIS LEVEL HASN'T GOT";
		}

		// each link takes 8 bytes, so the count must fit in what is left of the file
		if (linkCount < 0 || (DWORD)linkCount > (size - place) / 8)
		{
			return "A MODULE'S COUNT OF LINKS DOESN'T FIT THE FILE";
		}

		// A list may name a module more than once, but none is longer than the level's list of modules. Of the 13,368 lists in the 65
		// levels Steam's game has, none is longer than its level's count of modules: the closest is 43 links in a level of 47.
		if (linkCount > listCount)
		{
			return "A MODULE HAS MORE LINKS THAN THE LEVEL HAS MODULES";
		}

		for (int n = 0; n < linkCount; n++)
		{
			int linkedNumber = 0;
			int branch = 0;

			if (!ReadNumber(bytes, size, place, linkedNumber) || !ReadNumber(bytes, size, place, branch))
			{
				return "THE FILE ENDS PART OF THE WAY THROUGH A LINK";
			}

			if (!ModuleOfObject(linkedNumber, listCount))
			{
				return "IT LINKS TO A MODULE THIS LEVEL HASN'T GOT";
			}

			// A branch makes the game jump along the list to the place it names. It goes forward, as far as the end of the list and no
			// further, as the level's own lists must (chunk_object.cpp, VModule_Array_Chunk): a place after this link's own, and at most
			// the count of links, which is the end of the list.
			if (branch != 0 && (branch <= n || branch > linkCount))
			{
				return "A LINK BRANCHES BACK, OR PAST THE END OF ITS LIST";
			}
		}
	}

	return 0;
}

// Puts each module's links in place, from a file WhyModulesRefused has passed, so every read here is inside the file and every index number
// names a module. A module given links gets a new list in place of the one it had; a module given none keeps the one it had.
static void PutLinksInPlace(unsigned char const * bytes, DWORD size, int listCount)
{
	DWORD place = NameBytes;

	while (place < size)
	{
		int indexNumber = 0;
		int linkCount = 0;
		ReadNumber(bytes, size, place, indexNumber);
		ReadNumber(bytes, size, place, linkCount);

		if (linkCount == 0)
		{
			continue;
		}

		MODULE * const module = ModuleOfObject(indexNumber, listCount);

		// the links, then the end of the list. All of it starts as 0, so no part of it is left as the memory was.
		VMODULE * const links = (VMODULE *)AllocateMem(sizeof(VMODULE) * (linkCount + 1));
		memset(links, 0, sizeof(VMODULE) * (linkCount + 1));

		for (int n = 0; n < linkCount; n++)
		{
			int linkedNumber = 0;
			int branch = 0;
			ReadNumber(bytes, size, place, linkedNumber);
			ReadNumber(bytes, size, place, branch);

			// a link's name is its place in the list
			links[n].vmod_type = vmtype_vmodule;
			memcpy(links[n].vmod_name, &n, sizeof(int));
			links[n].vmod_mref.mref_ptr = ModuleOfObject(linkedNumber, listCount);

			// A branch number other than 0 makes the link a branch (vmodi_bra_vc) to the link at that place in the list.
			// WhyModulesRefused has held it to a place after this link's own, and at most linkCount, the end of the list.
			if (branch != 0)
			{
				links[n].vmod_instr = vmodi_bra_vc;
				links[n].vmod_data.vmodidata_ptr = &links[branch];
			}
			else
			{
				links[n].vmod_instr = vmodi_null;
				links[n].vmod_data.vmodidata = 0;
			}
		}

		links[linkCount].vmod_type = vmtype_term;
		memcpy(links[linkCount].vmod_name, &linkCount, sizeof(int));

		// the old list is the game's own memory (see the top of this file), so it can be freed
		if (module->m_vmptr)
		{
			DeallocateMem(module->m_vmptr);
		}

		module->m_vmptr = links;
	}
}

void LoadModuleData()
{
	GLOBALASSERT(env_rif);

	HANDLE file = avp_CreateFile ("avp_rifs/module.bbb", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_FLAG_RANDOM_ACCESS, 0);
	unsigned long byteswritten;
	WriteFile(file,&Global_VDB_Ptr->VDB_World,sizeof(VECTORCH),&byteswritten,0);
	WriteFile(file,&Global_VDB_Ptr->VDB_Mat,sizeof(MATRIXCH),&byteswritten,0);

	CloseHandle(file);

	file = avp_CreateFile ("avp_rifs/module.aaa", GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, 0);

	if(file==INVALID_HANDLE_VALUE) return;

	// Only with -keeprif is the level's file kept, and only then are the modules' lists the game's own memory, which new links can replace
	// (see the top of this file). Without it the file is left for a game that runs with it.
	if(!KeepMainRifFile || !env_rif->fc)
	{
		CloseHandle(file);
		NewOnScreenMessage("MODULE UPDATING REQUIRES -KEEPRIF OPTION.");
		return;
	}

	// The whole file is read at once, if its size is one it can have
	char const * why = 0;
	unsigned char * bytes = 0;
	DWORD size = 0;
	LARGE_INTEGER fileSize;

	if (!GetFileSizeEx(file, &fileSize) || fileSize.QuadPart < NameBytes || fileSize.QuadPart > NameBytes + MostLinkBytes)
	{
		why = "ITS SIZE CAN'T BE RIGHT";
	}
	else
	{
		size = (DWORD)fileSize.QuadPart;
		bytes = (unsigned char *)AllocateMem(size);
		DWORD bytesRead = 0;

		if (!ReadFile(file, bytes, size, &bytesRead, 0) || bytesRead != size)
		{
			why = "IT COULDN'T BE READ WHOLE";
		}
	}

	CloseHandle(file);

	// A file for another level (the editor may have another one open) is deleted, and nothing is said
	if (!why && ForThisLevel(bytes))
	{
		int listCount = 0;

		while (MainScene.sm_marray && MainScene.sm_marray[listCount])
		{
			listCount++;
		}

		why = WhyModulesRefused(bytes, size, listCount);

		if (!why)
		{
			PutLinksInPlace(bytes, size, listCount);
		}
	}

	if (why)
	{
		SayRefused(why);
	}

	if (bytes)
	{
		DeallocateMem(bytes);
	}

	DeleteFile("avp_rifs/module.aaa");
}
#endif
