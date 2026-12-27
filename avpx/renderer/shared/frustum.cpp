/*
 * KJL 15:13:43 7/17/97 - frustum.c
 *
 * Contains all the functions connected
 * to the view frustum and clipping
 *
 */
// AvP port by Barry Duncan.
// Modified 2026-11-07 for the AvP port:
//   DecalWithinFrustum is gone. Nothing called it, and it read a decal's module number, which can come from
//   another player, as a place in a list
// Modified 2026-11-03 for the AvP port:
//   the polygon clipping is one whole macro (Clip_Polygon) instead of a start and an end macro, so code scanners
//   can read it; the compiled code is the same;
//   Global_ShapePoints is declared as what it holds, a list of VECTORCH
// Modified 2026-11-04 for the AvP port:
//   clipping leaves corners out rather than write past the end of its lists
// Modified 2026-12-06 for the AvP port:
//   a corner made by clipping faces the sun as much as the two corners it lies between say (kshape.h SunFacing)

#if 1

// #define USE_FRUSTUM_CULL

#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "kshape.h"
#include "kzsort.h"
#include "frustum.h"
#include "particle.h"
#include "logstring.h"
#define UseLocalAssert Yes
#include "ourasert.h"

/*KJL****************************************************************************************
*                                       G L O B A L S                                       *
****************************************************************************************KJL*/
extern VECTORCH RotatedPts[];
// MorphDisplay: the morphing shape being drawn now, if any (avpx/renderer/shared/kshape.cpp).
extern MORPHDISPLAY MorphDisplay;
// Global_ODB_Ptr: the object being drawn now.
extern DISPLAYBLOCK *Global_ODB_Ptr;
// Global_ShapeHeaderPtr: the shape being drawn now.
extern SHAPEHEADER *Global_ShapeHeaderPtr;
// Global_ShapePoints: that shape's corners.
extern VECTORCH *Global_ShapePoints;
// Global_ShapeNormals: that shape's polygons' normals.
extern int *Global_ShapeNormals;

// LocalView: the camera's place in the shape's own space, for the back-face test.
extern VECTORCH LocalView;

#define FAR_Z_CLIP 0
#define FAR_Z_CLIP_RANGE 49000

/* clipping code macros - these are used as building blocks to assemble
clipping fns for different polygon types with the minimum of fuss */
#define ZCLIPPINGVALUE 4
//64
#define Clip_Z_Test(v) (ZCLIPPINGVALUE <= (v)->Z)
#define Clip_NX_Test(v) (-(v)->X <= (v)->Z)
#define Clip_PX_Test(v) ((v)->X <= (v)->Z)
#define Clip_NY_Test(v) (-(v)->Y <= (v)->Z)
#define Clip_PY_Test(v) ((v)->Y <= (v)->Z)

/*KJL****************************************************************************************
*                                    P R O T O T Y P E S                                    *
****************************************************************************************KJL*/
/* GOURAUD POLYGON CLIPPING */
void (*GouraudPolygon_ClipWithNegativeX)(void);
// GouraudPolygon_ClipWithPositiveY: the clip of a Gouraud-shaded polygon (light by corner) against its top or bottom plane (y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*GouraudPolygon_ClipWithPositiveY)(void);
// GouraudPolygon_ClipWithNegativeY: the clip of a Gouraud-shaded polygon (light by corner) against its top or bottom plane (-y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*GouraudPolygon_ClipWithNegativeY)(void);
// GouraudPolygon_ClipWithPositiveX: the clip of a Gouraud-shaded polygon (light by corner) against its side plane (x <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*GouraudPolygon_ClipWithPositiveX)(void);

/* TEXTURED POLYGON CLIPPING */
void (*TexturedPolygon_ClipWithNegativeX)(void);
// TexturedPolygon_ClipWithPositiveY: the clip of a textured polygon against its top or bottom plane (y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*TexturedPolygon_ClipWithPositiveY)(void);
// TexturedPolygon_ClipWithNegativeY: the clip of a textured polygon against its top or bottom plane (-y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*TexturedPolygon_ClipWithNegativeY)(void);
// TexturedPolygon_ClipWithPositiveX: the clip of a textured polygon against its side plane (x <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*TexturedPolygon_ClipWithPositiveX)(void);

/* GOURAUD TEXTURED POLYGON CLIPPING */
void (*GouraudTexturedPolygon_ClipWithNegativeX)(void);
// GouraudTexturedPolygon_ClipWithPositiveY: the clip of a textured, Gouraud-shaded polygon against its top or bottom plane (y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*GouraudTexturedPolygon_ClipWithPositiveY)(void);
// GouraudTexturedPolygon_ClipWithNegativeY: the clip of a textured, Gouraud-shaded polygon against its top or bottom plane (-y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*GouraudTexturedPolygon_ClipWithNegativeY)(void);
// GouraudTexturedPolygon_ClipWithPositiveX: the clip of a textured, Gouraud-shaded polygon against its side plane (x <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
void (*GouraudTexturedPolygon_ClipWithPositiveX)(void);

/* FRUSTUM TESTS */
int (*ObjectWithinFrustum)(DISPLAYBLOCK *dbPtr);
// ObjectCompletelyWithinFrustum: the test of whether an object lies wholly inside the frustum, the normal one's or the wide one's.
int (*ObjectCompletelyWithinFrustum)(DISPLAYBLOCK *dbPtr);
// VertexWithinFrustum: which of the frustum's planes a corner is inside, as INSIDE_FRUSTUM_ flags (frustum.h).
int (*VertexWithinFrustum)(RENDERVERTEX *vertexPtr);
// TestVerticesWithFrustum: fills FrustumFlagForVertex for every corner of the shape being drawn.
void (*TestVerticesWithFrustum)(void);


// GouraudPolygon_Norm_ClipWithNegativeX: clips a Gouraud-shaded polygon (light by corner) against the normal frustum's side plane where x >= -z, keeping what is inside.
static void GouraudPolygon_Norm_ClipWithNegativeX(void);
// GouraudPolygon_Wide_ClipWithNegativeX: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's side plane where x >= -2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithNegativeX(void);
// GouraudPolygon_Norm_ClipWithPositiveY: clips a Gouraud-shaded polygon (light by corner) against the normal frustum's top or bottom plane where y <= z, keeping what is inside.
static void GouraudPolygon_Norm_ClipWithPositiveY(void);
// GouraudPolygon_Wide_ClipWithPositiveY: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's top or bottom plane where y <= 2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithPositiveY(void);
// GouraudPolygon_Norm_ClipWithNegativeY: clips a Gouraud-shaded polygon (light by corner) against the normal frustum's top or bottom plane where -y <= z, keeping what is inside.
static void GouraudPolygon_Norm_ClipWithNegativeY(void);
// GouraudPolygon_Wide_ClipWithNegativeY: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's top or bottom plane where -y <= 2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithNegativeY(void);
// GouraudPolygon_Norm_ClipWithPositiveX: clips a Gouraud-shaded polygon (light by corner) against the normal frustum's side plane where x <= z, keeping what is inside.
static void GouraudPolygon_Norm_ClipWithPositiveX(void);
// GouraudPolygon_Wide_ClipWithPositiveX: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's side plane where x <= 2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithPositiveX(void);

