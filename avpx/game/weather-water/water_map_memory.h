// water_map_memory.h: THE MAP'S MEMORY, PLANNED BEFORE ANY OF IT IS MADE. Added 2026-12-28 for the AvP port. Pure (no device, no game state): the map's
// maker (water_map.cpp), the floors' count (water_map.cpp TellFloors) and the card (snow_card_draw.cpp Ready) ask it, and tests/water_map_memory_test.cpp
// pins it.
//
// WHY A PLAN. A map past 512 cells a side (water_map_side.h, behind a developer word) makes lists and pictures that grow with its cells and its sheets,
// past what a 32-bit game can hold. The card makes its pictures as it needs them and asks again the next frame when one is refused, so a count kept while
// making would climb to any bound and let it go again each frame. So the bytes are worked out from the map's size and its sheets BEFORE anything of that
// size is made, and what would pass a bound is refused whole and said with the sum and the bound; nothing is made part way.
// - THE PROCESS SUM: what the game's own memory holds for the map: its lists, the card's inputs, what the card's sender copies and lays out, and the system
//   copies the card's sent (managed) pictures keep. Against kAvPxMapMostProcessBytes: 768 MiB in a 32-bit game, 4 GiB in a 64-bit one. These bounds are
//   ours: a 32-bit game has 2 to 4 GiB of addresses in all, and the level, its pictures, the cut's meshes and the program need the rest.
// - THE CARD SUM: what the card holds for the map: the pictures it draws into, and the card's own copies of the sent ones. Against what the card says it has
//   free (GetAvailableTextureMem): a rough figure, said with the sum, never taken as exact. A card that says nothing (0) is not refused by the sum; every
//   picture's maker still turns down what the card won't make.
// The cut's meshes are in neither: their own caps hold them whatever the map's size (flood_snow_view.h Grid()).
//
// EVERY PART'S BYTES ARE READ OFF ITS LISTS' TYPES, at the files named beside it. tests/water_map_memory_test.cpp reads those files: a list or a picture added
// there and not named here fails it. A run checks the sums against what the lists really hold (the build-up's line "AvPx memory: the lists hold").
#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "water_floor_sheets.h"   // the floors' count's working types: their sizes
#include "water_map_side.h"       // the capacity a side
#include "water_tall.h"           // the most sheets a tall picture holds

// THE MAP'S OWN BOUND: its cells, 2^21 (avpx_weather_buildup.h kAvPxBuildUpMostCells; a map past it is made of wider cells), so no product here passes 2^42
long long const kAvPxMapMostCells = 1ll << 21;
// the most of anything counted that an ask may say (the faces near each cell, the floors' places and faces): far past any bound they meet, and so no sum of their
// bytes here passes 2^52
long long const kAvPxMapMostCountedEntries = 1ll << 40;

// THE BOUNDS (ours, above)
unsigned long long const kAvPxMapMostProcessBytes32 = 768ull << 20;   // 768 MiB
unsigned long long const kAvPxMapMostProcessBytes64 = 4ull << 30;     // 4 GiB
unsigned long long const kAvPxMapMostProcessBytes = sizeof(void *) == 4 ? kAvPxMapMostProcessBytes32 : kAvPxMapMostProcessBytes64;

