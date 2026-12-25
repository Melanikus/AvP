// AvP port by Barry Duncan.
// Modified 2026-12-20 for the AvP port:
//   a shape-file-name chunk's numbers are copied out of its bytes (bytes_read.h), not read in place at a place that is not on a multiple of their size
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing; the
//   refusals that wrote their own line go through RefuseTheLevel, so they're counted with the file's others
//   a shape may have up to 16,384 points (maxrotpts, system.h), where it was 10,000: a community map's shape has 16,040
//   a new shape or sub-shape is never numbered past Max_File_Id_Num: it's left unnumbered, and the log says so
//   a polygon with no texture animation that shares its list of texture coordinates with an animated one gets a copy of that list,
//   and the level loads, with the log saying so: it was refused
// Modified 2026-12-06 for the AvP port:
//   a Debug build no longer stops on what a level file holds: a shape's centre with bytes after its radius
//   a name read from the file is stepped past with StepPastName (chunk.hpp), never past the end of its chunk
// Modified 2026-11-03 for the AvP port:
//   removed a large amount of code only the level editor used: the game itself never runs it;
//   text is copied using its exact measured length, so it always fits
//   a child chunk whose size cannot be real is refused
//   added a check on how many points a shape claims
//   a polygon's corners are limited to the 4 places it has for them, and each must be one of the shape's points;
//   sub-shapes get the same checks, and a morphing shape must fit the morph list and match its frames
//   removed the class that read a shape stored in a level as a raw copy of memory, because nothing could check it
//   a polygon needs at least 3 corners; a shape can only have one list of points and one of polygons, and a shape with no
//   points chunk can't claim any; merge data and animations are checked against the shape; a sub-shape that fails stops
//   lists of texture coordinates are read within their chunk and their 4 places, and each textured polygon's list is checked
//   a shape must have one normal for each point and one for each polygon, each normal's numbers must be sensible, and a polygon's
//   own normal must be one of those in its list
//   the two polygons of a merge pair must be triangles that share exactly one edge
//   a chunk of morph frames must be exactly the size its count says, and hold no more frames than the game can count
//   a textured polygon can't have the bit set that makes the game skip its texture coordinates
//   a module's points have to fit the box stored with its shape
//   a shape's centre is only made inside a shape, because it writes into the shape
//   a chunk of texture animation must fit the polygons it names, and only a shape can have one
//   a shape's lists of names and polygon changes are measured against their chunks before they're made
//   a polygon can't bring the flag that says its texture list is a table of pointers
//   removed the shapes made for the PlayStation and Saturn: nothing made or read one, and a console type read past the end of its chunk
//   a name is only read as far as the end of its chunk
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk
//   every point, box corner and centre a shape gives has to be inside the level, as CheckPlace in chunk.hpp says
//   a shape's radius, and its radius about its centre, have to be real numbers from 0 to 2^24, as CheckRadius in chunk.hpp says
//   an animation frame's polygon normals have to pass the same rule as a shape's own
//   a texture coordinate has to be a real number no further than an animated corner's can be
//   an outside shape, and a skin in an animated shape's alternate textures, have to have a name
//   a morph's sub-shape has to have its header, which holds the number its frames name it by (2026-12-06)
//   a texture list with more corners than a polygon has keeps its first 4, and the level loads, with the log saying so
//   a texture corner's u and v are put where they're safe, real and within 2^24, and the level loads, with the log saying so
//   whether a normal's number is a real one is asked of real_numbers.h, the game's one rule for it
//   a shape's lists of texture coordinates and its texture names are counted against what one level may set aside, SetAsideForTheLevel
//   in chunk.hpp (2026-12-06)
//   an animation that can't be used is thrown away by the function that makes it, once it's whole, not inside its own constructor
//   (2026-12-06)
//   a shape, a sub-shape or an animation frame holds one chunk of each kind of list: a second is kept as plain bytes, and the level is
//   refused (2026-12-06)
//   an animation frame's lists of points and normals, and an animation's and a frame's names, are given back by their own chunks
//   when the animation never took them (2026-12-06)
//   a morph's chunks of frames find their sub-shapes in one list made once for the morph, not by walking its chunks for each frame
//   (2026-12-06)
//   an outside shape's object names each find their parent's RIFFNAME with one walk of its chunks for all of them (2026-12-06)

#include <stdio.h>
#include "bytes_read.h"
#include <math.h>
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "chunk.hpp"
#include "real_numbers.h"
#include "texture_animation.h"
#include "chunk_type.hpp"
#include "chunk_shape.hpp"
#include "chunk_object.hpp"
#include "animation_chunk.hpp"
#include "logstring.h"   // LogErrorStringC: the level's log says when a normal was made one long


//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_shape)

RIF_IMPLEMENT_DYNCREATE("REBSHAPE",Shape_Chunk)

int Shape_Chunk::max_id = 0;
// Shape_External_File_Chunk::UpdatingExternalShape: whether an external shape is being updated from its own file. It starts false, and nothing in this program sets it.
BOOL Shape_External_File_Chunk::UpdatingExternalShape=FALSE;

// Class Shape_Chunk functions

/*
Children for Shape_Chunk :

"SHPRAWVT"		Shape_Vertex_Chunk
"SHPPOLYS"		Shape_Polygon_Chunk
"SHPHEAD1"		Shape_Header_Chunk
"SHPVNORM"		Shape_Vertex_Normal_Chunk
"SHPPNORM"		Shape_Polygon_Normal_Chunk
"SHPTEXFN"		Shape_Texture_Filenames_Chunk
"SHPUVCRD"		Shape_UV_Coord_Chunk
"SHPMRGDT"		Shape_Merge_Data_Chunk
"SHPCENTR"		Shape_Centre_Chunk
"SHPMORPH"		Shape_Morphing_Data_Chunk
"SHPEXTFL"		Shape_External_File_Chunk
"SHPPCINF"		Shape_Poly_Change_Info_Chunk
"TEXTANIM"		Animation_Chunk
"SHPFRAGS"		Shape_Fragments_Chunk
"ANIMSEQU"		Anim_Shape_Sequence_Chunk
"PNOTINBB"		Poly_Not_In_Bounding_Box_Chunk
"ANSHCEN2"		Anim_Shape_Centre_Chunk
"ASALTTEX"		Anim_Shape_Alternate_Texturing_Chunk
*/

// Shape_Chunk::Shape_Chunk: reads a shape from its bytes in the file: each child chunk in turn, made by its name (DynCreate). A child that does not fit inside the shape is refused, and the reading of the shape ends there.
Shape_Chunk::Shape_Chunk(Chunk_With_Children * parent, const char *data, size_t size)
: Lockable_Chunk_With_Children (parent, "REBSHAPE"), shape_data ()
{
	const char * buffer_ptr = data;

	shape_data_store = (ChunkShape *) &shape_data;
	
	while ((data-buffer_ptr)< (signed)size)
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed)size))
		{
			RefuseChildChunk("REBSHAPE", data);
			break;
		}

/*--------------------------------------------------------------------**
** N.B. all changes to shape formats should be made to the sub shapes **
**--------------------------------------------------------------------*/

/*--------------------------------------------------------------------------**
** And of course the external file post input processing function should be **
** changed so that any new chunks will be copied over                       **
**--------------------------------------------------------------------------*/

/*----------------------------------------------------------------------------**
** Oy READ THE NOTES, also destroy_auxiliary_chunks should be changed as well **
**----------------------------------------------------------------------------*/

		DynCreate(data);
		data += *(int *)(data + 8);

/*--------------------------------------------------------------------**
** N.B. all changes to shape formats should be made to the sub shapes **
**--------------------------------------------------------------------*/

/*--------------------------------------------------------------------------**
** And of course the external file post input processing function should be **
** changed so that any new chunks will be copied over                       **
**--------------------------------------------------------------------------*/

/*----------------------------------------------------------------------------**
** Oy READ THE NOTES, also destroy_auxiliary_chunks should be changed as well **
**----------------------------------------------------------------------------*/

	}
}

// Shape_Chunk::~Shape_Chunk: has nothing of its own to let go; its children are let go of as a chunk with children.
Shape_Chunk::~Shape_Chunk ()
{
}

// Shape_Chunk::get_header: its header chunk, or none.
Shape_Header_Chunk * Shape_Chunk::get_header()
{
	return (Shape_Header_Chunk *) this->lookup_single_child ("SHPHEAD1");
}

// One number from a normal. A normal is a direction, so its numbers are small: Steam's 63 levels hold 2.50 million normals (914,184
// for polygons, 1,583,743 for points), and the longest is 1.0006 long (counted on a copy
// checked file by file against Steam's own manifest, 2026-12-02; an older count here said 2.57 million, 1.09 and 8619, from another
// folder). Anything much bigger means nothing, and the game can't turn it into its whole-number form safely, and neither can it turn
// infinity or "not a number". A normal of all zeros is allowed: Steam's levels have 8,189 of them.
// This reads the float's bits instead of comparing the float itself, because the Release build's fast floating point setting lets
// the compiler assume every float is a real number, and it could drop a comparison meant to catch one that isn't. So whether it's a
// real number is asked first, of its bits (real_numbers.h), and only then whether it's from -2 to 2. (Changed 2026-11-14
// for the AvP port, to the game's one rule for this; it was its own bit test, which allowed exactly the same numbers.)
static bool normal_number_is_valid (float number)
{
	return IsRealNumberFrom(number, -2.0f, 2.0f);
}

// A shape's normals are in two lists: one for its points and one for its polygons, each read from a chunk with a count of its own.
// The game reads both using the shape's counts, not theirs, so a list that's short, or isn't there at all, would be read past its
// end. So its length has to be exactly what the shape needs. All 30673 shapes in the game's own levels have both lists, at
// exactly the right length.
static bool normals_are_valid (ChunkVectorFloat const * list, int list_count, int needed)
{
	if (list_count != needed)
	{
		return false;
	}

	for (int i = 0; i < list_count; i++)
	{
		if (!normal_number_is_valid (list[i].x) || !normal_number_is_valid (list[i].y) || !normal_number_is_valid (list[i].z))
		{
			return false;
		}
	}

	return true;
}

// A NORMAL IS A DIRECTION, ONE LONG (Tao 3: a level's numbers are hostile input). The rule above lets each number be -2..2, so a normal
// could be 3.46 long, and the game's code takes every normal as one long. Its collision takes a normal's length squared times a speed off
// what bounces: off a 2-long one, a flare came back at 4 times the speed it hit (on alpha.1's code: -70,000 in, +280,004 out; 17,499 off
// the same wall as shipped), off a 3.46-long one it would be 14 times, and more with every bounce until the whole number wraps. So, once a
// shape has passed the checks, each normal longer than this is made one long, the same way, and the level's log says so; the level is
// never refused for it (a mapper's level is warned about, never blocked). Steam's levels have none longer than 1.0006, so none
// of theirs changes. A normal of all zeros has no way to point and stays zero (8,189 in Steam's levels), and a shorter one stays as it is
// (the pulse rifle's are 0.314): neither adds speed. (Added 2026-12-02.)
static float const longest_normal_kept = 1.001f;

// Makes each normal of a list that is longer than longest_normal_kept exactly one long, pointing the same way, and keeps in longest the longest one it found. Gives how many it changed.
static int make_normals_one_long (ChunkVectorFloat * list, int count, float & longest)
{
	int made = 0;

	for (int i = 0; list && i < count; i++)
	{
		ChunkVectorFloat & normal = list[i];
		float const length = sqrtf (normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);

		if (length > longest_normal_kept)
		{
			normal.x /= length;
			normal.y /= length;
			normal.z /= length;
			made++;

			if (length > longest)
			{
				longest = length;
			}
		}
	}

	return made;
}

// Every normal the game makes its whole numbers from (chunk_load.cpp): the shape's two lists, and each animation sequence's point normals
// and its frames' polygon normals. Gives back how many were made one long, and the longest of them in longest
static int make_shape_normals_one_long (ChunkShape const & shape, Chunk_With_Children const * shape_chunk, float & longest)
{
	int made = make_normals_one_long (shape.v_normal_list, shape.num_verts, longest);

	made += make_normals_one_long (shape.p_normal_list, shape.num_polys, longest);

	List<Chunk *> sequences;
	shape_chunk->lookup_child ("ANIMSEQU", sequences);

	for (LIF<Chunk *> sequence(&sequences); !sequence.done(); sequence.next())
	{
		ChunkAnimSequence const & animation = ((Anim_Shape_Sequence_Chunk *) sequence())->sequence_data;

		made += make_normals_one_long (animation.v_normal_list, animation.num_verts, longest);

		for (int i = 0; i < animation.NumFrames; i++)
		{
			made += make_normals_one_long (animation.Frames[i]->p_normal_list, animation.Frames[i]->num_polys, longest);
		}
	}

	return made;
}

// The level's log line for it: which shape, how many, and the longest
static void say_normals_made_one_long (char const * which, int made, float longest)
{
	char line[300] = { 0 };

	snprintf (line, sizeof(line) - 1, "level: %s had %d normals longer than one, the longest %.3f long: each was made one long, the same way (a normal "
		"is a direction; a longer one throws what bounces off it back faster than it came)", which, made, (double)longest);
	LogErrorStringC (line);
}

// Merge data pairs up triangles that the game joins into four-cornered polygons. There's one entry for each polygon: -1 if it
// stands alone, or else the place of the polygon it joins. The game uses that place to reach into its lists, and goes through
// every pair from its first polygon only, so an entry that doesn't lead back would leave its polygon with no place in the
// merged list. Every one of the 12528 chunks of merge data in the game's own levels has one entry per polygon, and all of
// their 89320 pairs lead back to each other.
//
// The game joins a pair by walking round the two triangles and crossing at the edge they share, so a pair has to be just that. To
// find the corner it's adding, it looks for a corner of the second triangle that the first doesn't have, and it trusts there is one.
// Two polygons with all their corners in common would send it to a place holding nothing. Every one of those 89320 pairs is two
// triangles with exactly two corners in common, seen from either side.
static int corners_also_in (ChunkPoly const & triangle, ChunkPoly const & other)
{
	int const corners_in_a_triangle = 3;
	int shared = 0;

	for (int i = 0; i < corners_in_a_triangle; i++)
	{
		for (int j = 0; j < corners_in_a_triangle; j++)
		{
			if (triangle.vert_ind[i] == other.vert_ind[j])
			{
				shared++;
				break;
			}
		}
	}

	return shared;
}

// Whether a shape's merge data fits its polygons: one entry for each polygon, each -1 or the number of another polygon that names it back, and the two of each pair triangles with exactly two corners in common.
static bool merge_data_is_valid (Shape_Merge_Data_Chunk const * merge, ChunkPoly const * polygons, int polygon_count)
{
	if (merge->num_polys != polygon_count)
	{
		return false;
	}

	for (int i = 0; i < polygon_count; i++)
	{
		int const partner = merge->merge_data[i];

		if (partner == -1)
		{
			continue;
		}

		if (partner < 0 || partner >= polygon_count)
		{
			return false;
		}

		if (merge->merge_data[partner] != i)
		{
			return false;
		}

		// This runs from each polygon of the pair in turn, so it only has to look one way. A polygon that names itself as its partner
		// fails here too, because it has all its corners in common with itself.
		if (polygons[i].num_verts != 3 || corners_also_in (polygons[i], polygons[partner]) != 2)
		{
			return false;
		}
	}

	return true;
}

// A shape's animation number picks its place in a list made to fit the biggest number, so a negative one would write before
// that list, and a huge one would make the list's size wrap round to something small. This is far more than a shape needs.
static int const most_animation_sequences = 1024;

// In an animated shape, each frame has a full set of points and of polygon normals. To show a frame, the game points the shape
// at that frame's lists and goes on using the shape's own counts, so every frame must have exactly as many as the shape has.
// The game also goes straight to the first frame it can find, so there has to be one. A frame can be marked as one the game
// worked out between two others: it no longer makes those, and throws them away as it loads, so a file that marked its frames
// could leave none. No level that comes with the game has an animated shape, so these rules come from how the code uses the
// numbers, not from measuring levels.
static bool animation_matches_shape (Chunk_With_Children const * shape_chunk, int point_count, int polygon_count)
{
	List<Chunk *> sequences;
	shape_chunk->lookup_child ("ANIMSEQU", sequences);

	int frames_found = 0;

	for (LIF<Chunk *> sequence(&sequences); !sequence.done(); sequence.next())
	{
		ChunkAnimSequence const & animation = ((Anim_Shape_Sequence_Chunk *) sequence())->sequence_data;

		if (animation.SequenceNum < 0 || animation.SequenceNum >= most_animation_sequences)
		{
			return false;
		}

		for (int i = 0; i < animation.NumFrames; i++)
		{
			ChunkAnimFrame const * frame = animation.Frames[i];

			if (frame->num_verts != point_count || frame->num_polys != polygon_count)
			{
				return false;
			}

			if (frame->flags & animframeflag_interpolated_frame)
			{
				return false;
			}
		}

		frames_found += animation.NumFrames;
	}

	return sequences.size() == 0 || frames_found > 0;
}

// Two animated polygons of a merge pair become one, and the game reads the second's sequences and frames using the first's counts.
static bool animations_have_the_same_frames (TEXANIM const * first, TEXANIM const * second)
{
	if (first->NumSeq != second->NumSeq)
	{
		return false;
	}

	for (int i = 0; i < first->NumSeq; i++)
	{
		if (first->Seq[i]->NumFrames != second->Seq[i]->NumFrames)
		{
			return false;
		}
	}

	return true;
}

