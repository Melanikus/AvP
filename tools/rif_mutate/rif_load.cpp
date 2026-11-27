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
//   1. the Custom maps page's read (custom_maps.cpp): the copy in an avp_rifs\Custom folder, listed (CustomMaps_Find: its name, and whether
//      it's a map for one player), its size and sum (CustomMaps_SizeAndSum), and its picture (CustomMaps_Picture);
//   2. the level itself, by the game's loader: new File_Chunk(its path) (chunk_load.cpp, load_rif), every chunk made by its own class.
//
// USE:
//   rif_load <a folder of copies with rif_mutate_list.txt> <a file for the results>
//     reads every copy the list names, each in a process of its own (so a sanitizer report, which stops a process, belongs to one copy), one at
//     a time, at most 60 seconds each. It writes two files, one line a copy, separated by tabs:
//       <results file>, the VERDICTS Frost's queue reads (#229's runs in the game): the copy's name; accepted, refused, stopped (it crashed, or
//         stopped with no answer) or timeout; the loader's own words for a refusal (or nothing); and the sanitizer's: clean or report;
//       <results file>.full.tsv: the name, the level it was made from, its family, what's changed, the menu's read, the loader's answer and
//         words, and the sanitizer's whole summary line.
//     The last line of the screen says how many of each. Gives back 0 when no copy had a sanitizer report, a crash or ran out of time, else 1.
//   rif_load --one <a copy> <a scratch folder>    (what each of those processes runs)
//   rif_load --control    reads one byte past a block of memory on purpose. Before any copy, the run starts this, and refuses to go on unless the
//                         sanitizer reports it: a run that couldn't see a report would read "no report" for every copy and prove nothing.
//
// BUILD, from the repository's root in a Visual Studio x86 command prompt, the sanitizer's runtime on PATH when it runs
// (its folder: the pinned MSVC's bin\Hostx64\x86):
//   cl /nologo @tools\rif_mutate\rif_load.args /Fe:<a folder>\rif_load.exe /Fo:<a folder>\

#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <windows.h>

#include "chunk.hpp"
#include "mishchnk.hpp"   // File_Chunk, the loader the game reads a level with
#include "custom_maps.h"

// ---- what the game's code asks of the rest of the game, as plain as it can be here (the game's memory code, our_mem.cpp, comes with the
// chunk library, so its AllocMem is the one Huffman's compressor uses)

// What the loader says while it reads a level (its log lines and message boxes): the first is its own words for a refusal
static bool loaderReading = false;
static std::string loaderSaid;

static void LoaderSays(char const *words)
{
	if (loaderReading && loaderSaid.empty() && words)
	{
		loaderSaid = words;
	}
}

void avp_MessageBox(const char *message, int)
{
	printf("message box: %s\n", message);
	LoaderSays(message);
}

void avp_exit(int code)
{
	printf("the game would stop here (avp_exit %d)\n", code);
	exit(3);
}

void LogErrorStringC(const char *words)
{
	LoaderSays(words);
}