// TexturedPolygon_Norm_ClipWithNegativeX: clips a textured polygon against the normal frustum's side plane where x >= -z, keeping what is inside.
static void TexturedPolygon_Norm_ClipWithNegativeX(void);
// TexturedPolygon_Wide_ClipWithNegativeX: clips a textured polygon against the wide frustum's side plane where x >= -2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithNegativeX(void);
// TexturedPolygon_Norm_ClipWithPositiveY: clips a textured polygon against the normal frustum's top or bottom plane where y <= z, keeping what is inside.
static void TexturedPolygon_Norm_ClipWithPositiveY(void);
// TexturedPolygon_Wide_ClipWithPositiveY: clips a textured polygon against the wide frustum's top or bottom plane where y <= 2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithPositiveY(void);
// TexturedPolygon_Norm_ClipWithNegativeY: clips a textured polygon against the normal frustum's top or bottom plane where -y <= z, keeping what is inside.
static void TexturedPolygon_Norm_ClipWithNegativeY(void);
// TexturedPolygon_Wide_ClipWithNegativeY: clips a textured polygon against the wide frustum's top or bottom plane where -y <= 2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithNegativeY(void);
// TexturedPolygon_Norm_ClipWithPositiveX: clips a textured polygon against the normal frustum's side plane where x <= z, keeping what is inside.
static void TexturedPolygon_Norm_ClipWithPositiveX(void);
// TexturedPolygon_Wide_ClipWithPositiveX: clips a textured polygon against the wide frustum's side plane where x <= 2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithPositiveX(void);

// GouraudTexturedPolygon_Norm_ClipWithNegativeX: clips a textured, Gouraud-shaded polygon against the normal frustum's side plane where x >= -z, keeping what is inside.
static void GouraudTexturedPolygon_Norm_ClipWithNegativeX(void);
// GouraudTexturedPolygon_Wide_ClipWithNegativeX: clips a textured, Gouraud-shaded polygon against the wide frustum's side plane where x >= -2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithNegativeX(void);
// GouraudTexturedPolygon_Norm_ClipWithPositiveY: clips a textured, Gouraud-shaded polygon against the normal frustum's top or bottom plane where y <= z, keeping what is inside.
static void GouraudTexturedPolygon_Norm_ClipWithPositiveY(void);
// GouraudTexturedPolygon_Wide_ClipWithPositiveY: clips a textured, Gouraud-shaded polygon against the wide frustum's top or bottom plane where y <= 2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithPositiveY(void);
// GouraudTexturedPolygon_Norm_ClipWithNegativeY: clips a textured, Gouraud-shaded polygon against the normal frustum's top or bottom plane where -y <= z, keeping what is inside.
static void GouraudTexturedPolygon_Norm_ClipWithNegativeY(void);
// GouraudTexturedPolygon_Wide_ClipWithNegativeY: clips a textured, Gouraud-shaded polygon against the wide frustum's top or bottom plane where -y <= 2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithNegativeY(void);
// GouraudTexturedPolygon_Norm_ClipWithPositiveX: clips a textured, Gouraud-shaded polygon against the normal frustum's side plane where x <= z, keeping what is inside.
static void GouraudTexturedPolygon_Norm_ClipWithPositiveX(void);
// GouraudTexturedPolygon_Wide_ClipWithPositiveX: clips a textured, Gouraud-shaded polygon against the wide frustum's side plane where x <= 2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithPositiveX(void);

// VertexWithin_Norm_Frustum: VertexWithinFrustum for the normal frustum (defined below).
static int VertexWithin_Norm_Frustum(RENDERVERTEX *vertexPtr);
// VertexWithin_Wide_Frustum: VertexWithinFrustum for the wide frustum. With USE_FRUSTUM_CULL off, as built, every plane is said to hold the corner.
static int VertexWithin_Wide_Frustum(RENDERVERTEX *vertexPtr);
// ObjectWithin_Norm_Frustum: whether an object can be in the normal frustum (defined below).
static int ObjectWithin_Norm_Frustum(DISPLAYBLOCK *dbPtr);
// ObjectWithin_Wide_Frustum: whether an object can be in the wide frustum, by its sphere; with USE_FRUSTUM_CULL off, as built, always yes.
static int ObjectWithin_Wide_Frustum(DISPLAYBLOCK *dbPtr);
// ObjectCompletelyWithin_Norm_Frustum: whether an object lies wholly inside the normal frustum, by its sphere; with USE_FRUSTUM_CULL off, as built, always yes.
static int ObjectCompletelyWithin_Norm_Frustum(DISPLAYBLOCK *dbPtr);
// ObjectCompletelyWithin_Wide_Frustum: for the wide frustum the answer is always no, so its objects are always clipped.
static int ObjectCompletelyWithin_Wide_Frustum(DISPLAYBLOCK *dbPtr);
// TestVerticesWith_Norm_Frustum: each corner's INSIDE_FRUSTUM_ flags for the normal frustum, into FrustumFlagForVertex.
static void TestVerticesWith_Norm_Frustum(void);
// TestVerticesWith_Wide_Frustum: the same for the wide frustum.
static void TestVerticesWith_Wide_Frustum(void);

