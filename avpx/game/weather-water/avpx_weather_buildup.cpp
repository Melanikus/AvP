// See avpx_weather_buildup.h: the build-up maps of the rain and snow proof, made at the level's start from the roof maps and filled each frame.
// Written 2026-12-22 for the AvP port.

#include "3dc.h"
#include "module.h"
#include "logstring.h"

#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_data.h"
#include "avpx_rain_roofs.h"
#include "avpx_rain_world.h"
#include "avpx_weather_ask.h"
#include "avpx_weather_buildup.h"
#include "card_material.h"   // the card build-up's material, snow or water: the steps' numbers
#include "sky_volumes.h"   // AvPxSkyLevelPolygons: the level with its doors shut, read by the build-up as by the volumes and the cut
#include "snow_area.h"     // AvPxSnowCut_LetGo: the cut's meshes, let go of with the build-up at a level's end
#include "rock_bodies.h"   // which rock-rule faces are a boulder's (the ground's) and which a cliff's (walls)
#include "module_lid.h"    // a module's lid, and which modules can have one
#include "avpx_rain_doors.h"   // AvPxRainDoors::kMost: the doors a level's weather follows
#include "flood_snow_view.h"   // kFloodSnowMostCellsAside: the most cells a side the drawing (and so the card) takes
#include "snow_card.h"   // AvPxSnowCard_On: whether the card is stepped too, so the trails send it their presses
#include "snow_cover.h"   // AvPxSnowCover_Cut: water on the card needs the cut
#include "snow_tint.h"    // AvPxSnowProbe: -rendersnowprobe=x,z, the place the water twin's log looks round when it is given, and the walls left in the air near it
#include "water_under_cover.h"   // the table of neighbours when a cell has a ground under its cover
#include "water_taps.h"          // the water sources and drains a run asked: their cells and what each is sent
#include "water_column.h"        // the column of water drawn from each source to its floor: where each stands, from what laying the taps found
#include "water_floor_sheets.h"  // sheets by floors: every floor under a cell, its part and its sheet (counted at the level's start, for the log)
#include "sha256_stream.h"       // the map's sum, a developer's measure (AvPxBuildUp_MapSumAsked)

#include "strategy_def.h"   // the characters that leave prints: the active strategy blocks
#include "dynblock.h"
#include "bh_track.h"   // a track object's track: the window check takes it to its far end
#include "gamedef.h"        // Player
#include "inline.h"         // RotateVector: an object's shape turned as it lies

#include "platform_time.h"   // Platform_Ticks: the log's times

#include <algorithm>
#include <array>
#include <cstring>   // memcmp, memcpy: a mover's 8-letter name
#include <climits>
#include <cmath>
#include <cstdio>   // snprintf: the map's sum in hex
#include <deque>
#include <map>
#include <set>
#include <string>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)
#include "water_map.h"   // the water's map, made in one place
#include "water_map_near.h"   // AvPxMapNear_Cells: the cells a mover's face covers, as the buckets take them (a window made again)
#include "water_tall.h"       // AvPxTall_NameOfPlace: a place's name on the card, for where its water goes
#include "water_movers_frame.h"   // whether a listed mover moved, and whose window is made again this frame
#include "water_ready_places.h"   // what the map holds at each step of a mover's track, made when the level starts
#include "water_track_steps.h"    // and the steps along the track
#include "water_places_apart.h"   // the window check: two makings held by heights and joins

// THE MAP'S NAMES (water_map.h), named here so that this file's lines did not change when the map's code moved out (piece 2 of the water's sheets plan). A later
// piece writes WaterMap:: at the calls and drops this block, so the build-up names what it depends on
using WaterMap::Hash01;
using WaterMap::Smooth01;
using WaterMap::FaceOf;
using WaterMap::InsideFromAbove;
using WaterMap::LineMeets;
using WaterMap::IsModuleLid;
using WaterMap::TopFaceAt;
using WaterMap::UnderCoverKept;
using WaterMap::FloorsKept;
using WaterMap::TellUnderCoverAt;
using WaterMap::kSteepUp;
using WaterMap::MapMade;
using WaterMap::MakeTheMap;

std::vector<AvPxBuildUpModule> AvPxBuildUpModules;
std::vector<AvPxBuildUpLip> AvPxBuildUpLips;
std::vector<AvPxBuildUpFloor> AvPxBuildUpFloors;
std::vector<AvPxBuildUpWall> AvPxBuildUpWalls;
std::vector<AvPxBuildUpRock> AvPxBuildUpRocks;
std::vector<AvPxBuildUpWallTop> AvPxBuildUpWallTops;
std::vector<AvPxBuildUpBareFace> AvPxBuildUpBareFaces;

// the walls' top edges by the map's 1 m cells seen from above (THE STACKED FACES makes it with them), and the map's corner and cell it was made on
struct WallTopsMapPlace
{
	double originX, originZ, cell;
};

static std::map<std::pair<long long, long long>, std::vector<uint32_t>> &WallTopsInCell()
{
	static std::map<std::pair<long long, long long>, std::vector<uint32_t>> inCell;
	return inCell;
}

static WallTopsMapPlace &WallTopsPlace()
{
	static WallTopsMapPlace place = { 0.0, 0.0, 0.0 };
	return place;
}

// the listed rocks' faces (AvPxBuildUpRocks) by the same cells, made with the wall tops': each face in every cell its box touches (AvPxBuildUp_RockNear looks there)
static std::map<std::pair<long long, long long>, std::vector<uint32_t>> &RocksInCell()
{
	static std::map<std::pair<long long, long long>, std::vector<uint32_t>> inCell;
	return inCell;
}
AvPxTrailMap AvPxTrail;
std::vector<AvPxSnowBall> AvPxSnowBalls;
std::vector<AvPxSnowStretch> AvPxSnowStretches;
unsigned AvPxSnowBallsVersion = 0;
std::vector<AvPxBuildUpDoorBox> AvPxBuildUpDoorBoxes;
int AvPxBuildUpLayers = kAvPxBuildUpNone;
double AvPxBuildUpTime = 0.0;
AvPxBuildUpCard AvPxBuildUpCardInputs;
unsigned AvPxBuildUpLevel = 0;

namespace
{
	// THE MOVERS ON THE WATER'S LIST (AvPxBuildUp_Make; avpx_weather_buildup.h): each track object listed, by its strategy block's 8-letter name, where its
	// polygons lie on the list (first, how many) and the place they were listed at; and the places the window check asks movers to stand at, by name
	struct ListedMover
	{
		char name[8] = {};
		size_t first = 0, count = 0;
		int place[3] = { 0, 0, 0 };
		int turn[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };   // and how it was turned (its turn's matrix, as the game keeps it): a swinging door turns where it stands
		double radius = 0.0;   // the farthest corner of its faces from its place when listed, world units: how far a turn can carry a corner (water_movers_frame.h)
		int lastPlace[3] = { 0, 0, 0 }, lastTurn[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };   // its place and turn the frame before, and how many frames running it
		int keptFrames = 0;                                                             // kept them (at rest: water_movers_frame.h)
		std::string title;        // its name in the level, made plain for the log
		bool followed = true;     // whether its window is made again when it moves (AvPxBuildUp_MoversFrameOnly)
		long long movesSeen = 0, movesAtRest = 0, windowsMade = 0;   // the frames it was counted as moved, those of them only by its rest, and its windows (the log)
		double mostPlace = 0.0, mostCarried = 0.0;                   // the farthest a counted move took its place along an axis, and its turn a corner, world units
	};

	// A TURN'S NINE NUMBERS, as a listed mover keeps them (water_movers_frame.h)
	void TurnOf(MATRIXCH const &m, int turn[9])
	{
		int const numbers[9] = { m.mat11, m.mat12, m.mat13, m.mat21, m.mat22, m.mat23, m.mat31, m.mat32, m.mat33 };

		for (int i = 0; i < 9; i++)
		{
			turn[i] = numbers[i];
		}
	}

	struct MoverPlace
	{
		std::string name;
		std::array<int, 3> place;
	};

	std::vector<ListedMover> &ListedMovers()
	{
		static std::vector<ListedMover> movers;
		return movers;
	}

	int const kAvPxMoverMostSectionsRanged = 64;   // (ours) a track's sections whose ends widen the card's range of heights: the level's own number is not trusted (Tao 3)

	std::vector<MoverPlace> &MoverPlacesAsked()
	{
		static std::vector<MoverPlace> asked;
		return asked;
	}

	// a strategy block's 8-letter name, as the log says it: its eight bytes in hex (the game's names are numbers, not words)
	std::string NameInHex(char const name[8])
	{
		char text[17];

		for (int i = 0; i < 8; i++)
		{
			snprintf(text + 2 * i, 3, "%02x", (unsigned)(unsigned char)name[i]);
		}

		return std::string(text, 16);
	}

	// whether the check asks the mover of this name to stand somewhere, and where
	bool MoverPlaceAsked(char const name[8], int place[3])
	{
		for (MoverPlace const &m : MoverPlacesAsked())
		{
			if (m.name.size() == 8u && memcmp(m.name.data(), name, 8u) == 0)
			{
				place[0] = m.place[0];
				place[1] = m.place[1];
				place[2] = m.place[2];
				return true;
			}
		}

		return false;
	}

	double const kGravity = 9810.0;          // world units (mm) per second per second
	double subStep = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow).stepSeconds;   // the build-up moves in steps of this many seconds, whatever the frame rate (the material's: card_material.h; set at the level's start)
	double const kFloodSpread = 0.12;        // the share of a surface difference that moves to a neighbour in one step (4 neighbours: stable below 0.25)
	int cardMaterialKind = kAvPxCardMaterialSnow;   // which material this level's card build-up has (card_material.h): snow unless water was asked for and could be had
	double waterRainMmPerHour = 0.0;         // the water's own rain this level (card_material.h; 0: the build-up's own full-depth rate)
	long long levelLeastY = 1, levelMostY = 0;   // the level's own lowest and highest corner, of every polygon the map is made from (least over most: none yet); the card's inputs carry it
	bool waterMaterial = false;              // the card's material is water this level (card_material.h): snow's machinery for the card (its maps, inputs and ground pass); the processor steps neither flood nor snow for it
	bool cardLaidByFloors = false;           // the card's lists were laid by the level's floors this level (MakeCardInputs): the drawing is handed the floors exactly then, and a place's sheet is
	                                         // read by them (AvPxBuildUp_FloorSheets, AvPxBuildUp_WaterSheetAt), so the card and the drawing always hold the same sheets
	double const kOverLip = 0.35;            // the share of a high cell's water that goes over each of its lips in one step
	long long const kMostMapReads = 1LL << 26;   // the other maps read while the neighbours are found, for the whole make (Tao 3: a hostile level of many
	                                             // thin modules costs no more than this at its load); past it a border cell finds no neighbour
	int mostSubSteps = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow).mostSteps;   // a long frame (a load, a pause) moves at most this many steps, so it never stalls
	int cardClock = 1;                       // how many times as fast as real time the card's water lives (card_material.h THE WATER'S CLOCK; 1 unless -dev -rendercardclock=N; set at the level's start)

	// What one step holds that the readers don't need: the depths in fractions of a unit, and what is still falling off each lip
	struct Falling
	{
		double arrives;   // AvPxBuildUpTime when it lands
		double water, snow;
	};

	// snow that fell off a lip this step, landing on its low cell once every lip has given its own (StepNow)
	struct SnowLanding
	{
		int module, cell;
		double snow;
	};

	std::vector<SnowLanding> landings;

	std::vector<std::vector<double> > waterDepth, snowDepth;   // per module, per cell
	std::vector<std::vector<float> > snowShare;               // per module, per cell: how much of the snowfall lands there (0.5 to 1.5), fixed
	std::vector<std::vector<float> > snowCap;                 // per module, per cell: the most snow it holds (more in a drift against a wall)
	std::vector<std::vector<float> > relief;                  // per module, per cell: the ground's small unevenness for the water, -50 to +50 units, fixed
	double kSnowSpread = 0.02;
	double meanSnow = 0.0, meanWater = 0.0;   // over the open cells, after each step: the depth of a floor with no cell near it

	// How wide a face is, across the way out of it (ox, oz), in world units
	double FaceWidth(AlienWaysPolygon const &p, double ox, double oz)
	{
		double low = 0.0, high = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			double const along = -oz * p.x[i] + ox * p.z[i];
			low = i == 0 ? along : std::min(low, along);
			high = i == 0 ? along : std::max(high, along);
		}

		return high - low;
	}

	// SPOTS THAT GROW AND JOIN (2026-12-22: the snow builds up as many little spots that grow and join, not one even sheet): how much
	// of the snowfall lands on a cell, from a fixed noise of the world's x, z (bumps about 4 m and 1.5 m apart), 0.5 to 1.5 times the even share. The
	// world's own place decides it, so two modules side by side agree at their border
	float SnowShareAt(double x, double z)
	{
		double const n = 0.65 * Smooth01(x, z, 4000.0) + 0.35 * Smooth01(x + 7919.0, z - 3571.0, 1500.0);
		return (float)(0.5 + n);
	}
	std::vector<std::deque<Falling> > falling;               // per lip

	// Two cells of different maps side by side within a step: water runs between them as between two cells of one map
	struct Link
	{
		int m1, c1, m2, c2;
	};

	std::vector<Link> links;
	double rate = 0.0;                                       // depth added each second (full depth in 3600 / N seconds)
	double owed = 0.0;                                       // seconds not yet stepped

	// The floor an open cell's line landed on: the polygon facing up whose plane is at the cell's stop under its middle, and the way it faces. Its
	// place in polygons, or -1 when the line met none there (it fell to the module's bottom: no floor, so the cell holds nothing)
	int FacingAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double groundY, int16_t face[3], bool *fromBelow)
	{
		face[0] = 0;
		face[1] = -1000;
		face[2] = 0;

		if (fromBelow)
		{
			*fromBelow = false;
		}

		// The roof map's own rule (avpx_rain_roofs.cpp RoofsMake, FROM THE SKY): the first face met is the landing, whichever way it faces, so a face
		// down there is the back of a one-sided roof (drawn only from below) and holds snow on its top all the same. A face up wins at the same height
		// (a slab's top), as the roof map has it
		int found = -1;
		bool foundUp = false;

		for (int k : nearby)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
			{
				continue;
			}

			double n[3];
			FaceOf(p, n);

			if (std::fabs(n[1]) < 1e-6)
			{
				continue;
			}

			double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
			bool const up = p.up > 0.0f;

			if (std::fabs(y - groundY) <= 3.0 && (found < 0 || (up && !foundUp)))
			{
				double const s = n[1] > 0.0 ? -1.0 : 1.0;   // the way out of its top side: y < 0 (y grows down)
				face[0] = (int16_t)std::lround(s * n[0] * 1000.0);
				face[1] = (int16_t)std::lround(s * n[1] * 1000.0);
				face[2] = (int16_t)std::lround(s * n[2] * 1000.0);
				found = k;
				foundUp = up;
			}
		}

		if (found >= 0 && fromBelow)
		{
			*fromBelow = !foundUp;
		}

		return found;
	}
}

float AvPxBuildUp_DepthAt(int floor, double x, double z, int layer)
{
	// The floor's own height over (x, z), from the plane of its corners (Newell's sum, as FaceOf)
	if (floor < 0 || (size_t)floor >= AvPxBuildUpFloors.size())
	{
		return 0.0f;
	}

	AvPxBuildUpFloor const &f = AvPxBuildUpFloors[(size_t)floor];
	double n[3] = { 0.0, 0.0, 0.0 };

	for (int i = 0; i < f.corners; i++)
	{
		int const j = (i + 1) % f.corners;
		n[0] += (double)(f.y[i] - f.y[j]) * (double)(f.z[i] + f.z[j]);
		n[1] += (double)(f.z[i] - f.z[j]) * (double)(f.x[i] + f.x[j]);
		n[2] += (double)(f.x[i] - f.x[j]) * (double)(f.y[i] + f.y[j]);
	}

	if (std::fabs(n[1]) < 1e-9)
	{
		return 0.0f;
	}

	double const floorY = f.y[0] - (n[0] * (x - f.x[0]) + n[2] * (z - f.z[0])) / n[1];

	// THE DEPTH BELONGS TO THE CELLS, not to a floor: the cell under the point, whichever floor its line landed on, when its ground is within a
	// step of this floor's height there (a spot runs across two floors that meet). A FLOOR IS NEVER BARE FOR WANT OF A CELL: when the cell under it
	// isn't one, the nearest that is, in squares out to kReach cells, and past those the mean depth of every open cell
	int const kReach = 6;

	for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
	{
		int const cx0 = (int)std::floor((x - m.originX) / m.cellSize), cz0 = (int)std::floor((z - m.originZ) / m.cellSize);

		for (int ring = 0; ring <= kReach; ring++)
		{
			long long bestDistance = -1;
			size_t best = 0;

			for (int dz = -ring; dz <= ring; dz++)
			{
				for (int dx = -ring; dx <= ring; dx++)
				{
					if (std::max(std::abs(dx), std::abs(dz)) != ring)
					{
						continue;   // only the square's rim: the inside was read at a smaller ring
					}

					int const cx = cx0 + dx, cz = cz0 + dz;

					if (cx < 0 || cz < 0 || cx >= m.cellsX || cz >= m.cellsZ)
					{
						continue;
					}

					size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
					long long const distance = (long long)dx * dx + (long long)dz * dz;

					if (m.open[c] && std::fabs((double)m.groundY[c] - floorY) <= kAvPxBuildUpStep && (bestDistance < 0 || distance < bestDistance))
					{
						bestDistance = distance;
						best = c;
					}
				}
			}

			if (bestDistance >= 0)
			{
				return (float)((layer & kAvPxBuildUpSnow) ? m.snow[best] : m.water[best]);
			}
		}
	}

	return (float)((layer & kAvPxBuildUpSnow) ? meanSnow : meanWater);
}

namespace
{

	UnderCoverKept underCover;

	FloorsKept floorsKept;

	// THE GROUND UNDER THE SKY, ONE LOOKUP FOR THE BALLS AND THE DUSTY STREAM: the first face a line from the sky meets going down at (x, z) (TopFaceAt),
	// over the level's polygons and the map's per-cell lists of the polygons near each cell. During the make it reads the make's own lists; at the
	// make's end they are kept (moved, not copied) for the level, so the stream's lips, made later with the cut, ask the very same ground as the balls
	// (one source: the two can't disagree on an edge). Freed when the next level's make starts, as the build-up's own lists are; held until then.
	struct GroundView
	{
		std::vector<AlienWaysPolygon> const *polygons;
		std::vector<std::vector<int> > const *buckets;   // per cell (z * cellsX + x): the polygons near it
		double originX, originZ, cell;
		long long cellsX, cellsZ;
		double lineStart, bottom;                         // the line goes from the sky (lineStart) down to bottom (y grows down)
	};

	std::vector<AlienWaysPolygon> keptPolygons;
	std::vector<std::vector<int> > keptBuckets;
	std::map<int, int> keptFloorOf;   // the level's polygon -> its entry in AvPxBuildUpFloors, as the make left it: a window made again lists a new floor face after them
	bool cardInputsQuiet = false;     // MakeCardInputs says nothing: a window made again makes the card's lists again on frames a mover moves

	// the card's inputs' lines in the log, said only when the whole map is made
	void CardSay(std::string const &line)
	{
		if (!cardInputsQuiet)
		{
			LogString(line);
		}
	}

	// THE CARD'S LISTS ARE THE MAP'S SIZE, the ones a window made again reads by a cell's number: a sheet of cells and of the table four numbers a cell each (the
	// table, when there is one, a sheet for every sheet of cells), the map's own number of cells across and down
	bool CardListsWhole(AvPxBuildUpCard const &card, int mapX, int mapZ, size_t cells)
	{
		bool whole = card.cellsX == mapX && card.cellsZ == mapZ && !card.cells.empty() && (card.next.empty() || card.next.size() == card.cells.size());

		for (std::vector<float> const &sheet : card.cells)
		{
			whole = whole && sheet.size() == cells * 4u;
		}

		for (std::vector<float> const &sheet : card.next)
		{
			whole = whole && sheet.size() == cells * 4u;
		}

		return whole;
	}

	// WHICH CELLS A LIST CHANGED IN, for a window made again (and its check): a and b, stride numbers a cell, held number by number by their bytes; flag is raised
	// in changed (a cell each) where one differs. A list longer than the cells is a list a sheet, one after another (the lips by place). One of another length changes
	// every cell
	template <typename T>
	void CellsChanged(std::vector<T> const &a, std::vector<T> const &b, size_t stride, unsigned flag, std::vector<unsigned> *changed)
	{
		if (a.size() != b.size())
		{
			for (unsigned &cell : *changed)
			{
				cell |= flag;
			}

			return;
		}

		for (size_t i = 0; i < a.size(); i++)
		{
			if (!changed->empty() && memcmp(&a[i], &b[i], sizeof(T)) != 0)
			{
				(*changed)[(i / stride) % changed->size()] |= flag;
			}
		}
	}

	// and the same for a list a sheet (a sheet one has and the other has not: every cell)
	template <typename T>
	void SheetsChanged(std::vector<std::vector<T> > const &a, std::vector<std::vector<T> > const &b, size_t stride, unsigned flag, std::vector<unsigned> *changed)
	{
		std::vector<T> const none;

		for (size_t s = 0; s < std::max(a.size(), b.size()); s++)
		{
			CellsChanged(s < a.size() ? a[s] : none, s < b.size() ? b[s] : none, stride, flag, changed);
		}
	}

	// THE LAST WINDOW MADE AGAIN, measured (for the window check's line): the processor's ms it took, the moves it named, and the places that found no place to
	// send their water to
	struct LastWindow
	{
		double ms = 0.0;
		long long moves = 0, movedNowhere = 0;
	};
	LastWindow lastWindow;
	// THE MOVERS' PLACES MADE READY at the level's start (AvPxBuildUp_MakeReadyPlaces), and each listed mover's steps (none: it stays as the level starts)
	struct ReadyKept
	{
		AvPxReadyPlaces places;
		std::vector<std::vector<AvPxTrackStep> > stepsOf;
	};
	ReadyKept readyKept;
	bool windowRefusalSaid = false;   // a window of the map not made again, and why: said once a level (let go with it)
	GroundView keptGround = { nullptr, nullptr, 0.0, 0.0, 0.0, 0, 0, 0.0, 0.0 };

	// The ground's y at (x, z) by view v: false where there is none to find (no lists, a place that is no number or off the map, no face under the
	// sky there). The place is checked before it becomes a cell (Tao 3: a caller's numbers are not trusted)
	bool GroundAtIn(GroundView const &v, double x, double z, double *groundY)
	{
		if (!v.polygons || !v.buckets || !groundY || IsNaN(v.cell) || !(v.cell > 0.0) || !IsRealNumber(x) || !IsRealNumber(z))
		{
			return false;
		}

		double const fx = std::floor((x - v.originX) / v.cell), fz = std::floor((z - v.originZ) / v.cell);

		if (!IsRealNumber(fx) || !IsRealNumber(fz) || !(fx >= 0.0 && fz >= 0.0 && fx < (double)v.cellsX && fz < (double)v.cellsZ))
		{
			return false;
		}

		size_t const c = (size_t)((long long)fz * v.cellsX + (long long)fx);

		if (c >= v.buckets->size())
		{
			return false;
		}

		int16_t face[3];
		bool fromBelow = false;
		long long lids = 0;

		return TopFaceAt(*v.polygons, (*v.buckets)[c], x, z, v.lineStart, v.bottom, groundY, face, &fromBelow, &lids) >= 0;
	}

	// DOES THE FLOOR REALLY DROP AWAY at an edge (x, z) whose own height is edgeY, going out along (outX, outZ): the ground kAvPxEdgeLookOut out is
	// kAvPxEdgeDropsFrom or more below the edge. No ground found out there is no drop. On the floor's own height a smooth run of ground floors can't pass
	// (a floor is at most about 55 degrees, kSteepUp; this needs about 56): what passes is a hard angle, a floor's end over a drop
	bool DropsAwayIn(GroundView const &v, double x, double z, double edgeY, double outX, double outZ, double *footY)
	{
		double foot = 0.0;
		bool const found = GroundAtIn(v, x + outX * (double)kAvPxEdgeLookOut, z + outZ * (double)kAvPxEdgeLookOut, &foot);

		if (footY)
		{
			*footY = foot;
		}

		return found && foot - edgeY >= (double)kAvPxEdgeDropsFrom;
	}
}

namespace
{
	// THE TRAILS' OWN STATE: each texel's change to the snow's top in mm (less than 0: pressed in; more: a rim), and each walker's last print
	std::vector<float> trailChange;

	struct Walker
	{
		double x = 0.0, z = 0.0;   // where its last print was made
		bool left = false;         // which foot is next
		unsigned seen = 0;         // the frame it was last seen on the ground
	};

	std::map<void const *, Walker> walkers;
	unsigned trailFrames = 0;
	long long printsMade = 0, printsOnNoSnow = 0, walkersSeen = 0, playerOnFloor = 0, playerSeen = 0, objectsStamped = 0, objectsPastCap = 0;   // for the log, every 300 frames

	// How each kind of character walks: the length of its stride, its foot's length and width, how far a foot is to the side of its middle (mm)
	struct Gait
	{
		double stride, length, width, side;
	};

	bool GaitOf(int type, Gait *gait)
	{
		switch (type)
		{
			case I_BehaviourMarinePlayer:
			case I_BehaviourPredatorPlayer:
			case I_BehaviourMarine:
			case I_BehaviourPredator:
			case I_BehaviourNetGhost:
				*gait = { 700.0, 340.0, 190.0, 160.0 };   // a boot in snow leaves a print wider than the boot
				return true;
			case I_BehaviourAlienPlayer:
			case I_BehaviourAlien:
			case I_BehaviourPredatorAlien:
				*gait = { 500.0, 260.0, 170.0, 180.0 };
				return true;
			case I_BehaviourQueenAlien:
				*gait = { 1400.0, 700.0, 400.0, 600.0 };
				return true;
			case I_BehaviourXenoborg:
				*gait = { 900.0, 420.0, 260.0, 300.0 };
				return true;
			case I_BehaviourFaceHugger:
				*gait = { 150.0, 90.0, 90.0, 40.0 };
				return true;
			default:
				return false;
		}
	}

	// WHAT THE TRAILS SEND THE CARD (AvPxBuildUpCard): only with the card on (-dev -rendersnowcard) and a map it steps, so nothing piles up unsent
	template <typename Change>
	void SendToCard(Change change)
	{
		if (AvPxSnowCard_On() && AvPxBuildUpCardInputs.made)
		{
			change(AvPxBuildUpCardInputs);
		}
	}

	// one press sent, or counted past the frame's cap
	void StampToCard(AvPxBuildUpCardStamp const &stamp)
	{
		SendToCard([&](AvPxBuildUpCard &card)
		{
			if ((int)card.stamps.size() < kAvPxCardMostStamps)
			{
				card.stamps.push_back(stamp);
			}
			else
			{
				card.stampsDropped++;
			}
		});
	}

	// The snow lying at a place of the world (mm), from the build-up's cell there
	double SnowAt(double x, double z)
	{
		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			int const cx = (int)std::floor((x - m.originX) / m.cellSize), cz = (int)std::floor((z - m.originZ) / m.cellSize);

			if (cx >= 0 && cz >= 0 && cx < m.cellsX && cz < m.cellsZ && m.open[(size_t)cz * (size_t)m.cellsX + (size_t)cx])
			{
				return m.snow[(size_t)cz * (size_t)m.cellsX + (size_t)cx];
			}
		}

		return 0.0;
	}

	// One foot pressed into the snow: an ellipse along the way it walks (dirX, dirZ: unit), pressed in by press mm, with a rim rim mm high round it
	void StampFoot(double x, double z, double dirX, double dirZ, double length, double width, double press, double rim)
	{
		int const size = AvPxTrail.size;
		double const cell = AvPxTrail.cellSize, a = length * 0.5, b = width * 0.5, rimShare = 0.45;
		double const reach = (a > b ? a : b) * (1.0 + rimShare) + cell;
		int const tx0 = (int)std::floor((x - reach - AvPxTrail.originX) / cell), tx1 = (int)std::floor((x + reach - AvPxTrail.originX) / cell);
		int const tz0 = (int)std::floor((z - reach - AvPxTrail.originZ) / cell), tz1 = (int)std::floor((z + reach - AvPxTrail.originZ) / cell);

		for (int tz = std::max(0, tz0); tz <= std::min(size - 1, tz1); tz++)
		{
			for (int tx = std::max(0, tx0); tx <= std::min(size - 1, tx1); tx++)
			{
				double const px = AvPxTrail.originX + (tx + 0.5) * cell - x, pz = AvPxTrail.originZ + (tz + 0.5) * cell - z;
				double const u = px * dirX + pz * dirZ, v = -px * dirZ + pz * dirX;
				double const e = std::sqrt((u / a) * (u / a) + (v / b) * (v / b));
				float &change = trailChange[(size_t)tz * (size_t)size + (size_t)tx];

				// A SOFT PRINT: a bowl a little deeper at its middle, its wall easing up from 55% of the way out to the edge, and the snow pushed up round it
				// in a rounded rim, highest just past the edge; one smooth profile, so up close a print is no blob of texels
				auto ease = [](double from, double to, double at) { double s = (at - from) / (to - from); s = s < 0.0 ? 0.0 : (s > 1.0 ? 1.0 : s); return s * s * (3.0 - 2.0 * s); };
				double const value = -press * (1.0 - 0.25 * e * e) * (1.0 - ease(0.55, 1.0, e)) + rim * ease(0.8, 1.05, e) * (1.0 - ease(1.05, 1.0 + rimShare, e));

				if (value < 0.0)
				{
					change = (float)std::min((double)change, value);
				}
				else if (value > 0.0 && change >= 0.0f)
				{
					change = (float)std::max((double)change, value);
				}
			}
		}
	}

	// The ground's y at a place of the world (the build-up's open cell there); false where there is none
	bool GroundAt(double x, double z, double *y)
	{
		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			int const cx = (int)std::floor((x - m.originX) / m.cellSize), cz = (int)std::floor((z - m.originZ) / m.cellSize);

			if (cx >= 0 && cz >= 0 && cx < m.cellsX && cz < m.cellsZ && m.open[(size_t)cz * (size_t)m.cellsX + (size_t)cx])
			{
				*y = m.groundY[(size_t)cz * (size_t)m.cellsX + (size_t)cx];
				return true;
			}
		}

		return false;
	}

	// AN OBJECT'S PLACE IN THE SNOW: its shape's floor rectangle (centre cx, cz; its two half-sides along the unit ways (ax, az) and (bx, bz), mm) kept
	// clear of snow while it lies there (pressed down to the snow lying round it), with the snow built up in a rim against its sides
	void StampObject(double cx, double cz, double ax, double az, double halfA, double bx, double bz, double halfB, double press, double rim)
	{
		int const size = AvPxTrail.size;
		double const cell = AvPxTrail.cellSize, rimWidth = 150.0;
		double const reach = halfA + halfB + rimWidth + cell;
		int const tx0 = (int)std::floor((cx - reach - AvPxTrail.originX) / cell), tx1 = (int)std::floor((cx + reach - AvPxTrail.originX) / cell);
		int const tz0 = (int)std::floor((cz - reach - AvPxTrail.originZ) / cell), tz1 = (int)std::floor((cz + reach - AvPxTrail.originZ) / cell);
		auto ease = [](double from, double to, double at) { double s = (at - from) / (to - from); s = s < 0.0 ? 0.0 : (s > 1.0 ? 1.0 : s); return s * s * (3.0 - 2.0 * s); };

		for (int tz = std::max(0, tz0); tz <= std::min(size - 1, tz1); tz++)
		{
			for (int tx = std::max(0, tx0); tx <= std::min(size - 1, tx1); tx++)
			{
				double const px = AvPxTrail.originX + (tx + 0.5) * cell - cx, pz = AvPxTrail.originZ + (tz + 0.5) * cell - cz;
				double const u = std::fabs(px * ax + pz * az) - halfA, v = std::fabs(px * bx + pz * bz) - halfB;
				double const outside = std::max(u, v);   // mm past the rectangle's nearer side (less than 0: inside)
				double const value = -press * (1.0 - ease(-60.0, 0.0, outside)) + rim * ease(-20.0, 20.0, outside) * (1.0 - ease(20.0, rimWidth, outside));
				float &change = trailChange[(size_t)tz * (size_t)size + (size_t)tx];

				if (value < 0.0)
				{
					change = (float)std::min((double)change, value);
				}
				else if (value > 0.0 && change >= 0.0f)
				{
					change = (float)std::max((double)change, value);
				}
			}
		}
	}

	// Each frame: the window follows the player, every character on the ground leaves a print at each stride, and the prints fill back with the
	// snowfall (rate: mm a second). The values the readers see are written when anything moved
	void TrailFrame(double seconds)
	{
		int const size = AvPxTrail.size;

		if (size <= 0 || trailChange.size() != (size_t)size * (size_t)size || !(AvPxBuildUpLayers & kAvPxBuildUpSnow))
		{
			return;
		}

		trailFrames++;
		bool moved = false;
		double const cell = AvPxTrail.cellSize, half = 0.5 * size * cell;

		// THE WINDOW follows the player: once the player is within 5 m of an edge, the window is centred on the player again, by whole texels
		if (Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr)
		{
			double const px = Player->ObStrategyBlock->DynPtr->Position.vx, pz = Player->ObStrategyBlock->DynPtr->Position.vz;

			if (std::fabs(px - (AvPxTrail.originX + half)) > half - 5000.0 || std::fabs(pz - (AvPxTrail.originZ + half)) > half - 5000.0)
			{
				int const newX = (int)(std::floor((px - half) / cell) * cell), newZ = (int)(std::floor((pz - half) / cell) * cell);
				int const shiftX = (newX - AvPxTrail.originX) / (int)cell, shiftZ = (newZ - AvPxTrail.originZ) / (int)cell;
				std::vector<float> shifted((size_t)size * (size_t)size, 0.0f);

				for (int tz = 0; tz < size; tz++)
				{
					int const from = tz + shiftZ;

					if (from < 0 || from >= size)
					{
						continue;
					}

					for (int tx = 0; tx < size; tx++)
					{
						int const fromX = tx + shiftX;

						if (fromX >= 0 && fromX < size)
						{
							shifted[(size_t)tz * (size_t)size + (size_t)tx] = trailChange[(size_t)from * (size_t)size + (size_t)fromX];
						}
					}
				}

				trailChange.swap(shifted);
				AvPxTrail.originX = newX;
				AvPxTrail.originZ = newZ;
				SendToCard([&](AvPxBuildUpCard &card) { card.trailShiftX += shiftX; card.trailShiftZ += shiftZ; });
				moved = true;
			}
		}

		// THE PRINTS: every character standing on the ground, at each stride, one foot after the other, to the side of its way
		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
			Gait gait;

			if (sb && Player && sb == Player->ObStrategyBlock)
			{
				playerSeen++;
				playerOnFloor += sb->DynPtr && sb->DynPtr->IsInContactWithFloor ? 1 : 0;
			}

			if (!sb || !sb->DynPtr || !GaitOf((int)sb->I_SBtype, &gait) || !sb->DynPtr->IsInContactWithFloor)
			{
				continue;
			}

			walkersSeen++;

			double const x = sb->DynPtr->Position.vx, z = sb->DynPtr->Position.vz;
			Walker &w = walkers[(void const *)sb];

			if (w.seen == 0 || trailFrames - w.seen > 30)
			{
				w.x = x;   // new, or back on the ground after a while: its first print is a stride on
				w.z = z;
			}

			w.seen = trailFrames;
			double const dx = x - w.x, dz = z - w.z, travelled = std::sqrt(dx * dx + dz * dz);

			if (travelled < gait.stride)
			{
				continue;
			}

			double const dirX = dx / travelled, dirZ = dz / travelled, side = w.left ? -1.0 : 1.0;
			double const footX = x - dirZ * side * gait.side, footZ = z + dirX * side * gait.side;
			double const snow = SnowAt(footX, footZ);

			// the card is sent every stride, and decides by its own snow there (the press below is the same: 85% of the snow, a rim 12% of it, at most
			// 30 mm, nothing on 4 mm or less)
			StampToCard({ 0, (float)footX, (float)footZ, (float)dirX, (float)dirZ, (float)-dirZ, (float)dirX, (float)(gait.length * 0.5), (float)(gait.width * 0.5),
				0.85f, 0.0f, 0.12f, 30.0f, 4.0f });

			if (snow > 4.0)
			{
				StampFoot(footX, footZ, dirX, dirZ, gait.length, gait.width, snow * 0.85, std::min(30.0, snow * 0.12));
				moved = true;
				printsMade++;
			}
			else
			{
				printsOnNoSnow++;
			}

			w.left = !w.left;
			w.x = x;
			w.z = z;
		}

		// THE OBJECTS LYING ON THE SNOW (2026-12-22): every object with a shape that rests on the ground (a pickup, a crate, a body, anything that is
		// not a walker) keeps its floor rectangle clear of snow while it lies there, with the snow built up against its sides. Taken away, moved or
		// destroyed, it is stamped no more: its bare shape stays where it lay, rim and all, and fills back slowly like a print. Only those in the
		// trail map's window, the nearest kMostObjects of them each frame (Tao 3: a level with thousands of objects costs no more than that)
		// (every 4 frames: the snow rises little in between, and the map is written again only then)
		if ((trailFrames % 4u) == 0u)
		{
			int const kMostObjects = 512;
			double const windowX = AvPxTrail.originX + half, windowZ = AvPxTrail.originZ + half;
			std::vector<std::pair<double, STRATEGYBLOCK const *> > lying;

			for (int i = 0; i < NumActiveStBlocks; i++)
			{
				STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
				Gait gait;

				if (!sb || !sb->SBdptr || GaitOf((int)sb->I_SBtype, &gait) || (Player && sb == Player->ObStrategyBlock))
				{
					continue;   // no shape, or a walker (its feet are its prints)
				}

				DISPLAYBLOCK const *const db = sb->SBdptr;
				double const dx = db->ObWorld.vx - windowX, dz = db->ObWorld.vz - windowZ;

				if (std::fabs(dx) < half && std::fabs(dz) < half)
				{
					lying.push_back(std::make_pair(dx * dx + dz * dz, sb));
				}
			}

			if ((int)lying.size() > kMostObjects)
			{
				std::nth_element(lying.begin(), lying.begin() + kMostObjects, lying.end());
				objectsPastCap += (long long)lying.size() - kMostObjects;
				lying.resize((size_t)kMostObjects);
			}

			for (auto const &entry : lying)
			{
				DISPLAYBLOCK *const db = entry.second->SBdptr;
				double const halfX = 0.5 * (db->ObMaxX - db->ObMinX), halfZ = 0.5 * (db->ObMaxZ - db->ObMinZ);

				// a shape with no floor to speak of, or one too big to be an object lying about (a lift, a platform)
				if (halfX < 20.0 || halfZ < 20.0 || halfX * halfZ * 4.0 > 9.0e6)
				{
					continue;
				}

				// its floor rectangle's middle and its two sides' ways, turned as the object is (the game's own turn, RotateVector)
				VECTORCH middle = { (db->ObMaxX + db->ObMinX) / 2, db->ObMaxY, (db->ObMaxZ + db->ObMinZ) / 2 };
				VECTORCH sideA = { 1000, 0, 0 }, sideB = { 0, 0, 1000 };
				RotateVector(&middle, &db->ObMat);
				RotateVector(&sideA, &db->ObMat);
				RotateVector(&sideB, &db->ObMat);
				double const x = db->ObWorld.vx + middle.vx, y = db->ObWorld.vy + middle.vy, z = db->ObWorld.vz + middle.vz;
				double const lenA = std::sqrt((double)sideA.vx * sideA.vx + (double)sideA.vz * sideA.vz), lenB = std::sqrt((double)sideB.vx * sideB.vx + (double)sideB.vz * sideB.vz);
				double ground = 0.0;

				// resting on the ground: its lowest point within 30 cm of the ground there (y grows down), and its sides lying flat enough to have a floor
				if (lenA < 300.0 || lenB < 300.0 || !GroundAt(x, z, &ground) || std::fabs(y - ground) > 300.0)
				{
					continue;
				}

				double const snow = SnowAt(x, z);

				// the card is sent every object lying still on the ground, and decides by its own snow there (as below: pressed past the whole of it by
				// 20 mm, a rim a quarter of it, at most 80 mm, nothing on 2 mm or less)
				StampToCard({ 1, (float)x, (float)z, (float)(sideA.vx / lenA), (float)(sideA.vz / lenA), (float)(sideB.vx / lenB), (float)(sideB.vz / lenB),
					(float)halfX, (float)halfZ, 1.0f, 20.0f, 0.25f, 80.0f, 2.0f });

				if (snow > 2.0)
				{
					// pressed past the whole of the snow there (a print presses 85%), so the drawing can tell an object's place, bare to the ground, from a dent
					StampObject(x, z, sideA.vx / lenA, sideA.vz / lenA, halfX, sideB.vx / lenB, sideB.vz / lenB, halfZ, snow + 20.0, std::min(80.0, snow * 0.25));
					objectsStamped++;
					moved = true;
				}
			}
		}

		// the walkers gone for a long while are let go
		for (auto it = walkers.begin(); it != walkers.end();)
		{
			if (trailFrames - it->second.seen > 600)
			{
				it = walkers.erase(it);
			}
			else
			{
				++it;
			}
		}

		// THEY FILL BACK slowly: snow falls into a print as fast as round it, so a print keeps its depth under the snow; the wind smooths it, at 15% of
		// the snowfall's rate (a rim settles at 10%)
		double const fill = 0.15 * rate * seconds;
		SendToCard([&](AvPxBuildUpCard &card) { card.trailFill += fill; });
		bool filled = false;

		for (float &change : trailChange)
		{
			if (change < 0.0f)
			{
				change = (float)std::min(0.0, change + fill);
				filled = true;
			}
			else if (change > 0.0f)
			{
				change = (float)std::max(0.0, change - fill * (0.10 / 0.15));
				filled = true;
			}
		}

		if ((trailFrames % 300u) == 0u)
		{
			LogString("AvPx trail: " + std::to_string(printsMade) + " prints made so far, " + std::to_string(printsOnNoSnow) + " strides on too little snow to print, "
				+ std::to_string(walkersSeen) + " walker-frames on the floor; the player on the floor " + std::to_string(playerOnFloor) + " of " + std::to_string(playerSeen)
				+ " frames; " + std::to_string(objectsStamped) + " object-frames lying in the snow (" + std::to_string(objectsPastCap) + " past the cap); the window at " + std::to_string(AvPxTrail.originX) + ", " + std::to_string(AvPxTrail.originZ));
		}

		// what the readers see: on a print or a move at once, the filling back every 4 frames
		if (moved || (filled && (trailFrames % 4u) == 0u))
		{
			for (size_t k = 0; k < trailChange.size(); k++)
			{
				long const value = std::lround(trailChange[k]) + kAvPxTrailNoChange;
				AvPxTrail.top[k] = (uint16_t)(value < 0 ? 0 : (value > 65535 ? 65535 : value));
			}

			AvPxTrail.version++;
		}
	}
}

