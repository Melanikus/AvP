// rif_mutate: makes broken copies of level files, for #229 (rif_mutate.h says how and why). Written 2026-11-27 by Melanikus (Drake) for the
// AvP port.
//
// USE: rif_mutate [<seed number> [<numbers tried in each kind of chunk>]]
//   Breaks every level in the folder "seeds" beside the program (each a file named <level>.rif), and writes, beside the program, for each:
//     runs\<level>\copies\<copy>.rif            every copy, named "<level>-<chunk>-<what>" (rif_mutate.h, NAMES)
//     runs\<level>\copies\rif_mutate_list.txt   one line a copy, separated by tabs: its name, the level, its family (size, drop, double,
//                                               swap, move, number, string or package) and what's changed, in plain words
//   The seed number picks the places the numbers are changed at (1 when not given); 2 numbers are tried in each kind of chunk when that
//   isn't given. Gives back 0 when every copy of every level was written, 1 when one couldn't be, and 2 for a wrong call.
//
// NOTHING IT READS OR WRITES COMES FROM ITS COMMAND LINE: only numbers do. Its folders are found from Windows (the program's own path),
// and the levels' names from the seeds folder, each checked (a plain file name, and a name a custom map may have). So it can't be
// pointed out of its own folder at all: the way the game's tests open the fastfiles they're given (Frost, 2026-11-27).
//
// BUILD, from the repository's root in a Visual Studio x86 command prompt (32-bit, as the game is):
//   cl /nologo @tools\rif_mutate\rif_mutate.args /Fe:<a folder>\rif_mutate.exe /Fo:<a folder>\
// tests/rif_mutate_test.cpp builds the same header in the automatic tests.

#include <direct.h>
#include <errno.h>

#include <algorithm>
#include <string>
#include <vector>

#include <windows.h>

#include "plain_file_name.h"
#include "rif_mutate.h"

// huffman.cpp asks for its compressor's memory with AllocMem, which is the game's own allocator in the game: plain malloc here, given back
// with free (RifMutate_Pack)
extern "C" void *AllocMem(size_t size)
{
	return malloc(size);
}

static bool ReadWholeFile(std::string const &path, std::vector<uint8_t> *out)
{
	out->clear();
	FILE *const file = fopen(path.c_str(), "rb");

	if (!file)
	{
		return false;
	}

	bool good = fseek(file, 0, SEEK_END) == 0;
	long const size = good ? ftell(file) : -1;
	good = good && size >= 0 && (unsigned long)size <= kRifMutateMostFile && fseek(file, 0, SEEK_SET) == 0;

	if (good)
	{
		out->resize((size_t)size);
		good = size == 0 || fread(out->data(), 1, (size_t)size, file) == (size_t)size;
	}

	fclose(file);
	return good;
}

static bool WriteWholeFile(std::string const &path, std::vector<uint8_t> const &bytes)
{
	FILE *const file = fopen(path.c_str(), "wb");

	if (!file)
	{
		return false;
	}

	bool const good = bytes.empty() || fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
	return fclose(file) == 0 && good;
}

// The folder this program is in, from Windows, ending in '\'; empty when Windows won't say
static std::string OwnFolder()
{
	char path[MAX_PATH];
	DWORD const length = GetModuleFileNameA(NULL, path, MAX_PATH);

	if (length == 0 || length >= MAX_PATH)
	{
		return std::string();
	}

	std::string folder(path, length);
	size_t const slash = folder.find_last_of('\\');
	return slash == std::string::npos ? std::string() : folder.substr(0, slash + 1);
}

// The levels in the seeds folder: every <level>.rif whose name is a plain file name and whose level name a custom map may have, sorted
static std::vector<std::string> SeedLevels(std::string const &own)
{
	std::vector<std::string> levels;
	WIN32_FIND_DATAA found;
	HANDLE const h = FindFirstFileA((own + "seeds\\*.rif").c_str(), &found);

	if (h == INVALID_HANDLE_VALUE)
	{
		return levels;
	}

	do
	{
		std::string const file = found.cFileName;

		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || file.size() <= 4 || !PlainFileName_Why(file.c_str()).empty())
		{
			continue;
		}

		std::string const level = file.substr(0, file.size() - 4);

		if (CustomMapName_IsSafe(level.c_str(), level.size() + 1))
		{
			levels.push_back(level);
		}
	} while (FindNextFileA(h, &found));

	FindClose(h);
	std::sort(levels.begin(), levels.end());
	return levels;
}

