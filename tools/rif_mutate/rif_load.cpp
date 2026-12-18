// rif_load: loads each of rif_mutate's broken levels with the game's own code, built with the address sanitizer, for #229. Written 2026-11-27 by
// Melanikus (Drake) for the AvP port.
//
// WHY. #229's plan loaded every broken copy in the game under the address sanitizer. Since 2026-11-11 no sanitizer build of the game starts on
// the owner's PC (a Windows update; Dietrich's finding), so a game run there is a check that can't run. The owner's answer (2026-11-27):
// "Unit-level sanitizer + plain game". This is the unit-level half: each copy is read by the very code the game reads a custom map with, built
// with the sanitizer, so a read or write past what's there, or of memory already given back, is caught on the spot, however rarely it would
// crash. Frost's Hudson words (custommap=, menuread=all) play each copy in the plain game, for the level's set-up, which needs the whole game.
//
// WHAT IT READS, as the game reads a custom map:
//   1. the level itself, by the game's loader: new File_Chunk(its path) (chunk_load.cpp, load_rif), every chunk made by its own class;
//   2. the Custom maps page's read (custom_maps.cpp): the copy as the only map in an avp_rifs\Custom folder, listed (CustomMaps_Find: its
//      name, and whether it's a map for one player), its size and sum (CustomMaps_SizeAndSum), and its picture (CustomMaps_Picture).
//
// USE:
//   rif_load
//     reads every copy of every run beside it that rif_mutate made (runs\<level>\copies, with its rif_mutate_list.txt), each in a process of
//     its own (so a sanitizer report, which stops a process, belongs to one copy), one at a time, at most 60 seconds each. For each run it
//     writes two files, one line a copy, separated by tabs:
//       runs\<level>\verdicts.tsv, the VERDICTS Frost's queue reads (#229's runs in the game): the copy's name; accepted, refused, stopped (it
//         crashed, stopped with no answer, or the Custom maps page's read couldn't run, so half its check is missing) or timeout; the loader's
//         own words for a refusal (or nothing), and why the page's read didn't run; and the sanitizer's: clean or report;
//       runs\<level>\verdicts.tsv.full.tsv: the name, the level, its family, what's changed, the menu's read, the loader's answer and words,
//         and the sanitizer's whole summary line.
//     A run whose verdicts are newer than its list was read already, and is left as it is. A copy with a report or that stopped has its
//     whole output kept beside them. The last line of the screen says how many of each. Gives
//     back 0 when no copy had a sanitizer report, stopped or ran out of time, else 1.
//   rif_load --one <the run's number> <the copy's number>    (what each of those processes runs: both are places in the lists)
//   rif_load --control    reads one byte past a block of memory on purpose. Before any copy, the run starts this, and refuses to go on unless the
//                         sanitizer reports it: a run that couldn't see a report would read "no report" for every copy and prove nothing.
//
// NOTHING IT READS OR WRITES COMES FROM ITS COMMAND LINE: only numbers do. Its folders are found from Windows (the program's own path), the
// runs from its runs folder and the copies' names from rif_mutate's lists, each checked (a name a custom map may have) before it's used.
// So it can't be pointed out of its folder.
//
// BUILD, from the repository's root in a Visual Studio x86 command prompt, the sanitizer's runtime on PATH when it runs
// (its folder: the pinned MSVC's bin\Hostx64\x86):
//   cl /nologo @tools\rif_mutate\rif_load.args /Fe:<the folder rif_mutate.exe is in>\rif_load.exe /Fo:<a folder>\

#include <direct.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <windows.h>

#include "chunk.hpp"
#include "mishchnk.hpp"   // File_Chunk, the loader the game reads a level with
#include "custom_maps.h"
#include "custom_map_name.h"

// ---- what the game's code asks of the rest of the game, as plain as it can be here (the game's memory code, our_mem.cpp, comes with the
// chunk library, so its AllocMem is the one Huffman's compressor uses)

// What the loader says while it reads a level (its log lines and message boxes): the first is its own words for a refusal
static bool loaderReading = false;
static std::string loaderSaid;

// kept by its length: a std::string knows it, and a C string is read to its zero or to 4096 letters, whichever comes first
static void LoaderSays(char const *words, size_t length)
{
	if (loaderReading && loaderSaid.empty() && words)
	{
		loaderSaid.assign(words, length);
	}
}

