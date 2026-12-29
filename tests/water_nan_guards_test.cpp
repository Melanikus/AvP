// The test that the water's code keeps the game's rule on a number that is none (NaN): avpx/engine/maths/README.md, "Use real_numbers.h, not
// isnan() or x != x". The game is built with /fp:fast (projects/windows/AvP.vcxproj), and under it the compiler may take any comparison with a none
// as it likes: in the game's own build (2026-12-24) a comparison of a none came out true and moved one level's water between sheets, where the
// tests' builds compared it rightly, so no row that runs the sums could see it. So the files themselves are read here:
//   - no file compares a number with itself (x == x, x != x) or asks isnan, isfinite or isinf: those are what the fast rules are free to fold away;
//   - each guard of the form !(x > ...) on a number that can be a none asks the bits first, on the same line: IsNaN(x) || !(x ...), or IsRealNumber(x);
//   - so does every guard of the form !(fabs(x) < ...), on any x (a size held to a bound): a none's or an endless one's size is no size;
//   - and no file WRITES a none as a value (NAN, nan(), nanf(), quiet_NaN()): a marker that is a none is what a plain comparison then meets. A ground with no
//     height, a floor not there, is said with a flag and a held number instead, so past each reader's door no none exists at all.
// Each file is named with the numbers in it whose guards are held to that. Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this, and the
// program gives back a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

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

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain. A file that can't be read is empty
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

// The file's lines that are code: a line whose first word is a comment is left out, and so is what follows a // on a line
static std::vector<std::string> CodeLines(std::string const &text)
{
	std::vector<std::string> lines;
	std::stringstream all(text);
	std::string line;

	while (std::getline(all, line))
	{
		std::string::size_type const comment = line.find("//");
		lines.push_back(comment == std::string::npos ? line : line.substr(0, comment));
	}

	return lines;
}

struct Held
{
	char const *file;
	std::vector<char const *> numbers;   // the numbers whose !(x ...) guards must ask the bits first
};

int main()
{
	std::vector<Held> const held = {
		{ "avpx/game/weather-water/card_sent_sound.h", {} },
		{ "avpx/game/weather-water/water_flow_tell.h", { "high", "lengthMm", "cellMm", "stepSeconds", "partner", "net", "standing", "drop", "slot" } },
		{ "avpx/game/weather-water/water_under_cover.h", { "limit", "pair.apart", "slot" } },
		{ "avpx/game/weather-water/water_movers.h", { "sectionTimes[i]", "t.controllerShare" } },
		{ "avpx/game/weather-water/water_glints.h", { "l.strength" } },
		{ "avpx/game/weather-water/avpx_weather_buildup.cpp", { "inZ", "inX", "v.cell", "seconds", "reach", "place.cell", "p.up", "up", "fx", "distance", "flat", "endY" } },
		{ "avpx/renderer/shared/flood_snow_draw.cpp", { "length", "s.wallHeight", "outLength", "l.footY", "l.fallSeconds", "l.drift", "flat", "endY" } },
		{ "avpx/game/weather-water/avpx_rain_roofs_level.cpp", { "lip.fallSeconds" } },
		{ "avpx/game/weather-water/water_step.h", { "depthMm", "dropMm", "head", "n.cellMm", "n.stepSeconds", "stepSeconds" } },
		{ "avpx/game/weather-water/water_corner_places.h", {} },
		{ "avpx/game/weather-water/water_floor_sheets.h", {} },
		{ "avpx/game/weather-water/water_floor_places.h", {} },
		{ "avpx/game/weather-water/water_floor_walls.h", {} },
		{ "avpx/game/weather-water/water_pairs.h", {} },
		{ "avpx/game/weather-water/water_reach.h", {} },
		{ "avpx/game/weather-water/water_field_handover.h", {} },
		{ "avpx/game/weather-water/water_cover_area.h", {} },
		{ "avpx/game/weather-water/rock_bodies.h", {} },
		{ "avpx/game/weather-water/water_film.h", { "flowMm2", "fallMm", "roughness", "speedCapMms", "hasWall", "cellMm", "stepSeconds" } },
		{ "avpx/game/weather-water/water_faces.h", { "leans", "angle", "length", "share" } },
	};

	// (a name, a member or a place in a list: x, a.b, floorY[s])
	std::regex const selfCompare("\\b([A-Za-z_][A-Za-z0-9_.]*(\\[[^\\]]*\\])*) (==|!=) \\1(?![A-Za-z0-9_.\\[])");
	std::regex const asked("\\b(std::)?(isnan|isfinite|isinf|_isnan|_finite)\\s*\\(");
	std::regex const writesNone("\\bNAN\\b|\\bnanf?\\s*\\(|quiet_NaN\\s*\\(|signaling_NaN\\s*\\(");
	std::regex const sizeGuard("!\\((std::)?fabsf?\\(([A-Za-z_][A-Za-z0-9_.]*)\\) [<>]=? ");

	for (Held const &h : held)
	{
		std::string const text = ReadSourceFile(h.file);
		std::vector<std::string> const lines = CodeLines(text);
		int selfCompares = 0, askedLibrary = 0, unguarded = 0, nonesWritten = 0;
		std::string first;

		for (size_t n = 0; n < lines.size(); n++)
		{
			std::string const &line = lines[n];
			bool const bad = std::regex_search(line, selfCompare) || std::regex_search(line, asked) || std::regex_search(line, writesNone);

			selfCompares += std::regex_search(line, selfCompare) ? 1 : 0;
			askedLibrary += std::regex_search(line, asked) ? 1 : 0;
			nonesWritten += std::regex_search(line, writesNone) ? 1 : 0;
			first = (bad && first.empty()) ? std::to_string(n + 1) : first;

			// a size held to a bound: the number itself is asked first
			for (std::sregex_iterator it(line.begin(), line.end(), sizeGuard), end; it != end; ++it)
			{
				std::string const number = (*it)[2].str();
				std::string const before = line.substr(0, (size_t)it->position());
				bool const bits = before.find("IsNaN(" + number + ")") != std::string::npos || before.find("IsRealNumber(" + number + ")") != std::string::npos;

				unguarded += bits ? 0 : 1;
				first = (!bits && first.empty()) ? std::to_string(n + 1) : first;
			}

			for (char const *number : h.numbers)
			{
				std::string const guard = std::string("!(") + number + " ";
				std::string::size_type const at = line.find(guard);

				if (at == std::string::npos || at + guard.size() >= line.size() || (line[at + guard.size()] != '<' && line[at + guard.size()] != '>'))
				{
					continue;
				}

				std::string const before = line.substr(0, at);
				bool const bits = before.find(std::string("IsNaN(") + number + ")") != std::string::npos || before.find(std::string("IsRealNumber(") + number + ")") != std::string::npos;

				unguarded += bits ? 0 : 1;
				first = (!bits && first.empty()) ? std::to_string(n + 1) : first;
			}
		}

		Check(!text.empty() && selfCompares == 0 && askedLibrary == 0 && unguarded == 0 && nonesWritten == 0, std::string(h.file) + ": " + std::to_string(selfCompares) + " numbers compared with themselves, "
			+ std::to_string(askedLibrary) + " asks of isnan or isfinite, " + std::to_string(unguarded) + " guards that do not ask the bits first, " + std::to_string(nonesWritten) + " nones written" + (first.empty() ? std::string("") : " (the first on line " + first + ")"));
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
