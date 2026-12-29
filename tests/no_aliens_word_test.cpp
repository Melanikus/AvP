// The test for avpx/game/level-objects/no_aliens_word.h: the developer's word -dev -noaliens, the level's generators make no alien. Written 2026-12-28 for the AvP port. Pure: no renderer, no game state.

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

#include "no_aliens_word.h"

static int checks = 0;
static int failed = 0;

static void Check(bool good, char const *what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what);
	checks++;
	failed += good ? 0 : 1;
}

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	std::string text = all.str();

	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

// How many times a text holds a piece of text
static int Count(std::string const &text, char const *piece)
{
	int count = 0;

	for (std::string::size_type at = text.find(piece); at != std::string::npos; at = text.find(piece, at + 1))
	{
		count++;
	}

	return count;
}

int main()
{
	puts("the word: off until it is asked");
	{
		Check(!NoAliens::Asked(), "nothing is asked at the start");
		Check(!NoAliens::GeneratorsMakeNone(true) && !NoAliens::GeneratorsMakeNone(false), "so a generator makes its aliens, alone or not");
	}

	puts("the word asked: let go in a game anyone else can be in");
	{
		NoAliens::Ask(true);
		Check(NoAliens::Asked(), "asked");
		Check(NoAliens::GeneratorsMakeNone(true), "with nobody else able to be in the game, a generator makes no alien");
		Check(!NoAliens::GeneratorsMakeNone(false), "with anyone else able to be in it, the generators make their aliens as always");
		NoAliens::Ask(false);
		Check(!NoAliens::GeneratorsMakeNone(true), "and the word taken back, they make them again");
	}

	puts("the log's lines");
	{
		NoAliens::Placed const placed = {7, 3, 1, 4, 2};
		std::string const alone = NoAliens::LevelLine(placed, true);
		std::string const shared = NoAliens::LevelLine(placed, false);

		Check(alone.find("the 7 generators make no alien (standard, predalien, praetorian)") != std::string::npos, "alone: the line says how many generators and which aliens they no longer make");
		Check(alone.find("the 10 the level places stay (3 aliens, 1 queens, 4 facehuggers, 2 xenoborgs)") != std::string::npos, "alone: the line counts what the level places and says it stays, each kind by itself");
		Check(shared.find("let go in a game anyone else can be in") != std::string::npos && shared.find("make aliens as always") != std::string::npos, "shared: the line says the word is let go");
		Check(shared.find("stay") == std::string::npos, "shared: the line says nothing of a count that stays");
		NoAliens::Placed const none = {0, 0, 0, 0, 0};
		Check(NoAliens::LevelLine(none, true).find("the 0 the level places stay (0 aliens, 0 queens, 0 facehuggers, 0 xenoborgs)") != std::string::npos, "a level that places none says 0, not nothing");
		Check(std::string(NoAliens::WordLine()).find("-noaliens") != std::string::npos, "the word's own line names the word");
	}

	puts("the count of draws that made none, and when the log says it");
	{
		NoAliens::StartLevel();
		Check(NoAliens::NoteSkipped() == 1, "the first draw that made none is said, with its count 1");
		bool quiet = true;
		for (int i = 2; i <= 9; i++)
		{
			quiet = quiet && NoAliens::NoteSkipped() == 0;
		}
		Check(quiet, "the 2nd to the 9th are not said");
		Check(NoAliens::NoteSkipped() == 10, "the 10th is said");
		bool quiet2 = true;
		for (int i = 11; i <= 99; i++)
		{
			quiet2 = quiet2 && NoAliens::NoteSkipped() == 0;
		}
		Check(quiet2 && NoAliens::NoteSkipped() == 100, "the 11th to the 99th are not said, the 100th is");
		NoAliens::StartLevel();
		Check(NoAliens::NoteSkipped() == 1, "a level that starts begins the count again");
		NoAliens::SkippedCount() = INT_MAX - 1;
		NoAliens::NoteSkipped();
		NoAliens::NoteSkipped();
		Check(NoAliens::SkippedCount() == INT_MAX && NoAliens::NoteSkipped() == 0 && NoAliens::SkippedCount() == INT_MAX, "a count that reaches the largest int is held there, never signed overflow");
		NoAliens::StartLevel();
		Check(NoAliens::SkipLine(1).find("made none 1 time this level") != std::string::npos && NoAliens::SkipLine(10).find("made none 10 times this level") != std::string::npos, "the line says the count, one time or times");
	}

	puts("SOURCE: bh_generator.cpp skips in the three alien branches only, AFTER the draw");
	{
		std::string const gen = ReadSourceFile("avpx/game/level-objects/bh_generator.cpp");
		std::string::size_type const behaviour = gen.find("void GeneratorBehaviour(STRATEGYBLOCK *sbPtr)");
		std::string::size_type const end = behaviour == std::string::npos ? std::string::npos : gen.find("\nvoid InitHive(void)", behaviour);
		std::string const body = end == std::string::npos ? std::string() : gen.substr(behaviour, end - behaviour);
		std::string::size_type const draw = body.find("FastRandom()%genBlock->WeightingTotal");
		std::string::size_type const standard = body.find("CreateAlienDynamic(sbPtr,AT_Standard);");
		std::string::size_type const predalien = body.find("CreateAlienDynamic(sbPtr,AT_Predalien);");
		std::string::size_type const praetorian = body.find("CreateAlienDynamic(sbPtr,AT_Praetorian);");
		std::string const skip = "if(NoAlienThisTime()) return;\n\t\t\t";

		Check(!body.empty() && draw != std::string::npos, "GeneratorBehaviour is read and it draws with FastRandom()%genBlock->WeightingTotal");
		Check(Count(body, "CreateAlienDynamic(") == 3 && standard != std::string::npos && predalien != std::string::npos && praetorian != std::string::npos, "it makes an alien in three places, the three kinds");
		Check(Count(body, "NoAlienThisTime()") == 3, "and asks the word in exactly three places");
		Check(standard != std::string::npos && standard >= skip.size() && body.compare(standard - skip.size(), skip.size(), skip) == 0, "a standard alien is asked the word on the line before it is made");
		Check(predalien != std::string::npos && predalien >= skip.size() && body.compare(predalien - skip.size(), skip.size(), skip) == 0, "a predalien is asked the word on the line before it is made");
		Check(praetorian != std::string::npos && praetorian >= skip.size() && body.compare(praetorian - skip.size(), skip.size(), skip) == 0, "a praetorian is asked the word on the line before it is made");
		Check(draw != std::string::npos && body.find("NoAlienThisTime()") != std::string::npos && body.find("NoAlienThisTime()") > draw, "every ask comes after the draw, so the first divergence from a run without the word is as late as it can be");
		Check(body.find("CreateMarineDynamic(") != std::string::npos && body.find("NoAlienThisTime()") != std::string::npos && body.find("NoAlienThisTime()") > body.rfind("CreateMarineDynamic("), "no marine's branch asks it: they come before the first alien branch");
		Check(gen.find("static bool NoAlienThisTime(void)") != std::string::npos && gen.find("NoAliens::GeneratorsMakeNone(Net_NobodyElseCanBeHere())") != std::string::npos, "the ask is the header's rule with the network check");
		Check(gen.find("int const told = NoAliens::NoteSkipped();") != std::string::npos && gen.find("LogString(NoAliens::SkipLine(told));") != std::string::npos && gen.find("NoAliens::StartLevel();") != std::string::npos, "a draw that made none is counted and said, and a level's start begins the count again");
		Check(gen.find("NoAliens::LevelLine(placed, Net_NobodyElseCanBeHere())") != std::string::npos && gen.find("case I_BehaviourQueenAlien: placed.queens++;") != std::string::npos && gen.find("case I_BehaviourFaceHugger: placed.facehuggers++;") != std::string::npos && gen.find("case I_BehaviourXenoborg: placed.xenoborgs++;") != std::string::npos, "InitHive counts what the level places, queens, facehuggers and xenoborgs too, and logs it");
	}

	puts("SOURCE: winmain.cpp reads the word through devSwitch, so it needs -dev");
	{
		std::string const main = ReadSourceFile("avpx/game/main/winmain.cpp");
		std::string::size_type const word = main.find("if (devSwitch(\"-noaliens\"))");
		std::string const after = word == std::string::npos ? std::string() : main.substr(word, 160);

		Check(word != std::string::npos, "winmain.cpp reads -noaliens through devSwitch");
		Check(after.find("NoAliens::Ask(true);") != std::string::npos && after.find("LogString(NoAliens::WordLine());") != std::string::npos, "and asks the word and says so in the log");
		Check(Count(main, "NoAliens::Ask(") == 1, "nothing else in winmain.cpp asks it");
	}

	printf("%d checks, %d failed\n", checks, failed);

	return failed == 0 ? 0 : 1;
}
