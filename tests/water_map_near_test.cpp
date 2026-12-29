// The test for avpx/game/weather-water/water_map_near.h: THE FACES NEAR EACH CELL OF THE WATER'S MAP, COUNTED BEFORE ANY IS PUT. What must hold, against hostile
// faces (a level's faces are outside input): a face over the whole map covers every cell, and a thousand of them pass the most, so the map is refused; the
// running count is held at one past the most, so no number of faces can overflow it; corners as far out as an int goes are taken in 64 bits and held to the
// map; a face outside the map, an empty box or a cell under 1 covers none; a place before the origin is in a cell under 0, rounded down. From the game's
// text: Bucket counts every face before it makes any list, makes each cell's list its own size before it fills it, and MakeTheMap refuses the map whole when
// the count is past the most, before anything else of it is made. Written 2026-12-28 for the AvP port. tests/build.ps1 compiles this, and the program gives back
// a non-zero result if any check failed. It runs none of the game.

#include <limits.h>
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

#include "water_map_near.h"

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

// a function's body in a file: from its line to the first line that is only a closing brace at its own depth
static std::string BodyOf(std::string const &text, std::string const &head, std::string const &end)
{
	size_t const at = text.find(head);
	size_t const to = at == std::string::npos ? std::string::npos : text.find(end, at);

	return to == std::string::npos ? std::string() : text.substr(at, to - at);
}

static bool Before(std::string const &text, std::string const &first, std::string const &second)
{
	size_t const a = text.find(first), b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

int main()
{
	printf("water_map_near_test: the faces near each cell, counted before any is put\n");

	long long x0 = 0, x1 = 0, z0 = 0, z1 = 0;

	Check(kAvPxMapMostNearEntries == 33554432ll && kAvPxMapMostNearEntries * 4 == 128ll * 1024 * 1024, "the most: 2^25 numbers, 128 MiB of them");

	// a map of 512 x 512 cells of 1000 from 0,0
	{
		long long const whole = AvPxMapNear_Cells(-50000, 600000, -50000, 600000, 0, 0, 1000, 512, 512, &x0, &x1, &z0, &z1);

		Check(whole == 262144 && x0 == 0 && x1 == 511 && z0 == 0 && z1 == 511, "a face over the whole map covers every one of its 262,144 cells");

		long long count = 0;
		int faces = 0;

		for (; faces < 1000 && AvPxMapNear_Fits(count); faces++)
		{
			count = AvPxMapNear_Add(count, whole);
		}

		Check(!AvPxMapNear_Fits(count) && count == kAvPxMapMostNearEntries + 1 && faces == 129, "a thousand such faces pass the most at the 129th: the map is refused, the count held at one past it");

		long long held = 0;

		for (int f = 0; f < 200000; f++)
		{
			held = AvPxMapNear_Add(held, 1ll << 21);
		}

		Check(held == kAvPxMapMostNearEntries + 1, "200,000 faces of 2^21 cells each: the count stays at one past the most, never overflowing");
		Check(AvPxMapNear_Fits(kAvPxMapMostNearEntries) && !AvPxMapNear_Fits(kAvPxMapMostNearEntries + 1) && !AvPxMapNear_Fits(-1), "the most itself fits, one more does not, nor a count under 0");
	}

	{
		// corners as far out as an int goes, the origin at the other end: taken in 64 bits, held to the map
		long long const far = AvPxMapNear_Cells(INT_MIN, INT_MAX, INT_MIN, INT_MAX, INT_MAX - 512000ll, INT_MIN + 1ll, 1000, 512, 512, &x0, &x1, &z0, &z1);

		Check(far == 262144 && x0 == 0 && x1 == 511 && z0 == 0 && z1 == 511, "corners at the ends of an int, the origin at the other end: no overflow, every cell");
	}

	{
		Check(AvPxMapNear_Cells(600000, 700000, 0, 1000, 0, 0, 1000, 512, 512, &x0, &x1, &z0, &z1) == 0, "a face wholly past the map covers none");
		Check(AvPxMapNear_Cells(5000, 1000, 0, 1000, 0, 0, 1000, 512, 512, &x0, &x1, &z0, &z1) == 0, "an empty box covers none");
		Check(AvPxMapNear_Cells(0, 1000, 0, 1000, 0, 0, 0, 512, 512, &x0, &x1, &z0, &z1) == 0 && AvPxMapNear_Cells(0, 1000, 0, 1000, 0, 0, 1000, 0, 512, &x0, &x1, &z0, &z1) == 0,
			"a cell under 1, or a map of no cells: none");
	}

	{
		// the origin at -5000: a corner at -5001 is in cell -1 (held to 0), one at -4001 in cell 0, one at -4000 in cell 1
		Check(AvPxMapNear_Side(-5001, -4001, -5000, 1000, 10, &x0, &x1) && x0 == 0 && x1 == 0 && AvPxMapNear_Side(-4000, -4000, -5000, 1000, 10, &x0, &x1) && x0 == 1 && x1 == 1,
			"a place before the origin is in a cell under 0, rounded down; one cell on, the next");
		Check(!AvPxMapNear_Side(-7000, -5001, -5000, 1000, 10, &x0, &x1), "a box wholly before the origin covers none");
	}

	// FROM THE GAME'S OWN TEXT
	{
		std::string const map = ReadSourceFile("avpx/game/weather-water/water_map.cpp");
		std::string const bucket = BodyOf(map, "\tbool Bucket(", "\n\t}\n");
		std::string const make = BodyOf(map, "bool WaterMap::MakeTheMap(", "\n}\n");

		Check(!map.empty() && !bucket.empty() && !make.empty(), "the files are read");
		Check(Before(bucket, "AvPxMapNear_Add(", "buckets->assign(cells") && Before(bucket, "if (!AvPxMapNear_Fits(*count))", "buckets->assign(cells"),
			"Bucket counts every face before it makes any list, and gives none past the most");
		Check(Before(bucket, ".reserve(", "push_back((int)k)"), "each cell's list is made its own size before it is filled");
		size_t const asked = make.find("if (!Bucket(polygons, m, &buckets, &nearCount))");
		size_t const refused = asked == std::string::npos ? asked : make.find("return false;", asked), tried = asked == std::string::npos ? asked : make.find("TopFaceAt(", asked);

		Check(asked != std::string::npos && refused != std::string::npos && tried != std::string::npos && refused < tried && make.find("TopFaceAt(") == tried,
			"MakeTheMap refuses the map whole past the most, before the sky's line is tried in any cell");
		Check(map.find("(int)std::floor((double)(xLow - m.originX)") == std::string::npos, "no corner's place is taken in an int any more");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
