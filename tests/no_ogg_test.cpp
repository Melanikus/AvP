// The test that the game has no Ogg, Vorbis or Theora in it. Written 2026-12-01 by Melanikus (Dietrich) for the AvP port.
//
// WHY
//
// The owner, 2026-12-01: Ogg, Vorbis and Theora leave AvPx, with their three DLLs. One of VirusTotal's engines flags bin/ogg.dll (stock libogg 1.3.6, 1 of
// 69, two different builds), and AvPx never played anything with them: its level music was read from Music/ogg_tracks.txt, which Steam's game doesn't
// have ("Error: no music tracklist found - not using ogg vorbis music" in the owner's log), and nothing played a Theora film. Steam's level music is
// FMVs\01 Marine Music 1.bik ... 15 Earthbound.bik, which a later change plays through the game's own Bink decoder.
//
// WHAT IT TESTS
//
// It reads the game's own source, every .cpp, .c, .h, .hpp and .inl under 3dc and win32, and the source files the game's project compiles
// (projects/windows/AvP.vcxproj's and .filters' ClCompile and ClInclude lines). None may say "vorbis" or "theora" in any capitals, or "ogg" as a word of
// its own (so "toggle" and "logged" are fine): no include, no call, no file, not even a comment, so nothing is left that would bring them back. Each
// one it finds is named with its file and line. The libraries the project links (its AdditionalDependencies) are the build's side, in another change.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this on its own. The program gives back a non-zero result if anything failed.

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdio.h>
#include <string>
#include <system_error>
#include <vector>

static int checks = 0;
static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// The repository's top: /FC in this test's settings makes __FILE__ the whole path of this file, which is in tests
static std::string Top()
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	return tests == std::string::npos ? std::string() : path.substr(0, tests);
}

static std::string NoOggFileText(std::string const &path)
{
	std::ifstream file(path.c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// A letter as a small one: only A to Z change, by setting the bit that makes an ASCII letter small (no sum, so nothing read from a file is counted with)
static char SmallLetter(char c)
{
	return (c >= 'A' && c <= 'Z') ? static_cast<char>(c | 0x20) : c;
}

static bool IsLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// Whether a line says one of the three: "vorbis" or "theora" anywhere, in any capitals, or "ogg" with no letter just before or after it
static bool SaysOne(std::string const &line)
{
	std::string small;

	for (char const c : line)
	{
		small += SmallLetter(c);
	}

	if (small.find("vorbis") != std::string::npos || small.find("theora") != std::string::npos)
	{
		return true;
	}

	for (std::string::size_type at = small.find("ogg"); at != std::string::npos; at = small.find("ogg", at + 1))
	{
		bool const before = at > 0 && IsLetter(small[at - 1]);
		bool const after = at + 3 < small.size() && IsLetter(small[at + 3]);

		if (!before && !after)
		{
			return true;
		}
	}

	return false;
}

// Each line of text that says one, as "<name>:<line number>: <the line>"; only the lines that hold one of the words in `only` when it isn't empty
static void LinesSaying(std::string const &text, std::string const &name, char const *only, std::vector<std::string> *found)
{
	std::istringstream lines(text);
	std::string line;
	int number = 0;

	while (std::getline(lines, line))
	{
		number++;

		if ((!only || line.find(only) != std::string::npos) && SaysOne(line))
		{
			found->push_back(name + ":" + std::to_string(number) + ": " + line.substr(0, 160));
		}
	}
}

static bool IsSource(std::filesystem::path const &path)
{
	std::string extension = path.extension().string();

	for (char &c : extension)
	{
		c = SmallLetter(c);
	}

	return extension == ".cpp" || extension == ".c" || extension == ".h" || extension == ".hpp" || extension == ".inl";
}

int main()
{
	std::string const top = Top();
	std::vector<std::string> found;
	size_t sourceFiles = 0;

	printf("The words the test looks for (so it can't pass by finding nothing):\n");
	Check(SaysOne("#include \"VorbisPlayer.h\"") && SaysOne("// a THEORA film") && SaysOne("FMVs/IntroSound.ogg") && SaysOne("#include <ogg/ogg.h>") &&
		SaysOne("ogg_sync_init"), "it finds vorbis and theora in any capitals, and ogg as a word, a file's ending and a name's start");
	Check(!SaysOne("toggle the logged flag") && !SaysOne("bogging down"), "and not ogg inside another word");

	printf("The game's source (3dc and win32):\n");

	for (char const *folder : { "avpx", "projects" })
	{
		std::error_code error;
		std::filesystem::recursive_directory_iterator walk(std::filesystem::path(top + folder), error);

		for (; !error && walk != std::filesystem::recursive_directory_iterator(); walk.increment(error))
		{
			std::error_code asked;

			if (!walk->is_regular_file(asked) || asked || !IsSource(walk->path()))
			{
				continue;
			}

			sourceFiles++;
			std::string const name = walk->path().lexically_relative(std::filesystem::path(top)).generic_string();
			LinesSaying(NoOggFileText(walk->path().string()), name, nullptr, &found);
		}

		Check(!error, std::string("the walk of ") + folder + " went through to its end");
	}

	Check(sourceFiles > 500, "it read the game's source files, " + std::to_string(sourceFiles) + " of them (more than 500, so it read the real tree)");

	printf("The files the game's project builds (projects/windows/AvP.vcxproj and its .filters):\n");

	for (char const *project : { "projects/windows/AvP.vcxproj", "projects/windows/AvP.vcxproj.filters" })
	{
		std::string const text = NoOggFileText(top + project);

		Check(text.find("<ClCompile Include=") != std::string::npos, std::string(project) + " was read, and it names files to compile");
		LinesSaying(text, project, "<ClCompile Include=", &found);
		LinesSaying(text, project, "<ClInclude Include=", &found);
	}

	for (std::string const &one : found)
	{
		printf("    says it: %s\n", one.c_str());
	}

	Check(found.empty(), "nothing in the game says vorbis, theora or ogg: " + std::to_string(found.size()) + " lines do (each named above)");

	// The level's list of music tracks went with Vorbis for alpha.0 (Bishop's order, 2026-12-01, on Frost's finding: it read CD Tracks.txt into a
	// buffer of the file's own size with no limit and no check of the read, and a long number overflowed sscanf). The Bink level music (alpha.1)
	// reads it again, only through music_tracks.h's rules, which tests/music_tracks_test holds to their limits.
	printf("The level's music list, read only by its rules:\n");
	std::string const music = NoOggFileText(top + "avpx/engine/sound/MusicPlayer.cpp");

	Check(music.find("Music_Init") != std::string::npos, "avpx/engine/sound/MusicPlayer.cpp was read");
	Check(music.find("MusicTracks_ReadList(") != std::string::npos && music.find("kMusicTracksMostListBytes") != std::string::npos &&
		music.find("sscanf") == std::string::npos, "it reads CD Tracks.txt through MusicTracks_ReadList, no bigger than its limit, and never with sscanf");

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
