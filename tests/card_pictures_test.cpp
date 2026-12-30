// The test for avpx/game/weather-water/card_pictures.h: WHAT EACH PICTURE THE CARD IS SENT HOLDS. What must hold: a small piece cut out of the map gives, in its
// middle, number for number what the whole map gives there, for every picture; nothing past that middle changes with a change in the map; a piece one cell too
// narrow, or a middle one cell too small, is CAUGHT by the same comparison (so the comparison sees what it is for); a piece with a number the level cannot hold,
// or a name that leads out of it, is refused. Written 2026-12-30 for the AvP port.
// tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "card_pictures.h"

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

static unsigned seed = 2026u;

static float Chance()
{
	seed = seed * 1664525u + 1013904223u;
	return (float)(seed >> 8) / 16777216.0f;
}

static int Pick(int most) { return (int)(Chance() * (float)most) % most; }

// A LEVEL'S LISTS, as the build-up hands them over
struct Level
{
	int cellsX = 0, cellsZ = 0, levelSheets = 1, sheets = 1;
	AvPxCardSheets cells, next, width, widthLevel, taps;
	std::vector<std::vector<int32_t> > parts;
	std::vector<float> lips, doors, doorUnder;

	AvPxCardSource Source() const
	{
		AvPxCardSource from;

		from.cellsX = cellsX;
		from.cellsZ = cellsZ;
		from.sheets = sheets;
		from.stepUp = 700.0;
		from.level.cells = (size_t)cellsX * (size_t)cellsZ;
		from.level.leastY = -9000.0;
		from.level.mostY = 9000.0;
		from.level.water = true;
		from.level.mostDoors = 8;
		from.level.fallsOfTheirOwn = true;
		from.cells = &cells;
		from.next = &next;
		from.width = &width;
		from.widthLevel = &widthLevel;
		from.taps = &taps;
		from.parts = &parts;
		from.lips = &lips;
		from.lipSheets = levelSheets;
		from.doors = &doors;
		from.doorUnder = &doorUnder;
		return from;
	}
};

// One cell of every sheet made at random. The table is crowded with falls of their own, so that many a foot has a fourth
static void Roll(Level *level, int x, int z)
{
	static int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };
	size_t const count = (size_t)level->cellsX * (size_t)level->cellsZ, c = (size_t)z * (size_t)level->cellsX + (size_t)x;

	for (size_t s = 0; s < (size_t)level->levelSheets; s++)
	{
		bool const ground = Chance() < 0.6f;
		float const kind = Chance();

		level->cells[s][c * 4u + 0u] = ground ? 1.0f : 0.0f;
		level->cells[s][c * 4u + 1u] = !ground ? 0.0f : (kind < 0.4f ? 1.0f : (kind < 0.5f ? -1.0f : 0.0f));
		level->cells[s][c * 4u + 2u] = 100.0f + 10.0f * floorf(Chance() * 20.0f);
		level->cells[s][c * 4u + 3u] = floorf(Chance() * 4000.0f) - 2000.0f;
		level->parts[s][c] = ground ? Pick(6) : -1;

		for (size_t side = 0; side < 4u; side++)
		{
			int const toX = x + stepX[side], toZ = z + stepZ[side];
			float const what = Chance();
			float name = -1.0f;

			if (toX >= 0 && toX < level->cellsX && toZ >= 0 && toZ < level->cellsZ && what > 0.15f)
			{
				// (the feet on the lower sheets more often: where the falls crowd)
				size_t const sheet = Chance() < 0.6f ? 0u : (size_t)Pick(level->levelSheets);
				float const place = (float)(sheet * count + (size_t)toZ * (size_t)level->cellsX + (size_t)toX);

				name = what < 0.6f ? -(place + 2.0f) : place;
			}

			level->next[s][c * 4u + side] = name;
			level->width[s][c * 4u + side] = Chance();
			level->widthLevel[s][c * 4u + side] = Chance();
			level->taps[s][c * 4u + side] = Chance() < 0.05f ? Chance() : 0.0f;

			// (a lip names a place anywhere: a fall is found past closed cells)
			level->lips[(s * count + c) * 4u + side] = Chance() < 0.2f ? (float)Pick((int)(count * (size_t)level->levelSheets)) : -1.0f;
		}
	}

	level->doors[c] = Chance() < 0.3f ? (float)(1 + Pick(8)) : 0.0f;
	level->doorUnder[c] = (float)Pick(level->levelSheets);
}

