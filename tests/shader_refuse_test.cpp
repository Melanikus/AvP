// The test for avpx/renderer/direct3d9/shader_refuse.h: the developer's word -dev -rendershaderrefuse=<file>[,<file>...], which makes the game take the
// road a card that refuses a shader makes it take. The list is typed by a person, so it is input (Tao 3): the reader must take plain file names and nothing
// else, and one refused name must refuse the whole word, leaving nothing refused. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and
// the program gives back a non-zero result if any check failed.
//
// WHAT IT TESTS
//
//   1. ShaderRefuse_Read takes one name, several, the 16 most, a name of the 64 letters most, the letters a-z A-Z 0-9 '_' and '.'; it stops at the first
//      space or tab (the command line goes on from there) and at the end of the text; it gives back kShaderRefuseOk with the names in order;
//   2. it refuses, each with its own named reason and with the list left empty: nothing, an empty name (',' first, ',,' and ',' last), a name of 65 letters,
//      17 names, a letter outside the five kinds (a '/', a '\', a ':', a '*', a '-', a control character, a byte above 127, a quote), and texts of 5000
//      letters, 700 names and 1100 commas, which are refused within the first 1040 characters; and a refused word leaves an earlier list of the same variable empty;
//   3. ShaderRefuse_Asks matches the whole name with its case as written: not a part of a name, not a longer one, not another case, not an empty name, not a
//      name longer than 64; and an empty list asks nothing;
//   4. ShaderRefuse_Asks marks each name it matches as asked and no other (not another case, not a part of a name, not a name that is not on the list);
//      ShaderRefuse_NeverAsked finds the names that were never asked, by their place and in the list's order; a new reading starts with none asked;
//   5. by reading avpx/renderer/direct3d9/d3_func.cpp, avpx/renderer/shared/render_start.cpp and avpx/game/main/winmain.cpp: both create functions ask the list
//      before they ask the device to make the shader, the word is read only through devNumber (so only with -dev), the log says what was refused, and the line for
//      the names never asked is made once all the effects have been (after the last Add, in a run with a screen).

#include <stdio.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>

