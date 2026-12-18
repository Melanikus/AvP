// The test of the level music's three rules, avpx/engine/sound/music_tracks.h. Written 2026-12-01 by Melanikus (Dietrich) for the AvP port.
//
// WHAT IT TESTS
//
// 1. Reading CD Tracks.txt: Steam's own lines read as the game always read them, a ; ending a line, only a line starting with # counting, and the
//    limits that keep a player's file from doing harm: a number of any length, one above 99, too many on a line, too many lines.
// 2. Which file is a track: exactly one "NN <name>.bik" in the folder's listing, in any capitals; none, two, a name that isn't two digits and a
//    space, a name with a folder's mark or a control letter in it, and a track with no two-digit number.
// 3. The next track: round the level's list, and nothing from an empty one.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this on its own. The program gives back a non-zero result if anything failed.

#include <stdio.h>

#include <string>
#include <vector>

#include "music_tracks.h"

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

static std::vector<std::vector<int> > Read(std::string const &text, size_t *leftOut = nullptr)
{
	return MusicTracks_ReadList(text.data(), text.size(), leftOut);
}

static bool Is(std::vector<int> const &got, std::vector<int> const &want)
{
	return got == want;
}

static void TestReadList()
{
	printf("1. Reading CD Tracks.txt:\n");

	// Steam's own file's way of writing it (its first lines, the three species, and three levels), with its CRLF line ends
	std::string const steam =
		";CD track list\r\n;Only lines starting with a # are looked at.\r\n\r\n"
		";Default tracks for each character.\r\n# 1,2,3,4,5 ;Marine\r\n# 6,7,8,9,10 ;Predator \r\n# 11,12,13,14,15 ;Alien\r\n\r\n"
		";Marine\r\n#1,2,3,4,5\t;\tAVP_ENVIRONMENT_DERELICT,\r\n#2,3,4,5,1\t;\tAVP_ENVIRONMENT_COLONY,\r\n#\t;\tAVP_ENVIRONMENT_TYRARGOHANGAR,\r\n";
	size_t leftOut = 99;
	std::vector<std::vector<int> > const lines = Read(steam, &leftOut);

	Check(lines.size() == 6, "Steam's lines: six # lines, the comments and blank lines not (" + std::to_string(lines.size()) + ")");
	Check(lines.size() == 6 && Is(lines[0], { 1, 2, 3, 4, 5 }) && Is(lines[1], { 6, 7, 8, 9, 10 }) && Is(lines[2], { 11, 12, 13, 14, 15 }),
		"the three species' tracks, each line its own, the words after ; not read");
	Check(lines.size() == 6 && Is(lines[3], { 1, 2, 3, 4, 5 }) && Is(lines[4], { 2, 3, 4, 5, 1 }) && lines[5].empty(),
		"the levels' in their order, and a level with none (TyrargoHangar's #) an empty list");
	Check(leftOut == 0, "nothing left out of Steam's file");

	Check(Read("#1,2;3,4\n").size() == 1 && Is(Read("#1,2;3,4\n")[0], { 1, 2 }), "a ; ends the line: 1 and 2, not 3 and 4");
	Check(Read(" #1,2\nx#3\n;#4\n").empty(), "a line counts only when its first letter is #: not after a space, a letter or a ;");
	Check(Read("#7 8-9|10\n").size() == 1 && Is(Read("#7 8-9|10\n")[0], { 7, 8, 9, 10 }), "anything but a digit or ; is between two numbers");
	Check(Read("#0,05,99\n").size() == 1 && Is(Read("#0,05,99\n")[0], { 0, 5, 99 }), "0 to 99, a nought before a digit read as a nought");
	Check(Read("#3").size() == 1 && Is(Read("#3")[0], { 3 }), "a last line with no line end is read");
	Check(Read(std::string("#1\0" "2\n", 5)).size() == 1 && Is(Read(std::string("#1\0" "2\n", 5))[0], { 1, 2 }),
		"a zero byte is just another letter between numbers: the list's size says where it ends");
	Check(Read("").empty() && MusicTracks_ReadList(nullptr, 0, nullptr).empty() && MusicTracks_ReadList(nullptr, 10, nullptr).empty(),
		"nothing, or no text at all, gives no lines");

	printf("   its limits:\n");
	leftOut = 0;
	std::vector<std::vector<int> > const big = Read("#99999999999999999999999999999999,7,100,4294967297\n", &leftOut);
	Check(big.size() == 1 && Is(big[0], { 7 }) && leftOut == 3,
		"a number with 32 digits, 100 and 2^32 + 1 are left out (no file's name has them), 7 kept: " + std::to_string(leftOut) + " left out");

	std::string many = "#";
	for (int k = 0; k < 40; k++)
	{
		many += std::to_string(k % 10 + 1) + ",";
	}
	leftOut = 0;
	std::vector<std::vector<int> > const full = Read(many + "\n", &leftOut);
	Check(full.size() == 1 && full[0].size() == kMusicTracksMostPerLine && leftOut == 40 - kMusicTracksMostPerLine,
		"a line holds 32 tracks: the 8 past them are left out");

	std::string lots;
	for (int k = 0; k < 100; k++)
	{
		lots += "#" + std::to_string(k % 99 + 1) + "\n";
	}
	std::vector<std::vector<int> > const capped = Read(lots);
	Check(capped.size() == kMusicTracksMostLines && capped.back().size() == 1 && capped.back()[0] == 64, "64 lines are read, not the 100 there");
}

