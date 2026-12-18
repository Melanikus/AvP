// The test for avpx/game/weather-water/second_sun.h: which star is a star system's second sun, how much of the sun's light each star but the sun gives the
// map, and the three launch words that turn that light off, its shadows off, or make it stronger for a test run. Written 2026-12-08 for
// the AvP port.
//
// WHY: ruled 2026-12-07 and 2026-12-08 (star system slice 5). The sun lights the map and casts its shadows; the SECOND SUN, the star
// giving the most light after it, casts its own shadows too and is lit exactly as the sun's rays are; every star after those two adds a
// soft light with no shadows, only under the open sky. Each by its share of the sun's light (StarSystem::LightOf: width as seen squared,
// times heat to the fourth). The proof of the same night showed a share of 6% of the sun's light, and a second sun's shadow at dawn, ten
// times stronger, taking a wall back to its colour with no star's light at all.
//
// Tried:
// - THE SHARE: two stars alike give 1; twice as wide gives 4, half as far 4, twice as hot 16; the proof system's K star at 4,400 K against
//   a G star at 5,800 K; a sun that gives no light (a distance of 0, or not a number) gives 0, never a division by 0; a share that runs
//   away is held at kMostShare; a body number outside the system gives 0 (Tao 3: nothing read past the list).
// - THE PICK: the brightest star but the sun, whatever order they stand in; never the sun, even the brightest; never a planet or a moon;
//   the first of two alike; none with one star, an empty sky or no list.
// - THE WORDS: none changes nothing; each alone does what it says; a boost that isn't a whole number from 1 to 100 is refused, said, and
//   left at 1 (Tao 3: the launch line is typed, so it is hostile until each character has been looked at).
// - THE GAME'S SIDE, read from its source: the second sun's shadow picture on sampler 8 in the stars' pass, past the 8 the game's
//   R_SetTexture keeps track of, and taken off that sampler after the pass; drawn with the sun's picture's depth buffer; given back with
//   the others when the card resets; and the stars' shader reads it there, lit as the sun's rays are, while every other star keeps the
//   soft light under the open sky.
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It uses no graphics card and none of
// the game, only its source files, read as text.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <limits>
#include <sstream>
#include <string>

#include "second_sun.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	checksDone++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static bool Near(double a, double b)
{
	return fabs(a - b) <= 1e-9 * (fabs(a) + fabs(b) + 1.0);
}

// ---- A SYSTEM TO TRY THEM ON

// Our sun's width, in kilometres, and its heat
static int const kSunKm = 1392700;

static StarSystem::Body Star(int sizeKm, int heat)
{
	StarSystem::Body body = {};
	body.kind = StarSystem::kStar;
	body.sizeKm = sizeKm;
	body.heat = heat;
	body.used = true;
	return body;
}

static StarSystem::Body Planet(int sizeKm)
{
	StarSystem::Body body = {};
	body.kind = StarSystem::kPlanet;
	body.sizeKm = sizeKm;
	body.used = true;
	return body;
}

// One body on the sky, as StarSystem::SkyFrom gives it: only what the sums here read
static StarSystem::InTheSky Seen(int body, int kind, double distanceKm)
{
	StarSystem::InTheSky sky = {};
	sky.body = body;
	sky.kind = kind;
	sky.distanceKm = distanceKm;
	return sky;
}

// ---- THE SHARE

