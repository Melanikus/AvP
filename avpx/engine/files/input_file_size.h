// input_file_size.h: the most bytes a file the game reads may hold. Written 2026-12-18 for the AvP port (the 64-bit Windows build, AvP #471).
//
// WHY. Much of the game's reading keeps a file's size, or a place in it, in an int: 32 bits, at most 2147483647, on every build. On the
// 32-bit build no file that big could be held in memory whole anyway, so it went no further than a failed allocation. On the 64-bit build
// it could be, and a size past an int's most would turn negative or wrap round, and a read could then go past the end of what was asked
// for. The game's files are far smaller than that (the biggest in a Steam install, measured 2026-12-18: 30,372,122 bytes, a film), so a
// file that big isn't one of them, and nothing in the game needs to read it.
//
// WHERE IT IS ASKED. The game opens a file to read through four doors: avp_fopen, avp_open_userfile and avp_CreateFile (utilities.cpp),
// and FileStream::Open (FileStream.cpp). Each asks InputFile_SizeIsReadable (FileStream.h) about the file it has just opened, before any
// of it is read, and closes it again when the answer is no, as if it couldn't be opened. The size is asked of the open file itself, never
// of its name, so a file put in its place in between can't slip past. A file opened only to be written isn't asked: it is the game's own
// output. One opened with "+" reads as well, so it is asked (avp_fopen and avp_open_userfile, since 2026-12-18).
//
// THE OTHER WAYS IN (each read of a file that doesn't go through those doors, as of 2026-12-18, and why its size is safe):
//   - the film decoders (dependencies/libbinkdec and libsmackerdec, FileStream::Open, a standard stream): each refuses a file of more than
//     2147483647 bytes itself (BK-P24, SM-P20), as they are libraries that know nothing of the game;
//   - ConfigFile.cpp, the settings file (a standard stream): asks InputFile_SizeIsReadable itself;
//   - avpx/renderer/direct3d9/d3_func.cpp and render_gl.cpp, the shaders: refused past their own kMostShaderFileBytes (4 MB and 256 KB). In d3_func.cpp a
//     shader compiled from the folder, and each file it #includes, is read that way too (shader_include.h holds what it may include and
//     how much in all), and the console's font picture goes through FileStream::Open. Their other streams (d3_func.cpp's two,
//     render_gl.cpp's second) only see whether a file is there, and read nothing;
//   - servers_cfg_file.cpp: reads at most kServersCfgMostBytes + 1 bytes; servers_yes_store.cpp: at most the room its caller gives;
//   - build_identity.cpp and level_log.cpp (a file's sum), and plain_write.h's PlainWrite_CopyFile: read in 64 KB pieces, counted in a
//     64-bit number, so any size is safe;
//   - hudson.cpp (a test run's check of a save): reads one block of a fixed size; level_log.h: reads only its own first line back;
//   - log_files.h, mark_files.h and logString.cpp: open only to write, append, or ask a file's attributes;
//   - the smacker encoder (dependencies/libsmackerenc: the game doesn't use it, tests/smacker_encoder_test builds its source): its own
//     temporary file, made new and taken away when it is closed, read back only where it wrote it, and the film it writes;
//     winmain.cpp's freopen opens the debug console (CONOUT$) to write to it;
//   - posix (the Linux build): /proc/self/status a line at a time into 256 bytes, /dev/urandom a fixed count; os_compat_posix.cpp's
//     CreateFile is the Linux body of the doors themselves (its windows.h only names it), and plain_write_posix.h's openat the Linux
//     body of PlainWrite_Open;
//   - plain_write.h's PlainWrite_FOpen opens to write; with a mode holding + it reads too, and avp_fopen and avp_open_userfile ask that
//     file's size (no other code of the game asks such a mode, 2026-12-18);
//   - hudson_video_writer.cpp and render_tripwire.cpp load Windows' own libraries by fixed names, from its own folder only, and
//     platform_sound_posix.cpp libasound by a fixed name: the system's loader reads them, and the game reads none of their bytes.
// A new reader goes through a door, or is added here with its own bound. tests/input_file_size_test.cpp holds the same list as data (its
// kReaders: each file of the game's code, the folders tools/game-folders.txt names for it, that opens a file without a door, and how many
// times), reads all that source, and fails on a reader that isn't on it. What it can't see, its head says: a name made while the game runs
// or pasted together by the preprocessor (##), a file opened some other way than by a name on its lists, and code outside the folders it
// reads (the game's own, and the libraries' source folders under dependencies/).
//
// WHAT IT ANSWERS. A file of 0 to 2147483647 bytes can be read. One that holds more, or whose size can't be told (the system won't
// say), can't, and the game's log says so by the file's name, each time it is opened.
//
// tests/input_file_size_test.cpp tries the answer at its edges, and opens files of 2147483647 and 2147483648 bytes (sparse, so they take
// no room on the disk) through each kind of door. The film decoders' own refusals are tried in tests/bink_file_size_test.cpp and
// tests/smacker_file_size_test.cpp.

#ifndef INPUT_FILE_SIZE_H
#define INPUT_FILE_SIZE_H

#include <stdint.h>
#include <string.h>
#include <string>

// The most bytes a file the game reads may hold: the most an int can hold
static const uint64_t kInputFileMostBytes = 2147483647;

// The longest part of a file's name the log shows, in bytes: a whole path, as Windows' MAX_PATH allows
static const size_t kInputFileNameShown = 260;

// Why a file the game has opened to read mustn't be read, as the log says it: empty when it can be read. sizeKnown is false when the
// system wouldn't say how big the file is, and then bytes means nothing.
inline std::string InputFile_WhyNotReadable(const char *name, bool sizeKnown, uint64_t bytes)
{
	if (sizeKnown && bytes <= kInputFileMostBytes)
	{
		return std::string();
	}

	// The name as the log can show it: at most kInputFileNameShown bytes of it, each control character shown as '?', so a hostile name
	// can't break the log's lines (plain_file_name.h's PlainFileName_Printable does the same, but keeps only a file's name, not a path)
	std::string shown = name ? std::string(name, strnlen(name, kInputFileNameShown)) : std::string("(no name)");

	for (size_t i = 0; i < shown.size(); i++)
	{
		unsigned char const c = (unsigned char)shown[i];

		if (c < 32 || c == 127)
		{
			shown[i] = '?';
		}
	}

	if (!sizeKnown)
	{
		return "The file " + shown + " wasn't read: the system wouldn't say how big it is, and the game reads no file of more than " +
			std::to_string(kInputFileMostBytes) + " bytes";
	}

	return "The file " + shown + " wasn't read: it holds " + std::to_string(bytes) + " bytes, and the game reads no file of more than " +
		std::to_string(kInputFileMostBytes);
}

#endif
