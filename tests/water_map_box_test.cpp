// The test for the map over its floors (avpx/game/weather-water/water_map_side.h AvPxMap_OverTheFloors, taken by water_map.cpp with the wider maps' word). What must
// hold: the box is the floor faces' cells with a cell's margin on each side; a wall face within one cell of the floors grows it, taken whole, and one farther away
// does not; the box is held to today's map, so no cell before its first or past its last is asked for; a place before the map's origin is in a cell under 0
// (rounded down, never toward 0); floors wholly outside today's map, an empty box or a cell under 1 give none; and the cells are today's, so the map made over them
// keeps every cell's place in the world. From the game's text: the box is taken only with the word, in the map's making, before anything of the map's size is
// made or planned, its origin moved by whole cells; and the build-up checks the walls it lists against the map's picture. Written 2026-12-28 for the AvP port.
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "water_map_side.h"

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

// a file of the repository as text, its line ends without the \r (the rows that read the game's own text)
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

static AvPxFaceBox Box(long long lowX, long long lowZ, long long highX, long long highZ)
{
	AvPxFaceBox b;

	b.lowX = lowX;
	b.lowZ = lowZ;
	b.highX = highX;
	b.highZ = highZ;
	return b;
}

static bool Is(AvPxMapCells const &c, long long x0, long long z0, long long x1, long long z1)
{
	return c.x0 == x0 && c.z0 == z0 && c.x1 == x1 && c.z1 == z1;
}

static std::string Said(AvPxMapCells const &c)
{
	return std::to_string(c.x0) + "," + std::to_string(c.z0) + " to " + std::to_string(c.x1) + "," + std::to_string(c.z1);
}

// a function's body in a file: from its line to the first line that is only "}"
static std::string BodyOf(std::string const &text, std::string const &head)
{
	size_t const at = text.find(head);
	size_t const end = at == std::string::npos ? std::string::npos : text.find("\n}", at);

	return end == std::string::npos ? std::string() : text.substr(at, end - at);
}

static bool Before(std::string const &text, std::string const &first, std::string const &second)
{
	size_t const a = text.find(first), b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

int main()
{
	printf("water_map_box_test: the map over its floors\n");

	std::vector<AvPxFaceBox> const none;
	long long walls = -1;

	// a map of 100 x 100 cells of 1000 from the origin 0,0; floors over cells 10 to 20 across and 30 to 40 along
	{
		AvPxMapCells const c = AvPxMap_OverTheFloors(Box(10000, 30000, 20999, 40999), none, 0, 0, 1000, 100, 100, &walls);

		Check(Is(c, 9, 29, 21, 41) && walls == 0, "the floors' cells with a cell's margin on each side (" + Said(c) + ")");
	}

	{
		std::vector<AvPxFaceBox> const near = { Box(21500, 32000, 26000, 33000) }, far = { Box(22001, 32000, 26000, 33000) };
		AvPxMapCells const grown = AvPxMap_OverTheFloors(Box(10000, 30000, 20999, 40999), near, 0, 0, 1000, 100, 100, &walls);

		Check(Is(grown, 9, 29, 27, 41) && walls == 1, "a wall within a cell of the floors is taken whole: the box reaches its far end (" + Said(grown) + ")");

		AvPxMapCells const kept = AvPxMap_OverTheFloors(Box(10000, 30000, 20999, 40999), far, 0, 0, 1000, 100, 100, &walls);

		Check(Is(kept, 9, 29, 21, 41) && walls == 0, "one farther than a cell is not (" + Said(kept) + ")");
	}

	{
		AvPxMapCells const low = AvPxMap_OverTheFloors(Box(0, 0, 500, 500), none, 0, 0, 1000, 100, 100, &walls);
		AvPxMapCells const high = AvPxMap_OverTheFloors(Box(99000, 99000, 99999, 120000), none, 0, 0, 1000, 100, 100, &walls);

		Check(Is(low, 0, 0, 1, 1) && Is(high, 98, 98, 99, 99), "held to today's map: no cell before its first or past its last (" + Said(low) + "; " + Said(high) + ")");
	}

	{
		// the origin at -5000: a place at -5001 is in cell -1, so the margin is held at 0; one at -4001 is in cell 0
		AvPxMapCells const before = AvPxMap_OverTheFloors(Box(-5001, -4001, -3000, -3000), none, -5000, -5000, 1000, 50, 50, &walls);

		Check(Is(before, 0, 0, 3, 3), "a place before the origin is in a cell under 0, rounded down (" + Said(before) + ")");
	}

	{
		AvPxMapCells const outside = AvPxMap_OverTheFloors(Box(500000, 500000, 600000, 600000), none, 0, 0, 1000, 100, 100, &walls);
		AvPxMapCells const empty = AvPxMap_OverTheFloors(Box(20000, 20000, 10000, 10000), none, 0, 0, 1000, 100, 100, &walls);
		AvPxMapCells const noCell = AvPxMap_OverTheFloors(Box(10000, 10000, 20000, 20000), none, 0, 0, 0, 100, 100, &walls);
		AvPxMapCells const noMap = AvPxMap_OverTheFloors(Box(10000, 10000, 20000, 20000), none, 0, 0, 1000, 0, 100, &walls);

		Check(outside.x1 < outside.x0 && empty.x1 < empty.x0 && noCell.x1 < noCell.x0 && noMap.x1 < noMap.x0,
			"floors wholly outside today's map, an empty box, a cell under 1 or no map: none");
	}

	{
		// a stock level's numbers: a map of 665 x 819 cells of 4000 from -1,300,000, -1,700,000, floors over a small part of it
		long long const cell = 4000, originX = -1300000, originZ = -1700000;
		AvPxMapCells const c = AvPxMap_OverTheFloors(Box(-1000123, -900456, -600789, 500000), none, originX, originZ, cell, 665, 819, &walls);
		long long const newOriginX = originX + c.x0 * cell, newOriginZ = originZ + c.z0 * cell;

		Check(c.x1 >= c.x0 && (newOriginX - originX) % cell == 0 && (newOriginZ - originZ) % cell == 0 && newOriginX <= -1000123 && newOriginZ <= -900456
			&& newOriginX + (c.x1 - c.x0 + 1) * cell > -600789 && newOriginZ + (c.z1 - c.z0 + 1) * cell > 500000,
			"today's grid: the origin moves by whole cells, and the box covers every floor corner (" + Said(c) + ")");
	}

	// FROM THE GAME'S OWN TEXT
	{
		std::string const map = ReadSourceFile("avpx/game/weather-water/water_map.cpp"), buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");
		std::string const make = BodyOf(map, "bool WaterMap::MakeTheMap(");

		Check(!map.empty() && !buildUp.empty() && !make.empty(), "the files are read");
		Check(Before(make, "if (AvPxMapWide_Asked())", "AvPxMap_OverTheFloors(") && Before(make, "AvPxMap_OverTheFloors(", "AvPxMap_PlanMemory(")
			&& Before(make, "AvPxMap_OverTheFloors(", "m.groundY.assign(cells"), "the box is taken with the word only, before the map's memory is planned or its lists made");
		Check(make.find("originX += over.x0 * cell;") != std::string::npos && make.find("originZ += over.z0 * cell;") != std::string::npos, "its origin moves by whole cells");
		Check(Before(buildUp, "if (AvPxMapWide_Asked())\n\t{\n\t\tlong long off = 0;", "walls with a corner off the map's picture"),
			"with the word the build-up checks its walls against the map's picture, and says how many lie off it");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