static void Share()
{
	StarSystem::System system = {};
	system.count = 4;
	system.bodies[0] = Star(kSunKm, StarSystem::kOurSunHeat);
	system.bodies[1] = Star(kSunKm, StarSystem::kOurSunHeat);
	system.bodies[2] = Star(2 * kSunKm, StarSystem::kOurSunHeat);
	system.bodies[3] = Star(kSunKm, 2 * StarSystem::kOurSunHeat);

	double const far = 149600000.0;
	StarSystem::InTheSky const sun = Seen(0, StarSystem::kStar, far);

	Check(Near(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, far), sun), 1.0), "a star like the sun, as far: all of the sun's light (1)");
	Check(Near(SecondSun::ShareOf(system, Seen(2, StarSystem::kStar, far), sun), 4.0), "twice as wide, as far: four times (its width squared)");
	Check(Near(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, far / 2.0), sun), 4.0), "as wide, half as far: four times");
	Check(Near(SecondSun::ShareOf(system, Seen(3, StarSystem::kStar, far), sun), 16.0), "as wide, twice as hot: sixteen times (heat to the fourth)");

	// the proof system's pair, near enough: a K star at 4,400 K, 0.21 degrees wide, beside a G star at 5,800 K, 0.50 degrees wide
	system.bodies[1] = Star(4200, 4400);
	system.bodies[0] = Star(10000, 5800);

	double const share = SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, 1000.0), Seen(0, StarSystem::kStar, 1000.0));
	double const wanted = (4200.0 / 10000.0) * (4200.0 / 10000.0) * pow(4400.0 / 5800.0, 4.0);

	Check(Near(share, wanted) && share > 0.05 && share < 0.07, "a K star 0.42 as wide and 4,400 K beside a G star: about 6% (" + std::to_string(share) + ")");

	// a sun that gives no light from where it is: 0, never a division by 0
	system.bodies[0] = Star(kSunKm, StarSystem::kOurSunHeat);
	system.bodies[1] = Star(kSunKm, StarSystem::kOurSunHeat);

	double const notANumber = std::numeric_limits<double>::quiet_NaN();

	Check(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, far), Seen(0, StarSystem::kStar, 0.0)) == 0.0, "the sun at a distance of 0: no share (0)");
	Check(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, far), Seen(0, StarSystem::kStar, notANumber)) == 0.0, "the sun at a distance that isn't a number: 0");
	Check(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, 0.0), Seen(0, StarSystem::kStar, far)) == 0.0, "the star at a distance of 0: 0");
	Check(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, notANumber), Seen(0, StarSystem::kStar, far)) == 0.0, "the star at a distance that isn't a number: 0");

	// a share that runs away is held
	Check(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, far / 1000.0), Seen(0, StarSystem::kStar, far)) == SecondSun::kMostShare,
		"a million times the sun's light is held at kMostShare");

	// body numbers outside the system
	Check(SecondSun::ShareOf(system, Seen(4, StarSystem::kStar, far), Seen(0, StarSystem::kStar, far)) == 0.0, "a star past the system's count: 0");
	Check(SecondSun::ShareOf(system, Seen(-1, StarSystem::kStar, far), Seen(0, StarSystem::kStar, far)) == 0.0, "a star numbered -1: 0");
	Check(SecondSun::ShareOf(system, Seen(1, StarSystem::kStar, far), Seen(StarSystem::kMostBodies, StarSystem::kStar, far)) == 0.0,
		"a sun numbered past every body: 0");
}

// ---- THE PICK

