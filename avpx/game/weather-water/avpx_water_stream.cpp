// avpx_water_stream.cpp: the water's per-corner stream, the rule (avpx_water_stream.h says what the stream is).
//
// WHAT IT IS FOR. The water's shader reads four small numbers beside each corner it draws (how far the nearest wall is, how it leans, which room
// the corner is in, how sheltered it is). Giving every tile its own buffer of them would cost 128 KB a tile, so this file plans which tiles can
// share one buffer (all their corners alike) and which need their own, and fills a buffer's numbers from the surface's edges. Pure code with no game
// state. Every place and number it takes is held to what it can be before it is used. READ FIRST: AvPxWaterStream_Plan, then AvPxWaterStream_Fill.

#include "avpx_water_stream.h"

#include <math.h>

#include "avpx_water_card.h"
#include "real_numbers.h"   // IsNaN, IsRealNumber: a number that isn't one, told by its bits (the release build's fast rules can't be trusted to)

// The rule's helpers, private to this file: holding a number to 16 bits, the checks that a plan and a surface agree, a corner's place, and the
// comparisons that decide whether two corners or surfaces are the same.
namespace
{
	// A number held inside 16 bits (-32767 to 32767), rounded to the nearest whole one; one that isn't a number (NaN) is `otherwise`
	short StreamHeld(double v, short otherwise)
	{
		if (IsNaN(v))
		{
			return otherwise;
		}

		double const held = v < -32767.0 ? -32767.0 : (v > 32767.0 ? 32767.0 : v);

		return (short)lround(held);
	}

	// Whether a surface's edges were made for the rectangle and square the card draws it at
	bool StreamEdgesFit(std::vector<AvPxWaterEdges> const &edges, std::vector<AvPxWaterStreamSurface> const &surfaces, int s)
	{
		if (s < 0 || (size_t)s >= edges.size() || (size_t)s >= surfaces.size())
		{
			return false;
		}

		AvPxWaterArea const &area = edges[(size_t)s].area;
		AvPxWaterStreamSurface const &surface = surfaces[(size_t)s];

		return AvPxWaterArea_Fits(area) && area.xMin == surface.xMin && area.zMin == surface.zMin && area.xMax == surface.xMax &&
		       area.zMax == surface.zMax && area.square == surface.square;
	}

	// A place inside the world AvPx reads (kAvPxRoofFarthest), and a number
	bool StreamPlaceFits(double x, double z)
	{
		// the bits first: under the release build's fast rules the 64-bit compiler makes "fabs(x) <= far" true for a number that is none
		return IsRealNumber(x) && IsRealNumber(z) && fabs(x) <= (double)kAvPxRoofFarthest && fabs(z) <= (double)kAvPxRoofFarthest;
	}

	// The calm byte at (x, z): AvPxWaterCalm_At times 255, rounded; 255 (open) for a place past the world or a calm that isn't a number
	short StreamCalm(AvPxWaterEdges const &edges, double x, double z)
	{
		double const calm = StreamPlaceFits(x, z) ? AvPxWaterCalm_At(edges.calm, x, z) : 1.0;

		return (short)(IsNaN(calm) ? 255 : lround((calm < 0.0 ? 0.0 : (calm > 1.0 ? 1.0 : calm)) * 255.0));
	}

	// Where corner (i, j) of a tile lies: x0 + min(i x square, reachX), z0 + min(j x square, reachZ), as water.vsh places it (64 bits)
	void StreamCornerPlace(AvPxWaterCard::Tile const &tile, int square, int i, int j, double *x, double *z)
	{
		long long const across = (long long)i * square, along = (long long)j * square;

		*x = (double)(tile.x0 + (across < tile.reachX ? across : tile.reachX));
		*z = (double)(tile.z0 + (along < tile.reachZ ? along : tile.reachZ));
	}