// A textured polygon keeps the place of its list of texture coordinates in the top half of its colour. The game uses that
// place to write into lists of its own, so it has to be a real list. The game reads the colour both as a signed number and
// as an unsigned one, so reading it as signed here means a number with its top bit set fails, which is safe for both. A list
// with fewer corners than its polygon would be read past its end when the polygon is drawn. An empty list is allowed: the game
// shows that polygon as a plain line. Every one of the 951593 textured polygons in the game's own levels has a real list with
// exactly as many corners as it has. A polygon with no texture uses its colour for something else, so it isn't checked: 316 of
// the others in those levels would fail.
static bool texture_numbers_are_valid (ChunkShape const & shape, ChunkPoly const & polygon)
{
	if (!is_textured (polygon.engine_type))
	{
		return true;
	}

	// This bit makes the game skip the step that copies a polygon's texture coordinates, and the polygon stays textured, so it would
	// be drawn from a list that was never filled in. None of the 951593 textured polygons in the game's own levels has it.
	if (polygon.colour & 0x8000)
	{
		return false;
	}

	int const list = (int) polygon.colour >> 16;

	if (list < 0 || list >= shape.num_uvs)
	{
		return false;
	}

	int const list_corners = shape.uv_list[list].num_verts;

	return list_corners == 0 || list_corners >= polygon.num_verts;
}

// A chunk of texture animation names its polygons by number, and the game goes straight to that polygon in its lists, then writes there. These
// numbers are places in the shape's own list, before any pairs are merged, which is the list the game looks them up in: with merge data it
// turns each one into a merged place itself, and with none the two lists are the same. It's all been measured: all 3552 animated polygons
// in the game's own levels pass.
// - The polygon has to be real, and a triangle with three different corners. To join a pair the game finds each corner in the merged polygon
//   and adds up where they were to work out the fourth, so two the same would send that sum, and a write, outside the list.
// - All 1353 pairs that are both animated match, frame for frame. See animations_have_the_same_frames.
// - An animation replaces a polygon's list of texture coordinates with a list of its own, of another kind and much shorter. So a polygon that
//   isn't animated can't share that list: it would read the new list as coordinates, and run past its end. A shape (not a sub-shape)
//   gives such a polygon a copy of the list first (give_still_polygons_their_own_lists, below), so this refuses only what that couldn't repair.
static bool texture_animation_fits_shape (ChunkShape const & shape, Chunk_With_Children const * shape_chunk)
{
	Animation_Chunk const * animation = (Animation_Chunk const *) shape_chunk->lookup_single_child ("TEXTANIM");

	if (!animation)
	{
		return true;
	}

	int const polygon_count = shape.num_polys;
	std::vector<TEXANIM const *> animation_of_polygon (polygon_count, (TEXANIM const *) 0);
	std::vector<bool> list_is_animated (shape.num_uvs, false);

	for (int i = 0; i < animation->NumPolys; i++)
	{
		TEXANIM const * entry = animation->AnimList[i];

		if (entry->poly < 0 || entry->poly >= polygon_count)
		{
			return false;
		}

		ChunkPoly const & polygon = shape.poly_list[entry->poly];
		int const * corners = polygon.vert_ind;

		if (polygon.num_verts != 3 || corners[0] == corners[1] || corners[1] == corners[2] || corners[0] == corners[2])
		{
			return false;
		}

		animation_of_polygon[entry->poly] = entry;

		if (is_textured (polygon.engine_type))
		{
			list_is_animated[(int) polygon.colour >> 16] = true;
		}
	}

	Shape_Merge_Data_Chunk const * merging = (Shape_Merge_Data_Chunk const *) shape_chunk->lookup_single_child ("SHPMRGDT");

	for (int i = 0; i < polygon_count; i++)
	{
		TEXANIM const * entry = animation_of_polygon[i];

		if (!entry)
		{
			if (is_textured (shape.poly_list[i].engine_type) && list_is_animated[(int) shape.poly_list[i].colour >> 16])
			{
				return false;
			}

			continue;
		}

		int const partner = merging ? merging->merge_data[i] : -1;

		if (partner != -1 && animation_of_polygon[partner] && !animations_have_the_same_frames (entry, animation_of_polygon[partner]))
		{
			return false;
		}
	}

	return true;
}

// Checks the numbers that say how big a shape is, all of which come from the level file.
// - Each time a shape is drawn, its points are copied into RotatedPts, a list of a fixed size, with no other check on how
//   many there are, so a shape with too many would be written past the end of that list. The biggest shape in the game's
//   own levels has 2421 points; a community map's (FearFactory.rif) has 16,040, and the list holds 16,384 (maxrotpts, system.h).
// - The header gives counts of its own, which have to agree with the points and polygons really in the file. If they
//   didn't, the code that loops on those counts would run past the end of the shape's lists.
// - Each corner of a polygon is a place in the shape's list of points, and in the lists built from it. A corner past the
//   end of those lists would read whatever memory comes next. Every corner of all 952940 polygons in the game's own
//   levels is in range, and all the counts agree.
// - A shape keeps one chunk of points and one of polygons. A second is kept as plain bytes, and the level refused, as it's read
//   (RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE, chunk.hpp), and it's still counted here. None of the 30673 shapes in the
//   game's own levels has two.
// This is every check but the last, texture_animation_fits_shape: shape_numbers_are_valid, below, is the two together.
static bool shape_numbers_but_texture_animation_are_valid (ChunkShape const & shape, Chunk_With_Children const * shape_chunk)
{
	if (shape_chunk->count_children ("SHPRAWVT") > 1 || shape_chunk->count_children ("SHPPOLYS") > 1)
	{
		return false;
	}

	int const point_count = shape.num_verts;

	// There's no need to test for a count below 0: the next step only passes a count that a real chunk of points agrees with,
	// or a count of 0.
	if (point_count > maxrotpts)
	{
		return false;
	}

	Shape_Vertex_Chunk * points = (Shape_Vertex_Chunk *) shape_chunk->lookup_single_child ("SHPRAWVT");

	// With no chunk of points there's no list of points at all, so the shape can't claim to have any.
	if (points ? points->num_verts != point_count : point_count != 0)
	{
		return false;
	}

	Shape_Polygon_Chunk * polygons = (Shape_Polygon_Chunk *) shape_chunk->lookup_single_child ("SHPPOLYS");
	int const polygon_count = polygons ? polygons->num_polys : 0;

	if (shape.num_polys != polygon_count)
	{
		return false;
	}

	// A second chunk of normals is refused as it's read, just as a second chunk of points is, and counted here too. None of the game's
	// shapes has one.
	if (shape_chunk->count_children ("SHPVNORM") > 1 || shape_chunk->count_children ("SHPPNORM") > 1)
	{
		return false;
	}

	Shape_Vertex_Normal_Chunk * point_normals = (Shape_Vertex_Normal_Chunk *) shape_chunk->lookup_single_child ("SHPVNORM");
	Shape_Polygon_Normal_Chunk * polygon_normals = (Shape_Polygon_Normal_Chunk *) shape_chunk->lookup_single_child ("SHPPNORM");

	if (!normals_are_valid (shape.v_normal_list, point_normals ? point_normals->num_verts : 0, point_count))
	{
		return false;
	}

	if (!normals_are_valid (shape.p_normal_list, polygon_normals ? polygon_normals->num_polys : 0, polygon_count))
	{
		return false;
	}

	for (int i = 0; i < polygon_count; i++)
	{
		// A polygon says where in the list its own normal is, and the game goes straight there. In the game's own levels each of
		// the 952940 polygons points at its own place in the list.
		if (shape.poly_list[i].normal_index < 0 || shape.poly_list[i].normal_index >= polygon_count)
		{
			return false;
		}

		for (int j = 0; j < shape.poly_list[i].num_verts; j++)
		{
			int const corner = shape.poly_list[i].vert_ind[j];

			if (corner < 0 || corner >= point_count)
			{
				return false;
			}
		}

		if (!texture_numbers_are_valid (shape, shape.poly_list[i]))
		{
			return false;
		}
	}

	// A shape that morphs blends its points with those of its morph frames, and writes the result into MorphedPts, another
	// list of a fixed size and a smaller one. The blend goes by the shape's count, so every frame needs that many points.
	// All 860 morph frames in the game's own levels match their shape, and the biggest has 808 points. Sub-shapes anywhere
	// else don't have to match: fragments of a shape are shapes of their own, and nearly all of them are smaller.
	Chunk_With_Children * morphing = (Chunk_With_Children *) shape_chunk->lookup_single_child ("SHPMORPH");

	if (morphing)
	{
		if (point_count > maxmorphPts)
		{
			return false;
		}

		List<Chunk *> frames;
		morphing->lookup_child ("SUBSHAPE", frames);

		for (LIF<Chunk *> frame(&frames); !frame.done(); frame.next())
		{
			if (((Shape_Sub_Shape_Chunk *) frame())->shape_data.num_verts != point_count)
			{
				return false;
			}
		}
	}

	Shape_Merge_Data_Chunk * merging = (Shape_Merge_Data_Chunk *) shape_chunk->lookup_single_child ("SHPMRGDT");

	if (merging && !merge_data_is_valid (merging, shape.poly_list, polygon_count))
	{
		return false;
	}

	return animation_matches_shape (shape_chunk, point_count, polygon_count);
}

// Whether every number of a shape that picks a place in one of its lists is in range: the checks above, and its texture animation's.
static bool shape_numbers_are_valid (ChunkShape const & shape, Chunk_With_Children const * shape_chunk)
{
	return shape_numbers_but_texture_animation_are_valid (shape, shape_chunk) && texture_animation_fits_shape (shape, shape_chunk);
}

// A polygon keeps its list's number in the top 16 bits of its colour, and the checks above read it as a signed number, so the most a list's
// number can be is 32767. A copy that would need a higher number isn't made. (The bound, set 2026-12-12, is what the
// colour can hold.)
static int const most_list_number = 32767;

// THIS CHECK REPAIRS ONE CASE (so that a community map loads, and the log says what was repaired). A polygon with no texture animation
// can't share its list of texture coordinates with an animated one, because the game puts the animation's own list in that place, and
// the still polygon would read it as coordinates, past its end (texture_animation_fits_shape, above). Three community maps have that:
// BreakoutB, NostromoB and SUBWAY2 Crash Site, 10 still triangles in 7 shapes, each on the same list as an animated triangle with the same
// picture (measured 2026-12-12; the game's own levels have none). Each such list is copied once, at the end of the shape's lists, and the
// still polygons on it are given the copy: they're drawn with the corners they were made with, and the animated ones play as before. The
// log says so, once for each list copied. Nothing is copied when the copies would pass most_list_number, or when the level can't set
// the memory aside (SetAsideForTheLevel, chunk.hpp): then texture_animation_fits_shape refuses the level, as it did before.
// It runs only from Shape_Chunk::numbers_are_valid, after every other check on the shape has passed, so every number it reads has been
// checked first (Tao 3): each polygon's list is a real one, and an animation's polygon number is checked here before it's used. Running
// it a second time copies nothing: no still polygon shares a list with an animated one any more. The loader runs it twice for a shape at
// the top of the file (File_Chunk::post_input_processing, then Shape_Chunk::post_input_processing). The shape's chunk of lists
// (SHPUVCRD) holds the same list as the shape, and an editor's save writes the file from it (size_chunk, fill_data_block), so it's given
// the longer list too: the saved file holds the copies. Gives back how many lists were copied. (Added 2026-12-12 for the AvP port.)
static int give_still_polygons_their_own_lists (ChunkShape & shape, Chunk_With_Children * shape_chunk, int shape_number)
{
	Animation_Chunk const * animation = (Animation_Chunk const *) shape_chunk->lookup_single_child ("TEXTANIM");
	Chunk * lists_found = shape_chunk->lookup_single_child ("SHPUVCRD");

	// The lists must be the shape's own, held by a real chunk of lists, or there's nothing this can safely change.
	if (!animation || !lists_found || lists_found->r_u_miscellaneous() || shape.num_uvs <= 0)
	{
		return 0;
	}

	Shape_UV_Coord_Chunk * lists_chunk = (Shape_UV_Coord_Chunk *) lists_found;

	if (lists_chunk->uv_data != shape.uv_list || lists_chunk->num_uvs != shape.num_uvs)
	{
		return 0;
	}

	int const polygon_count = shape.num_polys;
	std::vector<bool> polygon_is_animated (polygon_count, false);
	std::vector<bool> list_is_animated (shape.num_uvs, false);

	for (int i = 0; i < animation->NumPolys; i++)
	{
		int const polygon = animation->AnimList[i]->poly;

		// A number outside the shape is left to texture_animation_fits_shape, which refuses the level for it.
		if (polygon < 0 || polygon >= polygon_count)
		{
			return 0;
		}

		polygon_is_animated[polygon] = true;

		if (is_textured (shape.poly_list[polygon].engine_type))
		{
			list_is_animated[(int) shape.poly_list[polygon].colour >> 16] = true;
		}
	}

	// Which lists a still polygon shares with an animated one: each gets one copy, numbered from the end of the shape's lists.
	std::vector<int> copy_of_list (shape.num_uvs, -1);
	std::vector<int> polygons_moved (shape.num_uvs, 0);
	int copies = 0;

	for (int i = 0; i < polygon_count; i++)
	{
		if (polygon_is_animated[i] || !is_textured (shape.poly_list[i].engine_type))
		{
			continue;
		}

		int const list = (int) shape.poly_list[i].colour >> 16;

		if (list_is_animated[list])
		{
			if (copy_of_list[list] == -1)
			{
				copy_of_list[list] = shape.num_uvs + copies;
				copies++;
			}

			polygons_moved[list]++;
		}
	}

	if (copies == 0 || (long long) shape.num_uvs + copies - 1 > most_list_number)
	{
		return 0;
	}

	if (!SetAsideForTheLevel (shape_chunk, (long long) copies * (long long) sizeof(ChunkUV_List),
		"a shape's copies of its lists of texture coordinates"))
	{
		return 0;
	}

	int const list_count = shape.num_uvs + copies;
	ChunkUV_List * lists = new ChunkUV_List[list_count];

	for (int list = 0; list < shape.num_uvs; list++)
	{
		lists[list] = shape.uv_list[list];

		if (copy_of_list[list] != -1)
		{
			lists[copy_of_list[list]] = shape.uv_list[list];
		}
	}

	for (int i = 0; i < polygon_count; i++)
	{
		if (polygon_is_animated[i] || !is_textured (shape.poly_list[i].engine_type))
		{
			continue;
		}

		int const copy = copy_of_list[(int) shape.poly_list[i].colour >> 16];

		if (copy != -1)
		{
			shape.poly_list[i].colour = ((unsigned int) copy << 16) | (shape.poly_list[i].colour & 0xffffu);
		}
	}

	int const old_count = shape.num_uvs;

	delete [] shape.uv_list;
	shape.uv_list = lists;
	shape.num_uvs = list_count;
	lists_chunk->uv_data = lists;
	lists_chunk->num_uvs = list_count;

	for (int list = 0; list < old_count; list++)
	{
		if (copy_of_list[list] != -1)
		{
			char line[300] = { 0 };

			snprintf (line, sizeof(line) - 1, "shape %d: %d polygon%s with no texture animation shared list %d of texture coordinates with "
				"an animated polygon, whose animation takes that list for its frames; now %s a copy of it, list %d", shape_number,
				polygons_moved[list], polygons_moved[list] == 1 ? "" : "s", list, polygons_moved[list] == 1 ? "it uses" : "they use",
				copy_of_list[list]);
			ReportRepaired (line);
		}
	}

	return copies;
}

// A module's extents, and the ball round it that the shadow pass trusts, come from the box stored with its shape, not from its points. In all
// 12813 module shapes in the game's own levels the box is exact. Other shapes can't be held to this: 655 others have points outside
// their box, by up to 5845, so only a module's shape is asked.
// inteng's own save can write a shape's box with one axis the wrong way round: Genshd1 saved by inteng on 2026-11-16 holds module shape 958 (a
// module turned a quarter about the up axis) with x largest -5845 and x smallest 5845, while its points go from -5845 to 5845. The two numbers
// are right, only their order is swapped, and inteng and the game both read the file. So such an axis is read the right way round, here, before
// a module's points are held to its box: the box then holds the points exactly, as every module's in the game's own levels does, and the
// game's module extents and the shadow pass (which trust the box) get a box whose largest number is not below its smallest. (Added 2026-11-16
// for AVP_OpenInteng.)
int Shape_Chunk::put_box_right_way_round()
{
	int turned = 0;
	int * const largest[3] = { &shape_data_store->max.x, &shape_data_store->max.y, &shape_data_store->max.z };   // shape_data is the same store, read-only
	int * const smallest[3] = { &shape_data_store->min.x, &shape_data_store->min.y, &shape_data_store->min.z };

	for (int axis = 0; axis < 3; axis++)
	{
		if (*largest[axis] < *smallest[axis])
		{
			int const was = *largest[axis];

			*largest[axis] = *smallest[axis];
			*smallest[axis] = was;
			turned++;
		}
	}

	return turned;
}

// Says which point and axis break points_fit_box, for the level's log: the level is refused there, and before this nothing said why (2026-11-16, after
// Genshd1 saved by inteng was refused with "0 errors"). (Added 2026-11-16 for AVP_OpenInteng.)
std::string Shape_Chunk::box_refusal_line(int shape_number)
{
	char const * const axis_names[3] = { "x", "y", "z" };

	for (int i = 0; i < shape_data.num_verts; i++)
	{
		ChunkVectorInt const & point = shape_data.v_list[i];
		int const at[3] = { point.x, point.y, point.z };
		int const smallest[3] = { shape_data.min.x, shape_data.min.y, shape_data.min.z };
		int const largest[3] = { shape_data.max.x, shape_data.max.y, shape_data.max.z };

		for (int axis = 0; axis < 3; axis++)
		{
			if (at[axis] < smallest[axis] || at[axis] > largest[axis])
			{
				char line[320];

				_snprintf_s(line, sizeof(line), _TRUNCATE, "the level was refused: module shape %d has point %d with %s %d outside its box (%s smallest %d, largest %d, SHPHEAD1); "
					"a module's points must lie in its box (mishchnk.cpp points_fit_box)", shape_number, i, axis_names[axis], at[axis], axis_names[axis], smallest[axis], largest[axis]);
				return line;
			}
		}
	}

	return std::string();
}