void avp_MessageBox(const char *message, int)
{
	size_t const length = message ? strnlen(message, 4096) : 0;

	fputs("message box: ", stdout);
	fwrite(message ? message : "", 1, length, stdout);
	fputs("\n", stdout);
	LoaderSays(message, length);
}

void avp_exit(int code)
{
	printf("the game would stop here (avp_exit %d)\n", code);
	exit(3);
}

void LogErrorStringC(const char *words)
{
	LoaderSays(words, words ? strnlen(words, 4096) : 0);
}

void LogString(const std::string &words)
{
	LoaderSays(words.data(), words.size());
}

void Sound_ForgetAddressesInside(const void *, size_t)
{
}

HANDLE avp_CreateFile(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE templateFile)
{
	return CreateFileA(name, access, share, security, creation, flags, templateFile);
}

DWORD avp_GetFileAttributes(const char *name)
{
	return GetFileAttributesA(name);
}

FILE *avp_fopen(const char *name, const char *mode)
{
	return fopen(name, mode);
}

// The menu's pictures: none are made here (no device), and the page says so as it would without one
texID_t MISSING_TEXTURE = 0;

texID_t Tex_CreateFromRIM(const std::string &, uint32_t)
{
	return MISSING_TEXTURE;
}

void Tex_GetDimensions(texID_t, uint32_t &width, uint32_t &height)
{
	width = height = 0;
}

void Tex_Release(texID_t)
{
}

char LevelName[MAX_PATH] = "";

// ---- the folders, from Windows and from the lists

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

static std::string ReadText(std::string const &path)
{
	std::ifstream in(path, std::ios::binary);
	std::stringstream s;
	s << in.rdbuf();
	return s.str();
}

// The runs rif_mutate made beside this program: each a folder runs\<level> whose name a custom map may have, with a copies\rif_mutate_list.txt
static std::vector<std::string> Runs(std::string const &own)
{
	std::vector<std::string> runs;
	WIN32_FIND_DATAA found;
	HANDLE const h = FindFirstFileA((own + "runs\\*").c_str(), &found);

	if (h == INVALID_HANDLE_VALUE)
	{
		return runs;
	}

	do
	{
		std::string const name = found.cFileName;

		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && CustomMapName_IsSafe(name.c_str(), name.size() + 1) &&
			GetFileAttributesA((own + "runs\\" + name + "\\copies\\rif_mutate_list.txt").c_str()) != INVALID_FILE_ATTRIBUTES)
		{
			runs.push_back(name);
		}
	} while (FindNextFileA(h, &found));

	FindClose(h);
	std::sort(runs.begin(), runs.end());
	return runs;
}

// The longest line of a run's list rif_mutate writes: a name of at most 39, the level's, a family and the change's words
static size_t const kListLineMost = 1024;

// One line of a run's list: the copy's name, and the rest (the level, the family and the change) as the list has them
struct ListLine
{
	std::string name;
	std::string rest;
};

// A run's list, the lines whose copy's name a custom map may have (rif_mutate names every copy so)
static std::vector<ListLine> ListOf(std::string const &own, std::string const &run)
{
	std::vector<ListLine> lines;
	std::istringstream text(ReadText(own + "runs\\" + run + "\\copies\\rif_mutate_list.txt"));
	std::string line;

	while (std::getline(text, line))
	{
		if (!line.empty() && line.back() == '\r')
		{
			line.pop_back();
		}

		// a line longer than any rif_mutate writes, or whose name is longer than a custom map's can be, isn't one of its lines: nothing is
		// worked out from it
		size_t const tab = line.find('\t');

		if (line.size() > kListLineMost || tab == std::string::npos || tab == 0 || tab > kCustomMapNameMost)
		{
			continue;
		}

		// the name, copied into a buffer of a custom map name's own size (the tab is at most kCustomMapNameMost in, so it fits with its end),
		// and checked there: its room is the buffer's, never a number from the file
		char name[kCustomMapNameMost + 1] = {};
		line.copy(name, (std::min)(tab, kCustomMapNameMost));

		if (CustomMapName_IsSafe(name, sizeof(name)))
		{
			ListLine one;
			one.name = name;
			one.rest = line.substr(tab + 1);
			lines.push_back(one);
		}
	}

	return lines;
}