namespace
{
	// THE BALLS' OWN STATE, per ball: the map cell whose snow it grows from (the snow lying at its edge, on its high side); the ground it would fall to;
	// its own growth and lean (a seeded share, so the edge bubbles unevenly, the same on every run)
	std::vector<size_t> ballCell;
	std::vector<int> ballLip;
	std::vector<float> ballFootY, ballGrow, ballLeanShare;

	// THE FLOATING GUARD (made once with the balls): the ground found straight under each ball, 10 cm in on its snow's side, and whether that ground lies
	// more than kBallMostAboveGround below the ball. Such a ball would hang in the air (an end ball at a slot in a roof takes its cell's roof height), so it
	// is never grown. Also the 25 cm open mask there (1 open, 0 not, 2 no mask), for the log of the balls near the eye.
	double const kBallMostAboveGround = 200.0;   // mm
	std::vector<float> ballFloorY;
	std::vector<uint8_t> ballFloating, ballMask;
	long long ballsFloating = 0;

	// The lying snow's full height over its floor (mm) for a depth (mm): the ground's own mound sums without their spots (floodSnowGround.vsh)
	double LyingHeight(double depth)
	{
		return depth + 1.4 * depth / (1.0 + depth / 150.0);
	}

	// THE WAVES' FRAME (water on the card): what
	// the card needs to step the waves bodies make (avpx_weather_buildup.h AvPxBuildUpCard, snowCardWaves.psh). The window follows the player as the snow's trail does
	// (centred on the player again, by whole texels, once within 5 m of an edge); each character that moved since the last frame is a body, with its speed from the two
	// places (a jump of more than 20 m a second is a new place, not a speed); the eight nearest the player are sent. Whether there is water under a body is the
	// card's to know: nothing here reads the water
	struct WaveBody
	{
		double x = 0.0, z = 0.0;   // where it was last frame
		unsigned seen = 0;         // the frame it was last seen
	};

	std::map<void const *, WaveBody> waveBodies;
	unsigned waveFrames = 0;

	void WavesFrame(double seconds)
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;

		if (!waterMaterial || !AvPxSnowCard_On() || !card.made || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
		{
			card.wavesSize = 0;
			card.bodies.clear();
			return;
		}

		waveFrames++;
		double const cell = kAvPxTrailCell, half = 0.5 * kAvPxTrailSize * cell;
		double const px = Player->ObStrategyBlock->DynPtr->Position.vx, pz = Player->ObStrategyBlock->DynPtr->Position.vz;
		// THE SHEET THE WAVES LIE ON: the water round the player's feet, asked as the look under the water asks it of the eye (one ask of a body, water_under_cover.h): the waves are made from that
		// sheet's water and drawn on its floors alone (snow_card_draw.cpp; waterSurface.fxh WaterNameOnSheet), so water under a roof makes them and a floor over it
		// does not copy them
		int const sheetHere = AvPxBuildUp_WaterSheetAt(px, Player->ObStrategyBlock->DynPtr->Position.vy, pz, AvPxPlaceAsk_OfABody());

		card.wavesSheet = sheetHere > 0 ? sheetHere : 0;

		if (card.wavesSize == 0 || std::fabs(px - (card.wavesOriginX + half)) > half - 5000.0 || std::fabs(pz - (card.wavesOriginZ + half)) > half - 5000.0)
		{
			int const newX = (int)(std::floor((px - half) / cell) * cell), newZ = (int)(std::floor((pz - half) / cell) * cell);

			if (card.wavesSize != 0)
			{
				// (held to the picture's own size either way: past it nothing of the old picture is left to carry over)
				long long const shiftX = ((long long)newX - card.wavesOriginX) / (long long)cell, shiftZ = ((long long)newZ - card.wavesOriginZ) / (long long)cell;
				card.wavesShiftX = (int)std::max<long long>(-2 * kAvPxTrailSize, std::min<long long>(2 * kAvPxTrailSize, card.wavesShiftX + shiftX));
				card.wavesShiftZ = (int)std::max<long long>(-2 * kAvPxTrailSize, std::min<long long>(2 * kAvPxTrailSize, card.wavesShiftZ + shiftZ));
			}

			card.wavesOriginX = newX;
			card.wavesOriginZ = newZ;
			card.wavesSize = kAvPxTrailSize;
		}

		card.wavesOwed = std::min(card.wavesOwed + (seconds > 0.0 ? seconds : 0.0), 4.0 / 60.0);
		card.bodies.clear();
		std::vector<std::pair<double, AvPxBuildUpCardBody>> found;

		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
			Gait gait;

			if (!sb || !sb->DynPtr || !GaitOf((int)sb->I_SBtype, &gait))
			{
				continue;
			}

			double const x = sb->DynPtr->Position.vx, y = sb->DynPtr->Position.vy, z = sb->DynPtr->Position.vz;
			WaveBody &was = waveBodies[sb];
			bool const known = was.seen + 1 == waveFrames;
			double const vx = known && seconds > 0.0001 ? (x - was.x) / seconds : 0.0, vz = known && seconds > 0.0001 ? (z - was.z) / seconds : 0.0;
			double const speed = std::hypot(vx, vz);
			was.x = x;
			was.z = z;
			was.seen = waveFrames;

			if (speed > 50.0 && speed <= 20000.0 && found.size() < 4096)
			{
				found.push_back({ std::hypot(x - px, z - pz), { (float)x, (float)y, (float)z, (float)(gait.side + gait.width), (float)vx, (float)vz } });
			}
		}

		std::sort(found.begin(), found.end(), [](std::pair<double, AvPxBuildUpCardBody> const &a, std::pair<double, AvPxBuildUpCardBody> const &b) { return a.first < b.first; });

		for (size_t k = 0; k < found.size(); k++)
		{
			if ((int)card.bodies.size() < kAvPxCardMostBodies)
			{
				card.bodies.push_back(found[k].second);
			}
			else
			{
				card.bodiesPastCap++;
			}
		}

		// (a body not seen for ten seconds of frames is forgotten, so the list never grows with the level's dead)
		if (waveFrames % 600 == 0)
		{
			for (auto it = waveBodies.begin(); it != waveBodies.end();)
			{
				it = (waveFrames - it->second.seen > 600) ? waveBodies.erase(it) : std::next(it);
			}
		}
	}

	// THE LIGHTS THAT GLINT ON THE WATER (water_glints.h): this
	// frame's burning flares are put forward with their place, their light's own strength (it flickers as the game's light does, and dies as the flare burns out)
	// and its colour; the nearest the player are sent up. A FLARE THE GAME IS NOT SHOWING HAS NO LIGHT TO READ (its display block is there only while the game
	// draws its room), and none of it glints: a flare burning in a room that is not drawn glints on no water, not even water seen through a door. Whether there
	// is water near a flare is the card's to know: nothing here reads the water. The same guards as the waves' frame beside it
	void GlintsFrame()
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;

		card.glints.clear();

		if (!waterMaterial || !AvPxSnowCard_On() || !card.made || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
		{
			return;
		}

		AvPxWaterGlintLight lights[kAvPxWaterGlintsLookedAt];
		int count = 0;

		for (int i = 0; i < NumActiveStBlocks && count < kAvPxWaterGlintsLookedAt; i++)
		{
			STRATEGYBLOCK const *const sb = ActiveStBlockList[i];

			if (!sb || sb->I_SBtype != I_BehaviourFlareGrenade || !sb->DynPtr || !sb->SBdptr || sb->SBdptr->ObNumLights < 1 || !sb->SBdptr->ObLights[0])
			{
				continue;
			}

			LIGHTBLOCK const &light = *sb->SBdptr->ObLights[0];
			// (the flare's light is 1 to 4 x 65536 bright, less as it burns out; its colour's parts are 0 to 255 x 256)
			AvPxWaterGlintLight const one = { (double)sb->DynPtr->Position.vx, (double)sb->DynPtr->Position.vy, (double)sb->DynPtr->Position.vz,
			                                  (double)light.LightBright / (4.0 * 65536.0),
			                                  (double)light.RedScale / 65280.0, (double)light.GreenScale / 65280.0, (double)light.BlueScale / 65280.0 };

			lights[count++] = one;
		}

		AvPxWaterGlint chosen[kAvPxWaterMostGlints];
		VECTORCH const &eye = Player->ObStrategyBlock->DynPtr->Position;
		int const taken = AvPxWaterGlints_Choose(lights, count, (double)eye.vx, (double)eye.vy, (double)eye.vz, chosen);

		card.glints.assign(chosen, chosen + taken);
	}

	// Each frame: each ball's size and lean from the snow at its edge
	void BallsFrame()
	{
		if (AvPxSnowBalls.empty() || AvPxBuildUpModules.empty() || !(AvPxBuildUpLayers & kAvPxBuildUpSnow) || waterMaterial)
		{
			return;
		}

		AvPxBuildUpModule const &m = AvPxBuildUpModules[0];

		for (size_t b = 0; b < AvPxSnowBalls.size(); b++)
		{
			AvPxSnowBall &ball = AvPxSnowBalls[b];

			// a ball with no ground under it is never grown (the floating guard, above)
			if (b < ballFloating.size() && ballFloating[b])
			{
				ball.radius = 0.0f;
				ball.lean = 0.0f;
				continue;
			}

			double const snow = ballCell[b] < m.snow.size() ? m.snow[ballCell[b]] : 0.0;
			double const lying = LyingHeight(snow);

			if (ball.kind == kAvPxSnowBallEnd)
			{
				ball.radius = (float)std::min(200.0, 0.5 * lying * ballGrow[b]);
				ball.lean = 0.0f;
				continue;
			}

			// a lip ball: half the lying snow's height, gone as the snow buries a drop no deeper than itself
			double const drop = ballFootY[b] - ball.y;
			double const buried = std::min(1.0, std::max(0.0, (drop - lying) / 150.0));
			ball.radius = (float)(std::min(250.0, 0.5 * lying * ballGrow[b]) * buried);
			ball.lean = (float)std::min(300.0, 0.45 * snow * ballLeanShare[b]);
		}

		// each stretch's box, as its balls are now
		for (AvPxSnowStretch &s : AvPxSnowStretches)
		{
			bool first = true;

			for (int b = s.firstBall; b < s.firstBall + s.count; b++)
			{
				AvPxSnowBall const &ball = AvPxSnowBalls[(size_t)b];
				float const reach = ball.radius + 20.0f;
				float const cx = ball.x + ball.outX * ball.lean, cz = ball.z + ball.outZ * ball.lean;
				float const x0 = std::min(ball.x, cx) - reach, x1 = std::max(ball.x, cx) + reach;
				float const z0 = std::min(ball.z, cz) - reach, z1 = std::max(ball.z, cz) + reach;
				float const y0 = ball.y - reach, y1 = ball.y + reach;
				s.x0 = first ? x0 : std::min(s.x0, x0);
				s.y0 = first ? y0 : std::min(s.y0, y0);
				s.z0 = first ? z0 : std::min(s.z0, z0);
				s.x1 = first ? x1 : std::max(s.x1, x1);
				s.y1 = first ? y1 : std::max(s.y1, y1);
				s.z1 = first ? z1 : std::max(s.z1, z1);
				first = false;
			}
		}

		AvPxSnowBallsVersion++;

		static unsigned frames = 0;

		if ((++frames % 300u) == 0u)
		{
			LogString("AvPx balls: " + std::to_string(AvPxSnowBalls.size()) + " balls, " + std::to_string(ballsFloating) + " never grown for hanging over no ground");
		}

		// ONCE, 600 frames in (about ten seconds, the snow grown by then): the balls within 6 m of the eye, nearest first (at most 32), so a run standing at
		// a place shows what kind each ball there is, where, how big, the ground under it and the open mask there
		if (frames == 600u && Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr)
		{
			double const ex = Player->ObStrategyBlock->DynPtr->Position.vx, ey = Player->ObStrategyBlock->DynPtr->Position.vy, ez = Player->ObStrategyBlock->DynPtr->Position.vz;
			std::vector<std::pair<double, size_t> > near6;

			for (size_t b = 0; b < AvPxSnowBalls.size(); b++)
			{
				AvPxSnowBall const &ball = AvPxSnowBalls[b];
				double const dx = ball.x - ex, dy = ball.y - ey, dz = ball.z - ez, d2 = dx * dx + dy * dy + dz * dz;

				if (d2 <= 6000.0 * 6000.0)
				{
					near6.push_back(std::make_pair(d2, b));
				}
			}

			std::sort(near6.begin(), near6.end());
			LogString("AvPx balls near the eye (at " + std::to_string((long long)ex) + " " + std::to_string((long long)ey) + " " + std::to_string((long long)ez) + "): "
				+ std::to_string(near6.size()) + " within 6 m");

			for (size_t k = 0; k < near6.size() && k < 32u; k++)
			{
				size_t const b = near6[k].second;
				AvPxSnowBall const &ball = AvPxSnowBalls[b];
				LogString("AvPx ball " + std::to_string(b) + ": " + (ball.kind == kAvPxSnowBallLip ? "lip" : "end") + " at " + std::to_string((long long)ball.x) + " "
					+ std::to_string((long long)ball.y) + " " + std::to_string((long long)ball.z) + ", radius " + std::to_string((long long)ball.radius) + " mm, ground under "
					+ (b < ballFloorY.size() ? std::to_string((long long)ballFloorY[b]) : std::string("?")) + ", mask " + (b < ballMask.size() ? std::to_string((int)ballMask[b]) : std::string("?"))
					+ (b < ballFloating.size() && ballFloating[b] ? ", HANGING (never grown)" : ""));
			}
		}
	}
}

namespace
{
	double cardOwed = 0.0;   // seconds the card's steps haven't covered yet (AvPxBuildUp_Step), kept apart from the processor's own
	double cardTime = 0.0;   // the build-up's time the card's steps have reached

	// THE CARD'S INPUTS (AvPxBuildUpCard, the header): the level's one map, a picture's worth of numbers a cell, from the same arrays and numbers the
	// steps use (StepNow), so the card's passes do what the steps do. Snow only (the flood stays on the processor), one map only, and no larger a side
	// than the drawing takes (kFloodSnowMostCellsAside): past any of those the card has nothing, and the log says why.
	void MakeCardInputs()
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;
		unsigned const nextVersion = card.version + 1u;
		card = AvPxBuildUpCard();
		card.version = nextVersion;
		cardOwed = 0.0;
		cardTime = 0.0;
		cardLaidByFloors = false;   // (set below from the lists as they are laid)

		if (!(AvPxBuildUpLayers & kAvPxBuildUpSnow) || AvPxBuildUpModules.size() != 1 || snowShare.size() != 1 || snowCap.size() != 1)
		{
			CardSay("AvPx build-up on the card: nothing to step (" + std::string(!(AvPxBuildUpLayers & kAvPxBuildUpSnow) ? "no snow" : "not one map") + ")");
			return;
		}

		AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
		size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);

		if (m.cellsX < 1 || m.cellsZ < 1 || m.cellsX > kFloodSnowMostCellsAside || m.cellsZ > kFloodSnowMostCellsAside || m.open.size() != cells
			|| m.groundY.size() != cells || snowShare[0].size() != cells || snowCap[0].size() != cells)
		{
			CardSay("AvPx build-up on the card: nothing to step (the map is " + std::to_string(m.cellsX) + " x " + std::to_string(m.cellsZ) + " cells, past "
				+ std::to_string(kFloodSnowMostCellsAside) + " a side or with an array short)");
			return;
		}

		AvPxCardMaterialNumbers const numbers = AvPxCardMaterial_Numbers(cardMaterialKind);

		if (waterMaterial && (relief.size() != 1 || relief[0].size() != cells))
		{
			CardSay("AvPx build-up on the card: nothing to step (water without the ground's unevenness for its map)");
			return;
		}

		card.cellsX = m.cellsX;
		card.cellsZ = m.cellsZ;
		card.water = waterMaterial;
		card.flux = waterMaterial && numbers.flux;
		card.fluxRoughness = (float)(AvPxCardMaterial_RoughnessAsked() >= 0.0 ? AvPxCardMaterial_RoughnessAsked() : numbers.roughness);   // the launch word's, for a test, else the table's
		card.fluxSpeedCap = (float)numbers.speedCapMms;
		card.fluxCalm = (float)kAvPxCardStepCalm;
		card.movingMms = (float)numbers.movingMms;
		card.sheenFromMms = (float)numbers.sheenFromMms;
		card.capMm = waterMaterial ? (float)numbers.capMm : 0.0f;
		card.waveMm = waterMaterial ? (float)(AvPxCardMaterial_WaveAsked() >= 0.0 ? AvPxCardMaterial_WaveAsked() : numbers.waveMm) : 0.0f;   // the launch word's, else the table's
		card.shallowCover = waterMaterial ? (float)((AvPxCardMaterial_ClearAsked() >= 0.0 ? AvPxCardMaterial_ClearAsked() : numbers.shallowPercent) / 100.0) : 0.0f;   // the launch word's, else the table's

		// THE WATER'S NUMBERS IN FORCE, said once a level: what the launch words, the level's own settings (flood_settings.h) or the table gave, so a run's log shows which
		if (waterMaterial)
		{
			CardSay("AvPx card material: the water's numbers in force: a moving body's bump " + std::to_string((int)card.waveMm) + " mm, the shallowest water hides " + std::to_string((int)(card.shallowCover * 100.0f + 0.5f)) + "% of its floor, the friction's n " + std::to_string(card.fluxRoughness)
			          + ", the floor shakes " + std::to_string((int)AvPxCardMaterial_Shake(kAvPxCardMaterialWater)) + " pixels at a metre, the sky's mirror " + std::to_string((int)AvPxCardMaterial_Mirror(kAvPxCardMaterialWater)) + "%");
		}
		card.cellMm = (float)m.cellSize;
		card.leastY = (double)levelLeastY;
		card.mostY = (double)levelMostY;
		card.cells.assign(1u, std::vector<float>(cells * 4u));   // (the first sheet's: the ground under the sky)
		card.lips.assign(cells * 4u, -1.0f);

		long long rained = 0, backs = 0;   // WATER: the cells the rain is made on, and the ceilings' backs it is not made on

		for (size_t c = 0; c < cells; c++)
		{
			// (a cell whose first face is a mover's top that no sheet was left for holds no water on it: closed here; the floors under it are laid with the rest)
			bool const open = m.open[c] != 0 && !(waterMaterial && c < floorsKept.topLeftOut.size() && floorsKept.topLeftOut[c] != 0);

			card.cells[0][c * 4u + 0u] = open ? 1.0f : 0.0f;
			// WATER (card_material.h): every open cell of REAL GROUND gets the rain alike, a ceiling's back gets none and drains (RAIN ONLY WHERE THERE IS SKY); each
			// holds the material's cap, and its ground carries the small unevenness the old flood runs over too, so water gathers in round puddles on a flat floor
			bool const back = waterMaterial && open && c < m.floor.size() && AvPxBuildUp_FloorIsACeilingsBack(m.floor[c]);

			rained += (waterMaterial && open && !back) ? 1 : 0;
			backs += back ? 1 : 0;
			card.cells[0][c * 4u + 1u] = waterMaterial ? AvPxCardMaterial_RainShareOf(back) : snowShare[0][c];
			card.cells[0][c * 4u + 2u] = waterMaterial ? (float)numbers.capMm : std::max(1.0f, snowCap[0][c]);   // never 0: the spread divides by it
			card.cells[0][c * 4u + 3u] = (float)m.groundY[c] + (waterMaterial ? relief[0][c] : 0.0f);
		}

		if (waterMaterial)
		{
			CardSay("AvPx card material: the rain is made on " + std::to_string(rained) + " cells of real ground; " + std::to_string(backs) + " cells are the backs of ceilings: no rain is made on them, and water that reaches one drains away ("
				+ std::to_string((int)(kAvPxCardBackDrains * 100.0)) + " in 100 of it each sixtieth of a second)");
		}

		// THE WATER'S NEIGHBOURS, AS A TABLE (water_under_cover.h): for the flux, the place each cell's water passes to on each side. With ONE SHEET that is the open cell
		// beside it: what the flux and the fall worked out for themselves before the table, so the water is the same. With a SECOND SHEET (the level's start found grounds
		// under cover: underCover) the table is the one made then, over both sheets, and the second sheet's cells and its own table are sent with it: a yard's cell beside
		// a bridge then has the ground under the deck for its neighbour
		card.next.clear();

		// A SHEET A FLOOR, on every water level but the older two grounds' (-dev -rendercardtwogrounds; card_material.h): the card's lists are the level's own floors' (water_under_cover.h
		// AvPxUnderCover_CardLists): the first faces' cells as laid above, every floor under cover on its own sheet, the table over them with the falls of their
		// own written in. A door's cell is then named with the sheet of the floor under its face. If the floors do not fit this map's cells the card is handed
		// the two grounds, and the log says so
		bool laidByFloors = false;

		if (card.flux && !AvPxCardTwoGrounds_Asked())
		{
			std::vector<std::vector<float> > byCells, byTable;
			long long marked = 0, notMarked = 0;

			if (floorsKept.made && floorsKept.fits && floorsKept.underSheet.size() == cells
				&& AvPxUnderCover_CardLists(m.cellsX, m.cellsZ, floorsKept.floors, floorsKept.links, floorsKept.falls, card.cells[0], (float)numbers.capMm, &byCells, &byTable, &marked, &notMarked))
			{
				std::string perSheet;
				long long doorCells = 0;

				for (size_t s = 0; s < byCells.size(); s++)
				{
					long long with = 0;

					for (size_t c = 0; c < cells; c++)
					{
						with += byCells[s][c * 4u] > 0.5f ? 1 : 0;
					}

					perSheet += std::string(s ? " / " : "") + std::to_string(with);
				}

				card.cells = byCells;
				card.next = byTable;
				card.parts = floorsKept.floors.part;   // (a sheet each, a cell each: checked for its size where it is read)
				card.doors.assign(cells, 0.0f);
				card.doorUnder.assign(cells, -1.0f);

				for (size_t c = 0; c < cells; c++)
				{
					int const floor = c < m.floor.size() ? m.floor[c] : -1;
					int const itsDoor = (floor >= 0 && (size_t)floor < AvPxBuildUpFloors.size()) ? AvPxBuildUpFloors[(size_t)floor].door : 0;
					int const under = floorsKept.underSheet[c];
					int const door = AvPxUnderCover_DoorOfCell(m.open[c] != 0, under >= 0, itsDoor, AvPxRainDoors::kMost);

					card.doors[c] = (float)door;
					card.doorUnder[c] = door != 0 ? (float)under : -1.0f;
					doorCells += door != 0 ? 1 : 0;
				}

				if (doorCells == 0)
				{
					card.doors.clear();
					card.doorUnder.clear();
				}

				laidByFloors = true;
				CardSay("AvPx card material: A SHEET A FLOOR: the card is handed " + std::to_string(byCells.size()) + " sheets from the level's own floors, cells with a ground a sheet "
					+ perSheet + "; " + std::to_string(marked) + " falls of their own written in the table (" + std::to_string(notMarked) + " could not be: their cells are not side by side, or the side has a partner); "
					+ std::to_string(doorCells) + " cells have a door's moving face over a floor");
			}
			else
			{
				// (which of the three: the floors not made, not fitting the map's cells, or made and fitting with the card's lists by them refused. In each the one
				// water surface is not laid (AvPxBuildUp_FloorSheets gives no sheets), so no water is drawn, and none at a wrong height)
				bool const fits = floorsKept.made && floorsKept.fits && floorsKept.underSheet.size() == cells;

				CardSay(std::string("AvPx card material: ") + (!floorsKept.made ? "the level's floors were not made" : !fits ? "the level's floors do not fit this map's cells"
					: "the card's lists by the level's floors were refused (the floors made and fitting the map)") + ", so the card is handed the two grounds and no water is drawn (the one water surface is laid by the level's floors alone)");
			}
		}

		cardLaidByFloors = laidByFloors;

		if (card.flux && !laidByFloors)
		{
			bool const twoSheets = underCover.made && underCover.has1.size() == cells && underCover.ground1.size() == cells && underCover.links.next.size() == cells * 8u;
			AvPxUnderCoverLinks oneSheet;
			AvPxUnderCoverLinks const *links = twoSheets ? &underCover.links : nullptr;

			if (!links)
			{
				std::vector<uint8_t> const noCover(cells, 0);
				std::vector<float> ground(cells, 0.0f);
				std::vector<float> const groundUnder(cells, 0.0f);

				for (size_t c = 0; c < cells; c++)
				{
					ground[c] = card.cells[0][c * 4u + 3u];
				}

				if (AvPxUnderCover_Link(m.cellsX, m.cellsZ, m.open, ground, noCover, groundUnder, numbers.pipeLimit, [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverClear; }, &oneSheet))
				{
					links = &oneSheet;
				}
			}

			if (links)
			{
				card.next.assign(1u, std::vector<float>(cells * 4u, -1.0f));

				for (size_t i = 0; i < cells * 4u; i++)
				{
					card.next[0][i] = (float)links->next[i];   // the first sheet's part of the table: a place (sheet x cells + cell), or none
				}
			}
			else
			{
				card.flux = false;
				CardSay("AvPx card material: no table of neighbours could be made for the water's flux, so the water runs the pair rule");
			}

			if (twoSheets && card.flux)
			{
				// THE SECOND SHEET's cells and its part of the table: the grounds under cover
				card.cells.push_back(std::vector<float>(cells * 4u, 0.0f));
				card.next.push_back(std::vector<float>(cells * 4u, -1.0f));

				for (size_t c = 0; c < cells; c++)
				{
					card.cells[1][c * 4u + 0u] = underCover.has1[c] ? 1.0f : 0.0f;
					card.cells[1][c * 4u + 1u] = 0.0f;                     // no rain under cover: it only receives
					card.cells[1][c * 4u + 2u] = AvPxUnderCover_CapOfCovered(underCover.has1[c] != 0, c < underCover.roomOver.size() ? underCover.roomOver[c] : (float)numbers.capMm, (float)numbers.capMm);   // the room over its ground, at most the material's cap (never 0; no room measured: the material's)
					card.cells[1][c * 4u + 3u] = underCover.has1[c] ? underCover.ground1[c] : card.cells[0][c * 4u + 3u];
				}

				for (size_t i = 0; i < cells * 4u; i++)
				{
					card.next[1][i] = (float)underCover.links.next[cells * 4u + i];
				}

				// THE DOORS' CELLS (water_under_cover.h AvPxUnderCover_DoorOfCell): where a door's moving face is the ground under the sky and a ground lies under it
				long long doorCells = 0;

				card.doors.assign(cells, 0.0f);

				for (size_t c = 0; c < cells; c++)
				{
					int const floor = c < m.floor.size() ? m.floor[c] : -1;
					int const itsDoor = (floor >= 0 && (size_t)floor < AvPxBuildUpFloors.size()) ? AvPxBuildUpFloors[(size_t)floor].door : 0;
					int const door = AvPxUnderCover_DoorOfCell(m.open[c] != 0, underCover.has1[c] != 0, itsDoor, AvPxRainDoors::kMost);

					card.doors[c] = (float)door;
					doorCells += door != 0 ? 1 : 0;
				}

				if (doorCells == 0)
				{
					card.doors.clear();
				}

				CardSay("AvPx card material: water under cover: " + std::to_string(doorCells) + " cells have a door's moving face for their ground under the sky and a ground under it: while that door "
					"is open, the water on the face falls to the ground under (snowCardDoors.psh)");
			}
		}

		// THE WAYS' WIDTHS for the card, a list a sheet as the table is: for every way the table holds (a partner, or a fall of its own), the share of its side
		// the water has. From the floors' own asking (floorsKept.width: three lines across each side) when the card is laid by the floors; else every way has
		// its whole side, as it always had. A way the floors gave no width keeps its whole side too, and is counted: 0 is right
		card.width.clear();
		card.widthLevel.clear();
		{
			bool const byFloors = laidByFloors && floorsKept.width.size() == card.next.size() * cells * 4u;
			bool const levelGiven = byFloors && floorsKept.widthLevel.size() == floorsKept.width.size();
			long long ways = 0, narrow = 0, noWidthGiven = 0;

			for (size_t s = 0; card.flux && s < card.next.size(); s++)
			{
				std::vector<float> ofSheet(cells * 4u, 0.0f), ofSheetLevel(cells * 4u, 0.0f);

				for (size_t i = 0; i < cells * 4u && i < card.next[s].size(); i++)
				{
					bool const aWay = card.next[s][i] >= -0.5f || card.next[s][i] <= -1.5f;   // a partner, or a fall of its own (none is -1)
					float const given = byFloors ? floorsKept.width[s * cells * 4u + i] : 1.0f;
					bool const sound = IsRealNumberFrom(given, 0.01f, 1.0f);

					ofSheet[i] = !aWay ? 0.0f : (sound ? given : 1.0f);

					// (and with no mover: the floors' own when they gave one that is a number of a side's share, else this sheet's width, so nothing is narrowed there)
					float const givenLevel = levelGiven ? floorsKept.widthLevel[s * cells * 4u + i] : ofSheet[i];

					ofSheetLevel[i] = !aWay ? 0.0f : (IsRealNumberFrom(givenLevel, 0.01f, 1.0f) ? givenLevel : ofSheet[i]);
					ways += aWay ? 1 : 0;
					narrow += (aWay && sound && given < 0.99f) ? 1 : 0;
					noWidthGiven += (aWay && !sound) ? 1 : 0;
				}

				card.width.push_back(ofSheet);
				card.widthLevel.push_back(ofSheetLevel);
			}

			if (card.flux)
			{
				CardSay("AvPx card material: the ways' widths for the card: " + std::to_string(ways) + " sides of the table have a way, " + std::to_string(narrow) + " of them narrower than their whole side"
					+ (byFloors ? "" : " (the card is not laid by the floors: every way has its whole side)") + "; " + std::to_string(noWidthGiven) + " were given no width and keep their whole side (0 is right)");
			}
		}

		// THE LIPS: a high cell holds kAvPxSnowLipHold at most, and its snow past that lands on its low cell. A high cell with two lips (a corner)
		// gives it all to the first, as the steps do (the second finds it already at its hold); a low cell takes at most three high cells'
		// ON A LEVEL WITH MOVERS A LIP IS BETWEEN PLACES (avpx_weather_buildup.h lipSheets): a mover's top is a first face on another sheet than the ground beside it, so
		// the list has every sheet's cells, one sheet after another, and names places. Else every first face lies on the first sheet, where a place is its cell
		bool const lipsByPlace = waterMaterial && laidByFloors && floorsKept.namedAlone && floorsKept.floors.sky.size() == cells && card.cells.size() > 1u;

		card.lipSheets = lipsByPlace ? (int)card.cells.size() : 1;
		card.lips.assign(cells * 4u * (size_t)card.lipSheets, -1.0f);

		// (the place a cell's first face is, or -1: a mover's top that has no sheet)
		auto const firstPlaceOf = [&](size_t cell)
		{
			int32_t const sky = lipsByPlace ? floorsKept.floors.sky[cell] : 0;

			return sky >= 0 && (size_t)sky < card.cells.size() ? (long long)sky * (long long)cells + (long long)cell : -1LL;
		};

		std::vector<uint8_t> given(cells, 0);
		long long prunedLips = 0, walkedKept = 0, keptAtTheLimit = 0;

		for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
		{
			if (lip.module != 0 || lip.lowModule != 0 || lip.highCell < 0 || lip.lowCell < 0 || (size_t)lip.highCell >= cells || (size_t)lip.lowCell >= cells
				|| given[(size_t)lip.highCell])
			{
				continue;
			}

			long long const highPlace = firstPlaceOf((size_t)lip.highCell), lowPlace = firstPlaceOf((size_t)lip.lowCell);

			if (highPlace < 0 || lowPlace < 0)
			{
				continue;
			}

			float const highGround = card.cells[(size_t)highPlace / cells][((size_t)highPlace % cells) * 4u + 3u], lowGround = card.cells[(size_t)lowPlace / cells][((size_t)lowPlace % cells) * 4u + 3u];

			// ONE WAY PER DROP (card_material.h): for water a pipe crosses a ground difference up to the pipe limit, and a lip is only past it. A drop that has its pipe has no lip here, so the lips,
			// stepped after the flux, would not empty the side every step and leave the pipes nothing to draw; its high cell is not among its low cell's landings either. ONE test, on the very
			// floats the card compares (cells' fourth number, the ground and its unevenness, sent just above): a lip is dropped only when its low cell is the high cell's NEIGHBOUR (walked 0:
			// a walked lip's two cells are not neighbours, so no pipe joins them and it stays a lip) and the two numbers differ by 1 mm less than the limit (so the GPU's test, at or under the limit,
			// surely opens the pipe: a pair inside that last mm has both ways, which is harmless and conserved, never none)
			if (waterMaterial && numbers.pipeLimit > 0.0 && (double)(lip.footY - lip.y) <= numbers.pipeLimit)
			{
				if (lip.walked != 0)
				{
					walkedKept++;
				}
				else if ((double)std::fabs(lowGround - highGround) > numbers.pipeLimit - 1.0)
				{
					keptAtTheLimit++;
				}
				else
				{
					prunedLips++;
					continue;
				}
			}

			given[(size_t)lip.highCell] = 1;
			// snow: the high cell's hold (kAvPxSnowLipHold). WATER holds none, and its number here names the LOW place its water falls to (exact as a float: a map has at
			// most 8 sheets of 512 x 512 cells, 2^21), so the card can tell a free fall from a lip the pool below has drowned (snowCard.fxh WaterOverLip)
			card.lips[(size_t)highPlace * 4u] = waterMaterial ? (float)lowPlace : (float)numbers.lipHold;
			bool placed = false;

			for (size_t k = 1; k < 4 && !placed; k++)
			{
				float &slot = card.lips[(size_t)lowPlace * 4u + k];

				if (slot < 0.0f)
				{
					slot = (float)highPlace;   // exact as a float: at most 2^21, far under 2^24
					placed = true;
				}
			}

			card.landingsDropped += placed ? 0 : 1;
		}

		if (waterMaterial && numbers.pipeLimit > 0.0)
		{
			CardSay("AvPx card material: water with pipes up to " + std::to_string((int)numbers.pipeLimit) + " mm of ground between two cells: " + std::to_string(prunedLips) + " of " + std::to_string(AvPxBuildUpLips.size()) +
			          " lips are pipes instead (a drop with its pipe has one way, not two); " + std::to_string(walkedKept) + " walked lips of that size kept as lips (their two cells are not neighbours, no pipe joins them); " +
			          std::to_string(keptAtTheLimit) + " kept at the limit (inside its last mm: both ways, conserved); Manning's n " + std::to_string(card.fluxRoughness) + " (the friction's speed held to " + std::to_string((int)card.fluxSpeedCap) +
			          " mm/s), moving from " + std::to_string((int)card.movingMms) + " mm/s, a sheen from " + std::to_string((int)card.sheenFromMms) + " mm/s, rain " + std::to_string(waterRainMmPerHour) + " mm an hour times the build-up's x" + std::to_string(AvPxWeather_Ask().buildUp >= 1 && AvPxWeather_Ask().buildUp <= 3600 ? AvPxWeather_Ask().buildUp : 1));
		}

		// THE WATER SOURCES AND DRAINS A RUN ASKED (water_taps.h), laid on the map's own sheets as the card has them now: for each, the cells it pours onto or drains
		// and what each is sent. The launch words' and the level's own (its AVPXTAPS items, projload.cpp), together (AllAsked). Only for water by the flux (the taps'
		// pass follows the flux's fall); asked without it, the log says why nothing pours
		card.taps.clear();
		AvPxWaterTaps::LaidNow().asked.clear();   // (nothing kept from the last level)
		AvPxWaterTaps::LaidNow().laid.clear();
		AvPxWaterColumn::Falls().clear();   // (the last level's columns are not this one's,
		AvPxWaterColumn::Sinks().clear();   // nor its sinks)

		std::vector<AvPxWaterTaps::Ask> const asked = AvPxWaterTaps::AllAsked();

		if (!asked.empty())
		{
			std::vector<AvPxWaterTaps::Laid> laid;

			if (!(waterMaterial && card.flux))
			{
				CardSay("AvPx water taps: a source or a drain was asked, but the water is not on the card by the flux (it needs -renderweather=rain, the card, the cut and -rendercardmaterial=water), so nothing pours and nothing drains");
			}
			else if (!AvPxWaterTaps::Lay(m.cellsX, m.cellsZ, (double)m.originX, (double)m.originZ, (double)m.cellSize, card.cells, asked, &card.taps, &laid))
			{
				card.taps.clear();
				CardSay("AvPx water taps: the map's lists are not a map's, so nothing pours and nothing drains");
			}
			else
			{
				AvPxWaterTaps::LaidNow().asked = asked;   // (kept for the developer's measure of the taps)
				AvPxWaterTaps::LaidNow().laid = laid;

				for (size_t t = 0; t < laid.size() && t < asked.size(); t++)
				{
					AvPxWaterTaps::Ask const &tap = asked[t];
					bool const drain = tap.kind == AvPxWaterTaps::kDrain;

					CardSay(std::string("AvPx water taps: the ") + (drain ? "drain" : "source") + " at " + std::to_string((long long)tap.x) + ", " + std::to_string((long long)tap.y) + ", " + std::to_string((long long)tap.z)
						+ ": " + std::to_string(tap.litres) + " litres a second" + (drain ? " at most" : "") + " over " + std::to_string(laid[t].cells) + " cells of the map, " + std::to_string(laid[t].mmASecond)
						+ " mm a second each" + (laid[t].held ? " (held to the most a cell is sent)" : "") + "; " + std::to_string(laid[t].noGround) + " cells under its shape have no ground at or under its height"
						+ (laid[t].cells == 0 ? (drain ? ": IT DRAINS NOTHING" : ": IT POURS NOTHING") : ""));

					// WHY A CELL OF IT IS DRY, when the card holds two sheets (the older two grounds asked, or floors that do not fit the map): they hold a cell's first ground and the one under cover, so a floor under those two (a third floor or a deeper
					// one, which the start's under-cover pass marks in moreBelow) has no water on the card, and a tap over it lands on none. moreBelow says such a floor is there, not
					// that it lies under the tap (a tap under every floor of the cell stays dry with a sheet a floor too), so the words promise only what a sheet a floor gives
					if (!laidByFloors && !laid[t].dry.empty() && underCover.moreBelow.size() == cells)
					{
						size_t below = 0;

						for (size_t const c : laid[t].dry)
						{
							below += (c < cells && underCover.moreBelow[c] != 0) ? 1u : 0u;
						}

						if (below > 0)
						{
							CardSay(std::string("AvPx water taps: the ") + (drain ? "drain" : "source") + " at " + std::to_string((long long)tap.x) + ", " + std::to_string((long long)tap.y) + ", " + std::to_string((long long)tap.z)
								+ ": " + std::to_string(below) + " of its " + std::to_string(laid[t].dry.size()) + " cells with no ground at or under it have a floor under the two the card holds (a third floor or lower), which the card's"
								+ " two sheets leave out; with a sheet a floor (without -rendercardtwogrounds, on floors that fit the map) the tap's water lands on it when it lies at or under the tap");
						}
					}
				}

				// the column of water drawn from each source to the floor it pours onto (water_column.h; a look only)
				AvPxWaterColumn::MakeFalls(asked, laid, &AvPxWaterColumn::Falls());   // (the list laid, the launch words' and the level's: laid[t] is asked[t]'s)
				AvPxWaterColumn::MakeSinks(asked, laid, &AvPxWaterColumn::Sinks());   // and the funnel drawn in the water over each drain

				for (AvPxWaterColumn::Sink const &sink : AvPxWaterColumn::Sinks())
				{
					CardSay("AvPx water sink: over the drain at " + std::to_string((long long)sink.x) + ", " + std::to_string((long long)sink.y) + ", " + std::to_string((long long)sink.z) + ": its floor at y "
						+ std::to_string((long long)sink.groundY) + ", " + std::to_string((long long)sink.radius) + " mm in radius; its funnel grows with the water that runs in to it, by the head of the water standing round it, whole at "
						+ std::to_string(sink.litres) + " litres a second");
				}

				for (AvPxWaterColumn::Fall const &fall : AvPxWaterColumn::Falls())
				{
					CardSay("AvPx water column: from the source at " + std::to_string((long long)fall.x) + ", " + std::to_string((long long)fall.y) + ", " + std::to_string((long long)fall.z) + " down to its floor at y "
						+ std::to_string((long long)fall.footY) + ": a fall of " + std::to_string((long long)(fall.footY - fall.y)) + " mm, " + std::to_string((long long)fall.radius) + " mm in radius at the mouth, leaving it at "
						+ std::to_string((long long)AvPxWaterColumn::StartSpeed(fall.litres, fall.radius)) + " mm a second");
				}
			}
		}

		card.addedPerStep = (float)(rate * subStep);
		card.spread = (float)(waterMaterial ? numbers.spread : kSnowSpread);
		card.stepUp = (float)(numbers.pipeLimit > 0.0 ? numbers.pipeLimit : (double)kAvPxBuildUpStep);   // the most two grounds may differ for water to pass: water's pipe limit, the snow's step
		card.stepSeconds = (float)subStep;
		card.backKeeps = (float)AvPxCardMaterial_BackKeeps(subStep);
		card.mostSteps = mostSubSteps;
		card.made = true;

		// the lips' falls, measured (a lip's snow once stayed in the air for its whole fall; the water still does): the longest, its drop, and how many over 2 s
		{
			float longest = 0.0f;
			int longestDrop = 0;
			long long overTwo = 0;
			long long walkedLips[kAvPxLipReach + 1] = {};   // the lips by how many closed cells lie between their two cells (0: the cell beside)

			for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
			{
				overTwo += lip.fallSeconds > 2.0f ? 1 : 0;
				walkedLips[lip.walked < 0 ? 0 : (lip.walked > kAvPxLipReach ? kAvPxLipReach : lip.walked)]++;

				if (lip.fallSeconds > longest)
				{
					longest = lip.fallSeconds;
					longestDrop = lip.footY - lip.y;
				}
			}

			std::string walkedLine = "AvPx build-up: the lips found past closed cells (nothing under the sky, at most " + std::to_string(kAvPxLipReach) + ", the drop at least " +
			                         std::to_string(kAvPxEdgeDropsFrom) + " mm):";

			for (int w = 1; w <= kAvPxLipReach; w++)
			{
				walkedLine += " " + std::to_string(walkedLips[w]) + " past " + std::to_string(w);
			}

			CardSay(walkedLine + "; " + std::to_string(walkedLips[0]) + " to the cell beside");
			CardSay("AvPx build-up: the lips' falls: the longest " + std::to_string(longest) + " s (a drop of " + std::to_string(longestDrop) + " mm), "
				+ std::to_string(overTwo) + " of " + std::to_string(AvPxBuildUpLips.size()) + " over 2 s; their snow lands in the step it falls off (the water after its fall)");
		}

		CardSay("AvPx build-up on the card: inputs made for a map of " + std::to_string(card.cellsX) + " x " + std::to_string(card.cellsZ) + " cells, "
			+ std::to_string(AvPxBuildUpLips.size()) + " lips (" + std::to_string(card.landingsDropped) + " past a low cell's three), "
			+ std::to_string(card.addedPerStep) + " mm a step at share 1, version " + std::to_string(card.version));
	}
}