// Shape_Chunk::points_fit_box: whether every point lies inside the box of the module that uses the shape.
bool Shape_Chunk::points_fit_box()
{
	for (int i = 0; i < shape_data.num_verts; i++)
	{
		ChunkVectorInt const & point = shape_data.v_list[i];

		if (point.x < shape_data.min.x || point.x > shape_data.max.x
			|| point.y < shape_data.min.y || point.y > shape_data.max.y
			|| point.z < shape_data.min.z || point.z > shape_data.max.z)
		{
			return false;
		}
	}

	return true;
}

// Every check on the shape, with one repair between the last two: once every other number has passed (so every number the repair reads
// is a checked one, Tao 3), a still polygon that shares an animated polygon's list gets a copy of it (give_still_polygons_their_own_lists,
// above); then the check that refused those shapes runs as it did, on what's left. A sub-shape gets no repair: one with texture animation
// is refused anyway (Shape_Sub_Shape_Chunk::post_input_processing). (Modified 2026-12-12 for the AvP port.)
bool Shape_Chunk::numbers_are_valid()
{
	if (!shape_numbers_but_texture_animation_are_valid (shape_data, this))
	{
		return false;
	}

	Shape_Header_Chunk * header = get_header();

	give_still_polygons_their_own_lists (*shape_data_store, this, header ? header->file_id_num : -1);

	return texture_animation_fits_shape (shape_data, this);
}

// Shape_Chunk::make_long_normals_one_long: after numbers_are_valid: makes each normal longer than one exactly one long, the same way, and says so in the level's log under this shape's number. Gives back how many. See make_shape_normals_one_long in chunk_shape.cpp (Tao 3, added 2026-12-02).
int Shape_Chunk::make_long_normals_one_long(int shape_number)
{
	float longest = 0.0f;
	int const made = make_shape_normals_one_long (shape_data, this, longest);

	if (made > 0)
	{
		char which[40] = { 0 };

		snprintf (which, sizeof(which) - 1, "shape %d", shape_number);
		say_normals_made_one_long (which, made, longest);
	}

	return made;
}

// Shape_Chunk::list_assoc_objs: the objects that use this shape.
List<Object_Chunk *> const & Shape_Chunk::list_assoc_objs()
{
	if (!get_header())
	{
		static List<Object_Chunk *> empty_list;
		return empty_list;
	}

	return get_header()->associated_objects_store;
}

// Shape_Chunk::assoc_with_object: one more object uses it.
BOOL Shape_Chunk::assoc_with_object (Object_Chunk *obch)
{
	return obch->assoc_with_shape(this);
}

// Shape_Chunk::deassoc_with_object: an object no longer uses it.
BOOL Shape_Chunk::deassoc_with_object (Object_Chunk *obch)
{
	return obch->deassoc_with_shape(this);
}

// The loader checks each shape at the top of the file before anything uses it (File_Chunk::post_input_processing, mishchnk.cpp), but a
// shape can sit inside another chunk too, and the steps for what's inside a shape (an animation's normals, below) use its numbers as
// they stand. So every shape checks its own numbers here, wherever it sits, as a sub-shape does (Shape_Sub_Shape_Chunk, below); one at
// the top of the file is checked twice, the same way. One whose numbers don't agree stops here, the level is refused, and its log says
// where the shape was. (Added 2026-12-05 for the AvP port.)
void Shape_Chunk::post_input_processing()
{
	if (!numbers_are_valid())
	{
		char line[200] = { 0 };

		snprintf (line, sizeof(line) - 1, "level: a shape (REBSHAPE) inside a %.8s chunk has numbers that don't agree (its points, polygons, "
			"normals or their corners), so the level is refused", parent ? parent->identifier : "(no)");
		RefuseTheLevel (this, line);
		return;
	}

	if (get_header())
		if (get_header()->flags & GENERAL_FLAG_LOCKED)
			external_lock = TRUE;

	Chunk_With_Children::post_input_processing();
}

// Shape_Chunk::destroy_auxiliary_chunks: lets go of every child chunk except the header and the lists that make the shape itself.
void Shape_Chunk::destroy_auxiliary_chunks()
{
	//split up into different blocks to stop compiler crashing when optimizations are turned on
	List<Chunk *> chlst;

	lookup_child("SHPZSPDT",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("SHPMRGDT",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("SHPMORPH",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("TEXTANIM",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("SHPPCINF",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("SHPFRAGS",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("ANIMSEQU",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("PNOTINBB",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("ANSHCEN2",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}

	lookup_child("ASALTTEX",chlst);
	while (chlst.size())
	{
		delete chlst.first_entry();
		chlst.delete_first_entry();
	}
}

// Shape_Chunk::set_lock_user: writes the user's name into its header.
void Shape_Chunk::set_lock_user (char * user)
{
	Shape_Header_Chunk * hdptr = get_header();

	if (!hdptr) return;

	strncpy (hdptr->lock_user, user,16);

	hdptr->lock_user[16] = 0;
}

// Shape_Chunk::inc_v_no: its header's version number one more.
BOOL Shape_Chunk::inc_v_no ()
{
	Shape_Header_Chunk * hdptr = get_header();

	if (!hdptr) return (FALSE);

	hdptr->version_no++;

	return (TRUE);
}

// Shape_Chunk::same_and_updated: whether another chunk is this shape, updated.
BOOL Shape_Chunk::same_and_updated(Shape_Chunk & shp)
{
	Shape_Header_Chunk * hd1ptr = get_header();

	if (!hd1ptr) return (0);

	Shape_Header_Chunk * hd2ptr = shp.get_header();

	if (!hd2ptr) return (0);

	return (hd1ptr->version_no < hd2ptr->version_no && hd1ptr->file_id_num == hd2ptr->file_id_num);
}

// Shape_Chunk::assoc_with_object_list: joins the objects of the file that use it.
BOOL Shape_Chunk::assoc_with_object_list(File_Chunk *fc)
{
	Shape_Header_Chunk * hdptr = get_header();
	Object_Chunk * ob = NULL;

	if (!hdptr) return (FALSE);

	List<Chunk *> chlst;
	fc->lookup_child("RBOBJECT",chlst);

	for (LIF<char *> n(&(hdptr->object_names_store)); !n.done(); n.next())
	{
		LIF<Chunk *> l(&chlst);
		for (; !l.done(); l.next())
		{
			ob = (Object_Chunk *)l();
			if ( !strcmp(ob->object_data.o_name, n()) )
				break;
		}
		if (!l.done())
			assoc_with_object(ob);
		else
		{
			return(FALSE);
		}
	}
	return(TRUE);
}

/////////////////////////////////////////

// Class Shape_Vertex_Chunk functions

// These can only be children of Shape_Chunks
// the shape chunks data will automatically be updated by it is created

// from buffer

// A shape, a sub-shape or an animation frame holds one list of points, and so one of each list below: a second chunk of the kind is
// kept as plain bytes and the level is refused (RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE, chunk.hpp). (Added 2026-12-06 for
// the AvP port.)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPRAWVT",Shape_Vertex_Chunk,"REBSHAPE",Shape_Chunk,0)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPRAWVT",Shape_Vertex_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,0)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPRAWVT",Shape_Vertex_Chunk,"ANIMFRAM",Anim_Shape_Frame_Chunk,0)

Shape_Vertex_Chunk::Shape_Vertex_Chunk(Shape_Chunk * parent, const char * vtdata , size_t vtsize)
: Chunk (parent, "SHPRAWVT"), vert_data (NULL),
	num_verts (vtsize / 12) // 12 bytes per vertex
{
	int i;

	parent->shape_data_store->v_list = new ChunkVectorInt[num_verts];
	parent->shape_data_store->num_verts = num_verts;

	*((ChunkVectorInt**) &vert_data) = parent->shape_data_store->v_list;

	// Each point has to be inside the level: CheckPlace, in chunk.hpp, says how far out that is, and why. The same goes for a sub-shape's
	// points and an animation frame's, below. (Added 2026-11-14 for the AvP port.)
	for (i=0;i<num_verts;i++)
	{
		parent->shape_data_store->v_list[i] = *((ChunkVectorInt *) vtdata );
		CheckPlace(parent->shape_data_store->v_list[i]);
		vtdata+=sizeof(ChunkVectorInt);
	}
}


// Shape_Vertex_Chunk::Shape_Vertex_Chunk: the same as the one above, for a sub-shape: reads its points, 12 bytes each, each held inside the level.
Shape_Vertex_Chunk::Shape_Vertex_Chunk(Shape_Sub_Shape_Chunk * parent, const char * vtdata , size_t vtsize)
: Chunk (parent, "SHPRAWVT"), vert_data (NULL),
	num_verts (vtsize / 12) // 12 bytes per vertex
{
	int i;

	parent->shape_data_store->v_list = new ChunkVectorInt[num_verts];
	parent->shape_data_store->num_verts = num_verts;

	*((ChunkVectorInt**) &vert_data) = parent->shape_data_store->v_list;

	for (i=0;i<num_verts;i++)
	{
		parent->shape_data_store->v_list[i] = *((ChunkVectorInt *) vtdata );
		CheckPlace(parent->shape_data_store->v_list[i]);
		vtdata+=sizeof(ChunkVectorInt);
	}
}


// Shape_Vertex_Chunk::Shape_Vertex_Chunk: the same, for an animation frame: the points are the chunk's own until the animation takes them for the frame.
Shape_Vertex_Chunk::Shape_Vertex_Chunk(Anim_Shape_Frame_Chunk * parent, const char * vtdata , size_t vtsize)
: Chunk (parent, "SHPRAWVT"), vert_data (NULL),
	num_verts (vtsize / 12) // 12 bytes per vertex
{
	int i;

	ChunkVectorInt* v_list = new ChunkVectorInt[num_verts];
	*(ChunkVectorInt**)&vert_data=v_list;
	owns_points = true; // until the animation takes it for the frame (added 2026-12-06 for the AvP port)

	for (i=0;i<num_verts;i++)
	{
		v_list[i] = *((ChunkVectorInt *) vtdata );
		CheckPlace(v_list[i]);
		vtdata+=sizeof(ChunkVectorInt);
	}
}

// A frame's list of points the animation never took is given back here (owns_points, chunk_shape.hpp). (Added 2026-12-06 for the
// AvP port.)
Shape_Vertex_Chunk::~Shape_Vertex_Chunk()
{
	if (owns_points)
	{
		delete[] vert_data;
	}
}

// Shape_Vertex_Chunk::output_chunk: writes it to a file.
BOOL Shape_Vertex_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Shape_Vertex_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Vertex_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	for (int i=0;i<num_verts;i++)
	{
		*(ChunkVectorInt *) data_start  = vert_data[i];
		data_start+=sizeof(ChunkVectorInt);
	}
}

/////////////////////////////////////////

// Class Shape_Vertex_Normal_Chunk functions

// These can only be children of Shape_Chunks
// the shape chunks data will automatically be updated by it is created
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPVNORM",Shape_Vertex_Normal_Chunk,"REBSHAPE",Shape_Chunk,0)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPVNORM",Shape_Vertex_Normal_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,0)

// from buffer
Shape_Vertex_Normal_Chunk::Shape_Vertex_Normal_Chunk(Shape_Chunk * parent, const char * vtdata , size_t vtsize)
: Chunk (parent, "SHPVNORM"), vert_norm_data (NULL),
	num_verts (vtsize / sizeof(ChunkVectorInt)) 
{
	int i;

	parent->shape_data_store->v_normal_list = new ChunkVectorFloat[num_verts];
	*((ChunkVectorFloat**) &vert_norm_data) = parent->shape_data_store->v_normal_list;
	
	for (i=0;i<num_verts;i++)
	{
		parent->shape_data_store->v_normal_list[i] = *((ChunkVectorFloat *) vtdata);
		vtdata+=sizeof(ChunkVectorFloat);
	}
}

// Shape_Vertex_Normal_Chunk::Shape_Vertex_Normal_Chunk: the same as the one above, for a sub-shape: reads its point normals, 12 bytes each.
Shape_Vertex_Normal_Chunk::Shape_Vertex_Normal_Chunk(Shape_Sub_Shape_Chunk * parent, const char * vtdata , size_t vtsize)
: Chunk (parent, "SHPVNORM"), vert_norm_data (NULL),
	num_verts (vtsize / sizeof(ChunkVectorInt)) 
{
	int i;

	parent->shape_data_store->v_normal_list = new ChunkVectorFloat[num_verts];
	*((ChunkVectorFloat**) &vert_norm_data) = parent->shape_data_store->v_normal_list;
	
	for (i=0;i<num_verts;i++)
	{
		parent->shape_data_store->v_normal_list[i] = *((ChunkVectorFloat *) vtdata );
		vtdata+=sizeof(ChunkVectorFloat);
	}
}

// Shape_Vertex_Normal_Chunk::output_chunk: writes it to a file.
BOOL Shape_Vertex_Normal_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Shape_Vertex_Normal_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Vertex_Normal_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	for (int i=0;i<num_verts;i++)
	{
		*((ChunkVectorFloat *) data_start ) = vert_norm_data[i];
		data_start+=sizeof(ChunkVectorFloat);
	}
}
/////////////////////////////////////////

// Class Shape_Polygon_Normal_Chunk functions

// These can only be children of Shape_Chunks
// the shape chunks data will automatically be updated by it is created
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPPNORM",Shape_Polygon_Normal_Chunk,"REBSHAPE",Shape_Chunk,0)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPPNORM",Shape_Polygon_Normal_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,0)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPPNORM",Shape_Polygon_Normal_Chunk,"ANIMFRAM",Anim_Shape_Frame_Chunk,0)

// from buffer
Shape_Polygon_Normal_Chunk::Shape_Polygon_Normal_Chunk(Shape_Chunk * parent, const char * pndata , size_t pnsize)
: Chunk (parent, "SHPPNORM"), poly_norm_data (NULL),
	num_polys (pnsize / sizeof(ChunkVectorFloat)) 
{
	int i;

	parent->shape_data_store->p_normal_list = new ChunkVectorFloat[num_polys];
	*((ChunkVectorFloat**) &poly_norm_data) = parent->shape_data_store->p_normal_list;

	for (i=0;i<num_polys;i++)
	{
		parent->shape_data_store->p_normal_list[i] = *((ChunkVectorFloat *) pndata);
		pndata+=sizeof(ChunkVectorFloat);
	}
}

// Shape_Polygon_Normal_Chunk::Shape_Polygon_Normal_Chunk: the same as the one above, for a sub-shape: reads its polygon normals, 12 bytes each.
Shape_Polygon_Normal_Chunk::Shape_Polygon_Normal_Chunk(Shape_Sub_Shape_Chunk * parent, const char * pndata , size_t pnsize)
: Chunk (parent, "SHPPNORM"), poly_norm_data (NULL),
	num_polys (pnsize / sizeof(ChunkVectorFloat)) 
{
	int i;

	parent->shape_data_store->p_normal_list = new ChunkVectorFloat[num_polys];
	*((ChunkVectorFloat**) &poly_norm_data) = parent->shape_data_store->p_normal_list;

	for (i=0;i<num_polys;i++)
	{
		parent->shape_data_store->p_normal_list[i] = *((ChunkVectorFloat *) pndata  );
		pndata+=sizeof(ChunkVectorFloat);
	}
}

// Shape_Polygon_Normal_Chunk::Shape_Polygon_Normal_Chunk: the same, for an animation frame: the normals are the chunk's own until the animation takes them for the frame, and they are checked by the shape's own rule.
Shape_Polygon_Normal_Chunk::Shape_Polygon_Normal_Chunk(Anim_Shape_Frame_Chunk * parent, const char * pndata , size_t pnsize)
: Chunk (parent, "SHPPNORM"), poly_norm_data (NULL),
	num_polys (pnsize / sizeof(ChunkVectorFloat)) 
{
	int i;
	
	ChunkVectorFloat* p_normal_list = new ChunkVectorFloat[num_polys];
	*((ChunkVectorFloat**) &poly_norm_data) = p_normal_list;
	owns_normals = true; // until the animation takes it for the frame (added 2026-12-06 for the AvP port)
	
	for (i=0;i<num_polys;i++)
	{
		p_normal_list[i] = *((ChunkVectorFloat *) pndata);
		pndata+=sizeof(ChunkVectorFloat);
	}

	// An animation frame's polygon normals have to be sensible numbers by the same rule as a shape's own (normals_are_valid, above),
	// as the game makes whole numbers of them too. (Added 2026-11-14 for the AvP port.) Here the list is held to its own
	// count; that the count is the shape's own number of polygons is checked once the whole file is read, in animation_matches_shape.
	if (!normals_are_valid (p_normal_list, num_polys, num_polys))
	{
		RefuseTheLevelFor(0, "an animation frame's polygon normals (SHPPNORM)", 0, "aren't real numbers no longer than one");
	}
}

// A frame's list of polygon normals the animation never took is given back here (owns_normals, chunk_shape.hpp). (Added 2026-12-06
// for the AvP port.)
Shape_Polygon_Normal_Chunk::~Shape_Polygon_Normal_Chunk()
{
	if (owns_normals)
	{
		delete[] poly_norm_data;
	}
}

// Shape_Polygon_Normal_Chunk::output_chunk: writes it to a file.
BOOL Shape_Polygon_Normal_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Shape_Polygon_Normal_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Polygon_Normal_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	for (int i=0;i<num_polys;i++)
	{
		*(ChunkVectorFloat *) data_start  = poly_norm_data[i];
		data_start+=sizeof(ChunkVectorFloat);
	}
}

/////////////////////////////////////////

// Class Shape_Polygon_Chunk functions

// These can only be children of Shape_Chunks
// the shape chunks data will automatically be updated by it is created

// The reader of SHPPOLYS chunks, Shape_Polygon_Chunk, inside a REBSHAPE chunk or a SUBSHAPE chunk (the line after it): one at most in each. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPPOLYS",Shape_Polygon_Chunk,"REBSHAPE",Shape_Chunk,0)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPPOLYS",Shape_Polygon_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,0)

// Reads one polygon from a level file. Each takes 36 bytes: four numbers, then five places for its corners, which end
// with a -1. vert_ind holds 4 corners, so the reading stops there, whatever the file says: going by the -1 alone, a
// polygon that left it out would be written past the end of vert_ind. A polygon with no -1 can't be real, so the level
// is refused. Nor can one with fewer than 3 corners: the code that draws a polygon counts down its corners and stops at
// the last, so with none it would never stop. Every one of the 952940 polygons in the game's own levels has 3 or 4 corners
// and its -1.
static void read_polygon (ChunkPoly & poly, const char * record)
{
	int const * const corners = (int const *) (record + 16);
	int const most_corners = sizeof(poly.vert_ind) / sizeof(poly.vert_ind[0]);
	int const fewest_corners = 3;

	poly.engine_type = *((int *) record);
	poly.normal_index = *((int *) (record + 4));
	poly.flags = *((int *) (record + 8));
	poly.colour = *((int *) (record + 12));

	poly.num_verts = 0;

	while (poly.num_verts < most_corners && corners[poly.num_verts] != -1)
	{
		poly.vert_ind[poly.num_verts] = corners[poly.num_verts];
		poly.num_verts++;
	}

	if (poly.num_verts < fewest_corners || corners[poly.num_verts] != -1)
	{
		RefuseTheLevelFor(0, "a polygon", record, "has fewer than 3 corners, or more than its list holds");
	}

	// The loader sets this flag itself on a polygon with texture animation (iflag_txanim), and the game then reads the polygon's list of texture coordinates
	// as a table of pointers. From a file, it would turn numbers in the file into pointers. None of the 952,940 polygons in the game's own levels has it.
	int const flag_only_the_loader_sets = 0x40000000;

	if (poly.flags & flag_only_the_loader_sets)
	{
		RefuseTheLevelFor(0, "a polygon", record, "has a flag only the loader sets");
	}
}

// from buffer
Shape_Polygon_Chunk::Shape_Polygon_Chunk (Shape_Chunk * parent, const char * pdata, size_t psize)
: Chunk (parent, "SHPPOLYS"),
	poly_data (parent->shape_data_store->poly_list), num_polys (psize / 36) // 9 * 4 bytes per polygon
{
	int i;

	parent->shape_data_store->poly_list = new ChunkPoly [num_polys];
	parent->shape_data_store->num_polys = num_polys;

	*((ChunkPoly **) &poly_data) = parent->shape_data_store->poly_list;

	for (i=0; i<num_polys; i++)
	{
		read_polygon (parent->shape_data_store->poly_list[i], pdata + (36*i));
	}
}

// Shape_Polygon_Chunk::Shape_Polygon_Chunk: the same as the one above, for a sub-shape: reads its polygons, 36 bytes each (read_polygon).
Shape_Polygon_Chunk::Shape_Polygon_Chunk (Shape_Sub_Shape_Chunk * parent, const char * pdata, size_t psize)
: Chunk (parent, "SHPPOLYS"),
	poly_data (parent->shape_data_store->poly_list), num_polys (psize / 36) // 9 * 4 bytes per polygon
{
	int i;

	parent->shape_data_store->poly_list = new ChunkPoly [num_polys];
	parent->shape_data_store->num_polys = num_polys;

	*((ChunkPoly **) &poly_data) = parent->shape_data_store->poly_list;

	for (i=0; i<num_polys; i++)
	{
		read_polygon (parent->shape_data_store->poly_list[i], pdata + (36*i));
	}
}

// Shape_Polygon_Chunk::output_chunk: writes it to a file.
BOOL Shape_Polygon_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Shape_Polygon_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Polygon_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	int j;
	for (int i=0;i<num_polys;i++) {
		*((int *) (data_start + i*36)) = poly_data[i].engine_type;
		*((int *) (data_start + i*36 + 4)) = poly_data[i].normal_index;
		*((int *) (data_start + i*36 + 8)) = poly_data[i].flags;
		*((int *) (data_start + i*36 + 12)) = poly_data[i].colour;
		for (j = 0; j<poly_data[i].num_verts; j++)
			*((int *) (data_start + i*36 + 16 + j*4)) = poly_data[i].vert_ind[j];
		for (; j<5; j++)
			*((int *) (data_start + i*36 + 16 + j*4)) = -1;
	}
}
/////////////////////////////////////////
//Class Shape_Centre_Chunk :

// This constructor writes into its parent's shape, so it can only be made under a shape. All 28193 of these in the game's own levels are.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("SHPCENTR",Shape_Centre_Chunk,"REBSHAPE",Shape_Chunk,16)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("SHPCENTR",Shape_Centre_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,16)

Shape_Centre_Chunk::Shape_Centre_Chunk(Chunk_With_Children* parent,const char* data, size_t datasize)
:Chunk (parent,"SHPCENTR")
{
	// Its place and radius take 16 bytes, and the registrations above refuse fewer. Bytes after them are never read. A file can hold
	// them, so they stop nothing, not even a Debug build: an assert is for a mistake in the code, never for what a file holds. All 29,363
	// of these in the game's own files are 16 bytes.

	//find parent's chunkshape
	ChunkShape* cs=0;
	if(!strcmp(parent->identifier,"REBSHAPE"))
	{
		cs=((Shape_Chunk*)parent)->shape_data_store;
	}
	else if(!strcmp(parent->identifier,"SUBSHAPE"))
	{
		cs=((Shape_Sub_Shape_Chunk*)parent)->shape_data_store;
	}
	assert(cs);

	//fill in the appropriate entries
	cs->centre=*(ChunkVectorInt*)data;
	CheckPlace(cs->centre);
	data+=sizeof(ChunkVectorInt);
	
	cs->radius_about_centre=*(float*)data;
	CheckRadius(cs->radius_about_centre);
}

// Shape_Centre_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Centre_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	//find parent's chunkshape
	ChunkShape* cs=0;
	if(!strcmp(parent->identifier,"REBSHAPE"))
	{
		cs=((Shape_Chunk*)parent)->shape_data_store;
	}
	else if(!strcmp(parent->identifier,"SUBSHAPE"))
	{
		cs=((Shape_Sub_Shape_Chunk*)parent)->shape_data_store;
	}
	assert(cs);

	*(ChunkVectorInt*)data_start=cs->centre;
	data_start+=sizeof(ChunkVectorInt);

	// The radius about the centre, the number the reader above puts in radius_about_centre. The original wrote the shape's radius about
	// its origin here (cs->radius, the header's), as the tools did (inteng's writer FUN_00511570 at 0x511655), so every save changed the
	// chunk; the game never reads this number
	*(float*)data_start=cs->radius_about_centre;
}


/////////////////////////////////////////

// Class Shape_UV_Coord_Chunk functions

// These can only be children of Shape_Chunks
// the shape chunks data will automatically be updated by it is created
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPUVCRD",Shape_UV_Coord_Chunk,"REBSHAPE",Shape_Chunk,0)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPUVCRD",Shape_UV_Coord_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,0)