// Whether the run's verdicts were written after its list: it's been read since rif_mutate last wrote it, and a batch reads only what's new
static bool AlreadyRead(std::string const &own, std::string const &run)
{
	WIN32_FILE_ATTRIBUTE_DATA list, verdicts;

	return GetFileAttributesExA((own + "runs\\" + run + "\\copies\\rif_mutate_list.txt").c_str(), GetFileExInfoStandard, &list) &&
		GetFileAttributesExA((own + "runs\\" + run + "\\verdicts.tsv").c_str(), GetFileExInfoStandard, &verdicts) &&
		CompareFileTime(&verdicts.ftLastWriteTime, &list.ftLastWriteTime) > 0;
}

// A place in a list, from a word: a whole number from 0 below `count`, or -1
static long long PlaceFrom(char const *word, size_t count)
{
	char *end = nullptr;
	errno = 0;
	long long const value = strtoll(word, &end, 10);
	return (end != word && *end == 0 && errno == 0 && value >= 0 && (unsigned long long)value < count) ? value : -1;
}

// ---- one copy, in this process

static int ReadOne(std::string const &own, std::string const &run, std::string const &name)
{
	std::string const copy = own + "runs\\" + run + "\\copies\\" + name + ".rif";
	std::string const scratch = own + "scratch_" + std::to_string(GetCurrentProcessId());

	// 1. the level, by the game's loader
	loaderReading = true;
	File_Chunk *const level = new File_Chunk(copy.c_str());
	int const code = level->error_code;
	delete level;
	loaderReading = false;

	// 2. the menu's read: the copy as the only map in the scratch folder's avp_rifs\Custom
	std::string const custom = scratch + "\\avp_rifs\\Custom";
	_mkdir(scratch.c_str());
	_mkdir((scratch + "\\avp_rifs").c_str());
	_mkdir(custom.c_str());
	std::string const placed = custom + "\\" + name + ".rif";
	// "not read: <why>" when the page's read can't run: the run counts that copy as stopped, never as clean (Vasquez, on 92c02b0d)
	std::string menu;

	if (!CopyFileA(copy.c_str(), placed.c_str(), FALSE))
	{
		menu = "not read: the copy couldn't be put in the scratch folder's avp_rifs\\Custom";
	}
	else if (_chdir(scratch.c_str()) != 0)
	{
		menu = "not read: the scratch folder couldn't be gone into";
	}
	else
	{
		CustomMaps_Find();
		int const listed = CustomMaps_Count();
		menu = listed > 0 ? "listed" : "not listed";

		if (listed > 0)
		{
			unsigned int size = 0;
			unsigned char sum[16];
			menu += CustomMaps_SizeAndSum(0, &size, sum) ? ", size and sum read" : ", no size and sum";
			CustomMaps_Picture(0);
			menu += ", picture asked";
			CustomMaps_ForgetPictures();
		}

		_chdir(own.c_str());
	}

	DeleteFileA(placed.c_str());
	RemoveDirectoryA(custom.c_str());
	RemoveDirectoryA((scratch + "\\avp_rifs").c_str());
	RemoveDirectoryA(scratch.c_str());

	// its words: the code's name (chunk.hpp), and the first thing it said, on one line
	std::string words = code == 0 ? "" : code == CHUNK_FAILED_ON_LOAD ? "CHUNK_FAILED_ON_LOAD" : code == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED ?
		"CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED" : "error_code " + std::to_string(code);

	if (!loaderSaid.empty())
	{
		words += (words.empty() ? "" : ": ") + loaderSaid;
	}

	for (char &c : words)
	{
		c = (c == '\t' || c == '\r' || c == '\n' || (unsigned char)c < 32) ? ' ' : c;
	}

	// the two texts are written by their length, the fixed words as they are
	fputs("menu: ", stdout);
	fwrite(menu.data(), 1, menu.size(), stdout);
	printf("\nloader: %s\nloader words: ", code == 0 ? "accepted" : "refused");
	fwrite(words.data(), 1, words.size(), stdout);
	fputs("\n", stdout);
	return 0;
}