/*KJL****************************************************************************************
*                                     F U N C T I O N S                                     *
****************************************************************************************KJL*/
void SetFrustumType(enum FrustumType frustumType)
{
	switch (frustumType)
	{
		default:
  		case FRUSTUM_TYPE_NORMAL:
		{
			/* GOURAUD POLYGON CLIPPING */
			GouraudPolygon_ClipWithNegativeX = GouraudPolygon_Norm_ClipWithNegativeX;
			GouraudPolygon_ClipWithPositiveY = GouraudPolygon_Norm_ClipWithPositiveY;
			GouraudPolygon_ClipWithNegativeY = GouraudPolygon_Norm_ClipWithNegativeY;
			GouraudPolygon_ClipWithPositiveX = GouraudPolygon_Norm_ClipWithPositiveX;

			/* TEXTURED POLYGON CLIPPING */
			TexturedPolygon_ClipWithNegativeX = TexturedPolygon_Norm_ClipWithNegativeX;
			TexturedPolygon_ClipWithPositiveY = TexturedPolygon_Norm_ClipWithPositiveY;
			TexturedPolygon_ClipWithNegativeY = TexturedPolygon_Norm_ClipWithNegativeY;
			TexturedPolygon_ClipWithPositiveX = TexturedPolygon_Norm_ClipWithPositiveX;

			/* GOURAUD TEXTURED POLYGON CLIPPING */
			GouraudTexturedPolygon_ClipWithNegativeX = GouraudTexturedPolygon_Norm_ClipWithNegativeX;
			GouraudTexturedPolygon_ClipWithPositiveY = GouraudTexturedPolygon_Norm_ClipWithPositiveY;
			GouraudTexturedPolygon_ClipWithNegativeY = GouraudTexturedPolygon_Norm_ClipWithNegativeY;
			GouraudTexturedPolygon_ClipWithPositiveX = GouraudTexturedPolygon_Norm_ClipWithPositiveX;

			/* FRUSTUM TESTS */
			TestVerticesWithFrustum = TestVerticesWith_Norm_Frustum;
			ObjectWithinFrustum = ObjectWithin_Norm_Frustum;
			ObjectCompletelyWithinFrustum = ObjectCompletelyWithin_Norm_Frustum;
			VertexWithinFrustum = VertexWithin_Norm_Frustum;

			break;
		}

		case FRUSTUM_TYPE_WIDE:
		{
			/* GOURAUD POLYGON CLIPPING */
			GouraudPolygon_ClipWithNegativeX = GouraudPolygon_Wide_ClipWithNegativeX;
			GouraudPolygon_ClipWithPositiveY = GouraudPolygon_Wide_ClipWithPositiveY;
			GouraudPolygon_ClipWithNegativeY = GouraudPolygon_Wide_ClipWithNegativeY;
			GouraudPolygon_ClipWithPositiveX = GouraudPolygon_Wide_ClipWithPositiveX;

			/* TEXTURED POLYGON CLIPPING */
			TexturedPolygon_ClipWithNegativeX = TexturedPolygon_Wide_ClipWithNegativeX;
			TexturedPolygon_ClipWithPositiveY = TexturedPolygon_Wide_ClipWithPositiveY;
			TexturedPolygon_ClipWithNegativeY = TexturedPolygon_Wide_ClipWithNegativeY;
			TexturedPolygon_ClipWithPositiveX = TexturedPolygon_Wide_ClipWithPositiveX;

			/* GOURAUD TEXTURED POLYGON CLIPPING */
			GouraudTexturedPolygon_ClipWithNegativeX = GouraudTexturedPolygon_Wide_ClipWithNegativeX;
			GouraudTexturedPolygon_ClipWithPositiveY = GouraudTexturedPolygon_Wide_ClipWithPositiveY;
			GouraudTexturedPolygon_ClipWithNegativeY = GouraudTexturedPolygon_Wide_ClipWithNegativeY;
			GouraudTexturedPolygon_ClipWithPositiveX = GouraudTexturedPolygon_Wide_ClipWithPositiveX;

			/* FRUSTUM TESTS */
			TestVerticesWithFrustum = TestVerticesWith_Wide_Frustum;
			ObjectWithinFrustum = ObjectWithin_Wide_Frustum;
			ObjectCompletelyWithinFrustum = ObjectCompletelyWithin_Wide_Frustum;
			VertexWithinFrustum = VertexWithin_Wide_Frustum;

			break;
		}
	}
}

/* Clip_Polygon cuts the polygon in RenderPolygon / VerticesBuffer against one plane: the near plane (Z) or one edge
   of the screen (NX, PX, NY, PY, and the Wide versions for wide-screen). It walks round the polygon one corner at a
   time. A corner on the visible side of the plane is copied to the output as it is; where an edge crosses the
   plane, a new corner is made at the crossing point. What it needs to know about the plane comes in as arguments:
     b                - the first corner of the input list (the last edge joins back to it),
     Test             - says whether a corner is on the visible side (Clip_Z_Test and so on, below),
     Lambda           - how far along the edge the crossing is, as a fixed-point fraction,
     OutputXYZ        - works out the new corner's position from lambda,
     OutputAttributes - works out its colour (Clip_OutputI), or texture position and colour (Clip_OutputUVI).
   The calling function sets up curVertexPtr, outputVerticesPtr, verticesLeft, numberOfPointsOutputted and
   curVertexInside first. This is one whole macro, so its brackets balance on their own: code scanners read
   macros as written, and they could not follow the old version, which was split into a start and an end macro
   with the brackets opened in one and closed in the other.

   The two lists it copies between, VerticesBuffer and RenderPolygon.Vertices, hold maxpolypts corners, and every cut
   can add some. A flat polygon with no dent gets one more for each cut when the first corner is tested properly,
   which is where nine comes from. A twisted one can get more. So can any polygon while USE_FRUSTUM_CULL is off,
   because each cut then assumes its first corner is on the visible side. So a full list leaves the rest of the corners
   out, and the log says so once. Up to maxpolypts nothing changes.

   What happens to a polygon that's stopped depends on the code that draws it, which has to cope with nine corners. The render list's fan does (RenderList.cpp, the
   branch for six corners or more), and without it a nine-cornered polygon draws from indices left over from the one before. So this limit has to land with that fan.
   With both, all that goes wrong is that the polygon has the wrong shape for that frame. */
static_assert(sizeof(VerticesBuffer) / sizeof(VerticesBuffer[0]) == maxpolypts, "Clip_Polygon stops at maxpolypts, so both of its lists have to hold that many");
static_assert(sizeof(RenderPolygon.Vertices) / sizeof(RenderPolygon.Vertices[0]) == maxpolypts, "Clip_Polygon stops at maxpolypts, so both of its lists have to hold that many");

/* Says once that clipping had to leave corners out, so a log can show whether that ever happens in a real game */
static void Clip_NoteCornersLeftOut(void)
{
	static bool alreadySaid = false;

	if (!alreadySaid)
	{
		alreadySaid = true;
		LogString("Clipping made more corners than a polygon can hold, so the extra ones were left out. Any more like it won't be logged.");
	}
}