static void Pick()
{
	StarSystem::System system = {};
	system.count = 5;
	system.bodies[0] = Star(kSunKm, StarSystem::kOurSunHeat);         // the sun
	system.bodies[1] = Star(kSunKm / 2, StarSystem::kOurSunHeat);     // a smaller star
	system.bodies[2] = Star(kSunKm, StarSystem::kOurSunHeat);         // a star as big as the sun
	system.bodies[3] = Planet(140000);                                // a giant planet, very near
	system.bodies[4] = Star(kSunKm, StarSystem::kOurSunHeat);         // as bright as body 2

	double const far = 149600000.0;

	// the order SkyFrom gives them in is the farthest first, so the brightest is anywhere in the list
	StarSystem::InTheSky sky[4] = { Seen(1, StarSystem::kStar, far), Seen(0, StarSystem::kStar, far), Seen(2, StarSystem::kStar, far),
		Seen(3, StarSystem::kPlanet, 1000.0) };

	Check(SecondSun::PickIn(system, sky, 4, 0) == 2, "the brightest star but the sun: body 2, at place 2 in the sky's list");

	sky[2] = Seen(2, StarSystem::kStar, far * 4.0);
	Check(SecondSun::PickIn(system, sky, 4, 0) == 0, "body 2 four times as far is dimmer than body 1: body 1, at place 0");

	// never the sun, even when another star is picked as the sun and it gives the most
	Check(SecondSun::PickIn(system, sky, 4, 1) == 1, "with body 1 as the sun, the brightest other star: body 0, at place 1");

	// never a planet or a moon, however much light its numbers would give
	StarSystem::InTheSky planetFirst[2] = { Seen(3, StarSystem::kPlanet, 10.0), Seen(0, StarSystem::kStar, far) };
	Check(SecondSun::PickIn(system, planetFirst, 2, 0) == -1, "a planet very near and the sun: no second sun (-1)");

	// the first of two alike
	StarSystem::InTheSky twoAlike[3] = { Seen(0, StarSystem::kStar, far), Seen(4, StarSystem::kStar, far), Seen(2, StarSystem::kStar, far) };
	Check(SecondSun::PickIn(system, twoAlike, 3, 0) == 1, "two stars as bright: the first in the list (place 1)");

	// none
	StarSystem::InTheSky sunAlone[1] = { Seen(0, StarSystem::kStar, far) };
	Check(SecondSun::PickIn(system, sunAlone, 1, 0) == -1, "the sun alone: no second sun");
	Check(SecondSun::PickIn(system, sky, 0, 0) == -1, "an empty sky: none");
	Check(SecondSun::PickIn(system, nullptr, 4, 0) == -1, "no list: none");
	Check(SecondSun::PickIn(system, sky, -3, 0) == -1, "a count under 0: none");

	// a body number outside the system is never picked
	StarSystem::InTheSky outside[2] = { Seen(0, StarSystem::kStar, far), Seen(9, StarSystem::kStar, 10.0) };
	Check(SecondSun::PickIn(system, outside, 2, 0) == -1, "a star numbered past the system's count: never picked");

	// a body that isn't used (of a kind this AvPx doesn't know) is never picked
	system.bodies[4].used = false;
	StarSystem::InTheSky unused[2] = { Seen(0, StarSystem::kStar, far), Seen(4, StarSystem::kStar, far) };
	Check(SecondSun::PickIn(system, unused, 2, 0) == -1, "a star the reader left unused: never picked");
}

// ---- THE WORDS

static SecondSun::Words ReadLine(const char *line)
{
	auto const find = [line](const char *name) { return CommandLineFindSwitch(line, name); };
	return SecondSun::Read(find);
}

static void Words()
{
	SecondSun::Words none = ReadLine("-dev -hudson");
	Check(none.light && none.shadows && none.boost == 1.0f && none.lines.empty(), "no word: the light on, its shadows on, as strong as it is, nothing said");

	SecondSun::Words off = ReadLine("-dev -rendersecondsunoff");
	Check(!off.light && off.shadows && off.boost == 1.0f && off.lines.size() == 1, "-rendersecondsunoff: no star but the sun lights the map, said once");

	SecondSun::Words noShadows = ReadLine("-dev -rendersecondsunshadowsoff");
	Check(noShadows.light && !noShadows.shadows && noShadows.boost == 1.0f && noShadows.lines.size() == 1, "-rendersecondsunshadowsoff: the second sun casts none, said once");

	SecondSun::Words ten = ReadLine("-dev -rendersecondsunboost=10");
	Check(ten.light && ten.shadows && ten.boost == 10.0f && ten.lines.size() == 1, "-rendersecondsunboost=10: ten times as strong, said once");

	Check(ReadLine("-rendersecondsunboost=1").boost == 1.0f && ReadLine("-rendersecondsunboost=100").boost == 100.0f, "1 and 100 are taken");

	char const *const refused[] = { "-rendersecondsunboost=0", "-rendersecondsunboost=101", "-rendersecondsunboost=1x", "-rendersecondsunboost=",
		"-rendersecondsunboost=-5", "-rendersecondsunboost=99999999999" };

	for (char const *line : refused)
	{
		SecondSun::Words const words = ReadLine(line);
		Check(words.boost == 1.0f && words.lines.size() == 1 && words.lines[0].find("1 to 100") != std::string::npos,
			std::string(line) + ": refused, said, and left at 1");
	}

	SecondSun::Words all = ReadLine("-rendersecondsunboost=7 -rendersecondsunshadowsoff -rendersecondsunoff");
	Check(!all.light && !all.shadows && all.boost == 7.0f && all.lines.size() == 3, "all three together, in any order: each does its own");

	// a word that only starts the same is another word
	Check(ReadLine("-rendersecondsunoffx -rendersecondsunshadowsoffx").light && ReadLine("-rendersecondsunshadowsoffx").shadows,
		"a longer word that only starts the same does nothing");
}