// The positive control: one byte past a block of memory, which the sanitizer must report (volatile, so the compiler keeps the read)
static int ReadPastABlock()
{
	char *const block = (char *)malloc(16);
	volatile char const past = block[16];
	free(block);
	printf("control: the read past the block wasn't stopped (%d)\n", (int)past);
	return 0;
}

// ---- every copy, each in a process of its own

// Runs this program once with these words, what it says and what the sanitizer says going to one file, for at most its seconds. Gives back
// its exit code, or 0xFFFFFFFF when it couldn't be started; *ranOut when it was stopped for running out of them.
static DWORD RunSelf(std::string const &self, std::string const &words, std::string const &out, DWORD seconds, bool *ranOut)
{
	*ranOut = false;
	SECURITY_ATTRIBUTES inherit = { sizeof(inherit), NULL, TRUE };
	HANDLE const said = CreateFileA(out.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	if (said == INVALID_HANDLE_VALUE)
	{
		return 0xFFFFFFFF;
	}

	STARTUPINFOA start = {};
	start.cb = sizeof(start);
	start.dwFlags = STARTF_USESTDHANDLES;
	start.hStdOutput = said;
	start.hStdError = said;
	start.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
	PROCESS_INFORMATION process = {};
	std::string const command = "\"" + self + "\" " + words;
	std::vector<char> commandLine(command.begin(), command.end());
	commandLine.push_back(0);
	DWORD exitCode = 0xFFFFFFFF;

	if (CreateProcessA(NULL, commandLine.data(), NULL, NULL, TRUE, 0, NULL, NULL, &start, &process))
	{
		if (WaitForSingleObject(process.hProcess, seconds * 1000) == WAIT_TIMEOUT)
		{
			TerminateProcess(process.hProcess, 124);
			WaitForSingleObject(process.hProcess, 5000);
			*ranOut = true;
		}

		GetExitCodeProcess(process.hProcess, &exitCode);
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
	}

	CloseHandle(said);
	return exitCode;
}

static std::string LineStarting(std::string const &text, char const *start)
{
	size_t const at = text.find(start);

	if (at == std::string::npos)
	{
		return std::string();
	}

	size_t const end = text.find_first_of("\r\n", at);
	return text.substr(at + strlen(start), end == std::string::npos ? std::string::npos : end - at - strlen(start));
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	std::string const own = OwnFolder();

	if (own.empty())
	{
		fprintf(stderr, "rif_load: Windows won't say where it is\n");
		return 2;
	}

	std::vector<std::string> const runs = Runs(own);

	if (argc == 4 && strcmp(argv[1], "--one") == 0)
	{
		long long const r = PlaceFrom(argv[2], runs.size());
		std::vector<ListLine> const list = r < 0 ? std::vector<ListLine>() : ListOf(own, runs[(size_t)r]);
		long long const c = PlaceFrom(argv[3], list.size());

		if (r < 0 || c < 0)
		{
			printf("no such run or copy\n");
			return 2;
		}

		return ReadOne(own, runs[(size_t)r], list[(size_t)c].name);
	}

	if (argc == 2 && strcmp(argv[1], "--control") == 0)
	{
		return ReadPastABlock();
	}

	if (argc != 1)
	{
		fprintf(stderr, "usage: rif_load: it reads every run rif_mutate made in the runs folder beside it\n");
		return 2;
	}

	if (runs.empty())
	{
		fprintf(stderr, "rif_load: no run to read: rif_mutate writes them, as runs\\<level>\\copies, in the folder beside both programs\n");
		return 2;
	}

	char selfPath[MAX_PATH];
	DWORD const selfLength = GetModuleFileNameA(NULL, selfPath, MAX_PATH);

	if (selfLength == 0 || selfLength >= MAX_PATH)
	{
		fprintf(stderr, "rif_load: can't find its own program\n");
		return 2;
	}

	std::string const self(selfPath, selfLength);
	std::string const out = own + "rif_load_" + std::to_string(GetCurrentProcessId()) + ".out.txt";

	// the positive control first: the sanitizer has to report the read past a block, or nothing below means anything
	{
		bool ranOut = false;
		RunSelf(self, "--control", out, 60, &ranOut);

		if (ReadText(out).find("ERROR: AddressSanitizer") == std::string::npos)
		{
			fprintf(stderr, "rif_load: the positive control got no sanitizer report: is this a sanitizer build, with its runtime on PATH? Nothing was read\n");
			DeleteFileA(out.c_str());
			return 2;
		}

		printf("rif_load: the positive control was reported, as it must be\n");
	}

	bool anyBad = false;

	for (size_t r = 0; r < runs.size(); r++)
	{
		if (AlreadyRead(own, runs[r]))
		{
			printf("rif_load: %s: read already (its verdicts are newer than its list)\n", runs[r].c_str());
			continue;
		}

		std::vector<ListLine> const list = ListOf(own, runs[r]);
		std::string const verdictFile = own + "runs\\" + runs[r] + "\\verdicts.tsv";
		std::string results, verdicts;
		size_t accepted = 0, refused = 0, reported = 0, crashed = 0, timedOut = 0;

		for (size_t c = 0; c < list.size(); c++)
		{
			std::string const &name = list[c].name;

			// the copy's own process: what it says, and what the sanitizer says, go to one file
			bool ranOut = false;
			DWORD const exitCode = RunSelf(self, "--one " + std::to_string(r) + " " + std::to_string(c), out, 60, &ranOut);

			std::string const text = ReadText(out);
			std::string const menu = LineStarting(text, "menu: ");
			std::string const loader = LineStarting(text, "loader: ");
			std::string const words = LineStarting(text, "loader words: ");
			std::string sanitizer = LineStarting(text, "SUMMARY: AddressSanitizer: ");
			bool const report = text.find("ERROR: AddressSanitizer") != std::string::npos;

			// the Custom maps page's read ran only when its line says "listed" or "not listed". "not read: <why>", or no line at all, is a check
			// that didn't run: the copy is stopped, never clean (Vasquez's MUST on 92c02b0d, Tao 1)
			bool const menuRan = menu.compare(0, 6, "listed") == 0 || menu.compare(0, 10, "not listed") == 0;
			std::string const menuWords = menuRan ? std::string() : "the Custom maps page's read didn't run (" + (menu.empty() ? std::string("no line from it") : menu) + ")";

			if (report)
			{
				reported++;
				sanitizer = "REPORT: " + (sanitizer.empty() ? std::string("(no summary line)") : sanitizer);
				std::ofstream(verdictFile + "." + name + ".asan.txt", std::ios::binary) << text;
			}
			else if (ranOut)
			{
				timedOut++;
				sanitizer = "RAN OUT OF TIME (60 s)";
			}
			else if (exitCode != 0 || loader.empty() || !menuRan)
			{
				crashed++;
				char code[32];
				snprintf(code, sizeof(code), "0x%08lX", (unsigned long)exitCode);
				sanitizer = std::string("STOPPED, exit ") + code + (loader.empty() ? ", before the loader answered" : "") + (menuRan ? "" : ", " + menuWords);
				std::ofstream(verdictFile + "." + name + ".stopped.txt", std::ios::binary) << text;
			}
			else
			{
				sanitizer = "no report";
				accepted += loader.compare(0, 8, "accepted") == 0 ? 1 : 0;
				refused += loader.compare(0, 7, "refused") == 0 ? 1 : 0;
			}

			results += name + "\t" + list[c].rest + "\t" + (menu.empty() ? "-" : menu) + "\t" + (loader.empty() ? "-" : loader) + "\t" + words + "\t" + sanitizer + "\n";

			std::string const verdict = ranOut ? "timeout" : (exitCode != 0 && !report) || loader.empty() || !menuRan ? "stopped" :
				loader.compare(0, 8, "accepted") == 0 ? "accepted" : "refused";
			std::string const verdictWords = menuRan ? words : words + (words.empty() ? "" : "; ") + menuWords;
			verdicts += name + "\t" + verdict + "\t" + verdictWords + "\t" + (report ? "report" : "clean") + "\n";
		}

		std::ofstream(verdictFile, std::ios::binary) << verdicts;
		std::ofstream(verdictFile + ".full.tsv", std::ios::binary) << results;
		anyBad = anyBad || reported || crashed || timedOut;

		printf("rif_load: %s: %zu copies: %zu accepted and %zu refused with no report; %zu sanitizer reports, %zu stopped, %zu ran out of time\n",
			runs[r].c_str(), list.size(), accepted, refused, reported, crashed, timedOut);
	}

	DeleteFileA(out.c_str());
	return anyBad ? 1 : 0;
}