// How many lists of texture coordinates a chunk says it holds, which sizes the list the game makes. Each list takes at least 4
// bytes, so a count that couldn't fit in the chunk can't be real, and the level is refused. Turned into an unsigned number, a
// negative count becomes a huge one, so the same test refuses those too. shape is the shape the lists are for. (Modified 2026-12-06
// for the AvP port: what the lists take is counted against what one level may set aside.)
static int count_uv_lists (Chunk_With_Children * shape, const char * uvdata, size_t uvsize)
{
	size_t const count_bytes = sizeof(int);
	size_t const smallest_list = sizeof(int);

	if (uvsize < count_bytes)
	{
		RefuseTheLevelFor(0, "a shape's texture corners (SHPUVCRD)", uvdata, "are smaller than their count");
		return 0;
	}

	int const count = *((int *) uvdata);

	if ((size_t) count > (uvsize - count_bytes) / smallest_list)
	{
		RefuseTheLevelFor(0, "a shape's count of texture corner lists (SHPUVCRD)", uvdata, "is more than its chunk holds");
		return 0;
	}

	// A list takes 36 bytes in memory however few corners it has in the file, so what they all take is counted against what one level
	// may set aside (SetAsideForTheLevel, chunk.hpp). If it's more than the level has left, the level is refused, and the shape has no
	// lists.
	if (!SetAsideForTheLevel (shape, (long long) count * (long long) sizeof(ChunkUV_List), "a SHPUVCRD chunk's lists of texture coordinates"))
	{
		return 0;
	}

	return count;
}

// Reads the lists of texture coordinates from a level file. Each is a number of corners, then two numbers for each corner.
// A list has 4 places, as a polygon has 4 corners at most, so going by the file's number alone, a list with more would be written
// past the end of its places. Everything the file says a list holds has to be inside the chunk, and a number of corners below 0 can't
// mean anything, so either refuses the level. A list with more than 4 keeps its first 4, the corners a polygon can use, and the rest
// is stepped past, so the next list is read from its own place; the level loads, and the log says so (the loading rule,
// chunk.hpp; one community map has a list of 7). All
// 951735 lists in the game's own levels have 3 or 4 corners or none, and all 30671 chunks hold exactly what they say.
// How far either way a texture corner's u or v may be, in texels: 2^24 (the bounds trace, 2026-11-14). The game makes a whole number of
// each once, as it builds the shape (copy_to_shapeheader, chunk_load.cpp), and after that only copies it, and adds to it and multiplies
// it as a fraction as it draws (d3d_render.cpp, texel_centre.h). 2^24 is exact as a float, is the static level's own bound
// (static_level.cpp, kMostTextureCoordinate), and holds the widest tiling value real maps use (2,673,928) six times over. An animated
// polygon takes its corners from its animation's frames instead, which have their own, narrower bound (texture_animation.h). Written
// as the number itself: (float)INT_MAX would round up to 2^31, which a whole number can't hold.
static float const FurthestTexel = 16777216.0f;

// Reads a chunk's lists of texture corners into lists, count of them: each list's number of corners, which has to fit inside the chunk, keeps at most 4, and each corner's u and v are held within FurthestTexel.
static void read_uv_lists (ChunkUV_List * lists, int count, const char * uvdata, size_t uvsize)
{
	size_t const most_corners = sizeof(lists[0].vert) / sizeof(lists[0].vert[0]);
	const char * const end = uvdata + uvsize;

	// a list that's never reached stays empty
	for (int i = 0; i < count; i++)
	{
		lists[i].num_verts = 0;
	}

	// Step past the count. With no lists there is nothing after it to read, and the chunk may end right here.
	if (count)
	{
		uvdata += sizeof(int);
	}

	for (int i = 0; i < count; i++)
	{
		if ((size_t) (end - uvdata) < sizeof(int))
		{
			RefuseTheLevelFor(0, "a shape's list of texture corners (SHPUVCRD)", uvdata, "runs past the end of its chunk");
			return;
		}

		int const corners = *((int *) uvdata);
		const char * const corners_at = uvdata;
		uvdata += sizeof(int);

		// Every corner the file says is there has to be inside the chunk. The room left is divided by a corner's size, rather than the
		// corners multiplied by it, so a huge number can't wrap round.
		if (corners < 0 || (size_t) (end - uvdata) / sizeof(ChunkUV) < (size_t) corners)
		{
			RefuseTheLevelFor(0, "a shape's list of texture corners (SHPUVCRD)", corners_at, "gives more corners than its chunk holds");
			return;
		}

		int const kept = (size_t) corners > most_corners ? (int) most_corners : corners;

		if (kept != corners)
		{
			ReportFixedValue("a texture list's number of corners (a polygon has 4 at most)", corners_at, corners, kept);
		}

		lists[i].num_verts = kept;

		for (int j = 0; j < kept; j++)
		{
			const char * const corner_at = uvdata;
			lists[i].vert[j] = *((ChunkUV *) uvdata);
			uvdata += sizeof(ChunkUV);

			// A corner's place on its picture, u and v, in texels, has to be a real number within FurthestTexel either way. One that's not
			// is put where it's safe, before anything uses it, and the level loads, with the log saying so (the loading
			// rule, chunk.hpp): NaN, which points no way at all,
			// becomes 0, and endless, or past the bound, the bound by its sign. Whether it's a real number is told from its bits
			// (FixRealNumberWithin, chunk.hpp). The furthest in the game's own levels is 4,715. (Added 2026-11-14.)
			FixRealNumberWithin(lists[i].vert[j].u, FurthestTexel, corner_at + offsetof(ChunkUV, u), "a texture corner's u");
			FixRealNumberWithin(lists[i].vert[j].v, FurthestTexel, corner_at + offsetof(ChunkUV, v), "a texture corner's v");
		}

		// The corners past the 4 kept: inside the chunk, as checked above, and never read
		uvdata += (size_t) (corners - kept) * sizeof(ChunkUV);
	}
}

// from buffer
Shape_UV_Coord_Chunk::Shape_UV_Coord_Chunk (Shape_Chunk * parent, const char * uvdata, size_t uvsize)
: Chunk (parent, "SHPUVCRD"),
uv_data (NULL), num_uvs (count_uv_lists (parent, uvdata, uvsize))
{
	parent->shape_data_store->uv_list = num_uvs ? new ChunkUV_List[num_uvs] : 0;
	*((ChunkUV_List**) &uv_data) = parent->shape_data_store->uv_list;

	parent->shape_data_store->num_uvs = num_uvs;

	read_uv_lists (parent->shape_data_store->uv_list, num_uvs, uvdata, uvsize);
}

// Shape_UV_Coord_Chunk::Shape_UV_Coord_Chunk: the same as the one above, for a sub-shape.
Shape_UV_Coord_Chunk::Shape_UV_Coord_Chunk (Shape_Sub_Shape_Chunk * parent, const char * uvdata, size_t uvsize)
: Chunk (parent, "SHPUVCRD"),
uv_data (NULL), num_uvs (count_uv_lists (parent, uvdata, uvsize))
{
	parent->shape_data_store->uv_list = num_uvs ? new ChunkUV_List[num_uvs] : 0;
	*((ChunkUV_List**) &uv_data) = parent->shape_data_store->uv_list;

	parent->shape_data_store->num_uvs = num_uvs;

	read_uv_lists (parent->shape_data_store->uv_list, num_uvs, uvdata, uvsize);
}

// Shape_UV_Coord_Chunk::output_chunk: writes it to a file.
BOOL Shape_UV_Coord_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Shape_UV_Coord_Chunk::fill_data_block: writes its bytes into a block.
void Shape_UV_Coord_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = num_uvs;

	data_start += 4;

	for (int i=0;i<num_uvs;i++)
	{
		*((int *)data_start) = uv_data[i].num_verts;
		data_start += 4;
		for (int j = 0; j< uv_data[i].num_verts; j++)
		{
			*((ChunkUV *) data_start) = uv_data[i].vert[j];
			data_start += sizeof(ChunkUV);
		}
	}
}

// Shape_UV_Coord_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Shape_UV_Coord_Chunk::size_chunk ()
{
	chunk_size = 12 + 4;
	for (int i=0; i<num_uvs; i++) 
		chunk_size += (4+(sizeof(ChunkUV)*uv_data[i].num_verts));

	return chunk_size;
}

/////////////////////////////////////////

// Class Shape_Texture_Filenames_Chunk functions

// These can only be children of Shape_Chunks
// the shape chunks data will automatically be updated by it is created

// The reader of SHPTEXFN chunks, Shape_Texture_Filenames_Chunk, inside a REBSHAPE chunk or a SUBSHAPE chunk (the line after it): one at most in each, holding at least 4 bytes. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPTEXFN",Shape_Texture_Filenames_Chunk,"REBSHAPE",Shape_Chunk,4)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE("SHPTEXFN",Shape_Texture_Filenames_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,4)

// What the memory system keeps with every block of memory it hands out, as counted for a texture name: each name, however short, is a
// block of its own (SetAsideForTheLevel, chunk.hpp). (Added 2026-12-06 for the AvP port.)
static long long const texture_name_block_bytes = 16;

// How many texture names a SHPTEXFN chunk says it holds. Each takes at least the 1 byte of the zero that ends it, so a count that
// couldn't fit in the chunk can't be real, and the level is refused. The shape's list of them is counted against what one level may set
// aside (SetAsideForTheLevel, chunk.hpp), and if it's more than the level has left, the level is refused too. Either way this gives
// back 0, so the shape has no names. shape is the shape they're for. (Added 2026-12-06 for the AvP port.)
static int count_texture_names (Chunk_With_Children * shape, const char * tfndata, size_t tfnsize)
{
	int const count = CountIfItFits (*((int *) tfndata), 1, BytesLeftAfter (tfnsize, sizeof(int)));

	if (!SetAsideForTheLevel (shape, (long long) count * (long long) sizeof(char *), "a SHPTEXFN chunk's texture names"))
	{
		return 0;
	}

	return count;
}