void LogString(const std::string &words)
{
	LoaderSays(words.c_str());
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

// ---- one copy, in this process

static int ReadOne(std::string const &copy, std::string const &scratch)
{
	// 1. the menu's read: the copy as the only map in a Custom folder
	if (_chdir(scratch.c_str()) != 0)
	{
		printf("scratch folder %s can't be used\n", scratch.c_str());
		return 2;
	}

	_mkdir("avp_rifs");
	_mkdir("avp_rifs\\Custom");
	size_t const slash = copy.find_last_of("\\/");
	std::string const fileName = slash == std::string::npos ? copy : copy.substr(slash + 1);
	std::string const placed = "avp_rifs\\Custom\\" + fileName;

	if (!CopyFileA(copy.c_str(), placed.c_str(), FALSE))
	{
		printf("the copy can't be put in the Custom folder\n");
		return 2;
	}

	CustomMaps_Find();
	int const listed = CustomMaps_Count();
	std::string menu = listed > 0 ? "listed" : "not listed";

	if (listed > 0)
	{
		unsigned int size = 0;
		unsigned char sum[16];
		menu += CustomMaps_SizeAndSum(0, &size, sum) ? ", size and sum read" : ", no size and sum";
		CustomMaps_Picture(0);
		menu += ", picture asked";
		CustomMaps_ForgetPictures();
	}

	DeleteFileA(placed.c_str());

	// 2. the level, by the game's loader
	loaderReading = true;
	File_Chunk *const level = new File_Chunk(copy.c_str());
	int const code = level->error_code;
	delete level;
	loaderReading = false;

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

	printf("menu: %s\nloader: %s\nloader words: %s\n", menu.c_str(), code == 0 ? "accepted" : "refused", words.c_str());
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

// Runs this program once with these words, what it says and what the sanitizer says going to one file; at most its seconds. Gives back its exit
// code, or 0xFFFFFFFF when it couldn't be started; *ranOut when it was stopped for running out of them.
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

// ---- every copy, each in a process of its own

static std::string ReadText(std::string const &path)
{
	std::ifstream in(path, std::ios::binary);
	std::stringstream s;
	s << in.rdbuf();
	return s.str();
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

	if (argc == 4 && strcmp(argv[1], "--one") == 0)
	{
		return ReadOne(argv[2], argv[3]);
	}

	if (argc == 2 && strcmp(argv[1], "--control") == 0)
	{
		return ReadPastABlock();
	}

	if (argc != 3)
	{
		fprintf(stderr, "usage: rif_load <a folder of copies with rif_mutate_list.txt> <a file for the results>\n");
		return 2;
	}

	std::string const folder = argv[1];
	std::string const list = ReadText(folder + "\\rif_mutate_list.txt");

	if (list.empty())
	{
		fprintf(stderr, "rif_load: no rif_mutate_list.txt in %s\n", folder.c_str());
		return 2;
	}

	char self[MAX_PATH];
	DWORD const selfLength = GetModuleFileNameA(NULL, self, MAX_PATH);

	if (selfLength == 0 || selfLength >= MAX_PATH)
	{
		fprintf(stderr, "rif_load: can't find its own program\n");
		return 2;
	}

	char scratchBase[MAX_PATH];
	DWORD const tempLength = GetTempPathA(MAX_PATH, scratchBase);

	if (tempLength == 0 || tempLength >= MAX_PATH)
	{
		fprintf(stderr, "rif_load: no folder for its scratch\n");
		return 2;
	}

	std::string const scratch = std::string(scratchBase) + "rif_load_" + std::to_string(GetCurrentProcessId());
	std::string const out = scratch + ".out.txt";
	_mkdir(scratch.c_str());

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

	std::string results, verdicts;
	size_t copies = 0, accepted = 0, refused = 0, reported = 0, crashed = 0, timedOut = 0;
	std::istringstream lines(list);
	std::string line;

	while (std::getline(lines, line))
	{
		if (!line.empty() && line.back() == '\r')
		{
			line.pop_back();
		}

		size_t const tab = line.find('\t');

		if (tab == std::string::npos)
		{
			continue;
		}

		std::string const name = line.substr(0, tab);
		std::string const rest = line.substr(tab + 1);   // the level, the family and the change, as the list has them
		std::string const copy = folder + "\\" + name + ".rif";
		copies++;

		// the copy's own process: what it says, and what the sanitizer says, go to one file
		bool ranOut = false;
		DWORD const exitCode = RunSelf(self, "--one \"" + copy + "\" \"" + scratch + "\"", out, 60, &ranOut);

		std::string const text = ReadText(out);
		std::string const menu = LineStarting(text, "menu: ");
		std::string const loader = LineStarting(text, "loader: ");
		std::string const words = LineStarting(text, "loader words: ");
		std::string sanitizer = LineStarting(text, "SUMMARY: AddressSanitizer: ");
		bool const report = text.find("ERROR: AddressSanitizer") != std::string::npos;

		if (report)
		{
			reported++;
			sanitizer = "REPORT: " + (sanitizer.empty() ? std::string("(no summary line)") : sanitizer);

			// the whole report is kept beside the results
			std::ofstream(std::string(argv[2]) + "." + name + ".asan.txt", std::ios::binary) << text;
		}
		else if (ranOut)
		{
			timedOut++;
			sanitizer = "RAN OUT OF TIME (60 s)";
		}
		else if (exitCode != 0 || loader.empty())
		{
			crashed++;
			char code[32];
			snprintf(code, sizeof(code), "0x%08lX", (unsigned long)exitCode);
			sanitizer = std::string("STOPPED, exit ") + code + (loader.empty() ? ", before the loader answered" : "");
			std::ofstream(std::string(argv[2]) + "." + name + ".stopped.txt", std::ios::binary) << text;
		}
		else
		{
			sanitizer = "no report";
			accepted += loader.compare(0, 8, "accepted") == 0 ? 1 : 0;
			refused += loader.compare(0, 7, "refused") == 0 ? 1 : 0;
		}

		results += name + "\t" + rest + "\t" + (menu.empty() ? "-" : menu) + "\t" + (loader.empty() ? "-" : loader) + "\t" + words + "\t" + sanitizer + "\n";

		std::string const verdict = ranOut ? "timeout" : (exitCode != 0 && !report) || loader.empty() ? "stopped" : loader.compare(0, 8, "accepted") == 0 ? "accepted" : "refused";
		verdicts += name + "\t" + verdict + "\t" + words + "\t" + (report ? "report" : "clean") + "\n";
	}

	std::ofstream(argv[2], std::ios::binary) << verdicts;
	std::ofstream(std::string(argv[2]) + ".full.tsv", std::ios::binary) << results;
	DeleteFileA(out.c_str());
	RemoveDirectoryA((scratch + "\\avp_rifs\\Custom").c_str());
	RemoveDirectoryA((scratch + "\\avp_rifs").c_str());
	RemoveDirectoryA(scratch.c_str());

	printf("rif_load: %zu copies: %zu accepted and %zu refused with no report; %zu sanitizer reports, %zu stopped, %zu ran out of time\n", copies,
		accepted, refused, reported, crashed, timedOut);
	return (reported || crashed || timedOut) ? 1 : 0;
}
