// AvP port by Barry Duncan.
// Modified 2026-11-14 for the AvP port:
//   DrawFilledOutlines, the level editor's switch to draw each solid polygon's outline over it (see d3d_render.cpp)
// Modified 2026-11-07 for the AvP port:
//   each light on the list carries a lamp's own aim, so other marines' lamps can point their own way
// Modified 2026-11-04 for the AvP port:
//   a polygon says which shape it came from, for -shadowshoot
//   up to 20 steady and 12 brief lights can cast shadows, where it was 8 and 4
// added the kinds of polygon the shadow toy keeps, and how many lights it handles.
#ifndef _included_d3d_render_h_ /* Is this your first time? */
#define _included_d3d_render_h_ 1

#include "kshape.h"

// The corners of a particle, as the Direct3D 9 renderer lays them out (d3_func.h): named here only, for D3D_Particle_Output below. (Modified
// 2026-12-15 for the AvP port: this header took in all of d3_func.h, and with it Direct3D 9, in every file that includes it.)
struct PARTICLEVERTEX;

// The shadow toy keeps a copy of each polygon it may need at the end of the frame, and each copy has one of these kinds,
// which says what that polygon may do. The collector in kshape.cpp chooses the kind. The shadow pass in d3d_render.cpp obeys it.
enum ToyCasterKind
{
	kToyCasterLevel = 0,        // part of the level, such as a wall or a door: casts a shadow, and shadows fall on it
	kToyCasterObject = 1,       // a placed object, such as a crate or a machine: the same
	kToyCasterModel = 2,        // a body part of a model, such as an alien: the same
	kToyCasterCloaked = 3,      // a cloaked Predator: casts only a faint shadow
	kToyCasterCastOnly = 4,     // a wall that wasn't drawn this frame: casts a shadow, and is never drawn by the shadow pass
	kToyCasterKinds = 5
};

// How many lights can cast shadows in one frame. Steady lights are lamps and flares. Brief lights are muzzle flashes, fires
// and explosions, which get places of their own, so that one can't push out a steady light and make that light's shadows jump.
// Nothing on the graphics card is sized by these, because each light is drawn on its own. What more lights cost is time: each lit light needs
// its own prisms, stencil and mask. The store of kept prisms has its own limit, and d3d_render.cpp checks that it's enough.
enum
{
	kToyMostSteadyLights = 20,
	kToyMostBriefLights = 12,
	kToyMostLights = kToyMostSteadyLights + kToyMostBriefLights,

	// each light is 17 numbers: x y z, range, red green blue, its kind (0 baked into the walls, 1 live, in the game's lighting,
	// 2 live, added per pixel), then 1 if it's lit the way the game lights it, or 0 for the look chosen for flares, then its place in
	// the world, then 1 if it's one of the lamps drawn from several positions, then a lamp's aim. The first x y z is the same place in the
	// numbers the shaders use.
	kToyLightFloats = 17,
	kToyLightWorld = 9,
	kLightManyPositions = 12,

	// A lamp's aim, 4 numbers, which the shaders get as LampAim (see avpx/shaders/hlsl/lightShapes.fxh). The player's own lamp says how far its aim is
	// from where he's looking, across and down, with 0 last. Any other lamp gives the way it points, in the shaders' numbers, with 1 last.
	// Every other light leaves them at 0.
	kToyLightAim = 13,

	// The furthest a light counts as reaching, in the game's units. A shadow has to end well inside the far plane, or the
	// stencil can't count it. A level can ask for more: 1,024,900 is in the stock levels.
	kToyMostRange = 100000
};

// Where a polygon came from, for the report. sh_name is never filled in, so a shape is named by its number, and its place finds it in the level file.
struct CasterSource
{
	int shapeNumber;
	int place[3];
	int behaviour;     // what the object is, from AVP_BEHAVIOUR_TYPE, or -1 for a piece of the level with no owner
	const char *why;   // why its plane is worked out from its corners. Always a fixed piece of text
};

