// The test for avpx/game/weather-water/flood_apply.h: THE LEVEL'S FLOOD AND SNOW SETTINGS PUT ON THE GAME. What must hold: each field of a level's AVPXFLOD record that is not -1 sets what its
// launch word sets (the same accessors, the same numbers); -1 leaves the game as it started; a launch word whose value was taken wins for its own field only (the card's numbers and the rain
// look say it in their accessor, the height fog and "no rain feeds the flood" by being on, and the balls, the wall's foot, the wall pattern and the material by a bit winmain.cpp sets);
// the level's own is put back when it ends, so a level with the record and then one without it plays the second exactly as the game starts; and the game's own default is the cut, with
// the card (the map and the stencil put both off). The SOURCE rows read winmain.cpp's words and projload.cpp's load and end. Written 2026-12-27 for the AvP port. tests/build.ps1 compiles
// this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>

#include "flood_apply.h"
#include "snow_card.h"

using namespace FloodSettings;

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

static std::string ReadSource(char const *path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();
	return all.str();
}

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
}

static size_t Count(std::string const &text, std::string const &part)
{
	size_t n = 0;

	for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size()))
	{
		n++;
	}

	return n;
}

// everything the apply touches, as the game holds it
struct Snap
{
	int material;
	bool noRain, fog, ballsDrawn, wallFoot, wallPattern;
	int balls;
	double wave, clear, shake, mirror, roughness, rainLook;

	bool operator==(Snap const &o) const
	{
		return material == o.material && noRain == o.noRain && fog == o.fog && ballsDrawn == o.ballsDrawn && wallFoot == o.wallFoot && wallPattern == o.wallPattern && balls == o.balls
			&& wave == o.wave && clear == o.clear && shake == o.shake && mirror == o.mirror && roughness == o.roughness && rainLook == o.rainLook;
	}
};

static Snap Take()
{
	Snap s;

	s.material = AvPxCardMaterial_Asked();
	s.noRain = AvPxWaterTaps::NoRain();
	s.fog = HeightFog_On();
	s.ballsDrawn = AvPxSnowBallsDrawn();
	s.wallFoot = AvPxSnowWallFoot_Keep();
	s.wallPattern = AvPxSnowWallPattern_World();
	s.balls = AvPxSnowBallsPerMetre();
	s.wave = AvPxCardMaterial_WaveAsked();
	s.clear = AvPxCardMaterial_ClearAsked();
	s.shake = AvPxCardMaterial_ShakeAsked();
	s.mirror = AvPxCardMaterial_MirrorAsked();
	s.roughness = AvPxCardMaterial_RoughnessAsked();
	s.rainLook = AvPxRain_LookAsked();
	return s;
}

// a record with every field set to a value that is not the game's own
static Settings Everything()
{
	Settings s;

	s.material = kAvPxCardMaterialWater;
	s.field[kRainFeeds] = kNo;
	s.field[kFog] = kYes;
	s.field[kWave] = 100;
	s.field[kClear] = 50;
	s.field[kShake] = 20;
	s.field[kMirror] = 30;
	s.field[kRoughness] = 30;
	s.field[kRainLook] = 5000;
	s.field[kBalls] = 12;
	s.field[kWallFoot] = kNo;
	s.field[kWallPattern] = kNo;
	return s;
}