#define Clip_Polygon(b, Test, Lambda, OutputXYZ, OutputAttributes) \
	do \
	{ \
		RENDERVERTEX *nextVertexPtr; \
		int nextVertexInside; \
 \
		/* setup pointer to next vertex, wrapping round if necessary */ \
		if (!--verticesLeft) \
		{ \
			nextVertexPtr = (b); \
		} \
		else  \
		{ \
			nextVertexPtr = curVertexPtr+1; \
		} \
 \
		/* if current vertex is inside the plane, output it */ \
		if (curVertexInside) \
		{ \
			if (numberOfPointsOutputted < maxpolypts) \
			{ \
				numberOfPointsOutputted++; \
				*outputVerticesPtr++ = *curVertexPtr; \
			} \
			else \
			{ \
				Clip_NoteCornersLeftOut(); \
			} \
		} \
 \
		/* test if next vertex is inside the plane */ \
			nextVertexInside = Test(nextVertexPtr); \
 \
		/* if one is in, and the other is out, output a clipped vertex */ \
		if (nextVertexInside != curVertexInside) \
		{ \
			if (numberOfPointsOutputted < maxpolypts) \
			{ \
				int lambda; \
 \
				lambda = Lambda; \
				OutputXYZ \
				OutputAttributes \
				numberOfPointsOutputted++; \
				outputVerticesPtr++; \
			} \
			else \
			{ \
				Clip_NoteCornersLeftOut(); \
			} \
		} \
 \
		/* okay, now the current vertex becomes what was the next vertex */ \
		curVertexPtr = nextVertexPtr; \
		curVertexInside = nextVertexInside; \
	} \
	while(verticesLeft); \
 \
	RenderPolygon.NumberOfVertices = numberOfPointsOutputted

#define Clip_Z_Lambda \
			DIV_FIXED \
			( \
				(ZCLIPPINGVALUE - curVertexPtr->Z), \
				(nextVertexPtr->Z - curVertexPtr->Z) \
			)

#define Clip_Z_OutputXYZ \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X); \
			outputVerticesPtr->Y = curVertexPtr->Y + MUL_FIXED(lambda,nextVertexPtr->Y-curVertexPtr->Y); \
			outputVerticesPtr->Z = ZCLIPPINGVALUE;

#define Clip_NX_Lambda \
			DIV_FIXED \
			( \
				(curVertexPtr->Z + curVertexPtr->X), \
				-(nextVertexPtr->X-curVertexPtr->X) - (nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_NX_OutputXYZ \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X); \
			outputVerticesPtr->Z = -outputVerticesPtr->X; \
			outputVerticesPtr->Y = curVertexPtr->Y + MUL_FIXED(lambda,nextVertexPtr->Y-curVertexPtr->Y);

#define Clip_PX_Lambda \
			DIV_FIXED \
			( \
				(curVertexPtr->Z - curVertexPtr->X), \
				(nextVertexPtr->X-curVertexPtr->X) - (nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_PX_OutputXYZ \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X); \
			outputVerticesPtr->Z = outputVerticesPtr->X; \
			outputVerticesPtr->Y = curVertexPtr->Y + MUL_FIXED(lambda,nextVertexPtr->Y-curVertexPtr->Y);

#define Clip_NY_Lambda \
			DIV_FIXED \
			( \
				(curVertexPtr->Z + curVertexPtr->Y), \
				-(nextVertexPtr->Y-curVertexPtr->Y) - (nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_NY_OutputXYZ \
			outputVerticesPtr->Z = curVertexPtr->Z + MUL_FIXED(lambda,nextVertexPtr->Z-curVertexPtr->Z); \
			outputVerticesPtr->Y = -(outputVerticesPtr->Z); \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X);

#define Clip_PY_Lambda \
			DIV_FIXED \
			( \
				(curVertexPtr->Z - curVertexPtr->Y), \
				(nextVertexPtr->Y-curVertexPtr->Y) - (nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_PY_OutputXYZ \
			outputVerticesPtr->Z = curVertexPtr->Z + MUL_FIXED(lambda,nextVertexPtr->Z-curVertexPtr->Z); \
			outputVerticesPtr->Y = (outputVerticesPtr->Z); \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X);

#define Clip_OutputUV \
			outputVerticesPtr->U = curVertexPtr->U + MUL_FIXED(lambda,nextVertexPtr->U-curVertexPtr->U); \
			outputVerticesPtr->V = curVertexPtr->V + MUL_FIXED(lambda,nextVertexPtr->V-curVertexPtr->V);

#define Clip_OutputI \
			outputVerticesPtr->A = curVertexPtr->A + MUL_FIXED(lambda,nextVertexPtr->A-curVertexPtr->A); \
			outputVerticesPtr->R = curVertexPtr->R + MUL_FIXED(lambda,nextVertexPtr->R-curVertexPtr->R); \
			outputVerticesPtr->G = curVertexPtr->G + MUL_FIXED(lambda,nextVertexPtr->G-curVertexPtr->G); \
			outputVerticesPtr->B = curVertexPtr->B + MUL_FIXED(lambda,nextVertexPtr->B-curVertexPtr->B); \
			outputVerticesPtr->SpecularR = curVertexPtr->SpecularR + MUL_FIXED(lambda,nextVertexPtr->SpecularR-curVertexPtr->SpecularR); \
			outputVerticesPtr->SpecularG = curVertexPtr->SpecularG + MUL_FIXED(lambda,nextVertexPtr->SpecularG-curVertexPtr->SpecularG); \
			outputVerticesPtr->SpecularB = curVertexPtr->SpecularB + MUL_FIXED(lambda,nextVertexPtr->SpecularB-curVertexPtr->SpecularB); \
			outputVerticesPtr->SunFacing = curVertexPtr->SunFacing + MUL_FIXED(lambda,nextVertexPtr->SunFacing-curVertexPtr->SunFacing);

/* the texture position and the colour, for textured polygons */
#define Clip_OutputUVI \
	Clip_OutputUV \
	Clip_OutputI

/* Wide screen versions of clip macros */

#define Clip_Wide_NX_Test(v) (-(v)->X <= (v)->Z*2)
#define Clip_Wide_PX_Test(v) ((v)->X <= (v)->Z*2)
#define Clip_Wide_NY_Test(v) (-(v)->Y <= (v)->Z*2)
#define Clip_Wide_PY_Test(v) ((v)->Y <= (v)->Z*2)

#define Clip_Wide_NX_Lambda \
			DIV_FIXED \
			( \
				(-2*curVertexPtr->Z - curVertexPtr->X), \
				(nextVertexPtr->X-curVertexPtr->X) - (-2)*(nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_Wide_NX_OutputXYZ \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X); \
			outputVerticesPtr->Z = -outputVerticesPtr->X/2; \
			outputVerticesPtr->Y = curVertexPtr->Y + MUL_FIXED(lambda,nextVertexPtr->Y-curVertexPtr->Y);

#define Clip_Wide_PX_Lambda \
			DIV_FIXED \
			( \
				(2*curVertexPtr->Z - curVertexPtr->X), \
				(nextVertexPtr->X-curVertexPtr->X) - 2*(nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_Wide_PX_OutputXYZ \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X); \
			outputVerticesPtr->Z = outputVerticesPtr->X/2; \
			outputVerticesPtr->Y = curVertexPtr->Y + MUL_FIXED(lambda,nextVertexPtr->Y-curVertexPtr->Y);

#define Clip_Wide_NY_Lambda \
			DIV_FIXED \
			( \
				(2*curVertexPtr->Z + curVertexPtr->Y), \
				-(nextVertexPtr->Y-curVertexPtr->Y) - 2*(nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_Wide_NY_OutputXYZ \
			outputVerticesPtr->Z = curVertexPtr->Z + MUL_FIXED(lambda,nextVertexPtr->Z-curVertexPtr->Z); \
			outputVerticesPtr->Y = -(outputVerticesPtr->Z*2); \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X);

#define Clip_Wide_PY_Lambda \
			DIV_FIXED \
			( \
				(2*curVertexPtr->Z - curVertexPtr->Y), \
				(nextVertexPtr->Y-curVertexPtr->Y) - 2*(nextVertexPtr->Z-curVertexPtr->Z) \
			)

#define Clip_Wide_PY_OutputXYZ \
			outputVerticesPtr->Z = curVertexPtr->Z + MUL_FIXED(lambda,nextVertexPtr->Z-curVertexPtr->Z); \
			outputVerticesPtr->Y = (outputVerticesPtr->Z*2); \
			outputVerticesPtr->X = curVertexPtr->X + MUL_FIXED(lambda,nextVertexPtr->X-curVertexPtr->X);


/*KJL**************
* GOURAUD POLYGON *
**************KJL*/

/* Clip against Z plane */
void GouraudPolygon_ClipWithZ(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Z_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Z_Test, Clip_Z_Lambda, Clip_Z_OutputXYZ, Clip_OutputI);
}


/* Clip against negative X plane */
static void GouraudPolygon_Norm_ClipWithNegativeX(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_NX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_NX_Test, Clip_NX_Lambda, Clip_NX_OutputXYZ, Clip_OutputI);
}

// GouraudPolygon_Wide_ClipWithNegativeX: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's side plane where x >= -2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithNegativeX(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_NX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_Wide_NX_Test, Clip_Wide_NX_Lambda, Clip_Wide_NX_OutputXYZ, Clip_OutputI);
}

/* Clip against positive Y plane*/
static void GouraudPolygon_Norm_ClipWithPositiveY(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_PY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_PY_Test, Clip_PY_Lambda, Clip_PY_OutputXYZ, Clip_OutputI);
}

// GouraudPolygon_Wide_ClipWithPositiveY: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's top or bottom plane where y <= 2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithPositiveY(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_PY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Wide_PY_Test, Clip_Wide_PY_Lambda, Clip_Wide_PY_OutputXYZ, Clip_OutputI);
}

/* Clip against negative Y plane*/
static void GouraudPolygon_Norm_ClipWithNegativeY(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_NY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_NY_Test, Clip_NY_Lambda, Clip_NY_OutputXYZ, Clip_OutputI);
}

// GouraudPolygon_Wide_ClipWithNegativeY: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's top or bottom plane where -y <= 2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithNegativeY(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_NY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_Wide_NY_Test, Clip_Wide_NY_Lambda, Clip_Wide_NY_OutputXYZ, Clip_OutputI);
}