// THE MAP'S SUM, A DEVELOPER'S MEASURE (avpx_weather_buildup.h): asked once for the run, by the game's launch word
bool &AvPxBuildUp_MapSumAsked()
{
	static bool asked = false;
	return asked;
}

// THE WINDOW CHECK (avpx_weather_buildup.h): asked once for the run, by the game's launch word
bool &AvPxBuildUp_WindowCheckAsked()
{
	static bool asked = false;
	return asked;
}

// THE EDGES OF THE MAP FOUND, the whole make's (AvPxBuildUp_Make) and a window's of the map made again (AvPxBuildUp_RemakeWindow): moved here from
// AvPxBuildUp_Make line for line, 2026-12-29. In: the level's faces the map was made from, each map's faces near a cell (allBuckets) and its cells whose sky
// line found nothing (allNothingUnder). Out: AvPxBuildUpLips and links made afresh, and the edges with a wall under them and across two maps counted on
static void FindTheEdges(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<std::vector<int> > > const &allBuckets,
                         std::vector<std::vector<uint8_t> > const &allNothingUnder, int &flushLips, int &acrossLips)
{
	AvPxBuildUpLips.clear();
	links.clear();

	// THE NEIGHBOURS AND THE EDGES, over every map at once, so water crosses from one module's map to the next. For each open cell and each of its
	// four sides, the neighbour is the cell beside it in its own map when that one is open; otherwise (past the map's border, or a cell the overlap
	// rule gave to another room) it is the open cell of another map under the same point, the one whose ground is nearest this one's from a step
	// above downwards (a higher one is that cell's own edge, found from its side). Within a step: water runs between them (in another map: a link,
	// below). Lower by more: an EDGE. A short line across the step, from the low cell's middle toward the high one, just under the lip, says whether
	// a wall stands right under it (the bridge) and where the lip really is
	int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };
	long long mapReadsLeft = kMostMapReads;
	std::set<std::pair<long long, long long> > linked;

	for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
	{
		AvPxBuildUpModule const &m = AvPxBuildUpModules[mi];

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const high = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				if (!m.open[high])
				{
					continue;
				}

				for (int d = 0; d < 4; d++)
				{
					int const nx = cx + stepX[d], nz = cz + stepZ[d];
					int lowMap = -1;
					size_t low = 0;

					if (nx >= 0 && nz >= 0 && nx < m.cellsX && nz < m.cellsZ && m.open[(size_t)nz * (size_t)m.cellsX + (size_t)nx])
					{
						lowMap = (int)mi;
						low = (size_t)nz * (size_t)m.cellsX + (size_t)nx;
					}
					else
					{
						// another map's open cell under the neighbour's middle
						double const px = m.originX + (nx + 0.5) * m.cellSize, pz = m.originZ + (nz + 0.5) * m.cellSize;
						long long best = 0;

						for (size_t mj = 0; mj < AvPxBuildUpModules.size() && mapReadsLeft > 0; mj++)
						{
							if (mj == mi)
							{
								continue;
							}

							mapReadsLeft--;
							AvPxBuildUpModule const &o = AvPxBuildUpModules[mj];
							int const ox = (int)std::floor((px - o.originX) / o.cellSize), oz = (int)std::floor((pz - o.originZ) / o.cellSize);

							if (ox < 0 || oz < 0 || ox >= o.cellsX || oz >= o.cellsZ)
							{
								continue;
							}

							size_t const oc = (size_t)oz * (size_t)o.cellsX + (size_t)ox;
							long long const lower = (long long)o.groundY[oc] - m.groundY[high];   // > 0: below this cell (y grows down)

							if (!o.open[oc] || lower < -kAvPxBuildUpStep)
							{
								continue;
							}

							if (lowMap < 0 || std::llabs(lower) < std::llabs(best))
							{
								lowMap = (int)mj;
								low = oc;
								best = lower;
							}
						}
					}

					// PAST CLOSED CELLS (avpx_weather_buildup.h kAvPxLipReach): when the cell beside is closed only because its sky line found nothing (it fell past
					// faces steep enough to be walls, as round a pillar whose sides flare out under its top), look on along the same way, past at most
					// kAvPxLipReach such cells, for the first open cell. It is this cell's low side only if it lies kAvPxEdgeDropsFrom or more lower: the snow
					// falls off the top over the flare and lands there. A cell closed for any other reason (a face in no weathered module), or the map's
					// border, ends the look: nothing is ever looked through but empty sky
					int walked = 0;
					int lowX = nx, lowZ = nz;

					if (lowMap < 0 && mi < allNothingUnder.size() && nx >= 0 && nz >= 0 && nx < m.cellsX && nz < m.cellsZ &&
					    allNothingUnder[mi][(size_t)nz * (size_t)m.cellsX + (size_t)nx])
					{
						for (int s = 2; s <= kAvPxLipReach + 1; s++)
						{
							int const wx = cx + s * stepX[d], wz = cz + s * stepZ[d];

							if (wx < 0 || wz < 0 || wx >= m.cellsX || wz >= m.cellsZ)
							{
								break;
							}

							size_t const wc = (size_t)wz * (size_t)m.cellsX + (size_t)wx;

							if (m.open[wc])
							{
								if ((long long)m.groundY[wc] - (long long)m.groundY[high] >= (long long)kAvPxEdgeDropsFrom)
								{
									lowMap = (int)mi;
									low = wc;
									walked = s - 1;
									lowX = wx;
									lowZ = wz;
								}

								break;
							}

							if (!allNothingUnder[mi][wc])
							{
								break;   // closed for another reason: never looked through
							}
						}
					}

					if (lowMap < 0)
					{
						continue;
					}

					AvPxBuildUpModule const &lm = AvPxBuildUpModules[(size_t)lowMap];
					long long const lower = (long long)lm.groundY[low] - m.groundY[high];

					if (lower <= kAvPxBuildUpStep)
					{
						// within a step: in the same map the flow finds it; across maps it is a link, kept once for the pair
						if (lowMap != (int)mi && lower >= -kAvPxBuildUpStep)
						{
							std::pair<long long, long long> const a((long long)mi << 32 | (long long)high, (long long)lowMap << 32 | (long long)low);
							std::pair<long long, long long> const key = a.first < a.second ? a : std::make_pair(a.second, a.first);

							if (linked.insert(key).second)
							{
								links.push_back({ (int)mi, (int)high, lowMap, (int)low });
							}
						}

						continue;
					}

					if ((int)AvPxBuildUpLips.size() >= kAvPxBuildUpMostLips)
					{
						continue;
					}

					AvPxBuildUpLip lip;
					lip.module = (int)mi;
					lip.lowModule = lowMap;
					lip.highCell = (int)high;
					lip.lowCell = (int)low;
					lip.nx = stepX[d] * 1000;
					lip.nz = stepZ[d] * 1000;
					lip.width = m.cellSize;
					lip.y = m.groundY[high];
					lip.footY = lm.groundY[low];
					lip.walked = walked;
					double const drop = (double)lip.footY - lip.y;
					lip.fallSeconds = (float)std::sqrt(2.0 * drop / kGravity);
					lip.litresPerSecond = 0.0f;
					lip.flow = 0;
					lip.snowClumpLitres = 0.0f;

					// the shared side's middle, where the lip is if nothing stands under it
					lip.x = (int)std::lround(m.originX + (cx + 0.5 + 0.5 * stepX[d]) * m.cellSize);
					lip.z = (int)std::lround(m.originZ + (cz + 0.5 + 0.5 * stepZ[d]) * m.cellSize);
					lip.flush = 0;

					double const below = std::min(200.0, drop / 2.0);
					double const start[3] = { m.originX + (lowX + 0.5) * m.cellSize, lip.y + below, m.originZ + (lowZ + 0.5) * m.cellSize };
					double const way[3] = { (double)-stepX[d], 0.0, (double)-stepZ[d] };
					double nearest = -1.0;
					std::vector<int> const *near2[2] = { &allBuckets[(size_t)lowMap][low], &allBuckets[mi][high] };

					for (std::vector<int> const *list : near2)
					{
						for (int k : *list)
						{
							AlienWaysPolygon const &p = polygons[(size_t)k];

							if (std::fabs(p.up) > 0.5f)
							{
								continue;   // a floor or a ceiling: not a wall
							}

							double const t = LineMeets(p, start, way);

							if (t >= 0.0 && t <= m.cellSize * (double)(walked + 1) && (nearest < 0.0 || t < nearest))
							{
								nearest = t;
							}
						}
					}

					if (nearest >= 0.0)
					{
						lip.flush = 1;
						lip.x = (int)std::lround(start[0] + way[0] * nearest);
						lip.z = (int)std::lround(start[2] + way[2] * nearest);
						flushLips++;
					}

					if (lowMap != (int)mi)
					{
						acrossLips++;
					}

					AvPxBuildUpLips.push_back(lip);
				}
			}
		}
	}
}

// THE CELLS A FACE COVERS, seen from above, by the buckets' own rule (water_map.cpp CellsNear, water_map_near.h): a face that is not drawn, or has too few or too
// many corners, is near no cell. False: none
static bool CellsOfAFace(AlienWaysPolygon const &p, AvPxBuildUpModule const &m, long long *cx0, long long *cx1, long long *cz0, long long *cz1)
{
	if (p.corners < 3 || p.corners > kAlienWaysMostCorners || p.invisible)
	{
		return false;
	}

	int xLow = p.x[0], xHigh = p.x[0], zLow = p.z[0], zHigh = p.z[0];

	for (int i = 1; i < p.corners && i < kAlienWaysMostCorners; i++)
	{
		xLow = std::min(xLow, p.x[i]);
		xHigh = std::max(xHigh, p.x[i]);
		zLow = std::min(zLow, p.z[i]);
		zHigh = std::max(zHigh, p.z[i]);
	}

	return AvPxMapNear_Cells(xLow, xHigh, zLow, zHigh, m.originX, m.originZ, m.cellSize, m.cellsX, m.cellsZ, cx0, cx1, cz0, cz1) > 0;
}

bool AvPxBuildUp_RemakeWindow(char const name[8], int const place[3], int const turn[9])
{
	auto const refuse = [](std::string const &why)
	{
		if (!windowRefusalSaid)
		{
			windowRefusalSaid = true;
			LogString("AvPx water movers: a window of the map was not made again (" + why + "; said once)");
		}

		return false;
	};
	int64_t const started = Platform_Ticks();

	if (!name || !place || !turn || AvPxBuildUpModules.size() != 1 || relief.size() != 1)
	{
		return refuse("no map made with its lists kept");
	}

	// THE LISTS IT READS BY A CELL'S NUMBER, each as long as the map has cells, checked before any is read (Tao 1): the buckets and the unevenness one a cell, the
	// card's cells and its table four numbers a cell on every sheet
	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);
	AvPxBuildUpCard &card = AvPxBuildUpCardInputs;

	if (cells == 0 || keptBuckets.size() != cells || relief[0].size() != cells || !CardListsWhole(card, m.cellsX, m.cellsZ, cells))
	{
		return refuse("the map's lists and the card's are not one size");
	}

	ListedMover *mover = nullptr;

	for (ListedMover &listed : ListedMovers())
	{
		mover = (!mover && memcmp(listed.name, name, sizeof(listed.name)) == 0) ? &listed : mover;
	}

	int active = -1;

	for (int i = 0; i < NumActiveStBlocks && mover && active < 0; i++)
	{
		STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
		active = (sb && memcmp(sb->SBname, name, sizeof(mover->name)) == 0) ? i : active;
	}

	if (!mover || active < 0 || mover->count > keptPolygons.size() || mover->first > keptPolygons.size() - mover->count)
	{
		return refuse("no such mover listed, or it is gone");
	}

	// ITS FACES WHERE IT STANDS NOW, by the listing's own rules: as many as were listed, or the window is not made (a face lost past the world's range)
	std::vector<AlienWaysPolygon> now;
	AlienWaysLevelCounts counts = {};

	if (!AlienWaysLevel_TrackObjectPolygons(active, place, turn, &now, &counts) || now.size() != mover->count)
	{
		return refuse("its faces where it stands are not the ones listed");
	}

	// THE CELLS ITS OLD AND ITS NEW FACES COVER, seen from above (the buckets' own rule: water_map_near.h), and the window: those, one cell wider each way
	long long wx0 = m.cellsX, wx1 = -1, wz0 = m.cellsZ, wz1 = -1;
	std::vector<uint8_t> touched(cells, 0);
	auto const cover = [&](AlienWaysPolygon const &p)
	{
		long long cx0 = 0, cx1 = -1, cz0 = 0, cz1 = -1;

		if (CellsOfAFace(p, m, &cx0, &cx1, &cz0, &cz1))
		{
			for (long long cz = cz0; cz <= cz1; cz++)
			{
				for (long long cx = cx0; cx <= cx1; cx++)
				{
					touched[(size_t)cz * (size_t)m.cellsX + (size_t)cx] = 1;
				}
			}

			wx0 = std::min(wx0, cx0);
			wx1 = std::max(wx1, cx1);
			wz0 = std::min(wz0, cz0);
			wz1 = std::max(wz1, cz1);
		}
	};

	for (size_t i = 0; i < mover->count; i++)
	{
		cover(keptPolygons[mover->first + i]);
		cover(now[i]);
	}

	// ITS FACES PUT AT THEIR NEW PLACE on the list, and every cell they covered or cover now told its faces near it again, in the list's order. What that
	// changes is kept first, to put back if the map or the card's lists cannot be made from it: the faces as they were, and the buckets of the cells touched
	int const first = (int)mover->first, last = (int)(mover->first + mover->count);
	std::vector<AlienWaysPolygon> const facesBefore(keptPolygons.begin() + (std::ptrdiff_t)first, keptPolygons.begin() + (std::ptrdiff_t)last);
	std::vector<std::pair<size_t, std::vector<int> > > bucketsBefore;

	for (size_t i = 0; i < mover->count; i++)
	{
		keptPolygons[mover->first + i] = now[i];
	}

	for (size_t c = 0; c < touched.size(); c++)
	{
		if (!touched[c])
		{
			continue;
		}

		std::vector<int> &bucket = keptBuckets[c];
		bucketsBefore.push_back(std::pair<size_t, std::vector<int> >(c, bucket));
		bucket.erase(std::remove_if(bucket.begin(), bucket.end(), [first, last](int k) { return k >= first && k < last; }), bucket.end());
		long long const cx = (long long)(c % (size_t)m.cellsX), cz = (long long)(c / (size_t)m.cellsX);

		for (int k = first; k < last; k++)
		{
			long long cx0 = 0, cx1 = -1, cz0 = 0, cz1 = -1;

			if (CellsOfAFace(keptPolygons[(size_t)k], m, &cx0, &cx1, &cz0, &cz1) && cx >= cx0 && cx <= cx1 && cz >= cz0 && cz <= cz1)
			{
				bucket.push_back(k);
			}
		}

		std::sort(bucket.begin(), bucket.end());
	}

	auto const putBack = [&]()
	{
		for (size_t i = 0; i < facesBefore.size(); i++)
		{
			keptPolygons[(size_t)first + i] = facesBefore[i];
		}

		for (std::pair<size_t, std::vector<int> > &kept : bucketsBefore)
		{
			keptBuckets[kept.first] = std::move(kept.second);
		}
	};

	if (wx1 < wx0 || wz1 < wz0)
	{
		memcpy(mover->place, place, sizeof(mover->place));
		memcpy(mover->turn, turn, sizeof(mover->turn));
		return true;   // (it covers no cell of the map, before or now: nothing to make again)
	}

	// THE WINDOW MADE AGAIN (water_map.cpp), then the card's lists made again from it, quietly, the card's own state kept as it was
	int const x0 = (int)std::max(0LL, wx0 - 1), z0 = (int)std::max(0LL, wz0 - 1), x1 = (int)std::min((long long)m.cellsX - 1, wx1 + 1), z1 = (int)std::min((long long)m.cellsZ - 1, wz1 + 1);
	FloorsKept remade;

	if (!WaterMap::RemakeWindow(keptPolygons, keptBuckets, x0, z0, x1, z1, first, last, keptFloorOf, relief[0], AvPxCardMaterial_Numbers(cardMaterialKind).pipeLimit, &remade))
	{
		putBack();
		return refuse("the map's window could not be made again");
	}

	FloorsKept floorsBefore = std::move(floorsKept);
	floorsKept = std::move(remade);

	// THE EDGES FOUND AGAIN over the map as it is now, by the whole make's own search (FindTheEdges: the lips and the links), the ones found before kept to put
	// back. The processor's water in the air over each lip (falling, a list a lip, which its step reads lip by lip) is made again as long as the lips, empty:
	// on a level whose card is water, where a window is made, the processor puts nothing in the air
	std::vector<AvPxBuildUpLip> lipsBefore;
	std::vector<Link> linksBefore;
	std::vector<std::deque<Falling> > fallingBefore;
	bool const edgesFound = WaterMap::KeptNothingUnder().size() == cells;

	lipsBefore.swap(AvPxBuildUpLips);
	linksBefore.swap(links);
	fallingBefore.swap(falling);

	if (edgesFound)
	{
		std::vector<std::vector<std::vector<int> > > bucketsOfTheMap(1);
		std::vector<std::vector<uint8_t> > const nothingOfTheMap(1, WaterMap::KeptNothingUnder());
		int flushLips = 0, acrossLips = 0;

		bucketsOfTheMap[0].swap(keptBuckets);
		FindTheEdges(keptPolygons, bucketsOfTheMap, nothingOfTheMap, flushLips, acrossLips);
		keptBuckets.swap(bucketsOfTheMap[0]);
	}

	falling.assign(AvPxBuildUpLips.size(), std::deque<Falling>());

	// (the card's own state is the frame's, not the map's: its time, steps owed, presses and windows stay as they were, and its old lists are moved aside, not
	// copied; MakeCardInputs reads only the card's number before it starts it again. What the lists were laid by is the new lists', as MakeCardInputs says it)
	unsigned const version = card.version;
	double const owed = cardOwed, time = cardTime;
	bool const laid = cardLaidByFloors;
	AvPxBuildUpCard old = std::move(card);

	card = AvPxBuildUpCard();
	card.version = version;
	cardInputsQuiet = true;
	MakeCardInputs();
	cardInputsQuiet = false;

	AvPxBuildUpCard lists = std::move(card);
	card = std::move(old);
	cardOwed = owed;
	cardTime = time;

	// (lists the card could not take, or not the map's size: the map, its floors and the list's faces put back as they were, and the card keeps what it has,
	// and what it was laid by)
	if (!edgesFound || !lists.made || !CardListsWhole(lists, m.cellsX, m.cellsZ, cells))
	{
		WaterMap::UndoWindow(keptFloorOf);
		floorsKept = std::move(floorsBefore);
		AvPxBuildUpLips.swap(lipsBefore);
		links.swap(linksBefore);
		falling.swap(fallingBefore);
		cardLaidByFloors = laid;
		putBack();
		return refuse("the card's lists could not be made from the window");
	}

	WaterMap::KeepWindow();
	memcpy(mover->place, place, sizeof(mover->place));
	memcpy(mover->turn, turn, sizeof(mover->turn));

	// WHAT CHANGED, as one window for the card: the cells where any list the card is sent differs, each with its list's flag (the parts, which the card's choice
	// of ghosts reads, raise the cells'; a list of another length: every cell of it). The whole map when the sheets themselves changed, or what they are laid by
	std::vector<unsigned> changed(cells, 0u);
	bool const sameSheets = cardLaidByFloors == laid && lists.cells.size() == card.cells.size() && lists.next.size() == card.next.size() && lists.width.size() == card.width.size()
		&& lists.taps.size() == card.taps.size() && lists.parts.size() == card.parts.size() && lists.widthLevel.size() == card.widthLevel.size();

	SheetsChanged(lists.cells, card.cells, 4u, kAvPxCardWindowCells, &changed);
	SheetsChanged(lists.parts, card.parts, 1u, kAvPxCardWindowCells, &changed);
	SheetsChanged(lists.next, card.next, 4u, kAvPxCardWindowNext, &changed);
	SheetsChanged(lists.width, card.width, 4u, kAvPxCardWindowWidth, &changed);
	SheetsChanged(lists.widthLevel, card.widthLevel, 4u, kAvPxCardWindowWidth, &changed);
	SheetsChanged(lists.taps, card.taps, 4u, kAvPxCardWindowTaps, &changed);
	CellsChanged(lists.doors, card.doors, 1u, kAvPxCardWindowDoors, &changed);
	CellsChanged(lists.doorUnder, card.doorUnder, 1u, kAvPxCardWindowDoors, &changed);
	CellsChanged(lists.lips, card.lips, 4u, kAvPxCardWindowLips, &changed);

	long long bx0 = m.cellsX, bx1 = -1, bz0 = m.cellsZ, bz1 = -1;
	unsigned flags = 0;

	for (size_t c = 0; c < cells; c++)
	{
		if (changed[c])
		{
			long long const cx = (long long)(c % (size_t)m.cellsX), cz = (long long)(c / (size_t)m.cellsX);

			bx0 = std::min(bx0, cx);
			bx1 = std::max(bx1, cx);
			bz0 = std::min(bz0, cz);
			bz1 = std::max(bz1, cz);
			flags |= changed[c];
		}
	}

	// WHERE A PLACE'S WATER GOES where a cell's places changed sheets (avpx_weather_buildup.h AvPxCardMove): to the place in its cell now holding its height, else
	// the nearest over it there (a top come over it), else the nearest under it (a top gone from under it: the water falls), else the first place the table passed
	// its water to that holds a ground now (its cell holds none: it goes the way it went). Only a place that holds a ground now is named; a place that finds none
	// keeps its water where it was, and is counted
	std::vector<AvPxCardMove> moves;
	long long movedNowhere = 0;
	long long mx0 = bx0, mx1 = bx1, mz0 = bz0, mz1 = bz1;   // (the window widened to hold every place a move names: the card sends a move only inside its windows)

	if (sameSheets && bx1 >= bx0)
	{
		int const sheets = (int)card.cells.size();
		long long const places = (long long)sheets * (long long)cells;
		auto const holds = [&](long long p) { return p >= 0 && p < places && lists.cells[(size_t)(p / (long long)cells)][(size_t)(p % (long long)cells) * 4u] > 0.5f; };
		auto const groundOf = [&](long long p) { return lists.cells[(size_t)(p / (long long)cells)][(size_t)(p % (long long)cells) * 4u + 3u]; };
		double const pipe = AvPxCardMaterial_Numbers(cardMaterialKind).pipeLimit;
		bool const tableKnown = card.next.size() == card.cells.size();

		for (long long cz = bz0; cz <= bz1; cz++)
		{
			for (long long cx = bx0; cx <= bx1; cx++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				for (int s = 0; s < sheets; s++)
				{
					if (!(card.cells[(size_t)s][c * 4u] > 0.5f))
					{
						continue;
					}

					float const y = card.cells[(size_t)s][c * 4u + 3u];
					int same = -1, over = -1, under = -1;

					for (int t2 = 0; t2 < sheets; t2++)
					{
						if (!(lists.cells[(size_t)t2][c * 4u] > 0.5f))
						{
							continue;
						}

						float const y2 = lists.cells[(size_t)t2][c * 4u + 3u];

						same = (same < 0 && std::fabs(y2 - y) <= 2.0f) ? t2 : same;
						over = (y2 < y && (over < 0 || y2 > lists.cells[(size_t)over][c * 4u + 3u])) ? t2 : over;
						under = (y2 > y && (under < 0 || y2 < lists.cells[(size_t)under][c * 4u + 3u])) ? t2 : under;
					}

					int const inCell = same >= 0 ? same : (over >= 0 ? over : under);
					long long const from = (long long)s * (long long)cells + (long long)c;
					long long to = inCell >= 0 ? (long long)inCell * (long long)cells + (long long)c : -1;

					for (int side = 0; to < 0 && tableKnown && side < 4; side++)
					{
						float const way = card.next[(size_t)s][c * 4u + (size_t)side];
						long long const p = (way >= 0.0f && way < (float)places) ? (long long)way : -1;

						to = (holds(p) && IsRealNumber(groundOf(p)) && std::fabs((double)groundOf(p) - (double)y) <= pipe) ? p : to;   // (the same floor the table meant: a place's number may name another one now)
					}

					movedNowhere += to < 0 ? 1 : 0;

					if (to >= 0 && to != from)
					{
						AvPxCardMove move;
						long long const toCell = to % (long long)cells;

						move.from = AvPxTall_NameOfPlace(m.cellsX, m.cellsZ, sheets, from);
						move.to = AvPxTall_NameOfPlace(m.cellsX, m.cellsZ, sheets, to);
						moves.push_back(move);
						mx0 = std::min(mx0, toCell % (long long)m.cellsX);
						mx1 = std::max(mx1, toCell % (long long)m.cellsX);
						mz0 = std::min(mz0, toCell / (long long)m.cellsX);
						mz1 = std::max(mz1, toCell / (long long)m.cellsX);
					}
				}
			}
		}
	}

	bx0 = mx0;
	bx1 = mx1;
	bz0 = mz0;
	bz1 = mz1;

	// the new lists, and the window that says where
	card.cells = std::move(lists.cells);
	card.next = std::move(lists.next);
	card.width = std::move(lists.width);
	card.widthLevel = std::move(lists.widthLevel);
	card.parts = std::move(lists.parts);
	card.doors = std::move(lists.doors);
	card.doorUnder = std::move(lists.doorUnder);
	card.taps = std::move(lists.taps);
	card.lips = std::move(lists.lips);

	if (!sameSheets || (bx1 >= bx0 && card.windows.size() >= (size_t)kAvPxCardMostWindows))
	{
		AvPxCardWindow whole;
		whole.x0 = 0;
		whole.z0 = 0;
		whole.x1 = m.cellsX - 1;
		whole.z1 = m.cellsZ - 1;
		whole.lists = kAvPxCardWindowCells | kAvPxCardWindowNext | kAvPxCardWindowWidth | kAvPxCardWindowDoors | kAvPxCardWindowTaps | kAvPxCardWindowLips;
		card.windows.assign(1u, whole);
	}
	else if (bx1 >= bx0)
	{
		AvPxCardWindow window;
		window.x0 = (int)bx0;
		window.z0 = (int)bz0;
		window.x1 = (int)bx1;
		window.z1 = (int)bz1;
		window.lists = flags;
		card.windows.push_back(window);
	}

	card.moves.insert(card.moves.end(), moves.begin(), moves.end());
	lastWindow.ms = 1000.0 * (double)(Platform_Ticks() - started) / (double)std::max<int64_t>(1, Platform_TicksPerSecond());
	lastWindow.moves = (long long)moves.size();
	lastWindow.movedNowhere = movedNowhere;
	return true;
}

