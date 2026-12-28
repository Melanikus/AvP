// The test for avpx/game/weather-water/water_tall.h: THE TALL PICTURE, where every sheet of the water lies one under the other with an empty row between.
// What must hold: the rows of a tall picture and the first row of each sheet; which sheet a row belongs to, and that the rows between sheets belong to none; a
// place's texel and a texel's place are each other's undoing, for every place of every sheet, and no two places share a texel; a sheet's numbers laid into a
// tall picture come back out the same and leave the empty rows as they were; and numbers that are no map's, no sheet's or no place's give nothing (Tao 3: a
// level gives the map's size and a table gives a place); and a place's name on the card (its texel's row x 2048 + x) taken apart in 32-bit numbers
// gives that texel again, for every place of the largest map there can be. Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this, and the program gives back a
// non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "card_sent_sound.h"
#include "water_map_side.h"
#include "water_tall.h"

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

int main()
{
	printf("the side a map is taken with (water_map_side.h), and the names' room for it\n");
	{
		Check(kAvPxMapMostCellsAside == 2048 && kAvPxMapDefaultCellsAside == 512 && !AvPxMapWide_Asked() && AvPxMap_CellsAsideAllowed() == 512,
			"without the developer word a map is taken to 512 cells a side, as the default game always took it; the capacity is 2048");
		Check(kAvPxTallMostCellsAside == kAvPxMapMostCellsAside && kAvPxTallNameAcross == 2048 && kAvPxTallNameAcross >= kAvPxMapMostCellsAside && (kAvPxTallNameAcross & (kAvPxTallNameAcross - 1)) == 0,
			"a name counts across by 2048: a power of two, and no x of a map at the capacity reaches the next row");
		Check(AvPxTall_Fits(512, 512, 8) && !AvPxTall_Fits(513, 512, 1) && !AvPxTall_Fits(512, 513, 1), "without the word nothing past 512 a side fits the tall picture");

		AvPxMapWide_Asked() = true;
		Check(AvPxMap_CellsAsideAllowed() == 2048 && AvPxTall_Fits(2048, 1000, 1) && AvPxTall_Fits(2048, 2048, 1) && !AvPxTall_Fits(2049, 1, 1) && !AvPxTall_Fits(1, 2049, 1),
			"with the word a map is taken to 2048 cells a side, and no further");
		Check(AvPxTall_Fits(1024, 1023, 8) && !AvPxTall_Fits(1024, 1024, 8) && !AvPxTall_Fits(2048, 2048, 8) && AvPxTall_Rows(1023, 8) == 8191 && AvPxTall_Rows(1024, 8) == 0,
			"with the word, a map whose largest name would pass 2^24 is not laid out: eight sheets 1023 along is the most there (row 8190 x 2048 + 1023 = 16,774,143), 1024 along is past it");
		AvPxMapWide_Asked() = false;
		Check(AvPxMap_CellsAsideAllowed() == 512 && !AvPxTall_Fits(513, 512, 1), "and with the word let go of, 512 again");
	}

	printf("the wider maps are this machine's alone: held off in a game anyone else can be in\n");
	{
		std::string const buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");
		std::string::size_type const start = buildUp.find("void AvPxBuildUp_Make()\n{\n"), held = buildUp.find("\tif (AvPxMapWide_Asked() && !Net_NobodyElseCanBeHere())\n\t{\n\t\tAvPxMapWide_Asked() = false;\n");

		Check(start != std::string::npos && held != std::string::npos && held > start && buildUp.find("keptGround = ", start) > held,
			"the build-up lets the word go when anyone else can be in the game, first thing, before any map is made (the waves would show the others' bodies where they have no water)");
	}

	printf("the names' stride, one number in its three places\n");
	{
		std::string const card = ReadSourceFile("avpx/shaders/hlsl/snowCard.fxh"), surface = ReadSourceFile("avpx/shaders/hlsl/waterSurface.fxh");

		Check(kAvPxTallNameAcross == 2048 && card.find("static const float kNameAcross = 2048.0f;") != std::string::npos
			&& surface.find("static const float kWaterNameAcross = 2048.0f;") != std::string::npos,
			"the card's two shader headers count a name across by the same 2048 the game makes names with (no static_assert reaches a shader, so a row reads them)");
	}

	printf("every refusal of a map for its side asks the side allowed, never the capacity\n");
	{
		struct Refusal { char const *file, *test; };
		Refusal const refusals[] = {
			{ "avpx/game/weather-water/avpx_weather_buildup.cpp", "m.cellsX > AvPxMap_CellsAsideAllowed() || m.cellsZ > AvPxMap_CellsAsideAllowed() || m.open.size() != cells" },
			{ "avpx/game/weather-water/flood_snow_view.h", "m.cellsX > AvPxMap_CellsAsideAllowed() || m.cellsZ > AvPxMap_CellsAsideAllowed() || m.cellSize < 100" },
			{ "avpx/game/weather-water/water_cover_area.h", "|| cellsX < 1 || cellsZ < 1 || cellsX > AvPxMap_CellsAsideAllowed() || cellsZ > AvPxMap_CellsAsideAllowed() || !(cell >= 100.0f) || !(cell <= 10000.0f))\n\t\t{" },
			{ "avpx/game/weather-water/water_cover_area.h", "floorCount < 1 || cellsX < 1 || cellsZ < 1 || cellsX > AvPxMap_CellsAsideAllowed() || cellsZ > AvPxMap_CellsAsideAllowed() ||" },
			{ "avpx/game/weather-water/water_map.cpp", "if (m.cellsX < 1 || m.cellsZ < 1 || m.cellsX > AvPxMap_CellsAsideAllowed() || m.cellsZ > AvPxMap_CellsAsideAllowed())" },
			{ "avpx/game/weather-water/water_tall.h", "cellsX <= AvPxMap_CellsAsideAllowed() && cellsZ <= AvPxMap_CellsAsideAllowed()" },
			{ "avpx/game/weather-water/water_corner_table.h", "cellsX > AvPxMap_CellsAsideAllowed() || cellsZ > AvPxMap_CellsAsideAllowed() || sheets < 1" },
		};
		int asking = 0;

		for (Refusal const &r : refusals)
		{
			asking += ReadSourceFile(r.file).find(r.test) != std::string::npos ? 1 : 0;
		}

		Check(asking == 7, "the seven tests that refuse a map for its side (the card's lists, the view, the cut's two splits, the second sheet, the tall picture, the corner table) each ask "
			"AvPxMap_CellsAsideAllowed() (" + std::to_string(asking) + " of 7): without the word none takes a map past 512 a side");
	}

	printf("the rows\n");
	{
		Check(AvPxTall_Rows(171, 1) == 171 && AvPxTall_Rows(171, 2) == 343 && AvPxTall_Rows(171, 8) == 1375, "a map 171 cells along: one sheet 171 rows, two 343 (one empty row between), eight 1375");
		Check(AvPxTall_FirstRow(171, 2, 0) == 0 && AvPxTall_FirstRow(171, 2, 1) == 172 && AvPxTall_FirstRow(171, 8, 7) == 1204, "the second sheet starts at row 172, the eighth of eight at 1204");
		Check(AvPxTall_SheetOfRow(171, 2, 0) == 0 && AvPxTall_SheetOfRow(171, 2, 170) == 0 && AvPxTall_SheetOfRow(171, 2, 171) == -1 && AvPxTall_SheetOfRow(171, 2, 172) == 1 && AvPxTall_SheetOfRow(171, 2, 342) == 1,
			"rows 0 to 170 are the first sheet's, row 171 is nobody's, rows 172 to 342 the second's");
		Check(AvPxTall_SheetOfRow(171, 2, 343) == -1 && AvPxTall_SheetOfRow(171, 2, -1) == -1 && AvPxTall_SheetOfRow(171, 1, 171) == -1, "a row past the picture, or before it, is nobody's");
	}

	printf("a place and its texel\n");
	{
		int const cellsX = 5, cellsZ = 3, sheets = 3;
		std::set<long long> texels;
		bool back = true, inItsSheet = true;

		for (long long place = 0; place < (long long)cellsX * cellsZ * sheets; place++)
		{
			int x = -1, row = -1;
			bool const found = AvPxTall_TexelOfPlace(cellsX, cellsZ, sheets, place, &x, &row);

			back = back && found && AvPxTall_PlaceOfTexel(cellsX, cellsZ, sheets, x, row) == place;
			inItsSheet = inItsSheet && found && AvPxTall_SheetOfRow(cellsZ, sheets, row) == (int)(place / (cellsX * cellsZ)) && x == (int)(place % cellsX);
			texels.insert((long long)row * 1000 + x);
		}

		Check(back && texels.size() == (size_t)(cellsX * cellsZ * sheets), "every one of a small map's 45 places has a texel of its own, and that texel's place is the place again");
		Check(inItsSheet, "and it lies in its own sheet's rows, at its own x");

		int empties = 0, named = 0;

		for (int row = 0; row < AvPxTall_Rows(cellsZ, sheets); row++)
		{
			for (int x = 0; x < cellsX; x++)
			{
				long long const place = AvPxTall_PlaceOfTexel(cellsX, cellsZ, sheets, x, row);

				empties += place < 0 ? 1 : 0;
				named += place >= 0 ? 1 : 0;
			}
		}

		Check(empties == 2 * cellsX && named == 45, "the two empty rows' ten texels are no place's");

		int x = 7, row = 7;

		Check(!AvPxTall_TexelOfPlace(cellsX, cellsZ, sheets, -1, &x, &row) && !AvPxTall_TexelOfPlace(cellsX, cellsZ, sheets, 45, &x, &row) && x == 7 && row == 7,
			"a place under nothing, or one past the last, has no texel, and nothing is written");
		Check(AvPxTall_PlaceOfTexel(cellsX, cellsZ, sheets, 5, 0) == -1 && AvPxTall_PlaceOfTexel(cellsX, cellsZ, sheets, -1, 0) == -1 && AvPxTall_PlaceOfTexel(cellsX, cellsZ, sheets, 0, 11) == -1,
			"a texel off the picture's side or past its last row is no place's");
		Check(!AvPxTall_TexelOfPlace(cellsX, cellsZ, sheets, 0, nullptr, &row), "and with nowhere to write, nothing is asked");
	}

	printf("a map that does not fit\n");
	{
		int x = 0, row = 0;

		Check(AvPxTall_Rows(0, 2) == 0 && AvPxTall_Rows(171, 0) == 0 && AvPxTall_Rows(171, 9) == 0 && AvPxTall_Rows(4097, 2) == 0 && AvPxTall_Rows(-3, 2) == 0,
			"no rows for a map of no length, of a length past the most, or with no sheet or more than eight");
		Check(AvPxTall_FirstRow(171, 2, 2) == -1 && AvPxTall_FirstRow(171, 2, -1) == -1, "a sheet past the last, or before the first, has no first row");
		Check(!AvPxTall_TexelOfPlace(0, 3, 2, 0, &x, &row) && !AvPxTall_TexelOfPlace(5, 3, 9, 0, &x, &row) && AvPxTall_PlaceOfTexel(4097, 3, 2, 0, 0) == -1, "and such a map has neither texels nor places");
	}

	printf("a sheet's numbers laid into the tall picture and taken back\n");
	{
		int const cellsX = 4, cellsZ = 3, sheets = 2;
		std::vector<float> const filler = { 0.0f, 0.0f, 1.0f, 9.0e8f };
		std::vector<float> tall, first((size_t)cellsX * cellsZ * 4u), second((size_t)cellsX * cellsZ * 4u), out;

		for (size_t i = 0; i < first.size(); i++)
		{
			first[i] = (float)i + 1.0f;
			second[i] = -((float)i + 1.0f);
		}

		Check(AvPxTall_Start(cellsX, cellsZ, sheets, filler, &tall) && tall.size() == (size_t)cellsX * 7u * 4u, "a tall picture of two sheets of 4 by 3 has 4 by 7 texels");
		Check(AvPxTall_Lay(first, cellsX, cellsZ, sheets, 0, 4u, &tall) && AvPxTall_Lay(second, cellsX, cellsZ, sheets, 1, 4u, &tall), "each sheet's numbers are laid in");

		bool emptyKept = true;

		for (int x = 0; x < cellsX; x++)
		{
			for (size_t k = 0; k < 4u; k++)
			{
				emptyKept = emptyKept && tall[((size_t)3 * cellsX + (size_t)x) * 4u + k] == filler[k];
			}
		}

		Check(emptyKept, "the empty row between them keeps what it was started with: no ground, a ground's y far from any floor");
		Check(AvPxTall_Take(tall, cellsX, cellsZ, sheets, 0, 4u, &out) && out == first && AvPxTall_Take(tall, cellsX, cellsZ, sheets, 1, 4u, &out) && out == second, "and each sheet's come back out as they went in");
		Check(tall[0] == 1.0f && tall[((size_t)4 * cellsX) * 4u] == -1.0f, "the first sheet's first number is the picture's first; the second sheet's is at row 4");

		std::vector<float> wrong((size_t)cellsX * cellsZ * 4u - 1u), kept = tall;

		Check(!AvPxTall_Lay(wrong, cellsX, cellsZ, sheets, 0, 4u, &tall) && !AvPxTall_Lay(first, cellsX, cellsZ, sheets, 2, 4u, &tall) && !AvPxTall_Lay(first, cellsX, cellsZ, sheets, 0, 5u, &tall) && tall == kept,
			"a sheet's list of the wrong size, a sheet that is none, or five numbers a cell: refused, and the picture as it was");
		Check(!AvPxTall_Take(wrong, cellsX, cellsZ, sheets, 0, 4u, &out) && out.empty() && !AvPxTall_Take(tall, cellsX, cellsZ, sheets, 2, 4u, &out) && out.empty() && !AvPxTall_Take(tall, cellsX, cellsZ, sheets, 0, 4u, nullptr),
			"a tall picture of the wrong size, or a sheet that is none: nothing taken");
		Check(!AvPxTall_Start(cellsX, cellsZ, 9, filler, &tall) && tall.empty() && !AvPxTall_Start(cellsX, cellsZ, sheets, std::vector<float>(), &tall) && !AvPxTall_Start(cellsX, cellsZ, sheets, std::vector<float>(5u, 0.0f), &tall),
			"and a picture is not started for a map that does not fit, nor with no filler or one of five numbers");

		std::vector<float> one;

		Check(AvPxTall_Start(cellsX, cellsZ, 1, std::vector<float>(1u, 0.0f), &one) && one.size() == (size_t)cellsX * cellsZ, "with ONE sheet the tall picture is the map's own size: nothing changes for snow, or for water with no cover");
	}

	printf("a place's name on the card\n");
	{
		// its texel's row x 2048 + x: taken apart again by a multiplication by 1 over 2048 and a floor, as the card's passes do it, in 32-bit numbers
		int const sizes[3][3] = { { 264, 171, 2 }, { 511, 509, 2 }, { 512, 512, 8 } };
		long long places = 0, wrong = 0;
		float largest = 0.0f;

		for (int s = 0; s < 3; s++)
		{
			int const cellsX = sizes[s][0], cellsZ = sizes[s][1], sheets = sizes[s][2];

			for (long long place = 0; place < (long long)cellsX * cellsZ * sheets; place++)
			{
				int x = 0, row = 0;
				float const name = AvPxTall_NameOfPlace(cellsX, cellsZ, sheets, place);
				float const nameRow = floorf(name * (1.0f / (float)kAvPxTallNameAcross)), nameX = name - nameRow * (float)kAvPxTallNameAcross;

				places++;
				wrong += (AvPxTall_TexelOfPlace(cellsX, cellsZ, sheets, place, &x, &row) && nameRow == (float)row && nameX == (float)x && AvPxTall_PlaceOfTexel(cellsX, cellsZ, sheets, (int)nameX, (int)nameRow) == place) ? 0 : 1;
				largest = name > largest ? name : largest;
			}
		}

		Check(places == 264LL * 171 * 2 + 511LL * 509 * 2 + 512LL * 512 * 8 && wrong == 0, "every place of a 264 by 171 map of two sheets, a 511 by 509 one of two and the largest the default game takes (512 by 512, eight sheets: "
			+ std::to_string(places) + " places): its name taken apart in 32-bit numbers gives its own texel, in " + std::to_string(places - wrong));
		Check(largest == 4102.0f * 2048.0f + 511.0f && largest < 16777216.0f, "the largest name is 4102 x 2048 + 511: under where a 32-bit number stops counting by ones");
		Check(AvPxTall_NameOfPlace(5, 3, 2, -1) == -1.0f && AvPxTall_NameOfPlace(5, 3, 2, 30) == -1.0f && AvPxTall_NameOfPlace(513, 3, 2, 0) == -1.0f, "a place that is none, or a map that does not fit, has no name");
		Check(AvPxTall_Fits(512, 512, 8) && !AvPxTall_Fits(513, 512, 1) && !AvPxTall_Fits(512, 513, 1) && kAvPxTallMostCellsAside <= kAvPxTallNameAcross, "a map fits to 512 cells aside without the developer word, within the 2048 a name counts across by");

		// a table's numbers made names where they stand: the marked numbers of each cell, the others left
		std::vector<float> table = { 0.0f, 14.0f, -1.0f, 3.5f, 15.0f, 29.0f, 30.0f, 7.0f };   // two cells of four numbers, a map of 5 by 3 and two sheets (30 places)
		float const none = std::numeric_limits<float>::quiet_NaN();

		Check(AvPxTall_NameThePlaces(5, 3, 2, 4u, 7u, &table) && table[0] == 0.0f && table[1] == 2.0f * (float)kAvPxTallNameAcross + 4.0f && table[2] == -1.0f && table[3] == 3.5f && table[4] == 4.0f * (float)kAvPxTallNameAcross + 0.0f
			&& table[5] == 6.0f * (float)kAvPxTallNameAcross + 4.0f && table[6] == -1.0f && table[7] == 7.0f, "a table's places become names (place 14 is row 2, x 4; place 15 the second sheet's first, row 4; 29 its last, row 6), none stays none, a number past the last place becomes none, and a number not marked is left");

		std::vector<float> hostile = { none, 1.0e30f, -1.0e30f, std::numeric_limits<float>::infinity() };

		Check(AvPxTall_NameThePlaces(5, 3, 2, 1u, 1u, &hostile) && hostile[0] == -1.0f && hostile[1] == -1.0f && hostile[2] == -1.0f && hostile[3] == -1.0f, "a number that is none, endless or past any place names nothing");

		// A FALL OF ITS OWN in the table of neighbours: -(place + 2) becomes -(name + 2); in any other list it is none
		std::vector<float> withFalls = { -2.0f, -16.0f, -31.0f, -32.0f, -1.0f, 14.0f, -3.5f, -1.0e30f }, notATable = withFalls;

		Check(AvPxTall_NameThePlaces(5, 3, 2, 1u, 1u, &withFalls, true) && withFalls[0] == -2.0f && withFalls[1] == -(2.0f * (float)kAvPxTallNameAcross + 4.0f + 2.0f) && withFalls[2] == -(6.0f * (float)kAvPxTallNameAcross + 4.0f + 2.0f)
			&& withFalls[3] == -1.0f && withFalls[4] == -1.0f && withFalls[5] == 2.0f * (float)kAvPxTallNameAcross + 4.0f && withFalls[7] == -1.0f,
			"in the table of neighbours a fall of its own keeps its mark on the name (to place 0: -2; to place 14: -(row 2, x 4, and 2); to the last place 29); one to a place past the last, and one past any number, are none");
		Check(AvPxTall_NameThePlaces(5, 3, 2, 1u, 1u, &notATable) && notATable[0] == -1.0f && notATable[1] == -1.0f && notATable[5] == 2.0f * (float)kAvPxTallNameAcross + 4.0f, "in any other list a number under -1 is none");

		std::vector<float> odd(7u, 0.0f), kept = odd;

		Check(!AvPxTall_NameThePlaces(5, 3, 2, 4u, 15u, &odd) && odd == kept && !AvPxTall_NameThePlaces(5, 3, 9, 1u, 1u, &odd) && !AvPxTall_NameThePlaces(5, 3, 2, 4u, 15u, nullptr), "a list that is not whole cells, or a map that does not fit, is left as it is");
	}

	// THE WAY A PICTURE IS SENT (snow_card_draw.cpp SendTall): the sheets' numbers laid, a cell holding a number that may not be sent made no cell, THEN the places
	// named. A table of 3 by 2 cells and two sheets (5 rows, the third empty); the second sheet's last cell holds a number that is none
	{
		float const none = std::numeric_limits<float>::quiet_NaN();
		std::vector<float> next0(24u, -1.0f), next1(24u, -1.0f), picture;

		next0[0] = 1.0f; next0[4] = 0.0f; next0[5] = 2.0f; next0[8] = 1.0f; next0[9] = 11.0f;   // (cell 2 names the second sheet's last cell: place 11)
		next1[20] = 2.0f; next1[21] = none;

		bool const laidOut = AvPxTall_Start(3, 2, 2, { -1.0f, -1.0f, -1.0f, -1.0f }, &picture) && AvPxTall_Lay(next0, 3, 2, 2, 0, 4u, &picture) && AvPxTall_Lay(next1, 3, 2, 2, 1, 4u, &picture);
		long long const laid = AvPxSent_LayNoCell(picture.data(), 15u, 4, kAvPxSentNone, nullptr);
		bool const named = AvPxTall_NameThePlaces(3, 2, 2, 4u, 15u, &picture);
		bool sound = true;

		for (float number : picture)
		{
			sound = sound && AvPxSent_MayBeSent(number);
		}

		Check(laidOut && named && laid == 1 && sound, "a table of two sheets with a number that is none in one cell, sent the way the card sends it: 1 cell laid as no cell, and the picture holds only numbers fit to send");
		Check(picture[(4u * 3u + 2u) * 4u] == -1.0f && picture[(4u * 3u + 2u) * 4u + 1u] == -1.0f, "that cell names no neighbour on any side: the sound number beside the one that is none went with it");
		Check(picture[0] == 0.0f * (float)kAvPxTallNameAcross + 1.0f && picture[4] == 0.0f && picture[5] == 2.0f && picture[8] == 1.0f && picture[9] == 4.0f * (float)kAvPxTallNameAcross + 2.0f, "and the other cells' places are named as ever (the second sheet's last cell is row 4, x 2)");
	}

	printf("the waves' sheets for a step\n");
	{
		// (a map 4 cells along: sheet 1's first row 5, sheet 2's 10. The card keeps the sheet of the last step TAKEN; a change waits for a step)
		AvPxTallWavesSheets s = AvPxTall_WavesSheetsForAStep(4, 3, 1, 1, true);
		Check(s.now == 5.0f && s.was == 5.0f && !s.changed && !s.restart, "no change: the sheet they lie on, compared with nothing");
		s = AvPxTall_WavesSheetsForAStep(4, 3, 2, 1, true);
		Check(s.now == 10.0f && s.was == 5.0f && s.changed && !s.restart, "a change: the new sheet's first row, and the stepped one's to compare with");
		s = AvPxTall_WavesSheetsForAStep(4, 3, 0, 1, true);
		Check(s.now == 0.0f && s.was == 5.0f && s.changed, "two changes before a step (1 to 2 to 0): the step compares the last stepped sheet, 1, with the newest, 0");
		s = AvPxTall_WavesSheetsForAStep(4, 3, 2, 1, false);
		Check(!s.changed && !s.restart && s.now == 10.0f, "waves not started: they are made at rest on the sheet now, nothing to compare");
		s = AvPxTall_WavesSheetsForAStep(4, 3, 7, 1, true);
		Check(s.now == 0.0f && s.changed && s.was == 5.0f, "a sheet the card does not hold: the first sheet's rows, compared with the stepped one");
		s = AvPxTall_WavesSheetsForAStep(4, 2, 1, 5, true);
		Check(s.restart && !s.changed, "the stepped sheet no longer the card's: nothing to compare, they start again at rest");
	}

	printf("the sheets a card can hold\n");
	{
		// (a card's tallest picture is its own: the game reads it from the device, D3DCAPS9 MaxTextureHeight, before any picture is asked of it)
		Check(AvPxTall_SheetsThatFit(512, 8, 4096) == 7 && AvPxTall_Rows(512, 8) == 4103 && AvPxTall_Rows(512, 7) == 3590,
			"a map 512 cells along has 8 sheets in 4103 rows: a card whose pictures are 4096 rows at most holds the first 7 (3590 rows)");
		Check(AvPxTall_SheetsThatFit(512, 8, 8192) == 8 && AvPxTall_SheetsThatFit(347, 8, 2048) == 5, "one of 8192 rows holds all 8; a map 347 along on one of 2048 holds 5");
		Check(AvPxTall_SheetsThatFit(171, 2, 343) == 2 && AvPxTall_SheetsThatFit(171, 2, 342) == 1, "two sheets of 171 fit in 343 rows exactly, and one row less holds only the first");
		Check(AvPxTall_SheetsThatFit(512, 8, 512) == 1 && AvPxTall_SheetsThatFit(512, 8, 511) == 0, "a picture as tall as one sheet holds that one; shorter, none");
		Check(AvPxTall_SheetsThatFit(0, 2, 4096) == 0 && AvPxTall_SheetsThatFit(171, 0, 4096) == 0 && AvPxTall_SheetsThatFit(171, 9, 1 << 20) == 0 && AvPxTall_SheetsThatFit(4097, 2, 1 << 20) == 0
			&& AvPxTall_SheetsThatFit(171, 2, -1) == 0 && AvPxTall_SheetsThatFit(171, 2, std::numeric_limits<int>::max()) == 2, "a map this file does not lay out, or a card that would say no height, holds none; the most a number holds is no harm");

		bool everyFits = true, noneMoreFits = true;
		int const heights[] = { 1, 343, 1024, 2048, 4096, 4103, 8192, 16384 };

		for (int cellsZ = 1; cellsZ <= kAvPxMapDefaultCellsAside; cellsZ++)
		{
			for (int sheets = 1; sheets <= kAvPxTallMostSheets; sheets++)
			{
				for (int most : heights)
				{
					int const fit = AvPxTall_SheetsThatFit(cellsZ, sheets, most);

					everyFits = everyFits && fit >= 0 && fit <= sheets && (fit == 0 ? most < cellsZ : AvPxTall_Rows(cellsZ, fit) <= most);
					noneMoreFits = noneMoreFits && (fit == sheets || AvPxTall_Rows(cellsZ, fit + 1) > most);
				}
			}
		}

		Check(everyFits, "for every map 1 to 512 cells along, 1 to 8 sheets and eight heights of picture, the sheets held fit in the picture");
		Check(noneMoreFits, "and one more sheet would not: it holds as many as fit, the first ones");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