static void TestFileFor()
{
	printf("2. Which file is a track:\n");

	// Steam's FMVs, in part: the 15 tracks are named so, beside its films
	std::vector<std::string> const steam = { "01 Marine Music 1.bik", "02 Colony.bik", "03 Invasion.bik", "AlienIntro.bik", "IntroSound.smk", "Menubackground.bik",
		"message2.smk", "15 Earthbound.bik", "logos.bik" };
	std::string file, why;

	Check(MusicTracks_FileFor(1, steam, &file, &why) && file == "01 Marine Music 1.bik", "track 1 is 01 Marine Music 1.bik (" + file + ")");
	Check(MusicTracks_FileFor(15, steam, &file, &why) && file == "15 Earthbound.bik", "track 15 is 15 Earthbound.bik");
	Check(MusicTracks_FileFor(3, steam, &file, &why) && file == "03 Invasion.bik", "track 3 is 03 Invasion.bik");

	why.clear();
	Check(!MusicTracks_FileFor(4, steam, &file, &why) && why.find("04") != std::string::npos, "track 4 has no file: none plays, and the reason names 04: " + why);

	std::vector<std::string> twice = steam;
	twice.push_back("02 Colony again.BIK");
	why.clear();
	Check(!MusicTracks_FileFor(2, twice, &file, &why) && why.find("02 Colony.bik") != std::string::npos && why.find("02 Colony again.BIK") != std::string::npos,
		"two files for track 2: none plays (never a guess), and the reason names both: " + why);

	Check(MusicTracks_FileFor(4, { "04 ORBITAL.BIK" }, &file, &why) && file == "04 ORBITAL.BIK", "its ending in any capitals, as Windows has names");

	std::vector<std::string> const notOne = { "1 Marine.bik", "01Marine.bik", "001 Marine.bik", "01 Marine.smk", "01 Marine.bik.txt", "01 Marine.bi", "01_Marine.bik",
		" 01 Marine.bik", "0A Marine.bik", "10 Marine.bik" };
	Check(!MusicTracks_FileFor(1, notOne, &file, &why), "for track 1, none of: one digit, no space, three digits, .smk, .bik.txt, .bi, an underscore, a "
		"space first, a letter for a digit, or track 10's");

	std::vector<std::string> const marks = { "06 a/b.bik", "06 a\\b.bik", "06 a:b.bik", "06 a?b.bik", "06 a*b.bik", std::string("06 a\tb.bik"),
		std::string("06 a\nb.bik"), std::string("06 a\x7f" "b.bik") };
	Check(!MusicTracks_FileFor(6, marks, &file, &why), "nor a name with / \\ : ? * a tab, a line end or DEL in it, which no plain name in a folder has");

	std::string const longName = "07 " + std::string(kMusicTracksMostNameLength, 'x') + ".bik";
	Check(!MusicTracks_FileFor(7, { longName }, &file, &why), "nor one longer than 255 letters");

	why.clear();
	Check(!MusicTracks_FileFor(-1, steam, &file, &why) && !why.empty() && !MusicTracks_FileFor(100, steam, &file, &why),
		"a track below 0 or above 99 has no file: no two digits are it");
	Check(!MusicTracks_FileFor(1, {}, &file, &why), "an empty folder has no track");
}

static void TestNext()
{
	printf("3. The next track:\n");

	std::vector<int> const level = { 3, 4, 5 };
	uint32_t counter = 0;
	int const a = MusicTracks_Next(level, &counter), b = MusicTracks_Next(level, &counter), c = MusicTracks_Next(level, &counter), d = MusicTracks_Next(level, &counter);

	Check(a == 3 && b == 4 && c == 5, "the level's tracks in its list's order: 3, 4, 5");
	Check(d == 3 && counter == 4, "then the first again, the counter moved on each time");

	counter = 7;
	Check(MusicTracks_Next({}, &counter) == -1 && counter == 7, "a list with none: -1, and the counter as it was");

	counter = 0xFFFFFFFFu;
	int const e = MusicTracks_Next({ 1, 2 }, &counter), f = MusicTracks_Next({ 1, 2 }, &counter);
	Check(e == 2 && f == 1 && counter == 1, "the counter going round its top keeps to the list");
}

int main()
{
	TestReadList();
	TestFileFor();
	TestNext();

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
