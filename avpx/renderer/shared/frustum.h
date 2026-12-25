// Modified 2026-11-07 for the AvP port:
//   DecalWithinFrustum is gone: nothing called it (see frustum.cpp)
#ifndef _frustum_h_ /* Is this your first time? */
#define _frustum_h_ 1

#include "kshape.h"
/*
 * KJL 15:13:43 7/17/97 - frustum.h
 *
 * function prototypes & pointers for things connected
 * to the view frustum and clipping
 *
 */

// FrustumType: which frustum the clipping uses: the normal one, or the wide one (2z in place of z), which avpx/game/player/vision.cpp and avpx/game/hud/hud.cpp choose at times.
enum FrustumType
{
	FRUSTUM_TYPE_NORMAL,
	FRUSTUM_TYPE_WIDE
};

// SetFrustumType: makes every clip and test pointer the normal frustum's or the wide one's (avpx/game/player/vision.cpp, avpx/game/hud/hud.cpp).
extern void SetFrustumType(enum FrustumType frustumType);

/* GOURAUD POLYGON CLIPPING */
extern void GouraudPolygon_ClipWithZ(void);
// GouraudPolygon_ClipWithNegativeX: the clip of a Gouraud-shaded polygon (light by corner) against its side plane (x >= -z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudPolygon_ClipWithNegativeX)(void);
// GouraudPolygon_ClipWithPositiveY: the clip of a Gouraud-shaded polygon (light by corner) against its top or bottom plane (y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudPolygon_ClipWithPositiveY)(void);
// GouraudPolygon_ClipWithNegativeY: the clip of a Gouraud-shaded polygon (light by corner) against its top or bottom plane (-y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudPolygon_ClipWithNegativeY)(void);
// GouraudPolygon_ClipWithPositiveX: the clip of a Gouraud-shaded polygon (light by corner) against its side plane (x <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudPolygon_ClipWithPositiveX)(void);

/* TEXTURED POLYGON CLIPPING */
extern void TexturedPolygon_ClipWithZ(void);
// TexturedPolygon_ClipWithNegativeX: the clip of a textured polygon against its side plane (x >= -z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*TexturedPolygon_ClipWithNegativeX)(void);
// TexturedPolygon_ClipWithPositiveY: the clip of a textured polygon against its top or bottom plane (y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*TexturedPolygon_ClipWithPositiveY)(void);
// TexturedPolygon_ClipWithNegativeY: the clip of a textured polygon against its top or bottom plane (-y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*TexturedPolygon_ClipWithNegativeY)(void);
// TexturedPolygon_ClipWithPositiveX: the clip of a textured polygon against its side plane (x <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*TexturedPolygon_ClipWithPositiveX)(void);

/* GOURAUD TEXTURED POLYGON CLIPPING */
extern void GouraudTexturedPolygon_ClipWithZ(void);
// GouraudTexturedPolygon_ClipWithNegativeX: the clip of a textured, Gouraud-shaded polygon against its side plane (x >= -z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudTexturedPolygon_ClipWithNegativeX)(void);
// GouraudTexturedPolygon_ClipWithPositiveY: the clip of a textured, Gouraud-shaded polygon against its top or bottom plane (y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudTexturedPolygon_ClipWithPositiveY)(void);
// GouraudTexturedPolygon_ClipWithNegativeY: the clip of a textured, Gouraud-shaded polygon against its top or bottom plane (-y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudTexturedPolygon_ClipWithNegativeY)(void);
// GouraudTexturedPolygon_ClipWithPositiveX: the clip of a textured, Gouraud-shaded polygon against its side plane (x <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudTexturedPolygon_ClipWithPositiveX)(void);

/* FRUSTUM TESTS */
extern int PolygonWithinFrustum(POLYHEADER *polyPtr);
// PolygonShouldBeDrawn: compiled out in frustum.cpp (#if 0); nothing calls it.
extern int PolygonShouldBeDrawn(POLYHEADER *polyPtr);
// ObjectWithinFrustum: whether an object can be in the frustum, the normal one's or the wide one's.
extern int (*ObjectWithinFrustum)(DISPLAYBLOCK *dbPtr);
// ObjectCompletelyWithinFrustum: the test of whether an object lies wholly inside the frustum, the normal one's or the wide one's.
extern int (*ObjectCompletelyWithinFrustum)(DISPLAYBLOCK *dbPtr);
// VertexWithinFrustum: which of the frustum's planes a corner is inside, as INSIDE_FRUSTUM_ flags (frustum.h).
extern int (*VertexWithinFrustum)(RENDERVERTEX *vertexPtr);
// TestVerticesWithFrustum: fills FrustumFlagForVertex for every corner of the shape being drawn.
extern void (*TestVerticesWithFrustum)(void);

// QuadWithinFrustum: whether the four corners in VerticesBuffer need clipping: 2 for none. With USE_FRUSTUM_CULL off, as built,
// it gives 2 at once and the card clips.
extern int QuadWithinFrustum(void);
// TriangleWithinFrustum: the same for three corners.
extern int TriangleWithinFrustum(void);

// GouraudTexturedPolygon_ClipWithZ: clips a textured, Gouraud-shaded polygon against the near plane (z >= 4).
void GouraudTexturedPolygon_ClipWithZ(void);

/* GOURAUD TEXTURED POLYGON CLIPPING */
extern void (*GouraudTexturedPolygon_ClipWithNegativeX)(void);
// GouraudTexturedPolygon_ClipWithPositiveY: the clip of a textured, Gouraud-shaded polygon against its top or bottom plane (y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudTexturedPolygon_ClipWithPositiveY)(void);
// GouraudTexturedPolygon_ClipWithNegativeY: the clip of a textured, Gouraud-shaded polygon against its top or bottom plane (-y <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudTexturedPolygon_ClipWithNegativeY)(void);
// GouraudTexturedPolygon_ClipWithPositiveX: the clip of a textured, Gouraud-shaded polygon against its side plane (x <= z; 2z in place of z with the wide frustum), as SetFrustumType chose.
extern void (*GouraudTexturedPolygon_ClipWithPositiveX)(void);

/* pass a pointer to a vertex to be tested; results are returned in an int,
using the following defines */
#define INSIDE_FRUSTUM_Z_PLANE		1
#define INSIDE_FRUSTUM_PX_PLANE		2
#define INSIDE_FRUSTUM_NX_PLANE		4
#define INSIDE_FRUSTUM_PY_PLANE		8
#define INSIDE_FRUSTUM_NY_PLANE		16
#define INSIDE_FRUSTUM				31

// FrustumFlagForVertex: each corner's INSIDE_FRUSTUM_ flags, by its number in the shape (TestVerticesWithFrustum).
extern char FrustumFlagForVertex[maxrotpts];

#endif