// ---- THE GAME'S SIDE, read from its source

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so everything else can be found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	// Files here have Windows' line ends, and what's looked for is written with plain ones
	std::string text = all.str(), plain;

	for (char const c : text)
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static bool Has(const std::string &text, const char *what)
{
	return text.find(what) != std::string::npos;
}

// The text from one marker up to the next; a marker that isn't there is a failed check of its own, named by the marker
static std::string Between(const std::string &text, const char *from, const char *to)
{
	std::string::size_type const start = text.find(from);

	if (start == std::string::npos)
	{
		Check(false, std::string("the marker is there: ") + from);
		return "";
	}

	std::string::size_type const end = text.find(to, start + strlen(from));

	if (end == std::string::npos)
	{
		Check(false, std::string("the marker is there: ") + to);
		return "";
	}

	return text.substr(start, end - start);
}

static bool ComesBefore(const std::string &text, const char *first, const char *second)
{
	std::string::size_type const a = text.find(first), b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

static void GameSide()
{
	std::string const lights = ReadSourceFile("avpx/renderer/direct3d9/pixel_lights.cpp");
	std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
	std::string const shader = ReadSourceFile("avpx/shaders/hlsl/lightSkyBody.psh");
	std::string const card = ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp");

	Check(!lights.empty() && !sun.empty() && !shader.empty() && !card.empty(), "the four sources are read");

	// sampler 8: past the 8 that R_SetTexture keeps track of, so drawing the picture on it never leaves that list wrong
	Check(Has(card, "const int kMaxTextureStages = 8;"), "the game's R_SetTexture keeps track of samplers 0 to 7 (kMaxTextureStages 8)");
	Check(Has(lights, "static const int kSamplerSecondSun = 8;"), "the second sun's shadow picture has sampler 8 of its own");

	std::string const pass = Between(lights, "void PixelLights_AddSkyBodies(", "\n}\n");

	Check(Has(pass, "ReadPicture(device, kSamplerSecondSun, secondSunPicture);"), "the stars' pass puts the second sun's picture on it");
	Check(ComesBefore(pass, "DrawRectangle(device);", "device->SetTexture(kSamplerSecondSun, NULL);"),
		"and takes it off after drawing, as it is drawn on again next frame (StopReadingPictures only clears 0 to 4)");

	// the picture: drawn with the sun's picture's depth buffer, and given back with the others when the card resets
	Check(Has(sun, "MakePicture(device, secondSurface, pictureDepth, secondLines, ranges, count)"), "the second sun's picture is drawn with the sun's picture's depth buffer");

	std::string const release = Between(sun, "void SunLight_Release()", "\n}\n");

	Check(Has(release, "GiveBack(secondSurface);") && Has(release, "GiveBack(secondTexture);"), "and given back with the others when the card resets");

	// the shader: the second sun lit as the sun's rays are, with its own picture; every other star soft and under the open sky
	Check(Has(shader, "register(s8)") && Has(shader, "SunReachedSpots(SecondSunShadows, ToSecondSun, SecondSunPicture, position, normal, facing)"),
		"the stars' shader reads the second sun's shadows from sampler 8, as the sun's pass reads the sun's");
	Check(Has(shader, "SkyOpenSpots(SkyPicture, ToSky, Sky, position, normal)"), "and every other star's soft light under the open sky");
	Check(Has(shader, "float  facing  = (dot(normal, normal) == 0.0f) ? kNoDirectionSoft : saturate(turned);"),
		"the second sun's facing is the plain one, as the sun's rays' is (no soft wrap)");
}

int main()
{
	Share();
	Pick();
	Words();
	GameSide();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed ? 1 : 0;
}