// from buffer
Shape_Texture_Filenames_Chunk::Shape_Texture_Filenames_Chunk (Shape_Chunk * parent, const char * tfndata, size_t tfnsize)
: Chunk (parent, "SHPTEXFN"),
tex_fns (), num_tex_fns (count_texture_names (parent, tfndata, tfnsize))
{
	int i;
	char const * const start = tfndata;

	// the () makes every place start empty: if the list stops early, the ones it didn't reach are still freed
	parent->shape_data_store->texture_fns = new char * [num_tex_fns] ();
	*((char***) &tex_fns) = parent->shape_data_store->texture_fns;

	parent->shape_data_store->num_texfiles = num_tex_fns;

	tfndata += 4;

	for (i=0; i<num_tex_fns; i++)
	{
		// A name can take more than the one byte the count was measured with. The shape then only counts the names it really has, because a copy of it
		// reads every name it counts.
		if ((size_t)(tfndata - start) + 1 > tfnsize)
		{
			RefuseTheLevelFor(0, "a shape's texture name (SHPTEXFN)", tfndata, "runs past the end of its chunk");
			parent->shape_data_store->num_texfiles = i;
			break;
		}

		// Each name is a block of memory of its own, so it's counted against what one level may set aside before it's made: its letters,
		// its ending zero, and what the memory system keeps with the block (count_texture_names, above). If the level has no room left,
		// it's refused, and the shape only counts the names it has. (Added 2026-12-06 for the AvP port.)
		int const letters = NameLengthInChunk(tfndata, tfnsize - (size_t)(tfndata - start));

		if (!SetAsideForTheLevel(parent, (letters < 0 ? 0 : letters) + 1 + texture_name_block_bytes, "a SHPTEXFN chunk's texture names"))
		{
			parent->shape_data_store->num_texfiles = i;
			break;
		}

		size_t length = 0;
		parent->shape_data_store->texture_fns[i] = CopyNameFromChunk(start, tfnsize, tfndata, &length);
		tfndata += length + 1;
	}
}

// Shape_Texture_Filenames_Chunk::Shape_Texture_Filenames_Chunk: the same as the one above, for a sub-shape.
Shape_Texture_Filenames_Chunk::Shape_Texture_Filenames_Chunk (Shape_Sub_Shape_Chunk * parent, const char * tfndata, size_t tfnsize)
: Chunk (parent, "SHPTEXFN"),
tex_fns (), num_tex_fns (count_texture_names (parent, tfndata, tfnsize))
{
	int i;
	char const * const start = tfndata;

	// the () makes every place start empty: if the list stops early, the ones it didn't reach are still freed
	parent->shape_data_store->texture_fns = new char * [num_tex_fns] ();
	*((char***) &tex_fns) = parent->shape_data_store->texture_fns;

	parent->shape_data_store->num_texfiles = num_tex_fns;

	tfndata += 4;

	for (i=0; i<num_tex_fns; i++)
	{
		// A name can take more than the one byte the count was measured with. The shape then only counts the names it really has, because a copy of it
		// reads every name it counts.
		if ((size_t)(tfndata - start) + 1 > tfnsize)
		{
			RefuseTheLevelFor(0, "a shape's texture name (SHPTEXFN)", tfndata, "runs past the end of its chunk");
			parent->shape_data_store->num_texfiles = i;
			break;
		}

		// Each name is a block of memory of its own, so it's counted against what one level may set aside before it's made: its letters,
		// its ending zero, and what the memory system keeps with the block (count_texture_names, above). If the level has no room left,
		// it's refused, and the shape only counts the names it has. (Added 2026-12-06 for the AvP port.)
		int const letters = NameLengthInChunk(tfndata, tfnsize - (size_t)(tfndata - start));

		if (!SetAsideForTheLevel(parent, (letters < 0 ? 0 : letters) + 1 + texture_name_block_bytes, "a SHPTEXFN chunk's texture names"))
		{
			parent->shape_data_store->num_texfiles = i;
			break;
		}

		size_t length = 0;
		parent->shape_data_store->texture_fns[i] = CopyNameFromChunk(start, tfnsize, tfndata, &length);
		tfndata += length + 1;
	}
}

// Shape_Texture_Filenames_Chunk::output_chunk: writes it to a file.
BOOL Shape_Texture_Filenames_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}


// Shape_Texture_Filenames_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Texture_Filenames_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = num_tex_fns;

	data_start += 4;

	for (int i=0;i<num_tex_fns;i++) {
		sprintf(data_start, "%s", tex_fns[i]);
		data_start += (strlen (tex_fns[i]) + 1);
	}
}

// Shape_Texture_Filenames_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Shape_Texture_Filenames_Chunk::size_chunk()
{
	chunk_size = 16;

	for (int i=0;i<num_tex_fns;i++)
		chunk_size += (strlen (tex_fns[i]) + 1);

	chunk_size += (4-chunk_size%4)%4;

	return chunk_size;
}


/////////////////////////////////////////

// Class Shape_Header_Chunk functions

// These can only be children of Shape_Chunks
// the shape chunks data will automatically be updated by it is created
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("SHPHEAD1",Shape_Header_Chunk,"REBSHAPE",Shape_Chunk,64)


Shape_Header_Chunk::Shape_Header_Chunk (Shape_Chunk * parent, const char * hdata, size_t hsize)
	: Chunk (parent, "SHPHEAD1"),
	shape_data (parent->shape_data_store)
{
	char const * const start = hdata;
	int num_as_obj;

	flags = *((int *) hdata);

	strncpy (lock_user, (hdata + 4), 16);
	lock_user[16] = '\0';
	hdata+=20;

	file_id_num = *((int *) hdata );
	hdata+=4;

	parent->shape_data_store->num_verts = *((int *) hdata );
	hdata+=4;
	parent->shape_data_store->num_polys = *((int *) hdata );
	hdata+=4;

	parent->shape_data_store->radius = *((float *) hdata);
	CheckRadius(parent->shape_data_store->radius);
	hdata+=4;
	
	parent->shape_data_store->max.x = *((int *) hdata);
	hdata+=4;
	parent->shape_data_store->min.x = *((int *) hdata);
	hdata+=4;

	parent->shape_data_store->max.y = *((int *) hdata);
	hdata+=4;
	parent->shape_data_store->min.y = *((int *) hdata);
	hdata+=4;

	parent->shape_data_store->max.z = *((int *) hdata);
	hdata+=4;
	parent->shape_data_store->min.z = *((int *) hdata);
	hdata+=4;

	// The shape's box has to be inside the level, as its points do (CheckPlace, in chunk.hpp). (Added 2026-11-14 for the AvP port.)
	CheckPlace(parent->shape_data_store->max);
	CheckPlace(parent->shape_data_store->min);

	version_no = *((int *) hdata);
	hdata+=4;

	num_as_obj = ReadListCount (start, hdata, hsize, 1);

	char * obj_store;

	for (int i = 0; i< num_as_obj; i++)
	{
		// a name can take more than the one byte the count was measured with
		if ((size_t)(hdata - start) + 1 > hsize)
		{
			RefuseTheLevelFor(0, "a name in a shape's header (SHPHEAD1)", hdata, "runs past the end of its chunk");
			break;
		}

		size_t length = 0;
		obj_store = CopyNameFromChunk(start, hsize, hdata, &length);
		object_names_store.add_entry(obj_store);
		hdata += length + 1;
	}
}

// Shape_Header_Chunk::~Shape_Header_Chunk: lets what it holds go.
Shape_Header_Chunk::~Shape_Header_Chunk()
{
	for (LIF<char *> aon(&object_names_store);
			!aon.done(); aon.next() )
		delete[] aon();
}

// Shape_Header_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Shape_Header_Chunk::size_chunk()
{
	size_t length = 80;

	for (LIF<char *> aon(&object_names_store);
			!aon.done(); aon.next() )
		length += (strlen (aon()) + 1);

	length += (4-length%4)%4;

	chunk_size = length;

	return length;
}

// Shape_Header_Chunk::output_chunk: writes it to a file.
BOOL Shape_Header_Chunk::output_chunk(HANDLE & hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Shape_Header_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Header_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = flags;
	strncpy ((data_start + 4), lock_user, 16);
	*((int *) (data_start+20)) = file_id_num;
	data_start+=24;

	*((int *) data_start) = shape_data->num_verts;
	data_start+=4;
	*((int *) data_start) = shape_data->num_polys;
	data_start+=4;

	*((float *) data_start) = shape_data->radius;
	data_start+=4;

	*((int *) data_start) = shape_data->max.x;
	data_start+=4;
	*((int *) data_start) = shape_data->min.x;
	data_start+=4;

	*((int *) data_start) = shape_data->max.y;
	data_start+=4;
	*((int *) data_start) = shape_data->min.y;
	data_start+=4;

	*((int *) data_start) = shape_data->max.z;
	data_start+=4;
	*((int *) data_start) = shape_data->min.z;
	data_start+=4;

	*((int *) data_start) = version_no;
	data_start+=4;

	*((int *) data_start) = object_names_store.size();
	data_start+=4;

	for (LIF<char *> ons(&object_names_store); !ons.done(); ons.next())
	{
		memcpy (data_start, ons(), strlen(ons()) + 1);
		data_start += (strlen(ons())+1);
	}
}


// Shape_Header_Chunk::prepare_for_output: gets ready to be written.
void Shape_Header_Chunk::prepare_for_output()
{
// this will also set the object chunks numbers as well,
// so that it is done in the right order

	char * str;

	// A new shape is numbered one past the level's highest (Shape_Chunk::max_id), never past Max_File_Id_Num: there, it's left
	// unnumbered, the log says so, and a level saved with it is refused as it's read, saying which shape. So the number never
	// goes past the largest an int holds. (Added 2026-12-12 for the AvP port.)
	if (file_id_num == -1)
	{
		if (Shape_Chunk::max_id < Max_File_Id_Num)
		{
			file_id_num = ++(Shape_Chunk::max_id);
		}
		else
		{
			LogErrorStringC ("level: a new shape is left unnumbered: the level's highest shape number is already the most a shape can have");
		}
	}

	while (object_names_store.size()) 
	{
		delete[] object_names_store.first_entry();
		object_names_store.delete_first_entry();
	}

	for (LIF<Object_Chunk *> aosl(&associated_objects_store);
		!aosl.done(); aosl.next())
	{
		if (aosl()->get_header())
			aosl()->get_header()->shape_id_no = file_id_num;

		size_t const name_size = strlen(aosl()->object_data.o_name) + 1;
		str = new char [name_size];
		memcpy(str, aosl()->object_data.o_name, name_size);
		object_names_store.add_entry(str);
	}

	Shape_Chunk::max_id = max(Shape_Chunk::max_id, file_id_num);

// this should always be the last thing

	version_no ++;
}



/////////////////////////////////////////

// Class Shape_Merge_Data_Chunk functions

// The reader of SHPMRGDT chunks, Shape_Merge_Data_Chunk, inside a REBSHAPE chunk or a SUBSHAPE chunk (the line after it).
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("SHPMRGDT",Shape_Merge_Data_Chunk,"REBSHAPE",Shape_Chunk)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("SHPMRGDT",Shape_Merge_Data_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk)

Shape_Merge_Data_Chunk::Shape_Merge_Data_Chunk(Shape_Chunk * parent, int * m_dt, int n_ps)
: Chunk (parent, "SHPMRGDT"), num_polys (n_ps)
{
	merge_data = new int [n_ps];
	for (int i=0; i<n_ps; i++)
	{
		merge_data[i] = m_dt[i];
	}
}

// Shape_Merge_Data_Chunk::Shape_Merge_Data_Chunk: the same, for a sub-shape: a copy of n_ps numbers.
Shape_Merge_Data_Chunk::Shape_Merge_Data_Chunk(Shape_Sub_Shape_Chunk * parent, int * m_dt, int n_ps)
: Chunk (parent, "SHPMRGDT"), num_polys (n_ps)
{
	merge_data = new int [n_ps];
	for (int i=0; i<n_ps; i++)
	{
		merge_data[i] = m_dt[i];
	}
}


// Shape_Merge_Data_Chunk::Shape_Merge_Data_Chunk: reads a shape's merge data from its bytes in the file: one number of 4 bytes for each polygon.
Shape_Merge_Data_Chunk::Shape_Merge_Data_Chunk (Shape_Chunk * parent, const char *md, size_t ms)
: Chunk (parent, "SHPMRGDT"), num_polys (ms/4)
{
	merge_data = new int [num_polys];
	for (int i=0; i<num_polys; i++)
	{
		merge_data[i] = *((int *)(md+4*i));
	}
}

// Shape_Merge_Data_Chunk::Shape_Merge_Data_Chunk: the same, for a sub-shape.
Shape_Merge_Data_Chunk::Shape_Merge_Data_Chunk (Shape_Sub_Shape_Chunk * parent, const char *md, size_t ms)
: Chunk (parent, "SHPMRGDT"), num_polys (ms/4)
{
	merge_data = new int [num_polys];
	for (int i=0; i<num_polys; i++)
	{
		merge_data[i] = *((int *)(md+4*i));
	}
}


// Shape_Merge_Data_Chunk::~Shape_Merge_Data_Chunk: lets what it holds go.
Shape_Merge_Data_Chunk::~Shape_Merge_Data_Chunk()
{
	delete[] merge_data;
}

// Shape_Merge_Data_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Merge_Data_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	for (int i=0; i<num_polys; i++)
	{
		*((int *) (data_start+i*4) ) = merge_data[i];
	}
}


/////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("SHPEXTFL",Shape_External_File_Chunk)

/*
Children for Shape_External_File_Chunk :

"SHPEXTFN"		Shape_External_Filename_Chunk)
"BMPLSTST"		Bitmap_List_Store_Chunk)
"BMNAMVER"		BMP_Names_Version_Chunk)
"BMNAMEXT"		BMP_Names_ExtraData_Chunk)
"RIFFNAME"		RIF_Name_Chunk)
"BMPMD5ID"		Bitmap_MD5_Chunk)
"EXTOBJNM"		Shape_External_Object_Name_Chunk)
*/

CHUNK_WITH_CHILDREN_LOADER("SHPEXTFL",Shape_External_File_Chunk)


void Shape_External_File_Chunk::post_input_processing()
{
	Chunk_With_Children::post_input_processing();

	// An outside shape is found by its name, which it keeps in an object name chunk or a level name chunk, so one with neither is refused.
	// It's asked only now, as an object name chunk makes its name in the step just above. Every one of the 1,160 in the game's own levels
	// has one. (Added 2026-11-14 for the AvP port.)
	if (!get_shape_name())
	{
		RefuseTheLevelFor(this, "an outside shape (SHPEXTFL)", 0, "has no name, which every outside shape must have");
	}
}

// Shape_External_File_Chunk::get_shape_name: gets name from shape_external_object_name_chunk if it has one otherwise takes name from rif_name_chunk.
const char* Shape_External_File_Chunk::get_shape_name()
{
	Shape_External_Object_Name_Chunk* seonc=(Shape_External_Object_Name_Chunk*)lookup_single_child("EXTOBJNM");
	if(seonc)
	{
		return seonc->shape_name;
	}

	RIF_Name_Chunk* rnc=(RIF_Name_Chunk*)lookup_single_child("RIFFNAME");
	if(rnc)
	{
		return rnc->rif_name;
	}

	return 0;
}

/////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SHPEXTFN",Shape_External_Filename_Chunk,12)

Shape_External_Filename_Chunk::Shape_External_Filename_Chunk (Chunk_With_Children * parent, const char *fdata, size_t const chunk_bytes)
: Chunk (parent, "SHPEXTFN")
{
	char const * const chunk_start = fdata;
	// the 8 + 4 bytes are there: this kind is made only from a chunk that holds at least 12 (RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST above).
	// The double is 12 bytes into the chunk, so it is not on a multiple of 8: it is copied out, not read in place
	rescale = ReadFromBytes<double>(fdata);
	fdata += 8;
	version_no = ReadFromBytes<int>(fdata);
	fdata += 4;
	file_name = CopyNameFromChunk(chunk_start, chunk_bytes, fdata);
}

// Shape_External_Filename_Chunk::~Shape_External_Filename_Chunk: lets what it holds go.
Shape_External_Filename_Chunk::~Shape_External_Filename_Chunk()
{
	delete[] file_name;
}

// Shape_External_Filename_Chunk::fill_data_block: writes its bytes into a block.
void Shape_External_Filename_Chunk::fill_data_block (char *data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((double *) data_start) = rescale;

	data_start += 8;

	*((int *) data_start) = version_no;

	data_start += 4;

	memcpy (data_start, file_name, strlen(file_name) + 1);
}

///////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("EXTOBJNM",Shape_External_Object_Name_Chunk,4)

Shape_External_Object_Name_Chunk::Shape_External_Object_Name_Chunk(Chunk_With_Children * parent, const char * oname)
: Chunk (parent, "EXTOBJNM")
{
	object_name = new char [strlen(oname)+1];
	shape_name=0;
	strcpy (object_name, oname);
	pad=0;

	RIF_Name_Chunk* rnc=(RIF_Name_Chunk*)parent->lookup_single_child("RIFFNAME");
	if(rnc)
	{
		shape_name=new char[strlen(object_name)+strlen(rnc->rif_name)+2];
		sprintf(shape_name,"%s@%s",object_name,rnc->rif_name);
	}
	else
	{
		shape_name=new char[strlen(object_name)+10+2];
		sprintf(shape_name,"%s@*NotFound*",object_name);
	}
}

// Shape_External_Object_Name_Chunk::Shape_External_Object_Name_Chunk: reads it from its bytes in the file.
Shape_External_Object_Name_Chunk::Shape_External_Object_Name_Chunk (Chunk_With_Children * parent, const char *data, size_t const chunk_bytes)
: Chunk (parent, "EXTOBJNM")
{
	char const * const chunk_start = data;
	pad=*(int*)data;
	data+=4;
	object_name = CopyNameFromChunk(chunk_start, chunk_bytes, data);
	shape_name=0;
}

// Shape_External_Object_Name_Chunk::~Shape_External_Object_Name_Chunk: lets what it holds go.
Shape_External_Object_Name_Chunk::~Shape_External_Object_Name_Chunk()
{
	delete[] object_name;
	delete[] shape_name;
}