namespace
{
	// HOW MANY NUMBERS OF TWO LISTS DIFFER (the window check), by their bytes, stride numbers a cell; a list of another length counts whole. The first that differs
	// is said in *first, by its list, sheet, cell and number
	template <typename T>
	long long ListApart(std::vector<T> const &x, std::vector<T> const &y, size_t stride, int cellsX, char const *what, size_t sheet, std::string *first)
	{
		if (x.size() != y.size())
		{
			*first = first->empty() ? std::string(what) + " of sheet " + std::to_string(sheet) + ": not the same length" : *first;
			return (long long)std::max(x.size(), y.size()) + 1;
		}

		long long count = 0;

		for (size_t i = 0; i < x.size(); i++)
		{
			if (memcmp(&x[i], &y[i], sizeof(T)) != 0)
			{
				count++;

				if (first->empty() && cellsX > 0)
				{
					size_t const c = i / stride;
					*first = std::string(what) + " of sheet " + std::to_string(sheet) + " at cell " + std::to_string((long long)(c % (size_t)cellsX)) + ", "
						+ std::to_string((long long)(c / (size_t)cellsX)) + ", number " + std::to_string(i % stride) + ": " + std::to_string((double)x[i]) + " against "
						+ std::to_string((double)y[i]);
				}
			}
		}

		return count;
	}

	template <typename T>
	long long SheetsApart(std::vector<std::vector<T> > const &x, std::vector<std::vector<T> > const &y, size_t stride, int cellsX, char const *what, std::string *first)
	{
		std::vector<T> const none;
		long long count = 0;

		for (size_t s = 0; s < std::max(x.size(), y.size()); s++)
		{
			count += ListApart(s < x.size() ? x[s] : none, s < y.size() ? y[s] : none, stride, cellsX, what, s, first);
		}

		return count;
	}

	// two cards' lists held number by number: every list the card is sent, and the parts
	long long CardApart(AvPxBuildUpCard const &a, AvPxBuildUpCard const &b, std::string *first)
	{
		int const cellsX = a.cellsX;

		return SheetsApart(a.cells, b.cells, 4u, cellsX, "cells", first) + SheetsApart(a.next, b.next, 4u, cellsX, "the table", first)
			+ SheetsApart(a.width, b.width, 4u, cellsX, "the widths", first) + SheetsApart(a.widthLevel, b.widthLevel, 4u, cellsX, "the widths with no mover", first)
			+ SheetsApart(a.parts, b.parts, 1u, cellsX, "the parts", first)
			+ SheetsApart(a.taps, b.taps, 4u, cellsX, "the taps", first) + ListApart(a.doors, b.doors, 1u, cellsX, "the doors", 0u, first)
			+ ListApart(a.doorUnder, b.doorUnder, 1u, cellsX, "the doors' under", 0u, first) + ListApart(a.lips, b.lips, 4u, cellsX, "the lips", 0u, first);
	}

	// the changes from a to b that no window of b's names: a cell whose list changed, outside every window that names that list
	long long ChangesNoWindowNames(AvPxBuildUpCard const &a, AvPxBuildUpCard const &b)
	{
		size_t const cells = (size_t)(b.cellsX > 0 ? b.cellsX : 0) * (size_t)(b.cellsZ > 0 ? b.cellsZ : 0);
		std::vector<unsigned> changed(cells, 0u);

		SheetsChanged(a.cells, b.cells, 4u, kAvPxCardWindowCells, &changed);
		SheetsChanged(a.parts, b.parts, 1u, kAvPxCardWindowCells, &changed);
		SheetsChanged(a.next, b.next, 4u, kAvPxCardWindowNext, &changed);
		SheetsChanged(a.width, b.width, 4u, kAvPxCardWindowWidth, &changed);
		SheetsChanged(a.widthLevel, b.widthLevel, 4u, kAvPxCardWindowWidth, &changed);
		SheetsChanged(a.taps, b.taps, 4u, kAvPxCardWindowTaps, &changed);
		CellsChanged(a.doors, b.doors, 1u, kAvPxCardWindowDoors, &changed);
		CellsChanged(a.doorUnder, b.doorUnder, 1u, kAvPxCardWindowDoors, &changed);
		CellsChanged(a.lips, b.lips, 4u, kAvPxCardWindowLips, &changed);

		long long missed = 0;

		for (size_t c = 0; c < cells; c++)
		{
			int const cx = (int)(c % (size_t)b.cellsX), cz = (int)(c / (size_t)b.cellsX);
			unsigned named = 0;

			for (AvPxCardWindow const &w : b.windows)
			{
				named |= (cx >= w.x0 && cx <= w.x1 && cz >= w.z0 && cz <= w.z1) ? w.lists : 0u;
			}

			missed += (changed[c] & ~named) != 0 ? 1 : 0;
		}

		return missed;
	}
}

namespace
{
	// a card's lists as the check by heights and joins takes them (water_places_apart.h)
	AvPxPlacesLists PlacesListsOf(AvPxBuildUpCard const &card)
	{
		AvPxPlacesLists lists;

		lists.cells = &card.cells;
		lists.next = &card.next;
		lists.width = &card.width;
		return lists;
	}

	// A CARD'S LISTS WITH NO MORE SHEETS THAN ANOTHER'S, where the sheets past those hold no floor: a map made again over a window keeps a sheet a mover's top once
	// took, and a whole making with the mover elsewhere has none there. A sheet that holds a floor is never let go, and the two are then not one length
	AvPxBuildUpCard WithSheets(AvPxBuildUpCard card, size_t sheets)
	{
		auto const cutTo = [](auto &lists, size_t count) { lists.resize(std::min(lists.size(), count)); };

		while (card.cells.size() > std::max<size_t>(1u, sheets))
		{
			std::vector<float> const &last = card.cells.back();
			bool floor = false;

			for (size_t i = 0; i < last.size(); i += 4u)
			{
				floor = floor || last[i] > 0.5f;
			}

			if (floor)
			{
				break;
			}

			size_t const count = card.cells.size() - 1u;

			if (card.lipSheets == (int)card.cells.size())
			{
				card.lipSheets = (int)count;
				card.lips.resize(card.lips.size() / card.cells.size() * count);
			}

			cutTo(card.cells, count);
			cutTo(card.next, count);
			cutTo(card.width, count);
			cutTo(card.widthLevel, count);
			cutTo(card.parts, count);
			cutTo(card.taps, count);
		}

		return card;
	}
}

void AvPxBuildUp_CheckWindow()
{
	if (!AvPxBuildUp_WindowCheckAsked() || !waterMaterial)
	{
		return;
	}

	std::vector<ListedMover> const movers = ListedMovers();
	int checked = 0;

	for (ListedMover const &mover : movers)
	{
		// its track's far end: the last section's pivot at its end, and the object's offset from it (a turn on the way is not followed: the check holds two makes
		// of the one list against each other, whatever the place)
		STRATEGYBLOCK const *object = nullptr;

		for (int i = 0; i < NumActiveStBlocks && !object; i++)
		{
			STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
			object = (sb && sb->I_SBtype == I_BehaviourTrackObject && memcmp(sb->SBname, mover.name, sizeof(mover.name)) == 0) ? sb : nullptr;
		}

		TRACK_OBJECT_BEHAV_BLOCK const *const block = object ? (TRACK_OBJECT_BEHAV_BLOCK const *)object->SBdataptr : nullptr;
		TRACK_CONTROLLER const *const track = block ? block->to_track : nullptr;

		if (!track || track->num_sections < 1 || !track->sections || checked >= 4)
		{
			continue;
		}

		TRACK_SECTION_DATA const &last = track->sections[track->num_sections - 1];
		int const farEnd[3] = { last.pivot_start.vx + last.pivot_travel.vx + last.object_offset.vx, last.pivot_start.vy + last.pivot_travel.vy + last.object_offset.vy,
			last.pivot_start.vz + last.pivot_travel.vz + last.object_offset.vz };

		// THE WHOLE MAP with the mover at its far end
		MoverPlacesAsked().clear();
		MoverPlacesAsked().push_back({ std::string(mover.name, sizeof(mover.name)), { farEnd[0], farEnd[1], farEnd[2] } });
		AvPxBuildUp_Make();
		AvPxBuildUpCard const whole = AvPxBuildUpCardInputs;

		// AND THE SAME MAP WITH EVERY FLOOR LAID TOGETHER, the movers' with the level's (water_map.h FloorsLaidTogether): the same floors on other sheets. Held by the
		// floors' heights and by what they join (water_places_apart.h), it shows that naming the movers' tops after the level's own places changed no water
		WaterMap::FloorsLaidTogether() = true;
		AvPxBuildUp_Make();
		WaterMap::FloorsLaidTogether() = false;
		AvPxPlacesApart const named = AvPxPlaces_Apart((size_t)std::max(0, whole.cellsX) * (size_t)std::max(0, whole.cellsZ), PlacesListsOf(whole), PlacesListsOf(AvPxBuildUpCardInputs));
		size_t const sheetsTogether = AvPxBuildUpCardInputs.cells.size();

		// THE MAP as the level starts, then made again over the window with the mover at its far end: every list held against the whole map's, and every change
		// from the start inside a window that names its list
		MoverPlacesAsked().clear();
		AvPxBuildUp_Make();
		AvPxBuildUpCard const start = AvPxBuildUpCardInputs;
		bool const remade = AvPxBuildUp_RemakeWindow(mover.name, farEnd, mover.turn);
		LastWindow const made = lastWindow;
		AvPxBuildUpCard const windowed = AvPxBuildUpCardInputs;
		std::string firstApart, firstChanged;
		long long const apartCount = CardApart(WithSheets(whole, windowed.cells.size()), WithSheets(windowed, whole.cells.size()), &firstApart);
		long long const changedFromStart = CardApart(start, windowed, &firstChanged);
		long long const notNamed = ChangesNoWindowNames(start, windowed);
		size_t const windows = windowed.windows.size();

		// AN UNCHANGED LIST made again over a window: nothing may change
		AvPxBuildUp_Make();
		AvPxBuildUpCard const again = AvPxBuildUpCardInputs;
		bool const remadeSame = AvPxBuildUp_RemakeWindow(mover.name, mover.place, mover.turn);
		std::string firstUnchanged;
		long long const unchangedApart = CardApart(again, AvPxBuildUpCardInputs, &firstUnchanged);
		bool const agrees = apartCount == 0 && unchangedApart == 0 && notNamed == 0 && remade && remadeSame && named.held && named.All() == 0;

		LogString("AvPx water movers, the window check: the track object " + NameInHex(mover.name) + " from " + std::to_string(mover.place[0]) + " " + std::to_string(mover.place[1]) + " "
			+ std::to_string(mover.place[2]) + " to its track's far end " + std::to_string(farEnd[0]) + " " + std::to_string(farEnd[1]) + " " + std::to_string(farEnd[2]) + ": the window "
			+ (remade ? "made" : "NOT made") + " in " + std::to_string(made.ms) + " ms, " + std::to_string(changedFromStart) + " numbers of the card's lists changed from the start ("
			+ std::to_string(windows) + " windows, " + std::to_string(notNamed) + " changed cells no window names with their list; " + std::to_string(made.moves) + " places' water moved, "
			+ std::to_string(made.movedNowhere) + " with no place to go); against the whole map made with it there " + std::to_string(apartCount) + " apart"
			+ (firstApart.empty() ? std::string() : " (the first: " + firstApart + ")") + "; an unchanged list made again over its window " + (remadeSame ? "made" : "NOT made") + ", "
			+ std::to_string(unchangedApart) + " apart" + (firstUnchanged.empty() ? std::string() : " (the first: " + firstUnchanged + ")")
			+ "; the level's floors keeping their sheets (" + std::to_string(whole.cells.size()) + " in all) against every floor laid together (" + std::to_string(sheetsTogether)
			+ "), by height and by what they join: " + (!named.held ? std::string("NOT HELD") : std::to_string(named.places) + " floors, " + std::to_string(named.floorsMissing) + " with no floor at their height, "
				+ std::to_string(named.floorsOther) + " with other rain or hold, " + std::to_string(named.joinsOther) + " sides joined to another floor, " + std::to_string(named.widthsOther) + " through another width"
				+ (named.firstCell >= 0 && whole.cellsX > 0 ? " (the first at cell " + std::to_string(named.firstCell % whole.cellsX) + ", " + std::to_string(named.firstCell / whole.cellsX) + ")" : std::string())) + (agrees ? ": AGREES" : ": DOES NOT AGREE"));
		checked++;
	}

	// the map as the level starts, whatever the check did
	MoverPlacesAsked().clear();
	AvPxBuildUp_Make();
	LogString("AvPx water movers, the window check: " + std::to_string(checked) + " of " + std::to_string(movers.size()) + " listed track objects checked (those with a track, at most 4)");
}

namespace
{
	int const kMostReadyMakings = 256;   // (ours) how many times a level's start may make the map again for its movers' steps: past it the movers left stay as the level starts

	// A LIST OF NUMBERS FOR EVERY READY LIST AND SHEET, of the map as it stands: kAvPxSheetsMost sheets always, a sheet the map has not made as the card's lists have a
	// sheet with no floor on it (water_under_cover.h AvPxUnderCover_CardLists), so two makings of a different count of sheets are held cell by cell all the same
	struct ReadyMap
	{
		size_t cells = 0;
		int sheets = 0;                                          // how many the map has
		bool has[kAvPxReadyLists] = {};                          // whether the level has the list at all
		std::vector<std::vector<float> > lists[kAvPxReadyLists]; // a sheet each
	};

	bool ReadyMapNow(ReadyMap *map)
	{
		*map = ReadyMap();

		AvPxBuildUpCard const &card = AvPxBuildUpCardInputs;
		size_t const cells = AvPxBuildUpModules.size() == 1 ? AvPxBuildUpModules[0].groundY.size() : 0u, sheets = card.cells.size();
		size_t const lipSheets = card.lipSheets > 0 ? (size_t)card.lipSheets : 0u;

		if (cells == 0 || !card.made || !cardLaidByFloors || sheets < 1u || sheets > (size_t)kAvPxSheetsMost || !CardListsWhole(card, card.cellsX, card.cellsZ, cells) || relief.size() != 1
			|| relief[0].size() != cells || keptBuckets.size() != cells || floorsKept.floors.sheets != (int)sheets || floorsKept.floors.sky.size() != cells || floorsKept.viewY.size() != sheets * cells
			|| floorsKept.viewHas.size() != sheets * cells || card.parts.size() != sheets || card.lips.size() != lipSheets * cells * 4u || lipSheets > sheets)
		{
			return false;
		}

		map->cells = cells;
		map->sheets = (int)sheets;

		// (the lists a level may have none of are the same length as each other when it has them: a sheet each, or one for the map)
		std::vector<std::vector<float> > const *const given[] = { &card.cells, &card.next, &card.width, &card.widthLevel, nullptr, &card.taps };

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			size_t const stride = AvPxReady_Stride(l);

			map->lists[l].assign(AvPxReady_OneSheet(l) ? 1u : (size_t)kAvPxSheetsMost, std::vector<float>(cells * stride, (l == kAvPxReadyCells || l == kAvPxReadyWidth || l == kAvPxReadyWidthLevel || l == kAvPxReadyTaps
				|| l == kAvPxReadyDoors) ? 0.0f : l == kAvPxReadyReal ? kAvPxUnderCoverNoFloor : -1.0f));
			map->has[l] = true;

			if (l <= kAvPxReadyTaps && l != kAvPxReadyLips)
			{
				std::vector<std::vector<float> > const &from = *given[l];

				map->has[l] = !from.empty();

				if (!from.empty() && from.size() != sheets)
				{
					return false;
				}

				for (size_t s = 0; s < from.size(); s++)
				{
					if (from[s].size() != cells * stride)
					{
						return false;
					}

					map->lists[l][s] = from[s];
				}
			}
		}

		if ((!card.doors.empty() && card.doors.size() != cells) || card.doorUnder.size() != card.doors.size())
		{
			return false;
		}

		map->has[kAvPxReadyDoors] = map->has[kAvPxReadyDoorUnder] = !card.doors.empty();

		if (!card.doors.empty())
		{
			map->lists[kAvPxReadyDoors][0] = card.doors;
			map->lists[kAvPxReadyDoorUnder][0] = card.doorUnder;
		}

		for (size_t s = 0; s < lipSheets; s++)
		{
			std::copy_n(card.lips.begin() + (std::ptrdiff_t)(s * cells * 4u), cells * 4u, map->lists[kAvPxReadyLips][s].begin());
		}

		for (size_t c = 0; c < cells; c++)
		{
			map->lists[kAvPxReadySky][0][c] = (float)floorsKept.floors.sky[c];

			for (size_t s = 0; s < (size_t)kAvPxSheetsMost; s++)
			{
				if (s >= sheets)
				{
					// (a sheet with no floor in the cell: the material's hold, and the first face's height, which a read blended across its edge can stay on)
					map->lists[kAvPxReadyCells][s][c * 4u + 2u] = card.capMm;
					map->lists[kAvPxReadyCells][s][c * 4u + 3u] = (float)AvPxBuildUpModules[0].groundY[c] + relief[0][c];
					continue;
				}

				if (card.parts[s].size() != cells)
				{
					return false;
				}

				map->lists[kAvPxReadyPart][s][c] = (float)card.parts[s][c];

				if (floorsKept.viewHas[s * cells + c] != 0)
				{
					map->lists[kAvPxReadyReal][s][c] = floorsKept.viewY[s * cells + c];
					map->lists[kAvPxReadyTopOf][s][c] = (float)WaterMap::MoverOfPart(card.parts[s][c], keptBuckets[c]);
				}
			}
		}

		return true;
	}

	// ONE CELL'S NUMBERS on the first `sheets` sheets, laid as water_ready_places.h has a cell's: list by list, sheet by sheet, only the lists the level has
	std::vector<float> ReadyCellOf(ReadyMap const &map, bool const has[kAvPxReadyLists], int sheets, size_t c)
	{
		std::vector<float> numbers;

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			size_t const stride = AvPxReady_Stride(l), count = !has[l] ? 0u : AvPxReady_OneSheet(l) ? 1u : (size_t)sheets;

			for (size_t s = 0; s < count; s++)
			{
				numbers.insert(numbers.end(), map.lists[l][s].begin() + (std::ptrdiff_t)(c * stride), map.lists[l][s].begin() + (std::ptrdiff_t)((c + 1u) * stride));
			}
		}

		return numbers;
	}

	// which cells of two maps differ, in any list on any of the first `sheets` sheets, by their bytes
	std::vector<uint8_t> ReadyMapsApart(ReadyMap const &a, ReadyMap const &b, int sheets = kAvPxSheetsMost)
	{
		std::vector<uint8_t> apart(a.cells, 1);

		if (a.cells != b.cells)
		{
			return apart;
		}

		for (size_t c = 0; c < a.cells; c++)
		{
			bool same = true;

			for (int l = 0; l < kAvPxReadyLists && same; l++)
			{
				size_t const stride = AvPxReady_Stride(l);

				for (size_t s = 0; s < a.lists[l].size() && s < (size_t)sheets && same; s++)
				{
					same = memcmp(&a.lists[l][s][c * stride], &b.lists[l][s][c * stride], stride * sizeof(float)) == 0;
				}
			}

			apart[c] = same ? 0 : 1;
		}

		return apart;
	}

	// ONE MAKING FOR A STEP, or for a pair of steps: the cells it changed from the start, each with all its numbers on all the sheets there can be
	struct ReadyMaking
	{
		AvPxReadyCells cells;
	};

	// WHAT ONE LISTED MOVER HAS while its places are made ready
	struct ReadyMover
	{
		std::vector<AvPxTrackStep> steps;
		AvPxTrackPose start;                 // where it stands as the level starts
		std::string leftOut;                 // why it is not followed; empty: it is
		std::vector<int32_t> makingOfStep;   // each step's making; steps that make the same map share one
		std::vector<std::vector<uint8_t> > touches;   // for each step, a cell each: 1 where a face of its is over the cell or a number of the cell's changed, 2 for a
		                                              // cell beside one of those, else 0
	};

	// WHETHER TWO MOVERS STAND CLEAR OF EACH OTHER, each at one step: no cell one touches is a cell the other touches or one beside it. Then what the two make together
	// is what each makes by itself, for a cell is made from the faces near it and the cells beside it
	bool ReadyStepsClear(std::vector<uint8_t> const &a, std::vector<uint8_t> const &b)
	{
		for (size_t c = 0; c < a.size() && c < b.size(); c++)
		{
			if (a[c] != 0 && b[c] != 0 && (a[c] == 1 || b[c] == 1))
			{
				return false;
			}
		}

		return a.size() == b.size();
	}

	// THE STEPS OF EACH LISTED MOVER'S TRACK, or why it has none
	std::vector<ReadyMover> ReadyMoversSteps(double reach)
	{
		std::vector<ReadyMover> all(ListedMovers().size());

		for (size_t i = 0; i < all.size(); i++)
		{
			ListedMover const &listed = ListedMovers()[i];
			ReadyMover &mover = all[i];
			STRATEGYBLOCK const *object = nullptr;

			memcpy(mover.start.place, listed.place, sizeof(mover.start.place));
			memcpy(mover.start.turn, listed.turn, sizeof(mover.start.turn));

			for (int k = 0; k < NumActiveStBlocks && !object; k++)
			{
				STRATEGYBLOCK const *const sb = ActiveStBlockList[k];
				object = (sb && sb->I_SBtype == I_BehaviourTrackObject && memcmp(sb->SBname, listed.name, sizeof(listed.name)) == 0) ? sb : nullptr;
			}

			TRACK_OBJECT_BEHAV_BLOCK const *const block = object ? (TRACK_OBJECT_BEHAV_BLOCK const *)object->SBdataptr : nullptr;
			TRACK_CONTROLLER const *const track = block ? block->to_track : nullptr;

			if (!listed.followed)
			{
				mover.leftOut = "not one of the movers named";
			}
			else if (!track || !track->sections || track->num_sections < 1 || !object->DynPtr)
			{
				mover.leftOut = "it has no track";
			}
			else if (track->loop || track->loop_backandforth)
			{
				mover.leftOut = "its track goes round without end";
			}
			else if (track->num_sections > kAvPxReadyMostSteps)
			{
				mover.leftOut = "its track has " + std::to_string(track->num_sections) + " sections, past the " + std::to_string(kAvPxReadyMostSteps) + " steps a mover may have";
			}
			else
			{
				std::vector<int> lengths;
				MATRIXCH const turned = object->DynPtr->OrientMat;

				for (int s = 0; s < track->num_sections; s++)
				{
					lengths.push_back(track->sections[s].time_for_section);
				}

				AvPxTrackPoseAt const poseAt = [track, turned](int section, int timer)
				{
					AvPxTrackPose pose;
					VECTORCH at = { 0, 0, 0 };
					MATRIXCH turn = turned;   // (a track that does not turn its object leaves it as it is)

					Track_PoseAt(track, section, timer, &at, &turn);
					pose.place[0] = at.vx;
					pose.place[1] = at.vy;
					pose.place[2] = at.vz;
					TurnOf(turn, pose.turn);
					return pose;
				};

				if (!AvPxTrackSteps_Make(lengths, listed.radius, reach, kAvPxReadyMostSteps, poseAt, &mover.steps))
				{
					mover.leftOut = "its track needs more than " + std::to_string(kAvPxReadyMostSteps) + " steps, or a section of it takes no time";
				}
			}
		}

		return all;
	}
}

void AvPxBuildUp_MakeReadyPlaces()
{
	readyKept = ReadyKept();

	if (!waterMaterial || !(AvPxBuildUp_MoversFrameAsked() || AvPxBuildUp_WindowCheckAsked()) || ListedMovers().empty() || AvPxBuildUpModules.size() != 1)
	{
		return;
	}

	int64_t const started = Platform_Ticks();
	ReadyMap start;

	if (!ReadyMapNow(&start))
	{
		LogString("AvPx water movers, places made ready: none, for the card is not laid by the level's floors, or its lists are not the map's size: every mover stays as the level starts");
		return;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	std::vector<ReadyMover> movers = ReadyMoversSteps(AvPxMoversFrame_Reach((double)m.cellSize));
	std::vector<ReadyMaking> makings(1u);   // (the first: the map as the level starts, no cell changed)
	int windows = 0, sheetsMost = start.sheets;
	bool sound = true;                      // every list the start has not, no step has either
	auto const standAt = [&](size_t mover, AvPxTrackPose const &pose)
	{
		char name[8];

		memcpy(name, ListedMovers()[mover].name, sizeof(name));
		windows++;

		return AvPxBuildUp_RemakeWindow(name, pose.place, pose.turn);
	};
	// (the map as it stands now, held against the start: its making's number, one made before when it is the same; -1: the map could not be read)
	auto const makingNow = [&](std::vector<uint8_t> *touches) -> int32_t
	{
		ReadyMap now;
		ReadyMaking making;
		bool all[kAvPxReadyLists];

		if (!ReadyMapNow(&now))
		{
			return -1;
		}

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			all[l] = true;
			sound = sound && (start.has[l] || !now.has[l]);
		}

		sheetsMost = std::max(sheetsMost, now.sheets);

		std::vector<uint8_t> const apart = ReadyMapsApart(start, now);

		for (size_t c = 0; c < apart.size(); c++)
		{
			if (apart[c])
			{
				making.cells[(int32_t)c] = ReadyCellOf(now, all, kAvPxSheetsMost, c);

				if (touches)
				{
					(*touches)[c] = 1;
				}
			}
		}

		for (size_t k = 0; k < makings.size(); k++)
		{
			if (makings[k].cells == making.cells)
			{
				return (int32_t)k;
			}
		}

		makings.push_back(making);
		return (int32_t)makings.size() - 1;
	};

	// EACH MOVER BY ITSELF at every step, the others as the level starts
	for (size_t i = 0; i < movers.size(); i++)
	{
		ReadyMover &mover = movers[i];

		if (!mover.leftOut.empty())
		{
			continue;
		}

		if (windows + (int)mover.steps.size() + 1 > kMostReadyMakings)
		{
			mover.leftOut = "the level's movers have more steps than its start may make";
			continue;
		}

		for (AvPxTrackStep const &step : mover.steps)
		{
			std::vector<uint8_t> touches(start.cells, 0);
			int32_t const making = standAt(i, step.pose) ? makingNow(&touches) : -1;

			if (making < 0)
			{
				mover.leftOut = "the map could not be made at a step of its track";
				break;
			}

			mover.makingOfStep.push_back(making);

			for (size_t k = 0; k < ListedMovers()[i].count; k++)
			{
				long long cx0 = 0, cx1 = -1, cz0 = 0, cz1 = -1;

				if (CellsOfAFace(keptPolygons[ListedMovers()[i].first + k], m, &cx0, &cx1, &cz0, &cz1))
				{
					for (long long cz = cz0; cz <= cz1; cz++)
					{
						for (long long cx = cx0; cx <= cx1; cx++)
						{
							touches[(size_t)cz * (size_t)m.cellsX + (size_t)cx] = 1;
						}
					}
				}
			}

			for (int c = 0; c < (int)start.cells; c++)
			{
				for (int dz = -1; dz <= 1 && touches[(size_t)c] == 1; dz++)
				{
					for (int dx = -1; dx <= 1; dx++)
					{
						int const x = c % m.cellsX + dx, z = c / m.cellsX + dz;

						if (x >= 0 && z >= 0 && x < m.cellsX && z < m.cellsZ)
						{
							uint8_t &beside = touches[(size_t)z * (size_t)m.cellsX + (size_t)x];

							beside = beside == 0 ? 2 : beside;
						}
					}
				}
			}

			mover.touches.push_back(touches);
		}

		sound = standAt(i, mover.start) && sound;
	}

	// WHICH COME NEAR EACH OTHER at some pair of their steps: two that do are taken to those pairs together; three or more joined that way stay as the level starts
	std::vector<std::vector<size_t> > shares(movers.size());

	for (size_t i = 0; i < movers.size(); i++)
	{
		for (size_t k = i + 1u; k < movers.size(); k++)
		{
			bool one = false;

			for (size_t p = 0; p < movers[i].touches.size() && !one && movers[i].leftOut.empty() && movers[k].leftOut.empty(); p++)
			{
				for (size_t q = 0; q < movers[k].touches.size() && !one; q++)
				{
					one = !ReadyStepsClear(movers[i].touches[p], movers[k].touches[q]);
				}
			}

			if (one)
			{
				shares[i].push_back(k);
				shares[k].push_back(i);
			}
		}
	}

	for (size_t i = 0; i < movers.size(); i++)
	{
		if (shares[i].size() > 1u)
		{
			movers[i].leftOut = "it comes near two or more movers";

			for (size_t const k : shares[i])
			{
				movers[k].leftOut = "it comes near a mover that comes near others";
			}
		}
	}

	// THE PAIRS, AND THE SETS OF BOTH KINDS
	struct Sorted
	{
		int32_t movers[2], steps[2];
		std::vector<int32_t> makingOf;
	};

	std::vector<Sorted> sorted;

	for (size_t i = 0; i < movers.size(); i++)
	{
		if (!movers[i].leftOut.empty() || (shares[i].size() == 1u && shares[i][0] < i))
		{
			continue;
		}

		Sorted one = { { (int32_t)i, -1 }, { (int32_t)movers[i].steps.size(), 1 }, movers[i].makingOfStep };

		if (shares[i].size() == 1u)
		{
			size_t const k = shares[i][0];
			ReadyMover const &a = movers[i], &b = movers[k];
			bool whole = true;

			one.movers[1] = (int32_t)k;
			one.steps[1] = (int32_t)b.steps.size();
			one.makingOf.clear();

			for (size_t p = 0; p < a.steps.size() && whole; p++)
			{
				bool stands = false;

				for (size_t q = 0; q < b.steps.size() && whole; q++)
				{
					// (a pair that stands clear is the two makings joined; every other is really made: two steps that change nothing by themselves can still change
					// something together, a gap both doors narrow)
					if (ReadyStepsClear(a.touches[p], b.touches[q]))
					{
						ReadyMaking joined = makings[(size_t)a.makingOfStep[p]];
						AvPxReadyCells const &others = makings[(size_t)b.makingOfStep[q]].cells;

						joined.cells.insert(others.begin(), others.end());
						makings.push_back(joined);
						one.makingOf.push_back((int32_t)makings.size() - 1);
						continue;
					}

					whole = windows + 4 <= kMostReadyMakings && (stands || standAt(i, a.steps[p].pose)) && standAt(k, b.steps[q].pose);
					stands = true;

					int32_t const making = whole ? makingNow(nullptr) : -1;

					whole = making >= 0;
					one.makingOf.push_back(making);
				}
			}

			if (!whole)
			{
				movers[i].leftOut = movers[k].leftOut = "it comes near another mover, and their pairs of steps are past what a level's start may make, or one could not be made";
			}

			sound = standAt(i, movers[i].start) && standAt(k, movers[k].start) && sound;

			if (!whole)
			{
				continue;
			}
		}

		sorted.push_back(one);
	}

	// THE MAP IS LEFT AS THE LEVEL STARTS, on as many sheets as any step needed: held against the start number by number
	ReadyMap end;
	bool const asItStarted = ReadyMapNow(&end) && [&]() { std::vector<uint8_t> const apart = ReadyMapsApart(start, end); return std::none_of(apart.begin(), apart.end(), [](uint8_t a) { return a != 0; }); }()
		&& end.sheets == sheetsMost;

	AvPxBuildUpCardInputs.windows.clear();   // (the card is sent the lists whole when it first draws: nothing it has sent yet is out of date)
	AvPxBuildUpCardInputs.moves.clear();

	// EVERY MAKING CUT to the sheets there are, and sorted into sets
	AvPxReadyPlaces &places = readyKept.places;

	places.cellsX = m.cellsX;
	places.cellsZ = m.cellsZ;
	places.sheets = sheetsMost;

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		places.listSheets[l] = !start.has[l] ? 0 : AvPxReady_OneSheet(l) ? 1 : sheetsMost;
	}

	auto const cut = [&](std::vector<float> const &numbers)
	{
		std::vector<float> kept;
		size_t at = 0;

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			size_t const stride = AvPxReady_Stride(l), all = (AvPxReady_OneSheet(l) ? 1u : (size_t)kAvPxSheetsMost) * stride, some = (size_t)places.listSheets[l] * stride;

			kept.insert(kept.end(), numbers.begin() + (std::ptrdiff_t)at, numbers.begin() + (std::ptrdiff_t)(at + some));
			at += all;
		}

		return kept;
	};

	bool good = sound && asItStarted;

	for (size_t i = 0; i < sorted.size() && good; i++)
	{
		AvPxReadyCells startCells;
		std::vector<AvPxReadyCells> its;
		std::map<int32_t, int32_t> itsNumber;
		std::vector<int32_t> makingOf;

		for (int32_t const making : sorted[i].makingOf)
		{
			if (itsNumber.find(making) == itsNumber.end())
			{
				itsNumber[making] = (int32_t)its.size();
				its.push_back(AvPxReadyCells());

				for (AvPxReadyCells::value_type const &cell : makings[(size_t)making].cells)
				{
					its.back()[cell.first] = cut(cell.second);

					if (startCells.find(cell.first) == startCells.end())
					{
						startCells[cell.first] = ReadyCellOf(start, start.has, sheetsMost, (size_t)cell.first);
					}
				}
			}

			makingOf.push_back(itsNumber[making]);
		}

		good = AvPxReady_AddSets(&places, sorted[i].movers, sorted[i].steps, startCells, its, makingOf);
	}

	long long heirs = 0, heirless = 0, cellsInAll = 0, contents = 0;

	if (good)
	{
		AvPxReady_FindHeirs(&places, AvPxCardMaterial_Numbers(cardMaterialKind).pipeLimit, [&start](int32_t place, float *y)
		{
			size_t const s = (size_t)place / start.cells, c = (size_t)place % start.cells;

			*y = start.lists[kAvPxReadyCells][s][c * 4u + 3u];
			return start.lists[kAvPxReadyCells][s][c * 4u] > 0.5f;
		});
		places.made = true;
		good = AvPxReady_Whole(places);
	}

	for (AvPxReadySet const &set : places.sets)
	{
		cellsInAll += (long long)set.cells.size();
		contents += (long long)set.contents.size();

		for (AvPxReadyContent const &content : set.contents)
		{
			heirs += (long long)content.heirs.size();
			heirless += content.heirless;
		}
	}

	std::string byMover;

	for (size_t i = 0; i < movers.size(); i++)
	{
		if (!good && movers[i].leftOut.empty())
		{
			movers[i].leftOut = "what was made did not hold together";
		}

		readyKept.stepsOf.push_back(movers[i].leftOut.empty() ? movers[i].steps : std::vector<AvPxTrackStep>());
		byMover += " \"" + ListedMovers()[i].title + "\" " + (movers[i].leftOut.empty() ? std::to_string(movers[i].steps.size()) + " steps"
			+ (shares[i].size() == 1u ? ", with \"" + ListedMovers()[shares[i][0]].title + "\"" : std::string()) : "left as the level starts (" + movers[i].leftOut + ")") + ";";
	}

	LogString("AvPx water movers, places made ready: " + std::string(good ? "" : "NONE KEPT (") + (good ? "" : !sound ? "a step has a list the level's start has not, or a mover could not be put back" : !asItStarted ? "the map was not left as the level starts" : "the sets are not whole")
		+ (good ? "" : ") ") + std::to_string(windows) + " times the map was made again, in " + std::to_string(1000.0 * (double)(Platform_Ticks() - started) / (double)std::max<int64_t>(1, Platform_TicksPerSecond())) + " ms; "
		+ std::to_string(places.sets.size()) + " sets of " + std::to_string(cellsInAll) + " cells, " + std::to_string(contents) + " contents of " + std::to_string(places.numbers) + " numbers, " + std::to_string(sheetsMost)
		+ " sheets (" + std::to_string(start.sheets) + " as the level starts); " + std::to_string(heirs) + " places have where their water goes, " + std::to_string(heirless) + " have nowhere; by mover:" + byMover);

	if (!good)
	{
		readyKept.places = AvPxReadyPlaces();

		if (!asItStarted)
		{
			AvPxBuildUp_Make();   // (this lets the kept steps go too)
		}

		return;
	}

	if (!AvPxBuildUp_WindowCheckAsked())
	{
		return;
	}

	// THE CHECK: every followed mover at a step of its own, a few mixes, the map really made there against the start's lists with each set's content written in
	int const kMixes = 6;
	int agreed = 0;
	std::string firstApart;

	for (int mix = 0; mix < kMixes; mix++)
	{
		std::vector<int32_t> stepOf(movers.size(), -1);
		bool stood = true;

		for (size_t i = 0; i < movers.size(); i++)
		{
			if (!readyKept.stepsOf[i].empty())
			{
				size_t const count = readyKept.stepsOf[i].size();

				stepOf[i] = (int32_t)((mix == 0 ? count - 1u : (size_t)mix * (i + 2u) + i) % count);
				stood = standAt(i, readyKept.stepsOf[i][(size_t)stepOf[i]].pose) && stood;
			}
		}

		ReadyMap really, together = start;
		bool written = ReadyMapNow(&really);

		for (AvPxReadySet const &set : places.sets)
		{
			AvPxReadyContent const *const content = AvPxReady_ContentOf(set, stepOf);

			for (int l = 0; l < kAvPxReadyLists && content; l++)
			{
				size_t const stride = AvPxReady_Stride(l);
				size_t from = 0;

				for (size_t s = 0; s < (size_t)places.listSheets[l]; s++)
				{
					for (int32_t const c : set.cells)
					{
						for (size_t n = 0; n < stride; n++)
						{
							together.lists[l][s][(size_t)c * stride + n] = content->lists[l][from++];
						}
					}
				}
			}

			written = written && content != nullptr;
		}

		std::vector<uint8_t> const apart = ReadyMapsApart(really, together, sheetsMost);   // (the sheets the map has: a content holds no more)
		long long const count = (long long)std::count(apart.begin(), apart.end(), (uint8_t)1);

		agreed += stood && written && count == 0 ? 1 : 0;

		if (count > 0 && firstApart.empty())
		{
			long long const c = (long long)(std::find(apart.begin(), apart.end(), (uint8_t)1) - apart.begin());

			firstApart = "; the first that does not: mix " + std::to_string(mix) + ", " + std::to_string(count) + " cells apart, the first at " + std::to_string(c % (long long)m.cellsX) + ", " + std::to_string(c / (long long)m.cellsX);

			for (int l = 0; l < kAvPxReadyLists; l++)
			{
				size_t const stride = AvPxReady_Stride(l);

				for (size_t s = 0; s < really.lists[l].size() && s < (size_t)sheetsMost; s++)
				{
					for (size_t n = 0; n < stride; n++)
					{
						float const x = really.lists[l][s][(size_t)c * stride + n], y = together.lists[l][s][(size_t)c * stride + n];

						firstApart += memcmp(&x, &y, sizeof(float)) == 0 ? std::string() : ", list " + std::to_string(l) + " sheet " + std::to_string(s) + " number " + std::to_string(n) + ": "
							+ std::to_string(x) + " really, " + std::to_string(y) + " put together";
					}
				}
			}
		}
	}

	for (size_t i = 0; i < movers.size(); i++)
	{
		if (!readyKept.stepsOf[i].empty())
		{
			standAt(i, movers[i].start);
		}
	}

	AvPxBuildUpCardInputs.windows.clear();
	AvPxBuildUpCardInputs.moves.clear();
	LogString("AvPx water movers, places made ready, the check: " + std::to_string(agreed) + " of " + std::to_string(kMixes) + " mixes of the movers' steps are the same put together as really made"
		+ firstApart + (agreed == kMixes ? ": AGREES" : ": DOES NOT AGREE"));
}