// THE PARTS' BYTES. A cell is one of the map's cells; a sheet's cell, one cell on one sheet; a tall texel, one texel of a picture of every sheet (water_tall.h:
// the map's cells across, by its rows along times the sheets, and an empty row between two sheets).
// the map's lists, a cell (avpx_weather_buildup.h AvPxBuildUpModule): groundY 4, faceX faceY faceZ 2 each, water 2, snow 2, open 1, under 1, underY 4, floor 4; and
// openFine and openTaper, 1 a subcell each, at 4 x 4 subcells a cell (water_map.cpp: fine is 4)
int const kAvPxMemoryMapACell = 4 + 3 * 2 + 2 + 2 + 1 + 1 + 4 + 4 + 2 * 16;
// THE FACES NEAR EACH CELL (water_map.cpp Bucket, counted before any is put: water_map_near.h): a cell's list (a std::vector's own size, 12 B in a 32-bit game, 24 in a
// 64-bit one), a face's number 4 a place in it, and each list that holds any a block of the heap of its own (at most one a place)
int const kAvPxMemoryHeapBlock = 16;   // ours: a block's own words on the heap, not measured
// the build-up's own lists, a cell (avpx_weather_buildup.cpp): waterDepth 8 and snowDepth 8 (doubles), snowShare 4, snowCap 4, relief 4
int const kAvPxMemoryBuildUpACell = 8 + 8 + 4 + 4 + 4;
// the under-cover pass's lists, a cell (water_map.h UnderCoverKept): has1 1, ground1 4, links.next 32 (two sheets by four sides, int32), nothingUnder 1, stopped 1,
// moreBelow 1, firstFaceY 4, second 4, roomOver 4
int const kAvPxMemoryUnderCoverACell = 1 + 4 + 32 + 1 + 1 + 1 + 4 + 4 + 4;
// the floors' sheets kept (water_map.h FloorsKept), with the floors asked: a sheet's cell: floors.has 1, floors.ground 4, floors.part 4, links.next 16 (four sides,
// int32), width 16, real 4, viewHas 1, viewY 4; a cell: floors.sky 4, underSheet 4, viewSky 4. (Its falls, two numbers a fall of its own, are few: the run counts them)
int const kAvPxMemoryFloorsASheetsCell = 1 + 4 + 4 + 16 + 16 + 4 + 1 + 4;
int const kAvPxMemoryFloorsACell = 4 + 4 + 4;
// the card's inputs (avpx_weather_buildup.h AvPxBuildUpCard): a sheet's cell: cells 16, next 16, width 16, and taps 16 when the sources are asked, parts 4 with the
// floors; a cell: lips 16, doors 4, and doorUnder 4 with the floors
int const kAvPxMemoryInputsASheetsCell = 16 + 16 + 16;
int const kAvPxMemoryInputsTapsASheetsCell = 16;
int const kAvPxMemoryInputsFloorsASheetsCell = 4;
int const kAvPxMemoryInputsACell = 16 + 4;
int const kAvPxMemoryInputsFloorsACell = 4;
// THE SENDING'S COPIES (snow_card_draw.cpp Ready), at their most, when the ghosts' sources are found: the map's lists made sound, copied (cells 16 and next 16 a
// sheet's cell; lips 16 and doors 4 a cell), noCells 1, tableSent 16 and landingsSent 16 a sheet's cell; the ghosts' partners 16 (int32), sources 4, named 4,
// floors.has 1, floors.ground 4, floors.part 4 and withGrounds 16 a sheet's cell, floors.sky 4 a cell; and the tall staging list of the picture being sent
// (SendTall: four numbers a tall texel, 16). (widthSent and doorCells, 16 a sheet's cell each, are let go before the ghosts' are made: the ghosts' are the most)
int const kAvPxMemorySendingASheetsCell = 16 + 16 + 1 + 16 + 16 + 16 + 4 + 4 + 1 + 4 + 4 + 16;
int const kAvPxMemorySendingACell = 16 + 4 + 4;
int const kAvPxMemorySendingATallTexel = 16;
// THE SENT PICTURES (snow_card_draw.cpp Send, D3DPOOL_MANAGED: a system copy in the game's memory and a copy on the card, each the picture's size), a tall texel:
// cells 16, lips 16, next 16, landings 16, widths 16, doors 16, ghosts 4, and cells sent again with the ghosts' grounds 16 (the first is let go after the second is
// made), and taps 16 when the sources are asked; a cell: twin 4 (the snow's own picture, the map's size). trailTwin is the trails' (below)
int const kAvPxMemorySentATallTexel = 16 + 16 + 16 + 16 + 16 + 16 + 4 + 16;
int const kAvPxMemorySentTapsATallTexel = 16;
int const kAvPxMemorySentACell = 4;
// THE PICTURES THE CARD DRAWS INTO (snow_card_draw.cpp MakeTarget, D3DPOOL_DEFAULT: on the card alone), a tall texel: state 4, scratch 4, read 16 (four numbers
// with the water's second), shed 4, flux 16, pairs 16, kinds 16, flow 16, tapAside 4, doorAside 4. Fixed in size: waves 2, a texel 16 (four 32-bit numbers at most);
// trail 2, a texel 4; and the sent trailTwin, a texel 4 (on the card and in its system copy)
int const kAvPxMemoryTargetsATallTexel = 4 + 4 + 16 + 4 + 16 + 16 + 16 + 16 + 4 + 4;
int const kAvPxMemoryWavesATexel = 2 * 16;
int const kAvPxMemoryTrailOnCardATexel = 2 * 4 + 4;
// the trails' window in the game's memory (avpx_weather_buildup.cpp AvPxTrail.top 2 and trailChange 4), and trailTwin's system copy 4, a texel
int const kAvPxMemoryTrailInGameATexel = 2 + 4 + 4;
// THE DEVELOPER'S MEASURE OF THE WATER'S FLOW (snow_card_draw.cpp AvPxSnowCard_TellWaterFlow, which plans for itself before it reads: the level's plan leaves it out),
// a tall texel at its most: water 4 and flux 16 copied off the card, each sheet's taken out of them with the cells' and the table's copies (held: cells 16, next 16,
// water 4, flux 16), read 16 and its sheets 16, and one system surface the picture's size at a time (ReadBack), 16
int const kAvPxMemoryReadBackATallTexel = 4 + 16 + 16 + 16 + 4 + 16 + 16 + 16 + 16;
// THE FLOORS' COUNT'S WORKING LISTS (water_map.cpp TellFloors and water_floor_sheets.h AvPxSheets_Make, with the floors asked), counted before any is made. A place:
// the place itself (AvPxSheetsPlace), given 1, sheetOfPlace 4, and its number in placesOfFace and in placesOverCell, 4 each. A face: the face itself (AvPxSheetsFace),
// its edges at the most (one a corner, each two corners of three ints and the face's number, 28 B), partOfFace 4, refusedOnce 1, its number in its part 4, beside's
// and placesOfFace's own lists with a neighbour's number a corner at the most, and at the most a part of its own (top 8, three flags 1 each, sheetOfPart 4, leftOut 1,
// facesOfPart's own list). A cell: skyPlace 4, firstUnderPlace 4, floorsOverCell 4, hasFirst 1, placesOverCell's own list. Each own list a block of the heap
inline unsigned long long AvPxMap_FloorsWorkBytes(unsigned long long places, unsigned long long faces, unsigned long long cells)
{
	unsigned long long const list = sizeof(std::vector<int>) + kAvPxMemoryHeapBlock;
	unsigned long long const place = sizeof(AvPxSheetsPlace) + 1 + 4 + 4 + 4;
	unsigned long long const face = sizeof(AvPxSheetsFace) + (unsigned long long)kAvPxSheetsMostCorners * (28 + 4) + 4 + 1 + 4 + 2 * list + (8 + 3 + 4 + 1 + list);
	unsigned long long const cell = 4 + 4 + 4 + 1 + list;

	return places * place + faces * face + cells * cell;
}
// IN NEITHER SUM, each for its reason: the card's stamps, bodies and glints (avpx_weather_buildup.h AvPxBuildUpCard): this frame's, each held to a fixed count;
// FloorsKept's underPolygons: a number a polygon of the level, not a cell's; its falls (above); the build-up's landings: this step's, a lip's each