/* Clip against positive X plane */
static void GouraudPolygon_Norm_ClipWithPositiveX(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_PX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_PX_Test, Clip_PX_Lambda, Clip_PX_OutputXYZ, Clip_OutputI);
}

// GouraudPolygon_Wide_ClipWithPositiveX: clips a Gouraud-shaded polygon (light by corner) against the wide frustum's side plane where x <= 2z, keeping what is inside.
static void GouraudPolygon_Wide_ClipWithPositiveX(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_PX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Wide_PX_Test, Clip_Wide_PX_Lambda, Clip_Wide_PX_OutputXYZ, Clip_OutputI);
}

/*KJL***************
* TEXTURED POLYGON *
***************KJL*/

/* Clip against Z plane */
void TexturedPolygon_ClipWithZ(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Z_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Z_Test, Clip_Z_Lambda, Clip_Z_OutputXYZ, Clip_OutputUVI);
}

/* Clip against negative X plane */
static void TexturedPolygon_Norm_ClipWithNegativeX(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_NX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_NX_Test, Clip_NX_Lambda, Clip_NX_OutputXYZ, Clip_OutputUVI);
}

// TexturedPolygon_Wide_ClipWithNegativeX: clips a textured polygon against the wide frustum's side plane where x >= -2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithNegativeX(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_NX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_Wide_NX_Test, Clip_Wide_NX_Lambda, Clip_Wide_NX_OutputXYZ, Clip_OutputUVI);
}

/* Clip against positive Y plane*/
static void TexturedPolygon_Norm_ClipWithPositiveY(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_PY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_PY_Test, Clip_PY_Lambda, Clip_PY_OutputXYZ, Clip_OutputUVI);
}

// TexturedPolygon_Wide_ClipWithPositiveY: clips a textured polygon against the wide frustum's top or bottom plane where y <= 2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithPositiveY(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_PY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Wide_PY_Test, Clip_Wide_PY_Lambda, Clip_Wide_PY_OutputXYZ, Clip_OutputUVI);
}

/* Clip against negative Y plane*/
static void TexturedPolygon_Norm_ClipWithNegativeY(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_NY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_NY_Test, Clip_NY_Lambda, Clip_NY_OutputXYZ, Clip_OutputUVI);
}

// TexturedPolygon_Wide_ClipWithNegativeY: clips a textured polygon against the wide frustum's top or bottom plane where -y <= 2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithNegativeY(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_NY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_Wide_NY_Test, Clip_Wide_NY_Lambda, Clip_Wide_NY_OutputXYZ, Clip_OutputUVI);
}

/* Clip against positive X plane */
static void TexturedPolygon_Norm_ClipWithPositiveX(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_PX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_PX_Test, Clip_PX_Lambda, Clip_PX_OutputXYZ, Clip_OutputUVI);
}