int main()
{
	Snap const start = Take();

	printf("the game's own, as it starts\n");
	{
		Check(AvPxSnowCover_Cut() && AvPxSnowCard_On() && !AvPxSnowCover_Stencil(), "the cut is the game's default, with the card, and the stencil is off");
		Check(start.material == kAvPxCardMaterialSnow && !start.noRain && !start.fog && start.ballsDrawn && start.wallFoot && start.wallPattern && start.wave == -1.0 && start.clear == -1.0 && start.shake == -1.0
			&& start.mirror == -1.0 && start.roughness == -1.0 && start.rainLook == -1.0, "and every switch of the flood and the snow starts as before: snow, rain feeds the flood, no fog, balls drawn, keep, world, the card's numbers not asked");
	}

	printf("each field sets what its launch word sets\n");
	{
		int const set = FloodApply::Apply(Everything());
		Snap const now = Take();

		Check(set == 12, "a record with the material and all eleven fields sets twelve things");
		Check(now.material == kAvPxCardMaterialWater && now.noRain && now.fog && now.wave == 100.0 && now.clear == 50.0 && now.shake == 20.0 && now.mirror == 30.0 && fabs(now.roughness - 0.030) < 1e-12 && now.rainLook == 5000.0
			&& now.balls == 12 && now.ballsDrawn && !now.wallFoot && !now.wallPattern, "water, no rain feeding, the fog, the wave 100 mm, 50% clear, a shake of 20, 30% mirror, n 0.030 (30 thousandths), the rain look 5000, 12 balls, the wall's foot ended, the old pattern");
		FloodApply::PutBack();
		Check(Take() == start, "the level's end (PutBack) gives every one back: the game is exactly as it started");
		FloodApply::PutBack();
		Check(Take() == start, "and a second PutBack changes nothing");
	}

	printf("-1 leaves the game as it started, and the balls' 0 is none drawn\n");
	{
		Check(FloodApply::Apply(Settings()) == 1 && Take() == start, "a record whose fields are all -1 sets only its material (snow, as the game has it): nothing else moves");
		FloodApply::PutBack();

		Settings none;
		none.field[kBalls] = 0;
		Check(FloodApply::Apply(none) == 2 && !AvPxSnowBallsDrawn() && AvPxSnowBallsPerMetre() == start.balls, "balls 0: none drawn, the density as it was");
		FloodApply::PutBack();

		Settings dense;
		dense.field[kBalls] = 16;
		AvPxSnowBallsDrawn() = false;   // (a word asked none: the apply would not touch it, so say it before)
		FloodApply::PutBack();
		AvPxSnowBallsDrawn() = true;
		FloodApply::Apply(dense);
		Check(AvPxSnowBallsPerMetre() == 16 && AvPxSnowBallsDrawn(), "balls 2 to 16: that many a metre, and drawn");
		FloodApply::PutBack();
		Check(Take() == start, "and given back");
	}

	printf("a level with the record, then one without it\n");
	{
		FloodApply::Apply(Everything());
		FloodApply::PutBack();   // the first level ends (AvPxData_ForgetLevel)

		Snap const second = Take();   // the second level has no record: nothing is applied

		Check(second == start, "the second level plays exactly as the game starts: every accessor as it was before the first level's record");

		FloodApply::Apply(Everything());
		FloodApply::Apply(Everything());   // a level put on again with no end between: given back first, never stacked on
		FloodApply::PutBack();
		Check(Take() == start, "two records put on with no end between give back the game as it started, never the first one's");
	}

	printf("a launch word whose value was taken wins for its own field only\n");
	{
		AvPxCardMaterial_WaveAsked() = 40.0;   // -rendercardwave=40 was taken
		AvPxWaterTaps::NoRain() = true;        // -renderwaternorain
		HeightFog_On() = true;                 // -renderfog=height
		FloodApply::SayWord(kBalls);           // -rendersnowballs=8 was taken (the word that says the game's own leaves no trace)
		FloodApply::SayWord(kWallPattern);
		FloodApply::SayWord(FloodApply::kMaterialWord);   // -rendercardmaterial=snow

		Settings level = Everything();

		level.field[kRainFeeds] = kYes;
		level.field[kFog] = kNo;
		FloodApply::Apply(level);

		Check(AvPxCardMaterial_WaveAsked() == 40.0 && AvPxWaterTaps::NoRain() && HeightFog_On(), "the wave, the rain's feeding and the fog stay as their words asked: read from the accessors");
		Check(AvPxSnowBallsPerMetre() == start.balls && AvPxSnowWallPattern_World() == start.wallPattern && AvPxCardMaterial_Asked() == start.material, "the balls, the wall pattern and the material stay as theirs asked: read from the bits");
		Check(AvPxCardMaterial_ClearAsked() == 50.0 && AvPxCardMaterial_ShakeAsked() == 20.0 && AvPxCardMaterial_MirrorAsked() == 30.0 && !AvPxSnowWallFoot_Keep() && AvPxRain_LookAsked() == 5000.0,
			"and every other field of the level is applied as it is");
		FloodApply::PutBack();
		Check(AvPxCardMaterial_WaveAsked() == 40.0 && AvPxWaterTaps::NoRain() && HeightFog_On() && AvPxCardMaterial_ClearAsked() == -1.0, "the end gives back what the words had set, and the level's own go");

		AvPxCardMaterial_WaveAsked() = -1.0;
		AvPxWaterTaps::NoRain() = false;
		HeightFog_On() = false;
		FloodApply::WordsSaid() = 0;
		Check(Take() == start && FloodApply::WordsSaid() == 0, "(the test puts the words away: the game as it started)");

		// a word with a bad value was left out: no bit, no trace; the level's value is the field's
		FloodApply::Apply(Everything());
		Check(AvPxCardMaterial_WaveAsked() == 100.0 && AvPxSnowBallsPerMetre() == 12, "a word with a bad value is no setting: the field takes the level's value");
		FloodApply::PutBack();
	}

	printf("SOURCE: winmain.cpp notes a word only when its value is taken, and only where its accessor can't say\n");
	{
		std::string const winmain = ReadSource("avpx/game/main/winmain.cpp");

		Check(!winmain.empty(), "winmain.cpp is read from the top of the repository");
		Check(Count(winmain, "FloodApply::SayWord(FloodSettings::kBalls);") == 2 && Count(winmain, "FloodApply::SayWord(FloodSettings::kWallFoot);") == 2 && Count(winmain, "FloodApply::SayWord(FloodSettings::kWallPattern);") == 2
			&& Count(winmain, "FloodApply::SayWord(FloodApply::kMaterialWord);") == 2, "the balls', the wall foot's, the wall pattern's and the material's words each note themselves in both of their taken branches, and nowhere else");
		Check(Count(winmain, "FloodApply::SayWord(") == 8, "no other word notes itself: the card's numbers, the rain look, the fog and the rain's feeding are read from their accessors");
		Check(Has(winmain, "AvPxSnowCover_Cut() = false;\r\n\t\t\t\tAvPxSnowCard_On() = false;   // (-rendersnowcard, read below, puts it back)\r\n\t\t\t\tLogString(\"snow cover: the map") || Has(winmain, "AvPxSnowCover_Cut() = false;\n\t\t\t\tAvPxSnowCard_On() = false;   // (-rendersnowcard, read below, puts it back)\n\t\t\t\tLogString(\"snow cover: the map"),
			"the map word puts the cut and the card off");
		Check(Count(winmain, "AvPxSnowCover_Cut() = false;") == 2 && Count(winmain, "AvPxSnowCard_On() = false;") == 2 && Has(winmain, "so it stays the cut"), "the stencil word does the same, and a bad cover word leaves the cut");
	}

	printf("SOURCE: the load puts the record on once, and the level's end gives it back\n");
	{
		std::string const load = ReadSource("avpx/game/levels/projload.cpp");
		size_t const forget = load.find("void AvPxData_ForgetLevel()");
		size_t const forgetEnds = forget == std::string::npos ? std::string::npos : load.find("}\r\n\r\n", forget);
		std::string const ends = forget != std::string::npos && forgetEnds != std::string::npos ? load.substr(forget, forgetEnds - forget) : std::string();

		Check(Has(load, "case 'L': TakeFlood(file, found.record, found.body, found.bytes); break;") && Has(load, "case 'L': break;   // and so are its flood and snow settings"), "the walk takes an AVPXFLOD at the load and leaves it as it was at the level editor's second read");
		Check(Has(load, "a level has one flood and snow record, and it was read already") && Has(load, "FloodApply::Apply(read);") && Has(load, "FloodSettings::Read("), "a second record in a level is left out, in words; the first is read as hostile bytes and put on");
		Check(!ends.empty() && Has(ends, "FloodApply::PutBack();") && Has(ends, "levelFloodRead = false;"), "AvPxData_ForgetLevel gives the level's settings back and forgets that one was read");
		Check(Has(ReadSource("avpx/game/levels/avpx_data_rules.cpp"), "!memcmp(here, \"AVPXFLOD\", 8)") && Has(ReadSource("avpx/game/levels/avpx_data_rules.cpp"), "one.kind = 'L';"), "the walk's rules name AVPXFLOD as kind L");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