// WHAT IS PLANNED FOR
struct AvPxMapMemoryAsk
{
	long long cellsX = 0, cellsZ = 0;   // the map's cells across x and along z
	bool toTheCard = true;              // the card takes the map (each side within AvPxMap_CellsAsideAllowed(), as the card's inputs ask: avpx_weather_buildup.cpp
	                                    // MakeCardInputs): its inputs, the under-cover pass, the floors, the sending's copies and the pictures are made. False: only
	                                    // the map's lists, the build-up's and the trails' (the default game's map past 512 a side, which the card never takes)
	int sheets = 1;                     // the sheets the card's lists and pictures are made for: 1 (snow), 2 (water under cover) or the floors' (to kAvPxTallMostSheets)
	bool underCover = false;            // the under-cover pass's lists (water on the card)
	bool floors = false;                // the floors' sheets kept (-dev -rendercardfloors)
	bool taps = false;                  // the sources' and drains' lists and picture (water_taps.h)
	bool readBack = false;              // the developer's measure of the flow reads the card's pictures back: asked by that measure alone, for its own plan
	long long trailSize = 0;            // the trails' window, texels a side (0: none)
	long long wavesSize = 0;            // the waves' window, texels a side (0: none)
	long long nearEntries = 0;          // the faces near each cell, as counted (water_map_near.h; 0: none)
	long long floorsPlaces = 0;         // the floors' count's working lists, as counted by its first pass (water_map.cpp TellFloors): its places,
	long long floorsFaces = 0;          // and its faces (0 and 0: none)
};

// THE PARTS, each named in the log
enum AvPxMapProcessPart
{
	kAvPxMapProcessMap,
	kAvPxMapProcessNear,
	kAvPxMapProcessBuildUp,
	kAvPxMapProcessUnderCover,
	kAvPxMapProcessFloors,
	kAvPxMapProcessFloorsWork,
	kAvPxMapProcessInputs,
	kAvPxMapProcessSending,
	kAvPxMapProcessSent,
	kAvPxMapProcessReadBack,
	kAvPxMapProcessTrails,
	kAvPxMapProcessParts
};

