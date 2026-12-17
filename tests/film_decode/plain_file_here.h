// plain_file_here.h: how a test program or a small tool is given a file to read: by the plain name of a file in the folder it runs in. Written 2026-12-16 for the AvP port (the
// Snyk Code gate read every path that came from a command line, or from the environment, as a Path Traversal at the fopen that took it).
//
// A word from outside is never made into a path. It is only a NAME TO LOOK FOR: this walks the files of the folder the program runs in, and the name it gives back is the one the
// folder itself lists, which is exactly the word. So a word cannot name a place outside the folder (no "..", no drive, no folder, no device), and what is opened is the folder's own
// spelling of a file that is there. A word that isn't a plain name, or names no regular file here, gives back why, and the caller says it and goes no further. A link to a file counts
// as the file: the film tests link the game's films into the folder they run in.
//
// Used by the film tools (tests/film_decode/*.cpp and tests/avpx_raw_to_mp4_test.cpp).

#ifndef PLAIN_FILE_HERE_H
#define PLAIN_FILE_HERE_H

#include <string.h>
#include <filesystem>
#include <string>
#include <system_error>

// The most bytes a file's name may have here (the longest a file's name can be on the systems this runs on)
const size_t kPlainFileHereMostBytes = 255;

// Why a word can't be a plain file name, or 0 if it can: it is not empty, not longer than a file's name can be, has no control character, has nothing in it that names a folder or a
// drive or a place on one (a slash either way, a colon), and is not "." or ".."
inline const char *PlainFileHere_WhyNotAName(const char *word)
{
	if (word == NULL || word[0] == '\0')
	{
		return "no file name was given";
	}

	size_t const length = strnlen(word, kPlainFileHereMostBytes + 1);

	if (length > kPlainFileHereMostBytes)
	{
		return "the file name is too long";
	}

	for (size_t at = 0; at < length; at++)
	{
		unsigned char const letter = (unsigned char)word[at];

		if (letter < 0x20 || letter == 0x7f)
		{
			return "the file name has a control character in it";
		}

		if (letter == '/' || letter == '\\' || letter == ':')
		{
			return "the file name has a folder or a drive in it: it has to be the name of a file in the folder the program runs in";
		}
	}

	if (strcmp(word, ".") == 0 || strcmp(word, "..") == 0)
	{
		return "the file name is a folder's, not a file's";
	}

	return 0;
}

// The file in the folder the program runs in whose name is exactly word, as the folder lists it (a name to open as it is). False, with why saying what was wrong, when word isn't a
// plain name or no regular file of that name is here. Nothing is made of word: it is only compared with the names the folder lists.
inline bool PlainFileHere_Find(const char *word, std::string *name, std::string *why)
{
	char const *const wrong = PlainFileHere_WhyNotAName(word);

	if (wrong)
	{
		*why = wrong;
		return false;
	}

	std::error_code walking;
	std::filesystem::directory_iterator here(".", walking);
	std::filesystem::directory_iterator const end;

	for (; !walking && here != end; here.increment(walking))
	{
		std::string const listed = here->path().filename().string();

		if (listed != word)
		{
			continue;
		}

		std::error_code looking;
		bool const isAFile = here->is_regular_file(looking);

		if (isAFile && !looking)
		{
			*name = listed;
			return true;
		}
	}

	*why = "no file of that name is in this folder";
	return false;
}

#endif
