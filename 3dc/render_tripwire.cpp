// render_tripwire.cpp: the stand-in device (render_tripwire.h says what it's for). Written 2026-12-03 for the AvP
// port.
//
// HOW A CALL IS COUNTED. Each of the device's methods (render_tripwire_device.h, made by tools/gen-tripwire.js from the Windows SDK's own
// d3d9.h, so none is missed and none made up) calls Tripwire_Note with its own number and _ReturnAddress(): the address in the game the
// call came from. A place is that address and that method. At most kTripwireMostPlaces are kept; past that, the calls are still counted,
// in the total and by method, and the report says how many weren't placed.
//
// HOW A CALL IS ANSWERED. With a failure (D3DERR_INVALIDCALL), every interface it would have given back set to null, and anything a Get
// fills in set to zeros: code that checks what it's given sees nothing, and code that doesn't reads zeros, never garbage.
//
// A CALL MADE INSIDE ANOTHER MODULE (D3DX, which the game asks to load pictures, asks the device for its abilities on the way) is charged
// to the game's own line that asked: going up the stack, past the frames outside the game's exe, the first frame inside it again. The
// report says the call came through another module. If the stack can't be walked that far, the call keeps the address it came from.
//
// NAMING A PLACE. At the report, DbgHelp (Windows' own) reads the game's symbols (the .pdb beside the exe) to turn each address into its
// function, file and line; only the file's name is written, never the folder it was built in. Without the symbols, the address is
// written as an offset into the exe, which the same build's .pdb names later. DbgHelp is never one of the exe's imports: the report loads
// it from Windows' own folder and nowhere else (LoadLibraryEx with LOAD_LIBRARY_SEARCH_SYSTEM32), so a dbghelp.dll put beside the game is
// never picked up, and a player's game never loads it at all; if it can't be loaded, the offsets are written (modified 2026-12-03 for the
// AvP port).

#include "render_tripwire.h"

#include <windows.h>
#include <d3d9.h>
#include <dbghelp.h>
#include <intrin.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <new>
#include <string>
#include <vector>

#include "logstring.h"

bool Headless = false;
bool HeadlessControl = false;

namespace
{
	// The most places kept, and the most lines the report writes
	int const kTripwireMostPlaces = 1024;
	int const kTripwireMostLinesWritten = 200;

	void Tripwire_Note(int call, void *where);

	// The header's texture stand-in: a picture made in memory (MemoryPicture, below) is one, with only its locks and its count its own, so
	// every other call made to one is counted here
	uint64_t textureCalls = 0;

	void Tripwire_NoteTexture(int, void *)
	{
		textureCalls++;
	}

#include "render_tripwire_device.h"

	struct Place
	{
		void *where;
		int call;
		bool through;   // the call was made inside another module, which the game's line at where asked
		uint64_t times;
	};

	uint64_t total = 0;
	uint64_t unplaced = 0;
	uint64_t byCall[TRIPWIRE_CALLS] = {};
	Place places[kTripwireMostPlaces] = {};
	int placeCount = 0;
	bool controlMade = false;
	TripwireDevice theDevice;

	// The game's exe, from its first byte to its last, for telling a call the game made from one another module made
	bool InTheExe(void *address)
	{
		static uintptr_t start = 0;
		static uintptr_t end = 0;

		if (!start)
		{
			char const *const exe = (char const *)GetModuleHandle(NULL);
			IMAGE_DOS_HEADER const *const dos = (IMAGE_DOS_HEADER const *)exe;
			IMAGE_NT_HEADERS const *const nt = (IMAGE_NT_HEADERS const *)(exe + dos->e_lfanew);
			start = (uintptr_t)exe;
			end = start + nt->OptionalHeader.SizeOfImage;
		}

		uintptr_t const a = (uintptr_t)address;
		return a >= start && a < end;
	}

	// For a call made inside another module: the first frame up the stack back inside the exe, past that module's, or null
	void *TheGamesLine()
	{
		void *frames[48];
		USHORT const n = CaptureStackBackTrace(0, 48, frames, NULL);
		bool outside = false;

		for (USHORT i = 0; i < n; i++)
		{
			if (!InTheExe(frames[i]))
			{
				outside = true;
			}
			else if (outside)
			{
				return frames[i];
			}
		}

		return NULL;
	}

	void Tripwire_Note(int call, void *where)
	{
		total++;
		byCall[call]++;
		bool through = false;

		if (!InTheExe(where))
		{
			void *const line = TheGamesLine();

			if (line)
			{
				where = line;
				through = true;
			}
		}

		for (int i = 0; i < placeCount; i++)
		{
			if (places[i].where == where && places[i].call == call)
			{
				places[i].times++;
				return;
			}
		}

		if (placeCount < kTripwireMostPlaces)
		{
			places[placeCount].where = where;
			places[placeCount].call = call;
			places[placeCount].through = through;
			places[placeCount].times = 1;
			placeCount++;
		}
		else
		{
			unplaced++;
		}
	}