static Level Random(int cellsX, int cellsZ, int levelSheets, int sheets)
{
	Level level;
	size_t const count = (size_t)cellsX * (size_t)cellsZ, all = (size_t)levelSheets;

	level.cellsX = cellsX;
	level.cellsZ = cellsZ;
	level.levelSheets = levelSheets;
	level.sheets = sheets;
	level.cells.assign(all, std::vector<float>(count * 4u, 0.0f));
	level.next = level.width = level.widthLevel = level.taps = level.cells;
	level.parts.assign(all, std::vector<int32_t>(count, -1));
	level.lips.assign(count * 4u * all, -1.0f);
	level.doors.assign(count, 0.0f);
	level.doorUnder.assign(count, 0.0f);

	for (int z = 0; z < cellsZ; z++)
	{
		for (int x = 0; x < cellsX; x++)
		{
			Roll(&level, x, z);
		}
	}

	return level;
}

static int const kPictures = 9;
static char const *const names[kPictures] = { "cells", "lips", "table", "landings", "widths", "widths with no mover", "taps", "doors", "ghosts" };

// Each picture's texels in a rectangle, as they are sent
static bool Texels(AvPxCardMap const &map, AvPxCardPictures const &made, Level const &level, AvPxCardRect const &w, std::vector<std::vector<float> > *all)
{
	float const none[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, rowLanding[4] = { -1.0f, -1.0f, -1.0f, 0.0f }, rowDoor[4] = { 0.0f, -1.0f, 0.0f, 0.0f };
	AvPxCardSheets const *const pictures[kPictures] = { &made.cells, &made.lips, &made.next, &made.landings, &made.widths, &made.widthsLevel, &made.taps, &made.doors, &made.ghosts };
	float const *const noCell[kPictures] = { kAvPxSentNoCell, kAvPxSentNone, kAvPxSentNone, rowLanding, none, none, none, rowDoor, kAvPxSentNone };
	unsigned const which[kPictures] = { 0u, 15u, 15u, 7u, 0u, 0u, 0u, 2u, 1u };
	bool good = true;

	all->assign((size_t)kPictures, std::vector<float>());

	for (int p = 0; p < kPictures; p++)
	{
		if (!pictures[p]->empty())
		{
			good = AvPxCardPictures_Texels(map, *pictures[p], level.cellsX, level.cellsZ, p == 8 ? 1u : 4u, which[p], p == 1, p == 2, noCell[p], w, &(*all)[(size_t)p], nullptr) && good;
		}
	}

	return good;
}

static bool WholeOf(Level const &level, std::vector<int32_t> const *partsSeen, std::vector<std::vector<float> > *all, std::vector<int32_t> *parts = nullptr)
{
	AvPxCardRect const w = { 0, 0, level.cellsX - 1, level.cellsZ - 1 };
	AvPxCardMap map;
	AvPxCardPictures made;

	if (!AvPxCardMap_Cut(level.Source(), w, &map))
	{
		return false;
	}

	std::vector<int32_t> const its = AvPxUnderCover_PartsSeen(AvPxCardMap_Floors(map));

	if (parts)
	{
		*parts = its;
	}

	return AvPxCardPictures_Make(map, partsSeen ? *partsSeen : its, std::vector<std::vector<uint8_t> >(), &made) && Texels(map, made, level, w, all);
}

// CHANGES AT RANDOM: the pictures of the map before, with the piece's middle written over them, held against the whole map's pictures after. Gives back how many
// of the maps came out different, by picture
static bool Differ(int maps, int border, int reach, int *different)
{
	std::fill_n(different, kPictures, 0);

	for (int m = 0; m < maps; m++)
	{
		int const levelSheets = 1 + Pick(4);
		Level level = Random(9 + Pick(9), 9 + Pick(9), levelSheets, 1 + Pick(levelSheets));
		std::vector<std::vector<float> > before, after, piece;
		std::vector<int32_t> parts;
		AvPxCardRect change;

		change.x0 = Pick(level.cellsX);
		change.z0 = Pick(level.cellsZ);
		change.x1 = std::min(level.cellsX - 1, change.x0 + Pick(3));
		change.z1 = std::min(level.cellsZ - 1, change.z0 + Pick(3));

		if (!WholeOf(level, nullptr, &before, &parts))
		{
			return false;
		}

		for (int z = change.z0; z <= change.z1; z++)
		{
			for (int x = change.x0; x <= change.x1; x++)
			{
				Roll(&level, x, z);
			}
		}

		AvPxCardRect const cut = AvPxCardRect_Wider(change, border, level.cellsX, level.cellsZ), middle = AvPxCardRect_Wider(change, reach, level.cellsX, level.cellsZ);
		AvPxCardMap map;
		AvPxCardPictures made;

		if (!WholeOf(level, &parts, &after) || !AvPxCardMap_Cut(level.Source(), cut, &map) || !AvPxCardPictures_Make(map, parts, std::vector<std::vector<uint8_t> >(), &made)
			|| !Texels(map, made, level, middle, &piece))
		{
			return false;
		}

		for (int p = 0; p < kPictures; p++)
		{
			size_t const n = p == 8 ? 1u : 4u, count = (size_t)level.cellsX * (size_t)level.cellsZ;
			std::vector<float> &had = before[(size_t)p];
			std::vector<float> const &its = piece[(size_t)p];
			size_t at = 0;

			if (had.size() != after[(size_t)p].size() || (had.empty() != its.empty()))
			{
				return false;
			}

			for (size_t s = 0; !had.empty() && s < (size_t)level.sheets; s++)
			{
				for (int z = middle.z0; z <= middle.z1; z++)
				{
					for (int x = middle.x0; x <= middle.x1; x++)
					{
						for (size_t k = 0; k < n; k++)
						{
							if (at >= its.size())
							{
								return false;
							}

							had[(s * count + (size_t)z * (size_t)level.cellsX + (size_t)x) * n + k] = its[at++];
						}
					}
				}
			}

			if (at != its.size())
			{
				return false;
			}

			different[p] += had == after[(size_t)p] ? 0 : 1;
		}
	}

	return true;
}

int main()
{
	int const maps = 1500;
	int different[kPictures];

	printf("A PIECE AGAINST THE WHOLE MAP\n");
	{
		bool const ran = Differ(maps, kAvPxCardPieceBorder, kAvPxCardPieceReach, different);

		Check(ran, "every map and every piece was made");

		for (int p = 0; p < kPictures; p++)
		{
			Check(ran && different[p] == 0, std::string("the ") + names[p] + ": the piece's middle over the picture before is the whole picture after, on " + std::to_string(maps) + " maps ("
				+ std::to_string(different[p]) + " different)");
		}

		// THE COMPARISON SEES WHAT IT IS FOR: one cell less of either comes out different
		bool const narrow = Differ(maps, kAvPxCardPieceBorder - 1, kAvPxCardPieceReach, different);

		Check(narrow && different[2] > 0, "a piece one cell narrower is caught in the table (" + std::to_string(different[2]) + " maps different)");

		bool const small = Differ(maps, kAvPxCardPieceBorder, kAvPxCardPieceReach - 1, different);

		Check(small && different[2] > 0, "a middle one cell smaller is caught in the table (" + std::to_string(different[2]) + " maps different)");
	}

	printf("WHAT THE PICTURES HOLD (what the comparison above cannot say: it is one way of making them against itself)\n");
	{
		// two cells across, two sheets: a high place on the second sheet falls onto the first sheet's ground beside it; the first cell has a door over the second sheet
		Level level = Random(2, 1, 2, 2);

		for (AvPxCardSheets *lists : { &level.cells, &level.next, &level.width, &level.widthLevel, &level.taps })
		{
			lists->assign(2u, std::vector<float>(8u, lists == &level.next ? -1.0f : 0.0f));
		}

		level.cells = { { 1, 1, 100, 0, 1, 1, 100, 500 }, { 1, 0, 100, 400, 0, 0, 100, 0 } };
		level.next[1][0] = -(1.0f + 2.0f);      // place 2 (sheet 1, cell 0) falls +x onto place 1 (sheet 0, cell 1)
		level.width[1][0] = 0.25f;
		level.width[0][0] = 0.75f;              // (no way there: no width is sent)
		level.lips.assign(16u, -1.0f);
		level.parts = { { 0, 0 }, { 1, -1 } };
		level.doors = { 3.0f, 0.0f };
		level.doorUnder = { 1.0f, 0.0f };

		AvPxCardRect const w = { 0, 0, 1, 0 };
		AvPxCardMap map;
		AvPxCardPictures made;
		bool const good = AvPxCardMap_Cut(level.Source(), w, &map) && AvPxCardPictures_Make(map, AvPxUnderCover_PartsSeen(AvPxCardMap_Floors(map)), std::vector<std::vector<uint8_t> >(), &made);

		Check(good && made.landingsMade == 1 && made.landings[0][4] == 2.0f && made.landings[0][7] == 0.0f && made.next[1][0] == -3.0f, "a fall of its own has its landing at its foot, by the high place's number");
		Check(good && made.widths[1][0] == 0.25f && made.widths[0][0] == 0.0f, "a way has its width, and a side with no way has none");
		Check(good && made.doors[0][0] == 3.0f && made.doors[0][1] == 2.0f && made.doors[0][2] == 1.0f && made.doors[1][0] == 3.0f && made.doors[1][1] == 0.0f && made.doors[1][2] == 2.0f
			&& made.doors[0][4] == 0.0f && made.doors[0][5] == -1.0f, "a door's face gives and the ground under it takes, each with the other's place; another cell is no door's");

		std::vector<std::vector<uint8_t> > const noCells = { { 1, 0 }, { 0, 0 } };
		bool const without = good && AvPxCardPictures_Make(map, std::vector<int32_t>(), noCells, &made);

		Check(without && made.doors[0][0] == 0.0f && made.doors[1][0] == 0.0f, "a door over a place made no cell is no door");

		// a partner now, not a fall: the first cell's floor under cover opens on the yard beside it, and the cell with no floor on the second sheet copies the yard
		level.next[1][0] = 1.0f;
		level.next[0][5] = 2.0f;
		level.doors = { 0.0f, 0.0f };

		bool const again = AvPxCardMap_Cut(level.Source(), w, &map) && AvPxCardPictures_Make(map, AvPxUnderCover_PartsSeen(AvPxCardMap_Floors(map)), std::vector<std::vector<uint8_t> >(), &made);

		Check(again && made.ghosts[1][1] == 1.0f && made.ghosts[0][0] == -1.0f && made.cells[1][4] == 0.0f && made.cells[1][7] == 500.0f && made.groundsOfGhosts == 1,
			"a cell with no floor beside a way in copies the floor it opens on, and has its ground's height");
	}

	printf("WHAT IS REFUSED\n");
	{
		Level const sound = Random(20, 20, 3, 3);
		AvPxCardRect const w = { 5, 5, 14, 14 };
		size_t const inside = 9u * 20u + 9u;      // the cell at 9, 9
		float const bad[] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), 1.0e30f, 0.5f, -1.0e9f, 3.0f * 400.0f };
		AvPxCardMap map;
		int taken = 0, tried = 0;

		Check(AvPxCardMap_Cut(sound.Source(), w, &map) && map.cellsX == 10 && map.cellsZ == 10 && map.atX == 5 && map.atZ == 5, "a sound piece is cut");

		for (float number : bad)
		{
			Level table = sound, lips = sound, doors = sound, cells = sound;

			table.next[1][inside * 4u + 2u] = number;
			lips.lips[(400u + inside) * 4u + 1u] = number;
			doors.doors[inside] = number;
			cells.cells[2][inside * 4u] = number;

			for (Level const *hostile : { &table, &lips, &doors, &cells })
			{
				tried++;
				taken += AvPxCardMap_Cut(hostile->Source(), w, &map) || map.cellsX != 0 ? 1 : 0;
			}
		}

		Check(tried == 28 && taken == 0, "a piece with a number the level cannot hold, in any of its lists, is no piece (" + std::to_string(taken) + " of " + std::to_string(tried) + " taken)");

		Level far = sound;

		far.next[0][inside * 4u] = 0.0f;   // the map's first cell, far outside the piece
		Check(!AvPxCardMap_Cut(far.Source(), w, &map), "a cell inside the piece that names a place outside it is no piece");
		Check(AvPxCardMap_Cut(far.Source(), { 0, 0, 19, 19 }, &map), "and the whole map takes it: the caller makes that");

		int off = 0;

		for (AvPxCardRect const &r : { AvPxCardRect{ -1, 5, 9, 9 }, AvPxCardRect{ 5, -1, 9, 9 }, AvPxCardRect{ 5, 5, 20, 9 }, AvPxCardRect{ 5, 5, 9, 20 }, AvPxCardRect{ 9, 5, 5, 9 }, AvPxCardRect{ 5, 9, 9, 5 },
			AvPxCardRect{ 5, 5, 2147483647, 9 } })
		{
			off += AvPxCardMap_Cut(sound.Source(), r, &map) ? 1 : 0;
		}

		Check(off == 0, "a rectangle off the map or turned round is none");

		Level shortLips = sound, shortCells = sound, shortTable = sound, fewSheets = sound;

		shortLips.lips.pop_back();
		shortCells.cells[1].pop_back();
		shortTable.next[2].clear();
		fewSheets.next.pop_back();
		Check(!AvPxCardMap_Cut(shortLips.Source(), w, &map) && !AvPxCardMap_Cut(shortCells.Source(), w, &map) && !AvPxCardMap_Cut(shortTable.Source(), w, &map)
			&& !AvPxCardMap_Cut(fewSheets.Source(), w, &map), "lists that are not the map's size are none");

		// the texels: outside the piece, a picture of another size
		AvPxCardPictures made;
		std::vector<float> out(3u, 1.0f);
		bool const good = AvPxCardMap_Cut(sound.Source(), w, &map) && AvPxCardPictures_Make(map, std::vector<int32_t>(), std::vector<std::vector<uint8_t> >(), &made);

		Check(good && !AvPxCardPictures_Texels(map, made.cells, 20, 20, 4u, 0u, false, false, kAvPxSentNoCell, { 4, 5, 9, 9 }, &out, nullptr) && out.empty()
			&& !AvPxCardPictures_Texels(map, made.cells, 20, 20, 4u, 0u, false, false, kAvPxSentNoCell, { 5, 5, 15, 9 }, &out, nullptr)
			&& !AvPxCardPictures_Texels(map, made.ghosts, 20, 20, 4u, 0u, false, false, kAvPxSentNoCell, { 6, 6, 9, 9 }, &out, nullptr)
			&& !AvPxCardPictures_Texels(map, made.cells, 12, 20, 4u, 0u, false, false, kAvPxSentNoCell, { 6, 6, 9, 9 }, &out, nullptr), "texels outside the piece, or of a picture of another size, are none");

		std::vector<AvPxCardRect> rects = { { 0, 0, 2, 2 }, { 20, 20, 22, 22 }, { 6, 1, 8, 3 }, { 12, 2, 13, 2 } };

		AvPxCardRects_Join(&rects, 4);
		Check(rects.size() == 2u && rects[0].x0 == 0 && rects[0].x1 == 13 && rects[0].z1 == 3 && rects[1].x0 == 20, "rectangles near each other become one, and a far one stays its own");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