namespace
{
	// A SHA-256 of numbers, fed one field at a time and never as a struct's bytes: a struct's padding is no number, and its bytes could be anything. A list is
	// fed with its length first, so two lists that only split the same numbers differently do not sum the same
	struct MapSum
	{
		Sha256Stream stream;

		MapSum()
		{
			Sha256_Start(&stream);
		}

		template <typename T> void Add(T const &number)
		{
			Sha256_Add(&stream, &number, sizeof(T));
		}

		template <typename T> void AddList(std::vector<T> const &list)
		{
			Add((unsigned long long)list.size());

			if (!list.empty())
			{
				Sha256_Add(&stream, list.data(), list.size() * sizeof(T));
			}
		}

		template <typename T> void AddSheets(std::vector<std::vector<T> > const &sheets)
		{
			Add((unsigned long long)sheets.size());

			for (std::vector<T> const &sheet : sheets)
			{
				AddList(sheet);
			}
		}

		// the sum as 64 hex digits; the sum is finished, so this is asked once
		std::string Hex()
		{
			uint8_t out[32];
			char text[65];

			Sha256_Finish(&stream, out);

			for (int i = 0; i < 32; i++)
			{
				snprintf(text + 2 * i, 3, "%02x", out[i]);
			}

			return std::string(text, 64);
		}
	};

	// One list's own sum, for the line that says which list a difference is in: its first 16 hex digits
	template <typename T> std::string ListSum(std::vector<T> const &list)
	{
		MapSum sum;

		sum.AddList(list);
		return sum.Hex().substr(0, 16);
	}

	template <typename T> std::string SheetsSum(std::vector<std::vector<T> > const &sheets)
	{
		MapSum sum;

		sum.AddSheets(sheets);
		return sum.Hex().substr(0, 16);
	}

	// THE MAP'S SUM (T1 of the water's sheets plan): once, at the level's start, right after the card's inputs are made and before anything steps, a SHA-256 of
	// the map's cells (every map in AvPxBuildUpModules, all but their water and snow, which move with time), of the level's floors (AvPxBuildUpFloors, each floor's
	// corners only up to its count), and of the card's inputs (its sheets, the table and the ways, the doors, the taps, and the numbers its steps take; none of what
	// a frame sends). Two runs whose sums are the same hold the same map and give the card the same inputs, byte for byte; a second line gives each of the
	// card's lists its own sum, so a difference says which list it is in. It reads only
	void TellTheMapsSum()
	{
		MapSum maps, floors, card;
		long long cells = 0;

		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			maps.Add(m.module);
			maps.Add(m.cellsX);
			maps.Add(m.cellsZ);
			maps.Add(m.originX);
			maps.Add(m.originZ);
			maps.Add(m.cellSize);
			maps.AddList(m.groundY);
			maps.AddList(m.faceX);
			maps.AddList(m.faceY);
			maps.AddList(m.faceZ);
			maps.AddList(m.open);
			maps.Add(m.fine);
			maps.AddList(m.openFine);
			maps.AddList(m.openTaper);
			maps.AddList(m.under);
			maps.AddList(m.underY);
			maps.AddList(m.floor);
			cells += (long long)m.cellsX * (long long)m.cellsZ;
		}

		for (AvPxBuildUpFloor const &f : AvPxBuildUpFloors)
		{
			int const corners = std::max(0, std::min(f.corners, kAvPxBuildUpFloorMostCorners));

			floors.Add(f.module);
			floors.Add(f.corners);

			for (int k = 0; k < corners; k++)
			{
				floors.Add(f.x[k]);
				floors.Add(f.y[k]);
				floors.Add(f.z[k]);
				floors.Add(f.outer[k]);
			}

			floors.Add(f.faceX);
			floors.Add(f.faceY);
			floors.Add(f.faceZ);
			floors.Add(f.cells);
			floors.Add(f.door);
			floors.Add(f.seenFromBelow);
		}

		AvPxBuildUpCard const &c = AvPxBuildUpCardInputs;

		card.Add(c.made);
		card.Add(c.cellsX);
		card.Add(c.cellsZ);
		card.AddSheets(c.cells);
		card.AddSheets(c.parts);
		card.AddList(c.doorUnder);
		card.AddList(c.lips);
		card.AddSheets(c.next);
		card.AddSheets(c.width);
		card.AddList(c.doors);
		card.AddSheets(c.taps);
		card.Add(c.addedPerStep);
		card.Add(c.spread);
		card.Add(c.stepUp);
		card.Add(c.stepSeconds);
		card.Add(c.backKeeps);
		card.Add(c.mostSteps);
		card.Add(c.landingsDropped);
		card.Add(c.water);
		card.Add(c.flux);
		card.Add(c.fluxRoughness);
		card.Add(c.fluxSpeedCap);
		card.Add(c.fluxCalm);
		card.Add(c.sheenFromMms);
		card.Add(c.capMm);
		card.Add(c.leastY);
		card.Add(c.mostY);
		card.Add(c.shallowCover);
		card.Add(c.waveMm);   // (set once with the inputs: the bump a moving body carries, the launch word's, the level's record's (AVPXFLOD), or the table's)
		card.Add(c.movingMms);
		card.Add(c.cellMm);

		LogString("AvPx water map sum: " + std::to_string(AvPxBuildUpModules.size()) + " maps of " + std::to_string(cells) + " cells " + maps.Hex() + "; "
		          + std::to_string(AvPxBuildUpFloors.size()) + " floors " + floors.Hex() + "; the card's inputs (" + std::to_string(c.cells.size()) + " sheets of "
		          + std::to_string(c.cellsX) + " x " + std::to_string(c.cellsZ) + " cells, " + (c.made ? "made" : "not made") + ") " + card.Hex());
		LogString("AvPx water map sum, the card's lists: cells " + SheetsSum(c.cells) + ", parts " + SheetsSum(c.parts) + ", the door's under " + ListSum(c.doorUnder)
		          + ", lips " + ListSum(c.lips) + ", the table " + SheetsSum(c.next) + ", the ways' widths " + SheetsSum(c.width) + ", doors " + ListSum(c.doors) + ", taps "
		          + SheetsSum(c.taps));
	}
}

// The bytes a module's map holds in its lists
static long long ModuleMapBytes(const AvPxBuildUpModule &m)
{
	return (long long)(m.groundY.capacity() * sizeof(int32_t) + (m.faceX.capacity() + m.faceY.capacity() + m.faceZ.capacity()) * sizeof(int16_t)
		+ (m.water.capacity() + m.snow.capacity()) * sizeof(uint16_t) + (m.open.capacity() + m.openFine.capacity() + m.openTaper.capacity() + m.under.capacity()) * sizeof(uint8_t)
		+ (m.underY.capacity() + m.floor.capacity()) * sizeof(int32_t));
}

// The bytes a list of lists holds, the inner lists' rooms with the outer's
template <typename T>
static long long ListsBytes(const std::vector<std::vector<T> > &lists)
{
	long long bytes = (long long)lists.capacity() * (long long)sizeof(std::vector<T>);

	for (const std::vector<T> &list : lists)
	{
		bytes += (long long)list.capacity() * (long long)sizeof(T);
	}

	return bytes;
}

long long AvPxBuildUp_LetGo()
{
	long long bytes = 0;

	for (const AvPxBuildUpModule &m : AvPxBuildUpModules)
	{
		bytes += ModuleMapBytes(m);
	}

	bytes += ListsBytes(snowCap) + ListsBytes(waterDepth) + ListsBytes(snowShare) + ListsBytes(relief) + ListsBytes(snowDepth) + ListsBytes(keptBuckets);
	bytes += ListsBytes(AvPxBuildUpCardInputs.cells) + ListsBytes(AvPxBuildUpCardInputs.parts) + ListsBytes(AvPxBuildUpCardInputs.next) + ListsBytes(AvPxBuildUpCardInputs.width)
		+ ListsBytes(AvPxBuildUpCardInputs.taps) + (long long)(AvPxBuildUpCardInputs.doorUnder.capacity() + AvPxBuildUpCardInputs.lips.capacity() + AvPxBuildUpCardInputs.doors.capacity()) * (long long)sizeof(float);
	bytes += (long long)AvPxTrail.top.capacity() * (long long)sizeof(uint16_t);

	AvPxBuildUpLevel++;   // (the copies kept of its lists are made again for the next level's: FloodSnowListKey)

	// the ground lookup kept from the last level, freed (its view first, so nothing reads what is gone)
	keptGround = { nullptr, nullptr, 0.0, 0.0, 0.0, 0, 0, 0.0, 0.0 };
	bytes += AvPxLetGoOf(keptPolygons);
	AvPxLetGoOf(keptBuckets);
	bytes += AvPxLetGoOf(AvPxBuildUpModules) + AvPxLetGoOf(AvPxBuildUpLips) + AvPxLetGoOf(AvPxBuildUpFloors) + AvPxLetGoOf(AvPxBuildUpWalls) + AvPxLetGoOf(AvPxBuildUpRocks)
		+ AvPxLetGoOf(AvPxBuildUpWallTops) + AvPxLetGoOf(AvPxBuildUpBareFaces) + AvPxLetGoOf(AvPxBuildUpDoorBoxes) + AvPxLetGoOf(links) + AvPxLetGoOf(AvPxSnowBalls) + AvPxLetGoOf(AvPxSnowStretches);
	AvPxSnowBallsVersion++;   // (the balls gone: whoever drew them takes the next ones as new)
	AvPxLetGoOf(ballCell);
	AvPxLetGoOf(ballLip);
	AvPxLetGoOf(ballFootY);
	AvPxLetGoOf(ballGrow);
	AvPxLetGoOf(ballLeanShare);
	AvPxLetGoOf(ballFloorY);
	AvPxLetGoOf(ballFloating);
	AvPxLetGoOf(ballMask);
	WallTopsInCell().clear();   // (a map's clear gives its memory back)
	RocksInCell().clear();
	WallTopsPlace() = { 0.0, 0.0, 0.0 };
	AvPxLetGoOf(snowCap);
	AvPxLetGoOf(waterDepth);
	AvPxLetGoOf(snowShare);
	AvPxLetGoOf(relief);
	underCover = UnderCoverKept();
	floorsKept = FloorsKept();
	keptFloorOf.clear();   // (a map's clear gives its memory back)
	bytes += AvPxLetGoOf(ListedMovers()) + WaterMap::LetGo();   // and the movers listed, and the making a window takes its cells from (water_map.h)
	lastWindow = LastWindow();
	readyKept = ReadyKept();
	windowRefusalSaid = false;
	AvPxLetGoOf(snowDepth);
	AvPxLetGoOf(falling);
	AvPxBuildUpTime = 0.0;
	owed = 0.0;
	AvPxBuildUpLayers = kAvPxBuildUpNone;
	waterMaterial = false;   // decided again by the next making; a level with no weather is never water
	cardLaidByFloors = false;
	cardMaterialKind = kAvPxCardMaterialSnow;

	// the trails: a window round the player (or the level's middle until the player is known), all of it unchanged; and the bodies seen walking and making
	// waves, by the last level's blocks, gone with it
	AvPxTrail = AvPxTrailMap();
	AvPxLetGoOf(trailChange);
	walkers.clear();
	waveBodies.clear();
	waveFrames = 0;
	printsMade = printsOnNoSnow = walkersSeen = playerOnFloor = playerSeen = objectsStamped = objectsPastCap = 0;

	// the card's inputs, all let go, their number going on as MakeCardInputs keeps it, so the card takes the next level's map as a new one
	unsigned const version = AvPxBuildUpCardInputs.version;

	AvPxBuildUpCardInputs = AvPxBuildUpCard();
	AvPxBuildUpCardInputs.version = version + 1u;
	cardOwed = 0.0;
	cardTime = 0.0;

	// and the water's sources and drains as they were laid, with their columns and sinks
	AvPxWaterTaps::LaidNow().asked.clear();
	AvPxWaterTaps::LaidNow().laid.clear();
	AvPxLetGoOf(AvPxWaterColumn::Falls());
	AvPxLetGoOf(AvPxWaterColumn::Sinks());
	return bytes;
}

void AvPxWeather_LetGoOfTheLevel()
{
	long long const onTheCard = AvPxSnowCard_LetGo(), floodOnTheCard = AvPxFloodSnow_LetGo();
	long long const cut = AvPxSnowCut_LetGo() + AvPxSkyVolumes_LetGo(), buildUp = AvPxBuildUp_LetGo();

	if (onTheCard + floodOnTheCard + cut + buildUp > 0)
	{
		LogString("AvPx weather: the level's end let go of " + std::to_string((double)(onTheCard + floodOnTheCard) / 1048576.0) + " MB on the card (the steps' pictures "
			+ std::to_string((double)onTheCard / 1048576.0) + ", the flood's and the snow's buffers and pictures " + std::to_string((double)floodOnTheCard / 1048576.0) + ") and "
			+ std::to_string((double)(cut + buildUp) / 1048576.0) + " MB of the processor's lists (the cut's meshes and the sky's volumes " + std::to_string((double)cut / 1048576.0)
			+ ", the build-up's maps, the card's inputs and the trail " + std::to_string((double)buildUp / 1048576.0) + "), which the menus would have held until the next level");
	}
}