enum AvPxMapCardPart
{
	kAvPxMapCardTargets,
	kAvPxMapCardSent,
	kAvPxMapCardWavesAndTrails,
	kAvPxMapCardParts
};

inline const char *AvPxMap_ProcessPartName(int part)
{
	static const char *const names[kAvPxMapProcessParts] = { "the map's lists", "the faces near each cell", "the build-up's", "under cover", "the floors' sheets", "the floors' count's working lists", "the card's inputs",
		"the sending's copies", "the sent pictures' system copies", "the measure's read-back", "the trails' window" };

	return part >= 0 && part < kAvPxMapProcessParts ? names[part] : "";
}

inline const char *AvPxMap_CardPartName(int part)
{
	static const char *const names[kAvPxMapCardParts] = { "the pictures drawn into", "the sent pictures", "the waves and the trails" };

	return part >= 0 && part < kAvPxMapCardParts ? names[part] : "";
}

struct AvPxMapMemoryPlan
{
	bool known = false;   // false: the ask is no map's (a side under 1 or past the map's own bound, 2^21 cells; for the card, past the capacity a side; sheets outside 1 to
	                      // kAvPxTallMostSheets; a window past 4096; a count under 0 or past kAvPxMapMostCountedEntries): nothing of it is made
	unsigned long long process[kAvPxMapProcessParts] = {};
	unsigned long long card[kAvPxMapCardParts] = {};
	unsigned long long processBytes = 0, cardBytes = 0;
};

// THE PLAN for an ask: every part's bytes, and the two sums. 64-bit throughout: the largest ask (2^21 cells at 8 sheets) is about 10^10 bytes
inline AvPxMapMemoryPlan AvPxMap_PlanMemory(AvPxMapMemoryAsk const &ask)
{
	AvPxMapMemoryPlan plan;

	// (each side is held to the map's bound before the two are multiplied, so no product here can overflow)
	if (ask.cellsX < 1 || ask.cellsZ < 1 || ask.cellsX > kAvPxMapMostCells || ask.cellsZ > kAvPxMapMostCells || ask.cellsX * ask.cellsZ > kAvPxMapMostCells
		|| (ask.toTheCard && (ask.cellsX > kAvPxMapMostCellsAside || ask.cellsZ > kAvPxMapMostCellsAside)) || ask.sheets < 1 || ask.sheets > kAvPxTallMostSheets
		|| ask.trailSize < 0 || ask.trailSize > 4096 || ask.wavesSize < 0 || ask.wavesSize > 4096 || ask.nearEntries < 0 || ask.nearEntries > kAvPxMapMostCountedEntries
		|| ask.floorsPlaces < 0 || ask.floorsPlaces > kAvPxMapMostCountedEntries || ask.floorsFaces < 0 || ask.floorsFaces > kAvPxMapMostCountedEntries)
	{
		return plan;
	}

	unsigned long long const cells = (unsigned long long)ask.cellsX * (unsigned long long)ask.cellsZ;
	unsigned long long const sheets = (unsigned long long)ask.sheets;
	unsigned long long const sheetsCells = cells * sheets;
	// (the tall picture's texels: the map's cells across by every sheet's rows and an empty row between two: water_tall.h AvPxTall_Rows)
	unsigned long long const tall = (unsigned long long)ask.cellsX * ((unsigned long long)ask.cellsZ * sheets + sheets - 1u);
	unsigned long long const trail = (unsigned long long)ask.trailSize * (unsigned long long)ask.trailSize;
	unsigned long long const waves = (unsigned long long)ask.wavesSize * (unsigned long long)ask.wavesSize;
	unsigned long long const inputsASheetsCell = kAvPxMemoryInputsASheetsCell + (ask.taps ? kAvPxMemoryInputsTapsASheetsCell : 0) + (ask.floors ? kAvPxMemoryInputsFloorsASheetsCell : 0);
	unsigned long long const sentATallTexel = kAvPxMemorySentATallTexel + (ask.taps ? kAvPxMemorySentTapsATallTexel : 0);

	plan.known = true;
	plan.process[kAvPxMapProcessMap] = cells * kAvPxMemoryMapACell;
	plan.process[kAvPxMapProcessBuildUp] = cells * kAvPxMemoryBuildUpACell;
	plan.process[kAvPxMapProcessTrails] = trail * kAvPxMemoryTrailInGameATexel;
	plan.process[kAvPxMapProcessNear] = ask.nearEntries > 0 ? cells * (unsigned long long)sizeof(std::vector<int>) + (unsigned long long)ask.nearEntries * 4u
		+ (std::min)(cells, (unsigned long long)ask.nearEntries) * (unsigned long long)kAvPxMemoryHeapBlock : 0u;

	if (!ask.toTheCard)
	{
		for (unsigned long long const bytes : plan.process)
		{
			plan.processBytes += bytes;
		}

		return plan;
	}

	plan.process[kAvPxMapProcessUnderCover] = ask.underCover ? cells * kAvPxMemoryUnderCoverACell : 0u;
	plan.process[kAvPxMapProcessFloors] = ask.floors ? sheetsCells * kAvPxMemoryFloorsASheetsCell + cells * kAvPxMemoryFloorsACell : 0u;
	plan.process[kAvPxMapProcessFloorsWork] = ask.floorsPlaces + ask.floorsFaces > 0 ? AvPxMap_FloorsWorkBytes((unsigned long long)ask.floorsPlaces, (unsigned long long)ask.floorsFaces, cells) : 0u;
	plan.process[kAvPxMapProcessInputs] = sheetsCells * inputsASheetsCell + cells * (kAvPxMemoryInputsACell + (ask.floors ? kAvPxMemoryInputsFloorsACell : 0));
	plan.process[kAvPxMapProcessSending] = sheetsCells * kAvPxMemorySendingASheetsCell + cells * kAvPxMemorySendingACell + tall * kAvPxMemorySendingATallTexel;
	plan.process[kAvPxMapProcessSent] = tall * sentATallTexel + cells * kAvPxMemorySentACell;
	plan.process[kAvPxMapProcessReadBack] = ask.readBack ? tall * kAvPxMemoryReadBackATallTexel : 0u;
	plan.card[kAvPxMapCardTargets] = tall * kAvPxMemoryTargetsATallTexel;
	plan.card[kAvPxMapCardSent] = tall * sentATallTexel + cells * kAvPxMemorySentACell;
	plan.card[kAvPxMapCardWavesAndTrails] = waves * kAvPxMemoryWavesATexel + trail * kAvPxMemoryTrailOnCardATexel;

	for (unsigned long long const bytes : plan.process)
	{
		plan.processBytes += bytes;
	}

	for (unsigned long long const bytes : plan.card)
	{
		plan.cardBytes += bytes;
	}

	return plan;
}

