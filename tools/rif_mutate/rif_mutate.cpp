// rif_mutate: makes broken copies of a level file, for #229 (rif_mutate.h says how and why). Written 2026-11-27 by Melanikus (Drake) for the
// AvP port.
//
// USE: rif_mutate <a level .rif> <a folder for the copies> [<seed number> [<numbers tried in each kind of chunk>]]
//   Writes <folder>\<name>.rif for every change, and <folder>\rif_mutate_list.txt with one line a copy: its name, the level it was made
//   from, its family (size, drop, double, swap, move, number, string or package: RifMutate_Family), and what's changed, in plain words,
//   separated by tabs. Each copy's name starts with the level's own (its file's name without
//   ".rif"). The seed number picks the places the numbers are changed at (1 when not given); 2 numbers are tried in each kind of chunk
//   when that isn't given. Gives back 0 when every copy was written, 1 when one couldn't be, and 2 for a wrong call or a level it can't read.
//
// BUILD, from the repository's root in a Visual Studio x86 command prompt (32-bit, as the game is):
//   cl /nologo @tools\rif_mutate\rif_mutate.args /Fe:<a folder>\rif_mutate.exe /Fo:<a folder>\
// tests/rif_mutate_test.cpp builds the same header in the automatic tests.

#include <direct.h>
#include <errno.h>

#include <string>
#include <vector>

#include "rif_mutate.h"

// huffman.cpp asks for its compressor's memory with AllocMem, which is the game's own allocator in the game: plain malloc here, given back
// with free (RifMutate_Pack)
extern "C" void *AllocMem(size_t size)
{
	return malloc(size);
}

static bool ReadWholeFile(char const *path, std::vector<uint8_t> *out)
{
	out->clear();
	FILE *const file = fopen(path, "rb");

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

// The level's own name: its file's name, without the folder and the ".rif"
static std::string SeedName(std::string const &path)
{
	size_t const slash = path.find_last_of("\\/");
	std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
	size_t const dot = name.find_last_of('.');

	if (dot != std::string::npos)
	{
		name = name.substr(0, dot);
	}

	return name;
}

// A whole number of 0 or more from a word, or -1
static long long WholeNumber(char const *word)
{
	char *end = nullptr;
	errno = 0;
	long long const value = strtoll(word, &end, 10);
	return (end != word && *end == 0 && errno == 0 && value >= 0) ? value : -1;
}

int main(int argc, char **argv)
{
	if (argc < 3 || argc > 5)
	{
		fprintf(stderr, "usage: rif_mutate <a level .rif> <a folder for the copies> [<seed number> [<numbers tried in each kind of chunk>]]\n");
		return 2;
	}

	long long const seed = argc > 3 ? WholeNumber(argv[3]) : 1;
	long long const numbers = argc > 4 ? WholeNumber(argv[4]) : 2;

	if (seed < 0 || seed > 0xFFFFFFFFLL || numbers < 0 || numbers > 64)
	{
		fprintf(stderr, "rif_mutate: the seed is a whole number up to 4294967295, and the numbers tried 0 to 64\n");
		return 2;
	}

	std::vector<uint8_t> file;

	if (!ReadWholeFile(argv[1], &file))
	{
		fprintf(stderr, "rif_mutate: %s can't be read, or is bigger than the game takes a level file\n", argv[1]);
		return 2;
	}

	RifMutateLevel level;
	char const *const why = RifMutate_Open(file, &level);

	if (why)
	{
		fprintf(stderr, "rif_mutate: %s isn't a level this can break: %s\n", argv[1], why);
		return 2;
	}

	std::string const folder = argv[2];

	if (_mkdir(folder.c_str()) != 0 && errno != EEXIST)
	{
		fprintf(stderr, "rif_mutate: the folder %s can't be made\n", folder.c_str());
		return 2;
	}

	std::string const seedName = SeedName(argv[1]);
	std::vector<RifMutateChange> const changes = RifMutate_Changes(level, (uint32_t)seed, (int)numbers);
	std::string list;
	size_t written = 0, failed = 0;

	for (RifMutateChange const &change : changes)
	{
		std::string const name = RifMutate_Name(seedName, level, change);
		std::vector<uint8_t> copy;

		if (name.empty() || !RifMutate_Make(level, change, &copy) || !WriteWholeFile(folder + "\\" + name + ".rif", copy))
		{
			fprintf(stderr, "rif_mutate: couldn't write the copy for: %s\n", RifMutate_Words(level, change).c_str());
			failed++;
			continue;
		}

		list += name + "\t" + seedName + "\t" + RifMutate_Family(change.kind) + "\t" + RifMutate_Words(level, change) + "\n";
		written++;
	}

	std::vector<uint8_t> const listBytes(list.begin(), list.end());

	if (!WriteWholeFile(folder + "\\rif_mutate_list.txt", listBytes))
	{
		fprintf(stderr, "rif_mutate: the list can't be written\n");
		return 1;
	}

	printf("rif_mutate: %s (%s, %zu chunks): %zu copies written, %zu couldn't be, into %s\n", seedName.c_str(), level.packed ? "packed" : "not packed",
		level.chunks.size(), written, failed, folder.c_str());
	return failed ? 1 : 0;
}
