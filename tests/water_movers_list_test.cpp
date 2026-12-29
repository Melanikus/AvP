// The test for avpx/game/weather-water/water_movers_list.h: THE MOVERS' FACES IN THE WORLD, the sums each frame's faces are placed by. What must hold: a morph's
// frame pair and blend are the game's (the frame's whole 65536ths and its low 16 bits), held to the header's frames at both ends; a morph's corner is the
// game's blend (the first shape's at 0, the second's whole at 0xffff, rounded down between), and still right past the game's 32-bit sum; a face is placed
// and turned as the game places a still object's corners, and blended for a morph; a face with a corner number past its points, too few corners, no end
// within its record or a corner past the world is left out by its reason; and what kind a face is follows the foot's and the top's own rule. Written
// 2026-12-29 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <cmath>
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

#include "water_movers_list.h"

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

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain. A file that can't be read is empty, and the checks on it fail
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

static bool Has(std::string const &text, char const *line)
{
	return text.find(line) != std::string::npos;
}

// the text of a function of a source, from its first line to its closing brace at the line's start (empty when it isn't there)
static std::string FunctionOf(std::string const &text, char const *firstLine)
{
	size_t const start = text.find(firstLine);
	size_t const end = start == std::string::npos ? std::string::npos : text.find("\n}\n", start);

	return end == std::string::npos ? std::string() : text.substr(start, end - start);
}

// whether a quad's corners lie round a middle (their mean) at (x, z), and span x0..x1, z0..z1 (in any order round it)
static bool CentreIs(const AvPxMoverQuad &q, double x, double z)
{
	return fabs(0.25 * (q.x[0] + q.x[1] + q.x[2] + q.x[3]) - x) < 1e-6 && fabs(0.25 * (q.z[0] + q.z[1] + q.z[2] + q.z[3]) - z) < 1e-6;
}

static bool SpanIs(const AvPxMoverQuad &q, double x0, double x1, double z0, double z1)
{
	double lowX = q.x[0], highX = q.x[0], lowZ = q.z[0], highZ = q.z[0];

	for (int i = 1; i < 4; i++)
	{
		lowX = q.x[i] < lowX ? q.x[i] : lowX;
		highX = q.x[i] > highX ? q.x[i] : highX;
		lowZ = q.z[i] < lowZ ? q.z[i] : lowZ;
		highZ = q.z[i] > highZ ? q.z[i] : highZ;
	}

	return fabs(lowX - x0) < 1e-6 && fabs(highX - x1) < 1e-6 && fabs(lowZ - z0) < 1e-6 && fabs(highZ - z1) < 1e-6;
}

// a face of four corners from its x, y, z
static AvPxMoverFace FaceOf(double const x[4], double const y[4], double const z[4])
{
	AvPxMoverFace face;

	face.corners = 4;

	for (int i = 0; i < 4; i++)
	{
		face.x[i] = x[i];
		face.y[i] = y[i];
		face.z[i] = z[i];
	}

	return face;
}