// whether the game's memory takes the plan (a plan of no map never fits)
inline bool AvPxMap_ProcessFits(AvPxMapMemoryPlan const &plan)
{
	return plan.known && plan.processBytes <= kAvPxMapMostProcessBytes;
}

// whether the card takes it: cardFree is what the card says it has free (GetAvailableTextureMem); 0, the card said nothing, refuses nothing (above)
inline bool AvPxMap_CardFits(AvPxMapMemoryPlan const &plan, unsigned long long cardFree)
{
	return plan.known && (cardFree == 0u || plan.cardBytes <= cardFree);
}

// bytes in MiB for the log, rounded up, so a part that holds anything shows at least 1
inline std::string AvPxMap_MiB(unsigned long long bytes)
{
	return std::to_string((bytes + (1ull << 20) - 1u) >> 20);
}

// THE LOG'S WORDS for the process sum: "the process sum N MiB (the map's lists a, ...) against B MiB"
inline std::string AvPxMap_TellProcess(AvPxMapMemoryPlan const &plan)
{
	std::string parts;

	for (int p = 0; p < kAvPxMapProcessParts; p++)
	{
		parts += std::string(p == 0 ? "" : ", ") + AvPxMap_ProcessPartName(p) + " " + AvPxMap_MiB(plan.process[p]);
	}

	return "the process sum " + AvPxMap_MiB(plan.processBytes) + " MiB (" + parts + ") against " + AvPxMap_MiB(kAvPxMapMostProcessBytes) + " MiB";
}

// and for the card sum, with what the card said it has free (0: it said nothing)
inline std::string AvPxMap_TellCard(AvPxMapMemoryPlan const &plan, unsigned long long cardFree)
{
	std::string parts;

	for (int p = 0; p < kAvPxMapCardParts; p++)
	{
		parts += std::string(p == 0 ? "" : ", ") + AvPxMap_CardPartName(p) + " " + AvPxMap_MiB(plan.card[p]);
	}

	return "the card sum " + AvPxMap_MiB(plan.cardBytes) + " MiB (" + parts + ") against " + (cardFree == 0u ? std::string("what the card would not say") : AvPxMap_MiB(cardFree) + " MiB the card says it has free");
}