// Every one of these in a chunk asks it for the same RIFFNAME, so the chunk walks its children for it once for all of them
// (first_child_named_remembered, chunk.hpp): walking them for each one, N of these in one chunk took N x N steps (measured 2026-12-06 with
// the game's loader: 65,535 of them took 23 seconds, and each doubling took four times as long). (Changed 2026-12-06 for the AvP port.)
void  Shape_External_Object_Name_Chunk::post_input_processing()
{
	RIF_Name_Chunk* rnc=(RIF_Name_Chunk*)parent->first_child_named_remembered("RIFFNAME");
	if(rnc)
	{
		shape_name=new char[strlen(object_name)+strlen(rnc->rif_name)+2];
		sprintf(shape_name,"%s@%s",object_name,rnc->rif_name);
	}
	else
	{
		shape_name=new char[strlen(object_name)+10+2];
		sprintf(shape_name,"%s@*NotFound*",object_name);
	}
}

// Shape_External_Object_Name_Chunk::fill_data_block: writes its bytes into a block.
void Shape_External_Object_Name_Chunk::fill_data_block (char *data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*(int*)data_start =pad;

	data_start+=4;

	memcpy (data_start, object_name, strlen(object_name) + 1);
}

///////////////////////////////////////

// The reader of SHPMORPH chunks, Shape_Morphing_Data_Chunk, inside a REBSHAPE chunk or a SUBSHAPE chunk (the line after it).
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("SHPMORPH",Shape_Morphing_Data_Chunk,"REBSHAPE",Shape_Chunk)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("SHPMORPH",Shape_Morphing_Data_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk)

/*
Children for Shape_Morphing_Data_Chunk :

"SUBSHAPE"		Shape_Sub_Shape_Chunk
"FRMMORPH"		Shape_Morphing_Frame_Data_Chunk
*/


Shape_Morphing_Data_Chunk::Shape_Morphing_Data_Chunk (Shape_Chunk * parent, const char *data, size_t size)
: Chunk_With_Children (parent, "SHPMORPH"), parent_shape (parent), parent_sub_shape (0), sub_shapes_while_loading (0)
{
	const char * buffer_ptr = data;

	while ((data-buffer_ptr)< (signed)size)
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed)size))
		{
			RefuseChildChunk("SHPMORPH", data);
			break;
		}

		DynCreate(data);
		data += *(int *)(data + 8);
	}
}

// Shape_Morphing_Data_Chunk::Shape_Morphing_Data_Chunk: the same as the one above, for a sub-shape: each child chunk in turn, and one that does not fit ends the reading.
Shape_Morphing_Data_Chunk::Shape_Morphing_Data_Chunk (Shape_Sub_Shape_Chunk * parent, const char *data, size_t size)
: Chunk_With_Children (parent, "SHPMORPH"), parent_shape (0), parent_sub_shape (parent), sub_shapes_while_loading (0)
{
	const char * buffer_ptr = data;

	while ((data-buffer_ptr)< (signed)size)
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed)size))
		{
			RefuseChildChunk("SHPMORPH", data);
			break;
		}
		DynCreate(data);
		data += *(int *)(data + 8);
	}
}

// A morph's sub-shapes, in the order the file gives them, and a quick way to find the first one with a given number from a given place in
// that order on. Each frame of a chunk of frames (below) names two sub-shapes by their numbers. Each chunk used to list the morph's
// sub-shapes again, by walking all the morph's chunks, and each frame walked that list, so a morph of N chunks of frames, or of N frames
// and N sub-shapes, took N x N steps to load; a 32 MB level file can hold hundreds of thousands of them (measured 2026-12-06 with the
// game's loader: 65,535 chunks of frames in one morph took 26 seconds, and each doubling took four times as long). This lists them once,
// and keeps each one's number and place sorted by number and then by place, so a look takes a few halvings of that list instead.
// (Added 2026-12-06 for the AvP port.)
class Morph_Sub_Shapes
{
public:

	// Lists a morph's sub-shapes once, in the file's order, and sorts their numbers and places for the looks below.
	explicit Morph_Sub_Shapes (Shape_Morphing_Data_Chunk const * morph)
	{
		List<Chunk *> found;
		morph->lookup_child ("SUBSHAPE", found);

		for (LIF<Chunk *> each(&found); !each.done(); each.next())
		{
			Shape_Sub_Shape_Chunk * const sub_shape = (Shape_Sub_Shape_Chunk *) each();
			Shape_Sub_Shape_Header_Chunk * const header = sub_shape->get_header();

			// One with no header has no number, so it's never found, but it still takes its place in the order
			if (header)
			{
				by_number.push_back (std::make_pair (header->file_id_num, (int) in_order.size()));
			}

			in_order.push_back (sub_shape);
		}

		std::sort (by_number.begin(), by_number.end());
	}

	// How many sub-shapes there are. A place this far along means none was found.
	int count () const
	{
		return (int) in_order.size();
	}

	// The sub-shape at a place in the order the file gives them.
	Shape_Sub_Shape_Chunk * at (int place) const
	{
		return in_order[place];
	}

	// The first place at or after from whose sub-shape has a header with this number, or count() when there's none
	int first_numbered (int number, int from) const
	{
		auto const found = std::lower_bound (by_number.begin(), by_number.end(), std::make_pair (number, from));

		return (found != by_number.end() && found->first == number) ? found->second : count();
	}

private:

	std::vector<Shape_Sub_Shape_Chunk *> in_order;

	// Each sub-shape with a header: its number, and its place in in_order
	std::vector<std::pair<int, int> > by_number;
};

// Its chunks of frames find their sub-shapes in one list of them (Morph_Sub_Shapes, above), made here once for all of them, and thrown
// away when they've finished. While they load, nothing makes or deletes a chunk, or changes a sub-shape's number: no chunk's
// post_input_processing does (checked 2026-12-06; the code that deletes chunks is the editor's, and writing a file's). (Added 2026-12-06
// for the AvP port.)
void Shape_Morphing_Data_Chunk::post_input_processing()
{
	Morph_Sub_Shapes const sub_shapes (this);

	sub_shapes_while_loading = &sub_shapes;
	Chunk_With_Children::post_input_processing();
	sub_shapes_while_loading = 0;
}

// Shape_Morphing_Data_Chunk::prepare_for_output: gets ready to be written.
void Shape_Morphing_Data_Chunk::prepare_for_output()
{
	int max_id = 0;

	List<Chunk *> cl;
	lookup_child("SUBSHAPE",cl);

	LIF<Chunk *> cli(&cl);
	for (; !cli.done(); cli.next())
	{
		max_id = max (max_id, ((Shape_Sub_Shape_Chunk *)cli())->get_header()->file_id_num);
	}

	for (cli.restart(); !cli.done(); cli.next())
	{
		// as a new shape is (Shape_Header_Chunk::prepare_for_output): never numbered past Max_File_Id_Num, as a sub-shape's number
		// from the file can be anything (added 2026-12-12 for the AvP port)
		if (((Shape_Sub_Shape_Chunk *)cli())->get_header()->file_id_num == -1)
		{
			if (max_id < Shape_Header_Chunk::Max_File_Id_Num)
			{
				((Shape_Sub_Shape_Chunk *)cli())->get_header()->file_id_num = ++max_id;
			}
			else
			{
				LogErrorStringC ("level: a new sub-shape is left unnumbered: its shape's highest is already the most a shape can have");
			}
		}
	}
	Chunk_With_Children::prepare_for_output();
}

///////////////////////////////////////

#ifdef new
#pragma message("new defined")
#endif

// The reader of FRMMORPH chunks, Shape_Morphing_Frame_Data_Chunk, inside a SHPMORPH chunk.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("FRMMORPH",Shape_Morphing_Frame_Data_Chunk,"SHPMORPH",Shape_Morphing_Data_Chunk)

// A chunk of morph frames holds three numbers, the last a count of frames, and then three numbers for each frame. The count comes
// from the level file, and this goes on to make a list of that size and read the file into it. A count too big for the chunk would
// read past its end, and one big enough would wrap round when it's multiplied, leaving a tiny list that the loop below writes far
// past the end of. So the chunk has to be exactly the size its count says. All 761 of these in the game's own levels are.
Shape_Morphing_Frame_Data_Chunk::Shape_Morphing_Frame_Data_Chunk (Shape_Morphing_Data_Chunk * parent,const char *data, size_t size)
: Chunk (parent, "FRMMORPH")
{
	size_t const numbers_bytes = 12;
	unsigned long long const bytes_for_each_frame = 12;

	// The game keeps a count of frames in the top half of a number (mph_maxframes, in chunk_load.cpp), so it can't count more than
	// this. The most in any chunk in the game's own levels is 2.
	int const most_frames = 32767;

	a_flags = 0;
	a_speed = 0;
	num_frames = 0;
	frame_store = 0;

	if (size < numbers_bytes)
	{
		RefuseTheLevelFor(0, "a shape's morph frames (FRMMORPH)", data, "are smaller than their three numbers");
		return;
	}

	a_flags = *((int *)data);
	data +=4;
	a_speed = *((int *)data);
	data +=4;
	int const count = *((int *)data);
	data +=4;

	// These numbers are wide enough that the sum can't wrap round, and a negative count turns into a huge number, so it's refused too.
	if (count > most_frames || (unsigned long long) count * bytes_for_each_frame != size - numbers_bytes)
	{
		RefuseTheLevelFor(0, "a shape's count of morph frames (FRMMORPH)", data - 4, "is over 32767, or isn't the size of its frames");
		return;
	}

	num_frames = count;

	if (num_frames)
		frame_store = new int [num_frames * 3];

	for (int i=0; i<num_frames; i++)
	{
		frame_store[i*3] = *((int *)data);
		data +=4;
		frame_store[i*3+1] = *((int *)data);
		data +=4;
		frame_store[i*3+2] = *((int *)data);
		data +=4;
	}
}

// Shape_Morphing_Frame_Data_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Morphing_Frame_Data_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;
	*((int *) data_start) = a_flags;
	data_start += 4;
	*((int *) data_start) = a_speed;
	data_start += 4;
	*((int *) data_start) = num_frames;
	data_start += 4;
	for (int i=0; i<num_frames; i++)
	{
		*((int *) data_start) = frame_store[i*3];
		data_start += 4;
		*((int *) data_start) = frame_store[i*3 + 1];
		data_start += 4;
		*((int *) data_start) = frame_store[i*3 + 2];
		data_start += 4;
	}
}

// Shape_Morphing_Frame_Data_Chunk::~Shape_Morphing_Frame_Data_Chunk: lets what it holds go.
Shape_Morphing_Frame_Data_Chunk::~Shape_Morphing_Frame_Data_Chunk()
{
	delete[] frame_store;
	while (anim_frames.size())
	{
		delete anim_frames.first_entry();
		anim_frames.delete_first_entry();
	}
}

// Shape_Morphing_Frame_Data_Chunk::prepare_for_output: gets ready to be written.
void Shape_Morphing_Frame_Data_Chunk::prepare_for_output()
{
	// get the number of each shape in each frame

	// N.B. this relies on the fact that the shapes are numbered
	// but they will be by the parent class which will have it's prepare
	// for output called first
	
	// INTENG BUG FIXED, a named difference (the level editor inteng saved levels with this same code): the list was made with new and never
	// filled where no frame reaches (see the layout below: with 2 frames or more, the last 2 numbers of each frame after the first), so inteng
	// wrote there whatever the memory held, and two saves of one level differed there. Now each of those places keeps the number the file gave
	// it, as long as the chunk still has the file's count of frames (the game's own levels hold such left-over numbers there: 43 of their 47
	// two-frame chunks). Every other place no frame reaches is 0.
	//
	// So a level saved untouched writes this chunk exactly as it was read, WHEN the loader (post_input_processing, below) made a frame of every
	// frame the file gives, and its checks for -1 (the main shape) looked at the numbers it took the shapes from. Both hold for all 761 of these
	// chunks in the game's own levels (AVP_OpenInteng tests/host_chunk_shape_stock_test), but not for every file: the loader checks frame i at
	// places i*2 and i*2+1 and takes its shapes from i and i+1, the same places for frame 0 only. A file of "-1 A B -1 x y" is read as the main
	// shape to A, then A to the main shape, and is written back as "-1 A -1 -1 x y"; one of "-1 A -1 0 x y" loses its second frame as it is read,
	// and is written with 1 frame. inteng's save wrote the same frames for both (AVP_OpenInteng tests/host_chunk_shape_test, TestLoaderLimits).
	int const count = anim_frames.size();
	int * list = 0;

	if (count)
	{
		list = new int [ count * 3 ]();

		if (count == num_frames && frame_store)
		{
			for (int place = 0; place < count * 3; place++)
			{
				list[place] = frame_store[place];
			}
		}
	}

	delete[] frame_store;
	frame_store = list;

	int num_f = 0;

	// Frame k's three numbers go at k, k+1 and k+2, each frame over the one before, as inteng wrote them: the list ends up as the first shape of
	// every frame, then the last frame's second shape and spare number. That is the layout the game's own levels hold, and the one the game's
	// loader reads (post_input_processing takes frame i's shapes from i and i+1; its checks for -1 are the ones above). Frame k at k*3, the
	// order the chunk's reader and writer keep, would change what the game reads from a saved level (a door's second frame gets another spare
	// number, or is lost), so it stays as it is.
	for (LIF<a_frame *> afi(&anim_frames); !afi.done(); afi.next())
	{
		int s1no, s2no;
		if (afi()->shape1a)
			s1no = afi()->shape1a->get_header()->file_id_num;
		else
			s1no = -1;
		if (afi()->shape2a)
			s2no = afi()->shape2a->get_header()->file_id_num;
		else
			s2no = -1;

		frame_store[num_f] = s1no;
		frame_store[num_f+1] = s2no;
		frame_store[num_f+2] = afi()->spare;
		num_f ++;
	}
	num_frames = num_f;
}


// Each frame names two sub-shapes by their numbers, found in the morph's list of them (Morph_Sub_Shapes, above): the morph lists them once
// for all its chunks of frames while they load, and called at any other time, this lists them itself. Which ones are found is as it
// always was: the first sub-shape is looked for from where the last look stopped, the second from the start of the list, and a frame is
// made only when both are found. (Changed 2026-12-06 for the AvP port: each chunk listed the sub-shapes again, and each frame walked the
// list, which took a time that grows with the square of their number; tests/chunk_lookups_test.cpp.)
void Shape_Morphing_Frame_Data_Chunk::post_input_processing()
{
	Shape_Morphing_Data_Chunk * pchnk = (Shape_Morphing_Data_Chunk *) parent;

	std::unique_ptr<Morph_Sub_Shapes> own_list;
	Morph_Sub_Shapes const * sub_shapes = pchnk->sub_shapes_while_loading;

	if (!sub_shapes)
	{
		own_list.reset (new Morph_Sub_Shapes (pchnk));
		sub_shapes = own_list.get();
	}

	int const none = sub_shapes->count();

	// Where the last look stopped: the next look for a frame's first sub-shape starts here
	int place = 0;

	for (int i = 0; i<num_frames; i++)
	{
		Shape_Chunk * sh1b = 0, *sh2b = 0;
		Shape_Sub_Shape_Chunk * sh1a = 0, *sh2a = 0;
		a_frame * fr;
		
		if (frame_store[i*2] == -1)
		{
			sh1b = pchnk->parent_shape;
		}
		else
		{
			place = sub_shapes->first_numbered (frame_store[i], place);

			if (place != none)
			{
				sh1a = sub_shapes->at (place);
			}
		}

		if (frame_store[i*2+1] == -1)
		{
			sh2b = pchnk->parent_shape;
		}
		else
		{
			place = sub_shapes->first_numbered (frame_store[i+1], 0);

			if (place != none)
			{
				sh2a = sub_shapes->at (place);
			}
		}
		if ((sh1a || sh1b) && (sh2a || sh2b))
		{
			fr = new a_frame;
			if (sh1a)
				fr->shape1a = sh1a;
			else if (sh1b)
				fr->shape1b = sh1b;

			if (sh2a)
				fr->shape2a = sh2a;
			else if (sh2b)
				fr->shape2b = sh2b;

			fr->spare = frame_store[i+2];
			anim_frames.add_entry(fr);
		}
	}
}

/////////////////////////////////////////

// Class Shape_Sub_Shape_Chunk functions


// The reader of SUBSHAPE chunks, Shape_Sub_Shape_Chunk, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("SUBSHAPE",Shape_Sub_Shape_Chunk)
/*
Children for Shape_Sub_Shape_Chunk :

"SHPRAWVT"		Shape_Vertex_Chunk
"SHPPOLYS"		Shape_Polygon_Chunk
"SUBSHPHD"		Shape_Sub_Shape_Header_Chunk
"SHPVNORM"		Shape_Vertex_Normal_Chunk
"SHPPNORM"		Shape_Polygon_Normal_Chunk
"SHPTEXFN"		Shape_Texture_Filenames_Chunk
"SHPUVCRD"		Shape_UV_Coord_Chunk
"SHPMRGDT"		Shape_Merge_Data_Chunk
"SHPCENTR"		Shape_Centre_Chunk
"SHPMORPH"		Shape_Morphing_Data_Chunk
"SHPEXTFL"		Shape_External_File_Chunk
"SHPPCINF"		Shape_Poly_Change_Info_Chunk
"TEXTANIM"		Animation_Chunk
"SHPFRAGS"		Shape_Fragments_Chunk
"ANIMSEQU"		Anim_Shape_Sequence_Chunk
"PNOTINBB"		Poly_Not_In_Bounding_Box_Chunk
"ANSHCEN2"		Anim_Shape_Centre_Chunk
"ASALTTEX"		Anim_Shape_Alternate_Texturing_Chunk


"SHPFNAME"		Shape_Name_Chunk
"FRAGDATA"		Shape_Fragments_Data_Chunk
"FRAGLOCN"		Shape_Fragment_Location_Chunk
*/