// A whole number of 0 or more from a word, or -1
static long long WholeNumber(char const *word)
{
	char *end = nullptr;
	errno = 0;
	long long const value = strtoll(word, &end, 10);
	return (end != word && *end == 0 && errno == 0 && value >= 0) ? value : -1;
}

// Breaks one level: false when a copy couldn't be written, or the level can't be read
static bool BreakOne(std::string const &own, std::string const &levelName, uint32_t seed, int numbers)
{
	std::vector<uint8_t> file;

	if (!ReadWholeFile(own + "seeds\\" + levelName + ".rif", &file))
	{
		fprintf(stderr, "rif_mutate: seeds\\%s.rif can't be read, or is bigger than the game takes a level file\n", levelName.c_str());
		return false;
	}

	RifMutateLevel level;
	char const *const why = RifMutate_Open(file, &level);

	if (why)
	{
		fprintf(stderr, "rif_mutate: seeds\\%s.rif isn't a level this can break: %s\n", levelName.c_str(), why);
		return false;
	}

	std::string const run = own + "runs\\" + levelName;
	std::string const copies = run + "\\copies";
	_mkdir((own + "runs").c_str());
	_mkdir(run.c_str());

	if (_mkdir(copies.c_str()) != 0 && errno != EEXIST)
	{
		fprintf(stderr, "rif_mutate: runs\\%s\\copies can't be made\n", levelName.c_str());
		return false;
	}

	std::vector<RifMutateChange> const changes = RifMutate_Changes(level, seed, numbers);
	std::string list;
	size_t written = 0, failed = 0;

	for (RifMutateChange const &change : changes)
	{
		std::string const name = RifMutate_Name(levelName, level, change);
		std::vector<uint8_t> copy;

		if (name.empty())
		{
			// no name fits in 39 letters, or another kind of chunk's name is written the same way (RifMutate_Name): no copy, so none is written over another
			fprintf(stderr, "rif_mutate: no name for the copy, so it isn't made: %s\n", RifMutate_Words(level, change).c_str());
			failed++;
			continue;
		}

		if (!RifMutate_Make(level, change, &copy) || !WriteWholeFile(copies + "\\" + name + ".rif", copy))
		{
			fprintf(stderr, "rif_mutate: couldn't write the copy for: %s\n", RifMutate_Words(level, change).c_str());
			failed++;
			continue;
		}

		list += name + "\t" + levelName + "\t" + RifMutate_Family(change.kind) + "\t" + RifMutate_Words(level, change) + "\n";
		written++;
	}

	std::vector<uint8_t> const listBytes(list.begin(), list.end());

	if (!WriteWholeFile(copies + "\\rif_mutate_list.txt", listBytes))
	{
		fprintf(stderr, "rif_mutate: the list for %s can't be written\n", levelName.c_str());
		return false;
	}

	printf("rif_mutate: %s (%s, %zu chunks): %zu copies written, %zu couldn't be, into runs\\%s\\copies\n", levelName.c_str(), level.packed ? "packed" : "not packed",
		level.chunks.size(), written, failed, levelName.c_str());
	return failed == 0;
}

int main(int argc, char **argv)
{
	if (argc > 3)
	{
		fprintf(stderr, "usage: rif_mutate [<seed number> [<numbers tried in each kind of chunk>]]: it breaks every level in the seeds folder beside it\n");
		return 2;
	}

	long long const seed = argc > 1 ? WholeNumber(argv[1]) : 1;
	long long const numbers = argc > 2 ? WholeNumber(argv[2]) : 2;

	if (seed < 0 || seed > 0xFFFFFFFFLL || numbers < 0 || numbers > 64)
	{
		fprintf(stderr, "rif_mutate: the seed is a whole number up to 4294967295, and the numbers tried 0 to 64\n");
		return 2;
	}

	std::string const own = OwnFolder();
	std::vector<std::string> const levels = own.empty() ? std::vector<std::string>() : SeedLevels(own);

	if (levels.empty())
	{
		fprintf(stderr, "rif_mutate: no level to break: put copies of levels, named <level>.rif, in the seeds folder beside the program\n");
		return 2;
	}

	bool all = true;

	for (std::string const &one : levels)
	{
		all = BreakOne(own, one, (uint32_t)seed, (int)numbers) && all;
	}

	return all ? 0 : 1;
}