void AvPxBuildUp_Make()
{
	// the last level's build-up let go of (it was at that level's end too: AvPxWeather_LetGoOfTheLevel), and no weather until the ask below says
	AvPxBuildUp_LetGo();

	AvPxWeatherAsk const &ask = AvPxWeather_Ask();

	if (ask.kind == AvPxWeatherAsk::None)
	{
		return;
	}

	AvPxBuildUpLayers = ask.kind == AvPxWeatherAsk::Snow ? kAvPxBuildUpSnow : kAvPxBuildUpFlood;

	// THE CARD'S MATERIAL (card_material.h): water on the card is rain, the card and the cut, with snow's machinery (its maps, its card inputs, its ground pass); the card alone steps it
	// (StepNow says why); it is asked by the launch word and turned down, said once, when one of those is missing
	{
		bool const wanted = AvPxCardMaterial_IsWater(AvPxCardMaterial_Asked());

		waterMaterial = wanted && ask.kind == AvPxWeatherAsk::Rain && AvPxSnowCard_On() && AvPxSnowCover_Cut();

		if (wanted && !waterMaterial)
		{
			LogString(std::string("AvPx card material: water was asked (-rendercardmaterial=water) but it needs rain (-renderweather=rain), the card (-rendersnowcard) and the cut (-rendersnowcover=cut): ") +
				(ask.kind != AvPxWeatherAsk::Rain ? "the weather is not rain" : (!AvPxSnowCard_On() ? "the card is off" : "the cut is off")) + ", so it stays as it was");
		}

		cardMaterialKind = waterMaterial ? AvPxCardMaterial_Asked() : kAvPxCardMaterialSnow;
		AvPxCardMaterialNumbers const numbers = AvPxCardMaterial_Numbers(cardMaterialKind);

		waterRainMmPerHour = waterMaterial ? numbers.rainMmPerHour : 0.0;
		subStep = AvPxCardMaterial_StepSecondsOf(numbers, cardMaterialKind);   // the table's step, or the water's with -dev -rendercardsteps=N (card_material.h)
		mostSubSteps = AvPxCardMaterial_MostStepsOf(numbers, cardMaterialKind);
		cardClock = AvPxCardMaterial_ClockOf(cardMaterialKind);

		if (waterMaterial)
		{
			AvPxBuildUpLayers |= kAvPxBuildUpSnow;
		}
	}
	int const multiplier = ask.buildUp >= 1 && ask.buildUp <= 3600 ? ask.buildUp : 1;
	double const fullDepth = AvPxBuildUpLayers == kAvPxBuildUpSnow ? kAvPxSnowFullDepth : kAvPxWaterFullDepth;
	rate = waterRainMmPerHour > 0.0 ? waterRainMmPerHour * multiplier / 3600.0 : fullDepth * multiplier / 3600.0;   // water on the card: its own rain times the multiplier, as the old line multiplied its full depth

	// NO RAIN FEEDS THE WATER, when a run asks so (-dev -renderwaternorain; water_taps.h): its own switch, since a rain of 0 above means the build-up's own rate. The
	// card is then fed nothing from the sky and only the sources bring water (the rain is still drawn falling)
	if (waterMaterial && AvPxWaterTaps::NoRain())
	{
		rate = 0.0;
		LogString("AvPx water taps: no rain feeds the water on the card (-renderwaternorain): only the sources bring it");
	}

	// the trails (let go of at the start, above: a window round the player, or the level's middle until the player is known, all of it unchanged)
	if ((AvPxBuildUpLayers & kAvPxBuildUpSnow) && !waterMaterial)
	{
		AvPxTrail.size = kAvPxTrailSize;
		AvPxTrail.cellSize = kAvPxTrailCell;
		AvPxTrail.top.assign((size_t)kAvPxTrailSize * (size_t)kAvPxTrailSize, (uint16_t)kAvPxTrailNoChange);
		trailChange.assign((size_t)kAvPxTrailSize * (size_t)kAvPxTrailSize, 0.0f);
		double const half = 0.5 * kAvPxTrailSize * kAvPxTrailCell;
		double const px = Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr ? Player->ObStrategyBlock->DynPtr->Position.vx : 0.0;
		double const pz = Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr ? Player->ObStrategyBlock->DynPtr->Position.vz : 0.0;
		AvPxTrail.originX = (int)(std::floor((px - half) / kAvPxTrailCell) * kAvPxTrailCell);
		AvPxTrail.originZ = (int)(std::floor((pz - half) / kAvPxTrailCell) * kAvPxTrailCell);
		AvPxTrail.version = 1;
	}
	meanSnow = 0.0;
	meanWater = 0.0;

	int64_t const makeStarted = Platform_Ticks();
	std::vector<AlienWaysPolygon> polygons;
	std::vector<AlienWaysRange> ranges;
	std::vector<AlienWaysLevelDoor> doors;
	AlienWaysLevelCounts counts;
	char const *const why = AlienWaysLevel_List(&polygons, &ranges, &doors, &counts);

	if (why)
	{
		LogString(std::string("AvPx build-up: no maps, as the level's polygons can't be listed (") + why + ")");
		return;
	}

	// THE DOORS AS THEY STAND (2026-12-22): the listing has every module in its own shape, and a morph door's own shape is its OPEN frame (frame 0;
	// avpx_rain_doors.h), while every door starts SHUT. Read so, a shut hatch in a roof was a hole: the sky lines fell through it to the floor inside, snow
	// built up there, and the roof round it was an edge with balls along it. So the level is read as the sky's volumes and the exact cut read it, from
	// one list (AvPxSkyLevelPolygons, sky_volumes.h, made by AvPxRain_BuildRoofs before this): every door module replaced by its whole shape SHUT, only
	// its moving faces carrying the door's number. A shut door is then a floor that takes snow, and a roof over what is under it. The map is made once,
	// so a door that opens later keeps its shut place here (the log says so)
	std::vector<AlienWaysPolygon> const &shutLevel = AvPxSkyLevelPolygons();
	bool const doorsShut = !shutLevel.empty();

	if (doorsShut)
	{
		polygons = shutLevel;
	}

	// THE MOVERS ARE FACES OF THE LEVEL (2026-12-29; avpx_weather_buildup.h): every track object's shape, where the game has it now (or where the window check
	// asks it to stand), read by the level listing's own rules (alien_ways_level.h AlienWaysLevel_TrackObjectPolygons) and put on the same list, so the water's
	// map takes it as any still face: a floor where it lies, a wall where it stands. Each one's polygons are kept by their place on the list, so the map can be
	// made again over the cells it covers when it moves. They count against the most the level's listing takes (kAlienWaysMostListed) with the level's own: a
	// mover past it is refused whole, counted and said. With water only: snow's map is as it was
	size_t const levelFaces = polygons.size();   // (the level's own faces: the movers' are put after them, below)
	ListedMovers().clear();
	long long trackLeastY = 1, trackMostY = 0;   // the heights the listed movers' tracks take them to (least over most: none)

	if (waterMaterial && doorsShut)
	{
		AlienWaysLevelCounts moverCounts = {};
		long long refused = 0, faces = 0;
		int tracksPastRanged = 0;

		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			STRATEGYBLOCK const *const object = ActiveStBlockList[i];

			if (!object || object->I_SBtype != I_BehaviourTrackObject || !object->DynPtr)
			{
				continue;
			}

			int asked[3] = { 0, 0, 0 };
			bool const isAsked = MoverPlaceAsked(object->SBname, asked);
			std::vector<AlienWaysPolygon> own;

			if (!AlienWaysLevel_TrackObjectPolygons(i, isAsked ? asked : nullptr, nullptr, &own, &moverCounts))
			{
				continue;
			}

			if (polygons.size() + own.size() > (size_t)kAlienWaysMostListed)
			{
				refused++;
				continue;
			}

			// (and where its track takes it: its faces at each section's two ends widen the level's heights, so a floor it takes on its way is a height the card's
			// range holds; a turn on the way is not followed, and a track past kAvPxMoverMostSectionsRanged sections is ranged over those and counted)
			TRACK_OBJECT_BEHAV_BLOCK const *const block = (TRACK_OBJECT_BEHAV_BLOCK const *)object->SBdataptr;
			TRACK_CONTROLLER const *const track = block ? block->to_track : nullptr;
			int const sections = (track && track->sections && track->num_sections > 0) ? std::min(track->num_sections, kAvPxMoverMostSectionsRanged) : 0;

			tracksPastRanged += (track && track->num_sections > kAvPxMoverMostSectionsRanged) ? 1 : 0;

			for (int s = 0; s < sections; s++)
			{
				TRACK_SECTION_DATA const &section = track->sections[s];

				for (int end = 0; end < 2; end++)
				{
					int const at[3] = { section.pivot_start.vx + (end ? section.pivot_travel.vx : 0) + section.object_offset.vx,
						section.pivot_start.vy + (end ? section.pivot_travel.vy : 0) + section.object_offset.vy,
						section.pivot_start.vz + (end ? section.pivot_travel.vz : 0) + section.object_offset.vz };
					std::vector<AlienWaysPolygon> there;
					AlienWaysLevelCounts thereCounts = {};

					if (!AlienWaysLevel_TrackObjectPolygons(i, at, nullptr, &there, &thereCounts))
					{
						continue;
					}

					for (AlienWaysPolygon const &p : there)
					{
						for (int k = 0; k < p.corners && k < kAlienWaysMostCorners; k++)
						{
							bool const firstHeight = trackLeastY > trackMostY;

							trackLeastY = firstHeight ? p.y[k] : std::min<long long>(trackLeastY, p.y[k]);
							trackMostY = firstHeight ? p.y[k] : std::max<long long>(trackMostY, p.y[k]);
						}
					}
				}
			}

			ListedMover listed;
			memcpy(listed.name, object->SBname, sizeof(listed.name));
			listed.first = polygons.size();
			listed.count = own.size();
			listed.place[0] = isAsked ? asked[0] : object->DynPtr->Position.vx;
			listed.place[1] = isAsked ? asked[1] : object->DynPtr->Position.vy;
			listed.place[2] = isAsked ? asked[2] : object->DynPtr->Position.vz;
			listed.title = AvPxMoversFrame_NameForTheLog(object->name);
			listed.followed = AvPxBuildUp_MoversFrameOnly().empty() || AvPxMoversFrame_Named(object->name, AvPxBuildUp_MoversFrameOnly());
			TurnOf(object->DynPtr->OrientMat, listed.turn);
			memcpy(listed.lastPlace, listed.place, sizeof(listed.lastPlace));
			memcpy(listed.lastTurn, listed.turn, sizeof(listed.lastTurn));

			for (AlienWaysPolygon const &p : own)
			{
				for (int k = 0; k < p.corners && k < kAlienWaysMostCorners; k++)
				{
					double const dx = (double)p.x[k] - (double)listed.place[0], dy = (double)p.y[k] - (double)listed.place[1], dz = (double)p.z[k] - (double)listed.place[2];

					listed.radius = std::max(listed.radius, std::sqrt(dx * dx + dy * dy + dz * dz));
				}
			}
			polygons.insert(polygons.end(), own.begin(), own.end());
			ListedMovers().push_back(listed);
			faces += (long long)own.size();
		}

		if (AvPxBuildUp_MoversFrameAsked() && !AvPxBuildUp_MoversFrameOnly().empty())
		{
			std::string followed, leftOut;

			for (ListedMover const &listed : ListedMovers())
			{
				(listed.followed ? followed : leftOut) += " \"" + listed.title + "\"";
			}

			LogString("AvPx water movers: a developer's run follows only the movers named (-renderwatermovingonly=):" + (followed.empty() ? std::string(" none of this level's has such a name") : followed)
				+ "; left out, the map wrong where they go:" + (leftOut.empty() ? std::string(" none") : leftOut));
		}

		LogString("AvPx water movers: " + std::to_string(ListedMovers().size()) + " track objects on the water's list of the level's faces, " + std::to_string(faces)
			+ " faces (left out: " + std::to_string(moverCounts.badCorner) + " with a corner past their shape's points, " + std::to_string(moverCounts.farCorner)
			+ " with a corner past the world, " + std::to_string(moverCounts.noEnd) + " with no end within their record, " + std::to_string(moverCounts.tooFewCorners + moverCounts.tooManyCorners)
			+ " with too few or too many corners); " + std::to_string(refused) + " refused whole, past the " + std::to_string(kAlienWaysMostListed) + " faces a level's list takes; "
			+ (trackLeastY > trackMostY ? std::string("no track's heights") : "their tracks' heights " + std::to_string(trackLeastY) + " to " + std::to_string(trackMostY)) + " in the card's range"
			+ (tracksPastRanged > 0 ? " (" + std::to_string(tracksPastRanged) + " tracks ranged over their first " + std::to_string(kAvPxMoverMostSectionsRanged) + " sections only)" : std::string()));
	}

	long long doorFacesListed = 0;

	// (and the level's own lowest and highest corner, for the card: every ground the map finds lies on one of these polygons)
	levelLeastY = 1;
	levelMostY = 0;

	for (AlienWaysPolygon const &p : polygons)
	{
		doorFacesListed += p.door != 0 ? 1 : 0;

		for (int k = 0; k < p.corners && k < kAlienWaysMostCorners; k++)
		{
			bool const first = levelLeastY > levelMostY;

			levelLeastY = first ? p.y[k] : std::min<long long>(levelLeastY, p.y[k]);
			levelMostY = first ? p.y[k] : std::max<long long>(levelMostY, p.y[k]);
		}
	}

	if (trackLeastY <= trackMostY && levelLeastY <= levelMostY)
	{
		levelLeastY = std::min(levelLeastY, trackLeastY);
		levelMostY = std::max(levelMostY, trackMostY);
	}

	long long totalOpen = 0, leftToAnother = 0;
	int flushLips = 0, pastCap = 0, acrossLips = 0;
	long long noFloorNothing = 0, noFloorMissed = 0, throughCracks = 0;
	int floorsFromBelow = 0;
	long long lidsPassed = 0;
	long long steepCells = 0;   // open cells on a face too steep to lay snow on
	std::map<int, int> floorOf;   // the level's polygon -> its one entry in AvPxBuildUpFloors
	std::vector<std::vector<std::vector<int> > > allBuckets;   // per map, per cell: the polygons near it, which the edges' wall test reads
	std::vector<std::vector<uint8_t> > allNothingUnder;        // per map, per cell: 1 where the sky line found nothing (closed for that alone: an edge may look past it)

	// THE MAP (MakeTheMap, above): made in one place, before the snow's work, which reads it. Then the names that work reads, as they were
	MapMade made;

	made.waterMaterial = waterMaterial;
	made.cardMaterialKind = cardMaterialKind;
	made.levelFaces = levelFaces;

	for (ListedMover const &listed : ListedMovers())
	{
		made.moversFirst.push_back(listed.first);
	}

	if (!MakeTheMap(polygons, doorsShut, doorFacesListed, totalOpen, leftToAnother, noFloorNothing, floorsFromBelow, lidsPassed, steepCells, floorOf, allBuckets, allNothingUnder,
	                &made))
	{
		return;
	}

	int const count = made.count;
	long long const yLow = made.yLow, yHigh = made.yHigh;
	int const weathered = made.weathered;
	long long const cell = made.cell, originX = made.originX, originZ = made.originZ, cellsX = made.cellsX, cellsZ = made.cellsZ;
	size_t const cells = made.cells;
	int const floorsNearOnly = made.floorsNearOnly;
	int const fine = made.fine;
	AvPxBuildUpModule &m = AvPxBuildUpModules[0];   // the map MakeTheMap kept, its list's only one: the snow below reads it as it read the local it was
	kSnowSpread = made.kSnowSpread;
	relief = std::move(made.relief);
	underCover = std::move(made.underCover);
	floorsKept = std::move(made.floorsKept);

	// THE WALLS AND THE DRIFTS AGAINST THEM (2026-12-22: snow on the walls, and a drift at their foot). Each wall-kind polygon whose foot stands on an
	// open cell is listed for the drawing (AvPxBuildUpWall), and the open cells in front of it, out to kDriftReach, take a bigger share of the snowfall
	// and hold more (up to kAvPxSnowDriftDepth at the wall), so a ramp builds against it; more on a wall facing into its module's wind
	double const kDriftReach = 3000.0;
	std::vector<float> boost(cells, 0.0f);
	int wallsPastCap = 0, wallsByADoor = 0, wallsTiny = 0, wallsStacked = 0, wallsStackedPastCap = 0, wallsStackedRefused = 0, inTheAirPastCap = 0, topsTooLong = 0, topsPastCellCap = 0, bareFacesPastCap = 0;
	// THE RULES, counted for the log: the faces taken by each (a rock face is no wall: AvPxBuildUpRock). A face facing down is a wall as ever
	int wallsUpright = 0, wallsFacingDown = 0, rocksSeen = 0, rocksOutside = 0, rocksDegenerate = 0, rocksPastCap = 0, cliffFaces = 0, rocksTooWide = 0, rocksPastCellCap = 0;
	size_t const kMostInTheAir = 1u << 16;   // the faces in the air kept for THE STACKED FACES (Tao 3: a hostile level of floating faces costs no more)
	// the faces whose lowest edge stands in the AIR over the open ground in front (THE STACKED FACES, below, lists those that stand on a wall): the
	// polygon, the side it is open on, its way out, its lowest edge's middle, its lowest and its top y, and the ground in front there
	struct InTheAir
	{
		size_t polygon;
		double side, nx, nz, bx, bz;
		int bottom, top, ground;
	};
	std::vector<InTheAir> inTheAir;

	// THE DOORWAYS: each door's box (its faces' corners), grown 1.2 m across and 1 m up and down. A face whose middle lies in one borders a doorway's
	// opening (its frame, the lintel, the corners round it): no side snow there, which hung in a doorway as white blocks and bars
	struct DoorBox
	{
		double x0, y0, z0, x1, y1, z1;
	};

	std::vector<DoorBox> doorBoxes;

	for (AlienWaysPolygon const &d : polygons)
	{
		if (d.door == 0 || d.corners < 3 || d.corners > kAlienWaysMostCorners)
		{
			continue;
		}

		DoorBox b = { (double)d.x[0], (double)d.y[0], (double)d.z[0], (double)d.x[0], (double)d.y[0], (double)d.z[0] };

		for (int i = 1; i < d.corners; i++)
		{
			b.x0 = std::min(b.x0, (double)d.x[i]);
			b.y0 = std::min(b.y0, (double)d.y[i]);
			b.z0 = std::min(b.z0, (double)d.z[i]);
			b.x1 = std::max(b.x1, (double)d.x[i]);
			b.y1 = std::max(b.y1, (double)d.y[i]);
			b.z1 = std::max(b.z1, (double)d.z[i]);
		}

		b.x0 -= 1200.0;
		b.z0 -= 1200.0;
		b.x1 += 1200.0;
		b.z1 += 1200.0;
		b.y0 -= 1000.0;
		b.y1 += 1000.0;
		doorBoxes.push_back(b);
		AvPxBuildUpDoorBoxes.push_back({ (float)b.x0, (float)b.y0, (float)b.z0, (float)b.x1, (float)b.y1, (float)b.z1 });
	}

	// whether a face borders a doorway's opening: its middle lies in one of the boxes above
	auto const byADoor = [&doorBoxes](AlienWaysPolygon const &p) -> bool
	{
		double mx = 0.0, my = 0.0, mz = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			mx += p.x[i];
			my += p.y[i];
			mz += p.z[i];
		}

		mx /= p.corners;
		my /= p.corners;
		mz /= p.corners;

		for (DoorBox const &b : doorBoxes)
		{
			if (mx >= b.x0 && mx <= b.x1 && my >= b.y0 && my <= b.y1 && mz >= b.z0 && mz <= b.z1)
			{
				return true;
			}
		}

		return false;
	};

	// windward: the wind of the module whose box holds a face's foot (windDirection: the way the wind blows toward, degrees from +z toward +x; windLean
	// above 0 when the module has a wind of its own), for a face whose way out is (ox, oz)
	auto const windwardAt = [count](double x, double z, int y, double ox, double oz) -> float
	{
		for (int r = 0; r < count; r++)
		{
			AvPxRainModule const &rain = AvPxRainModules[r];

			if (x >= rain.xMin && x <= rain.xMax && z >= rain.zMin && z <= rain.zMax && y >= rain.yMin - 2 && y <= rain.yMax + 2)
			{
				if (rain.windLean > 0)
				{
					double const towards = rain.windDirection * 3.14159265358979323846 / 180.0;
					double const facing = -(ox * std::sin(towards) + oz * std::cos(towards));   // 1: it faces straight into the wind
					return (float)(0.5 + 0.5 * facing);
				}

				break;
			}
		}

		return 0.5f;
	};

	// TWO PLACES TO LOOK FROM, for the runs that film the side snow (said in the log): the tall wall nearest the map's middle with open ground 6 m in front
	// of it, and the biggest steep face with open ground 8 m in front; each as where to stand (on that ground) and where to look (the wall's foot, the
	// face's middle), in the world's units
	struct ViewPick
	{
		bool found = false;
		double score = 0.0;
		double stand[3] = { 0.0, 0.0, 0.0 }, look[3] = { 0.0, 0.0, 0.0 };
	};

	ViewPick wallView, steepView;
	double const middleX = originX + 0.5 * (double)cellsX * cell, middleZ = originZ + 0.5 * (double)cellsZ * cell;

	// THE BOULDERS AND THE CLIFFS (rock_bodies.h says the rule and why): every face the side snow looks at is grouped into rocks by the corners they share, before
	// the loop below reads them. A face the rock rule takes, of a rock no taller than kAvPxBoulderMost, is a boulder's: the loop gives it to the ground. A face of a
	// taller rock is a cliff's: the loop treats it as the wall it is, exactly as it treats a face the rule never took
	// a face the side snow looks at: seen, no door's (its snow would be made once where the door stood at the level's start, and stay hanging in the doorway
	// when it opens), 3 to 8 corners, and a wall or a floor too steep to hold snow lying on it
	auto const sideSnowLooksAt = [&](AlienWaysPolygon const &p) -> bool
	{
		AlienWaysKind const kind = AlienWays_KindOf(p.up);
		return !p.invisible && p.door == 0 && p.corners >= 3 && p.corners <= kAlienWaysMostCorners && (kind == kAlienWaysWall || (kind == kAlienWaysFloor && p.up < kSteepUp / 1000.0f));
	};
	// THE ROCK RULE (ours, 2026-12-23): a face that faces UP, from 1 degree off upright to the floors' 55 degrees.
	// IT IS THE SNOW'S: with water on the card no face is a rock's, and a boulder keeps its walls and its curtain as before. Laid as ground, its faces were drawn as
	// water over their whole height (a run with a boulder standing in a pool: 125,798 more water pixels in the colour view, the rock painted to its top), as a
	// face's corners are not a cell's ground and the water's read is made for a floor. Water on a face is the one water surface's own piece of work
	auto const rockRuleTakes = [&](AlienWaysPolygon const &p) -> bool
	{
		return !waterMaterial && !IsNaN(p.up) && p.up >= kAvPxRockFromUp && p.up < kSteepUp / 1000.0f;   // a facing that is no number is no rock: told by its bits first (real_numbers.h)
	};
	std::vector<char> boulderFace(polygons.size(), 0);   // for each of the level's polygons: 1 when it is a face of a boulder
	int rocksFound = 0, bouldersFound = 0, cliffsFound = 0, boulderFaces = 0, boulderFacesWithWalls = 0;
	long long tallestBoulder = 0, lowestCliff = 0;
	{
		// the upright and the overhanging faces are grouped in too, though the rule takes none of them: a slanted run in a tall wall, with an upright band over
		// it, is then part of that wall's rock (a cliff), not a short rock of its own lying as a sheet inside the wall's coat
		std::vector<AvPxRockFaceCorners> steepFaces;
		std::vector<size_t> steepFaceAt;   // each one's place in the level's polygons

		for (size_t k = 0; k < polygons.size(); k++)
		{
			AlienWaysPolygon const &p = polygons[k];

			if (sideSnowLooksAt(p))
			{
				steepFaces.push_back({ p.corners, p.x, p.y, p.z });
				steepFaceAt.push_back(k);
			}
		}

		AvPxRockBodies const bodies = AvPxRock_Group(steepFaces.data(), steepFaces.size());
		std::vector<char> hasRuleFace(bodies.top.size(), 0), hasWallFace(bodies.top.size(), 0);   // for each rock: a face the rule takes, a face it doesn't

		for (size_t i = 0; i < steepFaces.size(); i++)
		{
			int const rockAt = bodies.rockOf[i];

			if (rockAt >= 0 && rockRuleTakes(polygons[steepFaceAt[i]]))
			{
				hasRuleFace[(size_t)rockAt] = 1;
			}
			else if (rockAt >= 0)
			{
				hasWallFace[(size_t)rockAt] = 1;
			}
		}

		for (size_t i = 0; i < steepFaces.size(); i++)
		{
			if (rockRuleTakes(polygons[steepFaceAt[i]]) && AvPxRock_FaceIsABoulders(bodies, i))
			{
				boulderFace[steepFaceAt[i]] = 1;
				boulderFaces++;
				boulderFacesWithWalls += hasWallFace[(size_t)bodies.rockOf[i]] ? 1 : 0;
			}
		}

		// counted for the log: the rocks that have a face the rule takes (a rock of upright faces alone is plain walls)
		for (size_t r = 0; r < bodies.top.size(); r++)
		{
			if (!hasRuleFace[r])
			{
				continue;
			}

			long long const height = AvPxRock_Height(bodies, (int)r);

			rocksFound++;

			if (height <= (long long)kAvPxBoulderMost)
			{
				tallestBoulder = bouldersFound == 0 ? height : std::max(tallestBoulder, height);
				bouldersFound++;
			}
			else
			{
				lowestCliff = cliffsFound == 0 ? height : std::min(lowestCliff, height);
				cliffsFound++;
			}
		}

		// THE BOULDERS' PLACES, said in the log so a run can stand by one (the tallest kBouldersSaid; each one's box seen from above, from its faces' whole-number
		// corners, its middle, and its top and foot)
		{
			size_t const kBouldersSaid = 8;
			size_t const rocks = bodies.top.size();
			std::vector<long long> lowX(rocks, LLONG_MAX), highX(rocks, LLONG_MIN), lowZ(rocks, LLONG_MAX), highZ(rocks, LLONG_MIN);

			for (size_t i = 0; i < steepFaces.size(); i++)
			{
				int const r = bodies.rockOf[i];

				if (r < 0 || (size_t)r >= rocks)
				{
					continue;
				}

				for (int c = 0; c < steepFaces[i].corners && c < kAvPxBuildUpFloorMostCorners; c++)
				{
					lowX[(size_t)r] = std::min(lowX[(size_t)r], (long long)steepFaces[i].x[c]);
					highX[(size_t)r] = std::max(highX[(size_t)r], (long long)steepFaces[i].x[c]);
					lowZ[(size_t)r] = std::min(lowZ[(size_t)r], (long long)steepFaces[i].z[c]);
					highZ[(size_t)r] = std::max(highZ[(size_t)r], (long long)steepFaces[i].z[c]);
				}
			}

			std::vector<size_t> boulders;

			for (size_t r = 0; r < rocks; r++)
			{
				if (hasRuleFace[r] && AvPxRock_Height(bodies, (int)r) <= (long long)kAvPxBoulderMost && lowX[r] <= highX[r] && lowZ[r] <= highZ[r])
				{
					boulders.push_back(r);
				}
			}

			std::sort(boulders.begin(), boulders.end(), [&](size_t a, size_t b) { return AvPxRock_Height(bodies, (int)a) > AvPxRock_Height(bodies, (int)b); });

			for (size_t k = 0; k < boulders.size() && k < kBouldersSaid; k++)
			{
				size_t const r = boulders[k];

				LogString("AvPx build-up: a boulder (the tallest first, at most " + std::to_string(kBouldersSaid) + " of " + std::to_string(boulders.size()) + "): its middle at x " +
				          std::to_string((lowX[r] + highX[r]) / 2) + ", z " + std::to_string((lowZ[r] + highZ[r]) / 2) + ", " + std::to_string(highX[r] - lowX[r]) + " x " +
				          std::to_string(highZ[r] - lowZ[r]) + " mm seen from above, from y " + std::to_string(bodies.top[r]) + " to " + std::to_string(bodies.bottom[r]) + " (y grows down: " +
				          std::to_string(AvPxRock_Height(bodies, (int)r)) + " mm tall), " + std::to_string(bodies.faces[r]) + " faces");
			}
		}
	}

	for (size_t k = 0; k < polygons.size(); k++)
	{
		AlienWaysPolygon const &p = polygons[k];

		// a wall, or a floor too steep to hold snow lying on it (the side snow goes on both)
		if (!sideSnowLooksAt(p))
		{
			continue;
		}

		// THE ROCK (ours, 2026-12-23): a face the rock rule takes that is a BOULDER's (THE BOULDERS AND THE CLIFFS, above) is the rock's: it goes to the ground's floors
		// (its own list, AvPxBuildUpRocks), not the walls', not the faces in the air and not the stacked ones. A cliff's face, a face under 1 degree off upright (|up|
		// under kAvPxRockFromUp) and a face facing down are walls, exactly as before. The loop below goes on with a rock only to pick the biggest steep face to film from
		bool const rock = boulderFace[k] != 0;

		double n[3];
		FaceOf(p, n);

		if (rock)
		{
			rocksSeen++;
			double mx = 0.0, my = 0.0, mz = 0.0;

			for (int i = 0; i < p.corners; i++)
			{
				mx += p.x[i];
				my += p.y[i];
				mz += p.z[i];
			}

			mx /= p.corners;
			my /= p.corners;
			mz /= p.corners;
			bool inAWeatheredBox = false;

			for (int r = 0; r < count && !inAWeatheredBox; r++)
			{
				AvPxRainModule const &rain = AvPxRainModules[r];
				inAWeatheredBox = mx >= rain.xMin && mx <= rain.xMax && mz >= rain.zMin && mz <= rain.zMax && my >= rain.yMin - 2.0 && my <= rain.yMax + 2.0;
			}

			// the plane from the corners (Newell's sum), turned to face up when the polygon winds the other way (a one-sided face met on its back)
			double const up = n[1] < 0.0 ? -n[1] : n[1];

			if (!inAWeatheredBox)
			{
				rocksOutside++;
			}
			else if (IsNaN(up) || !(up >= 0.01))
			{
				rocksDegenerate++;   // no area, or not the face its listing says (a hostile level)
			}
			else if ((int)AvPxBuildUpRocks.size() >= kAvPxBuildUpMostRocks)
			{
				rocksPastCap++;
			}
			else
			{
				double const s = 1000.0 / up;   // the facing in its slope form: faceY -1000, faceX and faceZ the change of y over a metre (flood_snow_view.h reads them as ratios)
				double const sign = n[1] < 0.0 ? 1.0 : -1.0;
				AvPxBuildUpRock r = {};
				r.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

				for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
				{
					r.x[i] = i < r.corners ? p.x[i] : 0;
					r.y[i] = i < r.corners ? p.y[i] : 0;
					r.z[i] = i < r.corners ? p.z[i] : 0;
				}

				r.faceX = (int)std::lround(sign * n[0] * s);
				r.faceY = -1000;
				r.faceZ = (int)std::lround(sign * n[2] * s);
				AvPxBuildUpRocks.push_back(r);
			}
		}
		else if (rockRuleTakes(p))
		{
			cliffFaces++;   // a cliff's: a wall
		}
		else if (p.up > -kAvPxRockFromUp)
		{
			wallsUpright++;
		}
		else
		{
			wallsFacingDown++;
		}

		double const flat = std::sqrt(n[0] * n[0] + n[2] * n[2]);

		if (flat < 0.5)
		{
			continue;
		}

		double const nx = n[0] / flat, nz = n[2] / flat;

		// its lowest edge: the corners within 50 units of its lowest y (the largest), and their middle
		int bottom = p.y[0];

		for (int i = 1; i < p.corners; i++)
		{
			bottom = std::max(bottom, p.y[i]);
		}

		double bx = 0.0, bz = 0.0;
		int low = 0;

		for (int i = 0; i < p.corners; i++)
		{
			if (bottom - p.y[i] <= 50)
			{
				bx += p.x[i];
				bz += p.z[i];
				low++;
			}
		}

		bx /= low;
		bz /= low;
		int faceTop = p.y[0];

		for (int i = 1; i < p.corners; i++)
		{
			faceTop = std::min(faceTop, p.y[i]);
		}

		// its open side: the cell 50 cm out on either side of the lowest edge, open, with its ground within 50 cm of that edge
		auto cellAt = [&](double x, double z) -> long long
		{
			long long const cx = (long long)std::floor((x - originX) / (double)cell), cz = (long long)std::floor((z - originZ) / (double)cell);
			return cx < 0 || cz < 0 || cx >= cellsX || cz >= cellsZ ? -1 : cz * cellsX + cx;
		};

		double side = 0.0;
		long long front = -1;

		for (double s : { 1.0, -1.0 })
		{
			long long const c = cellAt(bx + s * nx * 500.0, bz + s * nz * 500.0);

			// the face STANDS UP OUT OF the ground in front: that ground lies at least 20 cm below the face's top and no more than 50 cm below its lowest
			// edge (a rock sunk into the ground has its lowest edge under the ground in front of it). A face under an overhang fails: the sky line in
			// front of it lands on the roof over it, at or above its top, and a sheltered face holds no snow
			if (c >= 0 && m.open[(size_t)c] && m.groundY[(size_t)c] <= bottom + 500 && m.groundY[(size_t)c] >= faceTop + 200)
			{
				side = s;
				front = c;
				break;
			}
		}

		if (front < 0)
		{
			if (rock)
			{
				continue;   // a rock is no face in the air: it stands in the ground's floors
			}

			// a face whose lowest edge stands in the AIR over the open ground in front, more than 50 cm over it (the upper polygon of a wall split in two,
			// a fascia): kept for THE STACKED FACES (below), which lists it after all if it stands on a wall
			for (double s : { 1.0, -1.0 })
			{
				long long const c = cellAt(bx + s * nx * 500.0, bz + s * nz * 500.0);

				if (c >= 0 && m.open[(size_t)c] && m.groundY[(size_t)c] > bottom + 500)
				{
					if (inTheAir.size() < kMostInTheAir)
					{
						inTheAir.push_back({ k, s, nx, nz, bx, bz, bottom, faceTop, (int)m.groundY[(size_t)c] });
					}
					else
					{
						inTheAirPastCap++;
					}

					break;
				}
			}

			continue;
		}

		// a tiny step (a seam between a roof's polygons, a kerb) holds no coat of its own: the ground's snow rounds over it, and a coat there showed as a
		// thin bright line along the seam
		if (!rock && bottom - faceTop < 250)
		{
			wallsTiny++;
			continue;
		}

		// borders a doorway's opening: no side snow
		if (!rock && byADoor(p))
		{
			wallsByADoor++;
			continue;
		}

		if (!rock && (int)AvPxBuildUpWalls.size() >= kAvPxBuildUpMostWalls)
		{
			wallsPastCap++;
			continue;
		}

		double const ox = side * nx, oz = side * nz;
		AvPxBuildUpWall w;
		w.corners = p.corners;
		w.outX = (int)std::lround(ox * 1000.0);
		w.outZ = (int)std::lround(oz * 1000.0);

		for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
		{
			bool const used = i < p.corners;
			double const px = used ? p.x[i] + ox * 500.0 : 0.0, pz = used ? p.z[i] + oz * 500.0 : 0.0;
			long long const c = used ? cellAt(px, pz) : -1;
			w.x[i] = used ? p.x[i] : 0;
			w.y[i] = used ? p.y[i] : 0;
			w.z[i] = used ? p.z[i] : 0;
			w.footY[i] = used ? (c >= 0 && m.open[(size_t)c] ? m.groundY[(size_t)c] : m.groundY[(size_t)front]) : 0;
			w.mapU[i] = used ? (float)((px - originX) / ((double)cellsX * cell)) : 0.0f;
			w.mapV[i] = used ? (float)((pz - originZ) / ((double)cellsZ * cell)) : 0.0f;
		}

		w.windward = windwardAt(bx, bz, bottom, ox, oz);   // the wind of the module that holds its foot

		w.topY = p.y[0];

		for (int i = 1; i < p.corners; i++)
		{
			w.topY = std::min(w.topY, p.y[i]);
		}

		w.topLip = 0;   // found once the edges are known, below

		if (!rock)
		{
			AvPxBuildUpWalls.push_back(w);   // (a rock goes on only to be a place to film from)
		}

		// a place to look at it from: open ground straight out in front (6 m from a wall, 8 m from a steep face), its ground within 3 m of the foot
		{
			int top = p.y[0];
			double cx = 0.0, cy = 0.0, cz = 0.0;

			for (int i = 0; i < p.corners; i++)
			{
				top = std::min(top, p.y[i]);
				cx += p.x[i];
				cy += p.y[i];
				cz += p.z[i];
			}

			cx /= p.corners;
			cy /= p.corners;
			cz /= p.corners;
			bool const steepFace = rock;
			double const away = steepFace ? 8000.0 : 6000.0;
			long long const standCell = cellAt(bx + ox * away, bz + oz * away);

			if (standCell >= 0 && m.open[(size_t)standCell] && std::abs((long long)m.groundY[(size_t)standCell] - bottom) <= 3000)
			{
				double const tall = (double)(bottom - top);
				double const nearMiddle = std::sqrt((bx - middleX) * (bx - middleX) + (bz - middleZ) * (bz - middleZ));
				ViewPick &pick = steepFace ? steepView : wallView;
				double const score = steepFace ? tall * FaceWidth(p, ox, oz) : (tall >= 2000.0 ? 1.0e9 - nearMiddle : -1.0);

				if (score > 0.0 && (!pick.found || score > pick.score))
				{
					pick.found = true;
					pick.score = score;
					pick.stand[0] = bx + ox * away;
					pick.stand[1] = m.groundY[(size_t)standCell];
					pick.stand[2] = bz + oz * away;
					pick.look[0] = steepFace ? cx : bx;
					pick.look[1] = steepFace ? cy : bottom - 100.0;
					pick.look[2] = steepFace ? cz : bz;
				}
			}
		}

		// the drift: the open cells in front of it, within kDriftReach of its plane and along its width, on ground within 50 cm of its foot
		double alongLow = 0.0, alongHigh = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			double const along = -oz * p.x[i] + ox * p.z[i];
			alongLow = i == 0 ? along : std::min(alongLow, along);
			alongHigh = i == 0 ? along : std::max(alongHigh, along);
		}

		double const lean = 0.6 + 0.4 * w.windward;
		long long const reach = (long long)std::ceil((kDriftReach + 2.0 * cell) / cell);
		long long const fx = (long long)std::floor((bx - originX) / cell), fz = (long long)std::floor((bz - originZ) / cell);
		long long const span = reach + (long long)std::ceil((alongHigh - alongLow) / cell);

		for (long long cz = std::max(0LL, fz - span); cz <= std::min(cellsZ - 1, fz + span); cz++)
		{
			for (long long cx = std::max(0LL, fx - span); cx <= std::min(cellsX - 1, fx + span); cx++)
			{
				size_t const c = (size_t)(cz * cellsX + cx);

				if (!m.open[c] || std::abs((long long)m.groundY[c] - bottom) > 500)
				{
					continue;
				}

				double const x = originX + (cx + 0.5) * (double)cell, z = originZ + (cz + 0.5) * (double)cell;
				double const away = (x - bx) * ox + (z - bz) * oz;
				double const along = -oz * x + ox * z;

				if (away <= 0.0 || away >= kDriftReach || along < alongLow - cell * 0.5 || along > alongHigh + cell * 0.5)
				{
					continue;
				}

				double const fall = 1.0 - away / kDriftReach;
				boost[c] = std::max(boost[c], (float)(fall * fall * (3.0 - 2.0 * fall) * lean));   // a smooth ramp, steepest half way
			}
		}
	}

	// THE STACKED FACES (2026-12-23; the intent, ours: "A wall's ice patch carries on across the seam to the next face"). A tall wall that the level
	// splits into polygons one over another has its upper ones standing in the air: their lowest edge lies metres over the ground in front, so the test
	// above left them out, and their part of the wall stayed bare, a band starting at the seam. Such a face is listed after all when it STANDS ON A
	// LISTED WALL: every corner of its lowest edge is a corner of a listed face's top edge, or lies within 10 mm of that edge (a T-join). Only the "in
	// the air" test is waived: it is still open in front (the cell it was found with), not a tiny step, not by a door, and under the walls' cap. Its
	// ground is the face it stands on: at each corner of its lowest edge, that face's ground along its top edge there (blended between the edge's two
	// ends), so the two faces carry one ground across the seam, and its coat thins by its height over the real ground. So no drift climbs it, and its
	// foot is never kept: it is no foot, it carries on from the lower face's top. Faces stack upward in rounds, at most kMostStackRounds (Tao 3: a hostile
	// tower costs no more), and a stacked face takes no part in the drifts or the places to film from
	std::vector<char> stacked(inTheAir.size(), 0);
	{
		int const kMostStackRounds = 16;
		size_t const kMostTopEdges = 1u << 18;
		std::vector<AvPxBuildUpWallTop> &tops = AvPxBuildUpWallTops;   // kept for the level: the stream's columns read them too (avpx_weather_buildup.h)
		// the top edges by the map's cells seen from above (Tao 3: a corner looks only in its own cell's, so a hostile level's many edges cost no more
		// than a cell's): each edge in every cell its box (grown 10 mm) touches, at most kMostCellsAnEdge cells; a longer edge is counted and not looked along
		int const kMostCellsAnEdge = 64;
		size_t const kMostTopsACell = 256;   // and at most this many edges a cell: a hostile pile through one place costs no more (the rest counted, not looked along there)
		std::map<std::pair<long long, long long>, std::vector<uint32_t>> &topsInCell = WallTopsInCell();
		WallTopsPlace() = { (double)originX, (double)originZ, (double)cell };
		auto const cellOf = [cell](double v, double origin) -> long long
		{
			return (long long)std::floor((v - origin) / (double)cell);
		};

		// THE LISTED ROCKS' FACES BY CELL (AvPxBuildUp_RockNear looks there): each in every cell its box (grown 10 mm) touches. A boulder is at most
		// kAvPxBoulderMost tall, but nothing holds how wide one is, so a face over kMostCellsARock cells is counted and not looked for (Tao 3), and a cell
		// takes at most kMostTopsACell faces, the rest counted
		{
			long long const kMostCellsARock = 256;

			for (size_t r = 0; r < AvPxBuildUpRocks.size(); r++)
			{
				AvPxBuildUpRock const &rock = AvPxBuildUpRocks[r];
				int x0 = rock.x[0], x1 = rock.x[0], z0 = rock.z[0], z1 = rock.z[0];

				for (int i = 1; i < rock.corners && i < kAvPxBuildUpFloorMostCorners; i++)
				{
					x0 = std::min(x0, rock.x[i]);
					x1 = std::max(x1, rock.x[i]);
					z0 = std::min(z0, rock.z[i]);
					z1 = std::max(z1, rock.z[i]);
				}

				long long const cx0 = cellOf(x0 - 10.0, (double)originX), cx1 = cellOf(x1 + 10.0, (double)originX), cz0 = cellOf(z0 - 10.0, (double)originZ), cz1 = cellOf(z1 + 10.0, (double)originZ);

				if ((cx1 - cx0 + 1) * (cz1 - cz0 + 1) > kMostCellsARock)
				{
					rocksTooWide++;
					continue;
				}

				for (long long cz = cz0; cz <= cz1; cz++)
				{
					for (long long cx = cx0; cx <= cx1; cx++)
					{
						std::vector<uint32_t> &bucket = RocksInCell()[{ cx, cz }];

						if (bucket.size() < kMostTopsACell)
						{
							bucket.push_back((uint32_t)r);
						}
						else
						{
							rocksPastCellCap++;
						}
					}
				}
			}
		}

		// a face's top edges: each of its edges whose two ends lie within 50 of its top (topY), kept with the face's number (face) and the ground under each
		// end (footY, one for each corner; or, when it is null, ground under every one)
		auto const addTopEdges = [&](int corners, int const *x, int const *y, int const *z, int topY, int face, int const *footY, int ground)
		{
			for (int i = 0; i < corners; i++)
			{
				int const j = (i + 1) % corners;

				if (y[i] - topY > 50 || y[j] - topY > 50 || tops.size() >= kMostTopEdges)
				{
					continue;
				}

				long long const cx0 = cellOf(std::min(x[i], x[j]) - 10.0, (double)originX), cx1 = cellOf(std::max(x[i], x[j]) + 10.0, (double)originX);
				long long const cz0 = cellOf(std::min(z[i], z[j]) - 10.0, (double)originZ), cz1 = cellOf(std::max(z[i], z[j]) + 10.0, (double)originZ);

				if ((cx1 - cx0 + 1) * (cz1 - cz0 + 1) > kMostCellsAnEdge)
				{
					topsTooLong++;
					continue;
				}

				tops.push_back({ x[i], y[i], z[i], x[j], y[j], z[j], face, footY ? footY[i] : ground, footY ? footY[j] : ground });

				for (long long cz = cz0; cz <= cz1; cz++)
				{
					for (long long cx = cx0; cx <= cx1; cx++)
					{
						std::vector<uint32_t> &bucket = topsInCell[{ cx, cz }];

						if (bucket.size() < kMostTopsACell)
						{
							bucket.push_back((uint32_t)(tops.size() - 1));
						}
						else
						{
							topsPastCellCap++;
						}
					}
				}
			}
		};

		// a listed wall's
		auto const addTops = [&](size_t wallAt)
		{
			AvPxBuildUpWall const &w = AvPxBuildUpWalls[wallAt];
			addTopEdges(w.corners, w.x, w.y, w.z, w.topY, (int)wallAt, w.footY, 0);
		};

		// the ground a point takes from the top edges in its cell: the first edge it lies within 10 mm of (in 3D), its two ends' grounds blended by
		// where the point lies along it; false when it lies on none
		auto const groundOnTops = [&](double x, double y, double z, int *ground) -> bool
		{
			auto const bucket = topsInCell.find({ cellOf(x, (double)originX), cellOf(z, (double)originZ) });

			if (bucket == topsInCell.end())
			{
				return false;
			}

			for (uint32_t const at : bucket->second)
			{
				AvPxBuildUpWallTop const &e = tops[at];
				double const ex = (double)e.bx - (double)e.ax, ey = (double)e.by - (double)e.ay, ez = (double)e.bz - (double)e.az;
				double const length2 = ex * ex + ey * ey + ez * ez;
				double const t = length2 > 0.0 ? std::max(0.0, std::min(1.0, ((x - e.ax) * ex + (y - e.ay) * ey + (z - e.az) * ez) / length2)) : 0.0;
				double const dx = e.ax + t * ex - x, dy = e.ay + t * ey - y, dz = e.az + t * ez - z;

				if (dx * dx + dy * dy + dz * dz <= 100.0)
				{
					*ground = (int)std::lround((double)e.groundA + t * ((double)e.groundB - (double)e.groundA));
					return true;
				}
			}

			return false;
		};

		for (size_t at = 0; at < AvPxBuildUpWalls.size(); at++)
		{
			addTops(at);
		}

		for (int round = 0; round < kMostStackRounds; round++)
		{
			int const before = wallsStacked;

			for (size_t s = 0; s < inTheAir.size(); s++)
			{
				InTheAir const &a = inTheAir[s];
				AlienWaysPolygon const &p = polygons[a.polygon];

				if (stacked[s] || p.corners < 3 || p.corners > kAvPxBuildUpFloorMostCorners)
				{
					continue;
				}

				// each corner of its lowest edge on a listed face's top edge, with that face's ground there
				int lowGround[kAvPxBuildUpFloorMostCorners] = {};
				bool lowest[kAvPxBuildUpFloorMostCorners] = {};
				bool onTops = true;

				for (int i = 0; i < p.corners && onTops; i++)
				{
					lowest[i] = a.bottom - p.y[i] <= 50;
					onTops = !lowest[i] || groundOnTops((double)p.x[i], (double)p.y[i], (double)p.z[i], &lowGround[i]);
				}

				if (!onTops)
				{
					continue;
				}

				stacked[s] = 1;   // it stands on a wall: decided, listed or not

				if (a.bottom - a.top < 250)
				{
					wallsTiny++;
					wallsStackedRefused++;
					continue;
				}

				if (byADoor(p))
				{
					wallsByADoor++;
					wallsStackedRefused++;
					continue;
				}

				if ((int)AvPxBuildUpWalls.size() >= kAvPxBuildUpMostWalls)
				{
					wallsStackedPastCap++;
					continue;
				}

				double const ox = a.side * a.nx, oz = a.side * a.nz;
				AvPxBuildUpWall w;
				w.corners = p.corners;
				w.outX = (int)std::lround(ox * 1000.0);
				w.outZ = (int)std::lround(oz * 1000.0);

				for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
				{
					bool const used = i < p.corners;
					double const px = used ? p.x[i] + ox * 500.0 : 0.0, pz = used ? p.z[i] + oz * 500.0 : 0.0;
					// a corner off the lowest edge takes the ground of the lowest corner nearest it seen from above (on an upright face: the one under it)
					int ground = a.ground;
					double nearest = -1.0;

					for (int j = 0; used && j < p.corners; j++)
					{
						double const dx = (double)p.x[j] - p.x[i], dz = (double)p.z[j] - p.z[i];
						double const d2 = dx * dx + dz * dz;

						if (lowest[j] && (nearest < 0.0 || d2 < nearest))
						{
							nearest = d2;
							ground = lowGround[j];
						}
					}

					w.x[i] = used ? p.x[i] : 0;
					w.y[i] = used ? p.y[i] : 0;
					w.z[i] = used ? p.z[i] : 0;
					w.footY[i] = used ? ground : 0;
					w.mapU[i] = used ? (float)((px - originX) / ((double)cellsX * cell)) : 0.0f;
					w.mapV[i] = used ? (float)((pz - originZ) / ((double)cellsZ * cell)) : 0.0f;
				}

				w.windward = windwardAt(a.bx, a.bz, a.bottom, ox, oz);
				w.topY = a.top;
				w.topLip = 0;   // found once the edges are known, below, as for every wall
				AvPxBuildUpWalls.push_back(w);
				addTops(AvPxBuildUpWalls.size() - 1);
				wallsStacked++;
			}

			if (wallsStacked == before)
			{
				break;
			}
		}

		// THE BARE FACES (avpx_weather_buildup.h): the faces in the air that stand on no wall (a roof's fascia, a beam's side) get no side snow, but the dusty
		// stream's veil runs down the face under its lip, and most lips hang over just such a face. So their top edges go into the same list, after the
		// stacking is done with it (a face never stacks on one), each with a number under 0 (-1 less its place in AvPxBuildUpBareFaces) and the ground in
		// front of it as the ground under its ends
		for (size_t s = 0; s < inTheAir.size(); s++)
		{
			InTheAir const &a = inTheAir[s];
			AlienWaysPolygon const &p = polygons[a.polygon];

			if (stacked[s] || p.corners < 3 || p.corners > kAvPxBuildUpFloorMostCorners || byADoor(p))
			{
				continue;
			}

			if ((int)AvPxBuildUpBareFaces.size() >= kAvPxBuildUpMostBareFaces)
			{
				bareFacesPastCap++;
				continue;
			}

			AvPxBuildUpBareFace bare = {};
			bare.corners = p.corners;
			bare.outX = (int)std::lround(a.side * a.nx * 1000.0);
			bare.outZ = (int)std::lround(a.side * a.nz * 1000.0);

			for (int i = 0; i < p.corners; i++)
			{
				bare.x[i] = p.x[i];
				bare.y[i] = p.y[i];
				bare.z[i] = p.z[i];
			}

			AvPxBuildUpBareFaces.push_back(bare);
			addTopEdges(bare.corners, bare.x, bare.y, bare.z, a.top, -1 - (int)(AvPxBuildUpBareFaces.size() - 1), nullptr, a.ground);
		}
	}

	for (int v = 0; v < 2; v++)
	{
		ViewPick const &pick = v == 0 ? wallView : steepView;

		if (pick.found)
		{
			LogString(std::string("AvPx build-up: a place to film the side snow from (") + (v == 0 ? "the tall wall nearest the middle" : "the biggest steep face")
				+ "): stand " + std::to_string((long long)pick.stand[0]) + "," + std::to_string((long long)pick.stand[1]) + "," + std::to_string((long long)pick.stand[2])
				+ " (on the ground; y grows down) look " + std::to_string((long long)pick.look[0]) + "," + std::to_string((long long)pick.look[1]) + "," + std::to_string((long long)pick.look[2]));
		}
	}

	// THE RULES' COUNTS (ours, 2026-12-23): how many faces each rule took among the level's polygons the side snow looked at (visible, no door's, 3 to 8 corners)
	LogString("AvPx build-up: faces by rule: " + std::to_string(wallsUpright) + " upright (|up| under " + std::to_string(kAvPxRockFromUp) + ", side snow as ever), " + std::to_string(rocksSeen) +
		" a boulder's (up from " + std::to_string(kAvPxRockFromUp) + " to " + std::to_string(kSteepUp / 1000.0) + ", facing up, its rock no taller than " + std::to_string(kAvPxBoulderMost) + " mm: " +
		std::to_string(AvPxBuildUpRocks.size()) + " listed as floors of the cut and the ground, " +
		std::to_string(rocksOutside) + " in no weathered module's box, " + std::to_string(rocksDegenerate) + " refused as no sound plane, " + std::to_string(rocksPastCap) + " past the cap of " +
		std::to_string(kAvPxBuildUpMostRocks) + "), " + std::to_string(cliffFaces) + " a cliff's (the same facing, its rock taller: side snow as ever), " + std::to_string(wallsFacingDown) +
		" facing down (side snow as ever); " + std::to_string(AvPxBuildUpWalls.size()) + " walls listed");
	LogString("AvPx build-up: the rocks (steep faces that share a corner are one rock, upright ones too; counted: those with a face of that facing): " + std::to_string(rocksFound) + " rocks, " +
		std::to_string(bouldersFound) + " boulders (" + std::to_string(boulderFaces) + " faces, " + std::to_string(boulderFacesWithWalls) + " of them in a rock that has upright faces too, the tallest " +
		std::to_string(tallestBoulder) + " mm) and " + std::to_string(cliffsFound) + " cliffs (the lowest " + std::to_string(lowestCliff) +
		" mm); the boulders' faces by cell for the stream: " + std::to_string(rocksTooWide) + " too wide to look for, " + std::to_string(rocksPastCellCap) + " past a cell's cap");

	std::vector<float> share(cells, 1.0f);
	std::vector<float> cap(cells, (float)kAvPxSnowFullDepth);
	int driftCells = 0;

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
			share[c] = SnowShareAt(m.originX + (cx + 0.5) * m.cellSize, m.originZ + (cz + 0.5) * m.cellSize) * (1.0f + 1.5f * boost[c]);
			cap[c] = (float)(kAvPxSnowFullDepth + (kAvPxSnowDriftDepth - kAvPxSnowFullDepth) * boost[c]);
			driftCells += boost[c] > 0.0f ? 1 : 0;
		}
	}

	waterDepth.push_back(std::vector<double>(cells, 0.0));
	snowDepth.push_back(std::vector<double>(cells, 0.0));
	snowShare.push_back(std::move(share));
	snowCap.push_back(std::move(cap));


	// THE NEIGHBOURS AND THE EDGES, over every map at once: FindTheEdges (above AvPxBuildUp_RemakeWindow, which finds them again for a window of the map)
	FindTheEdges(polygons, allBuckets, allNothingUnder, flushLips, acrossLips);

	// THE WALLS UNDER A LIP: an edge whose high side lies at a wall's top (within 15 cm), whose lip is within 1.2 m out from the wall's face (flush with
	// it, or a ledge reaching out over it) and along its width. Snow builds under such a lip (the side snow's band below the wall's top)
	int wallsUnderALip = 0;

	for (AvPxBuildUpWall &w : AvPxBuildUpWalls)
	{
		double const ox = w.outX / 1000.0, oz = w.outZ / 1000.0;
		double alongLow = 0.0, alongHigh = 0.0;

		for (int i = 0; i < w.corners; i++)
		{
			double const along = -oz * w.x[i] + ox * w.z[i];
			alongLow = i == 0 ? along : std::min(alongLow, along);
			alongHigh = i == 0 ? along : std::max(alongHigh, along);
		}

		for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
		{
			double const out = (lip.x - w.x[0]) * ox + (lip.z - w.z[0]) * oz;
			double const along = -oz * lip.x + ox * lip.z;

			if (std::abs(lip.y - w.topY) <= 150 && out > -300.0 && out < 1200.0 && along >= alongLow - 500.0 && along <= alongHigh + 500.0)
			{
				w.topLip = 1;
				wallsUnderALip++;
				break;
			}
		}
	}

	// THE BALLS ALONG THE SNOW'S EDGE: lip balls on every lip that drops 45 cm or more (four along it, 25 cm apart, each lip its own stretch), then end
	// balls where the 25 cm open mask meets a closed subcell (one at each such side, grouped per cell, up to kAvPxSnowBallsPerStretch a stretch); all
	// capped (kAvPxSnowMostStretches, kAvPxSnowMostBalls), and counted in the log
	{
		AvPxSnowBalls.clear();
		AvPxSnowStretches.clear();
		ballCell.clear();
		ballLip.clear();
		long long stretchesPastCap = 0;
		AvPxBuildUpModule const &mm = AvPxBuildUpModules[0];

		// cut the balls and their own state back to n (a stretch refused past the cap)
		auto trimBalls = [&](size_t n)
		{
			AvPxSnowBalls.resize(n);
			ballCell.resize(n);
			ballLip.resize(n);
			ballFootY.resize(n);
			ballGrow.resize(n);
			ballLeanShare.resize(n);
		};

		// a stretch closed: kept, or past the cap its balls cut back off (counted); the next one starts after it
		auto closeStretch = [&](AvPxSnowStretch &s)
		{
			if (s.count > 0)
			{
				if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
				{
					AvPxSnowStretches.push_back(s);
				}
				else
				{
					trimBalls((size_t)s.firstBall);
					stretchesPastCap++;
				}
			}

			s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };
		};

		// HOW DENSE (the knob, avpx_snow_balls.h): balls a metre, held to its bounds whatever it was set to; the ends take as many a 25 cm side
		int const perMetre = std::max(kAvPxSnowBallsLeastPerMetre, std::min(kAvPxSnowBallsMostPerMetre, AvPxSnowBallsPerMetre()));
		int const endBallsASide = std::max(1, (int)std::lround((double)perMetre * 0.25));
		long long bigBalls = 0;

		// LIP BALLS, along the real ends of the snowed floors (each floor edge flagged outer, where no other floor lies along it), perMetre a metre
		// (seeded a little this way or that), and only where the floor really drops away: a line dropped 30 cm out from the edge meets ground 45 cm
		// or more below it. Each outer edge is a chain, in order along it, in stretches of up to kAvPxSnowBallsPerStretch balls. Never from the
		// steps between the map's cells (on a slope those are no edge at all)
		ballFootY.clear();
		ballGrow.clear();
		ballLeanShare.clear();
		std::vector<std::vector<int> > const &edgeBuckets = allBuckets[0];
		double const ballLineStart = AvPxRainSkyKnown ? (double)AvPxRainSky : (double)yLow;
		GroundView const makeGround = { &polygons, &edgeBuckets, (double)originX, (double)originZ, (double)cell, cellsX, cellsZ, ballLineStart, (double)yHigh };

		for (size_t fi = 0; fi < AvPxBuildUpFloors.size(); fi++)
		{
			AvPxBuildUpFloor const &f = AvPxBuildUpFloors[fi];
			double mx = 0.0, mz = 0.0;

			for (int i = 0; i < f.corners; i++)
			{
				mx += f.x[i];
				mz += f.z[i];
			}

			mx /= f.corners;
			mz /= f.corners;

			for (int i = 0; i < f.corners; i++)
			{
				if (!f.outer[i])
				{
					continue;
				}

				int const j = (i + 1) % f.corners;
				double const ex = f.x[j] - f.x[i], ez = f.z[j] - f.z[i], length = std::sqrt(ex * ex + ez * ez);

				if (length < 100.0)
				{
					continue;
				}

				// the way out of the floor across this edge: flat, away from its middle
				double ox = ez / length, oz = -ex / length;
				double const midX = 0.5 * (f.x[i] + f.x[j]), midZ = 0.5 * (f.z[i] + f.z[j]);

				if ((midX - mx) * ox + (midZ - mz) * oz < 0.0)
				{
					ox = -ox;
					oz = -oz;
				}

				// perMetre balls a metre (the knob, avpx_snow_balls.h), BIG AND SMALL IN TURN: the even ones big, the odd ones between them small, so the
				// lip bubbles at two scales
				int const count = std::max(1, (int)std::floor(length / 1000.0 * (double)perMetre));
				AvPxSnowStretch s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };

				for (int k = 0; k < count; k++)
				{
					long long const seedA = (long long)std::lround(midX) + 7919LL * k, seedB = (long long)std::lround(midZ) + 104729LL * (long long)fi;
					bool const big = (k % 2) == 0;
					double const t = (k + 0.5 + (Hash01(seedA, seedB) - 0.5) * 0.3) / count;
					double const x = f.x[i] + ex * t, z = f.z[i] + ez * t, y = f.y[i] + (f.y[j] - f.y[i]) * t;

					// the ground 30 cm out: does the floor really drop away here? (DropsAwayIn: the same test the dusty stream's lips are given)
					double foot = 0.0;

					if (!DropsAwayIn(makeGround, x, z, y, ox, oz, &foot))
					{
						// no drop here: the chain breaks (its balls so far are one stretch)
						if (s.count > 0)
						{
							if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
							{
								AvPxSnowStretches.push_back(s);
							}
							else
							{
								trimBalls((size_t)s.firstBall);
								stretchesPastCap++;
							}
						}

						s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };
						continue;
					}

					// the cell whose snow it grows from: 30 cm in from the edge, on the floor's side
					double const ix = x - ox * 300.0, iz = z - oz * 300.0;
					long long const icx = (long long)std::floor((ix - originX) / (double)cell), icz = (long long)std::floor((iz - originZ) / (double)cell);

					if (icx < 0 || icz < 0 || icx >= cellsX || icz >= cellsZ)
					{
						continue;
					}

					AvPxSnowBall ball = { (float)x, (float)y, (float)z, 0.0f, (float)ox, (float)oz, 0.0f, kAvPxSnowBallLip, (int)AvPxSnowStretches.size() };
					AvPxSnowBalls.push_back(ball);
					ballCell.push_back((size_t)(icz * cellsX + icx));
					ballLip.push_back(-1);
					ballFootY.push_back((float)foot);
					// a big one 0.9 to 1.3 of its size, a small one 0.5 to 0.7 (about 60% of a big one: smaller, the smooth union melts it into its big neighbours and it
					// isn't seen); a small one leans out half as far
					ballGrow.push_back((float)(big ? 0.9 + 0.4 * Hash01(seedA + 11, seedB) : 0.5 + 0.2 * Hash01(seedA + 11, seedB)));
					ballLeanShare.push_back((float)((big ? 1.0 : 0.5) * (0.6 + 0.8 * Hash01(seedA + 23, seedB))));
					bigBalls += big ? 1 : 0;
					s.count++;

					// a full stretch is closed, and the chain goes on in the next
					if (s.count >= kAvPxSnowBallsPerStretch)
					{
						if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
						{
							AvPxSnowStretches.push_back(s);
						}
						else
						{
							trimBalls((size_t)s.firstBall);
							stretchesPastCap++;
						}

						s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };
					}
				}

				if (s.count > 0)
				{
					if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
					{
						AvPxSnowStretches.push_back(s);
					}
					else
					{
						trimBalls((size_t)s.firstBall);
						stretchesPastCap++;
					}
				}
			}
		}

		if (mm.fine > 0 && mm.openFine.size() == (size_t)mm.cellsX * mm.cellsZ * mm.fine * mm.fine)
		{
			int const fine = mm.fine, rowLength = mm.cellsX * fine;
			double const sub = (double)mm.cellSize / fine;

			for (int cz = 0; cz < mm.cellsZ; cz++)
			{
				for (int cx = 0; cx < mm.cellsX; cx++)
				{
					size_t const c = (size_t)cz * (size_t)mm.cellsX + (size_t)cx;

					if (!mm.open[c])
					{
						continue;
					}

					AvPxSnowStretch s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };

					for (int j = 0; j < fine; j++)
					{
						for (int i = 0; i < fine; i++)
						{
							int const fx = cx * fine + i, fz = cz * fine + j;

							if (!mm.openFine[(size_t)fz * rowLength + fx])
							{
								continue;
							}

							int const sideX[4] = { 1, -1, 0, 0 }, sideZ[4] = { 0, 0, 1, -1 };

							for (int d = 0; d < 4; d++)
							{
								int const nx = fx + sideX[d], nz = fz + sideZ[d];
								bool const closed = nx < 0 || nz < 0 || nx >= rowLength || nz >= mm.cellsZ * fine || !mm.openFine[(size_t)nz * rowLength + nx];

								if (!closed)
								{
									continue;
								}

								// along the side (a subcell's, 25 cm), as many as the knob gives a metre, big and small in turn; a full stretch is closed and
								// the cell's balls go on in the next (the first edge had one a side, and a cell's past its stretch's 16 were left out)
								for (int q = 0; q < endBallsASide; q++)
								{
									double const along = (q + 0.5) / endBallsASide - 0.5;   // -0.5 to 0.5 of the side, across the way out
									float const x = (float)(mm.originX + (fx + 0.5 + 0.5 * sideX[d] + along * (double)std::abs(sideZ[d])) * sub);
									float const z = (float)(mm.originZ + (fz + 0.5 + 0.5 * sideZ[d] + along * (double)std::abs(sideX[d])) * sub);
									long long const seedA = (long long)std::lround(x), seedB = (long long)std::lround(z);
									bool const big = ((q + fx + fz) % 2) == 0;
									AvPxSnowBall ball = { x, (float)mm.groundY[c], z, 0.0f, (float)sideX[d], (float)sideZ[d], 0.0f, kAvPxSnowBallEnd, (int)AvPxSnowStretches.size() };
									AvPxSnowBalls.push_back(ball);
									ballCell.push_back(c);
									ballLip.push_back(-1);
									ballFootY.push_back(0.0f);
									ballGrow.push_back((float)(big ? 0.8 + 0.4 * Hash01(seedA, seedB) : 0.5 + 0.2 * Hash01(seedA, seedB)));
									ballLeanShare.push_back(1.0f);
									bigBalls += big ? 1 : 0;
									s.count++;

									if (s.count >= kAvPxSnowBallsPerStretch)
									{
										closeStretch(s);
									}
								}
							}
						}
					}

					closeStretch(s);
				}
			}
		}

		// THE FLOATING GUARD: the ground straight under each ball, 10 cm in on its snow's side (a lip ball's snow is behind its way out; an end ball's way
		// "out" points at the closed subcell, so its snow is behind that too). A ball more than kBallMostAboveGround over that ground, or with none under it,
		// hangs in the air and is never grown
		ballFloorY.assign(AvPxSnowBalls.size(), 0.0f);
		ballFloating.assign(AvPxSnowBalls.size(), 0);
		ballMask.assign(AvPxSnowBalls.size(), 2);
		ballsFloating = 0;

		for (size_t b = 0; b < AvPxSnowBalls.size(); b++)
		{
			AvPxSnowBall const &ball = AvPxSnowBalls[b];
			double const px = ball.x - ball.outX * 100.0, pz = ball.z - ball.outZ * 100.0;
			long long const pcx = (long long)std::floor((px - originX) / (double)cell), pcz = (long long)std::floor((pz - originZ) / (double)cell);
			double under = 0.0;
			int16_t face[3];
			bool fromBelow = false;
			long long lidsHere = 0;
			bool const found = pcx >= 0 && pcz >= 0 && pcx < cellsX && pcz < cellsZ
				&& TopFaceAt(polygons, edgeBuckets[(size_t)(pcz * cellsX + pcx)], px, pz, ballLineStart, (double)yHigh, &under, face, &fromBelow, &lidsHere) >= 0;

			ballFloorY[b] = found ? (float)under : 0.0f;
			ballFloating[b] = !found || under - ball.y > kBallMostAboveGround ? 1 : 0;   // y grows down: ground lower than the ball has the larger y
			ballsFloating += ballFloating[b];

			if (mm.fine > 0 && mm.openFine.size() == (size_t)mm.cellsX * mm.cellsZ * mm.fine * mm.fine)
			{
				double const sub = (double)mm.cellSize / mm.fine;
				long long const fx = (long long)std::floor((px - mm.originX) / sub), fz = (long long)std::floor((pz - mm.originZ) / sub);

				if (fx >= 0 && fz >= 0 && fx < (long long)mm.cellsX * mm.fine && fz < (long long)mm.cellsZ * mm.fine)
				{
					ballMask[b] = mm.openFine[(size_t)fz * (size_t)(mm.cellsX * mm.fine) + (size_t)fx] ? 1 : 0;
				}
			}
		}

		long long lipBalls = 0;

		for (AvPxSnowBall const &ball : AvPxSnowBalls)
		{
			lipBalls += ball.kind == kAvPxSnowBallLip ? 1 : 0;
		}

		AvPxSnowBallsVersion = 1;
		// the big ones counted again from what is kept (a stretch past the cap was cut back off): a big one's size is 0.8 or more, a small one's 0.7 at most
		bigBalls = 0;

		for (float const grow : ballGrow)
		{
			bigBalls += grow >= 0.75f ? 1 : 0;
		}

		LogString("AvPx build-up: the snow's edge as balls, " + std::to_string(perMetre) + " a metre (-rendersnowballs; big and small in turn), " + std::to_string(endBallsASide)
			+ " a 25 cm side where the sky closes: " + std::to_string(AvPxSnowBalls.size()) + " balls (" + std::to_string(bigBalls) + " big, "
			+ std::to_string((long long)AvPxSnowBalls.size() - bigBalls) + " small; " + std::to_string(lipBalls) + " on the floors' real ends where the ground drops 45 cm or more, "
			+ std::to_string((long long)AvPxSnowBalls.size() - lipBalls) + " where the sky closes) in " + std::to_string(AvPxSnowStretches.size()) + " stretches of up to "
			+ std::to_string(kAvPxSnowBallsPerStretch) + ", " + std::to_string(stretchesPastCap) + " stretches past the cap of " + std::to_string(kAvPxSnowMostStretches) + ", "
			+ std::to_string(ballsFloating) + " hanging more than "
			+ std::to_string((int)kBallMostAboveGround) + " mm over the ground under them (never grown)");
	}

	falling.assign(AvPxBuildUpLips.size(), std::deque<Falling>());
	LogString("AvPx build-up: " + std::string(AvPxBuildUpLayers == kAvPxBuildUpSnow ? "snow" : (waterMaterial ? "flood (the card's material: water)" : "flood")) + " x" + std::to_string(multiplier) + ", ONE map of "
		+ std::to_string(cellsX) + " x " + std::to_string(cellsZ) + " cells of " + std::to_string(cell) + " units over " + std::to_string(weathered) + " weathered modules, "
		+ std::to_string(totalOpen) + " open cells on " + std::to_string(AvPxBuildUpFloors.size()) + " floors (" + std::to_string(floorsFromBelow) + " one-sided roofs met on their back, " + std::to_string(lidsPassed) + " lines past a module's lid, " + std::to_string(steepCells) + " cells on a steep face (side snow), " + std::to_string(floorsNearOnly) + " near an open cell but hit by none), "
		+ std::to_string(noFloorNothing) + " cells with nothing under the sky, " + std::to_string(leftToAnother) + " on a face in no weathered module, "
		+ std::to_string(AvPxBuildUpLips.size()) + " edges (" + std::to_string(flushLips) + " with a wall under them), "
		+ std::to_string(AvPxBuildUpWalls.size()) + " walls (" + std::to_string(wallsPastCap) + " past the cap, " + std::to_string(wallsByADoor) + " left bare by a doorway (of " + std::to_string(doorBoxes.size()) + " door faces), " + std::to_string(wallsTiny) + " too low to hold a coat, " + std::to_string(wallsUnderALip) + " under a lip), " + std::to_string(driftCells) + " cells drifting against a wall, full depth in " + std::to_string(3600 / multiplier) + " s; made in "
		+ std::to_string(1000.0 * (double)(Platform_Ticks() - makeStarted) / (double)Platform_TicksPerSecond()) + " ms");

	// THE FACES IN THE AIR (THE STACKED FACES, above): how many stood on a wall and were listed, and how many are left with no side snow (their lowest
	// edge more than 50 cm over the open ground in front and on no wall: a fascia, a face over a gap); with the probe the nearest 16 left, within 12 m
	{
		std::vector<std::pair<double, size_t>> left;

		for (size_t s = 0; s < inTheAir.size(); s++)
		{
			double const away = AvPxSnowProbe().set ? std::hypot(inTheAir[s].bx - (double)AvPxSnowProbe().x, inTheAir[s].bz - (double)AvPxSnowProbe().z) : 1e30;

			if (!stacked[s] && away <= 12000.0)
			{
				left.push_back({ away, s });
			}
		}

		size_t const leftCount = (size_t)std::count(stacked.begin(), stacked.end(), (char)0);
		LogString("AvPx build-up: of " + std::to_string(inTheAir.size()) + " steep faces whose lowest edge stands more than 50 cm over the open ground in front, " + std::to_string(wallsStacked) +
		          " stand on a wall and are listed (stacked), " + std::to_string(wallsStackedRefused) + " stand on one but are refused (a tiny step, by a door), " +
		          std::to_string(wallsStackedPastCap) + " stand on one past the walls' cap, " + std::to_string(leftCount) + " are on none and get no side snow (a fascia, a face over a gap); " + std::to_string(inTheAirPastCap) +
		          " more past the cap of " + std::to_string(kMostInTheAir) + " faces in the air, " + std::to_string(topsTooLong) + " top edges too long to look along, " + std::to_string(topsPastCellCap) + " past a cell's cap of 256; " + std::to_string(AvPxBuildUpBareFaces.size()) +
		          " of the faces on none kept bare for the stream's veil (their top edges, no side snow; " + std::to_string(bareFacesPastCap) + " past the cap of " + std::to_string(kAvPxBuildUpMostBareFaces) + ")");
		std::sort(left.begin(), left.end());

		for (size_t k = 0; k < left.size() && k < 16; k++)
		{
			InTheAir const &e = inTheAir[left[k].second];
			LogString("AvPx build-up: a face in the air near the probe, " + std::to_string((int)left[k].first) + " mm from it: its lowest edge's middle (" + std::to_string((int)std::lround(e.bx)) + ", " + std::to_string(e.bottom) + ", " +
			          std::to_string((int)std::lround(e.bz)) + "), its top y " + std::to_string(e.top) + ", the ground in front y " + std::to_string(e.ground) + " (" + std::to_string(e.ground - e.bottom) + " mm under its lowest edge)");
		}
	}

	// THE PROBE'S CELLS (-dev -rendersnowprobe=x,z): the map's own numbers for the cell at the probe and the cells up to 3 from it, once, so a place where the
	// snow reads oddly can be named: a cell that is closed, one with nothing under the sky, one on another ground, a lip's high or low cell
	if (AvPxSnowProbe().set && AvPxBuildUpModules.size() == 1 && snowShare.size() == 1 && snowCap.size() == 1 && allNothingUnder.size() == 1)
	{
		AvPxBuildUpModule const &pm = AvPxBuildUpModules[0];
		size_t const all = (size_t)(pm.cellsX > 0 ? pm.cellsX : 0) * (size_t)(pm.cellsZ > 0 ? pm.cellsZ : 0);

		if (pm.cellSize > 0 && all > 0 && pm.open.size() == all && pm.groundY.size() == all && pm.floor.size() == all && pm.faceX.size() == all && pm.faceY.size() == all &&
		    pm.faceZ.size() == all && snowShare[0].size() == all && snowCap[0].size() == all && allNothingUnder[0].size() == all)
		{
			int const kProbeReach = 3;   // cells each way: 7 x 7 lines at most
			long long const pcx = (long long)std::floor(((double)AvPxSnowProbe().x - (double)pm.originX) / (double)pm.cellSize);
			long long const pcz = (long long)std::floor(((double)AvPxSnowProbe().z - (double)pm.originZ) / (double)pm.cellSize);
			int asHigh[2 * kProbeReach + 1][2 * kProbeReach + 1] = {}, asLow[2 * kProbeReach + 1][2 * kProbeReach + 1] = {};   // how many lips have each cell as their high cell, their low one

			for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
			{
				for (int end = 0; end < 2; end++)
				{
					int const at = end == 0 ? lip.highCell : lip.lowCell;

					if ((end == 0 ? lip.module : lip.lowModule) != 0 || at < 0 || (size_t)at >= all)
					{
						continue;
					}

					long long const dx = (long long)(at % pm.cellsX) - pcx, dz = (long long)(at / pm.cellsX) - pcz;

					if (dx >= -kProbeReach && dx <= kProbeReach && dz >= -kProbeReach && dz <= kProbeReach)
					{
						asHigh[dz + kProbeReach][dx + kProbeReach] += end == 0 ? 1 : 0;
						asLow[dz + kProbeReach][dx + kProbeReach] += end == 1 ? 1 : 0;
					}
				}
			}

			for (long long dz = -kProbeReach; dz <= kProbeReach; dz++)
			{
				for (long long dx = -kProbeReach; dx <= kProbeReach; dx++)
				{
					long long const cx = pcx + dx, cz = pcz + dz;

					if (cx < 0 || cz < 0 || cx >= pm.cellsX || cz >= pm.cellsZ)
					{
						continue;
					}

					size_t const c = (size_t)cz * (size_t)pm.cellsX + (size_t)cx;

					LogString("AvPx build-up: the probe's cells: cell " + std::to_string(cx) + "," + std::to_string(cz) + " (x from " + std::to_string((long long)pm.originX + cx * pm.cellSize) + ", z from " +
					          std::to_string((long long)pm.originZ + cz * pm.cellSize) + "): " + (pm.open[c] ? "open" : (allNothingUnder[0][c] ? "closed, nothing under the sky" : "closed")) + ", ground y " +
					          std::to_string(pm.groundY[c]) + ", floor " + std::to_string(pm.floor[c]) + ", facing " + std::to_string(pm.faceX[c]) + " " + std::to_string(pm.faceY[c]) + " " +
					          std::to_string(pm.faceZ[c]) + ", share " + std::to_string(snowShare[0][c]) + ", holds " + std::to_string((int)snowCap[0][c]) + " mm; a lip's high cell " +
					          std::to_string(asHigh[dz + kProbeReach][dx + kProbeReach]) + " times, a low cell " + std::to_string(asLow[dz + kProbeReach][dx + kProbeReach]) + " times");
				}
			}
		}
	}

	MakeCardInputs();

	// THE MAP'S SUM, when a developer asked (-dev -renderwatermapsum): the map, the floors and the card's inputs as they are made, before anything steps
	if (AvPxBuildUp_MapSumAsked())
	{
		TellTheMapsSum();
	}

	// THE GROUND LOOKUP KEPT FOR THE LEVEL (above): the make's own lists, moved, with the map's place and the line's ends, so the stream's lips read the
	// same ground as the balls
	if (!allBuckets.empty())
	{
		keptPolygons = std::move(polygons);
		keptBuckets = std::move(allBuckets[0]);
		keptFloorOf = floorOf;
		keptGround = { &keptPolygons, &keptBuckets, (double)originX, (double)originZ, (double)cell, cellsX, cellsZ, AvPxRainSkyKnown ? (double)AvPxRainSky : (double)yLow, (double)yHigh };
	}
}