Shape_Sub_Shape_Chunk::Shape_Sub_Shape_Chunk(Chunk_With_Children * parent, const char *data, size_t size)
: Chunk_With_Children (parent, "SUBSHAPE"), shape_data ()
{
	const char * buffer_ptr = data;

	shape_data_store = (ChunkShape *) &shape_data;

	while ((data-buffer_ptr)< (signed)size) 
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed)size)) 
		{
			RefuseChildChunk("SUBSHAPE", data);
			break;
		}

		DynCreate(data);
		data += *(int *)(data + 8);
	}
}

// Shape_Sub_Shape_Chunk::~Shape_Sub_Shape_Chunk: has nothing of its own to let go; its children are let go of as a chunk with children.
Shape_Sub_Shape_Chunk::~Shape_Sub_Shape_Chunk ()
{
}

// A sub-shape becomes a shape in the game like any other, so it has to pass the same checks. It can sit in several
// different places inside a shape, and this step reaches every one of them. load_rif sees the error and stops the level.
// A sub-shape that fails stops here, because the chunks inside it use its numbers as they stand, and one of them writes.
//
// A sub-shape can't have texture animation: the game treats whatever holds that chunk as a Shape_Chunk, which a sub-shape isn't, and none of the
// 418 of them in the game's own levels is in a sub-shape.
void Shape_Sub_Shape_Chunk::post_input_processing()
{
	if (!shape_numbers_are_valid (shape_data, this) || count_children ("TEXTANIM"))
	{
		RefuseTheLevelFor(this, "a sub-shape (SUBSHAPE)", 0, "has numbers that don't agree (its points, polygons, normals or corners), or holds a texture animation, which a sub-shape can't");
		return;
	}

	// a normal longer than one is made one long, as a shape's is (make_shape_normals_one_long)
	{
		float longest = 0.0f;
		int const made = make_shape_normals_one_long (shape_data, this, longest);

		if (made > 0)
		{
			say_normals_made_one_long ("a sub-shape", made, longest);
		}
	}

	// A skin, a sub-shape in an animated shape's alternate textures, is found by its name, which it keeps in a shape name chunk, so one
	// with none is refused. No level of the game's own has a skin. (Added 2026-11-14 for the AvP port.)
	if (parent && !strcmp(parent->identifier, "ASALTTEX") && !get_shape_name())
	{
		RefuseTheLevelFor(this, "a skin (SUBSHAPE)", 0, "has no name, which every skin must have");
		return;
	}

	// A morph's sub-shape has to have its header (SUBSHPHD), which holds the number the morph's frames name it by. Writing a level file
	// starts by numbering a morph's sub-shapes from their headers (Shape_Morphing_Data_Chunk::prepare_for_output), and it read a missing
	// one as if it were there: the game never writes a level file, but the level editor saves one that way, and a file of 140 bytes
	// crashed its save. Every one of the 12,035 sub-shapes in the game's own levels has its header. A sub-shape anywhere else (a broken
	// shape's piece, a skin) is never named by a number, and nothing reads its header, so it is still taken without one. (Added
	// 2026-12-06 for the AvP port.)
	if (parent && !strcmp(parent->identifier, "SHPMORPH") && !get_header())
	{
		RefuseTheLevel(this, "level: a morph's sub-shape (SUBSHAPE in SHPMORPH) has no header (SUBSHPHD), so it has no number: "
			"the level is refused");
		return;
	}

	Chunk_With_Children::post_input_processing();
}

// Shape_Sub_Shape_Chunk::get_header: its header chunk, or none.
Shape_Sub_Shape_Header_Chunk * Shape_Sub_Shape_Chunk::get_header()
{
	return (Shape_Sub_Shape_Header_Chunk *) this->lookup_single_child ("SUBSHPHD");
}


// Shape_Sub_Shape_Chunk::get_shape_name: its name, or none.
const char * Shape_Sub_Shape_Chunk::get_shape_name()
{
	Shape_Name_Chunk* snc=(Shape_Name_Chunk*)lookup_single_child("SHPFNAME");
	if (snc)
	{
		return snc->shape_name;
	}
	else
	{
		return(0);
	}
}

/////////////////////////////////////////

// Class Shape_Sub_Shape_Header_Chunk functions

// The reader of SUBSHPHD chunks, Shape_Sub_Shape_Header_Chunk, inside a SUBSHAPE chunk: holding at least 44 bytes. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("SUBSHPHD",Shape_Sub_Shape_Header_Chunk,"SUBSHAPE",Shape_Sub_Shape_Chunk,44)

// These can only be children of Shape_Sub_Shape_Chunks
// the shape chunks data will automatically be updated by it is created

Shape_Sub_Shape_Header_Chunk::Shape_Sub_Shape_Header_Chunk (Shape_Sub_Shape_Chunk * parent, const char * hdata, size_t /*hsize*/)
	: Chunk (parent, "SUBSHPHD"),
	shape_data (parent->shape_data_store)
{
	flags = *((int *) hdata);
	hdata += 4;

	file_id_num = *((int *) (hdata));
	hdata += 4;

	parent->shape_data_store->num_verts = *((int *) (hdata));
	hdata += 4;
	parent->shape_data_store->num_polys = *((int *) (hdata));
	hdata += 4;

	parent->shape_data_store->radius = *((float *) (hdata));
	CheckRadius(parent->shape_data_store->radius);
	hdata += 4;

	parent->shape_data_store->max.x = *((int *) (hdata));
	hdata += 4;
	parent->shape_data_store->min.x = *((int *) (hdata));
	hdata += 4;

	parent->shape_data_store->max.y = *((int *) (hdata));
	hdata += 4;
	parent->shape_data_store->min.y = *((int *) (hdata));
	hdata += 4;

	parent->shape_data_store->max.z = *((int *) (hdata));
	hdata += 4;
	parent->shape_data_store->min.z = *((int *) (hdata));

	// The sub-shape's box has to be inside the level, as its points do (CheckPlace, in chunk.hpp). (Added 2026-11-14 for the AvP port.)
	CheckPlace(parent->shape_data_store->max);
	CheckPlace(parent->shape_data_store->min);
}

// Shape_Sub_Shape_Header_Chunk::~Shape_Sub_Shape_Header_Chunk: lets what it holds go.
Shape_Sub_Shape_Header_Chunk::~Shape_Sub_Shape_Header_Chunk()
{
}

// Shape_Sub_Shape_Header_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Shape_Sub_Shape_Header_Chunk::size_chunk()
{
	return chunk_size = 44 + 12;
}

// Shape_Sub_Shape_Header_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Sub_Shape_Header_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = flags;
	data_start += 4;

	*((int *) (data_start)) = file_id_num;
	data_start += 4;

	*((int *) (data_start)) = shape_data->num_verts;
	data_start += 4;
	*((int *) (data_start)) = shape_data->num_polys;
	data_start += 4;

	*((float *) (data_start)) = shape_data->radius;
	data_start += 4;

	*((int *) (data_start)) = shape_data->max.x;
	data_start += 4;
	*((int *) (data_start)) = shape_data->min.x;
	data_start += 4;

	*((int *) (data_start)) = shape_data->max.y;
	data_start += 4;
	*((int *) (data_start)) = shape_data->min.y;
	data_start += 4;

	*((int *) (data_start)) = shape_data->max.z;
	data_start += 4;
	*((int *) (data_start)) = shape_data->min.z;
}

/////////////////////////////////////////


// Class Shape_Poly_Change_Info_Chunk functions

// The reader of SHPPCINF chunks, Shape_Poly_Change_Info_Chunk, inside any chunk: holding at least 4 bytes. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SHPPCINF",Shape_Poly_Change_Info_Chunk,4)

void Shape_Poly_Change_Info_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = original_num_verts;

	data_start += 4;

	*((int *) data_start) = change_list.size();

	data_start += 4;

	for (LIF<poly_change_info> pcii(&change_list); !pcii.done(); pcii.next())
	{
		*((int *) data_start) = pcii().poly_num;

		data_start += 4;

		*((int *) data_start) = pcii().vert_num_before;

		data_start += 4;

		*((int *) data_start) = pcii().vert_num_after;

		data_start += 4;
	}
}

// Shape_Poly_Change_Info_Chunk::Shape_Poly_Change_Info_Chunk: reads it from its bytes in the file: the number of points before, then a list of entries of 3 numbers each, whose count has to fit inside the chunk (ReadListCount).
Shape_Poly_Change_Info_Chunk::Shape_Poly_Change_Info_Chunk (Chunk_With_Children * parent,const char * data, size_t size)
: Chunk (parent, "SHPPCINF")
{
	char const * const start = data;

	original_num_verts = *((int *) data);

	data += 4;

	int n_entries = ReadListCount (start, data, size, 3 * sizeof(int));

	for (int i=0; i<n_entries; i++)
	{
		poly_change_info pci;

		pci.poly_num = *((int *) data);
		data += 4;
		pci.vert_num_before = *((int *) data);
		data += 4;
		pci.vert_num_after = *((int *) data);
		data += 4;

		change_list.add_entry(pci);
	}
}


/////////////////////////////////////////

// Class Shape_Name_Chunk functions

// The reader of SHPFNAME chunks, Shape_Name_Chunk, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("SHPFNAME",Shape_Name_Chunk)

Shape_Name_Chunk::Shape_Name_Chunk (Chunk_With_Children * parent, const char * sname)
: Chunk (parent, "SHPFNAME")
{
	shape_name = new char [strlen(sname)+1];
	strcpy (shape_name, sname);
}

// Shape_Name_Chunk::Shape_Name_Chunk: reads the shape's name from its bytes in the file, no further than the chunk's end (CopyNameFromChunk).
Shape_Name_Chunk::Shape_Name_Chunk (Chunk_With_Children * parent, const char * sndata, size_t const chunk_bytes)
: Chunk (parent, "SHPFNAME")
{
	shape_name = CopyNameFromChunk(sndata, chunk_bytes, sndata);
}

// Shape_Name_Chunk::~Shape_Name_Chunk: lets what it holds go.
Shape_Name_Chunk::~Shape_Name_Chunk ()
{
	delete[] shape_name;
}

// Shape_Name_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Name_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	memcpy (data_start, shape_name, strlen(shape_name) + 1);
}

/////////////////////////////////////////

// Class Shape_Fragments_Chunk functions

// The reader of SHPFRAGS chunks, Shape_Fragments_Chunk, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("SHPFRAGS",Shape_Fragments_Chunk)

CHUNK_WITH_CHILDREN_LOADER("SHPFRAGS",Shape_Fragments_Chunk)

// A shape's own pieces in all are what one break of it makes: each SUBSHAPE as many times as its FRAGDATA says, once when it has none
// (chunk_load.cpp, as it fills the shape's pieces). So they're held to MostPiecesFromOneBreak (chunk.hpp) like each count, and the level
// is refused past it. Each count was held as it was read, so only a level whose every count is from 0 to that gets here. (Added
// 2026-12-05 for the AvP port.)
void Shape_Fragments_Chunk::post_input_processing()
{
	long long pieces = 0;
	List<Chunk *> own;

	lookup_child("SUBSHAPE", own);

	for (LIF<Chunk *> piece(&own); !piece.done(); piece.next())
	{
		Chunk_With_Children const * const holder = dynamic_cast<Chunk_With_Children const *>(piece());
		Shape_Fragments_Data_Chunk const * const data =
			holder ? dynamic_cast<Shape_Fragments_Data_Chunk const *>(holder->lookup_single_child("FRAGDATA")) : 0;

		pieces += data ? data->num_fragments : 1;
	}

	if (!CheckPieceCount(this, pieces, "a shape's own pieces (SHPFRAGS), in all,"))
	{
		return;
	}

	Chunk_With_Children::post_input_processing();
}
/*
Children for Shape_Fragments_Chunk :

"SUBSHAPE"		Shape_Sub_Shape_Chunk
"SHPFRGTP"		Shape_Fragment_Type_Chunk
"FRGSOUND"		Fragment_Type_Sound_Chunk
*/


/////////////////////////////////////////

// Class Shape_Fragments_Data_Chunk functions
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("FRAGDATA",Shape_Fragments_Data_Chunk,16)

void Shape_Fragments_Data_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = num_fragments;

	data_start += 4;

	*((int *) data_start) = pad1;

	data_start += 4;

	*((int *) data_start) = pad2;

	data_start += 4;

	*((int *) data_start) = pad3;
}

Shape_Fragments_Data_Chunk::Shape_Fragments_Data_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/)
: Chunk (parent, "FRAGDATA")
{
	num_fragments = *((int *) sdata);
	CheckPieceCount(this, num_fragments, "a shape's own piece (FRAGDATA)");   // 0 to MostPiecesFromOneBreak (added 2026-12-05 for the AvP port)

	sdata += 4;

	pad1 = *((int *) sdata);

	sdata += 4;

	pad2 = *((int *) sdata);

	sdata += 4;

	pad3 = *((int *) sdata);

	sdata += 4;
}


/////////////////////////////////////////

// Class Shape_Fragments_Location_Chunk functions
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("FRAGLOCN",Shape_Fragment_Location_Chunk,28)

void Shape_Fragment_Location_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((ChunkVectorInt *) data_start) = frag_loc;

	data_start += sizeof(ChunkVectorInt);

	*((int *) data_start) = pad1;

	data_start += 4;

	*((int *) data_start) = pad2;

	data_start += 4;

	*((int *) data_start) = pad3;

	data_start += 4;

	*((int *) data_start) = pad4;
}

Shape_Fragment_Location_Chunk::Shape_Fragment_Location_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/)
: Chunk (parent, "FRAGLOCN")
{
	frag_loc = *((ChunkVectorInt *) sdata);
	CheckPlace(frag_loc);

	sdata += sizeof(ChunkVectorInt);

	pad1 = *((int *) sdata);

	sdata += 4;

	pad2 = *((int *) sdata);

	sdata += 4;

	pad3 = *((int *) sdata);

	sdata += 4;

	pad4 = *((int *) sdata);
	
}

/////////////////////////////////////////

// The reader of SHPFRGTP chunks, Shape_Fragment_Type_Chunk, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("SHPFRGTP",Shape_Fragment_Type_Chunk)
Shape_Fragment_Type_Chunk::Shape_Fragment_Type_Chunk(Chunk_With_Children* parent,const char* name)
:Chunk(parent,"SHPFRGTP")
{
	frag_type_name=new char[strlen(name)+1];
	strcpy(frag_type_name,name);
	pad1=pad2=0;   // both 0 (it read pad2 before setting it, and so wrote whatever was in that memory; fixed 2026-12-05 for the AvP port)
}

// Shape_Fragment_Type_Chunk::Shape_Fragment_Type_Chunk: reads it from its bytes in the file.
Shape_Fragment_Type_Chunk::Shape_Fragment_Type_Chunk(Chunk_With_Children* const parent,const char* data,size_t const chunk_bytes)
:Chunk(parent,"SHPFRGTP")
{
	char const * const start=data;
	size_t length=0;
	frag_type_name=CopyNameFromChunk(start,chunk_bytes,data,&length);
	StepPastName(start,chunk_bytes,data,length);

	pad1=ReadFromChunk<int>(start,chunk_bytes,data);
	pad2=ReadFromChunk<int>(start,chunk_bytes,data);
}

// Shape_Fragment_Type_Chunk::~Shape_Fragment_Type_Chunk: lets what it holds go.
Shape_Fragment_Type_Chunk::~Shape_Fragment_Type_Chunk()
{
	delete[] frag_type_name;
}

// Shape_Fragment_Type_Chunk::fill_data_block: writes its bytes into a block.
void Shape_Fragment_Type_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	strcpy(data_start,frag_type_name);
	data_start+=(strlen(frag_type_name)+4)&~3;

	*(int*)data_start=pad1;
	data_start+=4;
	*(int*)data_start=pad2;
	data_start+=4;
}

// Shape_Fragment_Type_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Shape_Fragment_Type_Chunk::size_chunk()
{
	chunk_size=12+8;
	chunk_size+=(strlen(frag_type_name)+4)&~3;
	return chunk_size;
}


/////////////////////////////////////////

// Class Anim_Shape_Sequence_Chunk functions

// An animation is made from its chunk by MakeFromFile (chunk_shape.hpp), registered below by RIF_IMPLEMENT_DYNCREATE_MADE_BY (chunk.hpp),
// so it can be made inside any chunk. It's RIF_IMPLEMENT_DYNCREATE's own function with one step more: an animation that can't be used is
// thrown away once it's whole. Deleting it also takes it off its parent's list of children. (Changed 2026-12-06 for the AvP port.)
Chunk * Anim_Shape_Sequence_Chunk::MakeFromFile(Chunk_With_Children * parent, const char * data)
{
	Anim_Shape_Sequence_Chunk * const made = new Anim_Shape_Sequence_Chunk(parent, data + 12, (*(int *) (data + 8)) - 12);

	if (!made->usable)
	{
		delete made;
		return 0;
	}

	return made;
}

// The reader of ANIMSEQU chunks, Anim_Shape_Sequence_Chunk, made by Anim_Shape_Sequence_Chunk::MakeFromFile, inside any chunk.
RIF_IMPLEMENT_DYNCREATE_MADE_BY("ANIMSEQU",Anim_Shape_Sequence_Chunk,Anim_Shape_Sequence_Chunk::MakeFromFile)

/*
Children for Anim_Shape_Sequence_Chunk :
"ANISEQDT"		Anim_Shape_Sequence_Data_Chunk
"ANIMFRAM"		Anim_Shape_Frame_Chunk
*/

Anim_Shape_Sequence_Chunk::Anim_Shape_Sequence_Chunk(Chunk_With_Children * const parent, const char *data, size_t const size)
: Chunk_With_Children (parent, "ANIMSEQU"), usable (false)
{
	sequence_data_store=(ChunkAnimSequence*)&sequence_data;

	const char * buffer_ptr = data;

	while ((data-buffer_ptr)< (signed)size)
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed)size))
		{
			RefuseChildChunk("ANIMSEQU", data);
			break;
		}

		DynCreate(data);
		data += *(int *)(data + 8);
	}
	// One that can't be used is thrown away by MakeFromFile, once it's whole (added 2026-12-06 for the AvP port)
	usable = ConstructSequenceDataFromChildren() != 0;
}