// TexturedPolygon_Wide_ClipWithPositiveX: clips a textured polygon against the wide frustum's side plane where x <= 2z, keeping what is inside.
static void TexturedPolygon_Wide_ClipWithPositiveX(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_PX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Wide_PX_Test, Clip_Wide_PX_Lambda, Clip_Wide_PX_OutputXYZ, Clip_OutputUVI);
}


/*KJL************************
* GOURAUD TEXTURED POLYGONS *
************************KJL*/

/* Clip against Z plane */
void GouraudTexturedPolygon_ClipWithZ(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Z_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Z_Test, Clip_Z_Lambda, Clip_Z_OutputXYZ, Clip_OutputUVI);
}

/* Clip against negative X plane */
static void GouraudTexturedPolygon_Norm_ClipWithNegativeX(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_NX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_NX_Test, Clip_NX_Lambda, Clip_NX_OutputXYZ, Clip_OutputUVI);
}

// GouraudTexturedPolygon_Wide_ClipWithNegativeX: clips a textured, Gouraud-shaded polygon against the wide frustum's side plane where x >= -2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithNegativeX(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_NX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_Wide_NX_Test, Clip_Wide_NX_Lambda, Clip_Wide_NX_OutputXYZ, Clip_OutputUVI);
}

/* Clip against positive Y plane*/
static void GouraudTexturedPolygon_Norm_ClipWithPositiveY(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_PY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_PY_Test, Clip_PY_Lambda, Clip_PY_OutputXYZ, Clip_OutputUVI);
}

// GouraudTexturedPolygon_Wide_ClipWithPositiveY: clips a textured, Gouraud-shaded polygon against the wide frustum's top or bottom plane where y <= 2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithPositiveY(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_PY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Wide_PY_Test, Clip_Wide_PY_Lambda, Clip_Wide_PY_OutputXYZ, Clip_OutputUVI);
}

/* Clip against negative Y plane*/
static void GouraudTexturedPolygon_Norm_ClipWithNegativeY(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_NY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_NY_Test, Clip_NY_Lambda, Clip_NY_OutputXYZ, Clip_OutputUVI);
}

// GouraudTexturedPolygon_Wide_ClipWithNegativeY: clips a textured, Gouraud-shaded polygon against the wide frustum's top or bottom plane where -y <= 2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithNegativeY(void)
{
	RENDERVERTEX *curVertexPtr = (RenderPolygon.Vertices);
	RENDERVERTEX *outputVerticesPtr = VerticesBuffer;
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_NY_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon((RenderPolygon.Vertices), Clip_Wide_NY_Test, Clip_Wide_NY_Lambda, Clip_Wide_NY_OutputXYZ, Clip_OutputUVI);
}

/* Clip against positive X plane */
static void GouraudTexturedPolygon_Norm_ClipWithPositiveX(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_PX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_PX_Test, Clip_PX_Lambda, Clip_PX_OutputXYZ, Clip_OutputUVI);
}

// GouraudTexturedPolygon_Wide_ClipWithPositiveX: clips a textured, Gouraud-shaded polygon against the wide frustum's side plane where x <= 2z, keeping what is inside.
static void GouraudTexturedPolygon_Wide_ClipWithPositiveX(void)
{
	RENDERVERTEX *curVertexPtr = VerticesBuffer;
	RENDERVERTEX *outputVerticesPtr = (RenderPolygon.Vertices);
	int verticesLeft = RenderPolygon.NumberOfVertices;
	int numberOfPointsOutputted=0;

#ifdef USE_FRUSTUM_CULL
	int curVertexInside = Clip_Wide_PX_Test(curVertexPtr);
#else
	int curVertexInside = 1;
#endif

	Clip_Polygon(VerticesBuffer, Clip_Wide_PX_Test, Clip_Wide_PX_Lambda, Clip_Wide_PX_OutputXYZ, Clip_OutputUVI);
}

// PolygonWithinFrustum: whether a polygon of the shape is drawn: 0 when it is marked not seen or faces away from the camera, 2 when
// all its corners are inside (no clipping), 1 when it is drawn and clipped. It fills RenderPolygon with its corners.
int PolygonWithinFrustum(POLYHEADER *polyPtr)
{
    char inFrustumFlag = 0;
   	char noClippingFlag = INSIDE_FRUSTUM;
	int *vertexNumberPtr = &polyPtr->Poly1stPt;

	if (polyPtr->PolyFlags & iflag_notvis)
		return 0;

	RenderPolygon.NumberOfVertices = 0;

	while (*vertexNumberPtr != kTerminationMarker)
	{
		int vertexNumber = *vertexNumberPtr++;

		inFrustumFlag |= FrustumFlagForVertex[vertexNumber];
		noClippingFlag &= FrustumFlagForVertex[vertexNumber];

		/* count the number of points in the polygon; this is used for all the loops that follow */
	   	RenderPolygon.NumberOfVertices++;
	}

#ifdef USE_FRUSTUM_CULL
	if (inFrustumFlag != INSIDE_FRUSTUM)
		return 0;
#endif

	/* at this point we know that the poly is inside the view frustum */

	/* if not a sprite, test direction of poly */
	if (!( (Global_ShapeHeaderPtr->shapeflags&ShapeFlag_Sprite) || (polyPtr->PolyFlags & iflag_no_bfc) ))
	{
		VECTORCH pop;
		VECTORCH *normalPtr = (VECTORCH*)(Global_ShapeNormals + polyPtr->PolyNormalIndex);

		if (Global_ODB_Ptr->ObMorphCtrl)
		{
			SHAPEHEADER *shape1Ptr;
			VECTORCH *shape1PointsPtr;
			VECTORCH *shape2PointsPtr;

			/* Set up the morph data */
			GetMorphDisplay(&MorphDisplay, Global_ODB_Ptr);

			shape1Ptr = MorphDisplay.md_sptr1;

			if (MorphDisplay.md_lerp == 0x0000)
			{
				shape1PointsPtr = (VECTORCH *)*shape1Ptr->points;
				pop = shape1PointsPtr[polyPtr->Poly1stPt];
			}
			else if (MorphDisplay.md_lerp == 0xffff)
			{
				SHAPEHEADER *shape2Ptr = MorphDisplay.md_sptr2;

				shape2PointsPtr = (VECTORCH *)*shape2Ptr->points;
				pop = shape2PointsPtr[polyPtr->Poly1stPt];
			}
			else
			{
				SHAPEHEADER *shape2Ptr = MorphDisplay.md_sptr2;

				shape1PointsPtr = (VECTORCH *)(*shape1Ptr->points);
				shape2PointsPtr = (VECTORCH *)(*shape2Ptr->points);

				VECTORCH vertex1 = shape1PointsPtr[polyPtr->Poly1stPt];
				VECTORCH vertex2 = shape2PointsPtr[polyPtr->Poly1stPt];

				if ((vertex1.vx == vertex2.vx && vertex1.vy == vertex2.vy && vertex1.vz == vertex2.vz))
				{
					pop = vertex1;
				}
				else
				{
					/* KJL 15:27:20 05/22/97 - I've changed this to speed things up, If a vertex
					component has a magnitude greater than 32768 things will go wrong. */
					pop.vx = vertex1.vx + (((vertex2.vx-vertex1.vx)*MorphDisplay.md_lerp)>>16);
					pop.vy = vertex1.vy + (((vertex2.vy-vertex1.vy)*MorphDisplay.md_lerp)>>16);
					pop.vz = vertex1.vz + (((vertex2.vz-vertex1.vz)*MorphDisplay.md_lerp)>>16);
				}
			}
		}

		/* Get the 1st polygon point as the POP */
		VECTORCH *pointsArray = Global_ShapePoints;
		pop = pointsArray[polyPtr->Poly1stPt];
	
		pop.vx -= LocalView.vx;
		pop.vy -= LocalView.vy;
		pop.vz -= LocalView.vz;

		if (Dot(&pop, normalPtr) > 0) {
			return 0;
		}
	}

	if (noClippingFlag == INSIDE_FRUSTUM) {
		return 2;
	}

	/* yes, we need to draw poly */
	return 1;
}