bool AvPxBuildUp_IsModuleLid(double x, double z, double y, bool up)
{
	return IsModuleLid(x, z, y, up);
}

bool AvPxBuildUp_FloorIsACeilingsBack(int floor)
{
	return floor >= 0 && (size_t)floor < AvPxBuildUpFloors.size() && AvPxModuleLid_BackIsHidden(AvPxBuildUpFloors[(size_t)floor].seenFromBelow != 0, AvPxRainModulesByRecord);
}

bool AvPxBuildUp_TellUnderCoverAtPlayer()
{
	if (!waterMaterial || AvPxBuildUpModules.empty() || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		LogString("AvPx under cover: nothing to tell at the player's place: no water on the card, no map, or no player in a level");
		return false;
	}

	VECTORCH const &at = Player->ObStrategyBlock->DynPtr->Position;

	LogString("AvPx under cover: the player stands at " + std::to_string((long long)at.vx) + " " + std::to_string((long long)at.vy) + " " + std::to_string((long long)at.vz) + " (x, y, z; y grows down)");
	return TellUnderCoverAt(underCover, AvPxBuildUpModules[0], (double)at.vx, (double)at.vz, "the player");
}

bool AvPxBuildUp_GroundAt(double x, double z, double *groundY)
{
	return GroundAtIn(keptGround, x, z, groundY);
}

bool AvPxBuildUp_FloorSheets(int *sheets, const uint8_t **has, const float **y, const int32_t **sky)
{
	if (!sheets || !has || !y || !sky)
	{
		return false;
	}

	*sheets = 0;
	*has = nullptr;
	*y = nullptr;
	*sky = nullptr;

	// (EXACTLY WHEN THE CARD'S LISTS WERE LAID BY THE FLOORS: MakeCardInputs. A card handed the two grounds, by the developer's word, by floors that do not fit the map's
	// cells or by lists by the floors refused, is two sheets for the card, and the one water surface is not laid: no water is drawn)
	if (!waterMaterial || !cardLaidByFloors || AvPxBuildUpModules.size() != 1 || !floorsKept.made || !floorsKept.fits)
	{
		return false;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);
	int const count = floorsKept.floors.sheets;

	if (cells == 0 || count < 1 || count > kAvPxUnderCoverMostSheets || floorsKept.viewHas.size() != cells * (size_t)count || floorsKept.viewY.size() != cells * (size_t)count
		|| floorsKept.viewSky.size() != cells)
	{
		return false;
	}

	*sheets = count;
	*has = floorsKept.viewHas.data();
	*y = floorsKept.viewY.data();
	*sky = floorsKept.viewSky.data();
	return true;
}

