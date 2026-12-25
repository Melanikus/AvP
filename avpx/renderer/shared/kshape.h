#ifndef _kshape_h_ /* Is this your first time? */
#define _kshape_h_ 1

#include "particle.h"
#include "renderStates.h"   // TRANSLUCENCY_TYPE: an enum has to be declared before a member can be of it (added 2026-12-15 for the AvP port)

// RENDERVERTEX: one corner of a polygon on its way to the screen: its place in the view, its place on the picture, its colour, its shine,
// its fog, and how squarely it faces the sun.
typedef struct
{
	/* base coords */
	int X;
	int Y;
	int Z;

	/* texels and intensity */
	int U;
	int V;

	/* coloured components */
	unsigned char R;
	unsigned char G;
	unsigned char B;

	/* alpha component */
	unsigned char A;

	/* specular colour */
	unsigned char SpecularR;
	unsigned char SpecularG;
	unsigned char SpecularB;

	/* fog component */
	unsigned char Fog;

	// how squarely the corner faces the sun, 0 (edge on, or away) to 255 (square on). Only the gun's and the hands' corners, on a frame the
	// sun lights them (kshape.cpp GunSunFacing); 0 on every other (added 2026-12-06 for the AvP port; a first look). Only the game's usual
	// light (VertexIntensity_Standard_Opt) writes it. Under another (full bright, or a cheat's: ChooseLightingModel) a corner keeps the last
	// value written there, so the gun can show an old facing: never one nothing wrote (the corner lists are globals), and only the look
	// changes
	unsigned char SunFacing;

} RENDERVERTEX;   // the name the game uses for it

// COLOURINTENSITIES: a corner's light, worked out once a drawing and kept with the stamp of that drawing, so the next polygon that
// shares the corner reads it back.
typedef struct
{
	/* stamp used for lazy evaluation */
	int Stamp;

	/* colour scalings */
	unsigned char R;
	unsigned char G;
	unsigned char B;

	/* specular colour */
	unsigned char SpecularR;
	unsigned char SpecularG;
	unsigned char SpecularB;

	/* fog component */
	unsigned char Fog;

	// the corner's SunFacing, kept with its light (added 2026-12-06 for the AvP port)
	unsigned char SunFacing;

} COLOURINTENSITIES;   // the name the game uses for it


// RENDERPOLYGON: the polygon being drawn: its corners, its nearest and farthest depth, its picture, whether it is textured, lit and
// shiny, and how it mixes.
typedef struct
{
	RENDERVERTEX Vertices[maxpolypts];

	unsigned int NumberOfVertices;

	unsigned int MinZ;
	unsigned int MaxZ;

	int ImageIndex;

	unsigned char IsTextured :1;
	unsigned char IsLit :1;
	unsigned char IsSpecularLit :1;
	enum TRANSLUCENCY_TYPE TranslucencyMode;

} RENDERPOLYGON;   // the name the game uses for it

// VerticesBuffer: the other list of corners the clipping writes into, in turn with RenderPolygon's (frustum.cpp).
extern RENDERVERTEX VerticesBuffer[9];
// RenderPolygon: the polygon being drawn now (kshape.cpp).
extern RENDERPOLYGON RenderPolygon;




// LIGHTING_MODEL_ID: how a shape's corners are lit: the standard sum, a model made of parts, or light already baked into it.
enum LIGHTING_MODEL_ID
{
	LIGHTING_MODEL_STANDARD,
	LIGHTING_MODEL_HIERARCHICAL,
	LIGHTING_MODEL_PRELIT,
};



// InitialiseLightIntensityStamps: every corner's light stamp set to 0 and the drawings' count started again, so nothing kept is read
// before it is worked out.
extern void InitialiseLightIntensityStamps(void);

// FindHeatSourcesInHModel: notes the hot places of a model made of parts, for the Predator's heat vision (avpx/engine/world/hmodel.cpp); it
// gives back 0.
extern int FindHeatSourcesInHModel(DISPLAYBLOCK *dispPtr);

// TranslationSetup: works out this frame's view of the world (ViewMatrix), from the camera.
extern void TranslationSetup(void);
// TranslatePointIntoViewspace: turns a point of the world into the view's numbers.
extern void TranslatePointIntoViewspace(VECTORCH *pointPtr);

// RenderDecal: adds a decal to the frame.
extern void RenderDecal(DECAL *decalPtr);
// RenderParticle: adds a particle to the frame.
extern void RenderParticle(PARTICLE *particlePtr);

/* KJL 16:17:13 11/02/98 - heat source containment */
typedef struct
{
	VECTORCH Position;
} HEATSOURCE;   // one hot place, for the heat vision

#define MAX_NUMBER_OF_HEAT_SOURCES 10
// HeatSourceList: this frame's hot places, NumberOfHeatSources of them, at most MAX_NUMBER_OF_HEAT_SOURCES.
extern HEATSOURCE HeatSourceList[];
extern int NumberOfHeatSources;   // how many of HeatSourceList are filled
// TripTasticPhase: how far the TRIPTASTIC cheat's colours have turned.
extern int TripTasticPhase;

#define MIRRORING_ON 1

#if MIRRORING_ON
// MirroringActive: the mirror is on (view.cpp, CheckIfMirroringIsRequired).
extern bool MirroringActive;
// MirroringAxis: twice the x of the mirror's plane: a point's x mirrors to this less it.
extern int MirroringAxis;
#endif

#endif