#if 0
// PolygonShouldBeDrawn: compiled out (#if 0). Nothing calls it.
int PolygonShouldBeDrawn(POLYHEADER *polyPtr)
{

	/* at this point we know that the poly is inside the view frustum */
	if (polyPtr->PolyFlags & iflag_notvis)
		return 0;

	/* if not a sprite, test direction of poly */
	if (!( (Global_ShapeHeaderPtr->shapeflags&ShapeFlag_Sprite) || (polyPtr->PolyFlags & iflag_no_bfc) ))
	{
		/* KJL 16:49:14 7/10/97 -

		***** MORPHED NORMALS SUPPORT NOT YET ADDED *****

		*/
		VECTORCH pop;
		VECTORCH *normalPtr = (VECTORCH*)(Global_ShapeNormals + polyPtr->PolyNormalIndex);
		VECTORCH *pointsArray = Global_ShapePoints;
		/* Get the 1st polygon point as the POP */

		pop.vx = pointsArray[polyPtr->Poly1stPt].vx - LocalView.vx;
		pop.vy = pointsArray[polyPtr->Poly1stPt].vy - LocalView.vy;
		pop.vz = pointsArray[polyPtr->Poly1stPt].vz - LocalView.vz;

		if (Dot(&pop, normalPtr)>0)
			return 0;
	}
	{
		int *vertexNumberPtr = &polyPtr->Poly1stPt;
		if (vertexNumberPtr[3] == Term)
		{
			RenderPolygon.NumberOfVertices = 3;
		}
		else
		{
			RenderPolygon.NumberOfVertices = 4;
		}
	}

	return 2;
}
#endif