	// DbgHelp's five functions the report uses, from dbghelp.dll loaded out of Windows' own folder only (the top of this file says why), or
	// none of them when it can't be (ready false): then every place is written as an offset into the exe
	struct Symbols
	{
		HMODULE dll = NULL;
		decltype(&SymSetOptions) setOptions = NULL;
		decltype(&SymInitialize) initialize = NULL;
		decltype(&SymFromAddr) fromAddress = NULL;
		decltype(&SymGetLineFromAddr64) lineFromAddress = NULL;
		decltype(&SymCleanup) cleanup = NULL;
		bool ready = false;
	};

	Symbols LoadTheSymbols()
	{
		Symbols s;
		s.dll = LoadLibraryExA("dbghelp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);

		if (!s.dll)
		{
			return s;
		}

		s.setOptions = (decltype(&SymSetOptions))GetProcAddress(s.dll, "SymSetOptions");
		s.initialize = (decltype(&SymInitialize))GetProcAddress(s.dll, "SymInitialize");
		s.fromAddress = (decltype(&SymFromAddr))GetProcAddress(s.dll, "SymFromAddr");
		s.lineFromAddress = (decltype(&SymGetLineFromAddr64))GetProcAddress(s.dll, "SymGetLineFromAddr64");
		s.cleanup = (decltype(&SymCleanup))GetProcAddress(s.dll, "SymCleanup");

		if (s.setOptions && s.initialize && s.fromAddress && s.lineFromAddress && s.cleanup)
		{
			s.setOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
			s.ready = s.initialize(GetCurrentProcess(), NULL, TRUE) != FALSE;
		}

		return s;
	}

	void LetGoOfTheSymbols(Symbols &s)
	{
		if (s.ready)
		{
			s.cleanup(GetCurrentProcess());
		}

		if (s.dll)
		{
			FreeLibrary(s.dll);
		}

		s = Symbols();
	}

	// A place in the game, as its function and its file's name and line, or as an offset into the exe
	std::string NameOf(void *where, Symbols const &symbols)
	{
		HANDLE const process = GetCurrentProcess();
		DWORD64 const address = (DWORD64)(uintptr_t)where;
		std::string out;

		char buffer[sizeof(SYMBOL_INFO) + 256] = {};
		SYMBOL_INFO *const symbol = (SYMBOL_INFO *)buffer;
		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
		symbol->MaxNameLen = 255;
		DWORD64 offset = 0;

		if (symbols.ready && symbols.fromAddress(process, address, &offset, symbol))
		{
			out = symbol->Name;
		}

		IMAGEHLP_LINE64 line = {};
		line.SizeOfStruct = sizeof(line);
		DWORD lineOffset = 0;

		if (symbols.ready && symbols.lineFromAddress(process, address, &lineOffset, &line) && line.FileName)
		{
			char const *const name = strrchr(line.FileName, '\\');
			out += std::string(" (") + (name ? name + 1 : line.FileName) + ":" + std::to_string(line.LineNumber) + ")";
		}

		if (out.empty())
		{
			char hex[40];
			snprintf(hex, sizeof(hex), "exe+0x%llx", (unsigned long long)(address - (DWORD64)(uintptr_t)GetModuleHandle(NULL)));
			out = hex;
		}

		return out;
	}

	// PICTURES IN MEMORY (added 2026-12-03 for the AvP port). With no card, R_CreateTexture makes each picture here: a texture that holds
	// nothing until it's locked, when it hands out a buffer of the picture's own size, and lets go of it when it's unlocked. So a picture's
	// file is still read and decoded, and checked, as on a card (the path its hostile input takes), and the picture keeps its own id;
	// nothing of it is kept after. Every other call made to one is counted with the texture stand-in's (Tripwire_NoteTexture), and refused.
	uint64_t picturesMade = 0;
	uint64_t picturesLetGo = 0;
	uint32_t const kMostPictureSide = 16384;   // the most a card takes on a side; a picture asked bigger is refused, as a card refuses it

	class MemoryPicture : public TripwireTexture
	{
	public:
		MemoryPicture(uint32_t width, uint32_t height, uint32_t bytesPerPixel) : wide(width), tall(height), bytes(bytesPerPixel)
		{
		}

		STDMETHOD_(ULONG, AddRef)()
		{
			return ++references;
		}

		STDMETHOD_(ULONG, Release)()
		{
			ULONG const left = --references;

			if (left == 0)
			{
				picturesLetGo++;
				delete this;
			}

			return left;
		}

		// Only the whole of its one level, once at a time: a buffer of the picture's size. At most 16384 x 16384 x 4 bytes, worked out in 64
		// bits, so the sum can't wrap; with no memory for it, the lock fails as a card's would.
		STDMETHOD(LockRect)(UINT level, D3DLOCKED_RECT *locked, CONST RECT *part, DWORD)
		{
			if (level != 0 || part || !locked || pixels)
			{
				return D3DERR_INVALIDCALL;
			}

			uint64_t const size = (uint64_t)wide * tall * bytes;
			pixels = new (std::nothrow) uint8_t[(size_t)size];

			if (!pixels)
			{
				return E_OUTOFMEMORY;
			}

			locked->Pitch = (INT)(wide * bytes);
			locked->pBits = pixels;
			return D3D_OK;
		}

		STDMETHOD(UnlockRect)(UINT level)
		{
			if (level != 0 || !pixels)
			{
				return D3DERR_INVALIDCALL;
			}

			delete[] pixels;
			pixels = NULL;
			return D3D_OK;
		}

	private:
		~MemoryPicture()
		{
			delete[] pixels;
		}

		uint32_t const wide;
		uint32_t const tall;
		uint32_t const bytes;
		ULONG references = 1;
		uint8_t *pixels = NULL;
	};
}

IDirect3DDevice9 *Tripwire_Device()
{
	return &theDevice;
}

IDirect3DTexture9 *Tripwire_MemoryPicture(uint32_t width, uint32_t height, uint32_t bytesPerPixel)
{
	if (width == 0 || height == 0 || width > kMostPictureSide || height > kMostPictureSide ||
		(bytesPerPixel != 1 && bytesPerPixel != 2 && bytesPerPixel != 4))
	{
		return NULL;
	}

	MemoryPicture *const picture = new (std::nothrow) MemoryPicture(width, height, bytesPerPixel);

	if (picture)
	{
		picturesMade++;
	}

	return picture;
}

uint64_t Tripwire_Calls()
{
	return total;
}

__declspec(noinline) void Tripwire_TheControl()
{
	if (!HeadlessControl || controlMade)
	{
		return;
	}

	controlMade = true;

	// The one deliberate call, through the pointer the game holds: the report must name this place, once
	Tripwire_Device()->TestCooperativeLevel();
}

void Tripwire_Report()
{
	LogString("headless: the stand-in device had " + std::to_string(total) + " calls (0 is the bar)" +
		(unplaced ? ", " + std::to_string(unplaced) + " of them from places past the " + std::to_string(kTripwireMostPlaces) + " kept" : "") +
		(textureCalls ? ", and its pictures " + std::to_string(textureCalls) + " besides their locks" : ""));
	LogString("headless: pictures made in memory " + std::to_string(picturesMade) + ", let go of " + std::to_string(picturesLetGo) +
		" (the rest are still held as the game ends)");

	if (total == 0)
	{
		return;
	}

	// By method, the most first
	std::vector<int> calls;

	for (int i = 0; i < TRIPWIRE_CALLS; i++)
	{
		if (byCall[i])
		{
			calls.push_back(i);
		}
	}

	std::sort(calls.begin(), calls.end(), [](int a, int b) { return byCall[a] > byCall[b]; });
	std::string line = "headless: by call:";

	for (int c : calls)
	{
		line += std::string(" ") + TripwireCallNames[c] + " " + std::to_string(byCall[c]) + ",";
	}

	LogString(line);

	// By place, the most first, named from the game's symbols where they can be read
	Symbols symbols = LoadTheSymbols();
	std::vector<Place> sorted(places, places + placeCount);
	std::sort(sorted.begin(), sorted.end(), [](Place const &a, Place const &b) { return a.times > b.times; });
	int written = 0;

	for (Place const &p : sorted)
	{
		if (written == kTripwireMostLinesWritten)
		{
			LogString("headless: and " + std::to_string(sorted.size() - written) + " more places");
			break;
		}

		written++;
		LogString("headless: " + std::string(TripwireCallNames[p.call]) + " " + std::to_string(p.times) + " times, from " +
			NameOf(p.where, symbols) + (p.through ? ", through another module (D3DX)" : ""));
	}

	LetGoOfTheSymbols(symbols);
}

void Tripwire_Forget()
{
	total = 0;
	unplaced = 0;
	textureCalls = 0;
	memset(byCall, 0, sizeof(byCall));
	memset(places, 0, sizeof(places));
	placeCount = 0;
	controlMade = false;
}