#include "shader_refuse.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static std::string ReadWholeFile(const char *path)
{
	std::ifstream file(path, std::ios::in | std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

static void Refused(const char *value, int why, const char *what)
{
	ShaderRefuseList list;
	memset(&list, 0x55, sizeof(list));
	int const got = ShaderRefuse_Read(value, &list);
	char words[300];

	_snprintf(words, sizeof(words) - 1, "[%s] is refused (%s)", what, ShaderRefuse_WhyText(why));
	words[sizeof(words) - 1] = 0;
	Check(got == why && list.count == 0 && list.names[0][0] == 0 && !ShaderRefuse_Asks(list, "a.psh"), words);
}

static void TestReader()
{
	ShaderRefuseList list;

	Check(ShaderRefuse_Read("floodSnowWall.psh", &list) == kShaderRefuseOk && list.count == 1 && strcmp(list.names[0], "floodSnowWall.psh") == 0, "one name is taken");
	Check(ShaderRefuse_Read("a.psh,b.vsh,c_3.psh", &list) == kShaderRefuseOk && list.count == 3 && strcmp(list.names[0], "a.psh") == 0 && strcmp(list.names[1], "b.vsh") == 0 && strcmp(list.names[2], "c_3.psh") == 0, "three names, in order");
	Check(ShaderRefuse_Read("a.psh b.psh", &list) == kShaderRefuseOk && list.count == 1 && strcmp(list.names[0], "a.psh") == 0, "the value ends at a space: the rest of the command line is not the list's");
	Check(ShaderRefuse_Read("a.psh\t-dev", &list) == kShaderRefuseOk && list.count == 1, "or at a tab");
	Check(ShaderRefuse_Read("AZaz09_.", &list) == kShaderRefuseOk && list.count == 1 && strcmp(list.names[0], "AZaz09_.") == 0, "every kind of letter allowed, the two ends of each range");

	std::string longest(64, 'x');
	Check(ShaderRefuse_Read(longest.c_str(), &list) == kShaderRefuseOk && list.count == 1 && strcmp(list.names[0], longest.c_str()) == 0, "a name of 64 letters");

	std::string sixteen;

	for (int i = 0; i < 16; i++)
	{
		sixteen += (i ? "," : "");
		sixteen += "s";
		sixteen += (char)('a' + i);
		sixteen += ".psh";
	}

	Check(ShaderRefuse_Read(sixteen.c_str(), &list) == kShaderRefuseOk && list.count == 16 && strcmp(list.names[15], "sp.psh") == 0 && strcmp(list.names[0], "sa.psh") == 0, "16 names, the most, the last one whole");

	std::string sixteenLongest;

	for (int i = 0; i < 16; i++)
	{
		sixteenLongest += (i ? "," : "");
		sixteenLongest += std::string(64, (char)('a' + i));
	}

	Check(ShaderRefuse_Read(sixteenLongest.c_str(), &list) == kShaderRefuseOk && list.count == 16 && list.names[15][63] == 'p' && list.names[15][64] == 0, "16 names of 64 letters, the longest a list can be, taken whole");

	Refused("", kShaderRefuseNothing, "no value");
	Refused(" a.psh", kShaderRefuseNothing, "a space first");
	Refused("\ta.psh", kShaderRefuseNothing, "a tab first");
	Refused(",a.psh", kShaderRefuseEmptyName, "a ',' first");
	Refused("a.psh,,b.psh", kShaderRefuseEmptyName, "',,' between");
	Refused("a.psh,", kShaderRefuseEmptyName, "a ',' last");
	Refused("a.psh, b.psh", kShaderRefuseEmptyName, "a space after a ',' ends the value with no name after the ','");
	Refused((std::string(65, 'x')).c_str(), kShaderRefuseNameTooLong, "a name of 65 letters");
	Refused(("a.psh," + std::string(65, 'x')).c_str(), kShaderRefuseNameTooLong, "a second name of 65 letters");

	std::string seventeen;

	for (int i = 0; i < 17; i++)
	{
		seventeen += (i ? "," : "");
		seventeen += "n";
		seventeen += (char)('a' + i);
	}

	Refused(seventeen.c_str(), kShaderRefuseTooManyNames, "17 names");
	Refused("../x.psh", kShaderRefuseBadLetter, "a '/'");
	Refused("..\\x.psh", kShaderRefuseBadLetter, "a '\\'");
	Refused("C:x.psh", kShaderRefuseBadLetter, "a ':'");
	Refused("*.psh", kShaderRefuseBadLetter, "a '*'");
	Refused("floodSnow-Wall.psh", kShaderRefuseBadLetter, "a '-'");
	Refused("a\"b.psh", kShaderRefuseBadLetter, "a quote");
	Refused("a\x01" "b.psh", kShaderRefuseBadLetter, "a control character");
	Refused("a\x7f" "b.psh", kShaderRefuseBadLetter, "the delete character");
	Refused("a\xc3\xa9.psh", kShaderRefuseBadLetter, "bytes above 127");
	Refused("a.psh,b/c", kShaderRefuseBadLetter, "a '/' in the second name");

	std::string endless(5000, 'a');
	endless[10] = ',';
	Refused(endless.c_str(), kShaderRefuseNameTooLong, "5000 letters (the second name runs past 64)");

	std::string commas;

	for (int i = 0; i < 700; i++)
	{
		commas += "a,";
	}

	Refused(commas.c_str(), kShaderRefuseTooManyNames, "700 short names (stopped at the 17th)");

	std::string wide(1100, ',');
	Refused(wide.c_str(), kShaderRefuseEmptyName, "1100 commas (the first has no name)");

	// a list of good names that runs on past the longest list can be is refused at the 17th name, never read to its end
	std::string runsOn;

	for (int i = 0; i < 40; i++)
	{
		runsOn += (i ? "," : "");
		runsOn += std::string(64, 'z');
	}

	Check(ShaderRefuse_Read(runsOn.c_str(), &list) == kShaderRefuseTooManyNames && list.count == 0, "40 names of 64 letters is refused, and the list is empty");

	// a refused word leaves the variable it was read into empty, even if it held a list
	Check(ShaderRefuse_Read("a.psh", &list) == kShaderRefuseOk && list.count == 1, "a list is read");
	Check(ShaderRefuse_Read("a.psh,/", &list) == kShaderRefuseBadLetter && list.count == 0 && !ShaderRefuse_Asks(list, "a.psh"), "and a refused word read into the same variable leaves it empty, a.psh included");
	Check(ShaderRefuse_Read(NULL, &list) == kShaderRefuseNothing && list.count == 0, "a null text is no value");
	Check(strlen(ShaderRefuse_WhyText(kShaderRefuseOk)) > 0 && strlen(ShaderRefuse_WhyText(kShaderRefuseNothing)) > 0 && strlen(ShaderRefuse_WhyText(kShaderRefuseTooManyNames)) > 0 && strcmp(ShaderRefuse_WhyText(kShaderRefuseBadLetter), ShaderRefuse_WhyText(kShaderRefuseEmptyName)) != 0, "every reason has its sentence, and they are not the same");
}

static void TestAsks()
{
	ShaderRefuseList list;
	ShaderRefuse_Read("floodSnowWall.psh,floodSnowGround.vsh", &list);

	Check(ShaderRefuse_Asks(list, "floodSnowWall.psh") && ShaderRefuse_Asks(list, "floodSnowGround.vsh"), "both names on the list are asked");
	Check(!ShaderRefuse_Asks(list, "floodSnowWall.ps") && !ShaderRefuse_Asks(list, "floodSnowWall.pshx") && !ShaderRefuse_Asks(list, "xfloodSnowWall.psh"), "a part of a name, a longer name and a name with something in front are not");
	Check(!ShaderRefuse_Asks(list, "floodsnowwall.psh") && !ShaderRefuse_Asks(list, "FLOODSNOWWALL.PSH"), "another case is not the name");
	Check(!ShaderRefuse_Asks(list, "") && !ShaderRefuse_Asks(list, std::string(65, 'x')) && !ShaderRefuse_Asks(list, "floodSnowSnow.psh"), "an empty name, one of 65 letters and a name that is not on the list are not");

	ShaderRefuseList empty;
	memset(&empty, 0, sizeof(empty));
	Check(!ShaderRefuse_Asks(empty, "floodSnowWall.psh") && !ShaderRefuse_Asks(empty, ""), "an empty list asks nothing");

	ShaderRefuseList &asked = ShaderRefuse_Asked();
	Check(asked.count == 0 && !ShaderRefuse_Asks(asked, "floodSnowWall.psh"), "the game's own list starts empty: with no word nothing is refused");
}

static void TestNeverAsked()
{
	ShaderRefuseList list;
	int places[kMostShaderRefuseNames];

	ShaderRefuse_Read("a.psh,b.psh,c.psh", &list);
	Check(ShaderRefuse_NeverAsked(list, places) == 3 && places[0] == 0 && places[1] == 1 && places[2] == 2, "before anything is asked, all three names were never asked");
	Check(ShaderRefuse_Asks(list, "b.psh") && ShaderRefuse_NeverAsked(list, places) == 2 && places[0] == 0 && places[1] == 2, "asking for b.psh marks it: a.psh and c.psh were never asked, in the list's order");
	Check(ShaderRefuse_Asks(list, "b.psh") && ShaderRefuse_NeverAsked(list, places) == 2, "asking again changes nothing");
	Check(!ShaderRefuse_Asks(list, "B.psh") && !ShaderRefuse_Asks(list, "a.ps") && !ShaderRefuse_Asks(list, "a.pshx") && !ShaderRefuse_Asks(list, "d.psh") && !ShaderRefuse_Asks(list, "") && !ShaderRefuse_Asks(list, std::string(65, 'a')) && ShaderRefuse_NeverAsked(list, places) == 2,
		"a name that is not on the list (another case, a part, a longer one, an empty one, one of 65 letters) marks nothing");
	Check(ShaderRefuse_Asks(list, "a.psh") && ShaderRefuse_Asks(list, "c.psh") && ShaderRefuse_NeverAsked(list, places) == 0, "once every name has been asked, none was never asked");

	ShaderRefuse_Read("a.psh,b.psh,c.psh", &list);
	Check(ShaderRefuse_NeverAsked(list, places) == 3, "a new reading starts with none asked");
	ShaderRefuse_Read("a.psh,/", &list);
	Check(ShaderRefuse_NeverAsked(list, places) == 0, "a refused word leaves the list empty, so there is no name that was never asked");

	ShaderRefuseList empty;
	memset(&empty, 0, sizeof(empty));
	Check(ShaderRefuse_NeverAsked(empty, places) == 0, "an empty list has none");

	ShaderRefuseList &game = ShaderRefuse_Asked();
	Check(ShaderRefuse_NeverAsked(game, places) == 0, "the game's own list starts with none");
}

static size_t FindAfter(std::string const &text, const char *what, size_t from)
{
	return text.find(what, from);
}

static void TestTheCallers()
{
	std::string const d3 = ReadWholeFile("avpx/renderer/direct3d9/d3_func.cpp");
	std::string const winmain = ReadWholeFile("avpx/game/main/winmain.cpp");

	Check(!d3.empty() && !winmain.empty(), "d3_func.cpp and winmain.cpp are read");

	size_t const vsAt = d3.find("bool R_CreateVertexShader(");
	size_t const psAt = d3.find("bool R_CreatePixelShader(");
	size_t const vsAsks = FindAfter(d3, "ShaderRefuse_Asks(ShaderRefuse_Asked(), fileName)", vsAt);
	size_t const vsMakes = FindAfter(d3, "->CreateVertexShader(", vsAt);
	size_t const psAsks = FindAfter(d3, "ShaderRefuse_Asks(ShaderRefuse_Asked(), fileName)", psAt);
	size_t const psMakes = FindAfter(d3, "->CreatePixelShader(", psAt);

	Check(vsAt != std::string::npos && vsAsks != std::string::npos && vsMakes != std::string::npos && vsAsks < vsMakes, "R_CreateVertexShader asks the list before it asks the device");
	Check(psAt != std::string::npos && psAsks != std::string::npos && psMakes != std::string::npos && psAsks < psMakes && psAsks > psAt, "R_CreatePixelShader asks the list before it asks the device");
	Check(vsAsks < psAt, "each function has its own ask (the vertex one is not the pixel one's)");

	size_t count = 0;

	for (size_t at = d3.find("ShaderRefuse_Asks("); at != std::string::npos; at = d3.find("ShaderRefuse_Asks(", at + 1))
	{
		count++;
	}

	Check(count == 2, "and no other place in d3_func.cpp asks it");

	size_t const word = winmain.find("devNumber(\"-rendershaderrefuse=\")");
	Check(word != std::string::npos && winmain.find("-rendershaderrefuse=", word + 40) != std::string::npos, "winmain.cpp reads the word through devNumber, so it is off without -dev");
	Check(winmain.find("ShaderRefuse_Read(") != std::string::npos && winmain.find("ShaderRefuse_Asked() = ") != std::string::npos, "and takes what was read into the game's list only through ShaderRefuse_Read");
	Check(winmain.find("shader refuse:") != std::string::npos, "and says in the log what it did");

	std::string const start = ReadWholeFile("avpx/renderer/shared/render_start.cpp");
	size_t lastAdd = std::string::npos;

	for (size_t at = start.find("effectSystem->Add("); at != std::string::npos; at = start.find("effectSystem->Add(", at + 1))
	{
		lastAdd = at;
	}

	size_t const neverAt = start.find("ShaderRefuse_NeverAsked(");
	size_t const bailAt = start.find("we should bail out");
	size_t const saysAt = start.find("was never asked of the card");
	Check(!start.empty() && lastAdd != std::string::npos && neverAt != std::string::npos && neverAt > lastAdd && neverAt < bailAt && saysAt > neverAt && saysAt < bailAt,
		"render_start.cpp names the shaders never asked once, after the last effect is made and before the check that the shaders loaded");
	size_t const guardAt = start.rfind("if (shadersMustLoad)", neverAt);
	Check(guardAt != std::string::npos && neverAt - guardAt < 200, "and only in a run with a screen (a run with none makes no shader, so asks nothing)");
}

int main()
{
	printf("shader_refuse_test\n");
	TestReader();
	TestAsks();
	TestNeverAsked();
	TestTheCallers();
	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