int main()
{
	printf("the morph's frame pair and blend now are the game's, held to its frames\n");
	{
		int pair = -1, blend = -1;

		AvPxMovers_MorphNow(0, 3, &pair, &blend);
		Check(pair == 0 && blend == 0, "frame 0: the first pair, its first shape");
		AvPxMovers_MorphNow(0x18000, 3, &pair, &blend);
		Check(pair == 1 && blend == 0x8000, "frame 1.5: the second pair, half way (the whole 65536ths and the low 16 bits, as GetMorphDisplay takes them)");
		AvPxMovers_MorphNow(0x2ffff, 3, &pair, &blend);
		Check(pair == 2 && blend == 0xffff, "the last frame of the last pair");
		AvPxMovers_MorphNow(0x30000, 3, &pair, &blend);
		Check(pair == 2 && blend == 0xffff, "a frame past the header's frames: the last pair, wholly its second shape");
		AvPxMovers_MorphNow(-5, 3, &pair, &blend);
		Check(pair == 0 && blend == 0, "a frame under 0: the first pair, its first shape");
		AvPxMovers_MorphNow(0x18000, 0, &pair, &blend);
		Check(pair == 0 && blend == 0, "a header with no frames: the first pair, unblended");
	}

	printf("a morph's corner now is the game's blend, worked in 64 bits\n");
	{
		Check(AvPxMovers_MorphNumber(100, 900, 0) == 100 && AvPxMovers_MorphNumber(100, 900, 0xffff) == 900, "the first shape's at 0, the second's whole at 0xffff, as the game takes them");
		Check(AvPxMovers_MorphNumber(0, 1000, 0x8000) == 500 && AvPxMovers_MorphNumber(1000, 0, 0x8000) == 500, "half way, either way");
		Check(AvPxMovers_MorphNumber(0, -1, 0x8000) == -1 && AvPxMovers_MorphNumber(0, 3, 0x8000) == 1, "rounded down, as the game's shift rounds: -0.5 to -1, 1.5 to 1");
		Check(AvPxMovers_MorphNumber(0, 100000, 0x8000) == 50000, "a difference past 32768, where the game's own 32-bit sum goes wrong: still half way");
		Check(AvPxMovers_MorphNumber(7, 7, 0x1234) == 7, "two equal numbers stay as they are");
	}

	// a square face, its four points and its corner numbers ended by -1 in a record of five
	int const points[12] = { 0, 0, 0, 1000, 0, 0, 1000, 0, 1000, 0, 0, 1000 };
	int const corners[5] = { 0, 1, 2, 3, -1 };
	AlienWaysXYZ const here = { 100, 200, 300 };

	printf("a face is placed and turned as the game places a still object's corners\n");
	{
		AvPxMoverFace face;

		Check(AvPxMovers_FaceInTheWorld(corners, 5, points, nullptr, 0, 4, nullptr, here, &face) == kAvPxMoverKept && face.corners == 4,
			"a square face, not turned: kept, with its four corners");
		Check(face.x[1] == 1100.0 && face.y[1] == 200.0 && face.z[1] == 300.0 && face.x[2] == 1100.0 && face.z[2] == 1300.0, "each corner moved to the place");

		// a quarter turn about the up axis, in the game's own order and 65536ths: x' = m31 z, z' = m13 x
		AlienWaysTurn const quarter = { 0, 0, -65536, 0, 65536, 0, 65536, 0, 0 };

		Check(AvPxMovers_FaceInTheWorld(corners, 5, points, nullptr, 0, 4, &quarter, here, &face) == kAvPxMoverKept && face.x[1] == 100.0 && face.z[1] == -700.0
			&& face.x[3] == 1100.0 && face.z[3] == 300.0, "turned a quarter, then placed: (1000, 0, 0) lands at (0, 0, -1000) from the place, (0, 0, 1000) at (1000, 0, 0)");

		int const shut[12] = { 0, 0, 0, 1000, 0, 0, 1000, 2000, 1000, 0, 2000, 1000 };

		Check(AvPxMovers_FaceInTheWorld(corners, 5, points, shut, 0x8000, 4, nullptr, here, &face) == kAvPxMoverKept && face.y[0] == 200.0 && face.y[2] == 1200.0
			&& face.y[3] == 1200.0, "a morph half way: the corners that move are half way between the two shapes, the others where they were");
		Check(AvPxMovers_FaceInTheWorld(corners, 5, points, shut, 0xffff, 4, nullptr, here, &face) == kAvPxMoverKept && face.y[2] == 2200.0, "and at the end, wholly the second shape");
	}

	printf("a face that cannot be read is left out, by its reason\n");
	{
		AvPxMoverFace face;
		int const outside[5] = { 0, 1, 7, -1, -1 };
		int const noEnd[5] = { 0, 1, 2, 3, 0 };
		int const two[5] = { 0, 1, -1, -1, -1 };
		AlienWaysXYZ const atTheEdge = { kAlienWaysMostCoordinate - 10, 0, 0 };

		Check(AvPxMovers_FaceInTheWorld(outside, 5, points, nullptr, 0, 4, nullptr, here, &face) == kAvPxMoverCornerNumberOutside, "a corner number past its shape's points");
		Check(AvPxMovers_FaceInTheWorld(noEnd, 5, points, nullptr, 0, 4, nullptr, here, &face) == kAvPxMoverNoEnd, "no end within its record of five");
		Check(AvPxMovers_FaceInTheWorld(two, 5, points, nullptr, 0, 4, nullptr, here, &face) == kAvPxMoverTooFewCorners, "two corners");
		Check(AvPxMovers_FaceInTheWorld(corners, 5, points, nullptr, 0, 4, nullptr, atTheEdge, &face) == kAvPxMoverPastTheWorld, "a corner that lands past the world's range");
		Check(AvPxMovers_FaceInTheWorld(nullptr, 5, points, nullptr, 0, 4, nullptr, here, &face) != kAvPxMoverKept
			&& AvPxMovers_FaceInTheWorld(corners, 5, nullptr, nullptr, 0, 4, nullptr, here, &face) != kAvPxMoverKept
			&& AvPxMovers_FaceInTheWorld(corners, 5, points, nullptr, 0, 0, nullptr, here, &face) != kAvPxMoverKept, "no corner numbers, no points, or a shape of no points: not kept");
	}

	printf("what kind a face is follows the foot's and the top's own rule\n");
	{
		double const wallX[4] = { 0.0, 1000.0, 1000.0, 0.0 }, wallY[4] = { 0.0, 0.0, -2000.0, -2000.0 }, wallZ[4] = { 0.0, 0.0, 0.0, 0.0 };
		double const floorX[4] = { 0.0, 1000.0, 1000.0, 0.0 }, floorY[4] = { 0.0, 0.0, 0.0, 0.0 }, floorZ[4] = { 0.0, 0.0, 1000.0, 1000.0 };
		double const backX[4] = { 0.0, 0.0, 1000.0, 1000.0 }, backZ[4] = { 0.0, 1000.0, 1000.0, 0.0 };
		double const leanZ[4] = { 0.0, 0.0, 300.0, 300.0 };   // leaning 8.5 degrees off upright
		double const lineX[4] = { 0.0, 500.0, 1000.0, 1500.0 };
		AvPxMoverFoot foot;

		Check(AvPxMovers_KindOf(FaceOf(wallX, wallY, wallZ)) == kAvPxMoverFaceUpright, "a wall is upright");
		Check(AvPxMovers_KindOf(FaceOf(floorX, floorY, floorZ)) == kAvPxMoverFaceLying && AvPxMovers_KindOf(FaceOf(backX, floorY, backZ)) == kAvPxMoverFaceLying,
			"a floor lies, whichever way its corners wind");
		Check(AvPxMovers_KindOf(FaceOf(wallX, wallY, leanZ)) == kAvPxMoverFaceLying, "a face leaning past the upright share lies (the top's)");
		Check(AvPxMovers_KindOf(FaceOf(lineX, floorY, wallZ)) == kAvPxMoverFaceNone, "four corners on one line: no area, no kind");
		Check(AvPxMovers_FootOf(wallX, wallY, wallZ, 4, &foot) && !AvPxMovers_FootOf(floorX, floorY, floorZ, 4, &foot) && !AvPxMovers_FootOf(wallX, wallY, leanZ, 4, &foot),
			"an upright face has a foot, and a lying one has none: the kinds are the foot's own");
	}

	printf("the game half lists the movers at a level's start and places them each frame\n");
	{
		std::string const game = ReadSourceFile("avpx/game/main/game.cpp");
		std::string const half = ReadSourceFile("avpx/game/weather-water/water_movers_list.cpp");
		std::string const doors = ReadSourceFile("avpx/game/weather-water/avpx_rain_doors.cpp");
		std::string const list = FunctionOf(half, "void AvPxMovers_List()");
		std::string const place = FunctionOf(half, "static void PlaceAll(std::string *each)");

		Check(Has(game, "\tAvPxBuildUp_Make();\n\t// the water's movers") && Has(game, "\tAvPxMovers_List();\n")
			&& Has(game, "AvPxBuildUp_Step((double)NormalFrameTime / (double)ONE_FIXED);\n\t\t// and the movers' faces") && Has(game, "\t\tAvPxMovers_Place();\n\t}\n"),
			"SOURCE: listed at the level's start after the build-up, and placed in each frame of the game with the build-up's step (never in the menus)");
		Check(Has(half, "object->I_SBtype != I_BehaviourTrackObject || !object->DynPtr || object->shapeIndex < 0") && Has(place, "TurnOf(object->DynPtr->OrientMat)")
			&& Has(place, "object->DynPtr->Position.vx"), "SOURCE: a track object is its shape at its dynamics' place and turn, read each frame from the live strategy blocks");
		Check(Has(list, "AvPxRainDoors_MovingPolygonsOf(m, &open, &shut, &door.moving)") && Has(place, "AvPxRainDoors_ShapeNowOf(door.module, &shape1, &shape2, &blend, &x, &y, &z)")
			&& Has(place, "first->numpoints != door.points") && Has(FunctionOf(doors, "bool AvPxRainDoors_ShapeNowOf("), "AvPxMovers_MorphNow(morph->ObMorphCurrFrame, header->mph_numframes, &pair, &mix);"),
			"SOURCE: a morph door is its moving faces at its shape now (its frame held to its header), read anew by its module's number, its shapes checked each frame");
		Check(Has(list, "> kAlienWaysMostListed") && Has(list, "feet.reserve(faces);") && Has(list, "tops.reserve(faces);") && Has(half, "if (feet.size() + tops.size() >= facesListed)"),
			"SOURCE: the faces stop at the most a level's listing takes, the lists are sized from the count, and a frame never fills past it");
		Check(Has(list, "\tAvPxMovers_LetGo();\n") && Has(list, "LogString(\"AvPx movers: \""), "SOURCE: each level's start lets the last level's lists go first, and says its counts in one line");
		// (this test does not link the game half, so the lists' two readers are checked as written: declared in the header, defined in the game half)
		Check(Has(half, "const std::vector<AvPxMoverFoot> &AvPxMovers_Feet()\n{\n\treturn feet;\n}") && Has(half, "const std::vector<AvPxMoverFace> &AvPxMovers_Tops()\n{\n\treturn tops;\n}"),
			"SOURCE: the frame's two lists have their readers defined, as the header declares them, for the card to read");
	}

	printf("the movers' ground: what is ground, and its quads at least a cell wide\n");
	{
		// a door standing on a floor at y 0 (y down), under a roof at y -3000; a crown 5 m up over open ground; a door lifted 1 m off its sill
		Check(AvPxMovers_IsGround(0.0, 0.0, true, -3000.0) && AvPxMovers_IsGround(300.0, 0.0, true, -3000.0) && AvPxMovers_IsGround(-400.0, 0.0, false, 0.0),
			"a face standing on its floor (or sunk a little into it, or a little over it) under its cover, or under the sky, is ground");
		Check(!AvPxMovers_IsGround(-5000.0, 0.0, false, 0.0) && !AvPxMovers_IsGround(-1000.0, 0.0, true, -3000.0), "a crown 5 m over open ground, and a door lifted 1 m off its sill, are not");
		Check(!AvPxMovers_IsGround(-100.0, 0.0, true, -50.0), "a face over the cover (above the next floor up) is not ground under it");
		Check(!AvPxMovers_IsGround(std::nan(""), 0.0, false, 0.0) && !AvPxMovers_IsGround(0.0, std::nan(""), false, 0.0), "a number that is no number: not ground");

		AvPxMoverFoot foot;
		AvPxMoverQuad band;

		foot.x0 = 0.0; foot.z0 = 0.0; foot.x1 = 4000.0; foot.z1 = 0.0; foot.top = -2500.0; foot.bottom = 0.0;
		Check(AvPxMovers_FootAsQuad(foot, 1000.0, &band) && band.x[0] == -500.0 && band.z[0] == 500.0 && band.x[1] == 4500.0 && band.z[1] == 500.0 && band.x[2] == 4500.0
			&& band.z[2] == -500.0 && band.x[3] == -500.0 && band.z[3] == -500.0 && band.y[0] == -2500.0 && band.y[3] == -2500.0,
			"an upright foot 4 m long: a band one cell wide (half a cell each side, its ends half a cell longer), flat at its top");
		foot.x1 = 0.0;
		Check(!AvPxMovers_FootAsQuad(foot, 1000.0, &band) && !AvPxMovers_BandOf(0.0, 0.0, 100.0, 0.0, 0.0, 0.0, &band), "a foot of no length seen from above, or a cell not over 0: no band");

		// a sloped panel 4 m along x, leaning 2 m across z from its foot (y 0) to its crest (y -2500): wider than a cell, so its own corners at their own heights
		double const wideX[4] = { 0.0, 4000.0, 4000.0, 0.0 }, wideY[4] = { 0.0, 0.0, -2500.0, -2500.0 }, wideZ[4] = { 0.0, 0.0, 2000.0, 2000.0 };
		AvPxMoverQuad quads[4];

		Check(AvPxMovers_FaceAsQuads(FaceOf(wideX, wideY, wideZ), 1000.0, quads) == 2 && quads[0].y[0] == 0.0 && quads[0].y[2] == -2500.0 && quads[0].z[2] == 2000.0,
			"a sloped panel wider than a cell seen from above: its own corners, each at its own height (the water climbs the slope), and its crest");
		Check(quads[1].y[0] == -2500.0 && quads[1].y[1] == -2500.0 && quads[1].y[2] == -2500.0 && quads[1].y[3] == -2500.0 && CentreIs(quads[1], 2000.0, 2000.0)
			&& SpanIs(quads[1], -500.0, 4500.0, 1500.0, 2500.0),
			"ITS CREST: a band a cell wide along its highest edge (z 2000, x 0 to 4000), flat at the crest: ground where the cell middles miss it");

		double const levelY[4] = { -800.0, -800.0, -800.0, -800.0 };

		Check(AvPxMovers_FaceAsQuads(FaceOf(wideX, levelY, wideZ), 1000.0, quads) == 1, "a level face: its own corners only, no crest band (a band would add a lip round a platform)");

		// the same panel leaning only 300 mm across: narrower than a cell, so a band along its long axis at its crest
		double const thinZ[4] = { 0.0, 0.0, 300.0, 300.0 };

		Check(AvPxMovers_FaceAsQuads(FaceOf(wideX, wideY, thinZ), 1000.0, quads) == 1 && quads[0].y[0] == -2500.0 && quads[0].y[2] == -2500.0
			&& fabs(hypot(quads[0].x[0] - quads[0].x[3], quads[0].z[0] - quads[0].z[3]) - 1000.0) < 1e-6,
			"a steep panel narrower than a cell: a band a cell wide (measured across it) along its long axis, flat at its crest (no cell's middle falls between its edges)");

		AvPxMoverFace eight;

		eight.corners = 8;

		for (int i = 0; i < 8; i++)
		{
			eight.x[i] = 3000.0 * cos(i * 0.785398);
			eight.z[i] = 3000.0 * sin(i * 0.785398);
			eight.y[i] = -100.0 * i;
		}

		Check(AvPxMovers_FaceAsQuads(eight, 1000.0, quads) == 4 && quads[2].y[3] == -700.0 && quads[1].y[0] == 0.0 && quads[3].y[0] == -700.0 && quads[3].y[2] == -700.0
			&& CentreIs(quads[3], 0.5 * (eight.x[7] + eight.x[6]), 0.5 * (eight.z[7] + eight.z[6])),
			"a face of eight corners: three quads fanned from its first corner, and a crest band from its highest corner (the eighth) toward its higher neighbour");
		AvPxMoverFace triangle;

		triangle.corners = 3;
		triangle.x[0] = 0.0; triangle.y[0] = 0.0; triangle.z[0] = 0.0;
		triangle.x[1] = 4000.0; triangle.y[1] = -100.0; triangle.z[1] = 0.0;
		triangle.x[2] = 0.0; triangle.y[2] = -200.0; triangle.z[2] = 4000.0;
		Check(AvPxMovers_FaceAsQuads(triangle, 1000.0, quads) == 2 && quads[0].y[3] == quads[0].y[2] && quads[0].x[3] == 0.0 && quads[0].z[3] == 4000.0 && quads[1].y[0] == -200.0
			&& CentreIs(quads[1], 2000.0, 2000.0), "a sloped triangle wider than a cell: one quad, its last corner repeated, and its crest from its highest corner toward the higher neighbour");
		eight.corners = 3;
		Check(AvPxMovers_FaceAsQuads(eight, 1000.0, quads) == 1 && quads[0].y[0] == -200.0 && quads[0].y[3] == -200.0, "a triangle narrower than a cell (878 mm across its long axis): one band, flat at its highest corner");
		eight.y[1] = std::nan("");
		Check(AvPxMovers_FaceAsQuads(eight, 1000.0, quads) == 0, "a corner that is no number: no quad");
		eight.y[1] = 0.0;
		eight.x[2] = 3.0e9;
		Check(AvPxMovers_FaceAsQuads(eight, 1000.0, quads) == 0 && !AvPxMovers_BandOf(0.0, 0.0, 3.0e9, 0.0, 0.0, 1000.0, &band), "a corner past the world's range: no quad, no band");

		std::string const half = ReadSourceFile("avpx/game/weather-water/water_movers_list.cpp");
		std::string const buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");

		Check(Has(FunctionOf(half, "static void PlaceAll(std::string *each)"), "\tMakeQuads();") && Has(half, "AvPxBuildUp_FloorAndCoverAt(x, lowest, z, kAvPxMoverGroundFoot, &floorY, &hasCover, &coverY) && AvPxMovers_IsGround(lowest, floorY, hasCover, coverY)")
			&& Has(half, "const std::vector<AvPxMoverQuad> &AvPxMovers_Quads()\n{\n\treturn quads;\n}") && Has(half, "quads.reserve(4 * faces);"),
			"SOURCE: each frame the ground is made from the frame's feet and lying faces, each tested on the floor and the cover under it, into a list sized at the start");
		Check(Has(FunctionOf(buildUp, "bool AvPxBuildUp_FloorAndCoverAt("), "AvPxBuildUp_FloorSheets(&sheets, &has, &sheetY, &sky)"), "SOURCE: the floor and the cover are read from every sheet's floors of the cell");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