	// Whether two corners hold the same four numbers.
	bool StreamSameCorner(AvPxWaterCorner const &a, AvPxWaterCorner const &b)
	{
		return a.distance == b.distance && a.runPerRise == b.runPerRise && a.room == b.room && a.calm == b.calm;
	}

	// Whether two surface descriptions are the same rectangle, square and tile counts.
	bool StreamSameSurface(AvPxWaterStreamSurface const &a, AvPxWaterStreamSurface const &b)
	{
		return a.xMin == b.xMin && a.zMin == b.zMin && a.xMax == b.xMax && a.zMax == b.zMax && a.square == b.square && a.tilesX == b.tilesX &&
		       a.tilesZ == b.tilesZ;
	}

	// Whether a surface's tile counts can be placed: above 0 each, and their product inside kAvPxWaterStreamMostTiles (worked out in 64 bits)
	bool StreamTilesFit(AvPxWaterStreamSurface const &surface)
	{
		return surface.tilesX > 0 && surface.tilesZ > 0 && (long long)surface.tilesX * (long long)surface.tilesZ <= kAvPxWaterStreamMostTiles;
	}
}

// One corner's four numbers at (x, z), from one surface's edges. A place past the world AvPx reads, or one that is not a number, gives the neutral
// corner (the water as it was before the stream); the distance, the lean, the room and the calm are each held to 16 bits first.
AvPxWaterCorner AvPxWaterStream_Corner(AvPxWaterEdges const &edges, double x, double z)
{
	AvPxWaterCorner corner = AvPxWaterStream_Neutral();
	AvPxWaterNearest nearest;

	// HOSTILE NUMBERS (Tao 3): a place past the world AvPx reads (kAvPxRoofFarthest), or one that isn't a number, is the neutral corner
	if (!StreamPlaceFits(x, z))
	{
		return corner;
	}

	if (AvPxWaterCut_Nearest(edges.cut, x, z, &nearest))
	{
		corner.distance = StreamHeld(nearest.distance, (short)kAvPxWaterEdgeReach);
		corner.runPerRise = StreamHeld(nearest.runPerRise * (double)kAvPxWaterStreamRunScale, 0);
	}

	int const room = AvPxWaterRooms_At(edges.rooms, edges.area, x, z);

	corner.room = (short)(room < 0 ? 0 : (room > 255 ? 255 : room));
	corner.calm = StreamCalm(edges, x, z);
	return corner;
}

