#ifndef _kshape_h_ /* Is this your first time? */
#define _kshape_h_ 1

#include "particle.h"
#include "renderStates.h"   // TRANSLUCENCY_TYPE: an enum has to be declared before a member can be of it (added 2026-12-15 for the AvP port)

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

} RENDERVERTEX;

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

} COLOURINTENSITIES;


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

} RENDERPOLYGON;

extern RENDERVERTEX VerticesBuffer[9];
extern RENDERPOLYGON RenderPolygon;




enum LIGHTING_MODEL_ID
{
	LIGHTING_MODEL_STANDARD,
	LIGHTING_MODEL_HIERARCHICAL,
	LIGHTING_MODEL_PRELIT,
};



extern void InitialiseLightIntensityStamps(void);

extern int FindHeatSourcesInHModel(DISPLAYBLOCK *dispPtr);

extern void TranslationSetup(void);
extern void TranslatePointIntoViewspace(VECTORCH *pointPtr);

extern void RenderDecal(DECAL *decalPtr);
extern void RenderParticle(PARTICLE *particlePtr);

/* KJL 16:17:13 11/02/98 - heat source containment */
typedef struct
{
	VECTORCH Position;
} HEATSOURCE;

#define MAX_NUMBER_OF_HEAT_SOURCES 10
extern HEATSOURCE HeatSourceList[];
extern int NumberOfHeatSources;
extern int TripTasticPhase;

#define MIRRORING_ON 1

#if MIRRORING_ON
extern bool MirroringActive;
extern int MirroringAxis;
#endif

#endif