// What a polygon brings with it to ToyShadows_AddCaster, besides its corners.
struct CasterFacts
{
	const float *storedPlane;   // its plane if its shape keeps one: an arrow and a distance, four numbers, in the world's numbers. If not, it's empty
	bool twoSided;              // the game shows both sides of it
	bool drawn;                 // the game is drawing it this frame. Only asked on a report frame
	int keptGroup;              // which group its prisms are kept with, from ShadowGroup_Start, or -1
	int polygonNumber;          // its place in its shape
	const CasterSource *source; // only read for a polygon that's drawn
	const void *shape;          // its shape. Only -shadowshoot asks, and it's only ever compared
};

// A place on the list can have nothing in it, and a lamp that's dark for the moment keeps its place: see ToyShadows_ChooseLights. Neither has
// any colour, so nothing it did could be seen, and everything that goes through the list steps over it.
inline bool LightOnListIsDark(const float *light)
{
	return light[4] <= 0.0f && light[5] <= 0.0f && light[6] <= 0.0f;
}

// The level editor's Filled polyline switch: 1 draws each solid polygon's outline over it, 0 (the game's own way) draws each polygon
// once. Only the editor sets it.
extern int DrawFilledOutlines;

// The outlines' colour, 0xRRGGBB: white unless the editor asks for another. Only the low 24 bits are read.
extern int DrawFilledOutlinesColour;

// 1: the outlines' colour in the level's own light (times each corner's light); 0, the default: the colour as it is
extern int DrawFilledOutlinesLit;

// The outlines' depth bias (D3DRS_DEPTHBIAS), negative toward the camera. Default -0.00001f: the outlines as they always were. Only the editor sets it.
extern float DrawFilledOutlinesDepthBias;

// D3D_DrawBackdrop: the sky behind the level, drawn first (d3d_render.cpp).
extern void D3D_DrawBackdrop();
char const *D3D_BackdropWay();   // what the last D3D_DrawBackdrop did, in words (2026-12-14)
// PostLandscapeRendering: what each level draws after its own polygons: its water, waterfalls and the like (none in the echo mode).
extern void PostLandscapeRendering();
// D3D_DrawWaterTest: the water a module has as the original levels lay it (genshd1's pool, in its module "05").
extern void D3D_DrawWaterTest(MODULE *testModulePtr);

// D3D_ZBufferedCloakedPolygon_Output: a polygon of a cloaked body onto the main list.
extern void D3D_ZBufferedCloakedPolygon_Output         (POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);
// D3D_ZBufferedGouraudTexturedPolygon_Output: a textured, Gouraud-shaded polygon onto the main list; shapePolygon is its number in
// the shape, -1 for none.
extern void D3D_ZBufferedGouraudTexturedPolygon_Output (POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr, int shapePolygon = -1);
// D3D_ZBufferedGouraudPolygon_Output: an untextured, Gouraud-shaded polygon onto the main list.
extern void D3D_ZBufferedGouraudPolygon_Output         (POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr, int shapePolygon = -1);
// D3D_ZBufferedTexturedPolygon_Output: a textured polygon with no shading onto the main list.
extern void D3D_ZBufferedTexturedPolygon_Output        (POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);
// D3D_PredatorThermalVisionPolygon_Output: a polygon in the Predator's heat vision onto the main list, with no picture.
extern void D3D_PredatorThermalVisionPolygon_Output    (POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);
// D3D_BackdropPolygon_Output: declared only: nothing defines or calls it.
extern void D3D_BackdropPolygon_Output                 (POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);
// D3D_SkyPolygon_Output: one polygon of the sky.
extern void D3D_SkyPolygon_Output                      (POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);
// D3D_SkyMesh_Output: the sky's whole mesh at once: its corners and its triangles.
extern void D3D_SkyMesh_Output                         (POLYHEADER *inputPolyPtr, RENDERVERTEX const *corners, uint32_t numCorners, uint16_t const *triangles, uint32_t numIndices);
// D3D_Decal_Output: a decal (a mark laid over a surface).
extern void D3D_Decal_Output                           (DECAL *decalPtr,   RENDERVERTEX *renderVerticesPtr);
// D3D_Particle_Output: a particle onto the particle list.
static void D3D_Particle_Output                        (PARTICLE *particlePtr, PARTICLEVERTEX *renderVerticesPtr);
// D3D_DrawParticle_Rain: one of the game's own raindrops, a streak from where it was to where it is.
extern void D3D_DrawParticle_Rain                      (PARTICLE *particlePtr, VECTORCH *prevPositionPtr);