// The plan of one level: for each surface (surfaces[s], with its edges edges[s]; a surface past the edges' count, or whose edges were made for another
// rectangle or square, takes the neutral buffer for every tile), which buffer each tile reads: the neutral one (always first), a buffer shared by
// every tile whose corners all read the same four numbers, or one of its own. Tiles past a cap take the neutral buffer, and the plan counts them.
void AvPxWaterStream_Plan(std::vector<AvPxWaterEdges> const &edges, std::vector<AvPxWaterStreamSurface> const &surfaces, AvPxWaterStreamPlan *out)
{
	*out = AvPxWaterStreamPlan();
	out->buffers.push_back(AvPxWaterStreamBuffer());   // the neutral one, always the first
	out->surfaces = surfaces;
	out->tileBuffer.assign(surfaces.size(), std::vector<int>());

	long long shared = 0;

	for (size_t s = 0; s < surfaces.size(); s++)
	{
		AvPxWaterStreamSurface const &surface = surfaces[s];

		if (!StreamTilesFit(surface))
		{
			continue;   // no tiles: every tile the card asks for is the neutral one (AvPxWaterStream_BufferOf)
		}

		bool const fit = StreamEdgesFit(edges, surfaces, (int)s);
		std::vector<int> &tiles = out->tileBuffer[s];

		tiles.assign((size_t)surface.tilesX * (size_t)surface.tilesZ, 0);

		for (int tz = 0; tz < surface.tilesZ; tz++)
		{
			for (int tx = 0; tx < surface.tilesX; tx++)
			{
				int &buffer = tiles[(size_t)tz * (size_t)surface.tilesX + (size_t)tx];

				if (out->tiles >= kAvPxWaterStreamMostTiles)
				{
					out->neutral++;
					out->pastCap++;
					continue;
				}

				out->tiles++;

				AvPxWaterCard::Tile const tile = AvPxWaterCard::TileAt(surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.square, tx, tz);

				if (!fit || tile.reachX < 0 || tile.reachZ < 0)
				{
					out->neutral++;
					continue;
				}

				AvPxWaterEdges const &e = edges[s];
				double const x0 = (double)tile.x0, z0 = (double)tile.z0, x1 = (double)(tile.x0 + tile.reachX), z1 = (double)(tile.z0 + tile.reachZ);
				int const room = AvPxWaterRooms_One(e.rooms, e.area, x0, z0, x1, z1);
				AvPxWaterCorner every = AvPxWaterStream_Neutral();
				bool same = false;

				if (room == kAvPxWaterRoomOutside)
				{
					every.room = (short)kAvPxWaterRoomOutside;   // nobody's water: every corner in no module or walled in alone (inside a wall)
					same = true;
				}
				else if (room >= 0)
				{
					// THE CALM'S BAND (avpx_water_edges.h (b)) gives more tiles whose calm differs from corner to corner: 8 m each side of a roof's edge, where it was
					// a cell or two. Each such tile takes a buffer of its own. A model made when the band was added put one stock level at 233 of the
					// kAvPxWaterStreamMostOwn own buffers with the band, as without it. If a level ever runs past the cap for that reason (the plan's log line counts
					// the tiles past a cap), the way out kept here: a tile in one room with no line near, where only the calm differs, keeps sharing, with one calm
					// for the whole tile (its corners' middle), so the wind fades tile by tile there and not corner by corner. Not done: no level needs it yet
					int const calm = AvPxWaterCalm_Uniform(e.calm, x0, z0, x1, z1);

					if (calm >= 0 && !AvPxWaterCut_AnyWithin(e.cut, x0, z0, x1, z1, (double)kAvPxWaterEdgeReach))
					{
						every.room = (short)room;
						every.calm = (short)calm;
						same = true;
					}
				}

				// SHARED: the buffer of the same four numbers, the neutral one included; a new one while there is room for it
				if (same)
				{
					int found = -1;

					for (size_t b = 0; b < out->buffers.size() && found < 0; b++)
					{
						found = out->buffers[b].surface < 0 && StreamSameCorner(out->buffers[b].every, every) ? (int)b : -1;
					}

					if (found < 0 && shared < kAvPxWaterStreamMostShared)
					{
						AvPxWaterStreamBuffer made;

						made.every = every;
						out->buffers.push_back(made);
						found = (int)out->buffers.size() - 1;
						shared++;
					}

					if (found >= 0)
					{
						buffer = found;
						out->sharing += found > 0 ? 1 : 0;
						out->neutral += found == 0 ? 1 : 0;
						out->outside += found > 0 && every.room == kAvPxWaterRoomOutside ? 1 : 0;
						continue;
					}

					// past the shared cap: its own buffer, which reads the same numbers, while there is room for one
				}

				// OWN: its numbers differ from corner to corner
				if (out->own >= kAvPxWaterStreamMostOwn)
				{
					out->neutral++;
					out->pastCap++;
					continue;
				}

				AvPxWaterStreamBuffer made;

				made.surface = (int)s;
				made.tileX = tx;
				made.tileZ = tz;
				out->buffers.push_back(made);
				buffer = (int)out->buffers.size() - 1;
				out->own++;
			}
		}
	}
}