/* KJL 16:18:59 7/7/97 - simple vertex test to be used in first
pass of subdividing code */
static int VertexWithin_Norm_Frustum(RENDERVERTEX *vertexPtr)
{
	int vertexFlag = 0;

#ifdef USE_FRUSTUM_CULL

	if (Clip_Z_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

	if (Clip_PX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

	if (Clip_NX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

	if (Clip_PY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

	if (Clip_NY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;

#else

//	if (Clip_Z_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

//	if (Clip_PX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

//	if (Clip_NX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

//	if (Clip_PY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

//	if (Clip_NY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;
#endif



	return vertexFlag;
}

// VertexWithin_Wide_Frustum: VertexWithinFrustum for the wide frustum. With USE_FRUSTUM_CULL off, as built, every plane is said to hold the corner.
static int VertexWithin_Wide_Frustum(RENDERVERTEX *vertexPtr)
{
	int vertexFlag = 0;

#ifdef USE_FRUSTUM_CULL

	if (Clip_Z_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

	if (Clip_Wide_PX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

	if (Clip_Wide_NX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

	if (Clip_Wide_PY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

	if (Clip_Wide_NY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;

#else

//	if (Clip_Z_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

//	if (Clip_Wide_PX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

//	if (Clip_Wide_NX_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

//	if (Clip_Wide_PY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

//	if (Clip_Wide_NY_Test(vertexPtr))
		vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;
#endif

	return vertexFlag;
}


/* KJL 15:32:52 7/17/97 - Test to see if an object is in the view frustum */
static int ObjectWithin_Norm_Frustum(DISPLAYBLOCK *dbPtr)
{

#ifndef USE_FRUSTUM_CULL
	return 1; // bjd
#endif

#if FAR_Z_CLIP
	if (dbPtr->ObView.vz - dbPtr->ObShapeData->shaperadius <= FAR_Z_CLIP_RANGE)
#endif
	if (dbPtr->ObView.vz + dbPtr->ObShapeData->shaperadius >= ZCLIPPINGVALUE)
	{
		/* scale radius by square root of 2 */
		int radius = MUL_FIXED(92682, dbPtr->ObShapeData->shaperadius);

		if ((dbPtr->ObView.vx-dbPtr->ObView.vz)<=radius)
			if ((-dbPtr->ObView.vx-dbPtr->ObView.vz)<=radius)
				if ((dbPtr->ObView.vy-dbPtr->ObView.vz)<=radius)
					if ((-dbPtr->ObView.vy-dbPtr->ObView.vz)<=radius)
						return 1;
	}
	return 0;
}

// ObjectCompletelyWithin_Norm_Frustum: whether an object lies wholly inside the normal frustum, by its sphere; with USE_FRUSTUM_CULL off, as built, always yes.
static int ObjectCompletelyWithin_Norm_Frustum(DISPLAYBLOCK *dbPtr)
{

#ifndef USE_FRUSTUM_CULL
	return 1; // bjd
#endif

 //	LOCALASSERT(dbPtr->ObShapeData->shaperadius);
	if (dbPtr->ObView.vz-dbPtr->ObShapeData->shaperadius>=ZCLIPPINGVALUE)
	{
		/* scale radius by square root of 2 */
		int radius = MUL_FIXED(92682,dbPtr->ObShapeData->shaperadius);

		if ((dbPtr->ObView.vz-dbPtr->ObView.vx)>=radius)
			if ((dbPtr->ObView.vz+dbPtr->ObView.vx)>=radius)
				if ((dbPtr->ObView.vz-dbPtr->ObView.vy)>=radius)
					if ((dbPtr->ObView.vz+dbPtr->ObView.vy)>=radius)
						return 1;
	}
	return 0;
}

// ObjectCompletelyWithin_Wide_Frustum: for the wide frustum the answer is always no, so its objects are always clipped.
static int ObjectCompletelyWithin_Wide_Frustum(DISPLAYBLOCK *dbPtr)
{
	return 0;
}

// ObjectWithin_Wide_Frustum: whether an object can be in the wide frustum, by its sphere; with USE_FRUSTUM_CULL off, as built, always yes.
static int ObjectWithin_Wide_Frustum(DISPLAYBLOCK *dbPtr)
{

#ifndef USE_FRUSTUM_CULL
	return 1; // bjd
#endif

	if (dbPtr->ObView.vz+dbPtr->ObShapeData->shaperadius>=ZCLIPPINGVALUE)
	{
		/* scale radius by square root of 5 */
		int radius = MUL_FIXED(146543,dbPtr->ObShapeData->shaperadius);

		if ((dbPtr->ObView.vx-2*dbPtr->ObView.vz)<=radius)
			if ((-dbPtr->ObView.vx-2*dbPtr->ObView.vz)<=radius)
				if ((dbPtr->ObView.vy-2*dbPtr->ObView.vz)<=radius)
					if ((-dbPtr->ObView.vy-2*dbPtr->ObView.vz)<=radius)
						return 1;
	}
	return 0;
}


// FrustumFlagForVertex: each corner's INSIDE_FRUSTUM_ flags, by its number in the shape (TestVerticesWithFrustum).
char FrustumFlagForVertex[maxrotpts];

// TestVerticesWith_Norm_Frustum: each corner's INSIDE_FRUSTUM_ flags for the normal frustum, into FrustumFlagForVertex.
void TestVerticesWith_Norm_Frustum(void)
{
	int v = Global_ShapeHeaderPtr->numpoints;

	GLOBALASSERT(v>0);

	while (v--)
	{
		char vertexFlag = 0;

#if FAR_Z_CLIP
		if(ZCLIPPINGVALUE <= RotatedPts[v].vz && RotatedPts[v].vz<=FAR_Z_CLIP_RANGE)
#else

	#ifdef USE_FRUSTUM_CULL
		if(ZCLIPPINGVALUE <= RotatedPts[v].vz)
	#endif

#endif

#ifdef USE_FRUSTUM_CULL

		vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

		if(-RotatedPts[v].vx <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

		if(RotatedPts[v].vx <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

		if(-RotatedPts[v].vy <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

		if(RotatedPts[v].vy <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;

#else
		vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

//		if(-RotatedPts[v].vx <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

//		if(RotatedPts[v].vx <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

//		if(-RotatedPts[v].vy <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

//		if(RotatedPts[v].vy <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;

#endif
		FrustumFlagForVertex[v] = vertexFlag;
	}
}

// TestVerticesWith_Wide_Frustum: the same for the wide frustum.
void TestVerticesWith_Wide_Frustum(void)
{
	int v = Global_ShapeHeaderPtr->numpoints;

	GLOBALASSERT(v>0);

	while (v--)
	{
		char vertexFlag = 0;

#ifdef USE_FRUSTUM_CULL

		if (ZCLIPPINGVALUE <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

		if (-RotatedPts[v].vx <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

		if (RotatedPts[v].vx <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

		if (-RotatedPts[v].vy <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

		if (RotatedPts[v].vy <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;

#else

//		if(ZCLIPPINGVALUE <= RotatedPts[v].vz)
			vertexFlag |= INSIDE_FRUSTUM_Z_PLANE;

//		if(-RotatedPts[v].vx <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_PX_PLANE;

//		if(RotatedPts[v].vx <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_NX_PLANE;

//		if(-RotatedPts[v].vy <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_PY_PLANE;

//		if(RotatedPts[v].vy <= RotatedPts[v].vz*2)
			vertexFlag |= INSIDE_FRUSTUM_NY_PLANE;

#endif

		FrustumFlagForVertex[v] = vertexFlag;
	}
}



// QuadWithinFrustum: whether the four corners in VerticesBuffer need clipping: 2 for none. With USE_FRUSTUM_CULL off, as built,
// it gives 2 at once and the card clips.
int QuadWithinFrustum(void)
{
	char inFrustumFlag;
	char noClippingFlag;

#ifndef USE_FRUSTUM_CULL
	return 2; // bjd
#endif

    inFrustumFlag=0;
   	noClippingFlag=INSIDE_FRUSTUM;

	{
		int vertexFlag = VertexWithinFrustum(&VerticesBuffer[0]);
		inFrustumFlag |= vertexFlag;
		noClippingFlag &= vertexFlag;
	}
	{
		int vertexFlag = VertexWithinFrustum(&VerticesBuffer[1]);
		inFrustumFlag |= vertexFlag;
		noClippingFlag &= vertexFlag;
	}
	{
		int vertexFlag = VertexWithinFrustum(&VerticesBuffer[2]);
		inFrustumFlag |= vertexFlag;
		noClippingFlag &= vertexFlag;
	}
	{
		int vertexFlag = VertexWithinFrustum(&VerticesBuffer[3]);
		inFrustumFlag |= vertexFlag;
		noClippingFlag &= vertexFlag;
	}

	if (inFrustumFlag != INSIDE_FRUSTUM) return 0;
	if (noClippingFlag == INSIDE_FRUSTUM) return 2;

	/* yes, we need to draw poly */
	return 1;
}

// TriangleWithinFrustum: the same for three corners.
int TriangleWithinFrustum(void)
{
	char inFrustumFlag;
	char noClippingFlag;

#ifndef USE_FRUSTUM_CULL
	return 2; // bjd
#endif

    inFrustumFlag=0;
   	noClippingFlag=INSIDE_FRUSTUM;

	{
		int vertexFlag = VertexWithinFrustum(&VerticesBuffer[0]);
		inFrustumFlag |= vertexFlag;
		noClippingFlag &= vertexFlag;
	}
	{
		int vertexFlag = VertexWithinFrustum(&VerticesBuffer[1]);
		inFrustumFlag |= vertexFlag;
		noClippingFlag &= vertexFlag;
	}
	{
		int vertexFlag = VertexWithinFrustum(&VerticesBuffer[2]);
		inFrustumFlag |= vertexFlag;
		noClippingFlag &= vertexFlag;
	}

	if (inFrustumFlag != INSIDE_FRUSTUM) return 0;
	if (noClippingFlag == INSIDE_FRUSTUM) return 2;

	/* yes, we need to draw poly */
	return 1;
}

#endif