bool AvPxBuildUp_FloorNeighbours(const int32_t **next, size_t *count)
{
	if (!next || !count)
	{
		return false;
	}

	*next = nullptr;
	*count = 0;

	int sheets = 0;
	const uint8_t *has = nullptr;
	const float *y = nullptr;
	const int32_t *sky = nullptr;

	// (the same asking as the sheets' own: no table is handed over that the sheets beside it are not)
	if (!AvPxBuildUp_FloorSheets(&sheets, &has, &y, &sky))
	{
		return false;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const whole = (size_t)m.cellsX * (size_t)m.cellsZ * (size_t)sheets * (size_t)kAvPxUnderCoverWays;

	if (floorsKept.links.next.size() != whole)
	{
		return false;
	}

	*next = floorsKept.links.next.data();
	*count = whole;
	return true;
}

bool AvPxBuildUpCard_ListsWhole(AvPxBuildUpCard const &card)
{
	size_t const cells = (size_t)(card.cellsX > 0 ? card.cellsX : 0) * (size_t)(card.cellsZ > 0 ? card.cellsZ : 0);

	if (cells < 1 || card.cells.empty() || card.cells.size() > 8u || (!card.next.empty() && card.next.size() != card.cells.size()) || (card.lipSheets != 1 && card.lipSheets != (int)card.cells.size())
		|| card.lips.size() != cells * 4u * (size_t)card.lipSheets
		|| (!card.width.empty() && card.width.size() != card.next.size()) || (!card.widthLevel.empty() && card.widthLevel.size() != card.next.size()))
	{
		return false;
	}

	for (size_t s = 0; s < card.cells.size(); s++)
	{
		if (card.cells[s].size() != cells * 4u || (!card.next.empty() && card.next[s].size() != cells * 4u) || (!card.width.empty() && card.width[s].size() != cells * 4u)
			|| (!card.widthLevel.empty() && card.widthLevel[s].size() != cells * 4u))
		{
			return false;
		}
	}

	return true;
}

int AvPxBuildUp_WaterSheetAt(double x, double y, double z, AvPxPlaceAsk const &ask)
{
	if (!waterMaterial || AvPxBuildUpModules.size() != 1 || !underCover.made)
	{
		return -1;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);

	if (cells == 0 || m.cellSize <= 0 || m.open.size() != cells || m.groundY.size() != cells || underCover.has1.size() != cells || IsNaN(x) || IsNaN(z))
	{
		return -1;
	}

	double const inX = std::floor((x - (double)m.originX) / (double)m.cellSize), inZ = std::floor((z - (double)m.originZ) / (double)m.cellSize);

	if (IsNaN(inX) || !(inX >= 0.0) || IsNaN(inZ) || !(inZ >= 0.0) || !(inX < (double)m.cellsX) || !(inZ < (double)m.cellsZ))
	{
		return -1;
	}

	size_t const c = (size_t)inZ * (size_t)m.cellsX + (size_t)inX;
	// (a floor on sheet s is a ceiling's back where the card's lists give its cell no share of the rain, -1: card_material.h; told by a range, so a share that is no number is no back)
	std::vector<std::vector<float> > const &lists = AvPxBuildUpCardInputs.cells;
	auto const isBack = [&](size_t s)
	{
		return s < lists.size() && lists[s].size() == cells * 4u && IsRealNumberFrom(lists[s][c * 4u + 1u], -1.5f, -0.5f);
	};
	AvPxCellFloors floors;

	// A SHEET A FLOOR, when the card's lists were laid by the floors (MakeCardInputs): the cell's own stack, whichever sheets its floors lie on, by their real heights
	size_t const sheets = (size_t)(floorsKept.floors.sheets > 0 ? floorsKept.floors.sheets : 0);

	if (cardLaidByFloors && floorsKept.made && sheets <= (size_t)kAvPxUnderCoverMostSheets && floorsKept.real.size() == sheets && floorsKept.floors.has.size() == sheets)
	{
		floors.sheets = (int)sheets;

		for (size_t s = 0; s < sheets; s++)
		{
			bool const there = floorsKept.floors.has[s].size() == cells && floorsKept.real[s].size() == cells && floorsKept.floors.has[s][c] != 0;

			floors.y[s] = there ? floorsKept.real[s][c] : kAvPxUnderCoverNoFloor;
			floors.back[s] = there && isBack(s);
		}

		return AvPxUnderCover_SheetOfAPlace(floors, y, ask);
	}

	// ELSE THE MAP'S TWO GROUNDS: the first face under the sky on sheet 0, and the ground under its cover on sheet 1 (its height as the build-up keeps it, with the water's
	// unevenness of a few mm: it decides only for a place under both grounds)
	bool const second = underCover.has1[c] != 0 && underCover.ground1.size() == cells;

	floors.sheets = 2;
	floors.y[0] = m.open[c] ? (float)m.groundY[c] : kAvPxUnderCoverNoFloor;
	floors.back[0] = m.open[c] && isBack(0);
	floors.y[1] = second ? underCover.ground1[c] : kAvPxUnderCoverNoFloor;
	floors.back[1] = second && isBack(1);
	return AvPxUnderCover_SheetOfAPlace(floors, y, ask);
}

bool AvPxBuildUp_DropsAway(double x, double z, double edgeY, double outX, double outZ)
{
	return DropsAwayIn(keptGround, x, z, edgeY, outX, outZ, nullptr);
}

// The step itself; AvPxBuildUp_Step (at the end) times it for the log
static void StepNow(double seconds)
{
	if (AvPxBuildUpLayers == kAvPxBuildUpNone || AvPxBuildUpModules.empty() || IsNaN(seconds) || !(seconds > 0.0))
	{
		return;
	}

	// WATER ON THE CARD IS THE CARD'S ALONE (2026-12-23; one source): the processor steps no flood and no snow for it, and nothing is read back, so nothing here
	// knows a pool's depth. What says the card's water is the colour view (its depth and its speed, by the pixel). The flood WITHOUT the card keeps this step: it is
	// that flood's only field
	bool const flood = (AvPxBuildUpLayers & kAvPxBuildUpFlood) != 0 && !waterMaterial;
	bool const snowing = (AvPxBuildUpLayers & kAvPxBuildUpSnow) != 0 && !waterMaterial;
	owed = std::min(owed + seconds, subStep * mostSubSteps);
	std::vector<double> moved;

	while (owed >= subStep)
	{
		owed -= subStep;
		AvPxBuildUpTime += subStep;
		double const added = rate * subStep;

		for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
		{
			AvPxBuildUpModule const &m = AvPxBuildUpModules[mi];
			std::vector<double> &water = waterDepth[mi];
			std::vector<double> &snow = snowDepth[mi];
			size_t const cells = water.size();

			// IT FALLS on every open cell
			for (size_t c = 0; c < cells; c++)
			{
				if (!m.open[c])
				{
					continue;
				}

				if (flood)
				{
					water[c] = std::min<double>(water[c] + added, kAvPxWaterFullDepth);
				}

				if (snowing)
				{
					snow[c] = std::min<double>(snow[c] + added * snowShare[mi][c], snowCap[mi][c]);
				}
			}

			// THE SNOW SPREADS: a thicker cell passes a little of its difference to each thinner open neighbour within a step, so the thick spots
			// grow outward and join (worked out first, then moved, as the water's flow)
			if (snowing)
			{
				moved.assign(cells, 0.0);

				for (int cz = 0; cz < m.cellsZ; cz++)
				{
					for (int cx = 0; cx < m.cellsX; cx++)
					{
						size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

						if (!m.open[c] || snow[c] <= 0.0)
						{
							continue;
						}

						int const sx[4] = { 1, -1, 0, 0 }, sz[4] = { 0, 0, 1, -1 };

						for (int d = 0; d < 4; d++)
						{
							int const nx = cx + sx[d], nz = cz + sz[d];

							if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
							{
								continue;
							}

							size_t const o = (size_t)nz * (size_t)m.cellsX + (size_t)nx;

							// by how full each is of what it can hold, so a drift's ramp against a wall is kept as the rest fills
							std::vector<float> const &holds = snowCap[mi];
							double const fuller = snow[c] / holds[c] - snow[o] / holds[o];

							if (m.open[o] && std::abs(m.groundY[o] - m.groundY[c]) <= kAvPxBuildUpStep && fuller > 0.0)
							{
								double const give = kSnowSpread * fuller * std::min(holds[c], holds[o]);
								moved[c] -= give;
								moved[o] += give;
							}
						}
					}
				}

				for (size_t c = 0; c < cells; c++)
				{
					snow[c] = std::min<double>(std::max(0.0, snow[c] + moved[c]), snowCap[mi][c]);
				}
			}

			if (!flood)
			{
				continue;
			}

			// IT RUNS to each open neighbour within a step whose surface is lower (y grows down: a surface is ground less depth). What a cell
			// would give is worked out first and held to what it has, then moved, so the order of the cells doesn't matter
			moved.assign(cells, 0.0);

			for (int cz = 0; cz < m.cellsZ; cz++)
			{
				for (int cx = 0; cx < m.cellsX; cx++)
				{
					size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

					if (!m.open[c] || water[c] <= 0.0)
					{
						continue;
					}

					std::vector<float> const &bumps = relief[mi];
					double const surface = m.groundY[c] + bumps[c] - water[c];
					size_t to[4];
					double give[4];
					int n = 0;
					double total = 0.0;
					int const sx[4] = { 1, -1, 0, 0 }, sz[4] = { 0, 0, 1, -1 };

					for (int d = 0; d < 4; d++)
					{
						int const nx = cx + sx[d], nz = cz + sz[d];

						if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
						{
							continue;
						}

						size_t const o = (size_t)nz * (size_t)m.cellsX + (size_t)nx;

						if (!m.open[o] || std::abs(m.groundY[o] - m.groundY[c]) > kAvPxBuildUpStep)
						{
							continue;
						}

						double const lower = (m.groundY[o] + bumps[o] - water[o]) - surface;

						if (lower > 0.0)
						{
							to[n] = o;
							give[n] = kFloodSpread * lower;
							total += give[n];
							n++;
						}
					}

					double const scale = total > water[c] ? water[c] / total : 1.0;

					for (int k = 0; k < n; k++)
					{
						moved[c] -= give[k] * scale;
						moved[to[k]] += give[k] * scale;
					}
				}
			}

			for (size_t c = 0; c < cells; c++)
			{
				water[c] = std::min<double>(std::max(0.0, water[c] + moved[c]), kAvPxWaterFullDepth);
			}
		}

		// THE SNOW ACROSS THE MAPS' BORDERS, as inside a map
		if (snowing)
		{
			for (Link const &l : links)
			{
				double &sa = snowDepth[(size_t)l.m1][(size_t)l.c1];
				double &sb = snowDepth[(size_t)l.m2][(size_t)l.c2];
				double const give = kSnowSpread * (sa - sb);   // > 0: from a to b
				sa = std::min<double>(std::max(0.0, sa - give), kAvPxSnowFullDepth);
				sb = std::min<double>(std::max(0.0, sb + give), kAvPxSnowFullDepth);
			}
		}

		// ACROSS THE MAPS' BORDERS: each link moves water as two neighbours of one map do, from the higher surface to the lower, held to what the
		// higher cell has (the links are few and short, so one after another is close enough to the flow inside a map)
		if (flood)
		{
			for (Link const &l : links)
			{
				AvPxBuildUpModule const &a = AvPxBuildUpModules[(size_t)l.m1];
				AvPxBuildUpModule const &b = AvPxBuildUpModules[(size_t)l.m2];
				double &wa = waterDepth[(size_t)l.m1][(size_t)l.c1];
				double &wb = waterDepth[(size_t)l.m2][(size_t)l.c2];
				double const lower = (b.groundY[(size_t)l.c2] + relief[(size_t)l.m2][(size_t)l.c2] - wb) - (a.groundY[(size_t)l.c1] + relief[(size_t)l.m1][(size_t)l.c1] - wa);   // > 0: b's surface is lower (y grows down)
				double const move = lower > 0.0 ? std::min(wa, kFloodSpread * lower) : -std::min(wb, -kFloodSpread * lower);
				wa = std::min<double>(std::max(0.0, wa - move), kAvPxWaterFullDepth);
				wb = std::min<double>(std::max(0.0, wb + move), kAvPxWaterFullDepth);
			}
		}

		// OVER THE EDGES: water goes over each lip and lands on the low cell after its fall; snow past kAvPxSnowLipHold falls off as a clump
		for (size_t li = 0; li < AvPxBuildUpLips.size() && li < falling.size(); li++)
		{
			AvPxBuildUpLip &lip = AvPxBuildUpLips[li];
			AvPxBuildUpModule const &m = AvPxBuildUpModules[(size_t)lip.module];
			double const litresPerUnitDepth = (double)m.cellSize * m.cellSize / 1e6;
			std::vector<double> &water = waterDepth[(size_t)lip.module];
			std::vector<double> &snow = snowDepth[(size_t)lip.module];
			std::vector<double> &lowWater = waterDepth[(size_t)lip.lowModule];   // the low cell's own map: this one, or the next module's
			Falling off = { AvPxBuildUpTime + lip.fallSeconds, 0.0, 0.0 };

			if (flood)
			{
				off.water = water[(size_t)lip.highCell] * kOverLip;
				water[(size_t)lip.highCell] -= off.water;
			}

			if (snowing && snow[(size_t)lip.highCell] > kAvPxSnowLipHold)
			{
				off.snow = snow[(size_t)lip.highCell] - kAvPxSnowLipHold;
				snow[(size_t)lip.highCell] = kAvPxSnowLipHold;
			}

			double const litres = off.water * litresPerUnitDepth / subStep;
			lip.litresPerSecond = (float)(0.8 * lip.litresPerSecond + 0.2 * litres);
			lip.flow = std::min(255, (int)std::lround(lip.litresPerSecond * 4.0));   // 64 litres a second over one lip: a full stream
			lip.snowClumpLitres = (float)(off.snow * litresPerUnitDepth);

			// THE SNOW LANDS IN THIS STEP, after every lip has given its snow (below), not after its fall: a lip draining a roof into a deep fall had
			// over a metre of snow in the air at once, and the card (which lands it in the same step, snow_card_draw.cpp) could never be checked against
			// it. What a person sees fall is the dusty stream (snow_stream.h), drawn from the card's own shed. The water still falls for its time
			if (off.snow > 0.0)
			{
				landings.push_back({ lip.lowModule, lip.lowCell, off.snow });
				off.snow = 0.0;
			}

			if (off.water > 0.0)
			{
				falling[li].push_back(off);
			}

			while (!falling[li].empty() && falling[li].front().arrives <= AvPxBuildUpTime)
			{
				Falling const landed = falling[li].front();
				falling[li].pop_front();
				lowWater[(size_t)lip.lowCell] = std::min<double>(lowWater[(size_t)lip.lowCell] + landed.water, kAvPxWaterFullDepth);
			}
		}

		// the snow that fell off every lip this step lands, each to the most its low cell holds (its own cap: a drift against a wall holds more than the
		// ground's full depth, and a landing on one once cut it back to that full depth). Every high cell was held to its hold first, from the same snow,
		// so the lips' order doesn't matter (the card's two passes do the same)
		for (SnowLanding const &l : landings)
		{
			std::vector<double> &lowSnow = snowDepth[(size_t)l.module];
			lowSnow[(size_t)l.cell] = std::min<double>(lowSnow[(size_t)l.cell] + l.snow, snowCap[(size_t)l.module][(size_t)l.cell]);
		}

		landings.clear();

		// What the readers see: whole units, moved only where a cell changed by kAvPxBuildUpShownStep or more (or reached its cap, or 0), with the
		// rectangle of the cells that moved; a new version only when one did
		for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
		{
			AvPxBuildUpModule &m = AvPxBuildUpModules[mi];

			double snowSum = 0.0, waterSum = 0.0;
			long long openCells = 0;

			int x0 = m.cellsX, z0 = m.cellsZ, x1 = -1, z1 = -1;

			for (size_t c = 0; c < m.water.size(); c++)
			{
				long const water = std::lround(waterDepth[mi][c]), snow = std::lround(snowDepth[mi][c]);
				bool const waterMoved = std::labs(water - (long)m.water[c]) >= kAvPxBuildUpShownStep || (water != (long)m.water[c] && (water == 0 || water == kAvPxWaterFullDepth));
				bool const snowMoved = std::labs(snow - (long)m.snow[c]) >= kAvPxBuildUpShownStep || (snow != (long)m.snow[c] && (snow == 0 || snow == kAvPxSnowFullDepth));

				if (waterMoved || snowMoved)
				{
					if (waterMoved)
					{
						m.water[c] = (uint16_t)water;
					}

					if (snowMoved)
					{
						m.snow[c] = (uint16_t)snow;
					}

					int const cx = (int)(c % (size_t)m.cellsX), cz = (int)(c / (size_t)m.cellsX);
					x0 = std::min(x0, cx);
					z0 = std::min(z0, cz);
					x1 = std::max(x1, cx);
					z1 = std::max(z1, cz);
				}

				if (m.open[c])
				{
					snowSum += snowDepth[mi][c];
					waterSum += waterDepth[mi][c];
					openCells++;
				}
			}

			if (openCells > 0)
			{
				meanSnow = snowSum / (double)openCells;
				meanWater = waterSum / (double)openCells;
			}

			if (x1 >= 0)
			{
				m.changedX0 = x0;
				m.changedZ0 = z0;
				m.changedX1 = x1;
				m.changedZ1 = z1;
				m.version++;
			}
		}
	}
}

// THE SNOW IN THE AIR (for the card's check, snow_card_draw.cpp): what has fallen off each lip and not landed yet, by the cell it will land on, mm. The
// processor's snow lands after its fall (a few tenths of a second), the card's in the same step, so the check counts this as landed to compare like
// with like. byCell is the one map's size; empty when there isn't one map
void AvPxBuildUp_SnowInTheAir(std::vector<float> *byCell)
{
	byCell->clear();

	if (AvPxBuildUpModules.size() != 1)
	{
		return;
	}

	byCell->assign(AvPxBuildUpModules[0].snow.size(), 0.0f);

	for (size_t li = 0; li < AvPxBuildUpLips.size() && li < falling.size(); li++)
	{
		AvPxBuildUpLip const &lip = AvPxBuildUpLips[li];

		if (lip.lowModule != 0 || lip.lowCell < 0 || (size_t)lip.lowCell >= byCell->size())
		{
			continue;
		}

		for (Falling const &f : falling[li])
		{
			(*byCell)[(size_t)lip.lowCell] += (float)f.snow;
		}
	}
}

// THE SNOW'S GROWTH OVER TIME, MEASURED (2026-12-22: the snow seemed full after about 30 seconds whatever the build-up
// was set to). The processor's own build-up (the card's matches it: the little map's check) at each whole second of build-up time for the first 60 s,
// then every 10 s up to 300 s: of the open cells, the mean depth, how many are at their cap (within 1 mm), how many under 1 mm, the thinnest; and the
// cell under the player (its depth, cap and share). So the time to full, for any -renderweatherbuildup, is read off the log. A log only
static void TellBuildUpCurve()
{
	static double nextSay = 1.0, lastTime = 0.0;

	if (AvPxBuildUpTime < lastTime)
	{
		nextSay = 1.0;   // a new level: its build-up started again from 0
	}

	lastTime = AvPxBuildUpTime;

	if (!(AvPxBuildUpLayers & kAvPxBuildUpSnow) || waterMaterial || AvPxBuildUpTime + 1e-6 < nextSay || nextSay > 300.0 || snowDepth.size() != AvPxBuildUpModules.size() ||
	    snowCap.size() != AvPxBuildUpModules.size() || snowShare.size() != AvPxBuildUpModules.size())
	{
		return;
	}

	long long open = 0, full = 0, bare = 0;
	double sum = 0.0, thinnest = 1e30;
	double eyeDepth = -1.0, eyeCap = 0.0, eyeShare = 0.0;
	bool const eyeKnown = Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr;
	double const ex = eyeKnown ? (double)Player->ObStrategyBlock->DynPtr->Position.vx : 0.0, ez = eyeKnown ? (double)Player->ObStrategyBlock->DynPtr->Position.vz : 0.0;

	for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
	{
		AvPxBuildUpModule const &m = AvPxBuildUpModules[mi];
		std::vector<double> const &snow = snowDepth[mi];
		size_t const cells = snow.size();

		if (m.open.size() != cells || snowCap[mi].size() != cells || snowShare[mi].size() != cells)
		{
			continue;
		}

		for (size_t c = 0; c < cells; c++)
		{
			if (!m.open[c])
			{
				continue;
			}

			open++;
			sum += snow[c];
			full += snow[c] >= (double)snowCap[mi][c] - 1.0 ? 1 : 0;
			bare += snow[c] < 1.0 ? 1 : 0;
			thinnest = std::min(thinnest, snow[c]);
		}

		if (eyeKnown && m.cellSize > 0)
		{
			long const cx = (long)std::floor((ex - (double)m.originX) / (double)m.cellSize), cz = (long)std::floor((ez - (double)m.originZ) / (double)m.cellSize);

			if (cx >= 0 && cz >= 0 && cx < m.cellsX && cz < m.cellsZ)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				if (c < cells)   // (so by the module's making, cells = cellsX * cellsZ; held here too)
				{
					eyeDepth = snow[c];
					eyeCap = snowCap[mi][c];
					eyeShare = snowShare[mi][c];
				}
			}
		}
	}

	if (open > 0)
	{
		LogString("AvPx build-up at " + std::to_string((long)std::lround(AvPxBuildUpTime)) + " s (x" + std::to_string((long)std::lround(rate * 3600.0 / (double)kAvPxSnowFullDepth)) +
		          "): " + std::to_string(open) + " open cells, mean depth " + std::to_string((long)std::lround(sum / (double)open)) + " mm, " +
		          std::to_string(100.0 * (double)full / (double)open).substr(0, 5) + "% at their cap, " + std::to_string(100.0 * (double)bare / (double)open).substr(0, 5) +
		          "% under 1 mm, the thinnest " + std::to_string((long)std::lround(thinnest)) + " mm; under the player " +
		          (eyeDepth >= 0.0 ? std::to_string((long)std::lround(eyeDepth)) + " mm of its cap " + std::to_string((long)std::lround(eyeCap)) + " (share " +
		          std::to_string(eyeShare).substr(0, 4) + ")" : std::string("no cell")));
	}

	nextSay += nextSay < 60.0 ? 1.0 : 10.0;
}

// THE WALL TOP EDGE NEAREST A PLACE (avpx_weather_buildup.h): the cells within reach round it, each one's edges, the nearest in 3D
bool AvPxBuildUp_WallTopNear(double x, double y, double z, double reach, AvPxBuildUpWallTop *found)
{
	WallTopsMapPlace const &place = WallTopsPlace();

	if (!found || IsNaN(reach) || !(reach >= 0.0) || reach > 2000.0 || IsNaN(place.cell) || !(place.cell > 0.0) || !IsRealNumber(x) || !(std::fabs(x) <= 1e9) || !IsRealNumber(y) || !(std::fabs(y) <= 1e9) || !IsRealNumber(z) || !(std::fabs(z) <= 1e9))
	{
		return false;
	}

	long long const cx = (long long)std::floor((x - place.originX) / place.cell), cz = (long long)std::floor((z - place.originZ) / place.cell);
	long long const span = (long long)std::ceil(reach / place.cell);
	double best = reach * reach;
	bool any = false;

	for (long long dz = -span; dz <= span; dz++)
	{
		for (long long dx = -span; dx <= span; dx++)
		{
			auto const bucket = WallTopsInCell().find({ cx + dx, cz + dz });

			if (bucket == WallTopsInCell().end())
			{
				continue;
			}

			for (uint32_t const at : bucket->second)
			{
				if (at >= AvPxBuildUpWallTops.size())
				{
					continue;
				}

				AvPxBuildUpWallTop const &e = AvPxBuildUpWallTops[at];
				double const ex = (double)e.bx - e.ax, ey = (double)e.by - e.ay, ez = (double)e.bz - e.az;
				double const length2 = ex * ex + ey * ey + ez * ez;
				double const t = length2 > 0.0 ? std::max(0.0, std::min(1.0, ((x - e.ax) * ex + (y - e.ay) * ey + (z - e.az) * ez) / length2)) : 0.0;
				double const px = e.ax + t * ex - x, py = e.ay + t * ey - y, pz = e.az + t * ez - z;
				double const d2 = px * px + py * py + pz * pz;

				if (d2 <= best)
				{
					best = d2;
					*found = e;
					any = true;
				}
			}
		}
	}

	return any;
}

// A WALL'S OWN SHAPE, DOWN FROM ITS TOP EDGE (avpx_weather_buildup.h AvPxBuildUp_WallDown). The walk the snow stream's veil has always made (it was the
// veil's own until 2026-12-24), here so the water's falls ask the very same one
namespace
{
	// THE FACE UNDER A TOP EDGE (a listed wall's, or a bare face's: avpx_weather_buildup.h): its unit normal turned to its open side (y grows down: a normal
	// with y over 0 looks down), its lowest y, and its way out, flat and unit; false for a number that names no face, a face of no area or one with no way out
	bool FaceUnderWallTop(AvPxBuildUpWallTop const &e, double *nx, double *ny, double *nz, double *bottom, double *outX, double *outZ)
	{
		int corners = 0, wayX = 0, wayZ = 0;
		int const *cx = nullptr, *cy = nullptr, *cz = nullptr;

		if (e.wall >= 0 && (size_t)e.wall < AvPxBuildUpWalls.size())
		{
			AvPxBuildUpWall const &w = AvPxBuildUpWalls[(size_t)e.wall];
			corners = w.corners; cx = w.x; cy = w.y; cz = w.z; wayX = w.outX; wayZ = w.outZ;
		}
		else if (e.wall < 0 && e.wall >= -kAvPxBuildUpMostBareFaces && (size_t)(-1 - e.wall) < AvPxBuildUpBareFaces.size())
		{
			AvPxBuildUpBareFace const &b = AvPxBuildUpBareFaces[(size_t)(-1 - e.wall)];
			corners = b.corners; cx = b.x; cy = b.y; cz = b.z; wayX = b.outX; wayZ = b.outZ;
		}

		double const flat = sqrt((double)wayX * (double)wayX + (double)wayZ * (double)wayZ);

		if (corners < 3 || corners > kAvPxBuildUpFloorMostCorners || IsNaN(flat) || !(flat >= 500.0))
		{
			return false;
		}

		*outX = (double)wayX / flat;
		*outZ = (double)wayZ / flat;

		double x = 0.0, y = 0.0, z = 0.0;
		*bottom = (double)cy[0];

		for (int i = 0; i < corners; i++)
		{
			int const j = (i + 1) % corners;
			x += ((double)cy[i] - (double)cy[j]) * ((double)cz[i] + (double)cz[j]);
			y += ((double)cz[i] - (double)cz[j]) * ((double)cx[i] + (double)cx[j]);
			z += ((double)cx[i] - (double)cx[j]) * ((double)cy[i] + (double)cy[j]);
			*bottom = std::max(*bottom, (double)cy[i]);
		}

		double const length = sqrt(x * x + y * y + z * z);

		if (IsNaN(length) || !(length > 1.0))
		{
			return false;
		}

		double const side = (x * (double)wayX + z * (double)wayZ) < 0.0 ? -1.0 : 1.0;
		*nx = side * x / length;
		*ny = side * y / length;
		*nz = side * z / length;
		return true;
	}

	// where a place lies along an edge seen from above, 0 at its start to 1 at its end (held there)
	double AlongWallTop(AvPxBuildUpWallTop const &e, double x, double z)
	{
		double const ex = (double)e.bx - (double)e.ax, ez = (double)e.bz - (double)e.az, length2 = ex * ex + ez * ez;
		return length2 > 0.0 ? std::max(0.0, std::min(1.0, ((x - (double)e.ax) * ex + (z - (double)e.az) * ez) / length2)) : 0.0;
	}
}

bool AvPxBuildUp_WallDown(double mx, double my, double mz, double lookX, double lookZ, double topReach, double stackReach, double standOff, double footSlack, AvPxBuildUpWallDown *found)
{
	if (!found)
	{
		return false;
	}

	*found = AvPxBuildUpWallDown();

	AvPxBuildUpWallDown &p = *found;

	if (!IsRealNumber(lookX) || !IsRealNumber(lookZ) || !IsRealNumber(standOff) || !IsRealNumber(footSlack))
	{
		return false;   // (the place and the two reaches are held by AvPxBuildUp_WallTopNear)
	}

	AvPxBuildUpWallTop top = {};
	double *const pieceOut = p.out, *const pieceY = p.y;
	int &faces = p.faces;
	bool &reachedGround = p.reachedGround, &rock = p.rock;
	double &groundY = p.groundY;

	if (AvPxBuildUp_WallTopNear(mx, my, mz, topReach, &top))
	{
		double nx = 0.0, ny = 0.0, nz = 0.0, bottom = 0.0;

		if (FaceUnderWallTop(top, &nx, &ny, &nz, &bottom, &p.outX, &p.outZ))
		{
			p.ax = top.ax; p.ay = top.ay; p.az = top.az;
			p.bx = top.bx; p.by = top.by; p.bz = top.bz;

			// the lip must look the wall's way (not a parapet's inner face), and the wall must not lean out over its own foot
			if (lookX * p.outX + lookZ * p.outZ >= 0.3)
			{
				double const along = AlongWallTop(top, mx, mz);
				double const edgeX = p.ax + along * (p.bx - p.ax), edgeZ = p.az + along * (p.bz - p.az);
				p.middleTopY = p.ay + along * (p.by - p.ay);
				pieceOut[0] = standOff;
				pieceY[0] = p.middleTopY;
				rock = -ny > 0.0175 && -ny <= 0.575;   // 1 to 55 degrees off upright, looking up: the rock's own piece takes these to the ground's coat
				int lastWall = top.wall;

				while (faces < kAvPxWallDownMostFaces && ny <= 0.05 && 1.0 - ny * ny >= 0.05)
				{
					// down the face: for each mm lower, this far further out (the face's own slope, seen along the first wall's way out)
					double const outAMm = (-ny * nx * p.outX - ny * nz * p.outZ) / (1.0 - ny * ny);
					double const here = AlongWallTop(top, edgeX + p.outX * (pieceOut[faces] - standOff), edgeZ + p.outZ * (pieceOut[faces] - standOff));
					groundY = (double)top.groundA + here * ((double)top.groundB - (double)top.groundA);
					double const endY = std::min(bottom, groundY);

					if (IsNaN(endY) || !(endY > pieceY[faces] + 1.0))
					{
						break;
					}

					pieceOut[faces + 1] = pieceOut[faces] + outAMm * (endY - pieceY[faces]);
					pieceY[faces + 1] = endY;
					faces++;

					if (bottom >= groundY - footSlack)
					{
						reachedGround = true;
						break;
					}

					// the face stacked under it, if one's top edge lies at this face's bottom
					AvPxBuildUpWallTop under = {};
					double const wx = edgeX + p.outX * (pieceOut[faces] - standOff), wz = edgeZ + p.outZ * (pieceOut[faces] - standOff);

					double underOutX = 0.0, underOutZ = 0.0;   // (the profile keeps the first face's way out)

					if (!AvPxBuildUp_WallTopNear(wx, pieceY[faces], wz, stackReach, &under) || under.wall == lastWall ||
					    !FaceUnderWallTop(under, &nx, &ny, &nz, &bottom, &underOutX, &underOutZ))
					{
						break;
					}

					lastWall = under.wall;
					top = under;
				}
			}
		}
	}

	return p.faces > 0;
}

// A LISTED ROCK'S FACE NEAR A PLACE (avpx_weather_buildup.h): the cells within reach round it, each one's faces, any within reach in 3D
bool AvPxBuildUp_RockNear(double x, double y, double z, double reach)
{
	WallTopsMapPlace const &place = WallTopsPlace();

	if (IsNaN(reach) || !(reach >= 0.0) || reach > 2000.0 || IsNaN(place.cell) || !(place.cell > 0.0) || !IsRealNumber(x) || !(std::fabs(x) <= 1e9) || !IsRealNumber(y) || !(std::fabs(y) <= 1e9) || !IsRealNumber(z) || !(std::fabs(z) <= 1e9))
	{
		return false;
	}

	long long const cx = (long long)std::floor((x - place.originX) / place.cell), cz = (long long)std::floor((z - place.originZ) / place.cell);
	long long const span = (long long)std::ceil(reach / place.cell);

	for (long long dz = -span; dz <= span; dz++)
	{
		for (long long dx = -span; dx <= span; dx++)
		{
			auto const bucket = RocksInCell().find({ cx + dx, cz + dz });

			if (bucket == RocksInCell().end())
			{
				continue;
			}

			for (uint32_t const at : bucket->second)
			{
				if (at >= AvPxBuildUpRocks.size())
				{
					continue;
				}

				AvPxBuildUpRock const &r = AvPxBuildUpRocks[at];

				if (AvPxRock_FaceDistance2(r.corners, r.x, r.y, r.z, x, y, z) <= reach * reach)
				{
					return true;
				}
			}
		}
	}

	return false;
}

// HOW LONG IT TAKES (2026-12-22: the maps' cost, to choose their size with numbers): the step's time on the processor, each frame, said in the log
// every 300 frames as the average and the worst, with the cells it stepped
bool AvPxCardWater_On()
{
	return waterMaterial;
}

double AvPxCardWater_RainMmPerHour()
{
	// rate is what the card is fed each second (Make: the water's own rain times the multiplier, over 3600), so this is that same number by the hour, to the nearest
	// whole mm: the division and the multiplication back can leave it a hair under, and a look that steps at each doubling must not miss its step for that
	return waterMaterial && waterRainMmPerHour > 0.0 ? (double)(long long)(rate * 3600.0 + 0.5) : 0.0;
}

int AvPxCardMaterial_Now()
{
	return cardMaterialKind;
}

bool &AvPxBuildUp_MoversFrameAsked()
{
	static bool asked = false;
	return asked;
}

std::string &AvPxBuildUp_MoversFrameOnly()
{
	static std::string only;
	return only;
}

namespace
{
	// THE MOVERS THIS FRAME (avpx_weather_buildup.h AvPxBuildUp_MoversFrameAsked; water_movers_frame.h): each listed mover found by its strategy block's name and
	// asked where it stands and how it is turned. A block gone, or no track object with dynamics any more, is skipped and counted, never read. Of the movers that
	// moved, one has its window made again, after the one made last, at its place now. One whose window is refused is taken as made where it stands, so it is not
	// asked again until it moves again (the map keeps it where it was made last: RemakeWindow puts everything back), and counted. Before the frame's steps are
	// counted, so the card takes the window this frame (AvPxSnowCard_Step's Ready, drawn after the build-up's step)
	void MoversFrame()
	{
		static int frames = 0, lastMade = -1;
		static long long movedSeen = 0, windowsMade = 0, waiting = 0, refused = 0, gone = 0, framesWithAWindow = 0;
		static double windowMs = 0.0, windowMostMs = 0.0;

		if (!waterMaterial || !AvPxBuildUp_MoversFrameAsked() || AvPxBuildUp_WindowCheckAsked() || ListedMovers().empty())
		{
			return;
		}

		std::vector<ListedMover> &movers = ListedMovers();
		std::vector<bool> moved(movers.size(), false);
		std::vector<int> active(movers.size(), -1);
		long long movedNow = 0;
		// (a quarter of the map's cell: water_movers_frame.h says why)
		double const reach = AvPxMoversFrame_Reach(AvPxBuildUpModules.size() == 1 ? (double)AvPxBuildUpModules[0].cellSize : 0.0);

		for (size_t m = 0; m < movers.size(); m++)
		{
			if (!movers[m].followed)
			{
				continue;
			}

			for (int i = 0; i < NumActiveStBlocks && active[m] < 0; i++)
			{
				STRATEGYBLOCK const *const sb = ActiveStBlockList[i];

				active[m] = (sb && memcmp(sb->SBname, movers[m].name, sizeof(movers[m].name)) == 0) ? i : -1;
			}

			STRATEGYBLOCK const *const object = active[m] >= 0 ? ActiveStBlockList[active[m]] : nullptr;

			if (!object || object->I_SBtype != I_BehaviourTrackObject || !object->DynPtr)
			{
				active[m] = -1;
				gone++;
				continue;
			}

			int const place[3] = { object->DynPtr->Position.vx, object->DynPtr->Position.vy, object->DynPtr->Position.vz };
			int turn[9];

			TurnOf(object->DynPtr->OrientMat, turn);

			// (at rest: the very same place and turn for kAvPxMoversFrameRestFrames frames; then any difference from where its window was made is a move: one last window)
			ListedMover &mover = movers[m];

			mover.keptFrames = AvPxMoversFrame_Kept(place, turn, mover.lastPlace, mover.lastTurn) ? std::min(mover.keptFrames + 1, kAvPxMoversFrameRestFrames) : 0;
			memcpy(mover.lastPlace, place, sizeof(mover.lastPlace));
			memcpy(mover.lastTurn, turn, sizeof(mover.lastTurn));
			bool const farEnough = AvPxMoversFrame_Moved(place, turn, mover.place, mover.turn, mover.radius, reach);

			moved[m] = farEnough
				|| (mover.keptFrames >= kAvPxMoversFrameRestFrames && AvPxMoversFrame_Moved(place, turn, mover.place, mover.turn, mover.radius, 0.0));
			movedNow += moved[m] ? 1 : 0;

			if (moved[m])
			{
				mover.movesSeen++;
				mover.movesAtRest += farEnough ? 0 : 1;
				mover.mostCarried = std::max(mover.mostCarried, AvPxMoversFrame_Carried(turn, mover.turn, mover.radius));

				for (int i = 0; i < 3; i++)
				{
					mover.mostPlace = std::max(mover.mostPlace, std::fabs((double)place[i] - (double)mover.place[i]));
				}
			}
		}

		int const next = AvPxMoversFrame_Next(moved, lastMade);

		movedSeen += movedNow;
		waiting += movedNow > 1 ? movedNow - 1 : 0;

		if (next >= 0 && active[(size_t)next] >= 0)
		{
			STRATEGYBLOCK const *const object = ActiveStBlockList[active[(size_t)next]];
			int const place[3] = { object->DynPtr->Position.vx, object->DynPtr->Position.vy, object->DynPtr->Position.vz };
			char name[8];
			int turn[9];
			int64_t const started = Platform_Ticks();

			memcpy(name, movers[(size_t)next].name, sizeof(name));
			TurnOf(object->DynPtr->OrientMat, turn);

			bool const made = AvPxBuildUp_RemakeWindow(name, place, turn);
			double const ms = 1000.0 * (double)(Platform_Ticks() - started) / (double)std::max<int64_t>(1, Platform_TicksPerSecond());
			ListedMover &mover = movers[(size_t)next];

			// (made: RemakeWindow set its place; refused: taken as made where it stands, so it waits for its next move)
			mover.place[0] = place[0];
			mover.place[1] = place[1];
			mover.place[2] = place[2];
			TurnOf(object->DynPtr->OrientMat, mover.turn);
			windowsMade += made ? 1 : 0;
			mover.windowsMade += made ? 1 : 0;
			refused += made ? 0 : 1;
			framesWithAWindow++;
			windowMs += ms;
			windowMostMs = std::max(windowMostMs, ms);
			lastMade = next;
		}

		if (++frames % 120 == 0)
		{
			std::string byMover;

			for (ListedMover const &mover : movers)
			{
				byMover += " \"" + mover.title + "\" " + (!mover.followed ? std::string("left out")
					: std::to_string(mover.movesSeen) + " moves (" + std::to_string(mover.movesAtRest) + " at rest), " + std::to_string(mover.windowsMade) + " windows, at most "
						+ std::to_string((long long)mover.mostPlace) + " by its place and " + std::to_string((long long)mover.mostCarried) + " by its turn") + ";";
			}

			LogString("AvPx water movers, each frame: " + std::to_string(movers.size()) + " listed; so far, over " + std::to_string(frames) + " frames: " + std::to_string(movedSeen)
				+ " moves seen, " + std::to_string(windowsMade) + " windows made, " + std::to_string(waiting) + " left waiting a frame, " + std::to_string(refused) + " refused, "
				+ std::to_string(gone) + " gone or no track object; the frames with a window: " + std::to_string(framesWithAWindow) + ", "
				+ (framesWithAWindow > 0 ? "mean " + std::to_string(windowMs / (double)framesWithAWindow) + " ms, at most " + std::to_string(windowMostMs) + " ms" : std::string("none"))
				+ "; by mover:" + byMover);
		}
	}
}

void AvPxBuildUp_Step(double seconds)
{
	static int frames = 0;
	static double totalMs = 0.0, worstMs = 0.0;

	if (AvPxBuildUpLayers == kAvPxBuildUpNone || AvPxBuildUpModules.empty())
	{
		return;
	}

	// a moved mover's window of the water's map made again, before anything of this frame reads the map or counts the card's steps (MoversFrame)
	MoversFrame();

	int64_t const started = Platform_Ticks();
	StepNow(seconds);
	TellBuildUpCurve();
	TrailFrame(seconds);
	WavesFrame(seconds);
	GlintsFrame();
	BallsFrame();

	// the card's steps (AvPxBuildUpCard): counted by the same clock and the same limits as the processor's, and only counted here; the card takes them
	// when it next draws (a frame that draws none, as in a menu, leaves them owed, never more than a frame's most)
	if (AvPxBuildUpCardInputs.made && seconds > 0.0)
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;
		// (THE WATER'S CLOCK: a frame's seconds count cardClock times for the card's water, so it owes that many times the steps; the step is the same step)
		cardOwed = std::min(cardOwed + seconds * (double)cardClock, subStep * mostSubSteps);
		int steps = 0;

		while (cardOwed >= subStep)
		{
			cardOwed -= subStep;
			cardTime += subStep;
			steps++;
		}

		card.stepsOwed = std::min(card.mostSteps, card.stepsOwed + steps);
		card.seconds = cardTime;
	}
	double const ms = 1000.0 * (double)(Platform_Ticks() - started) / (double)Platform_TicksPerSecond();
	totalMs += ms;
	worstMs = std::max(worstMs, ms);

	if (++frames >= 300)
	{
		long long cells = 0;

		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			cells += (long long)m.cellsX * m.cellsZ;
		}

		LogString("AvPx build-up: the step took " + std::to_string(totalMs / frames) + " ms a frame on average and " + std::to_string(worstMs)
			+ " ms at worst, over " + std::to_string(frames) + " frames, for " + std::to_string(cells) + " cells of " + std::to_string(AvPxBuildUpModules[0].cellSize)
			+ " units");
		frames = 0;
		totalMs = 0.0;
		worstMs = 0.0;
	}
}