// The buffer the plan gives tile (tx, tz) of surface s, drawn for `surface`: the neutral one (0) when the plan has no such tile, or was made for another
// rectangle, square or tile count, or when any number is out of range. Every number is tested against the plan's own sizes first.
int AvPxWaterStream_BufferOf(AvPxWaterStreamPlan const &plan, int s, AvPxWaterStreamSurface const &surface, int tx, int tz)
{
	if (s < 0 || (size_t)s >= plan.tileBuffer.size() || (size_t)s >= plan.surfaces.size() || !StreamSameSurface(plan.surfaces[(size_t)s], surface) ||
	    tx < 0 || tz < 0 || tx >= surface.tilesX || tz >= surface.tilesZ)
	{
		return 0;
	}

	std::vector<int> const &tiles = plan.tileBuffer[(size_t)s];
	size_t const k = (size_t)tz * (size_t)surface.tilesX + (size_t)tx;

	if (k >= tiles.size() || tiles[k] < 0 || (size_t)tiles[k] >= plan.buffers.size())
	{
		return 0;
	}

	return tiles[k];
}

// One buffer's kAvPxWaterStreamCorners corners into `corners`, in the grid's order, which must hold that many (it cannot be checked here). A shared buffer
// is its one corner everywhere; a buffer whose surface has no edges here is the neutral one everywhere; an own buffer works each corner out by
// AvPxWaterStream_Corner at the place the shader puts it.
void AvPxWaterStream_Fill(std::vector<AvPxWaterEdges> const &edges, std::vector<AvPxWaterStreamSurface> const &surfaces, AvPxWaterStreamBuffer const &buffer,
	AvPxWaterCorner *corners)
{
	// a shared buffer: its one corner everywhere; a tile's own whose surface has no edges here: the neutral one everywhere
	if (buffer.surface < 0 || !StreamEdgesFit(edges, surfaces, buffer.surface))
	{
		AvPxWaterCorner const every = buffer.surface < 0 ? buffer.every : AvPxWaterStream_Neutral();

		for (int k = 0; k < kAvPxWaterStreamCorners; k++)
		{
			corners[k] = every;
		}

		return;
	}

	AvPxWaterStreamSurface const &surface = surfaces[(size_t)buffer.surface];
	AvPxWaterEdges const &e = edges[(size_t)buffer.surface];
	AvPxWaterCard::Tile const tile = AvPxWaterCard::TileAt(surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.square, buffer.tileX, buffer.tileZ);

	for (int j = 0; j < kAvPxWaterStreamSide; j++)
	{
		for (int i = 0; i < kAvPxWaterStreamSide; i++)
		{
			double x = 0.0, z = 0.0;

			StreamCornerPlace(tile, surface.square, i, j, &x, &z);
			corners[j * kAvPxWaterStreamSide + i] = AvPxWaterStream_Corner(e, x, z);
		}
	}
}

// The calm byte (0 to 255) that AvPxWaterStream_Fill writes at corner (i, j) of a buffer, worked out the same way; -1 for a corner past the tile's
// 128 x 128. It never reads the card's memory: the processor can fade the view's waterline by the very byte the card reads.
int AvPxWaterStream_CalmOf(std::vector<AvPxWaterEdges> const &edges, std::vector<AvPxWaterStreamSurface> const &surfaces, AvPxWaterStreamBuffer const &buffer,
	int i, int j)
{
	if (i < 0 || j < 0 || i >= kAvPxWaterStreamSide || j >= kAvPxWaterStreamSide)
	{
		return -1;
	}

	// as Fill: a shared buffer's one corner; a tile's own whose surface has no edges here, the neutral one's
	if (buffer.surface < 0 || !StreamEdgesFit(edges, surfaces, buffer.surface))
	{
		return buffer.surface < 0 ? buffer.every.calm : AvPxWaterStream_Neutral().calm;
	}

	AvPxWaterStreamSurface const &surface = surfaces[(size_t)buffer.surface];
	AvPxWaterCard::Tile const tile = AvPxWaterCard::TileAt(surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.square, buffer.tileX, buffer.tileZ);
	double x = 0.0, z = 0.0;

	StreamCornerPlace(tile, surface.square, i, j, &x, &z);
	return AvPxWaterStream_Corner(edges[(size_t)buffer.surface], x, z).calm;
}