// An animation's parts are found by their names, while the animation is being made. A part of a known name isn't always made as its
// kind, though: one too small for what its kind reads, or one too deep in the file, is kept as plain bytes, still under its name
// (lookup_single_child_of_kind, chunk.hpp). Read as its kind, plain bytes were read past their end, and what was found there was kept
// as the animation's name, which is later given back to the memory code: a pointer the game never made. So each part is taken only if
// it really is its kind, and one that is named so but isn't throws the animation away, refuses the level, and the log says which part.
// A part that isn't there at all still only throws the animation away, as before. (Added 2026-12-05 for the AvP port.) Once the level
// is refused, a frame's lists are kept as plain bytes too, with no look (KeepIfItsParentHasOne, chunk.cpp), so the log says that can
// be why; the level's first refusal says the real reason. (Its words changed 2026-12-06 for the AvP port.)
static int refuse_animation_part (char const * part)
{
	char line[256] = { 0 };

	snprintf (line, sizeof(line) - 1, "level: an animation (ANIMSEQU) was thrown away: its %s chunk can't be read as one (too small, too "
		"deep in the file, or the level was already refused), so the level is refused", part);
	RefuseTheLevel (0, line);

	return 0;
}

// Anim_Shape_Sequence_Chunk::ConstructSequenceDataFromChildren: puts the sequence's data together from its child chunks, each taken only if it really is its kind (refuse_animation_part). Gives 0 when a part is missing or wrong.
int Anim_Shape_Sequence_Chunk::ConstructSequenceDataFromChildren()
{
	bool not_its_kind = false;

	Anim_Shape_Sequence_Data_Chunk* assdc=lookup_single_child_of_kind<Anim_Shape_Sequence_Data_Chunk>("ANISEQDT",&not_its_kind);
	if (not_its_kind)
	{
		return refuse_animation_part ("ANISEQDT");
	}
	if(!assdc)
	{
		return 0;
	}
	// The animation takes the name here, and each frame's name and lists below, and gives them back from then on (ChunkAnimSequence
	// and ChunkAnimFrame, chunk_type.cpp); the chunks they came from keep only a look at them, and give back whatever the animation
	// never took: an animation that stops part way takes only the frames before. (Added 2026-12-06 for the AvP port.)
	sequence_data_store->name=assdc->name;
	assdc->owns_name=false;
	sequence_data_store->SequenceNum=assdc->SequenceNum;
	sequence_data_store->flags=assdc->flags;
	sequence_data_store->pad2=assdc->pad2;
	sequence_data_store->pad3=assdc->pad3;
	sequence_data_store->pad4=assdc->pad4;

	List<Chunk*> chlist;
	lookup_child("ANIMFRAM",chlist);
	sequence_data_store->NumFrames=chlist.size();

	if(sequence_data_store->NumFrames)
	{
		sequence_data_store->Frames=new ChunkAnimFrame*[sequence_data_store->NumFrames];
		for(int i=0;i<sequence_data_store->NumFrames;i++)
		{
			sequence_data_store->Frames[i]=0;
		}
	}

	for(LIF<Chunk*> chlif(& chlist);!chlif.done();chlif.next())
	{
		// a frame is a chunk that holds chunks; one kept as plain bytes holds none
		Anim_Shape_Frame_Chunk* asfc=dynamic_cast<Anim_Shape_Frame_Chunk*>(chlif());
		if (!asfc) return refuse_animation_part ("ANIMFRAM");

		Anim_Shape_Frame_Data_Chunk* asfdc=asfc->lookup_single_child_of_kind<Anim_Shape_Frame_Data_Chunk>("ANIFRADT",&not_its_kind);
		if (not_its_kind) return refuse_animation_part ("ANIFRADT");
		if(!asfdc) return 0;
		if(asfdc->FrameNum<0 || asfdc->FrameNum>=sequence_data_store->NumFrames) return 0;

		if(sequence_data_store->Frames[asfdc->FrameNum])return 0;
		sequence_data_store->Frames[asfdc->FrameNum]=new ChunkAnimFrame;
		ChunkAnimFrame* caf=sequence_data_store->Frames[asfdc->FrameNum];

		Shape_Vertex_Chunk* svc=asfc->lookup_single_child_of_kind<Shape_Vertex_Chunk>("SHPRAWVT",&not_its_kind);
		if (not_its_kind) return refuse_animation_part ("SHPRAWVT");
		if(!svc)return 0;

		Shape_Polygon_Normal_Chunk* spnc=asfc->lookup_single_child_of_kind<Shape_Polygon_Normal_Chunk>("SHPPNORM",&not_its_kind);
		if (not_its_kind) return refuse_animation_part ("SHPPNORM");
		if(!spnc) return 0;

		caf->name=asfdc->name;
		asfdc->owns_name=false;
		caf->flags=asfdc->flags;
		caf->num_interp_frames=asfdc->num_interp_frames;
		caf->pad3=asfdc->pad3;
		caf->pad4=asfdc->pad4;

		caf->num_verts=svc->num_verts;
		caf->v_list=(ChunkVectorInt*)svc->vert_data;
		svc->owns_points=false;

		caf->num_polys=spnc->num_polys;
		caf->p_normal_list=(ChunkVectorFloat*)spnc->poly_norm_data;
		spnc->owns_normals=false;
	}
	return 1;
}

// Anim_Shape_Sequence_Chunk::post_input_processing: finishes once the whole file is read.
void Anim_Shape_Sequence_Chunk::post_input_processing()
{
	List<int>* poly_not_in_bb=0;
	List<Chunk*> chlist;
	parent->lookup_child("PNOTINBB",chlist);
	if(chlist.size())
		poly_not_in_bb=&((Poly_Not_In_Bounding_Box_Chunk*)chlist.first_entry())->poly_no;
	// The animation's normals are made from the shape it is in, which can be a shape or a sub-shape. The step checks how its frames fit
	// the shape first (sequence_fits_shape, chunk_type.cpp), and when they don't, nothing is made and the level is refused. Each parent
	// is taken as its kind only if it is one. (Changed 2026-12-05 for the AvP port.)
	ChunkShape const * shape_data = 0;

	if(!strcmp(parent->identifier,"REBSHAPE"))
	{
		Shape_Chunk const * const shape = dynamic_cast<Shape_Chunk const *>(parent);
		shape_data = shape ? &shape->shape_data : 0;
	}
	else if(!strcmp(parent->identifier,"SUBSHAPE"))
	{
		Shape_Sub_Shape_Chunk const * const sub_shape = dynamic_cast<Shape_Sub_Shape_Chunk const *>(parent);
		shape_data = sub_shape ? &sub_shape->shape_data : 0;
	}

	if (shape_data && !sequence_data_store->UpdateNormalsAndExtents(shape_data,poly_not_in_bb))
	{
		RefuseTheLevel (this, "level: an animation (ANIMSEQU) doesn't fit its shape (a corner past the shape's points, or a frame with too "
			"few normals or too many points), so the level is refused");
		return;
	}

	Chunk_With_Children::post_input_processing();
}


// Anim_Shape_Sequence_Chunk::set_sequence_flags: sets the flags of the sequence.
void Anim_Shape_Sequence_Chunk::set_sequence_flags(int flags)
{
	sequence_data_store->flags=flags;
}
// Anim_Shape_Sequence_Chunk::set_frame_flags: sets the flags of one of its frames.
void Anim_Shape_Sequence_Chunk::set_frame_flags(int frameno,int flags)
{
	if(frameno< sequence_data_store->NumFrames)
	{
		if(sequence_data_store->Frames[frameno])
		{
			sequence_data_store->Frames[frameno]->flags=flags;
		}
	}
}

// Anim_Shape_Sequence_Chunk::GenerateInterpolatedFrames: makes the frames between two marked to be worked out.
void Anim_Shape_Sequence_Chunk::GenerateInterpolatedFrames()
{
	if(!strcmp(parent->identifier,"REBSHAPE"))
	{
		sequence_data_store->GenerateInterpolatedFrames(&((Shape_Chunk*)parent)->shape_data);
	}
	else if(!strcmp(parent->identifier,"SUBSHAPE"))
	{
		sequence_data_store->GenerateInterpolatedFrames(&((Shape_Sub_Shape_Chunk*)parent)->shape_data);
	}
}
/////////////////////////////////////////

// Class Anim_Shape_Frame_Chunk functions
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("ANIMFRAM",Anim_Shape_Frame_Chunk,"ANIMSEQU",Anim_Shape_Sequence_Chunk)

/*
Children for Anim_Shape_Frame_Chunk :

"ANIFRADT"		Anim_Shape_Frame_Data_Chunk
"SHPPNORM"		Shape_Polygon_Normal_Chunk
"SHPRAWVT"		Shape_Vertex_Chunk
*/

Anim_Shape_Frame_Chunk::Anim_Shape_Frame_Chunk(Anim_Shape_Sequence_Chunk *const parent, const char *data, size_t const size)
: Chunk_With_Children (parent, "ANIMFRAM")
{
	const char * buffer_ptr = data;

	while ((data-buffer_ptr)< (signed)size)
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed)size))
		{
			RefuseChildChunk("ANIMFRAM", data);
			break;
		}
		DynCreate(data);
		data += *(int *)(data + 8);
	}
}

/////////////////////////////////////////

// Class Anim_Shape_Sequence_Data_Chunk functions

// The reader of ANISEQDT chunks, Anim_Shape_Sequence_Data_Chunk, inside an ANIMSEQU chunk: holding at least 20 bytes. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("ANISEQDT",Anim_Shape_Sequence_Data_Chunk,"ANIMSEQU",Anim_Shape_Sequence_Chunk,20)

Anim_Shape_Sequence_Data_Chunk::Anim_Shape_Sequence_Data_Chunk(Anim_Shape_Sequence_Chunk* const parent,const char* data,size_t const chunk_bytes)
: Chunk(parent, "ANISEQDT")
{
	char const * const chunk_start = data;
	SequenceNum=*(int*)data;
	data+=4;
	flags=*(int*)data;
	data+=4;
	pad2=*(int*)data;
	data+=4;
	pad3=*(int*)data;
	data+=4;
	pad4=*(int*)data;
	data+=4;
	name=CopyNameFromChunk(chunk_start,chunk_bytes,data);
	owns_name = true; // until the animation takes it (added 2026-12-06 for the AvP port)
}

// The name the animation never took is given back here (owns_name, chunk_shape.hpp). (Added 2026-12-06 for the AvP port.)
Anim_Shape_Sequence_Data_Chunk::~Anim_Shape_Sequence_Data_Chunk()
{
	if (owns_name)
	{
		delete[] name;
	}
}

// Anim_Shape_Sequence_Data_Chunk::fill_data_block: writes its bytes into a block.
void Anim_Shape_Sequence_Data_Chunk::fill_data_block(char* datastart)
{
	strncpy (datastart, identifier, 8);
	datastart += 8;
	*((int *) datastart) = chunk_size;
	datastart += 4;

	*(int*)datastart=SequenceNum;
	datastart+=4;
	*(int*)datastart=flags;
	datastart+=4;
	*(int*)datastart=pad2;
	datastart+=4;
	*(int*)datastart=pad3;
	datastart+=4;
	*(int*)datastart=pad4;
	datastart+=4;

	strcpy(datastart,name ? name : "");
}

// Anim_Shape_Sequence_Data_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Anim_Shape_Sequence_Data_Chunk::size_chunk()
{
	return chunk_size =	12+20
		+(name ? strlen(name) : 0)
		+3 +3&~3;
}


/////////////////////////////////////////

// Class Anim_Shape_Frame_Data_Chunk functions
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("ANIFRADT",Anim_Shape_Frame_Data_Chunk,"ANIMFRAM",Anim_Shape_Frame_Chunk,20)

Anim_Shape_Frame_Data_Chunk::Anim_Shape_Frame_Data_Chunk(Anim_Shape_Frame_Chunk* const parent,const char* data,size_t const chunk_bytes)
: Chunk(parent, "ANIFRADT")
{
	char const * const chunk_start = data;
	FrameNum=*(int*)data;
	data+=4;
	flags=*(int*)data;
	data+=4;
	num_interp_frames=*(int*)data;
	data+=4;
	pad3=*(int*)data;
	data+=4;
	pad4=*(int*)data;
	data+=4;
	name=CopyNameFromChunk(chunk_start,chunk_bytes,data);
	owns_name = true; // until the animation takes it for the frame (added 2026-12-06 for the AvP port)
}

// The name the animation never took for a frame is given back here (owns_name, chunk_shape.hpp). (Added 2026-12-06 for the AvP
// port.)
Anim_Shape_Frame_Data_Chunk::~Anim_Shape_Frame_Data_Chunk()
{
	if (owns_name)
	{
		delete[] name;
	}
}


// Anim_Shape_Frame_Data_Chunk::fill_data_block: writes its bytes into a block.
void Anim_Shape_Frame_Data_Chunk::fill_data_block(char* datastart)
{
	strncpy (datastart, identifier, 8);
	datastart += 8;
	*((int *) datastart) = chunk_size;
	datastart += 4;

	*(int*)datastart=FrameNum;
	datastart+=4;
	*(int*)datastart=flags;
	datastart+=4;
	*(int*)datastart=num_interp_frames;
	datastart+=4;
	*(int*)datastart=pad3;
	datastart+=4;
	*(int*)datastart=pad4;
	datastart+=4;

	strcpy(datastart,name ? name : "");
}

// Anim_Shape_Frame_Data_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Anim_Shape_Frame_Data_Chunk::size_chunk()
{
	return chunk_size =	12+20
		+(name ? strlen(name) : 0)
		+3 +3&~3;
}

/////////////////////////////////////////

// Class Anim_Shape_Alternate_Texturing_Chunk functions
RIF_IMPLEMENT_DYNCREATE("ASALTTEX",Anim_Shape_Alternate_Texturing_Chunk)

/*
Children for Anim_Shape_Alternate_Texturing_Chunk :
"SUBSHAPE"		Shape_Sub_Shape_Chunk
*/

Anim_Shape_Alternate_Texturing_Chunk::Anim_Shape_Alternate_Texturing_Chunk(Chunk_With_Children *const parent, const char *data, size_t const size)
: Chunk_With_Children (parent, "ASALTTEX")
{
	const char * buffer_ptr = data;

	while ((data-buffer_ptr)< (signed)size)
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed)size))
		{
			RefuseChildChunk("ASALTTEX", data);
			break;
		}
		DynCreate(data);
		data += *(int *)(data + 8);
	}
}

/////////////////////////////////////////

// Class Poly_Not_In_Bounding_Box_Chunk functions
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("PNOTINBB",Poly_Not_In_Bounding_Box_Chunk,8)

Poly_Not_In_Bounding_Box_Chunk::Poly_Not_In_Bounding_Box_Chunk(Chunk_With_Children* const parent,const char* data,size_t const datasize)
:Chunk(parent,"PNOTINBB")
{
	for(int i=0;i<( ( (signed)datasize ) /4)-2;i++)
	{
		poly_no.add_entry(*(int*)data);
		data+=4;
	}
	pad1=*(int*)data;
	data+=4;
	pad2=*(int*)data;
}

// Poly_Not_In_Bounding_Box_Chunk::Poly_Not_In_Bounding_Box_Chunk: a new one, with no polygons on its list.
Poly_Not_In_Bounding_Box_Chunk::Poly_Not_In_Bounding_Box_Chunk(Chunk_With_Children* const parent)
:Chunk(parent,"PNOTINBB")
{
	pad1=pad2=0;
}

// Poly_Not_In_Bounding_Box_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Poly_Not_In_Bounding_Box_Chunk::size_chunk()
{
	return chunk_size=(20+4*poly_no.size());
}

// Poly_Not_In_Bounding_Box_Chunk::fill_data_block: writes its bytes into a block.
void Poly_Not_In_Bounding_Box_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	for(LIF<int> plif(&poly_no);!plif.done();plif.next())
	{
		*(int*)data_start=plif();
		data_start+=4;
	}
	*(int*)data_start=pad1;
	data_start+=4;
	*(int*)data_start=pad2;
}


/////////////////////////////////////////

// Class Anim_Shape_Centre_Chunk functions

// The reader of ANSHCEN2 chunks, Anim_Shape_Centre_Chunk, inside any chunk: holding at least 20 bytes. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ANSHCEN2",Anim_Shape_Centre_Chunk,20)

Anim_Shape_Centre_Chunk::Anim_Shape_Centre_Chunk(Chunk_With_Children* const parent,const char* data,size_t const /*datasize*/)
:Chunk(parent,"ANSHCEN2")
{
	Centre=*(ChunkVectorInt*)data;
	CheckPlace(Centre);
	data+=sizeof(ChunkVectorInt);
	flags=*(int*)data;
	data+=4;
	pad2=*(int*)data;
}

// Anim_Shape_Centre_Chunk::Anim_Shape_Centre_Chunk: a new one, at no centre.
Anim_Shape_Centre_Chunk::Anim_Shape_Centre_Chunk(Chunk_With_Children* const parent)
:Chunk(parent,"ANSHCEN2")
{
	Centre.x=0;
	Centre.y=0;
	Centre.z=0;
	flags=pad2=0;
}

// Anim_Shape_Centre_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Anim_Shape_Centre_Chunk::size_chunk()
{
	return chunk_size=(20+sizeof(ChunkVectorInt));
}

// Anim_Shape_Centre_Chunk::fill_data_block: writes its bytes into a block.
void Anim_Shape_Centre_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	*(ChunkVectorInt*)data_start=Centre;
	data_start+=sizeof(ChunkVectorInt);
	*(int*)data_start=flags;
	data_start+=4;
	*(int*)data_start=pad2;
}