// D3D_Rectangle: a box on the screen in one colour, glowing (added to what is there).
void D3D_Rectangle(int x0, int y0, int x1, int y1, int r, int g, int b, int a);
// DrawMenuTextGlow: the glow behind a menu's text.
extern void DrawMenuTextGlow(uint32_t topLeftX, uint32_t topLeftY, uint32_t size, uint32_t alpha);
// D3D_RenderHUDString: a line of the HUD's text at a place, in a colour; nothing for no text.
extern void D3D_RenderHUDString(char *stringPtr, int x, int y, int colour);

// D3D_DecalSystem_Setup: does nothing now (its body is commented out).
extern void D3D_DecalSystem_Setup();
// D3D_DecalSystem_End: does nothing now (its body is commented out).
extern void D3D_DecalSystem_End();

// Added 2026-11-09 for the AvP port (#177): see-through polygons between these two don't write depth (d3d_render.cpp)
extern void D3D_SeeThroughWithoutDepth_Begin();
// D3D_SeeThroughWithoutDepth_End: the end of that stretch.
extern void D3D_SeeThroughWithoutDepth_End();

// D3D_FadeDownScreen: black over the screen, darker as brightness falls.
extern void D3D_FadeDownScreen(int brightness, int colour);
// D3D_PlayerOnFireOverlay: the flames over the screen while the player burns.
extern void D3D_PlayerOnFireOverlay();

// D3D_DrawWaterPatch: one tile of the game's own water (a 16 by 16 mesh) at a place.
void D3D_DrawWaterPatch(int xOrigin, int yOrigin, int zOrigin);
// D3D_DrawWaterFall: a waterfall's spray from a place, as many drops as this frame's time asks.
void D3D_DrawWaterFall(int xOrigin, int yOrigin, int zOrigin);
// D3D_DrawMoltenMetalMesh_Unclipped: the water (or molten metal) mesh worked out last onto the main list.
void D3D_DrawMoltenMetalMesh_Unclipped();
// D3D_OutputTriangles: declared only: nothing defines or calls it.
static void D3D_OutputTriangles();

// ThisFramesRenderingHasBegun: the start of a frame's drawing.
void ThisFramesRenderingHasBegun();
// ThisFramesRenderingHasFinished: its end.
void ThisFramesRenderingHasFinished();
// Whether a frame is open now: begun, and not yet finished. Added 2026-11-10 for the AvP port (#202), so a screen that draws
// frames of its own can close an open one first, and only one that's open.
bool ThisFramesRenderingIsOpen();

// How far down the screen the -dev tag at the top right can reach, in pixels, with every line it can have: 0 when it isn't shown (no -dev,
// or F7 turned it off). Anything else drawn at the top right goes below this, so the two never overlap.
// Modified 2026-11-09 for the AvP port: so the relay's line in play sits under the tag (online_screens_page.cpp).
int ShadowStatus_Bottom();

// D3D_DrawSliderBar: an options menu slider's bar.
extern void D3D_DrawSliderBar(int x, int y, int alpha);
// D3D_DrawSlider: the knob that slides along it.
extern void D3D_DrawSlider(int x, int y, int alpha);
// D3D_FadeDownScreen: declared again (above).
extern void D3D_FadeDownScreen(int brightness, int colour);

// D3D_Rectangle: declared again (above).
void D3D_Rectangle(int x0, int y0, int x1, int y1, int r, int g, int b, int a);

/*extern*/ void CheckWireFrameMode(int shouldBeOn);

// InitForceField: declared only: its body in kshape.cpp is under #if 0 and not built, and its one call (particle.cpp) is commented out.
extern void InitForceField();

// How bright the level's stars are drawn, 0 to 1: as asked at the console (SKYSTARS), or as the sun leaves them (d3d_render.cpp)
float SkyLook_StarsShown();

#endif
