/*KJL************************************************************************************
* kshape.c - replacement for all the pipeline stuff previously done in shape.c & clip.c *
************************************************************************************KJL*/
// AvP port by Barry Duncan.
// Modified 2026-11-18 for the AvP port:
//   the level editor's plain polygons (the file's engine type 2, inteng's kind 2 / 3; R_SetEditorDrawPolylines, the editor's flag): drawn in their own colour times the light (the
//   colour word's three low bytes, R G B), and one with iflag_nolight (I_ZB_Polygon, which the game leaves out) in its colour, as inteng draws them; the game's own untextured way
//   (the light's grey into red and green) is unchanged. The game never sets the flag
// Modified 2026-11-17 for the AvP port:
//   the level editor's lines (R_SetEditorDrawPolylines): a polygon the level loader made a line, because its picture can't be had (I_Polyline), is drawn as white lines, the way
//   inteng draws it, where the game leaves it out. The game never sets it
// Modified 2026-11-14 for the AvP port:
//   a point's light from the lights around it is only worked out for a light whose range is above 0, so it never divides by 0
// Modified 2026-11-07 for the AvP port:
//   two commented-out calls to DecalWithinFrustum are gone, with the function (see frustum.cpp)
//   the shoulder lamp's place on the light list carries its own aim, and whether it was a real light is worked out again each frame
//   other marines' lamps are gathered once a frame, as the lights are chosen, and the walls near their beams are kept as the level is drawn
//   with lights added per pixel and shadows on, the nearest of other marines' lamps are real lights, ahead of the level's lamps
//   with lights added per pixel, the player can turn the beams in the air off, and a lamp's pool is left out only where it's a real light
// Modified 2026-11-03 for the AvP port:
//   the thermal-vision blue fade far away uses Rebellion's original factor (4096) again; the 2021 value
//   overflowed;
//   Global_ShapePoints is declared as what it holds, a list of VECTORCH
// Modified 2026-11-04 for the AvP port:
//   the shadow code is told which polygons show both sides, and on a report frame which ones the game draws
//   the shadow code is told which shapes are staying still, so their prisms can be kept
//   the rule for a module that never moves is one function, which the static level uses too
//   a wall drawn from the fixed buffer is collected as a group, and its polygons can be read without being drawn
//   a shape the game places by the camera is never kept
//   -shadowshoot: finds the polygon under the crosshair, and a polygon says which shape it came from. Only the shoot tool asks, and that needs -dev
// Modified 2026-11-05 for the AvP port:
//   with Gouraud lighting, a flare's shadow takes only what the flare really gave, and lamps alone are drawn from several positions
//   with the shadow volumes off, nothing is collected for casting, and the shadow code is only told that the world was drawn
//   the marine's shoulder lamp is a real light on the chosen list, when lights are added per pixel
// Modified 2026-11-06 for the AvP port:
//   can say what shape is being drawn, for the NORMAL LINES view's log
// Modified 2026-11-06 for the AvP port:
//   up to 20 steady and 12 brief lights are chosen, and the choosing counts what became of each light, for the log
// Modified 2026-11-06 for the AvP port:
//   only the map's lights you can see take a place on the shadow list, unless SHADOWAMBIENT says otherwise. See light_choice.h
//   up to 20 steady and 12 brief lights are chosen, and the choosing counts what became of each light, for the log
//   the lights that get a place are the ones that put the most light on what's on screen, not the nearest. See light_choice.h
//   the list of see-through polygons leaves out what doesn't fit, where only an assert stood before, and a texture animation sequence a shape doesn't have is no longer looked for past the end of its list
// Modified 2026-11-07 for the AvP port:
//   when you play the alien, a marine's glow no longer reads his details as if he were another player's stand-in.
//   Found while reading Bobblen's avp-forever fork
// Modified 2026-11-08 for the AvP port:
//   when you play the alien, facehuggers and the queen glow in the alien colour, in a network game too, and so do parts
//   blown off them. Found through Bobblen's avp-forever (commit 12e3cd1), rewritten
//   an animated texture's corners between two frames are worked out in 16.16 again, exactly, so flowing ones move smoothly (#97).
//   See texture_animation.h
// Modified 2026-12-01 for the AvP port:
//   a display block with no shape behind its number is drawn as nothing (AddShape), and so is a part of a model (AddHierarchicalShape)
// Modified 2026-12-06 for the AvP port:
//   each corner of the gun and the hands says how squarely it faces the sun (GunSunFacing; a first look), for d3d_render.cpp's THE SUN ON THE GUN
// Modified 2026-12-08 for the AvP port:
//   GunSunFacing's sum is gun_sun.h's GunSun_Facing, the same sum, so a test can reach it (tests/gun_sun_test.cpp)
// Modified 2026-12-09 for the AvP port:
//   the level editor's plain polygon is white on the screens where inteng paints every level shape white (R_SetEditorPlainWhite), not in its own colour
#include "3dc.h"
#include "surface_normals.h"
#include "static_scene.h"
#include "logstring.h"
#include "texture_animation.h"
#include <math.h>
#include <vector>
#include <algorithm>
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "chunk_textures.h"
#include "kshape.h"
#include "gun_sun.h"
#include "pixel_lights.h"
#include "sun_light.h"
#include "shoulder_lamp.h"
#include "other_lamps.h"
#include "lamp_pick.h"
#include "lamp_volume.h"
#include "shadow_reach.h"
#include "frame_timing.h"
#include "kzsort.h"
#include "frustum.h"
#include "io.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "logstring.h"
#include "equipment.h"
#include "bh_predator.h"
#include "bh_marine.h"
#include "bh_corpse.h"
#include "bh_debris.h"
#include "bh_weapon.h"
#include "bh_types.h"
#include "pldghost.h"
#include "particle.h"
#include "vision.h"
#include "echo_sense.h"
#include "sfx.h"
#include "view.h"
#include "lighting.h"
#include "sphere.h"
#include "detaillevels.h"
#include "user_profile.h"
#include "renderStates.h"
#include "d3d_hud.h"
#include "tables.h"
#include "renderer.h"
#include "RenderList.h"
#ifdef USE_D3D9   // Direct3D 9's own file, read only by a Direct3D 9 build (guarded 2026-12-18 for the AvP port)
#include "d3_func.h"   // the stars' buffers (Modified 2026-12-15 for the AvP port: it came in through d3d_render.h before)
#endif
#include "d3d_render.h"
#include "los.h"
#include "shadow_shoot.h"
#include "bh_light.h"
#include "light_choice.h"
#include "view_switches.h"
#include "render_seam.h"   // RenderSeam_FlickerSeconds

// ALIENS_LIFEFORCE_GLOW_COLOUR: an Alien's glow in the Alien's sense of life (DoAlienEnergyView): faint red.
const RCOLOR ALIENS_LIFEFORCE_GLOW_COLOUR    = 0x20ff8080;
// MARINES_LIFEFORCE_GLOW_COLOUR: a marine's: faint blue.
const RCOLOR MARINES_LIFEFORCE_GLOW_COLOUR   = 0x208080ff;
// PREDATORS_LIFEFORCE_GLOW_COLOUR: a Predator's: faint green.
const RCOLOR PREDATORS_LIFEFORCE_GLOW_COLOUR = 0x2080ff80;

// Global_VDB_Ptr: the view being drawn (view.cpp).
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;
// ScreenDescriptorBlock: the screen's size and middle (avpx/engine/world/vdb.cpp).
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;
// Global_ODB_Ptr: the object being drawn now (view.cpp).
extern DISPLAYBLOCK *Global_ODB_Ptr;
// Global_EID_Ptr: the shape's extra data for each polygon (view.cpp).
extern EXTRAITEMDATA *Global_EID_Ptr;
// Global_EID_IPtr: the same, read as numbers (view.cpp).
extern int *Global_EID_IPtr;
// SmartTargetSightX, SmartTargetSightY: the smart gun's sight on the screen, which hud.cpp draws (avpx/game/weapons/targeting.cpp).
extern fixed_t SmartTargetSightX, SmartTargetSightY;
// ScreenDescriptorBlock: named again (above).
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

// Global_ShapeHeaderPtr: the shape being drawn (view.cpp).
extern SHAPEHEADER *Global_ShapeHeaderPtr;
// Global_ShapePoints: its corners (view.cpp).
extern VECTORCH *Global_ShapePoints;
// Global_ShapeItems: its polygons (view.cpp).
extern int **Global_ShapeItems;
// Global_ShapeNormals: its polygons' normals (view.cpp).
extern int *Global_ShapeNormals;
// Global_ShapeVNormals: its corners' normals (view.cpp).
extern VECTORCH *Global_ShapeVNormals;
// Global_ShapeTextures: its pictures (view.cpp).
extern int **Global_ShapeTextures;

// LToVMat: from the shape's own space to the view (view.cpp).
extern MATRIXCH LToVMat;
// LToVMat_Euler: LToVMat's angles (view.cpp).
extern EULER LToVMat_Euler;
// WToLMat: from the world to the shape's own space (view.cpp).
extern MATRIXCH WToLMat;
// LocalView: the camera's place in the shape's own space (view.cpp).
extern VECTORCH LocalView;

// NumLightSourcesForObject: how many lights reach the object being drawn (view.cpp).
extern int NumLightSourcesForObject;
// LightSourcesForObject: those lights (view.cpp).
extern LIGHTBLOCK *LightSourcesForObject[];

// PredatorVisionChangeCounter: how far the Predator's change of vision mode has gone (avpx/game/player/vision.cpp).
extern int PredatorVisionChangeCounter;

#if SupportMorphing
// MorphDisplay: the morph of the shape being drawn (view.cpp).
extern MORPHDISPLAY MorphDisplay;
#endif

// VideoModeType: the kind of video mode in use (avpx/engine/core/io.cpp).
extern int VideoModeType;
// GlobalAmbience: the level's ambient light (view.cpp).
extern int GlobalAmbience;
// NumActiveBlocks: how many objects are in play (avpx/engine/world/object.cpp).
extern int NumActiveBlocks;

// ActiveBlockList: the objects in play (avpx/engine/world/object.cpp).
extern DISPLAYBLOCK *ActiveBlockList[];

// MirroringActive: the mirror is on this frame (view.cpp, CheckIfMirroringIsRequired).
bool MirroringActive = false;

// MirroringAxis: twice the x of the mirror's plane (x = -149, the same in every level: nothing changes it). A point's x in the world is
// mirrored to MirroringAxis less that x.
int MirroringAxis = -149 * 2;
// CameraZoomScale: the field of view is multiplied by it (d3d_render.cpp): 1 for no zoom, smaller to zoom in (the Predator's zoom, the scopes).
float CameraZoomScale = 1.0f;

// FogPosition: where the fog is centred, for FogValue below, which is built only when VOLUMETRIC_FOG is 1 (it is 0).
VECTORCHF FogPosition;
// FogMagnitude: how strong that fog is.
float FogMagnitude;
#define VOLUMETRIC_FOG 0
#define UNDERWATER 0
#define SPATIAL_SHOCKWAVE 0

// DrawFullBright: every corner drawn at full light (a developer's view), not by the lights.
int DrawFullBright;

// TripTasticPhase: the see-through value of every solid polygon under the TRIPTASTIC cheat, 64 to 192 and back (game.cpp).
int TripTasticPhase;

// SetupShapePipeline: chooses this frame's way of lighting and drawing the shapes (defined below).
void SetupShapePipeline(void);
// ShapePipeline: draws one shape (defined below).
void ShapePipeline(SHAPEHEADER *shapePtr);

// GouraudPolygon_Construct: a Gouraud-shaded polygon's corners into VerticesBuffer (defined below).
static void GouraudPolygon_Construct(POLYHEADER *polyPtr);
// GouraudPolygon_Output: declared only: nothing defines or calls it.
static void GouraudPolygon_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);
// GouraudTexturedPolygon_Construct: a textured, Gouraud-shaded polygon's corners into VerticesBuffer (defined below).
static void GouraudTexturedPolygon_Construct(POLYHEADER *polyPtr);

// TexturedPolygon_Construct: declared only: nothing defines or calls it.
static void TexturedPolygon_Construct(POLYHEADER *polyPtr);
// TexturedPolygon_Output: declared only: nothing defines or calls it.
static void TexturedPolygon_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);

// VertexIntensity: the way a corner is lit now, one of the VertexIntensity_ functions below, chosen by ChooseLightingModel.
static void (*VertexIntensity)(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Hierarchical: declared only: nothing defines or calls it.
static void VertexIntensity_Hierarchical(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_PreLit: declared only: nothing defines or calls it.
static void VertexIntensity_PreLit(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Pred_Thermal: a corner in the Predator's heat vision (defined below).
static void VertexIntensity_Pred_Thermal(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Pred_SeeAliens: a corner in the Predator's vision that sees Aliens (defined below).
static void VertexIntensity_Pred_SeeAliens(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Pred_SeePredatorTech: a corner in the Predator's vision that sees Predator things (defined below).
static void VertexIntensity_Pred_SeePredatorTech(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_ImageIntensifier: a corner in the marine's night vision (defined below).
static void VertexIntensity_ImageIntensifier(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Standard: declared only: nothing defines or calls it.
static void VertexIntensity_Standard(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Alien_Sense: a corner in the Alien's sense (defined below).
static void VertexIntensity_Alien_Sense(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Standard_Opt: a corner by the game's own lights, the usual way (defined below).
static void VertexIntensity_Standard_Opt(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_FullBright: a corner at full light (defined below).
static void VertexIntensity_FullBright(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_DiscoInferno: a corner in the DISCOINFERNO and TRIPTASTIC cheats' colours (defined below).
static void VertexIntensity_DiscoInferno(RENDERVERTEX *renderVertexPtr);
// VertexIntensity_Underwater: a corner in the UNDERWATER cheat's look (defined below).
static void VertexIntensity_Underwater(RENDERVERTEX *renderVertexPtr);


// AddParticle: a particle onto the frame (d3d_render.cpp).
void AddParticle(PARTICLE *particlePtr, RENDERVERTEX *renderVerticesPtr);
// CreateTxAnimUVArray: an animated picture's places on it for this frame (defined below).
extern void CreateTxAnimUVArray(int *txa_data, int *uv_array, int *shapeitemptr);
// RotateVertex: turns a point of the screen by an angle (avpx/game/hud/hud.cpp).
extern void RotateVertex(VECTOR2D *vertexPtr, int theta);

// PredatorThermalVision_ShapePipeline: draws one shape in the Predator's heat vision (defined below).
void PredatorThermalVision_ShapePipeline(SHAPEHEADER *shapePtr);
// PredatorSeeAliensVision_ShapePipeline: draws one shape in the Predator's vision that sees Aliens (defined below).
void PredatorSeeAliensVision_ShapePipeline(SHAPEHEADER *shapePtr);
// CloakedPolygon_Construct: a cloaked body's polygon's corners into VerticesBuffer (defined below).
static void CloakedPolygon_Construct(POLYHEADER *polyPtr);
// PredatorThermalVisionPolygon_Construct: a polygon's corners for the heat vision (defined below).
static void PredatorThermalVisionPolygon_Construct(POLYHEADER *polyPtr);
// PredatorSeeAliensVisionPolygon_Construct: a polygon's corners for the vision that sees Aliens (defined below).
static void PredatorSeeAliensVisionPolygon_Construct(POLYHEADER *polyPtr);
// DoAlienEnergyView: the Alien's sense of life: a glow, in the colour of its kind, on each big part of a body (defined below).
void DoAlienEnergyView(DISPLAYBLOCK *dispPtr);
// FindAlienEnergySource_Recursion: walks a model's parts and draws that glow on each part bigger than the detail level's threshold
// (defined below).
static void FindAlienEnergySource_Recursion(HMODELCONTROLLER *controllerPtr, SECTION_DATA *sectionDataPtr, unsigned int colour);
// SquishPoints: a shape's corners squashed down to its lowest point and widened, by the object's ObFlags2, into RotatedPts (defined below).
void SquishPoints(SHAPEINSTR *shapeinstrptr);
// MorphPoints: a morphing shape's corners, between its two shapes (defined below).
void MorphPoints(SHAPEINSTR *shapeinstrptr);
// TranslateShapeVertices: turns a shape's corners into the view, into RotatedPts (defined below).
void TranslateShapeVertices(SHAPEINSTR *shapeinstrptr);
// ParticlePolygon_Construct: a particle's corners into VerticesBuffer (defined below).
static void ParticlePolygon_Construct(PARTICLE *particlePtr);
// RenderMirroredDecal: a decal's corners mirrored at MirroringAxis, into VerticesBuffer (defined below).
void RenderMirroredDecal(DECAL *decalPtr);
// DecalPolygon_Construct: a decal's corners into VerticesBuffer (defined below).
static void DecalPolygon_Construct(DECAL *decalPtr);
// FindIntersectionWithYPlane: where a line meets the level plane at the answer's y (defined below).
void FindIntersectionWithYPlane(VECTORCH *startPtr, VECTORCH *directionPtr, VECTORCH *intersectionPtr);
// FindZFromXYIntersection: the z where a line reaches the answer's x (defined below).
void FindZFromXYIntersection(VECTORCH *startPtr, VECTORCH *directionPtr, VECTORCH *intersectionPtr);
// AddToTranslucentPolyList: keeps a see-through polygon to draw later (defined below).
void AddToTranslucentPolyList(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr);
// DrawWaterFallPoly: one four-cornered polygon of a waterfall, drawn see-through with the cloudy picture (defined below).
void DrawWaterFallPoly(VECTORCH *v);
// RenderAllParticlesFurtherAwayThan: draws the particles not drawn yet that are farther away than a depth
// (avpx/game/effects/particle.cpp).
void RenderAllParticlesFurtherAwayThan(int zThreshold);

// UpdateViewMatrix: sets the renderer's view (d3d.matView) from the game's ViewMatrix (d3d_render.cpp).
extern void UpdateViewMatrix(float *viewMat);
// UpdateProjectionMatrix: sets the renderer's projection, with the field of view times CameraZoomScale (d3d_render.cpp).
extern void UpdateProjectionMatrix();
// BuildFrustum: the frustum's six planes from the view and the projection (avpx/renderer/direct3d9/d3_func.cpp).
extern void BuildFrustum();

// TransformToViewspace: turns a point of the world into the view (d3d_render.cpp).
extern void TransformToViewspace(VECTORCHF *vector);
// AddCorona: keeps a glow round a light, drawn later with the others (d3d_render.cpp).
extern void AddCorona(PARTICLE *particlePtr, VECTORCHF *coronaPoint);
// MakeMatrixFromDirection: a turn that points along a way (avpx/game/weapons/weapons.cpp).
void MakeMatrixFromDirection(VECTORCH *directionPtr, MATRIXCH *matrixPtr);

// Global_LightVector: no code reads or sets it now.
VECTORCH Global_LightVector;

// ToyShadows_Collect: takes the lamp beams' walls from a shape, then puts its polygons on the shadow casters' list (defined below).
void ToyShadows_Collect(DISPLAYBLOCK *dptr, SHAPEHEADER *shapePtr, int kind);
// ToyShadows_CollectStaticModule: the shadows of a wall drawn from the fixed buffer, made from the shape itself (defined below).
void ToyShadows_CollectStaticModule(DISPLAYBLOCK *dptr, SHAPEHEADER *shapePtr);
// DrawingAReflection: the mirror's reflection is being drawn now (view.cpp).
extern int DrawingAReflection;
// ToyShadows_NoteObjectLights: logs the most lights on one object so far (defined below).
void ToyShadows_NoteObjectLights();
// ToyShadows_AddCaster: adds one polygon to the shadow casters (d3d_render.cpp).
void ToyShadows_AddCaster(const float *pts, int count, int kind, const void *owner, const CasterFacts &facts);
// ShadowGroup_Start: starts a group of polygons whose shadow prisms can be kept, and gives back its number, or -1 when there is no room
// (d3d_render.cpp).
int ShadowGroup_Start(const void *shape, unsigned int listNumber, const int *place);
// ShadowGroup_StartWalked: notes a module drawn from the fixed buffer this frame, with all that is known of it: its ball (d3d_render.cpp).
void ShadowGroup_StartWalked(const void *shape, unsigned int listNumber, const int *place, int numPolygons, const float *ballInWorld, const ShadowReachBall &ballOnTheList);
// ShadowReportIsDue: whether the frame being collected is one ToyShadows_Draw reports on in the log (d3d_render.cpp).
bool ShadowReportIsDue();
// ToyShadows_NoteModelPart: adds a body part to the log's count of how big each model is (d3d_render.cpp).
void ToyShadows_NoteModelPart(const void *model, int polygons);
// ToyShadows_NoteWorldDrawn: notes that the world was drawn this frame (d3d_render.cpp).
void ToyShadows_NoteWorldDrawn();
// ToyShadows_VolumesInThisView: whether the shadow prisms are drawn in this view: the switch is on, or it is a view that shows the
// shadow code at work (d3d_render.cpp).
bool ToyShadows_VolumesInThisView();

/*
 Global variables and arrays
*/

// RotatedPts: the shape being drawn's corners, turned into the view.
VECTORCH RotatedPts[maxrotpts];

#if SupportMorphing

#if (LazyEvaluationForMorphing == FALSE)
// MorphedPts: a morphing shape's corners, between its two shapes.
VECTORCH MorphedPts[maxmorphPts];
#endif


#endif  /* SupportMorphing */

// ColourIntensityArray: each corner's light, kept with the ObjectCounter it was worked out at, so a corner that several polygons of one
// shape share is lit once.
static COLOURINTENSITIES ColourIntensityArray[maxrotpts];



// RenderPolygon: the polygon being built now: its number of corners, how it is see-through, and one of the two lists of its corners
// (Vertices). Each clip of frustum.cpp copies the corners from VerticesBuffer into it, or back.
RENDERPOLYGON RenderPolygon;
// VerticesBuffer: the other list of its corners. The _Construct functions write the corners here, and a polygon that needs no clipping
// is drawn from here.
RENDERVERTEX VerticesBuffer[9];
// TriangleVerticesBuffer: the second triangle's corners, kept aside while a four-cornered polygon that has to be clipped is drawn as two
// triangles.
static RENDERVERTEX TriangleVerticesBuffer[3];

// VertexNumberPtr: the corner number being read from the polygon being built.
static int *VertexNumberPtr = 0;

// KItemList: the polygons gathered to draw (kzsort.cpp).
extern struct KItem KItemList[maxpolyptrs];
// MorphedObjectPointsPtr: a morphing object's corners (kzsort.cpp).
extern int *MorphedObjectPointsPtr;

#define MAX_NO_OF_TRANSLUCENT_POLYGONS 1000
// TranslucentPolygons, TranslucentPolygonHeaders: the see-through polygons kept to draw after the rest, CurrentNumberOfTranslucentPolygons
// of them, at most MAX_NO_OF_TRANSLUCENT_POLYGONS.
RENDERPOLYGON TranslucentPolygons[MAX_NO_OF_TRANSLUCENT_POLYGONS];
POLYHEADER TranslucentPolygonHeaders[MAX_NO_OF_TRANSLUCENT_POLYGONS];   // their polygon headers
int CurrentNumberOfTranslucentPolygons;   // how many are kept

// ObjectCentre: the middle of the object being drawn, in the view.
static VECTORCH ObjectCentre;
// HierarchicalObjectsLowestYValue: the lowest y of a model made of parts.
static int HierarchicalObjectsLowestYValue;

// HeatSourceList: this frame's hot places, NumberOfHeatSources of them.
HEATSOURCE HeatSourceList[MAX_NUMBER_OF_HEAT_SOURCES];
int NumberOfHeatSources;   // how many hot places are listed
// CloakingMode: how much a cloaked body shows, ONE_FIXED * 5/4 less its cloak's strength (ShapePipeline).
int CloakingMode;
// CloakedPredatorIsMoving: no code reads or sets it now (d3d_render.cpp only names it).
char CloakedPredatorIsMoving;
// LocalCameraZAxis: no code reads or sets it now.
static VECTORCH LocalCameraZAxis;

// ObjectCounter: counts the shapes set up for drawing (SetupShapePipeline); 0 again at InitialiseLightIntensityStamps.
static int ObjectCounter;

// THE SUN ON THE GUN (added 2026-12-06 for the AvP port; a first look: the gun and the hands were not lit by the sun). The sun lights
// the walls in a pass over the screen, from the surface pictures, and the gun and the hands are drawn after that pass and are in none of
// those pictures, so the sun never reached them. Their corners are lit here, by the game's own lights. GunSunFacing says, for each corner of
// the gun and the hands, how squarely it faces the sun: 0 when it is edge on or faces away, 255 when it faces the sun square on. It is worked
// out the way the game's own light is for a lamp: the corner's normal against the way to the sun, both in the object's own space (the way
// is turned by WToLMat, as a lamp's place is in view.cpp LightSourcesInRangeOfObject). d3d_render.cpp's THE SUN ON THE GUN hands it to
// lightGunSun.psh, which adds the sun. It is 0 on a frame the sun doesn't light the gun (GunSun_WayInTheWorld), and for a shape with no
// corner normals.
extern bool gunLayer;                                // d3d_render.cpp: the gun's and the hands' polygons are being drawn
extern bool GunSun_WayInTheWorld(float *way);        // d3d_render.cpp: the way to the sun, when it lights the gun this frame

static int gunSunStamp = -1;          // the object (ObjectCounter) the way below was turned for
static bool gunSunLightsIt = false;   // the sun lights the gun on this object's frame
static VECTORCH gunSunWay;            // the way to the sun in this object's own space, ONE_FIXED long

// GunSunFacing: how squarely a corner of the gun or the hands faces the sun, 0 to 255, from its normal (see above). The way to the sun is
// turned into the object's own space once for each object (gunSunStamp).
static unsigned char GunSunFacing(VECTORCH const *normal)
{
	if (gunSunStamp != ObjectCounter)
	{
		float way[3];

		gunSunStamp = ObjectCounter;
		gunSunLightsIt = GunSun_WayInTheWorld(way);

		if (gunSunLightsIt)
		{
			gunSunWay.vx = (int)(way[0] * (float)ONE_FIXED);
			gunSunWay.vy = (int)(way[1] * (float)ONE_FIXED);
			gunSunWay.vz = (int)(way[2] * (float)ONE_FIXED);
			RotateVector(&gunSunWay, &WToLMat);
		}
	}

	if (!gunSunLightsIt || !normal)
	{
		return 0;
	}

	// both ONE_FIXED long (gun_sun.h)
	return GunSun_Facing(normal->vx, normal->vy, normal->vz, gunSunWay.vx, gunSunWay.vy, gunSunWay.vz);
}

// kNumStars: how many stars the starfield has.
const int kNumStars = 500;

// starfield rendering
typedef struct {
	VECTORCH Position;
	int Colour;
} STARDESC;   // STARDESC: one star: its place on the sky and its colour.
// StarArray: the stars, made by CreateStarArray and drawn by RenderStarfield.
static STARDESC StarArray[kNumStars];

// LoadStars: declared only: nothing defines or calls it.
extern void LoadStars();
// mainList: the list the level's polygons are drawn from (d3d_render.cpp); the sky adds its depth-writing switches to it.
extern RenderList *mainList;

// InitialiseLightIntensityStamps: forgets every corner's kept light (ColourIntensityArray) and starts ObjectCounter again from 0.
extern void InitialiseLightIntensityStamps(void)
{
	int i = maxrotpts;

	do {
		i--;
		ColourIntensityArray[i].Stamp = 0;
	} while (i);

	ObjectCounter = 0;
	gunSunStamp = -1;   // the counter starts again, so a way turned for an old object is never used for a new one
}


// SetupShapePipeline: points the Global_Shape names at the shape being drawn (its corners, pictures, extra data and normals),
// counts it in ObjectCounter, and starts its surface normals.
void SetupShapePipeline(void)
{
	/* Set up these global pointers */
	Global_ShapePoints    = (VECTORCH *)*(Global_ShapeHeaderPtr->points);
	Global_ShapeTextures  = Global_ShapeHeaderPtr->sh_textures;

	if (Global_ODB_Ptr->ObEIDPtr) {
		Global_EID_Ptr  = Global_ODB_Ptr->ObEIDPtr;
		Global_EID_IPtr = (int *) Global_ODB_Ptr->ObEIDPtr;
	} else {
		Global_EID_Ptr  = Global_ShapeHeaderPtr->sh_extraitemdata;
		Global_EID_IPtr = (int *) Global_ShapeHeaderPtr->sh_extraitemdata;
	}

	if (Global_ShapeHeaderPtr->sh_normals) {
		Global_ShapeNormals = *(Global_ShapeHeaderPtr->sh_normals);
	} else {
		Global_ShapeNormals = 0;
	}

	if (Global_ShapeHeaderPtr->sh_vnormals) {
		Global_ShapeVNormals = (VECTORCH *)*(Global_ShapeHeaderPtr->sh_vnormals);
	} else {
		Global_ShapeVNormals = 0;
	}

	// if((Global_ODB_Ptr->ObStrategyBlock)&&(Global_ODB_Ptr->ObStrategyBlock->I_SBtype == I_BehaviourQueenAlien))
	//      Global_ODB_Ptr->ObFlags3 &= ObFlag3_NoLightDot;
	ObjectCounter++;
	SurfaceNormals_StartObject();
}

// ChooseLightingModel: sets VertexIntensity, the way corners are lit: full light, a cheat's colours, or the vision mode in use.
void ChooseLightingModel(DISPLAYBLOCK *dispPtr)
{
	LOCALASSERT(dispPtr);
	LOCALASSERT(dispPtr->ObShapeData);

	if (DrawFullBright) {
		VertexIntensity = VertexIntensity_FullBright;
	} else if (DISCOINFERNO_CHEATMODE || TRIPTASTIC_CHEATMODE) {
		VertexIntensity = VertexIntensity_DiscoInferno;
	} else if (UNDERWATER_CHEATMODE) {
		VertexIntensity = VertexIntensity_Underwater;
	} else {
		switch (CurrentVisionMode) {
			default:
			case VISION_MODE_NORMAL: {
				VertexIntensity = VertexIntensity_Standard_Opt;
				break;
			}

			case VISION_MODE_ALIEN_SENSE: {
				VertexIntensity = VertexIntensity_Alien_Sense;
				break;
			}

			case VISION_MODE_IMAGEINTENSIFIER: {
				VertexIntensity = VertexIntensity_ImageIntensifier;
				break;
			}

			case VISION_MODE_PRED_THERMAL: {
				VertexIntensity = VertexIntensity_Pred_Thermal;
				break;
			}

			case VISION_MODE_PRED_SEEALIENS: {
				VertexIntensity = VertexIntensity_Pred_SeeAliens;
				break;
			}

			case VISION_MODE_PRED_SEEPREDTECH: {
				VertexIntensity = VertexIntensity_Pred_SeePredatorTech;
				break;
			}
		}
	}
}



/*KJL**********************************************************************************
* ShapePipeline() - this function processes a shape for rendering by considering each *
* polygon (item) in turn.                                                             *
**********************************************************************************KJL*/
// The level editor's highlighted polygons (d3d_render.cpp, RenderList.cpp): always none in the game
extern bool RenderListTintNow;
extern bool RenderListLinesNow;    // RenderList.cpp: the level editor's line mark for a polygon whose picture isn't known
extern bool EditorDrawPolylines;   // RenderList.cpp: R_SetEditorDrawPolylines
extern bool EditorPlainWhite;      // RenderList.cpp: R_SetEditorPlainWhite
// RenderListTintColour: the colour the level editor's mark is drawn in (RenderList.cpp).
extern unsigned int RenderListTintColour;
// EditorHighlightColour: the colour of the editor's highlighted polygons (d3d_render.cpp).
extern unsigned int EditorHighlightColour;
// EditorHighlightedCount: how many polygons the editor highlights, 0 in the game (d3d_render.cpp).
extern int EditorHighlightedCount;
// EditorHighlightedItemsOf: the highlighted polygon numbers of one object, in order; false when it has none (d3d_render.cpp).
extern bool EditorHighlightedItemsOf(const DISPLAYBLOCK *block, const int **items, int *count);

// A shape with no polygons (or no list of them) draws nothing. Every walk below takes its first item before it asks whether there is one (do { } while (--numitems)), so with none it would
// read a polygon out of nothing, and then go round 2^32 times. A level file can carry such a shape (the loader accepts one with no points and no polygons), so this is asked at the way in of each of
// the three walks (the second and third are the Predator's visions).
static bool ShapeHasNothingToDraw(SHAPEHEADER const *shapePtr)
{
	return shapePtr == NULL || shapePtr->numitems <= 0 || shapePtr->items == NULL;
}

// ShapePipeline: draws one shape. In the Predator's visions a body they show is handed to their own pipelines, and a cloaked body is
// drawn the cloaked way; otherwise each polygon inside the frustum is built, clipped when it crosses an edge, and drawn, or kept to
// draw later when it is see-through.
void ShapePipeline(SHAPEHEADER *shapePtr)
{
	if (ShapeHasNothingToDraw(shapePtr))
	{
		return;
	}

	ProcessorStageClock clock(kProcessorShapes);

	int numitems = shapePtr->numitems;
	int **itemArrayPtr = shapePtr->items;

	LOCALASSERT(numitems);
	bool isCulled = false;

	switch (CurrentVisionMode) {
		case VISION_MODE_PRED_THERMAL: {
			/* if we have an object with heat sources, draw it as such */
			if (NumberOfHeatSources) { //||((Global_ODB_Ptr->ObStrategyBlock)&&(Global_ODB_Ptr->ObStrategyBlock->I_SBtype == I_BehaviourAlien)))
				PredatorThermalVision_ShapePipeline(shapePtr);
				return;
			}
			break;
		}

		case VISION_MODE_PRED_SEEALIENS: {
			STRATEGYBLOCK *sbPtr = Global_ODB_Ptr->ObStrategyBlock;

			if (sbPtr) {
				BOOL useVision = FALSE;

				switch (sbPtr->I_SBtype) {
					case I_BehaviourAutoGun:
					case I_BehaviourAlien:
					case I_BehaviourQueenAlien:
					case I_BehaviourFaceHugger:
					case I_BehaviourPredatorAlien:
					case I_BehaviourXenoborg: {
						useVision = TRUE;
						break;
					}

					case I_BehaviourMarine: {
						MARINE_STATUS_BLOCK *marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
						GLOBALASSERT(marineStatusPointer);

						if (marineStatusPointer->Android) {
							useVision = TRUE;
						}
						break;
					}

					case I_BehaviourNetGhost: {
						NETGHOSTDATABLOCK *ghostDataPtr = (NETGHOSTDATABLOCK *)Global_ODB_Ptr->ObStrategyBlock->SBdataptr;

						if (ghostDataPtr->type == I_BehaviourAlienPlayer || ghostDataPtr->type == I_BehaviourAlien
						    || (ghostDataPtr->type == I_BehaviourNetCorpse && ghostDataPtr->subtype == I_BehaviourAlienPlayer)) {
							useVision = TRUE;
						}
						break;
					}

					case I_BehaviourNetCorpse: {
						NETCORPSEDATABLOCK *corpseDataPtr = (NETCORPSEDATABLOCK *)sbPtr->SBdataptr;

						if (corpseDataPtr->Android || corpseDataPtr->Type == I_BehaviourAlienPlayer || corpseDataPtr->Type == I_BehaviourAlien) {
							useVision = TRUE;
						}
						break;
					}

					case I_BehaviourHierarchicalFragment: {
						HDEBRIS_BEHAV_BLOCK *debrisDataPtr  = (HDEBRIS_BEHAV_BLOCK *)sbPtr->SBdataptr;

						if (debrisDataPtr->Type == I_BehaviourAlien
						    || debrisDataPtr->Type == I_BehaviourQueenAlien
						    || debrisDataPtr->Type == I_BehaviourPredatorAlien
						    || debrisDataPtr->Type == I_BehaviourAutoGun
						    || debrisDataPtr->Android) {
							useVision = TRUE;
						}
						break;
					}

					case I_BehaviourSpeargunBolt: {
						SPEAR_BEHAV_BLOCK *spearDataPtr  = (SPEAR_BEHAV_BLOCK *)sbPtr->SBdataptr;

						if (spearDataPtr->SpearThroughFragment) // more flags required!
							if (spearDataPtr->Type == I_BehaviourAlien
							    || spearDataPtr->Type == I_BehaviourPredatorAlien
							    || spearDataPtr->Type == I_BehaviourAutoGun) 
							{
								useVision = TRUE;
							}
						break;
					}

					default:
						break;
				}

				if (useVision) {
					PredatorSeeAliensVision_ShapePipeline(shapePtr);
					return;
				}
			}
			break;
		}

		case VISION_MODE_PRED_SEEPREDTECH: {
			STRATEGYBLOCK *sbPtr = Global_ODB_Ptr->ObStrategyBlock;

			if (sbPtr) {
				bool useVision = false;

				switch (sbPtr->I_SBtype) {
					case I_BehaviourPredator: {
						PREDATOR_STATUS_BLOCK *predData = (PREDATOR_STATUS_BLOCK *)Global_ODB_Ptr->ObStrategyBlock->SBdataptr;

						if (!predData->CloakingEffectiveness) {
							useVision = true;
						}
						break;
					}

					case I_BehaviourNPCPredatorDisc:
					case I_BehaviourPredatorDisc_SeekTrack: {
						useVision = true;
						break;
					}

					case I_BehaviourNetGhost: {
						NETGHOSTDATABLOCK *ghostDataPtr = (NETGHOSTDATABLOCK *)Global_ODB_Ptr->ObStrategyBlock->SBdataptr;

						if ((ghostDataPtr->CloakingEffectiveness == 0)
						    && (ghostDataPtr->type == I_BehaviourPredatorPlayer || ghostDataPtr->type == I_BehaviourPredator
						        || (ghostDataPtr->type == I_BehaviourInanimateObject && ghostDataPtr->IOType == IOT_Ammo && ghostDataPtr->subtype == AMMO_PRED_DISC)
						        || (ghostDataPtr->type == I_BehaviourPredatorDisc_SeekTrack)
						        || (ghostDataPtr->type == I_BehaviourNetCorpse && ghostDataPtr->subtype == I_BehaviourPredatorPlayer))) {
							useVision = true;
						}
						break;
					}

					case I_BehaviourNetCorpse: {
						NETCORPSEDATABLOCK *corpseDataPtr = (NETCORPSEDATABLOCK *)sbPtr->SBdataptr;

						if (corpseDataPtr->Type == I_BehaviourPredatorPlayer || corpseDataPtr->Type == I_BehaviourPredator) {
							useVision = true;
						}
						break;
					}

					case I_BehaviourHierarchicalFragment: {
						HDEBRIS_BEHAV_BLOCK *debrisDataPtr = (HDEBRIS_BEHAV_BLOCK *)sbPtr->SBdataptr;

						if (debrisDataPtr->Type == I_BehaviourPredator) {
							useVision = true;
						}
						break;
					}

					case I_BehaviourInanimateObject: {
						INANIMATEOBJECT_STATUSBLOCK *objStatPtr = (INANIMATEOBJECT_STATUSBLOCK *) sbPtr->SBdataptr;

						switch (objStatPtr->typeId) {
							case IOT_FieldCharge: {
								useVision = true;
								break;
							}

							case IOT_Ammo: {
								if (objStatPtr->subType == AMMO_PRED_RIFLE || objStatPtr->subType == AMMO_PRED_DISC) {
									useVision = true;
								}

								break;
							}

							// a Predator weapon placed as a pick-up glows as his ammunition does (AvP #430; added 2026-12-08 for the AvP port)
							case IOT_Weapon: {
								if (objStatPtr->subType >= WEAPON_PRED_PISTOL && objStatPtr->subType <= WEAPON_PRED_MEDICOMP) {
									useVision = true;
								}

								break;
							}

							default:
								break;
						}

						break;
					}

					default:
						break;
				}

				if (useVision) {
					PredatorSeeAliensVision_ShapePipeline(shapePtr);
					return;
				}
			} else if (!Global_ODB_Ptr->ObMyModule) {
				PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *)(Player->ObStrategyBlock->SBdataptr);

				if (!(playerStatusPtr->cloakOn || playerStatusPtr->CloakingEffectiveness != 0)) {
					PredatorSeeAliensVision_ShapePipeline(shapePtr);
					return;
				}
			}

			break;
		}

		default:
			break;
	}

	TestVerticesWithFrustum();

	/* interesting hack for predator cloaking */
	if (Global_ODB_Ptr->ObStrategyBlock) {
		PRED_CLOAKSTATE cloakingStatus = PCLOAK_Off;

		if (Global_ODB_Ptr->ObStrategyBlock->I_SBtype == I_BehaviourNetGhost) {
			NETGHOSTDATABLOCK *ghostData = (NETGHOSTDATABLOCK *)Global_ODB_Ptr->ObStrategyBlock->SBdataptr;

			if (ghostData->CloakingEffectiveness) {
				cloakingStatus = PCLOAK_On;
				CloakingMode = ONE_FIXED * 5 / 4 - ghostData->CloakingEffectiveness;
			}
		}

		if (Global_ODB_Ptr->ObStrategyBlock->I_SBtype == I_BehaviourPredator) {
			PREDATOR_STATUS_BLOCK *predData = (PREDATOR_STATUS_BLOCK *)Global_ODB_Ptr->ObStrategyBlock->SBdataptr;

			if (predData->CloakingEffectiveness) {
				cloakingStatus = PCLOAK_On;
				CloakingMode = ONE_FIXED * 5 / 4 - predData->CloakingEffectiveness; //32768;
			}
		}

		if (cloakingStatus == PCLOAK_On) {
			do {
				POLYHEADER *polyPtr = (POLYHEADER *)(*itemArrayPtr++);
				int pif = PolygonWithinFrustum(polyPtr);

				if (pif)
				{
					switch (polyPtr->PolyItemType) {
						case I_ZB_Gouraud3dTexturedPolygon:
						case I_ZB_Gouraud2dTexturedPolygon:
							CloakedPolygon_Construct(polyPtr);
							/*
							                        if (pif!=2)
							                        {
							                            GouraudTexturedPolygon_ClipWithZ();
							                            if(RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithNegativeX();
							                            if(RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithPositiveY();
							                            if(RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithNegativeY();
							                            if(RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithPositiveX();
							                            if(RenderPolygon.NumberOfVertices<3) continue;
							                            D3D_ZBufferedCloakedPolygon_Output(polyPtr,RenderPolygon.Vertices);
							                        }
							                        else*/ D3D_ZBufferedCloakedPolygon_Output(polyPtr, VerticesBuffer);
							break;

						default:
							// textprint("found polygon of type %d\n",polyPtr->PolyItemType);
							break;
					}
				}
			} while (--numitems);

			return;
		}
	} else if (!Global_ODB_Ptr->ObMyModule) {
		PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *)(Player->ObStrategyBlock->SBdataptr);

		if (playerStatusPtr->cloakOn || playerStatusPtr->CloakingEffectiveness != 0) {
			CloakingMode = ONE_FIXED * 5 / 4 - playerStatusPtr->CloakingEffectiveness; //32768;

			do {
				POLYHEADER *polyPtr = (POLYHEADER *)(*itemArrayPtr++);
				int pif = PolygonWithinFrustum(polyPtr);

				if (pif)
				{
					switch (polyPtr->PolyItemType) {
						case I_ZB_Gouraud3dTexturedPolygon:
						case I_ZB_Gouraud2dTexturedPolygon:
							CloakedPolygon_Construct(polyPtr);
							/*
							                        if (pif!=2)
							                        {
							                            GouraudTexturedPolygon_ClipWithZ();
							                            if (RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithNegativeX();
							                            if (RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithPositiveY();
							                            if (RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithNegativeY();
							                            if (RenderPolygon.NumberOfVertices<3) continue;
							                            GouraudTexturedPolygon_ClipWithPositiveX();
							                            if (RenderPolygon.NumberOfVertices<3) continue;
							                            D3D_ZBufferedCloakedPolygon_Output(polyPtr,RenderPolygon.Vertices);
							                        }
							                        else*/ D3D_ZBufferedCloakedPolygon_Output(polyPtr, VerticesBuffer);
							break;

						default:
							//                          textprint("found polygon of type %d\n",polyPtr->PolyItemType);
							break;
					}
				}
			} while (--numitems);

			return;
		}
	}

	// The level editor's highlighted polygons of this block: each is marked as it is added, so the editor's green pass draws it again in its own colour. Nothing here runs in the game.
	int const itemsInTheShape = numitems;
	const int *highlightedItems = 0;
	int highlightedCount = 0;
	bool const markedAsAWhole = RenderListTintNow;
	unsigned int const wholeColour = RenderListTintColour;

	if (EditorHighlightedCount && !EditorHighlightedItemsOf(Global_ODB_Ptr, &highlightedItems, &highlightedCount))
	{
		highlightedCount = 0;
	}

	struct PutTheMarkBack
	{
		bool was;
		unsigned int colour;
		~PutTheMarkBack() { if (EditorHighlightedCount) { RenderListTintNow = was; RenderListTintColour = colour; } }
	} putTheMarkBack = { markedAsAWhole, wholeColour };

	do {
		POLYHEADER *polyPtr = (POLYHEADER *)(*itemArrayPtr++);
		int pif = PolygonWithinFrustum(polyPtr);

		RenderListLinesNow = false;   // the level editor's line mark is for one item (I_Polyline, below)

		if (highlightedCount)
		{
			int const thisItem = itemsInTheShape - numitems;
			bool const highlighted = std::binary_search(highlightedItems, highlightedItems + highlightedCount, thisItem);

			RenderListTintNow = highlighted || markedAsAWhole;
			RenderListTintColour = highlighted ? EditorHighlightColour : wholeColour;
		}

		if (pif) {
			switch (polyPtr->PolyItemType) {
#if debug

				case I_FilledPolyline:
				case I_Wireframe:
				/* NB This is intended to fall through to the GouraudPolygon case */
#endif
				case I_GouraudPolygon:
				case I_Gouraud2dTexturedPolygon:
				case I_Gouraud3dTexturedPolygon:
				case I_2dTexturedPolygon:
				case I_3dTexturedPolygon:
				case I_ZB_2dTexturedPolygon:
				case I_ZB_3dTexturedPolygon: {
					//  LOCALASSERT(0);
					break;
				}

				// A polygon whose picture isn't known: the level loader made it a white, unlit line (I_Polyline, chunk_load.cpp), which the game leaves out. The level editor
				// draws it as inteng does (its kind 0xe): the untextured polygon's way, its items marked as lines (R_SetEditorDrawPolylines; 2026-11-17)
				case I_Polyline:
					if (!EditorDrawPolylines)
					{
						break;
					}

					RenderListLinesNow = true;
					// and on into the untextured polygon's way

				// A plain polygon with iflag_nolight (post_process_shape leaves it I_Polygon, so I_ZB_Polygon), which the game leaves out: the level editor draws it in its colour (2026-11-18)
				case I_ZB_Polygon:
					if (polyPtr->PolyItemType == I_ZB_Polygon && !EditorDrawPolylines)
					{
						break;
					}
					// and on into the untextured polygon's way

				case I_ZB_GouraudPolygon: {
					//                  break;
					//                LOCALASSERT(0);
					GouraudPolygon_Construct(polyPtr);

					if (pif != 2) {
						GouraudPolygon_ClipWithZ();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudPolygon_ClipWithNegativeX();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudPolygon_ClipWithPositiveY();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudPolygon_ClipWithNegativeY();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudPolygon_ClipWithPositiveX();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						D3D_ZBufferedGouraudPolygon_Output(polyPtr, RenderPolygon.Vertices);
					} else {
						D3D_ZBufferedGouraudPolygon_Output(polyPtr, VerticesBuffer, shapePtr->numitems - numitems);
					}

					break;
				}

				case I_ZB_Gouraud3dTexturedPolygon:
				case I_ZB_Gouraud2dTexturedPolygon: {

					GouraudTexturedPolygon_Construct(polyPtr);

					if (pif != 2) {
						// if this polygon is a quad, split it into two
						if (RenderPolygon.NumberOfVertices == 4) {
							RenderPolygon.NumberOfVertices = 3;
							TriangleVerticesBuffer[0] = VerticesBuffer[0];
							TriangleVerticesBuffer[1] = VerticesBuffer[2];
							TriangleVerticesBuffer[2] = VerticesBuffer[3];
							GouraudTexturedPolygon_ClipWithZ();

							if (RenderPolygon.NumberOfVertices < 3) {
								goto SecondTriangle;
							}

							GouraudTexturedPolygon_ClipWithNegativeX();

							if (RenderPolygon.NumberOfVertices < 3) {
								goto SecondTriangle;
							}

							GouraudTexturedPolygon_ClipWithPositiveY();

							if (RenderPolygon.NumberOfVertices < 3) {
								goto SecondTriangle;
							}

							GouraudTexturedPolygon_ClipWithNegativeY();

							if (RenderPolygon.NumberOfVertices < 3) {
								goto SecondTriangle;
							}

							GouraudTexturedPolygon_ClipWithPositiveX();

							if (RenderPolygon.NumberOfVertices < 3) {
								goto SecondTriangle;
							}

							if (polyPtr->PolyFlags & iflag_transparent) {
								AddToTranslucentPolyList(polyPtr, RenderPolygon.Vertices);
							} else {
								D3D_ZBufferedGouraudTexturedPolygon_Output(polyPtr, RenderPolygon.Vertices);
							}

						SecondTriangle:
							RenderPolygon.NumberOfVertices = 3;
							VerticesBuffer[0] = TriangleVerticesBuffer[0];
							VerticesBuffer[1] = TriangleVerticesBuffer[1];
							VerticesBuffer[2] = TriangleVerticesBuffer[2];
						}

						GouraudTexturedPolygon_ClipWithZ();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudTexturedPolygon_ClipWithNegativeX();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudTexturedPolygon_ClipWithPositiveY();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudTexturedPolygon_ClipWithNegativeY();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						GouraudTexturedPolygon_ClipWithPositiveX();

						if (RenderPolygon.NumberOfVertices < 3) {
							continue;
						}

						if (polyPtr->PolyFlags & iflag_transparent) {
							AddToTranslucentPolyList(polyPtr, RenderPolygon.Vertices);
						} else {
							D3D_ZBufferedGouraudTexturedPolygon_Output(polyPtr, RenderPolygon.Vertices);
						}
					} else {
						if (polyPtr->PolyFlags & iflag_transparent) {
							// bjd - glass rendering goes through here
							AddToTranslucentPolyList(polyPtr, VerticesBuffer);
						} else {
							D3D_ZBufferedGouraudTexturedPolygon_Output(polyPtr, VerticesBuffer, shapePtr->numitems - numitems);
						}
					}

					break;
				}

				default:
					break;
			}
		}
	} while (--numitems);

	RenderListLinesNow = false;
}

// PredatorThermalVision_ShapePipeline: draws a shape that has hot places in the Predator's heat vision: each polygon inside the frustum
// is drawn whole, unclipped (its clipping is switched off by the if (0)), coloured by PredatorThermalVisionPolygon_Construct.
void PredatorThermalVision_ShapePipeline(SHAPEHEADER *shapePtr)
{
	if (ShapeHasNothingToDraw(shapePtr))
	{
		return;
	}

	int numitems = shapePtr->numitems;
	int **itemArrayPtr = shapePtr->items;
	LOCALASSERT(numitems);

	//  TestVerticesWithFrustum();
	do {
		POLYHEADER *polyPtr = (POLYHEADER *)(*itemArrayPtr++);
		int pif = PolygonWithinFrustum(polyPtr);

		if (pif)
		{
			PredatorThermalVisionPolygon_Construct(polyPtr);

			//if (pif!=2)
			if (0) {
				GouraudPolygon_ClipWithZ();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithNegativeX();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithPositiveY();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithNegativeY();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithPositiveX();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				D3D_PredatorThermalVisionPolygon_Output(polyPtr, RenderPolygon.Vertices);
			} else {
				D3D_PredatorThermalVisionPolygon_Output(polyPtr, VerticesBuffer);
			}
		}
	} while (--numitems);
}

// PredatorSeeAliensVision_ShapePipeline: draws a body the Predator's vision that sees Aliens shows: its textured polygons inside the
// frustum, unclipped, coloured by PredatorSeeAliensVisionPolygon_Construct; polygons of other kinds are left out.
void PredatorSeeAliensVision_ShapePipeline(SHAPEHEADER *shapePtr)
{
	if (ShapeHasNothingToDraw(shapePtr))
	{
		return;
	}

	int numitems = shapePtr->numitems;
	int **itemArrayPtr = shapePtr->items;
	LOCALASSERT(numitems);

	//  TestVerticesWithFrustum();

	do {
		POLYHEADER *polyPtr = (POLYHEADER *)(*itemArrayPtr++);

		switch (polyPtr->PolyItemType) {
			case I_ZB_Gouraud3dTexturedPolygon:
			case I_ZB_Gouraud2dTexturedPolygon: {
				// bjd - we have to call this to correctly set RenderPolygon.NumberOfVertices
				int pif = PolygonWithinFrustum(polyPtr);

				if (pif)
				{
					PredatorSeeAliensVisionPolygon_Construct(polyPtr);
					//                  if (pif!=2)
					//if (0)
					//                  {
					/*
					                        GouraudTexturedPolygon_ClipWithZ();
					                        if (RenderPolygon.NumberOfVertices<3) continue;
					                        GouraudTexturedPolygon_ClipWithNegativeX();
					                        if (RenderPolygon.NumberOfVertices<3) continue;
					                        GouraudTexturedPolygon_ClipWithPositiveY();
					                        if (RenderPolygon.NumberOfVertices<3) continue;
					                        GouraudTexturedPolygon_ClipWithNegativeY();
					                        if (RenderPolygon.NumberOfVertices<3) continue;
					                        GouraudTexturedPolygon_ClipWithPositiveX();
					                        if (RenderPolygon.NumberOfVertices<3) continue;
					                        D3D_ZBufferedGouraudTexturedPolygon_Output(polyPtr, RenderPolygon.Vertices);
					                    }
					                    else*/ D3D_ZBufferedGouraudTexturedPolygon_Output(polyPtr, VerticesBuffer, shapePtr->numitems - numitems);
				}

				break;
			}

			default:
				break;
		}
	} while (--numitems);
}


/* CLOAKED POLYGONS */
static void CloakedPolygon_Construct(POLYHEADER *polyPtr)
{
	int *texture_defn_ptr;
	RENDERVERTEX *renderVerticesPtr = VerticesBuffer;
	int i = RenderPolygon.NumberOfVertices;

	/* get ptr to uv coords for this polygon */
	int texture_defn_index = (polyPtr->PolyColour >> TxDefn);
	texture_defn_ptr = Global_ShapeTextures[texture_defn_index];
	int uv_array[maxpolypts * 2];
	VertexNumberPtr = &polyPtr->Poly1stPt;

	/* If this texture is animated the UV array must be calculated */
	if (polyPtr->PolyFlags & iflag_txanim) {
		/* Create the UV array */
		CreateTxAnimUVArray(texture_defn_ptr, uv_array, (int *)polyPtr);
		texture_defn_ptr = uv_array;

		do {
			VECTORCH *vertexPtr = &(RotatedPts[*VertexNumberPtr]);
			renderVerticesPtr->X = vertexPtr->vx;
			renderVerticesPtr->Y = vertexPtr->vy;
			renderVerticesPtr->Z = vertexPtr->vz;
			renderVerticesPtr->U = texture_defn_ptr[0];
			renderVerticesPtr->V = texture_defn_ptr[1];
			VertexIntensity(renderVerticesPtr);
			{
				VECTORCH mag;
				int alpha;
				mag.vx = vertexPtr->vx - Global_ODB_Ptr->ObView.vx;
				mag.vy = vertexPtr->vy - Global_ODB_Ptr->ObView.vy;
				mag.vz = vertexPtr->vz - Global_ODB_Ptr->ObView.vz;

				if (mag.vx < 0) {
					mag.vx = -mag.vx;
				}

				if (mag.vy < 0) {
					mag.vy = -mag.vy;
				}

				if (mag.vz < 0) {
					mag.vz = -mag.vz;
				}

				alpha = GetSin(((mag.vx + mag.vy + mag.vz) * 3 + CloakingPhase) & 4095);
				renderVerticesPtr->A = MUL_FIXED(alpha, alpha) >> 10;

				if (renderVerticesPtr->A == 255) {
					renderVerticesPtr->R = 255;
					renderVerticesPtr->G = 255;
					renderVerticesPtr->B = 255;
				}
			}
			renderVerticesPtr++;
			VertexNumberPtr++;
			texture_defn_ptr += 2;
		} while (--i);
	} else {
		do {
			VECTORCH *vertexPtr = &(RotatedPts[*VertexNumberPtr]);
			renderVerticesPtr->X = vertexPtr->vx;
			renderVerticesPtr->Y = vertexPtr->vy;
			renderVerticesPtr->Z = vertexPtr->vz;
			renderVerticesPtr->U = texture_defn_ptr[0];// << 16;
			renderVerticesPtr->V = texture_defn_ptr[1];// << 16;
			VertexIntensity(renderVerticesPtr);
			{
				VECTORCH mag;
				int alpha;
				mag.vx = vertexPtr->vx - ObjectCentre.vx;
				//mag.vy = vertexPtr->vy - MUL_FIXED(ObjectCentre.vy,87381);
				mag.vy = vertexPtr->vy - ObjectCentre.vy;
				mag.vz = vertexPtr->vz - ObjectCentre.vz;

				if (mag.vx < 0) {
					mag.vx = -mag.vx;
				}

				if (mag.vy < 0) {
					mag.vy = -mag.vy;
				}

				if (mag.vz < 0) {
					mag.vz = -mag.vz;
				}

				alpha = GetSin(((mag.vx + mag.vy + mag.vz) * 8 + CloakingPhase) & 4095);
				alpha = MUL_FIXED(alpha, alpha);

				if (alpha > CloakingMode) {
					alpha = CloakingMode;
				}

				alpha /= 256;

				if (alpha > 255) {
					alpha = 255;
				}

				renderVerticesPtr->A = alpha;

				if (CloakingMode > ONE_FIXED) {
					alpha = GetSin(((mag.vx + mag.vy + mag.vz) + CloakingPhase) & 4095);
					alpha = MUL_FIXED(alpha, alpha) >> 8;

					if (alpha == 255) {
						renderVerticesPtr->A = 255;
						renderVerticesPtr->G = 128;
						renderVerticesPtr->B = 255;
					}
				}
			}
			renderVerticesPtr++;
			VertexNumberPtr++;
			texture_defn_ptr += 2;
		} while (--i);
	}
}

// PredatorThermalVisionPolygon_Construct: a polygon's corners for the heat vision, into VerticesBuffer. A body the heat affects is coloured
// by each corner's distance to its nearest hot place (HeatSourceList), which wavers with CloakingPhase: red when near, through yellow,
// green and light blue, to blue when far; anything else is the far colour.
static void PredatorThermalVisionPolygon_Construct(POLYHEADER *polyPtr)
{
	RENDERVERTEX *renderVerticesPtr = VerticesBuffer;
	int i = RenderPolygon.NumberOfVertices;
	VertexNumberPtr = &polyPtr->Poly1stPt;

	do {
		VECTORCH *vertexPtr = &(RotatedPts[*VertexNumberPtr]);
		renderVerticesPtr->X = vertexPtr->vx;
		renderVerticesPtr->Y = vertexPtr->vy;
		renderVerticesPtr->Z = vertexPtr->vz;
		{
			int alpha;

			if (Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_ISAFFECTEDBYHEAT) {
				int distanceFromHeatSource = 100000;
				int sourceNumber = NumberOfHeatSources;

				while (sourceNumber--) {
					VECTORCH mag;
					mag.vx = vertexPtr->vx - HeatSourceList[sourceNumber].Position.vx;
					mag.vy = vertexPtr->vy - HeatSourceList[sourceNumber].Position.vy;
					mag.vz = vertexPtr->vz - HeatSourceList[sourceNumber].Position.vz;
					int m = Approximate3dMagnitude(&mag) * 64;

					if (m < distanceFromHeatSource) {
						distanceFromHeatSource = m;
					}
				}

				alpha = distanceFromHeatSource + (GetSin(CloakingPhase & 4095) >> 3);

				if (alpha > 65536) {
					alpha = 65536;
				}
			} else {
				alpha = 65536;
			}

			{
				int brightness = MUL_FIXED(MUL_FIXED(alpha, alpha), 1275);

				if (brightness < 256) {
					renderVerticesPtr->R = 255;
					renderVerticesPtr->G = brightness;
					renderVerticesPtr->B = 0;
				} else if (brightness < 255 + 256) {
					int b = brightness - 255;
					renderVerticesPtr->R = (255 - b);
					renderVerticesPtr->G = 255;
					renderVerticesPtr->B = 0;
				} else if (brightness < 255 * 2 + 256) {
					int b = brightness - 255 * 2;
					renderVerticesPtr->R = 0;
					renderVerticesPtr->G = 255;
					renderVerticesPtr->B = b;
				} else if (brightness < 255 * 3 + 256) {
					int b = brightness - 255 * 3;
					renderVerticesPtr->R = 0;
					renderVerticesPtr->G = 255 - b;
					renderVerticesPtr->B = 255;
				} else {
					int b = brightness - 255 * 4;
					renderVerticesPtr->R = 0;
					renderVerticesPtr->G = 0;
					renderVerticesPtr->B = 255 - b / 2;
				}
			}
		}
		renderVerticesPtr++;
		VertexNumberPtr++;
	} while (--i);
}

// PredatorSeeAliensVisionPolygon_Construct: a polygon's corners for the vision that sees Aliens, into VerticesBuffer: blue light in bands
// that move over the body with CloakingPhase, with a white shine where a band is brightest. A body melting into the ground is drawn
// see-through, by how far it has melted (ObFlags2).
static void PredatorSeeAliensVisionPolygon_Construct(POLYHEADER *polyPtr)
{
	int *texture_defn_ptr;
	RENDERVERTEX *renderVerticesPtr = VerticesBuffer;
	int i = RenderPolygon.NumberOfVertices;
	int alpha;
	VertexNumberPtr = &polyPtr->Poly1stPt;
	int texture_defn_index = (polyPtr->PolyColour >> TxDefn);
	texture_defn_ptr = Global_ShapeTextures[texture_defn_index];
	int uv_array[maxpolypts * 2];

	/* get ptr to uv coords for this polygon */
	if (polyPtr->PolyFlags & iflag_txanim) {
		/* Create the UV array */
		CreateTxAnimUVArray(texture_defn_ptr, uv_array, (int *)polyPtr);
		texture_defn_ptr = uv_array;
	}

	if ((Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_MELTINGINTOGROUND)
	    && (Global_ODB_Ptr->ObFlags2 < ONE_FIXED)) {
		alpha = Global_ODB_Ptr->ObFlags2 >> 8;
		RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
	} else {
		alpha = 255;
		RenderPolygon.TranslucencyMode = TRANSLUCENCY_OFF;
	}

	do {
		VECTORCH *vertexPtr = &(RotatedPts[*VertexNumberPtr]);

		if (polyPtr->PolyFlags & iflag_txanim) {
			renderVerticesPtr->U = texture_defn_ptr[0];
			renderVerticesPtr->V = texture_defn_ptr[1];
		} else {
			renderVerticesPtr->U = texture_defn_ptr[0];// << 16;
			renderVerticesPtr->V = texture_defn_ptr[1];// << 16;
		}

		renderVerticesPtr->X = vertexPtr->vx;
		renderVerticesPtr->Y = vertexPtr->vy;
		renderVerticesPtr->Z = vertexPtr->vz;
		{
			VECTORCH mag = RotatedPts[*VertexNumberPtr];//*(((VECTORCH *)Global_ShapeVNormals) + *VertexNumberPtr);
			int colour;
			mag.vx = vertexPtr->vx - Global_ODB_Ptr->ObView.vx;
			mag.vy = vertexPtr->vy - Global_ODB_Ptr->ObView.vy;
			mag.vz = vertexPtr->vz - Global_ODB_Ptr->ObView.vz;
			colour = GetSin(((mag.vx + mag.vy + mag.vz) * 8 + CloakingPhase) & 4095);
			colour = MUL_FIXED(colour, colour);
			renderVerticesPtr->B = MUL_FIXED(colour, 255);
			renderVerticesPtr->R = renderVerticesPtr->B / 2;
			renderVerticesPtr->G = renderVerticesPtr->B / 2;
			colour = MUL_FIXED(colour, colour);
			colour = MUL_FIXED(colour, colour);
			renderVerticesPtr->SpecularR = colour / 1024;
			renderVerticesPtr->SpecularG = colour / 1024;
			renderVerticesPtr->SpecularB = colour / 1024;
			renderVerticesPtr->A = alpha;
		}
		texture_defn_ptr += 2;
		renderVerticesPtr++;
		VertexNumberPtr++;
	} while (--i);
}

/* GOURAUD POLYGONS */
static void GouraudPolygon_Construct(POLYHEADER *polyPtr)
{
	RENDERVERTEX *renderVerticesPtr = VerticesBuffer;
	int i = RenderPolygon.NumberOfVertices;
	VertexNumberPtr = &polyPtr->Poly1stPt;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_OFF;

	// The level editor's plain polygon (not one of its lines): its own colour, times the light unless it has iflag_nolight (inteng's kinds 2 / 3)
	bool const editorColour = EditorDrawPolylines && !RenderListLinesNow;
	bool const editorUnlit = editorColour && (polyPtr->PolyFlags & iflag_nolight) != 0;
	// White on the screens where inteng paints every level shape white (R_SetEditorPlainWhite, renderer.h): there its own colour would show 0x7fff, Rebellion's usual word, as blue
	int const plainR = EditorPlainWhite ? 255 : (polyPtr->PolyColour >> 16) & 0xff;
	int const plainG = EditorPlainWhite ? 255 : (polyPtr->PolyColour >> 8) & 0xff;
	int const plainB = EditorPlainWhite ? 255 : polyPtr->PolyColour & 0xff;

	do {
		renderVerticesPtr->X = RotatedPts[*VertexNumberPtr].vx;
		renderVerticesPtr->Y = RotatedPts[*VertexNumberPtr].vy;
		renderVerticesPtr->Z = RotatedPts[*VertexNumberPtr].vz;

		VertexIntensity(renderVerticesPtr);

		if (editorColour)
		{
			int const lightR = editorUnlit ? 255 : (renderVerticesPtr->R < 0 ? 0 : renderVerticesPtr->R > 255 ? 255 : renderVerticesPtr->R);
			int const lightG = editorUnlit ? 255 : (renderVerticesPtr->G < 0 ? 0 : renderVerticesPtr->G > 255 ? 255 : renderVerticesPtr->G);
			int const lightB = editorUnlit ? 255 : (renderVerticesPtr->B < 0 ? 0 : renderVerticesPtr->B > 255 ? 255 : renderVerticesPtr->B);

			renderVerticesPtr->R = plainR * lightR / 255;
			renderVerticesPtr->G = plainG * lightG / 255;
			renderVerticesPtr->B = plainB * lightB / 255;
			renderVerticesPtr++;
			VertexNumberPtr++;
			continue;
		}

		int colour = (renderVerticesPtr->B + renderVerticesPtr->R + renderVerticesPtr->G) / 3;
		renderVerticesPtr->R = colour;
		renderVerticesPtr->G = colour;
		renderVerticesPtr->B = 0;
		renderVerticesPtr++;
		VertexNumberPtr++;
	} while (--i);
}

/* GOURAUD TEXTURED POLYGONS */
static void GouraudTexturedPolygon_Construct(POLYHEADER *polyPtr)
{
	int *texture_defn_ptr;
	RENDERVERTEX *renderVerticesPtr = VerticesBuffer;
	int i = RenderPolygon.NumberOfVertices;
	/* get ptr to uv coords for this polygon */
	int texture_defn_index = (polyPtr->PolyColour >> TxDefn);
	texture_defn_ptr = Global_ShapeTextures[texture_defn_index];
	int uv_array[maxpolypts * 2];
	VertexNumberPtr = &polyPtr->Poly1stPt;

	/* If this texture is animated the UV array must be calculated */
	if (polyPtr->PolyFlags & iflag_txanim) {
		/* Create the UV array */
		CreateTxAnimUVArray(texture_defn_ptr, uv_array, (int *)polyPtr);
		texture_defn_ptr = uv_array;

		do {
			VECTORCH *vertexPtr = &(RotatedPts[*VertexNumberPtr]);

			if (TRIPTASTIC_CHEATMODE) {
				renderVerticesPtr->X = vertexPtr->vx + GetSin((CloakingPhase * 2    + vertexPtr->vz) & 4095) / 1024;
				renderVerticesPtr->Y = vertexPtr->vy + GetSin((CloakingPhase - 3000 + vertexPtr->vx) & 4095) / 1024;
				renderVerticesPtr->Z = vertexPtr->vz + GetSin((CloakingPhase * 3 + 239 + vertexPtr->vy) & 4095) / 1024;
			} else if (UNDERWATER_CHEATMODE) {
				renderVerticesPtr->X = vertexPtr->vx + (GetSin((CloakingPhase / 2   + vertexPtr->vz) & 4095)) / 1024;
				renderVerticesPtr->Y = vertexPtr->vy + (GetSin((CloakingPhase - 3000 + vertexPtr->vx) & 4095)) / 1024;
				renderVerticesPtr->Z = vertexPtr->vz + (GetSin((CloakingPhase / 3 + 239 + vertexPtr->vy) & 4095)) / 1024;
			} else {
				renderVerticesPtr->X = vertexPtr->vx;
				renderVerticesPtr->Y = vertexPtr->vy;
				renderVerticesPtr->Z = vertexPtr->vz;
			}

			renderVerticesPtr->U = texture_defn_ptr[0];
			renderVerticesPtr->V = texture_defn_ptr[1];

			if ((Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_MELTINGINTOGROUND)
			    && (Global_ODB_Ptr->ObFlags2 < ONE_FIXED)) {
				renderVerticesPtr->A = Global_ODB_Ptr->ObFlags2 >> 8;
				RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
			} else if (polyPtr->PolyFlags & iflag_transparent) {
				renderVerticesPtr->A = 128;
				RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
			} else {
				if (TRIPTASTIC_CHEATMODE) {
					renderVerticesPtr->A = TripTasticPhase;
				} else if (MOTIONBLUR_CHEATMODE) {
					renderVerticesPtr->A = 128;
				} else {
					renderVerticesPtr->A = 255;
				}

				RenderPolygon.TranslucencyMode = TRANSLUCENCY_OFF;
			}

			if (polyPtr->PolyFlags & iflag_nolight) {
				switch (CurrentVisionMode) {
					default:
					case VISION_MODE_NORMAL: {
						// 255, but black in AvPx's echo mode, where only what a sound lights shows (echo_sense.h)
						renderVerticesPtr->R = EchoSense_WorldLight(255);
						renderVerticesPtr->G = EchoSense_WorldLight(255);
						renderVerticesPtr->B = EchoSense_WorldLight(255);
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_IMAGEINTENSIFIER: {
						renderVerticesPtr->R = 0;
						renderVerticesPtr->G = 255;
						renderVerticesPtr->B = 0;
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_PRED_THERMAL: {
						renderVerticesPtr->R = 0;
						renderVerticesPtr->G = 0;
						renderVerticesPtr->B = 255;
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_PRED_SEEALIENS: {
						renderVerticesPtr->R = 255;
						renderVerticesPtr->G = 0;
						renderVerticesPtr->B = 0;
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_PRED_SEEPREDTECH: {
						renderVerticesPtr->R = 0;
						renderVerticesPtr->G = 255;
						renderVerticesPtr->B = 0;
						renderVerticesPtr->SpecularR = 255;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 255;
						break;
					}
				}
			} else {
				VertexIntensity(renderVerticesPtr);

				if (RenderPolygon.TranslucencyMode != TRANSLUCENCY_OFF) {
					PixelLights_LightSeeThroughCorner(renderVerticesPtr, *VertexNumberPtr);
				}
			}

			renderVerticesPtr++;
			VertexNumberPtr++;
			texture_defn_ptr += 2;
		} while (--i);
	} else {
		do {
			VECTORCH *vertexPtr = &(RotatedPts[*VertexNumberPtr]);
#if UNDERWATER
			renderVerticesPtr->X = vertexPtr->vx + GetSin((CloakingPhase * 2    + vertexPtr->vz) & 4095) / 1024;
			renderVerticesPtr->Y = vertexPtr->vy + GetSin((CloakingPhase - 3000 + vertexPtr->vx) & 4095) / 1024;
			renderVerticesPtr->Z = vertexPtr->vz + GetSin((CloakingPhase * 3 + 239 + vertexPtr->vy) & 4095) / 1024;
#elif SPATIAL_SHOCKWAVE
			{
				int d = Magnitude(vertexPtr);
				int a = (CloakingPhase & 16383) + 4000;
				int u = d - a;
				int offset;

				if (u > 0 && u < 8192) {
					VECTORCH n = *vertexPtr;
					Normalise(&n);
					u <<= 3;
					offset = MUL_FIXED(MUL_FIXED(2 * u, ONE_FIXED - u), 8000) + MUL_FIXED(MUL_FIXED(u, u), 8192);
					LOCALASSERT(offset >= 0 && offset <= 8192);
					renderVerticesPtr->X = MUL_FIXED(n.vx, d); //a+offset*2);
					renderVerticesPtr->Y = MUL_FIXED(n.vy, d); //a+offset*2);
					renderVerticesPtr->Z = MUL_FIXED(n.vz, a + offset);
				} else {
					renderVerticesPtr->X = vertexPtr->vx;
					renderVerticesPtr->Y = vertexPtr->vy;
					renderVerticesPtr->Z = vertexPtr->vz;
				}
			}
#else

			if (TRIPTASTIC_CHEATMODE) {
				renderVerticesPtr->X = vertexPtr->vx + GetSin((CloakingPhase * 2    + vertexPtr->vz) & 4095) / 1024;
				renderVerticesPtr->Y = vertexPtr->vy + GetSin((CloakingPhase - 3000 + vertexPtr->vx) & 4095) / 1024;
				renderVerticesPtr->Z = vertexPtr->vz + GetSin((CloakingPhase * 3 + 239 + vertexPtr->vy) & 4095) / 1024;
			} else if (UNDERWATER_CHEATMODE) {
				renderVerticesPtr->X = vertexPtr->vx + (GetSin((CloakingPhase / 2   + vertexPtr->vz) & 4095)) / 1024;
				renderVerticesPtr->Y = vertexPtr->vy + (GetSin((CloakingPhase - 3000    + vertexPtr->vx) & 4095)) / 1024;
				renderVerticesPtr->Z = vertexPtr->vz + (GetSin((CloakingPhase / 3 + 239 + vertexPtr->vy) & 4095)) / 1024;
			} else {
				renderVerticesPtr->X = vertexPtr->vx;
				renderVerticesPtr->Y = vertexPtr->vy;
				renderVerticesPtr->Z = vertexPtr->vz;
			}

#endif
			renderVerticesPtr->U = texture_defn_ptr[0];// << 16;
			renderVerticesPtr->V = texture_defn_ptr[1];// << 16;

			if ((Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_MELTINGINTOGROUND)
			    && (Global_ODB_Ptr->ObFlags2 < ONE_FIXED)) {
				renderVerticesPtr->A = Global_ODB_Ptr->ObFlags2 >> 8;
				RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
			} else if (polyPtr->PolyFlags & iflag_transparent) {
				renderVerticesPtr->A = 128;
				RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
			} else {
				if (TRIPTASTIC_CHEATMODE) {
					renderVerticesPtr->A = TripTasticPhase;
				} else if (MOTIONBLUR_CHEATMODE) {
					renderVerticesPtr->A = 128;
				} else {
					renderVerticesPtr->A = 255;
				}

				RenderPolygon.TranslucencyMode = TRANSLUCENCY_OFF;
			}

			if (polyPtr->PolyFlags & iflag_nolight) {
				switch (CurrentVisionMode) {
					default:
					case VISION_MODE_NORMAL: {
						// 255, but black in AvPx's echo mode, where only what a sound lights shows (echo_sense.h)
						renderVerticesPtr->R = EchoSense_WorldLight(255);
						renderVerticesPtr->G = EchoSense_WorldLight(255);
						renderVerticesPtr->B = EchoSense_WorldLight(255);
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_IMAGEINTENSIFIER: {
						renderVerticesPtr->R = 0;
						renderVerticesPtr->G = 255;
						renderVerticesPtr->B = 0;
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_PRED_THERMAL: {
						renderVerticesPtr->R = 0;
						renderVerticesPtr->G = 0;
						renderVerticesPtr->B = 255;
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_PRED_SEEALIENS: {
						renderVerticesPtr->R = 255;
						renderVerticesPtr->G = 0;
						renderVerticesPtr->B = 0;
						renderVerticesPtr->SpecularR = 0;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 0;
						break;
					}

					case VISION_MODE_PRED_SEEPREDTECH: {
						renderVerticesPtr->R = 0;
						renderVerticesPtr->G = 255;
						renderVerticesPtr->B = 0;
						renderVerticesPtr->SpecularR = 255;
						renderVerticesPtr->SpecularG = 0;
						renderVerticesPtr->SpecularB = 255;
						break;
					}
				}
			} else {
				VertexIntensity(renderVerticesPtr);

				if (RenderPolygon.TranslucencyMode != TRANSLUCENCY_OFF) {
					PixelLights_LightSeeThroughCorner(renderVerticesPtr, *VertexNumberPtr);
				}
			}

			renderVerticesPtr++;
			VertexNumberPtr++;
			texture_defn_ptr += 2;
		} while (--i);
	}
}

// VertexIntensity_Pred_Thermal: a corner of something cool in the heat vision: blue, full up to 9096 away, then less, as 4096 over (the depth less 5000); green from the lights
// that reach it (each light's share is taken by how squarely the corner faces it twice over, so by the square of that); a white shine
// from the lights marked as hot (LFlag_Thermal). Kept in ColourIntensityArray for the rest of the shape.
static void VertexIntensity_Pred_Thermal(RENDERVERTEX *renderVertexPtr)
{
	int redI, blueI, specular = 0;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = ColourIntensityArray[vertexNumber].SpecularR;
		renderVertexPtr->SpecularG = ColourIntensityArray[vertexNumber].SpecularG;
		renderVertexPtr->SpecularB = ColourIntensityArray[vertexNumber].SpecularB;
		return;
	}

	{
		VECTORCH *vertexNormalPtr = Global_ShapeVNormals + vertexNumber;
		VECTORCH *vertexPtr = Global_ShapePoints + vertexNumber;
		LIGHTBLOCK **larrayptr;
		LIGHTBLOCK *lptr;
		redI = 0;
		larrayptr = LightSourcesForObject;

		for (int i = NumLightSourcesForObject; i != 0; i--) {
			VECTORCH vertexToLight;
			int distanceToLight;
			lptr = *larrayptr++;

			if (lptr->LightFlags & LFlag_PreLitSource) {
				continue;
			}

			vertexToLight.vx = lptr->LocalLP.vx - vertexPtr->vx;
			vertexToLight.vy = lptr->LocalLP.vy - vertexPtr->vy;
			vertexToLight.vz = lptr->LocalLP.vz - vertexPtr->vz;
			distanceToLight = Approximate3dMagnitude(&vertexToLight);

			if (distanceToLight < lptr->LightRange) {
				int idot = MUL_FIXED(lptr->LightRange - distanceToLight, lptr->BrightnessOverRange);

				if ((distanceToLight > 0) && (!(Global_ODB_Ptr->ObFlags3 & ObFlag3_NoLightDot))) {
					int dotproduct = MUL_FIXED(vertexNormalPtr->vx, vertexToLight.vx)
					                 + MUL_FIXED(vertexNormalPtr->vy, vertexToLight.vy)
					                 + MUL_FIXED(vertexNormalPtr->vz, vertexToLight.vz);

					if (dotproduct > 0) {
						idot = WideMulNarrowDiv(idot, dotproduct, distanceToLight);
					} else {
						idot = 0;
					}

					idot = WideMulNarrowDiv(idot, dotproduct, distanceToLight);
				}

				redI = LightSumHeld(redI, idot);

				if (lptr->LightFlags & LFlag_Thermal) {
					specular = LightSumHeld(specular, idot);
				}
			}
		}
	}

	blueI = ONE_FIXED / 2;

	if (renderVertexPtr->Z > 5000) {
		int a = (renderVertexPtr->Z - 5000);

		if (a > 4096) {
			blueI = (blueI * 4096) / a;
		}
	}

	blueI >>= 8;

	if (redI >= ONE_FIXED) {
		redI = (ONE_FIXED - 1);
	}

	redI >>= 8;
	specular >>= 6;

	if (specular >= 255) {
		specular = 255;
	}

	/* KJL 12:41:54 05/10/98 - red/green swapped, whilst testing colours */
	renderVertexPtr->R = 0;
	ColourIntensityArray[vertexNumber].R = 0;
	renderVertexPtr->B = blueI;
	ColourIntensityArray[vertexNumber].B = blueI;
	renderVertexPtr->G = redI / 2;
	ColourIntensityArray[vertexNumber].G = redI / 2;
	renderVertexPtr->SpecularR = specular;//specularR;
	ColourIntensityArray[vertexNumber].SpecularR = specular;//specularR;
	renderVertexPtr->SpecularG = specular;
	ColourIntensityArray[vertexNumber].SpecularG = specular;
	renderVertexPtr->SpecularB = specular;//specularB;
	ColourIntensityArray[vertexNumber].SpecularB = specular;//specularB;
	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
}

// VertexIntensity_Pred_SeeAliens: a corner of anything else in the vision that sees Aliens: green from the lights that reach it, dark red
// full up to 9096 away, then less, as 4096 over (the depth less 5000), and a white shine from the electric lights (LFlag_Electrical). Kept in ColourIntensityArray.
static void VertexIntensity_Pred_SeeAliens(RENDERVERTEX *renderVertexPtr)
{
	int redI, blueI, specular = 0;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = ColourIntensityArray[vertexNumber].SpecularR;
		renderVertexPtr->SpecularG = ColourIntensityArray[vertexNumber].SpecularG;
		renderVertexPtr->SpecularB = ColourIntensityArray[vertexNumber].SpecularB;
		return;
	}

	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
	{
		VECTORCH *vertexPtr = Global_ShapePoints + vertexNumber;
		LIGHTBLOCK **larrayptr;
		LIGHTBLOCK *lptr;
		redI = 0;
		larrayptr = LightSourcesForObject;

		for (int i = NumLightSourcesForObject; i != 0; i--) {
			VECTORCH vertexToLight;
			int distanceToLight;
			lptr = *larrayptr++;

			if (lptr->LightFlags & LFlag_PreLitSource) {
				continue;
			}

			vertexToLight.vx = lptr->LocalLP.vx - vertexPtr->vx;
			vertexToLight.vy = lptr->LocalLP.vy - vertexPtr->vy;
			vertexToLight.vz = lptr->LocalLP.vz - vertexPtr->vz;
			distanceToLight = Approximate3dMagnitude(&vertexToLight);

			if (distanceToLight < lptr->LightRange) {
				int idot = MUL_FIXED(lptr->LightRange - distanceToLight, lptr->BrightnessOverRange);
				redI = LightSumHeld(redI, idot);

				if (lptr->LightFlags & LFlag_Electrical) {
					specular = LightSumHeld(specular, idot);
				}
			}
		}
	}
	redI >>= 11;

	if (redI > 255) {
		redI = 255;
	}

	renderVertexPtr->G = redI;
	ColourIntensityArray[vertexNumber].G = redI;
	blueI = ONE_FIXED / 2;

	if (renderVertexPtr->Z > 5000) {
		int a = (renderVertexPtr->Z - 5000);

		if (a > 4096) {
			blueI = (blueI * 4096) / a;
		}
	}

	/* KJL 12:41:54 05/10/98 - red/green swapped, whilst testing colours */
	blueI >>= 9;
	renderVertexPtr->R = blueI;
	ColourIntensityArray[vertexNumber].R = blueI;
	renderVertexPtr->B = 0;
	ColourIntensityArray[vertexNumber].B = 0;
	specular >>= 10;

	if (specular > 255) {
		specular = 255;
	}

	renderVertexPtr->SpecularR = specular;//specularR;
	ColourIntensityArray[vertexNumber].SpecularR = specular;//specularR;
	renderVertexPtr->SpecularG = specular;
	ColourIntensityArray[vertexNumber].SpecularG = specular;
	renderVertexPtr->SpecularB = specular;//specularB;
	ColourIntensityArray[vertexNumber].SpecularB = specular;//specularB;
}

// VertexIntensity_Pred_SeePredatorTech: a corner in the vision that sees Predator things: purple, with green added full up to 9096 away, then less, as 4096 over (the depth less 5000)
// (so white when near), and a purple shine that the lights reaching it turn white. Kept in ColourIntensityArray.
static void VertexIntensity_Pred_SeePredatorTech(RENDERVERTEX *renderVertexPtr)
{
	int redI, blueI;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = ColourIntensityArray[vertexNumber].SpecularR;
		renderVertexPtr->SpecularG = ColourIntensityArray[vertexNumber].SpecularG;
		renderVertexPtr->SpecularB = ColourIntensityArray[vertexNumber].SpecularB;
		return;
	}

	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
	{
		VECTORCH *vertexPtr = Global_ShapePoints + vertexNumber;
		LIGHTBLOCK **larrayptr;
		LIGHTBLOCK *lptr;
		redI = 0;
		larrayptr = LightSourcesForObject;

		for (int i = NumLightSourcesForObject; i != 0; i--) {
			VECTORCH vertexToLight;
			int distanceToLight;
			lptr = *larrayptr++;

			if (lptr->LightFlags & LFlag_PreLitSource) {
				continue;
			}

			vertexToLight.vx = lptr->LocalLP.vx - vertexPtr->vx;
			vertexToLight.vy = lptr->LocalLP.vy - vertexPtr->vy;
			vertexToLight.vz = lptr->LocalLP.vz - vertexPtr->vz;
			distanceToLight = Approximate3dMagnitude(&vertexToLight);

			if (distanceToLight < lptr->LightRange) {
				int idot = MUL_FIXED(lptr->LightRange - distanceToLight, lptr->BrightnessOverRange);
				redI = LightSumHeld(redI, idot);
			}
		}
	}
	blueI = ONE_FIXED - 1;

	if (renderVertexPtr->Z > 5000) {
		int a = (renderVertexPtr->Z - 5000);

		if (a > 4096) {
			blueI = (blueI * 4096) / a;
		}
	}

	blueI >>= 8;
	redI >>= 9;

	if (redI > 255) {
		redI = 255;
	}

	/* KJL 12:41:54 05/10/98 - red/green swapped, whilst testing colours */
	renderVertexPtr->R = 255;
	ColourIntensityArray[vertexNumber].R = 255;
	renderVertexPtr->B = 255;
	ColourIntensityArray[vertexNumber].B = 255;
	renderVertexPtr->G = blueI;
	ColourIntensityArray[vertexNumber].G = blueI;
	renderVertexPtr->SpecularR = 255;//specularR;
	ColourIntensityArray[vertexNumber].SpecularR = 255;//specularR;
	renderVertexPtr->SpecularG = redI;
	ColourIntensityArray[vertexNumber].SpecularG = redI;
	renderVertexPtr->SpecularB = 255;//specularB;
	ColourIntensityArray[vertexNumber].SpecularB = 255;//specularB;
}

// VertexIntensity_ImageIntensifier: a corner in the marine's night vision: green, full up to 9096 away, then less, as 4096 over (the depth less 5000), and a white shine from the
// lights that reach it. Kept in ColourIntensityArray.
static void VertexIntensity_ImageIntensifier(RENDERVERTEX *renderVertexPtr)
{
	int greenI;
	int specular;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = ColourIntensityArray[vertexNumber].SpecularR;
		renderVertexPtr->SpecularG = ColourIntensityArray[vertexNumber].SpecularG;
		renderVertexPtr->SpecularB = ColourIntensityArray[vertexNumber].SpecularB;
		return;
	}

	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
	{
		VECTORCH *vertexNormalPtr = Global_ShapeVNormals + vertexNumber;
		VECTORCH *vertexPtr = Global_ShapePoints + vertexNumber;
		LIGHTBLOCK **larrayptr;
		LIGHTBLOCK *lptr;
		int i;
		greenI = 0;
		specular = 0;
		larrayptr = LightSourcesForObject;

		for (i = NumLightSourcesForObject; i != 0; i--) {
			VECTORCH vertexToLight;
			int distanceToLight;
			lptr = *larrayptr++;
			vertexToLight.vx = lptr->LocalLP.vx - vertexPtr->vx;
			vertexToLight.vy = lptr->LocalLP.vy - vertexPtr->vy;
			vertexToLight.vz = lptr->LocalLP.vz - vertexPtr->vz;
			{
				int dx, dy, dz;
				dx = vertexToLight.vx;

				if (dx < 0) {
					dx = -dx;
				}

				dy = vertexToLight.vy;

				if (dy < 0) {
					dy = -dy;
				}

				dz = vertexToLight.vz;

				if (dz < 0) {
					dz = -dz;
				}

				if (dx > dy) {
					if (dx > dz) {
						distanceToLight = dx + ((dy + dz) >> 2);
					} else {
						distanceToLight = dz + ((dy + dx) >> 2);
					}
				} else {
					if (dy > dz) {
						distanceToLight = dy + ((dx + dz) >> 2);
					} else {
						distanceToLight = dz + ((dx + dy) >> 2);
					}
				}
			}

			if (distanceToLight < lptr->LightRange) {
				int idot = MUL_FIXED(lptr->LightRange - distanceToLight, lptr->BrightnessOverRange);

				if (distanceToLight > 0) {
					int dotproduct = MUL_FIXED(vertexNormalPtr->vx, vertexToLight.vx)
					                 + MUL_FIXED(vertexNormalPtr->vy, vertexToLight.vy)
					                 + MUL_FIXED(vertexNormalPtr->vz, vertexToLight.vz);

					if (dotproduct > 0) {
						idot = (WideMulNarrowDiv(idot, dotproduct, distanceToLight) + idot / 4);
					} else {
						idot /= 4;
					}
				}

				if (idot < 0) {
					LOCALASSERT(idot >= 0);
				}

				specular = LightSumHeld(specular, idot);
			}
		}
	}
	greenI = 255;

	if (renderVertexPtr->Z > 5000) {
		int a = (renderVertexPtr->Z - 5000);

		if (a > 4096) {
			greenI = (greenI * 4096) / a;
		}
	}

	renderVertexPtr->G = greenI;
	ColourIntensityArray[vertexNumber].G = greenI;
	renderVertexPtr->R = 0;
	ColourIntensityArray[vertexNumber].R = 0;
	renderVertexPtr->B = 0;
	ColourIntensityArray[vertexNumber].B = 0;
	specular >>= 7;

	if (specular > 254) {
		specular = 254;
	}

	LOCALASSERT(specular >= 0 && specular <= 254);
	renderVertexPtr->SpecularR = specular;
	ColourIntensityArray[vertexNumber].SpecularR = specular;
	renderVertexPtr->SpecularG = specular;
	ColourIntensityArray[vertexNumber].SpecularG = specular;
	renderVertexPtr->SpecularB = specular;
	ColourIntensityArray[vertexNumber].SpecularB = specular;
}

// VertexIntensity_Alien_Sense: a corner in the Alien's sense: white, full up to 6024 away, then less, as 1024 over (the depth less 5000), with no shine (black in AvPx's echo
// mode, echo_sense.h). Kept in ColourIntensityArray.
static void VertexIntensity_Alien_Sense(RENDERVERTEX *renderVertexPtr)
{
	int intensity;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = 0;
		renderVertexPtr->SpecularG = 0;
		renderVertexPtr->SpecularB = 0;
		return;
	}

	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
	intensity = EchoSense_WorldLight(255);   // 255, but black in AvPx's echo mode, where only what a sound lights shows (echo_sense.h)

	if (renderVertexPtr->Z > 5000) {
		int a = (renderVertexPtr->Z - 5000);

		if (a > 1024) {
			intensity = (intensity * 1024) / a;
		}
	}

	renderVertexPtr->R = intensity;
	ColourIntensityArray[vertexNumber].R = intensity;
	renderVertexPtr->G = intensity;
	ColourIntensityArray[vertexNumber].G = intensity;
	renderVertexPtr->B = intensity;
	ColourIntensityArray[vertexNumber].B = intensity;
	renderVertexPtr->SpecularR = 0;
	renderVertexPtr->SpecularG = 0;
	renderVertexPtr->SpecularB = 0;
}

// VertexIntensity_Standard_Opt: a corner lit the usual way. A pre-lit shape starts from the colour its file gives each corner; each light
// in range adds its colour, by how near it is and by how squarely the corner faces it (half of that and an eighth of the light, or an
// eighth when it faces away), the sums held at their largest (LightSumHeld). Lights neither pre-lit nor marked LFlag_NoSpecular add a
// shine too. A body on fire is drawn darker. The gun and the hands also get GunSunFacing. Kept in ColourIntensityArray.
static void VertexIntensity_Standard_Opt(RENDERVERTEX *renderVertexPtr)
{
	int redI, greenI, blueI;
	int specularR, specularG, specularB;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = ColourIntensityArray[vertexNumber].SpecularR;
		renderVertexPtr->SpecularG = ColourIntensityArray[vertexNumber].SpecularG;
		renderVertexPtr->SpecularB = ColourIntensityArray[vertexNumber].SpecularB;
		renderVertexPtr->SunFacing = ColourIntensityArray[vertexNumber].SunFacing;
		return;
	}

	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
	{
		VECTORCH *vertexNormalPtr = Global_ShapeVNormals + vertexNumber;
		VECTORCH *vertexPtr = Global_ShapePoints + vertexNumber;
		LIGHTBLOCK **larrayptr;
		LIGHTBLOCK *lptr;
		int i;

		if (Global_ShapeHeaderPtr->shapeflags & ShapeFlag_PreLit) {
			unsigned int packedI = Global_EID_IPtr[vertexNumber];
			blueI = (packedI & 255) * 257;
			packedI >>= 8;
			greenI = (packedI & 255) * 257;
			packedI >>= 8;
			redI = (packedI & 255) * 257;
		} else {
			redI = 0;
			greenI = 0;
			blueI = 0;
		}

		specularR = 0;
		specularG = 0;
		specularB = 0;
		larrayptr = LightSourcesForObject;

		for (i = NumLightSourcesForObject; i != 0; i--) {
			VECTORCH vertexToLight;
			int distanceToLight;
			lptr = *larrayptr++;
			vertexToLight.vx = lptr->LocalLP.vx - vertexPtr->vx;
			vertexToLight.vy = lptr->LocalLP.vy - vertexPtr->vy;
			vertexToLight.vz = lptr->LocalLP.vz - vertexPtr->vz;
			{
				int dx, dy, dz;
				dx = vertexToLight.vx;

				if (dx < 0) {
					dx = -dx;
				}

				dy = vertexToLight.vy;

				if (dy < 0) {
					dy = -dy;
				}

				dz = vertexToLight.vz;

				if (dz < 0) {
					dz = -dz;
				}

				if (dx > dy) {
					if (dx > dz) {
						distanceToLight = dx + ((dy + dz) >> 2);
					} else {
						distanceToLight = dz + ((dy + dx) >> 2);
					}
				} else {
					if (dy > dz) {
						distanceToLight = dy + ((dx + dz) >> 2);
					} else {
						distanceToLight = dz + ((dx + dy) >> 2);
					}
				}
			}

			if (distanceToLight < lptr->LightRange) {
				int idot = MUL_FIXED(lptr->LightRange - distanceToLight, lptr->BrightnessOverRange);
				int r, g, b;

				if (distanceToLight > 0) {
					int dotproduct = MUL_FIXED(vertexNormalPtr->vx, vertexToLight.vx)
					                 + MUL_FIXED(vertexNormalPtr->vy, vertexToLight.vy)
					                 + MUL_FIXED(vertexNormalPtr->vz, vertexToLight.vz);

					if (dotproduct > 0) {
						idot = (WideMulNarrowDiv(idot, dotproduct, distanceToLight) + idot / 4) / 2;
					} else {
						idot /= 8;
					}
				}

				r = MUL_FIXED(idot, lptr->RedScale);
				g = MUL_FIXED(idot, lptr->GreenScale);
				b = MUL_FIXED(idot, lptr->BlueScale);
				redI = LightSumHeld(redI, r);
				greenI = LightSumHeld(greenI, g);
				blueI = LightSumHeld(blueI, b);

				if (!(lptr->LightFlags & LFlag_PreLitSource)
				    && !(lptr->LightFlags & LFlag_NoSpecular)) {
					specularR = LightSumHeld(specularR, r);
					specularG = LightSumHeld(specularG, g);
					specularB = LightSumHeld(specularB, b);
				}
			}
		}
	}

	if (Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_ONFIRE) {
		specularR >>= 2;
		specularG >>= 2;
		specularB >>= 2;
		redI >>= 1;
		greenI >>= 1;
		blueI >>= 1;
	}

	/* Intensity for Textures */
	redI >>= 8;

	if (redI > 255) {
		redI = 255;
	}

	renderVertexPtr->R = redI;
	ColourIntensityArray[vertexNumber].R = redI;
	greenI >>= 8;

	if (greenI > 255) {
		greenI = 255;
	}

	renderVertexPtr->G = greenI;
	ColourIntensityArray[vertexNumber].G = greenI;
	blueI >>= 8;

	if (blueI > 255) {
		blueI = 255;
	}

	renderVertexPtr->B = blueI;
	ColourIntensityArray[vertexNumber].B = blueI;
	specularR >>= 10;

	if (specularR > 255) {
		specularR = 255;
	}

	renderVertexPtr->SpecularR = specularR;
	ColourIntensityArray[vertexNumber].SpecularR = specularR;
	specularG >>= 10;

	if (specularG > 255) {
		specularG = 255;
	}

	renderVertexPtr->SpecularG = specularG;
	ColourIntensityArray[vertexNumber].SpecularG = specularG;
	specularB >>= 10;

	if (specularB > 255) {
		specularB = 255;
	}

	renderVertexPtr->SpecularB = specularB;
	ColourIntensityArray[vertexNumber].SpecularB = specularB;

	// THE SUN ON THE GUN (GunSunFacing, above): how squarely this corner faces the sun, for the gun and the hands only
	unsigned char const sunFacing = gunLayer ? GunSunFacing(Global_ShapeVNormals ? Global_ShapeVNormals + vertexNumber : 0) : 0;

	renderVertexPtr->SunFacing = sunFacing;
	ColourIntensityArray[vertexNumber].SunFacing = sunFacing;
}

// VertexIntensity_FullBright: a corner at full light, white, with no shine.
static void VertexIntensity_FullBright(RENDERVERTEX *renderVertexPtr)
{
	int vertexNumber = *VertexNumberPtr;
	renderVertexPtr->R = 255;
	ColourIntensityArray[vertexNumber].R = 255;
	renderVertexPtr->G = 255;
	ColourIntensityArray[vertexNumber].G = 255;
	renderVertexPtr->B = 255;
	ColourIntensityArray[vertexNumber].B = 255;
	renderVertexPtr->SpecularR = 0;
	ColourIntensityArray[vertexNumber].SpecularR = 0;
	renderVertexPtr->SpecularG = 0;
	ColourIntensityArray[vertexNumber].SpecularG = 0;
	renderVertexPtr->SpecularB = 0;
	ColourIntensityArray[vertexNumber].SpecularB = 0;
}

// VertexIntensity_DiscoInferno: a corner lit as VertexIntensity_Standard_Opt does, then its light and shine shared out between red, green
// and blue by waves that cross the world on x, y and z and move with CloakingPhase (the DISCOINFERNO and TRIPTASTIC cheats).
static void VertexIntensity_DiscoInferno(RENDERVERTEX *renderVertexPtr)
{
	int redI, greenI, blueI;
	int specularR, specularG, specularB;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = ColourIntensityArray[vertexNumber].SpecularR;
		renderVertexPtr->SpecularG = ColourIntensityArray[vertexNumber].SpecularG;
		renderVertexPtr->SpecularB = ColourIntensityArray[vertexNumber].SpecularB;
		return;
	}

	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
	{
		VECTORCH *vertexNormalPtr = Global_ShapeVNormals + vertexNumber;
		VECTORCH *vertexPtr = Global_ShapePoints + vertexNumber;
		LIGHTBLOCK **larrayptr;
		LIGHTBLOCK *lptr;
		int i;

		if (Global_ShapeHeaderPtr->shapeflags & ShapeFlag_PreLit) {
			unsigned int packedI = Global_EID_IPtr[vertexNumber];
			blueI = (packedI & 255) * 257;
			packedI >>= 8;
			greenI = (packedI & 255) * 257;
			packedI >>= 8;
			redI = (packedI & 255) * 257;
		} else {
			redI = 0;
			greenI = 0;
			blueI = 0;
		}

		specularR = 0;
		specularG = 0;
		specularB = 0;
		larrayptr = LightSourcesForObject;

		for (i = NumLightSourcesForObject; i != 0; i--) {
			VECTORCH vertexToLight;
			int distanceToLight;
			lptr = *larrayptr++;
			vertexToLight.vx = lptr->LocalLP.vx - vertexPtr->vx;
			vertexToLight.vy = lptr->LocalLP.vy - vertexPtr->vy;
			vertexToLight.vz = lptr->LocalLP.vz - vertexPtr->vz;
			{
				int dx, dy, dz;
				dx = vertexToLight.vx;

				if (dx < 0) {
					dx = -dx;
				}

				dy = vertexToLight.vy;

				if (dy < 0) {
					dy = -dy;
				}

				dz = vertexToLight.vz;

				if (dz < 0) {
					dz = -dz;
				}

				if (dx > dy) {
					if (dx > dz) {
						distanceToLight = dx + ((dy + dz) >> 2);
					} else {
						distanceToLight = dz + ((dy + dx) >> 2);
					}
				} else {
					if (dy > dz) {
						distanceToLight = dy + ((dx + dz) >> 2);
					} else {
						distanceToLight = dz + ((dx + dy) >> 2);
					}
				}
			}

			if (distanceToLight < lptr->LightRange) {
				int idot = MUL_FIXED(lptr->LightRange - distanceToLight, lptr->BrightnessOverRange);
				int r, g, b;

				if (distanceToLight > 0) {
					int dotproduct = MUL_FIXED(vertexNormalPtr->vx, vertexToLight.vx)
					                 + MUL_FIXED(vertexNormalPtr->vy, vertexToLight.vy)
					                 + MUL_FIXED(vertexNormalPtr->vz, vertexToLight.vz);

					if (dotproduct > 0) {
						idot = (WideMulNarrowDiv(idot, dotproduct, distanceToLight) + idot / 4) / 2;
					} else {
						idot /= 8;
					}
				}

				r = MUL_FIXED(idot, lptr->RedScale);
				g = MUL_FIXED(idot, lptr->GreenScale);
				b = MUL_FIXED(idot, lptr->BlueScale);
				redI = LightSumHeld(redI, r);
				greenI = LightSumHeld(greenI, g);
				blueI = LightSumHeld(blueI, b);

				if (!(lptr->LightFlags & LFlag_PreLitSource)
				    && !(lptr->LightFlags & LFlag_NoSpecular)) {
					specularR = LightSumHeld(specularR, r);
					specularG = LightSumHeld(specularG, g);
					specularB = LightSumHeld(specularB, b);
				}
			}
		}
	}

	if (Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_ONFIRE) {
		specularR >>= 2;
		specularG >>= 2;
		specularB >>= 2;
		redI >>= 1;
		greenI >>= 1;
		blueI >>= 1;
	}

	{
		int i = (redI + greenI + blueI);
		int si = (specularR + specularG + specularB);
		VECTORCH vertex = Global_ShapePoints[vertexNumber];
		int r, g, b;
		vertex.vx += Global_ODB_Ptr->ObWorld.vx;
		vertex.vy += Global_ODB_Ptr->ObWorld.vy;
		vertex.vz += Global_ODB_Ptr->ObWorld.vz;
		r = GetSin((vertex.vx + CloakingPhase) & 4095);
		r = MUL_FIXED(r, r);
		redI = MUL_FIXED(r, i);
		specularR = MUL_FIXED(r, si);
		g = GetSin((vertex.vy + CloakingPhase / 2) & 4095);
		g = MUL_FIXED(g, g);
		greenI = MUL_FIXED(g, i);
		specularG = MUL_FIXED(g, si);
		b = GetSin((vertex.vz + CloakingPhase * 3) & 4095);
		b = MUL_FIXED(b, b);
		blueI = MUL_FIXED(b, i);
		specularB = MUL_FIXED(b, si);
	}

	/* Intensity for Textures */
	redI >>= 8;

	if (redI > 255) {
		redI = 255;
	}

	renderVertexPtr->R = redI;
	ColourIntensityArray[vertexNumber].R = redI;
	greenI >>= 8;

	if (greenI > 255) {
		greenI = 255;
	}

	renderVertexPtr->G = greenI;
	ColourIntensityArray[vertexNumber].G = greenI;
	blueI >>= 8;

	if (blueI > 255) {
		blueI = 255;
	}

	renderVertexPtr->B = blueI;
	ColourIntensityArray[vertexNumber].B = blueI;
	specularR >>= 10;

	if (specularR > 255) {
		specularR = 255;
	}

	renderVertexPtr->SpecularR = specularR;
	ColourIntensityArray[vertexNumber].SpecularR = specularR;
	specularG >>= 10;

	if (specularG > 255) {
		specularG = 255;
	}

	renderVertexPtr->SpecularG = specularG;
	ColourIntensityArray[vertexNumber].SpecularG = specularG;
	specularB >>= 10;

	if (specularB > 255) {
		specularB = 255;
	}

	renderVertexPtr->SpecularB = specularB;
	ColourIntensityArray[vertexNumber].SpecularB = specularB;
}

// VertexIntensity_Underwater: a corner lit as VertexIntensity_Standard_Opt does, with a blue shine of at least four times its depth, so
// the far world fades to blue (the UNDERWATER cheat).
static void VertexIntensity_Underwater(RENDERVERTEX *renderVertexPtr)
{
	int redI, greenI, blueI;
	int specularR, specularG, specularB;
	int vertexNumber = *VertexNumberPtr;

	if (ColourIntensityArray[vertexNumber].Stamp == ObjectCounter) {
		renderVertexPtr->R = ColourIntensityArray[vertexNumber].R;
		renderVertexPtr->G = ColourIntensityArray[vertexNumber].G;
		renderVertexPtr->B = ColourIntensityArray[vertexNumber].B;
		renderVertexPtr->SpecularR = ColourIntensityArray[vertexNumber].SpecularR;
		renderVertexPtr->SpecularG = ColourIntensityArray[vertexNumber].SpecularG;
		renderVertexPtr->SpecularB = ColourIntensityArray[vertexNumber].SpecularB;
		return;
	}

	ColourIntensityArray[vertexNumber].Stamp = ObjectCounter;
	{
		VECTORCH *vertexNormalPtr = Global_ShapeVNormals + vertexNumber;
		VECTORCH *vertexPtr = Global_ShapePoints + vertexNumber;
		LIGHTBLOCK **larrayptr;
		LIGHTBLOCK *lptr;
		int i;

		if (Global_ShapeHeaderPtr->shapeflags & ShapeFlag_PreLit) {
			unsigned int packedI = Global_EID_IPtr[vertexNumber];
			blueI = (packedI & 255) * 257;
			packedI >>= 8;
			greenI = (packedI & 255) * 257;
			packedI >>= 8;
			redI = (packedI & 255) * 257;
		} else {
			redI = 0;
			greenI = 0;
			blueI = 0;
		}

		specularR = 0;
		specularG = 0;
		specularB = 0;
		larrayptr = LightSourcesForObject;

		for (i = NumLightSourcesForObject; i != 0; i--) {
			VECTORCH vertexToLight;
			int distanceToLight;
			lptr = *larrayptr++;
			vertexToLight.vx = lptr->LocalLP.vx - vertexPtr->vx;
			vertexToLight.vy = lptr->LocalLP.vy - vertexPtr->vy;
			vertexToLight.vz = lptr->LocalLP.vz - vertexPtr->vz;
			{
				int dx, dy, dz;
				dx = vertexToLight.vx;

				if (dx < 0) {
					dx = -dx;
				}

				dy = vertexToLight.vy;

				if (dy < 0) {
					dy = -dy;
				}

				dz = vertexToLight.vz;

				if (dz < 0) {
					dz = -dz;
				}

				if (dx > dy) {
					if (dx > dz) {
						distanceToLight = dx + ((dy + dz) >> 2);
					} else {
						distanceToLight = dz + ((dy + dx) >> 2);
					}
				} else {
					if (dy > dz) {
						distanceToLight = dy + ((dx + dz) >> 2);
					} else {
						distanceToLight = dz + ((dx + dy) >> 2);
					}
				}
			}

			if (distanceToLight < lptr->LightRange) {
				int idot = MUL_FIXED(lptr->LightRange - distanceToLight, lptr->BrightnessOverRange);
				int r, g, b;

				if (distanceToLight > 0) {
					int dotproduct = MUL_FIXED(vertexNormalPtr->vx, vertexToLight.vx)
					                 + MUL_FIXED(vertexNormalPtr->vy, vertexToLight.vy)
					                 + MUL_FIXED(vertexNormalPtr->vz, vertexToLight.vz);

					if (dotproduct > 0) {
						idot = (WideMulNarrowDiv(idot, dotproduct, distanceToLight) + idot / 4) / 2;
					} else {
						idot /= 8;
					}
				}

				r = MUL_FIXED(idot, lptr->RedScale);
				g = MUL_FIXED(idot, lptr->GreenScale);
				b = MUL_FIXED(idot, lptr->BlueScale);
				redI = LightSumHeld(redI, r);
				greenI = LightSumHeld(greenI, g);
				blueI = LightSumHeld(blueI, b);

				if (!(lptr->LightFlags & LFlag_PreLitSource)
				    && !(lptr->LightFlags & LFlag_NoSpecular)) {
					specularR = LightSumHeld(specularR, r);
					specularG = LightSumHeld(specularG, g);
					specularB = LightSumHeld(specularB, b);
				}
			}
		}
	}

	if (Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_ONFIRE) {
		specularR >>= 2;
		specularG >>= 2;
		specularB >>= 2;
		redI >>= 1;
		greenI >>= 1;
		blueI >>= 1;
	}

	if (specularB < renderVertexPtr->Z * 4) {
		specularB = renderVertexPtr->Z * 4;
	}

	/* Intensity for Textures */
	redI >>= 8;

	if (redI > 255) {
		redI = 255;
	}

	renderVertexPtr->R = redI;
	ColourIntensityArray[vertexNumber].R = redI;
	greenI >>= 8;

	if (greenI > 255) {
		greenI = 255;
	}

	renderVertexPtr->G = greenI;
	ColourIntensityArray[vertexNumber].G = greenI;
	blueI >>= 8;

	if (blueI > 255) {
		blueI = 255;
	}

	renderVertexPtr->B = blueI;
	ColourIntensityArray[vertexNumber].B = blueI;
	specularR >>= 10;

	if (specularR > 255) {
		specularR = 255;
	}

	renderVertexPtr->SpecularR = specularR;
	ColourIntensityArray[vertexNumber].SpecularR = specularR;
	specularG >>= 10;

	if (specularG > 255) {
		specularG = 255;
	}

	renderVertexPtr->SpecularG = specularG;
	ColourIntensityArray[vertexNumber].SpecularG = specularG;
	specularB >>= 10;

	if (specularB > 255) {
		specularB = 255;
	}

	renderVertexPtr->SpecularB = specularB;
	ColourIntensityArray[vertexNumber].SpecularB = specularB;
}

/*KJL***********************************************************************
* The following functions have been transplanted from the old shape.c, and *
* will probably be found a new home at some point in the future.           *
***********************************************************************KJL*/

/*

 Texture Animation

*/

// GetTxAnimArrayZ: the list of picture-animation sequences of polygon item of a shape, or nothing when the polygon is not animated or
// the shape is not there. Every caller passes a number from a walk of the shape's polygons (item_num < numitems).
int *GetTxAnimArrayZ(int shape, int item)
{
	int **item_array_ptr;
	int **shape_textures;
	int *item_ptr;
	POLYHEADER *pheader;
	SHAPEHEADER *sptr = GetShapeData(shape);

	if (sptr && sptr->sh_textures && sptr->items) {
		item_array_ptr = sptr->items;
		shape_textures = sptr->sh_textures;
		item_ptr = item_array_ptr[item];
		pheader  = (POLYHEADER *) item_ptr;

		if (pheader->PolyFlags & iflag_txanim) {
			return (int *) shape_textures[pheader->PolyColour >> TxDefn];
		}
	}

	return 0;
}

// An animated polygon has a list of animation sequences, and an empty entry marks the end of the list. The game asks for
// sequences by number, and a shape from a level file can have fewer than the game expects: a switch expects two, for
// example. This finds one without looking past the end of the list, and gives back nothing if it isn't there.
static TXANIMHEADER *FindTxAnimSequence(TXANIMHEADER **sequences, int sequence)
{
	if (sequence < 0)
	{
		return 0;
	}

	for (int i = 0; i < sequence; i++)
	{
		if (!sequences[i])
		{
			return 0;
		}
	}

	return sequences[sequence];
}

// GetTxAnimDataZ: sequence number sequence of that list, found by FindTxAnimSequence, or nothing when it is not there.
TXANIMHEADER *GetTxAnimDataZ(int shape, int item, int sequence)
{
	TXANIMHEADER **txah_ptr;
	int **item_array_ptr;
	int **shape_textures;
	int *item_ptr;
	POLYHEADER *pheader;
	SHAPEHEADER *sptr = GetShapeData(shape);

	if (sptr && sptr->sh_textures && sptr->items) {
		item_array_ptr = sptr->items;
		shape_textures = sptr->sh_textures;
		item_ptr = item_array_ptr[item];
		pheader  = (POLYHEADER *) item_ptr;

		if (pheader->PolyFlags & iflag_txanim) {
			txah_ptr = (TXANIMHEADER **) shape_textures[pheader->PolyColour >> TxDefn];
			txah_ptr++;     /* Skip sequence shadow */
			return FindTxAnimSequence(txah_ptr, sequence);
		}
	}

	return 0;
}

/*

 This function copies the TXANIMHEADER from the shape data item sequence
 selected by the TXACTRLBLK to the TXANIMHEADER in the TXACTRLBLK

*/

// GetTxAnimHeaderFromShape: copies the sequence a control block chose, from the shape into the block (see above), and gives it back.
// With no such sequence it gives back nothing and the block's flags are 0, so nothing plays.
TXANIMHEADER *GetTxAnimHeaderFromShape(TXACTRLBLK *taptr, int shape)
{
	TXANIMHEADER *txah = GetTxAnimDataZ(shape, taptr->tac_item, taptr->tac_sequence);

	if (txah) {
		taptr->tac_txah.txa_flags        = txah->txa_flags;
		taptr->tac_txah.txa_state        = txah->txa_state;
		taptr->tac_txah.txa_numframes    = txah->txa_numframes;
		taptr->tac_txah.txa_framedata    = txah->txa_framedata;
		taptr->tac_txah.txa_currentframe = txah->txa_currentframe;
		taptr->tac_txah.txa_maxframe     = txah->txa_maxframe;
		taptr->tac_txah.txa_speed        = txah->txa_speed;
	}
	else
	{
		// There's no such sequence, so there's nothing to play. With no flags set, UpdateTxAnim leaves this alone.
		taptr->tac_txah.txa_flags = 0;
	}

	return txah;
}


/*

 Texture Animation Control Blocks are used to update animation. At the start
 of "AddShape()" the relevant control block values are copied across to the
 item TXANIMHEADER.

*/

// UpdateTxAnim: moves a playing animation on by this frame's time times its speed, backwards when it plays in reverse; at an end it
// stops there (txa_flag_noloop) or goes round again.
void UpdateTxAnim(TXANIMHEADER *txah)
{
	int UpdateRate;

	if (txah->txa_flags & txa_flag_play) {
		/* How fast do we go? */
		if (txah->txa_flags & txa_flag_quantiseframetime) {
			/* This option is still being designed and tested */
			UpdateRate = txah->txa_speed & (~4096);     /* 1/16th */

			if (UpdateRate < 4096) {
				UpdateRate = 4096;
			}
		}

		UpdateRate = MUL_FIXED(NormalFrameTime, txah->txa_speed);

		/* Update the current frame */
		if (txah->txa_flags & txa_flag_reverse) {
			txah->txa_currentframe -= UpdateRate;

			if (txah->txa_currentframe < 0) {
				if (txah->txa_flags & txa_flag_noloop) {
					txah->txa_currentframe = 0;
				} else {
					txah->txa_currentframe += txah->txa_maxframe;
				}
			}
		} else {
			txah->txa_currentframe += UpdateRate;

			if (txah->txa_currentframe >= txah->txa_maxframe) {
				if (txah->txa_flags & txa_flag_noloop) {
					txah->txa_currentframe = txah->txa_maxframe - 1;
				} else {
					txah->txa_currentframe -= txah->txa_maxframe;
				}
			}
		}
	}
}

// Display block TXACTRLBLKS pass their data on to shape TXANIMHEADERs
void ControlTextureAnimation(DISPLAYBLOCK *dptr)
{
	TXANIMHEADER *txah;
	int *iptr;
	TXACTRLBLK *taptr = dptr->ObTxAnimCtrlBlks;

	while (taptr) {
		/* Update animation for the display block TXACTRLBLK */
		LOCALASSERT(&(taptr->tac_txah));
		UpdateTxAnim(&taptr->tac_txah);
		/* Get the TXANIMHEADER from the shape data */
		txah = taptr->tac_txah_s;
		iptr = taptr->tac_txarray;

		// If the shape has no such sequence, the polygon stays on the one it had. Telling it the new number would send
		// CreateTxAnimUVArray looking for a sequence that isn't there.
		if (txah && iptr)
		{
			/* Copy across the current frame */
			txah->txa_currentframe = taptr->tac_txah.txa_currentframe;
			*iptr = taptr->tac_sequence;
		}

		taptr = taptr->tac_next;
	}
}

// CreateTxAnimUVArray: an animated polygon's places on its picture for this frame, into uv_array (maxpolypts pairs): the frame shown and
// the next one blended by how far between them it is, turned and scaled by the frames' own turn and scale. The polygon's picture number
// is set to the frame's (written into the shape data).
void CreateTxAnimUVArray(int *txa_data, int *uv_array, int *shapeitemptr)
{
	TXANIMHEADER **txah_ptr;
	TXANIMHEADER *txah;
	TXANIMFRAME *txaf;
	TXANIMFRAME *txaf0;
	TXANIMFRAME *txaf1;
	int CurrentFrame, NextFrame, Alpha, OneMinusAlpha;
	int i;
	int *iptr;
	int Orient, Scale;
	int OrientX, OrientY;
	int ScaleX, ScaleY;
	int sin, cos;
	int x, y;
	int x1, y1;
	int o1, o2, od;
	POLYHEADER *pheader = (POLYHEADER *) shapeitemptr;
	/* The sequence # will have been copied across by the control block */
	// The list is a row of pointer-sized places (chunk_load.cpp makes it): the first holds the number of the sequence shown, in its
	// first 4 bytes, and the sequences start at the second place. One int on is the second place only where a pointer is 4 bytes; on
	// a 64-bit build it is the middle of the first place. (Changed 2026-12-15 for the AvP port.)
	int sequence = *txa_data;
	txah_ptr = (TXANIMHEADER **) txa_data + 1;
	txah = FindTxAnimSequence(txah_ptr, sequence);

	// A shape from a level file can have a polygon with no sequences at all, or a sequence with no frames, which has no list
	// of frames to read. Its corners all get the same place in the image, so nothing looks right, but nothing goes wrong. All
	// three callers give an array of this size.
	if (!txah || txah->txa_numframes < 1)
	{
		for (i = 0; i < maxpolypts * 2; i++)
		{
			uv_array[i] = 0;
		}

		return;
	}

	txaf = txah->txa_framedata;

	// Because the current frame can be set from outside, clamp it first. An animation with one frame has a last frame of
	// 0, which makes the first test give -1, so the test for below 0 has to come second.
	if (txah->txa_currentframe >= txah->txa_maxframe) {
		txah->txa_currentframe = txah->txa_maxframe - 1;
	}

	if (txah->txa_currentframe < 0) {
		txah->txa_currentframe = 0;
	}

	/* Frame # */
	CurrentFrame  = txah->txa_currentframe >> 16;
	Alpha         = txah->txa_currentframe - (CurrentFrame << 16);
	OneMinusAlpha = ONE_FIXED - Alpha;
	/* Start and End Frame */
	NextFrame = CurrentFrame + 1;

	if (NextFrame >= txah->txa_numframes) {
		NextFrame = 0;
	}

	txaf0 = &txaf[CurrentFrame];
	txaf1 = &txaf[NextFrame];
	/*

	Write the image index back to the item by overwriting the shape data.
	This is not elegant but it is one of the kind of things you expect to
	have happen when a major new feature is retro-fitted to a system.

	*/
	pheader->PolyColour &= ClrTxIndex;
	pheader->PolyColour |= txaf0->txf_image;

	// The corners' places on the picture, in 16.16 fixed point, as in 1999, so that a flowing animation moves by less than a texel at a
	// time. The two drawing functions that take an animated polygon read them that way (d3d_render.cpp). See texture_animation.h.
	TextureAnimation_Corners(txaf0->txf_uvdata, txaf1->txf_uvdata, txaf0->txf_numuvs, Alpha, (txah->txa_flags & txa_flag_interpolate_uvs) != 0, uv_array);

	/* Interpolate Orient and Scale */
	o1 = txaf0->txf_orient;
	o2 = txaf1->txf_orient;

	if (o1 == o2) {
		Orient = o1;
	} else {
		od = o1 - o2;

		if (od < 0) {
			od = -od;
		}

		if (od >= deg180) {
			o1 <<= (32 - 12);
			o1 >>= (32 - 12);
			o2 <<= (32 - 12);
			o2 >>= (32 - 12);
		}

		Orient = MUL_FIXED(o1, OneMinusAlpha) + MUL_FIXED(o2, Alpha);
		Orient &= wrap360;
	}

	if (txaf0->txf_scale == txaf1->txf_scale) {
		Scale = txaf0->txf_scale;
	} else {
		Scale = WideMul2NarrowDiv(txaf0->txf_scale, OneMinusAlpha,
		                          txaf1->txf_scale, Alpha, ONE_FIXED);
	}

	/* Interpolate Orient and Scale Origins */
	if (txaf0->txf_orientx == txaf1->txf_orientx) {
		OrientX = txaf0->txf_orientx;
	} else {
		OrientX = MUL_FIXED(txaf0->txf_orientx, OneMinusAlpha)
		          + MUL_FIXED(txaf1->txf_orientx, Alpha);
	}

	if (txaf0->txf_orienty == txaf1->txf_orienty) {
		OrientY = txaf0->txf_orienty;
	} else {
		OrientY = MUL_FIXED(txaf0->txf_orienty, OneMinusAlpha)
		          + MUL_FIXED(txaf1->txf_orienty, Alpha);
	}

	if (txaf0->txf_scalex == txaf1->txf_scalex) {
		ScaleX = txaf0->txf_scalex;
	} else {
		ScaleX = MUL_FIXED(txaf0->txf_scalex, OneMinusAlpha)
		         + MUL_FIXED(txaf1->txf_scalex, Alpha);
	}

	if (txaf0->txf_scaley == txaf1->txf_scaley) {
		ScaleY = txaf0->txf_scaley;
	} else {
		ScaleY = MUL_FIXED(txaf0->txf_scaley, OneMinusAlpha)
		         + MUL_FIXED(txaf1->txf_scaley, Alpha);
	}

#if 0
	textprint("Alpha         = %d\n", Alpha);
	textprint("OneMinusAlpha = %d\n", OneMinusAlpha);
	textprint("Orient = %d\n", Orient);
	textprint("txaf0->txf_scale = %d\n", txaf0->txf_scale);
	textprint("txaf1->txf_scale = %d\n", txaf1->txf_scale);
	textprint("Scale  = %d\n", Scale);
#endif

	/* Rotate UV Array */
	if (Orient) {
		sin = GetSin(Orient);
		cos = GetCos(Orient);
		iptr = uv_array;

		for (i = txaf0->txf_numuvs; i != 0; i--) {
			x = iptr[0] - OrientX;
			y = iptr[1] - OrientY;
			x1 = MUL_FIXED(x, cos) - MUL_FIXED(y, sin);
			y1 = MUL_FIXED(x, sin) + MUL_FIXED(y, cos);
			iptr[0] = x1 + OrientX;
			iptr[1] = y1 + OrientY;
			iptr += 2;
		}
	}

	/* Scale UV Array */
	if (Scale != ONE_FIXED) {
		iptr = uv_array;

		for (i = txaf0->txf_numuvs; i != 0; i--) {
			x = iptr[0] - ScaleX;
			y = iptr[1] - ScaleY;
			x = MUL_FIXED(x, Scale);
			y = MUL_FIXED(y, Scale);
			iptr[0] = x + ScaleX;
			iptr[1] = y + ScaleY;
			iptr += 2;
		}
	}

#if 0
	textprint("Current Frame = %d\n", txah->txa_currentframe);
	textprint("Current Frame = %d\n", CurrentFrame);
	textprint("Next Frame    = %d\n", NextFrame);
	textprint("Alpha         = %d\n", Alpha);
#endif
}


/*

 Shape Points for Unrotated Sprites

*/

// ShapeSpritePointsInstr: a sprite's corners moved to the object's place in the view, into RotatedPts, not turned.
void ShapeSpritePointsInstr(SHAPEINSTR *shapeinstrptr)
{
	int **shapeitemarrayptr = shapeinstrptr->sh_instr_data;
	int *shapeitemptr       = *shapeitemarrayptr;
	VECTORCH *rotptsptr     = RotatedPts;
	int numitems;

	for (numitems = shapeinstrptr->sh_numitems; numitems != 0; numitems--) {
		rotptsptr->vx =  shapeitemptr[ix];
		rotptsptr->vx += Global_ODB_Ptr->ObView.vx;
		rotptsptr->vy =  shapeitemptr[iy];
		rotptsptr->vy += Global_ODB_Ptr->ObView.vy;
		rotptsptr->vz =  shapeitemptr[iz];
		rotptsptr->vz += Global_ODB_Ptr->ObView.vz;
		shapeitemptr += vsize;
		rotptsptr++;
	}
}

// FIXME
//bool IsSphereInFrustum(Sphere_t &sphere);

extern bool RenderListTintNow;               // RenderList.cpp
extern unsigned int RenderListTintColour;   // the colour of the mark (RenderList.cpp)
extern unsigned int EditorSelectedColours[];  // d3d_render.cpp: the colour of each tinted block
extern DISPLAYBLOCK *EditorSelectedBlocks[];   // d3d_render.cpp: the objects the level editor has selected (always none in the game)
extern int EditorSelectedCount;   // d3d_render.cpp: how many objects the editor has selected
extern int EditorHiddenCount;                   // d3d_render.cpp: the level editor's hidden objects (always none in the game)
extern bool EditorBlockIsHidden(const DISPLAYBLOCK *block);   // d3d_render.cpp: whether the editor hid this object

// AddShape: puts one object into the frame. It marks the editor's selected objects; takes a morph's or an animation's frame; chooses the
// lighting; runs the picture animations. A wall that the fixed buffer draws stops there, giving only its shadows. Otherwise it sets the
// view matrices for the object. A model made of parts goes to DoHModel (with the Alien's sense of life, and the heat vision's hot places,
// first); anything else gets its lights and corners, its shadows, its polygons (ShapePipeline) and its effects.
void AddShape(DISPLAYBLOCK *dptr, VIEWDESCRIPTORBLOCK *VDB_Ptr)
{
	// An object the level editor has hidden is not drawn at all. Nothing here runs in the game.
	if (EditorHiddenCount && EditorBlockIsHidden(dptr))
	{
		return;
	}


	// Everything added for the editor's selected object is marked, so it can be drawn again in green. The mark is let go of on every way out.
	struct TintForTheSelected
	{
		explicit TintForTheSelected(const DISPLAYBLOCK *block)
		{
			RenderListTintNow = false;

			for (int i = 0; block && i < EditorSelectedCount; i++)
			{
				if (EditorSelectedBlocks[i] == block)
				{
					RenderListTintNow = true;
					RenderListTintColour = EditorSelectedColours[i];
					break;
				}
			}
		}
		~TintForTheSelected() { RenderListTintNow = false; }
	} tintForTheSelected(dptr);

	SHAPEHEADER *shapeheaderptr;

	if (!dptr->ObShape && dptr->SfxPtr) {
		return;
	}

	/* KJL 12:42:38 18/05/98 - check to see if object is on fire */
	if (dptr->ObStrategyBlock) {
		if (dptr->ObStrategyBlock->SBDamageBlock.IsOnFire) {
			dptr->SpecialFXFlags |= SFXFLAG_ONFIRE;
		} else {
			dptr->SpecialFXFlags &= ~SFXFLAG_ONFIRE;
		}
	}

	/* is object a morphing one? */
	if (dptr->ObMorphCtrl) {
		LOCALASSERT(dptr->ObMorphCtrl->ObMorphHeader);
		//if(dptr->ObMorphCtrl->ObMorphHeader)
		{
			GetMorphDisplay(&MorphDisplay, dptr);
			dptr->ObShape     = MorphDisplay.md_shape1;
			dptr->ObShapeData = MorphDisplay.md_sptr1;
			shapeheaderptr    = MorphDisplay.md_sptr1;
		}
	} else {
		shapeheaderptr = GetShapeData(dptr->ObShape);
		/* It is important to pass this SHAPEHEADER* on to the display block */
		dptr->ObShapeData = shapeheaderptr;

		// A display block with no shape behind its number (a shape the game asked for by a name no loaded file holds) is drawn as nothing:
		// everything below reads the shape's header. What made the block says so in the log (ShapeMissing_Say, chunk_load.h).
		// (Added 2026-12-01 for the AvP port.)
		if (!shapeheaderptr) {
			return;
		}

		// I've put this inside the else so that it does
		// not conflict with morphing !!!
		// make sure dptr->ObShapeData is up to date before
		// doing CopyAnimationFrameToShape

		if (dptr->ShapeAnimControlBlock) {
			if (!(dptr->ShapeAnimControlBlock->current.empty)) {
				CopyAnimationFrameToShape(&dptr->ShapeAnimControlBlock->current, dptr);
			}
		}
	}

	ChooseLightingModel(dptr);

	/* Texture Animation Control */
	if (dptr->ObTxAnimCtrlBlks) {
		ControlTextureAnimation(dptr);
	}

	// A wall this frame draws from the fixed buffer needs none of what follows: see static_scene.cpp. A reflection is never one, because the mirror keeps its
	// whole frame on the old route, but the test costs nothing, and a reflection drawn from there would land in the wrong place.
	if (dptr->ObMyModule && !DrawingAReflection && StaticScene_TookModule(dptr->ObMyModule->m_index)) {
		SurfaceNormals_NoteModuleDrawn(dptr->ObMyModule->m_index);
		ToyShadows_CollectStaticModule(dptr, shapeheaderptr);
		return;
	}

	/* Global Variables */
	Global_VDB_Ptr        = VDB_Ptr;
	Global_ODB_Ptr        = dptr;
	Global_ShapeHeaderPtr = shapeheaderptr;

	// Shape Language Specific Setup
	SetupShapePipeline();

	/*
		Create the Local -> View Matrix

		LToVMat = VDB_Mat * ObMat

		"Get the points into View Space, then apply the Local Transformation"
	*/
	MatrixMultiply(&VDB_Ptr->VDB_Mat, &dptr->ObMat, &LToVMat);
	MatrixToEuler(&LToVMat, &LToVMat_Euler);
	
	/*
		Create the World -> Local Matrix

		WToLMat = Transposed Local Matrix
	*/
	CopyMatrix(&dptr->ObMat, &WToLMat);
	TransposeMatrixCH(&WToLMat);

	/*
		Transform the View World Location to Local Space

		-> Make the View Loc. relative to the Object View Space Centre
		-> Rotate this vector using WToLMat
	*/
	MakeVector(&VDB_Ptr->VDB_World, &dptr->ObWorld, &LocalView);
	RotateVector(&LocalView, &WToLMat);
	NumberOfHeatSources = 0;

	if (dptr->HModelControlBlock) {
		ObjectCentre = dptr->ObView;

		if (dptr->ObStrategyBlock) {
			HierarchicalObjectsLowestYValue = dptr->ObStrategyBlock->DynPtr->ObjectVertices[0].vy;

			if (CurrentVisionMode == VISION_MODE_NORMAL && AvP.PlayerType == I_Alien) {
				DoAlienEnergyView(dptr);
			}
		}

		if (CurrentVisionMode == VISION_MODE_PRED_THERMAL) {
			FindHeatSourcesInHModel(dptr);
		}

		DoHModel(dptr->HModelControlBlock, dptr);
		return;
	}

	/* Find out which light sources are in range of of the object */
	LightSourcesInRangeOfObject(dptr);
	ToyShadows_NoteObjectLights();
	/* Shape Language Execution Shell */
	{
		SHAPEINSTR *shapeinstrptr = shapeheaderptr->sh_instruction;

		/*  setup the rotated points array */
		switch (shapeinstrptr->sh_instr) {
			default:
			case I_ShapePoints: {
				if (Global_ODB_Ptr->ObMorphCtrl) {
					MorphPoints(shapeinstrptr);
				} else {
					TranslateShapeVertices(shapeinstrptr);
				}

				break;
			}
		}
	}

	ToyShadows_Collect(dptr, shapeheaderptr, dptr->ObMyModule ? kToyCasterLevel : kToyCasterObject);

	// call polygon pipeline
	ShapePipeline(shapeheaderptr);

	// call sfx code
	HandleSfxForObject(dptr);

	if (dptr->ObStrategyBlock) {
		if (dptr->ObStrategyBlock->I_SBtype == I_BehaviourInanimateObject) {
			INANIMATEOBJECT_STATUSBLOCK *objStatPtr = static_cast<INANIMATEOBJECT_STATUSBLOCK *>(dptr->ObStrategyBlock->SBdataptr);

			if (objStatPtr->typeId == IOT_FieldCharge) {
				D3D_DecalSystem_Setup();

				for (int i = 0; i < 63; i++) {
					PARTICLE particle = {0};
					//                  particle.Position.vy = -280+i-GetCos((CloakingPhase/16*i + i*64+particle.Position.vz)&4095)/1024;
					particle.Position.vy = -280 + i - GetCos((CloakingPhase / 16 * i + i * 64/*+particle.Position.vz*/) & 4095) / 1024;
					particle.Position.vx = GetCos((CloakingPhase + i * 64 + particle.Position.vy) & 4095) / 512;
					particle.Position.vz = GetSin((CloakingPhase + i * 64 + particle.Position.vy) & 4095) / 512;
					RotateVector(&particle.Position, &dptr->ObMat);
					particle.Position.vx += dptr->ObWorld.vx;
					particle.Position.vy += dptr->ObWorld.vy;
					particle.Position.vz += dptr->ObWorld.vz;
					particle.ParticleID = PARTICLE_MUZZLEFLASH;
					particle.Colour = 0xff00007f + (FastRandom() & 0x7f7f7f);
					particle.Size = 40;
					RenderParticle(&particle);
				}

				D3D_DecalSystem_End();
			}
		}
	}
}

// DoAlienEnergyView: the Alien's sense of life on one body made of parts: a glow in its kind's colour (an Alien's, a Predator's or a
// marine's, from what the body is, or for a stand-in or a corpse or a blown-off part from what it was) on each part big enough. An android,
// an auto-gun, or anything else, gets none. A body melting into the ground glows less as it melts.
void DoAlienEnergyView(DISPLAYBLOCK *dispPtr)
{
	HMODELCONTROLLER *controllerPtr = dispPtr->HModelControlBlock;
	unsigned int colour = MARINES_LIFEFORCE_GLOW_COLOUR;
	LOCALASSERT(controllerPtr);
	/* KJL 16:36:25 10/02/98 - process model */
	{
		STRATEGYBLOCK *sbPtr = Global_ODB_Ptr->ObStrategyBlock;

		if (sbPtr) {
			switch (sbPtr->I_SBtype) {
				// Every kind of alien glows in the alien colour: the alien itself (which is also the predalien and the praetorian),
				// the facehugger and the queen. The facehugger and the queen used to have no line here, so they got the colour every
				// body starts with, the marine's. Since 2026-11-07 they get the alien colour. Found through
				// Bobblen's avp-forever (commit 12e3cd1), rewritten.
				case I_BehaviourAlien:
				case I_BehaviourFaceHugger:
				case I_BehaviourQueenAlien: {
					colour = ALIENS_LIFEFORCE_GLOW_COLOUR;
					break;
				}

				case I_BehaviourPredator: {
					colour = PREDATORS_LIFEFORCE_GLOW_COLOUR;
					break;
				}

				case I_BehaviourMarine:
				case I_BehaviourSeal: {
					MARINE_STATUS_BLOCK *marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
					GLOBALASSERT(marineStatusPointer);

					if (marineStatusPointer->Android) {
						return;
					}

					colour = MARINES_LIFEFORCE_GLOW_COLOUR;

					// A marine's colour is settled, so stop here. Without this line the code went straight on into the part
					// below, which is for another player's stand-in on this machine (a "ghost"), and read this marine's own
					// details as if they were a stand-in's. The two are laid out differently, so what it read was meaningless.
					break;
				}

				case I_BehaviourNetGhost: {
					NETGHOSTDATABLOCK *ghostDataPtr = (NETGHOSTDATABLOCK *)Global_ODB_Ptr->ObStrategyBlock->SBdataptr;

					// A facehugger or the queen that another machine runs is a stand-in here too, and glows as it does there
					if (ghostDataPtr->type == I_BehaviourAlienPlayer || ghostDataPtr->type == I_BehaviourAlien
					    || ghostDataPtr->type == I_BehaviourFaceHugger || ghostDataPtr->type == I_BehaviourQueenAlien
					    || (ghostDataPtr->type == I_BehaviourNetCorpse && ghostDataPtr->subtype == I_BehaviourAlienPlayer)) {
						colour = ALIENS_LIFEFORCE_GLOW_COLOUR;
					} else if (ghostDataPtr->type == I_BehaviourPredatorPlayer || ghostDataPtr->type == I_BehaviourPredator
					           || (ghostDataPtr->type == I_BehaviourNetCorpse && ghostDataPtr->subtype == I_BehaviourPredatorPlayer)) {
						colour = PREDATORS_LIFEFORCE_GLOW_COLOUR;
					}

					break;
				}

				case I_BehaviourNetCorpse: {
					NETCORPSEDATABLOCK *corpseDataPtr = (NETCORPSEDATABLOCK *)sbPtr->SBdataptr;

					if (corpseDataPtr->Android) {
						return;
					}

					if (corpseDataPtr->Type == I_BehaviourAlienPlayer || corpseDataPtr->Type == I_BehaviourAlien) {
						colour = ALIENS_LIFEFORCE_GLOW_COLOUR;
					} else if (corpseDataPtr->Type == I_BehaviourPredatorPlayer || corpseDataPtr->Type == I_BehaviourPredator) {
						colour = PREDATORS_LIFEFORCE_GLOW_COLOUR;
					}

					break;
				}

				case I_BehaviourHierarchicalFragment: {
					HDEBRIS_BEHAV_BLOCK *debrisDataPtr = (HDEBRIS_BEHAV_BLOCK *)sbPtr->SBdataptr;

					// A part blown off a body remembers what it came from (MakeHierarchicalDebris in bh_debris.cpp), and glows as that
					// did. A facehugger's or the queen's used to be left dark, though an alien's glowed.
					if (debrisDataPtr->Type == I_BehaviourAutoGun || debrisDataPtr->Android) {
						return;
					} else if (debrisDataPtr->Type == I_BehaviourAlien || debrisDataPtr->Type == I_BehaviourFaceHugger
					           || debrisDataPtr->Type == I_BehaviourQueenAlien) {
						colour = ALIENS_LIFEFORCE_GLOW_COLOUR;
					} else if (debrisDataPtr->Type == I_BehaviourPredator) {
						colour = PREDATORS_LIFEFORCE_GLOW_COLOUR;
					} else if ((debrisDataPtr->Type == I_BehaviourMarine) || (debrisDataPtr->Type == I_BehaviourSeal)) {
						colour = MARINES_LIFEFORCE_GLOW_COLOUR;
					} else {
						return;
					}

					break;
				}

				case I_BehaviourAutoGun: {
					/* KJL 19:31:53 25/01/99 - organics only, please */
					return;
					break;
				}

				default:
					break;
			}
		}
	}

	if ((Global_ODB_Ptr->SpecialFXFlags & SFXFLAG_MELTINGINTOGROUND)
	    && (Global_ODB_Ptr->ObFlags2 < ONE_FIXED)) {
		unsigned int alpha = MUL_FIXED(Global_ODB_Ptr->ObFlags2, colour >> 24);
		colour = (colour & 0xffffff) + (alpha << 24);
	}

	/* KJL 16:36:12 10/02/98 - check positions are up to date */
	ProveHModel(controllerPtr, dispPtr);
	D3D_DecalSystem_Setup();
	FindAlienEnergySource_Recursion(controllerPtr, controllerPtr->section_data, colour);
	D3D_DecalSystem_End();
}

// FindAlienEnergySource_Recursion: walks a model's parts, children first, and draws the glow (a particle twice the part's size) at each
// part larger than the detail level's AlienEnergyViewThreshold.
static void FindAlienEnergySource_Recursion(HMODELCONTROLLER *controllerPtr, SECTION_DATA *sectionDataPtr, unsigned int colour)
{
	/* KJL 16:29:40 10/02/98 - Recurse through hmodel */
	if ((sectionDataPtr->First_Child != NULL) && (!(sectionDataPtr->flags & section_data_terminate_here))) {
		SECTION_DATA *childSectionPtr = sectionDataPtr->First_Child;

		while (childSectionPtr != NULL) {
			LOCALASSERT(childSectionPtr->My_Parent == sectionDataPtr);
			FindAlienEnergySource_Recursion(controllerPtr, childSectionPtr, colour);
			childSectionPtr = childSectionPtr->Next_Sibling;
		}
	}

	if (sectionDataPtr->Shape && sectionDataPtr->Shape->shaperadius > LocalDetailLevels.AlienEnergyViewThreshold) {
		PARTICLE particle;
		particle.Position = sectionDataPtr->World_Offset;
		particle.ParticleID = PARTICLE_MUZZLEFLASH;
		particle.Colour = colour;//0x208080ff;
		//      particle.Colour = 0x20ff8080;
		//      particle.Size = sectionDataPtr->Shape->shaperadius*3;
		//      particle.Colour = 0x20ffffff;
		particle.Size = sectionDataPtr->Shape->shaperadius * 2;
		RenderParticle(&particle);
	}
}

// AddHierarchicalShape: puts one part of a model into the frame (the gun, the bodies' parts), when it is inside the frustum: its picture
// animations, its view matrices, its lights, its corners (squashed when it melts into the ground), its shadows, its polygons and its
// effects. Under the PIPECLEANER and BALLSOFFIRE cheats the parts of a thing in play are not drawn, and BALLSOFFIRE puts flames in
// their place (HandleObjectOnFire).
void AddHierarchicalShape(DISPLAYBLOCK *dptr, VIEWDESCRIPTORBLOCK *VDB_Ptr)
{
	// players gun, player, alien, predator models..
	SHAPEHEADER *shapeheaderptr;
	SHAPEINSTR  *shapeinstrptr;
	GLOBALASSERT(!dptr->HModelControlBlock);

	if (!ObjectWithinFrustum(dptr)) {
		return;
	}

	shapeheaderptr = dptr->ObShapeData;

	// A part of a model with no shape behind it is drawn as nothing, as AddShape draws a display block with none: everything below reads
	// the shape's header. (Added 2026-12-01 for the AvP port.)
	if (!shapeheaderptr) {
		return;
	}

	/* Texture Animation Control */
	if (dptr->ObTxAnimCtrlBlks) {
		ControlTextureAnimation(dptr);
	}

	/* Global Variables */
	Global_VDB_Ptr        = VDB_Ptr;
	Global_ODB_Ptr        = dptr;
	Global_ShapeHeaderPtr = shapeheaderptr;
	//  if((Global_ODB_Ptr->ObStrategyBlock)&&(Global_ODB_Ptr->ObStrategyBlock->I_SBtype == I_BehaviourAlien))
	// textprint("hier alien part\n");
	/* Shape Language Specific Setup */
	SetupShapePipeline();
	/*

	Create the Local -> View Matrix

	LToVMat = VDB_Mat * ObMat

	"Get the points into View Space, then apply the Local Transformation"

	*/
	MatrixMultiply(&VDB_Ptr->VDB_Mat, &dptr->ObMat, &LToVMat);
	MatrixToEuler(&LToVMat, &LToVMat_Euler);
	/*

	Create the World -> Local Matrix

	WToLMat = Transposed Local Matrix

	*/
	CopyMatrix(&dptr->ObMat, &WToLMat);
	TransposeMatrixCH(&WToLMat);
	/*

	Transform the View World Location to Local Space

	-> Make the View Loc. relative to the Object View Space Centre
	-> Rotate this vector using WToLMat

	*/
	MakeVector(&VDB_Ptr->VDB_World, &dptr->ObWorld, &LocalView);
	RotateVector(&LocalView, &WToLMat);

	if (!(PIPECLEANER_CHEATMODE || BALLSOFFIRE_CHEATMODE) || !dptr->ObStrategyBlock) {
		/* Find out which light sources are in range of of the object */
		LightSourcesInRangeOfObject(dptr);
		ToyShadows_NoteObjectLights();
		/* Shape Language Execution Shell */
		shapeinstrptr = shapeheaderptr->sh_instruction;

		/*  setup the rotated points array */
		if ((dptr->SpecialFXFlags & SFXFLAG_MELTINGINTOGROUND)
		    && (dptr->ObFlags2 <= ONE_FIXED)) {
			SquishPoints(shapeinstrptr);
		} else {
			TranslateShapeVertices(shapeinstrptr);
		}

		ToyShadows_Collect(dptr, shapeheaderptr, kToyCasterModel);

		/* call polygon pipeline */
		ShapePipeline(shapeheaderptr);
	}

	if (BALLSOFFIRE_CHEATMODE && dptr->ObStrategyBlock) {
		HandleObjectOnFire(dptr);
	}

	/* call sfx code */
	HandleSfxForObject(dptr);
}


// ViewMatrix: the camera's turn and place, three rows of four (TranslationSetup): a point times it is in the view.
float ViewMatrix[12];
// ObjectViewMatrix: an object's turn and place in the world, the same way (TranslateShapeVertices).
float ObjectViewMatrix[12];
// Source, Dest: the point in and the point out of TranslatePoint, shared by the functions below.
float Source[3];
float Dest[3];   // see Source

// p: how much the projection is stretched up and down (UpdateProjectionMatrix, d3d_render.cpp): 1, more while the Predator's vision
// changes, and waving under the NAUSEA cheat.
float p = 1.0f;
// o: the same, across; 1, waving under the NAUSEA cheat.
float o = 1.0f;

// TranslationSetup: the camera of the view being drawn, for this frame: ViewMatrix from its turn and place (turned over under the MIRROR
// cheat), p and o, then the renderer's view, projection and frustum.
extern void TranslationSetup(void)
{
	VECTORCH v = Global_VDB_Ptr->VDB_World;
	/*float*/ p = PredatorVisionChangeCounter / 65536.0f;
	/*float*/ o = 1.0f;
	p = 1.0f + p;

	if (NAUSEA_CHEATMODE) {
		p = (GetSin((CloakingPhase / 3) & 4095)) / 65536.0f;
		p = 1.0f + p * p;
		o = (GetCos((CloakingPhase / 5) & 4095)) / 65536.0f;
		o = 1.0f + o * o;
	}

	// right vector
	ViewMatrix[0] = (float)(Global_VDB_Ptr->VDB_Mat.mat11) / 65536.0f; //*o;
	ViewMatrix[1] = (float)(Global_VDB_Ptr->VDB_Mat.mat21) / 65536.0f; //*o;
	ViewMatrix[2] = (float)(Global_VDB_Ptr->VDB_Mat.mat31) / 65536.0f; //*o;
	// up vector
	ViewMatrix[4] = (float)(Global_VDB_Ptr->VDB_Mat.mat12) / 65536.0f; //*p;
	ViewMatrix[5] = (float)(Global_VDB_Ptr->VDB_Mat.mat22) / 65536.0f; //*p;
	ViewMatrix[6] = (float)(Global_VDB_Ptr->VDB_Mat.mat32) / 65536.0f; //*p;
	// lookat vector
	ViewMatrix[8]  = (float)(Global_VDB_Ptr->VDB_Mat.mat13) / 65536.0f;
	ViewMatrix[9]  = (float)(Global_VDB_Ptr->VDB_Mat.mat23) / 65536.0f;
	ViewMatrix[10] = (float)(Global_VDB_Ptr->VDB_Mat.mat33) / 65536.0f;
#ifndef USE_D3DVIEWTRANSFORM
	RotateVector(&v, &Global_VDB_Ptr->VDB_Mat);
#endif
	// position
#ifndef USE_D3DVIEWTRANSFORM // negate values
	ViewMatrix[3] = ((float) -v.vx);// * o;
	ViewMatrix[7] = ((float) -v.vy);// * p;
	ViewMatrix[11] = ((float)-v.vz);// * CameraZoomScale;
#else
	ViewMatrix[3]  = ((float)v.vx);//*o;
	ViewMatrix[7]  = ((float)v.vy);//*p;
	ViewMatrix[11] = ((float)v.vz);
#endif

	if (MIRROR_CHEATMODE) {
		ViewMatrix[0] = -ViewMatrix[0];
		ViewMatrix[1] = -ViewMatrix[1];
		ViewMatrix[2] = -ViewMatrix[2];
		ViewMatrix[3] = -ViewMatrix[3];
	}

	UpdateViewMatrix(&ViewMatrix[0]);
	UpdateProjectionMatrix();
	BuildFrustum();
}

// TranslatePoint: dest is source times matrix, three rows of four.
static void TranslatePoint(const float *source, float *dest, const float *matrix)
{
	dest[0] = matrix[ 0] * source[0] + matrix[ 1] * source[1] + matrix[ 2] * source[2] + matrix[ 3];
	dest[1] = matrix[ 4] * source[0] + matrix[ 5] * source[1] + matrix[ 6] * source[2] + matrix[ 7];
	dest[2] = matrix[ 8] * source[0] + matrix[ 9] * source[1] + matrix[10] * source[2] + matrix[11];
}

// TranslatePointIntoViewspace: turns a point of the world into the view, in place, cut to whole numbers.
void TranslatePointIntoViewspace(VECTORCH *pointPtr)
{
#ifndef USE_D3DVIEWTRANSFORM
	Source[0] = (float)pointPtr->vx;
	Source[1] = (float)pointPtr->vy;
	Source[2] = (float)pointPtr->vz;
	TranslatePoint(Source, Dest, ViewMatrix);
	f2i(pointPtr->vx, Dest[0]);
	f2i(pointPtr->vy, Dest[1]);
	f2i(pointPtr->vz, Dest[2]);
#endif
}

// TranslatePointIntoViewspace2: the same, also when USE_D3DVIEWTRANSFORM is defined (it never is, so the two give the same answer).
void TranslatePointIntoViewspace2(VECTORCH *pointPtr)
{
	Source[0] = (float)pointPtr->vx;
	Source[1] = (float)pointPtr->vy;
	Source[2] = (float)pointPtr->vz;
	TranslatePoint(Source, Dest, ViewMatrix);
	pointPtr->vx = (int)Dest[0];
	pointPtr->vy = (int)Dest[1];
	pointPtr->vz = (int)Dest[2];
}

// TranslatePointIntoViewspaceF: the same for a point in floating point, not cut.
void TranslatePointIntoViewspaceF(VECTORCHF *pointPtr)
{
	float Dest[3];
	float Src[3];
	Src[0] = pointPtr->vx;
	Src[1] = pointPtr->vy;
	Src[2] = pointPtr->vz;
	TranslatePoint(Src, Dest, ViewMatrix);
	pointPtr->vx = Dest[0];
	pointPtr->vy = Dest[1];
	pointPtr->vz = Dest[2];
}

// SquishPoints: a body melting into the ground: its corners turned and placed in the world, its height squashed down to its lowest point
// by ObFlags2 (ONE_FIXED for none) and widened as it squashes, then turned into the view, into RotatedPts.
void SquishPoints(SHAPEINSTR *shapeinstrptr)
{
	int **shapeitemarrayptr = shapeinstrptr->sh_instr_data;
	VECTORCH *shapePts = (VECTORCH *)*shapeitemarrayptr;
	{
		int scale = Global_ODB_Ptr->ObFlags2;

		for (int i = 0; i < Global_ShapeHeaderPtr->numpoints; i++) {
			VECTORCH point = shapePts[i];
			RotateVector(&point, &Global_ODB_Ptr->ObMat);
			point.vx = MUL_FIXED(point.vx, ONE_FIXED * 3 / 2 - scale / 2);
			point.vx += Global_ODB_Ptr->ObWorld.vx;
			point.vz = MUL_FIXED(point.vz, ONE_FIXED * 3 / 2 - scale / 2);
			point.vz += Global_ODB_Ptr->ObWorld.vz;
			point.vy += Global_ODB_Ptr->ObWorld.vy;
			point.vy = HierarchicalObjectsLowestYValue + MUL_FIXED(point.vy - HierarchicalObjectsLowestYValue, scale);
#ifndef USE_D3DVIEWTRANSFORM
			Source[0] = (float)point.vx;
			Source[1] = (float)point.vy;
			Source[2] = (float)point.vz;
			TranslatePoint(Source, Dest, ViewMatrix);
			f2i(RotatedPts[i].vx, Dest[0]);
			f2i(RotatedPts[i].vy, Dest[1]);
			f2i(RotatedPts[i].vz, Dest[2]);
#else   // bjd - view matrix test
			RotatedPts[i].vx = point.vx;
			RotatedPts[i].vy = point.vy;
			RotatedPts[i].vz = point.vz;
#endif
		}
	}
}

// MorphPoints: a morphing shape's corners: the first shape's, the second's, or each blended between the two (into MorphedPts, which
// Global_ShapePoints then points at), placed in the world and turned into the view, into RotatedPts.
void MorphPoints(SHAPEINSTR *shapeinstrptr)
{
	VECTORCH *srcPtr;
	{
		SHAPEHEADER *shape1Ptr;
		VECTORCH *shape1PointsPtr;
		VECTORCH *shape2PointsPtr;
		/* Set up the morph data */
		GetMorphDisplay(&MorphDisplay, Global_ODB_Ptr);
		shape1Ptr = MorphDisplay.md_sptr1;

		if (MorphDisplay.md_lerp == 0x0000) {
			srcPtr = (VECTORCH *)*shape1Ptr->points;
		} else if (MorphDisplay.md_lerp == 0xffff) {
			SHAPEHEADER *shape2Ptr;
			shape2Ptr = MorphDisplay.md_sptr2;
			srcPtr = (VECTORCH *)*shape2Ptr->points;
			Global_ShapePoints = (VECTORCH *)*(shape2Ptr->points);
		} else {
			SHAPEHEADER *shape2Ptr;
			shape2Ptr = MorphDisplay.md_sptr2;
			shape1PointsPtr = (VECTORCH *)(*shape1Ptr->points);
			shape2PointsPtr = (VECTORCH *)(*shape2Ptr->points);
			{
				int numberOfPoints = shape1Ptr->numpoints;
				VECTORCH *morphedPointsPtr = (VECTORCH *) MorphedPts;

				while (numberOfPoints--) {
					VECTORCH vertex1 = *shape1PointsPtr;
					VECTORCH vertex2 = *shape2PointsPtr;

					if ((vertex1.vx == vertex2.vx && vertex1.vy == vertex2.vy && vertex1.vz == vertex2.vz)) {
						*morphedPointsPtr = vertex1;
					} else {
						/* KJL 15:27:20 05/22/97 - I've changed this to speed things up, If a vertex
						component has a magnitude greater than 32768 things will go wrong. */
						morphedPointsPtr->vx = vertex1.vx + (((vertex2.vx - vertex1.vx) * MorphDisplay.md_lerp) >> 16);
						morphedPointsPtr->vy = vertex1.vy + (((vertex2.vy - vertex1.vy) * MorphDisplay.md_lerp) >> 16);
						morphedPointsPtr->vz = vertex1.vz + (((vertex2.vz - vertex1.vz) * MorphDisplay.md_lerp) >> 16);
					}

					shape1PointsPtr++;
					shape2PointsPtr++;
					morphedPointsPtr++;
				}
			}
			Global_ShapePoints = MorphedPts;
			srcPtr = (VECTORCH *)MorphedPts;
		}
	}
	{
		VECTORCH *destPtr = RotatedPts;
		int i;

		for (i = shapeinstrptr->sh_numitems; i != 0; i--) {
#ifndef USE_D3DVIEWTRANSFORM
			Source[0] = (float)(srcPtr->vx + Global_ODB_Ptr->ObWorld.vx);
			Source[1] = (float)(srcPtr->vy + Global_ODB_Ptr->ObWorld.vy);
			Source[2] = (float)(srcPtr->vz + Global_ODB_Ptr->ObWorld.vz);
			TranslatePoint(Source, Dest, ViewMatrix);
			f2i(destPtr->vx, Dest[0]);
			f2i(destPtr->vy, Dest[1]);
			f2i(destPtr->vz, Dest[2]);
#else  // bjd - view matrix test
			destPtr->vx = srcPtr->vx + Global_ODB_Ptr->ObWorld.vx;
			destPtr->vy = srcPtr->vy + Global_ODB_Ptr->ObWorld.vy;
			destPtr->vz = srcPtr->vz + Global_ODB_Ptr->ObWorld.vz;
#endif
			srcPtr++;
			destPtr++;
		}
	}
}

// TranslateShapeVertices: a shape's corners into the view, into RotatedPts: moved by the object's place in the view when its corners
// are already turned (ObFlag_ArbRot), else turned and placed in the world (ObjectViewMatrix) and then turned into the view.
void TranslateShapeVertices(SHAPEINSTR *shapeinstrptr)
{
	VECTORCH *destPtr = RotatedPts;
	int **shapeitemarrayptr;
	VECTORCH *srcPtr;
	int i;
	shapeitemarrayptr = shapeinstrptr->sh_instr_data;
	srcPtr = (VECTORCH *)*shapeitemarrayptr;

	if (Global_ODB_Ptr->ObFlags & ObFlag_ArbRot) {
		for (i = shapeinstrptr->sh_numitems; i != 0; i--) {
			destPtr->vx = (srcPtr->vx + Global_ODB_Ptr->ObView.vx);
			//          destPtr->vy = ((srcPtr->vy + Global_ODB_Ptr->ObView.vy)*4)/3;
			destPtr->vy = (srcPtr->vy + Global_ODB_Ptr->ObView.vy);
			destPtr->vz = (srcPtr->vz + Global_ODB_Ptr->ObView.vz);
			srcPtr++;
			destPtr++;
		}
	} else {
		ObjectViewMatrix[0] = (float)(Global_ODB_Ptr->ObMat.mat11) / 65536.0f;
		ObjectViewMatrix[1] = (float)(Global_ODB_Ptr->ObMat.mat21) / 65536.0f;
		ObjectViewMatrix[2] = (float)(Global_ODB_Ptr->ObMat.mat31) / 65536.0f;
		ObjectViewMatrix[4] = (float)(Global_ODB_Ptr->ObMat.mat12) / 65536.0f;
		ObjectViewMatrix[5] = (float)(Global_ODB_Ptr->ObMat.mat22) / 65536.0f;
		ObjectViewMatrix[6] = (float)(Global_ODB_Ptr->ObMat.mat32) / 65536.0f;
		ObjectViewMatrix[8] = (float)(Global_ODB_Ptr->ObMat.mat13) / 65536.0f;
		ObjectViewMatrix[9] = (float)(Global_ODB_Ptr->ObMat.mat23) / 65536.0f;
		ObjectViewMatrix[10] = (float)(Global_ODB_Ptr->ObMat.mat33) / 65536.0f;
		ObjectViewMatrix[3] = (float)Global_ODB_Ptr->ObWorld.vx;
		ObjectViewMatrix[7] = (float)Global_ODB_Ptr->ObWorld.vy;
		ObjectViewMatrix[11] = (float)Global_ODB_Ptr->ObWorld.vz;

		for (i = shapeinstrptr->sh_numitems; i != 0; i--) {
			Source[0] = (float)srcPtr->vx;
			Source[1] = (float)srcPtr->vy;
			Source[2] = (float)srcPtr->vz;
			// static void TranslatePoint(const float *source, float *dest, const float *matrix)
			TranslatePoint(Source, Dest, ObjectViewMatrix); // local to world?
#ifndef USE_D3DVIEWTRANSFORM
			TranslatePoint(Dest, Source, ViewMatrix); // world to view?
			f2i(destPtr->vx, Source[0]);
			f2i(destPtr->vy, Source[1]);
			f2i(destPtr->vz, Source[2]);
#else // bjd - view matrix test
			//          f2i(destPtr->vx, Dest[0]);
			//          f2i(destPtr->vy, Dest[1]);
			//          f2i(destPtr->vz, Dest[2]);
			destPtr->vx = (int)Dest[0];
			destPtr->vy = (int)Dest[1];
			destPtr->vz = (int)Dest[2];
#endif
			srcPtr++;
			destPtr++;
		}
	}
}

// RenderDecal: draws one decal (a scorch, a hole, blood on a wall): its corners turned into the view, its picture places, drawn unclipped;
// and its reflection too while the mirror is on.
void RenderDecal(DECAL *decalPtr)
{
#ifndef USE_D3DVIEWTRANSFORM
	VECTORCH translatedPosition;
	/* translate decal into view space */
	translatedPosition = decalPtr->Vertices[0];
	TranslatePointIntoViewspace2(&translatedPosition);

	VerticesBuffer[0].X = translatedPosition.vx;
	VerticesBuffer[0].Y = translatedPosition.vy;
	VerticesBuffer[0].Z = translatedPosition.vz;

	translatedPosition = decalPtr->Vertices[1];
	TranslatePointIntoViewspace2(&translatedPosition);
	VerticesBuffer[1].X = translatedPosition.vx;
	VerticesBuffer[1].Y = translatedPosition.vy;
	VerticesBuffer[1].Z = translatedPosition.vz;

	translatedPosition = decalPtr->Vertices[2];
	TranslatePointIntoViewspace2(&translatedPosition);
	VerticesBuffer[2].X = translatedPosition.vx;
	VerticesBuffer[2].Y = translatedPosition.vy;
	VerticesBuffer[2].Z = translatedPosition.vz;

	translatedPosition = decalPtr->Vertices[3];
	TranslatePointIntoViewspace2(&translatedPosition);
	VerticesBuffer[3].X = translatedPosition.vx;
	VerticesBuffer[3].Y = translatedPosition.vy;
	VerticesBuffer[3].Z = translatedPosition.vz;
#else
	VerticesBuffer[0].X = decalPtr->Vertices[0].vx;
	VerticesBuffer[0].Y = decalPtr->Vertices[0].vy;
	VerticesBuffer[0].Z = decalPtr->Vertices[0].vz;
	VerticesBuffer[1].X = decalPtr->Vertices[1].vx;
	VerticesBuffer[1].Y = decalPtr->Vertices[1].vy;
	VerticesBuffer[1].Z = decalPtr->Vertices[1].vz;
	VerticesBuffer[2].X = decalPtr->Vertices[2].vx;
	VerticesBuffer[2].Y = decalPtr->Vertices[2].vy;
	VerticesBuffer[2].Z = decalPtr->Vertices[2].vz;
	VerticesBuffer[3].X = decalPtr->Vertices[3].vx;
	VerticesBuffer[3].Y = decalPtr->Vertices[3].vy;
	VerticesBuffer[3].Z = decalPtr->Vertices[3].vz;
#endif
	{
		switch (decalPtr->DecalID) {
			default:
			case DECAL_SCORCHED: {
				DecalPolygon_Construct(decalPtr);
				/*
				                if (0)//(outcode != 2) // bjd
				                {
				                    TexturedPolygon_ClipWithZ();
				                    if (RenderPolygon.NumberOfVertices < 3)
				                        return;

				                    TexturedPolygon_ClipWithNegativeX();
				                    if (RenderPolygon.NumberOfVertices < 3)
				                        return;

				                    TexturedPolygon_ClipWithPositiveY();
				                    if (RenderPolygon.NumberOfVertices < 3)
				                        return;

				                    TexturedPolygon_ClipWithNegativeY();
				                    if (RenderPolygon.NumberOfVertices < 3)
				                        return;

				                    TexturedPolygon_ClipWithPositiveX();
				                    if (RenderPolygon.NumberOfVertices < 3)
				                        return;

				                    D3D_Decal_Output(decalPtr, RenderPolygon.Vertices);
				                }
				                else*/ D3D_Decal_Output(decalPtr, VerticesBuffer);
				break;
			}
		}
	}
#if MIRRORING_ON

	if (MirroringActive) {
		RenderMirroredDecal(decalPtr);
	}

#endif
}

// RenderParticle: draws one particle as four corners round its place in the view. A streak (sparks, blood, the beams, tracers, the
// flechettes) runs from its place to its Offset, widened by its size across the streak; anything else is a square of its size, turned
// at random for a muzzle flash, and by CloakingPhase for smoke and flame. It goes on the list unclipped (AddParticle).
void RenderParticle(PARTICLE *particlePtr)
{
	int particleSize = particlePtr->Size;

	VECTORCH translatedPosition = particlePtr->Position;

	// do view transform
	TranslatePointIntoViewspace(&translatedPosition);
#if 0
	VECTORCHF tempVector;

	tempVector.vx = (float)particlePtr->Position.vx;
	tempVector.vy = (float) -particlePtr->Position.vy;
	tempVector.vz = (float)particlePtr->Position.vz;

	TransformToViewspace(&tempVector);
	translatedPosition.vx = (int)tempVector.vx;
	translatedPosition.vy = (int)tempVector.vy;
	translatedPosition.vz = (int)tempVector.vz;
#endif
	VerticesBuffer[0].X = translatedPosition.vx;
	VerticesBuffer[3].X = translatedPosition.vx;
	VerticesBuffer[0].Y = translatedPosition.vy;
	VerticesBuffer[3].Y = translatedPosition.vy;
	VerticesBuffer[0].Z = translatedPosition.vz;
	VerticesBuffer[3].Z = translatedPosition.vz;

	if ((particlePtr->ParticleID == PARTICLE_EXPLOSIONFIRE)
	    || (particlePtr->ParticleID == PARTICLE_RICOCHET_SPARK)
	    || (particlePtr->ParticleID == PARTICLE_SPARK)
	    || (particlePtr->ParticleID == PARTICLE_ORANGE_SPARK)
	    || (particlePtr->ParticleID == PARTICLE_ORANGE_PLASMA)
	    || (particlePtr->ParticleID == PARTICLE_ALIEN_BLOOD)
	    || (particlePtr->ParticleID == PARTICLE_PREDATOR_BLOOD)
	    || (particlePtr->ParticleID == PARTICLE_HUMAN_BLOOD)
	    || (particlePtr->ParticleID == PARTICLE_WATERFALLSPRAY)
	    || (particlePtr->ParticleID == PARTICLE_LASERBEAM)
	    || (particlePtr->ParticleID == PARTICLE_PLASMABEAM)
	    || (particlePtr->ParticleID == PARTICLE_TRACER)
	    || (particlePtr->ParticleID == PARTICLE_PREDPISTOL_FLECHETTE)
	    || (particlePtr->ParticleID == PARTICLE_PREDPISTOL_FLECHETTE_NONDAMAGING)
	   ) {
		VECTORCH translatedPosition = particlePtr->Offset;
		TranslatePointIntoViewspace(&translatedPosition);
#if 0
		{
			tempVector.vx = (float)particlePtr->Offset.vx;
			tempVector.vy = (float)-particlePtr->Offset.vy;
			tempVector.vz = (float)particlePtr->Offset.vz;
			TransformToViewspace(&tempVector);
			translatedPosition.vx = (int)tempVector.vx;
			translatedPosition.vy = (int)tempVector.vy;
			translatedPosition.vz = (int)tempVector.vz;
		}
#endif
		VerticesBuffer[1].X = translatedPosition.vx;
		VerticesBuffer[2].X = translatedPosition.vx;
		VerticesBuffer[1].Y = translatedPosition.vy;
		VerticesBuffer[2].Y = translatedPosition.vy;
		VerticesBuffer[1].Z = translatedPosition.vz;
		VerticesBuffer[2].Z = translatedPosition.vz;
		{
			int deltaX = VerticesBuffer[1].X - VerticesBuffer[0].X;
			int deltaY = VerticesBuffer[1].Y - VerticesBuffer[0].Y;
			int splitY = 0;

			if (deltaX >= 0) {
				if (deltaY >= 0) {
					if (deltaX > deltaY) {
						splitY = 1;
					}
				} else if (deltaX > -deltaY) {
					splitY = 1;
				}
			} else {
				if (deltaY >= 0) {
					if (-deltaX > deltaY) {
						splitY = 1;
					}
				} else if (-deltaX > -deltaY) {
					splitY = 1;
				}
			}

			if (splitY) {
				if (deltaX > 0) {
					/* 1 & 2 are more +ve in X */
					VerticesBuffer[0].X -= particleSize;
					VerticesBuffer[0].Y -= particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[1].X += particleSize;
					VerticesBuffer[1].Y -= particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[2].X += particleSize;
					VerticesBuffer[2].Y += particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[3].X -= particleSize;
					VerticesBuffer[3].Y += particleSize;//MUL_FIXED(particleSize,87381);
				} else {
					/* 1 & 2 are more -ve in X */
					VerticesBuffer[0].X += particleSize;
					VerticesBuffer[0].Y -= particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[1].X -= particleSize;
					VerticesBuffer[1].Y -= particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[2].X -= particleSize;
					VerticesBuffer[2].Y += particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[3].X += particleSize;
					VerticesBuffer[3].Y += particleSize;//MUL_FIXED(particleSize,87381);
				}
			} else {
				if (deltaY > 0) {
					/* 1 & 2 are more +ve in Y */
					VerticesBuffer[0].X -= particleSize;
					VerticesBuffer[0].Y -= particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[1].X -= particleSize;
					VerticesBuffer[1].Y += particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[2].X += particleSize;
					VerticesBuffer[2].Y += particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[3].X += particleSize;
					VerticesBuffer[3].Y -= particleSize;//MUL_FIXED(particleSize,87381);
				} else {
					/* 1 & 2 are more -ve in Y */
					VerticesBuffer[0].X -= particleSize;
					VerticesBuffer[0].Y += particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[1].X -= particleSize;
					VerticesBuffer[1].Y -= particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[2].X += particleSize;
					VerticesBuffer[2].Y -= particleSize;//MUL_FIXED(particleSize,87381);
					VerticesBuffer[3].X += particleSize;
					VerticesBuffer[3].Y += particleSize;//MUL_FIXED(particleSize,87381);
				}
			}
		}
	} else { // pulse rifle muzzle flash handled here - bjd
		VECTOR2D offset[4];
		VerticesBuffer[1].X = VerticesBuffer[0].X;
		VerticesBuffer[2].X = VerticesBuffer[0].X;
		VerticesBuffer[1].Y = VerticesBuffer[0].Y;
		VerticesBuffer[2].Y = VerticesBuffer[0].Y;
		VerticesBuffer[1].Z = VerticesBuffer[0].Z;
		VerticesBuffer[2].Z = VerticesBuffer[0].Z;
		offset[0].vx = -particleSize;
		offset[0].vy = -particleSize;
		offset[1].vx = +particleSize;
		offset[1].vy = -particleSize;
		offset[2].vx = +particleSize;
		offset[2].vy = +particleSize;
		offset[3].vx = -particleSize;
		offset[3].vy = +particleSize;

		if ((particlePtr->ParticleID == PARTICLE_MUZZLEFLASH)) {
			int theta = FastRandom() & 4095;
			RotateVertex(&offset[0], theta);
			RotateVertex(&offset[1], theta);
			RotateVertex(&offset[2], theta);
			RotateVertex(&offset[3], theta);
		} else if ((particlePtr->ParticleID == PARTICLE_SMOKECLOUD)
		           || (particlePtr->ParticleID == PARTICLE_GUNMUZZLE_SMOKE)
		           || (particlePtr->ParticleID == PARTICLE_PARGEN_FLAME)
		           || (particlePtr->ParticleID == PARTICLE_FLAME)) {
			int theta = (particlePtr->Offset.vx + MUL_FIXED(CloakingPhase, particlePtr->Offset.vy)) & 4095;
			RotateVertex(&offset[0], theta);
			RotateVertex(&offset[1], theta);
			RotateVertex(&offset[2], theta);
			RotateVertex(&offset[3], theta);
		}

		VerticesBuffer[0].X += offset[0].vx;
		VerticesBuffer[0].Y += offset[0].vy;
		VerticesBuffer[1].X += offset[1].vx;
		VerticesBuffer[1].Y += offset[1].vy;
		VerticesBuffer[2].X += offset[2].vx;
		VerticesBuffer[2].Y += offset[2].vy;
		VerticesBuffer[3].X += offset[3].vx;
		VerticesBuffer[3].Y += offset[3].vy;
	}

	{
		/* bjd - bypass this clipping stuff
		        int outcode = QuadWithinFrustum();

		        if (outcode)
		        {
		            ParticlePolygon_Construct(particlePtr);

		            if (outcode != 2)
		            {
		                TexturedPolygon_ClipWithZ();
		                if (RenderPolygon.NumberOfVertices<3) return;
		                TexturedPolygon_ClipWithNegativeX();
		                if (RenderPolygon.NumberOfVertices<3) return;
		                TexturedPolygon_ClipWithPositiveY();
		                if (RenderPolygon.NumberOfVertices<3) return;
		                TexturedPolygon_ClipWithNegativeY();
		                if (RenderPolygon.NumberOfVertices<3) return;
		                TexturedPolygon_ClipWithPositiveX();
		                if (RenderPolygon.NumberOfVertices<3) return;
		//              D3D_Particle_Output(particlePtr,RenderPolygon.Vertices);
		                AddParticle(particlePtr, &RenderPolygon.Vertices[0]);
		            }
		            else AddParticle(particlePtr, &VerticesBuffer[0]);//D3D_Particle_Output(particlePtr,VerticesBuffer);
		        }
		*/
		ParticlePolygon_Construct(particlePtr); // bjd - copy from commented out code above, remove this is above is uncommented
		AddParticle(particlePtr, VerticesBuffer);
	}
}

// RenderFlechetteParticle: the Predator pistol's flechette as two see-through triangles crossing along its way of flight, in its colour.
extern void RenderFlechetteParticle(PARTICLE *particlePtr)
{
	VECTORCH vertices[5];
	MATRIXCH mat;
	MakeMatrixFromDirection(&particlePtr->Velocity, &mat);
	mat.mat11 >>= 12;
	mat.mat12 >>= 12;
	mat.mat13 >>= 12;
	mat.mat21 >>= 12;
	mat.mat22 >>= 12;
	mat.mat23 >>= 12;
	mat.mat31 >>= 9;
	mat.mat32 >>= 9;
	mat.mat33 >>= 9;
	vertices[0].vx = particlePtr->Position.vx - mat.mat31 + mat.mat11;
	vertices[0].vy = particlePtr->Position.vy - mat.mat32 + mat.mat12;
	vertices[0].vz = particlePtr->Position.vz - mat.mat33 + mat.mat13;
	vertices[1].vx = particlePtr->Position.vx - mat.mat31 - mat.mat11;
	vertices[1].vy = particlePtr->Position.vy - mat.mat32 - mat.mat12;
	vertices[1].vz = particlePtr->Position.vz - mat.mat33 - mat.mat13;
	vertices[2] = particlePtr->Position;
	vertices[3].vx = particlePtr->Position.vx - mat.mat31 + mat.mat21;
	vertices[3].vy = particlePtr->Position.vy - mat.mat32 + mat.mat22;
	vertices[3].vz = particlePtr->Position.vz - mat.mat33 + mat.mat23;
	vertices[4].vx = particlePtr->Position.vx - mat.mat31 - mat.mat21;
	vertices[4].vy = particlePtr->Position.vy - mat.mat32 - mat.mat22;
	vertices[4].vz = particlePtr->Position.vz - mat.mat33 - mat.mat23;

	TranslatePointIntoViewspace(&vertices[0]);
	TranslatePointIntoViewspace(&vertices[1]);
	TranslatePointIntoViewspace(&vertices[2]);
	TranslatePointIntoViewspace(&vertices[3]);
	TranslatePointIntoViewspace(&vertices[4]);

	for (int i = 0; i < 3; i++) {
		VerticesBuffer[i].X = vertices[i].vx;
		VerticesBuffer[i].Y = vertices[i].vy;
		VerticesBuffer[i].Z = vertices[i].vz;
		VerticesBuffer[i].R = (particlePtr->Colour >> 16) & 255;
		VerticesBuffer[i].G = (particlePtr->Colour >> 8) & 255;
		VerticesBuffer[i].B = (particlePtr->Colour) & 255;
		VerticesBuffer[i].A = (particlePtr->Colour >> 24) & 255;
	}

	RenderPolygon.NumberOfVertices = 3;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
	int outcode = TriangleWithinFrustum();
	POLYHEADER fakeHeader;
	fakeHeader.PolyFlags  = iflag_transparent;

	do {
		if (/*outcode*/1) {
			if (/*outcode!=2*/0) {
				GouraudPolygon_ClipWithZ();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithNegativeX();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithPositiveY();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithNegativeY();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithPositiveX();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, RenderPolygon.Vertices);
			} else {
				D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, VerticesBuffer);
			}
		}
	} while (0);

	for (int i = 0; i < 3; i++) {
		VerticesBuffer[i].X = vertices[i + 2].vx;
		VerticesBuffer[i].Y = vertices[i + 2].vy;
		VerticesBuffer[i].Z = vertices[i + 2].vz;
		VerticesBuffer[i].R = (particlePtr->Colour >> 16) & 255;
		VerticesBuffer[i].G = (particlePtr->Colour >> 8) & 255;
		VerticesBuffer[i].B = (particlePtr->Colour) & 255;
		VerticesBuffer[i].A = (particlePtr->Colour >> 24) & 255;
	}

	RenderPolygon.NumberOfVertices = 3;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
	outcode = TriangleWithinFrustum();
	fakeHeader.PolyFlags = iflag_transparent;

	do {
		if (/*outcode*/1) {
			if (/*outcode!=2*/0) {
				GouraudPolygon_ClipWithZ();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithNegativeX();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithPositiveY();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithNegativeY();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				GouraudPolygon_ClipWithPositiveX();

				if (RenderPolygon.NumberOfVertices < 3) {
					continue;
				}

				D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, RenderPolygon.Vertices);
			} else {
				D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, VerticesBuffer);
			}
		}
	} while (0);
}

// ParticlePolygon_Construct: a particle's four places on its picture, from ParticleDescription,, into VerticesBuffer.
static void ParticlePolygon_Construct(PARTICLE *particlePtr)
{
	PARTICLE_DESC *particleDescPtr = &ParticleDescription[particlePtr->ParticleID];
	RenderPolygon.NumberOfVertices = 4;
	VerticesBuffer[0].U = particleDescPtr->StartU;
	VerticesBuffer[0].V = particleDescPtr->StartV;
	VerticesBuffer[1].U = particleDescPtr->EndU;
	VerticesBuffer[1].V = particleDescPtr->StartV;
	VerticesBuffer[2].U = particleDescPtr->EndU;
	VerticesBuffer[2].V = particleDescPtr->EndV;
	VerticesBuffer[3].U = particleDescPtr->StartU;
	VerticesBuffer[3].V = particleDescPtr->EndV;
}

// RenderMirroredDecal: a decal's reflection: its corners mirrored at MirroringAxis and turned into the view, drawn unclipped.
void RenderMirroredDecal(DECAL *decalPtr)
{
	VECTORCH translatedPosition;
	/* translate decal into view space */
	translatedPosition = decalPtr->Vertices[0];
	translatedPosition.vx = MirroringAxis - translatedPosition.vx;
	TranslatePointIntoViewspace(&translatedPosition);
	VerticesBuffer[0].X = translatedPosition.vx;
	VerticesBuffer[0].Y = translatedPosition.vy;
	VerticesBuffer[0].Z = translatedPosition.vz;
	translatedPosition = decalPtr->Vertices[1];
	translatedPosition.vx = MirroringAxis - translatedPosition.vx;
	TranslatePointIntoViewspace(&translatedPosition);
	VerticesBuffer[1].X = translatedPosition.vx;
	VerticesBuffer[1].Y = translatedPosition.vy;
	VerticesBuffer[1].Z = translatedPosition.vz;
	translatedPosition = decalPtr->Vertices[2];
	translatedPosition.vx = MirroringAxis - translatedPosition.vx;
	TranslatePointIntoViewspace(&translatedPosition);
	VerticesBuffer[2].X = translatedPosition.vx;
	VerticesBuffer[2].Y = translatedPosition.vy;
	VerticesBuffer[2].Z = translatedPosition.vz;
	translatedPosition = decalPtr->Vertices[3];
	translatedPosition.vx = MirroringAxis - translatedPosition.vx;
	TranslatePointIntoViewspace(&translatedPosition);
	VerticesBuffer[3].X = translatedPosition.vx;
	VerticesBuffer[3].Y = translatedPosition.vy;
	VerticesBuffer[3].Z = translatedPosition.vz;

	{
		switch (decalPtr->DecalID) {
			default:
			case DECAL_SCORCHED: {
				DecalPolygon_Construct(decalPtr);

				if (/*outcode!=2*/0) { // bjd
					TexturedPolygon_ClipWithZ();

					if (RenderPolygon.NumberOfVertices < 3) {
						return;
					}

					TexturedPolygon_ClipWithNegativeX();

					if (RenderPolygon.NumberOfVertices < 3) {
						return;
					}

					TexturedPolygon_ClipWithPositiveY();

					if (RenderPolygon.NumberOfVertices < 3) {
						return;
					}

					TexturedPolygon_ClipWithNegativeY();

					if (RenderPolygon.NumberOfVertices < 3) {
						return;
					}

					TexturedPolygon_ClipWithPositiveX();

					if (RenderPolygon.NumberOfVertices < 3) {
						return;
					}

					D3D_Decal_Output(decalPtr, RenderPolygon.Vertices);
				} else {
					D3D_Decal_Output(decalPtr, VerticesBuffer);
				}

				break;
			}
		}
	}
}

// DecalPolygon_Construct: a decal's four places on its picture, from DecalDescription moved by its UOffset, into VerticesBuffer.
static void DecalPolygon_Construct(DECAL *decalPtr)
{
	DECAL_DESC *decalDescPtr = &DecalDescription[decalPtr->DecalID];
	RenderPolygon.NumberOfVertices = 4;
	VerticesBuffer[0].U = decalDescPtr->StartU + decalPtr->UOffset;
	VerticesBuffer[0].V = decalDescPtr->StartV;
	VerticesBuffer[1].U = decalDescPtr->EndU + decalPtr->UOffset;
	VerticesBuffer[1].V = decalDescPtr->StartV;
	VerticesBuffer[2].U = decalDescPtr->EndU + decalPtr->UOffset;
	VerticesBuffer[2].V = decalDescPtr->EndV;
	VerticesBuffer[3].U = decalDescPtr->StartU + decalPtr->UOffset;
	VerticesBuffer[3].V = decalDescPtr->EndV;
}

// FindIntersectionWithYPlane: where the line from start along direction reaches the y already in intersection: fills in its x and z.
void FindIntersectionWithYPlane(VECTORCH *startPtr, VECTORCH *directionPtr, VECTORCH *intersectionPtr)
{
	int lambda = DIV_FIXED(intersectionPtr->vy - startPtr->vy, directionPtr->vy);
	intersectionPtr->vx = startPtr->vx + MUL_FIXED(directionPtr->vx, lambda);
	intersectionPtr->vz = startPtr->vz + MUL_FIXED(directionPtr->vz, lambda);
	//  textprint("%d %d %d\n",intersectionPtr->vx,intersectionPtr->vy,intersectionPtr->vz);
}

// FindZFromXYIntersection: where that line reaches the x already in intersection: fills in its z.
void FindZFromXYIntersection(VECTORCH *startPtr, VECTORCH *directionPtr, VECTORCH *intersectionPtr)
{
	float a = (float)(intersectionPtr->vx - startPtr->vx);
	a /= directionPtr->vx;
	intersectionPtr->vz = (float)(startPtr->vz + (directionPtr->vz * a));
	//  textprint("%d %d %d\n",intersectionPtr->vx,intersectionPtr->vy,intersectionPtr->vz);
}

// ClearTranslucentPolyList: empties the list of see-through polygons, for a new frame.
void ClearTranslucentPolyList(void)
{
	CurrentNumberOfTranslucentPolygons = 0;
}

// How many corners the see-through polygons waiting in the list will add to the main list when OutputTranslucentPolyList draws them, each its
// own number of corners. AvPx's rain and waterfalls ask it before they write to the main list, and leave that room, so the game's own writer
// never finds the list full and draws it out early (d3d_render.cpp AvPxMainList_RoomToLeave; added 2026-11-30)
int TranslucentPolygons_Corners(void)
{
	int corners = 0;

	for (int k = 0; k < CurrentNumberOfTranslucentPolygons && k < MAX_NO_OF_TRANSLUCENT_POLYGONS; k++)
	{
		corners += TranslucentPolygons[k].NumberOfVertices;
	}

	return corners;
}

// AddToTranslucentPolyList: keeps a see-through polygon (its corners and its header, and its farthest depth) to draw after the rest;
// one that does not fit in the list is left out (see below).
void AddToTranslucentPolyList(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr)
{
	// The list has a fixed size, and a level decides how many see-through polygons are in view. One that doesn't fit is left
	// out for this frame. Writing it would damage whatever is in memory after the list.
	if (CurrentNumberOfTranslucentPolygons >= MAX_NO_OF_TRANSLUCENT_POLYGONS)
	{
		static bool logged = false;

		if (!logged)
		{
			logged = true;
			LogString("The list of see-through polygons is full, so some are being left out. This isn't logged again.");
		}

		return;
	}

	/* copy the data to the list for processing later */
	int i = RenderPolygon.NumberOfVertices;
	int maxZ = 0;
	RENDERVERTEX *vertexPtr = TranslucentPolygons[CurrentNumberOfTranslucentPolygons].Vertices;
	TranslucentPolygons[CurrentNumberOfTranslucentPolygons].NumberOfVertices = i;

	do {
#ifdef USE_D3DVIEWTRANSFORM // bjd - temp fix to get glass to render correctly. should I need to view transform these?
		VECTORCHF test;
		test.vx = renderVerticesPtr->X;
		test.vy = renderVerticesPtr->Y;
		test.vz = renderVerticesPtr->Z;
		TransformToViewspace(&test);

		if (maxZ < test.vz) {
			maxZ = test.vz;
		}

#else

		if (maxZ < renderVerticesPtr->Z) {
			maxZ = renderVerticesPtr->Z;
		}

#endif
		*vertexPtr++ = *renderVerticesPtr++;
	} while (--i);

	TranslucentPolygons[CurrentNumberOfTranslucentPolygons].MaxZ = maxZ;
	TranslucentPolygonHeaders[CurrentNumberOfTranslucentPolygons] = *inputPolyPtr;

	CurrentNumberOfTranslucentPolygons++;
}

// The see-through polygons waiting (the level's glass, AddToTranslucentPolyList), the farthest first. withParticles: as the game draws them, each
// with the particles further away than it drawn just before it, and the rest of the particles after the last. Modified 2026-12-14 for the AvP
// port: split from OutputTranslucentPolyList, unchanged for the game, so the level editor can draw the same glass with no particles
static void OutputTheSeeThroughPolygons(bool withParticles)
{
	int i = CurrentNumberOfTranslucentPolygons;

	while (i--) {
		int k = CurrentNumberOfTranslucentPolygons;
		int maxFound = 0;

		while (k--) {
			if (TranslucentPolygons[k].MaxZ > TranslucentPolygons[maxFound].MaxZ) {
				maxFound = k;
			}
		}

		if (withParticles) {
			RenderAllParticlesFurtherAwayThan(TranslucentPolygons[maxFound].MaxZ);
		}

		RenderPolygon.NumberOfVertices = TranslucentPolygons[maxFound].NumberOfVertices;
		RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
		D3D_ZBufferedGouraudTexturedPolygon_Output(&TranslucentPolygonHeaders[maxFound], TranslucentPolygons[maxFound].Vertices);
		TranslucentPolygons[maxFound].MaxZ = 0;
	}

	if (withParticles) {
		RenderAllParticlesFurtherAwayThan(-0x7fffffff);
	}
}

// OutputTranslucentPolyList: draws the see-through polygons kept, farthest first, with the particles behind each (the game's way).
void OutputTranslucentPolyList(void)
{
	OutputTheSeeThroughPolygons(true);
}

// The same glass with no particles: for the level editor, which runs no particles (d3d_render.cpp R_EditorSeeThroughFrame). The game never calls it
void OutputTranslucentPolyListWithoutParticles(void)
{
	OutputTheSeeThroughPolygons(false);
}

// CubeOrient: no code reads it now.
EULER CubeOrient = {0, 0, 0};
// CuboidPolyVertexU, CuboidPolyVertexV: picture places for the four corners of a box's sides; only row 3 is read now
// (RenderInsideAlienTongue).
int CuboidPolyVertexU[][4] = {
	{1, 1, 1, 1},

	{127, 127, 0, 0},
	{128, 128, 255, 255},

	{127, 127, 0, 0},
	{128, 128, 255, 255},
};

int CuboidPolyVertexV[][4] = {   // see CuboidPolyVertexU
	{1, 1, 1, 1},

	{127, 0, 0, 127},
	{127, 0, 0, 127},
	{128, 255, 255, 128},
	{128, 255, 255, 128},
};

// Draws some dirt on the smaller of the two mirrors in
// first room of marine level 1
void RenderMirrorSurface(void)
{
	VECTORCH translatedPts[4] = {
		{ -5596, -932, -1872},
		{ -5596, -932, -702},
		{ -5596, 1212, -702},
		{ -5596, 1212, -1872},
	};
	int mirrorUV[] =
	{ 0, 0, 127, 0, 127, 127, 0, 127};
	POLYHEADER fakeHeader;
	fakeHeader.PolyFlags  = iflag_transparent;
	fakeHeader.PolyColour = CloudyImageNumber;

	for (int i = 0; i < 4; i++) {
		TranslatePointIntoViewspace(&translatedPts[i]);
		VerticesBuffer[i].X = translatedPts[i].vx;
		VerticesBuffer[i].Y = translatedPts[i].vy;
		VerticesBuffer[i].Z = translatedPts[i].vz;
		VerticesBuffer[i].U = mirrorUV[i * 2];
		VerticesBuffer[i].V = mirrorUV[i * 2 + 1];
		VerticesBuffer[i].R = 255;
		VerticesBuffer[i].G = 255;
		VerticesBuffer[i].B = 255;
		VerticesBuffer[i].A = 128;
		VerticesBuffer[i].SpecularR = 0;
		VerticesBuffer[i].SpecularG = 0;
		VerticesBuffer[i].SpecularB = 0;
	}

	RenderPolygon.NumberOfVertices = 4;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_COLOUR;
	/* bjd - bypass clipping
	    GouraudTexturedPolygon_ClipWithZ();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithNegativeX();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithPositiveY();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithNegativeY();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithPositiveX();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader,RenderPolygon.Vertices);
	*/
	D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader, /*RenderPolygon.Vertices*/&VerticesBuffer[0]);
}

// Draws some dirt on the larger of the two mirrors in
// first room of marine level 1
void RenderMirrorSurface2(void)
{
	VECTORCH translatedPts[4] = {
		{ -5596, -592, 562},
		{ -5596, -592, 1344},
		{ -5596, 140,  1344},
		{ -5596, 140,  562},
	};
	int mirrorUV[] =
	{ 0, 0, 127, 0, 127, 127, 0, 127};
	POLYHEADER fakeHeader;
	fakeHeader.PolyFlags  = iflag_transparent;
	fakeHeader.PolyColour = CloudyImageNumber;

	for (int i = 0; i < 4; i++) {
		TranslatePointIntoViewspace(&translatedPts[i]);
		VerticesBuffer[i].X = translatedPts[i].vx;
		VerticesBuffer[i].Y = translatedPts[i].vy;
		VerticesBuffer[i].Z = translatedPts[i].vz;
		VerticesBuffer[i].U = mirrorUV[i * 2];
		VerticesBuffer[i].V = mirrorUV[i * 2 + 1];
		VerticesBuffer[i].R = 255;
		VerticesBuffer[i].G = 255;
		VerticesBuffer[i].B = 255;
		VerticesBuffer[i].A = 128;
		VerticesBuffer[i].SpecularR = 0;
		VerticesBuffer[i].SpecularG = 0;
		VerticesBuffer[i].SpecularB = 0;
	}

	RenderPolygon.NumberOfVertices = 4;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_COLOUR;
	/* bjd - bypass clipping
	    GouraudTexturedPolygon_ClipWithZ();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithNegativeX();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithPositiveY();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithNegativeY();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    GouraudTexturedPolygon_ClipWithPositiveX();
	    if(RenderPolygon.NumberOfVertices<3) return;
	    D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader,RenderPolygon.Vertices);
	*/
	D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader, /*RenderPolygon.Vertices*/&VerticesBuffer[0]);
}

// RenderWaterFall: a waterfall at one place, made of see-through pieces on a curve with a pool below: no code calls it now. Its
// numbers (179450, 4742, 66572) are places in one level's world.
void RenderWaterFall(int xOrigin, int yOrigin, int zOrigin)
{
	VECTORCH v[4];
	int i, z;
	int waterfallX[9];
	int waterfallY[9];
	int waterfallZ[9];
	int waterfallZScale[9];

	for (i = 0; i < 9; i++) {
		int u = (i * 65536) / 8;
		int b = MUL_FIXED(2 * u, (65536 - u));
		int c = MUL_FIXED(u, u);
		int y3 = (4742 - yOrigin);
		int x3 = 2000;
		int y2 = 2000;
		int x2 = 1500;
		waterfallX[i] = MUL_FIXED(b, x2) + MUL_FIXED(c, x3);
		waterfallY[i] = yOrigin + MUL_FIXED(b, y2) + MUL_FIXED(c, y3);
		waterfallZ[i] = zOrigin + MUL_FIXED((66572 - zOrigin), u);
		waterfallZScale[i] = ONE_FIXED + b / 2 - c;

		if (i != 8) {
			waterfallZScale[i] += (FastRandom() & 8191);
			waterfallY[i] -= (FastRandom() & 127);
		}
	}

	for (z = 0; z < 8; z++)
		for (i = 0; i < 8; i++) {
			v[0].vx = xOrigin + MUL_FIXED(waterfallX[i], waterfallZScale[z]);
			v[1].vx = xOrigin + MUL_FIXED(waterfallX[i], waterfallZScale[z + 1]);
			v[2].vx = xOrigin + MUL_FIXED(waterfallX[i + 1], waterfallZScale[z + 1]);
			v[3].vx = xOrigin + MUL_FIXED(waterfallX[i + 1], waterfallZScale[z]);
			v[0].vy = waterfallY[i];
			v[1].vy = waterfallY[i];
			v[2].vy = waterfallY[i + 1];
			v[3].vy = waterfallY[i + 1];
			v[0].vz = waterfallZ[z];
			v[1].vz = waterfallZ[z + 1];
			v[2].vz = v[1].vz;
			v[3].vz = v[0].vz;
			DrawWaterFallPoly(v);
		}

	for (z = 0; z < 3; z++) {
		v[0].vx = xOrigin + MUL_FIXED(waterfallX[8], waterfallZScale[z + 1]);
		v[1].vx = xOrigin + MUL_FIXED(waterfallX[8], waterfallZScale[z]);
		v[2].vx = 179450;
		v[3].vx = 179450;
		v[0].vy = 4742;
		v[1].vy = 4742;
		v[2].vy = 4742;
		v[3].vy = 4742;
		v[0].vz = waterfallZ[z];
		v[1].vz = waterfallZ[z + 1];
		v[2].vz = v[1].vz;
		v[3].vz = v[0].vz;
		DrawWaterFallPoly(v);
	}

	for (z = 0; z < 8; z++)
		for (i = 0; i < 16; i++) {
			int xOffset, xOffset2;

			if (z < 3) {
				xOffset = 179450;
			} else {
				xOffset = xOrigin + MUL_FIXED(waterfallX[8], waterfallZScale[z]);
			}

			if (z < 2) {
				xOffset2 = 179450;
			} else {
				xOffset2 = xOrigin + MUL_FIXED(waterfallX[8], waterfallZScale[z + 1]);
			}

			v[0].vx = xOffset;
			v[1].vx = xOffset2;
			v[2].vx = xOffset2;
			v[3].vx = xOffset;
			v[0].vy = 4742 + i * 4096;
			v[1].vy = 4742 + i * 4096;
			v[2].vy = 4742 + (i + 1) * 4096;
			v[3].vy = 4742 + (i + 1) * 4096;
			v[0].vz = waterfallZ[z];
			v[1].vz = waterfallZ[z + 1];
			v[2].vz = v[1].vz;
			v[3].vz = v[0].vz;
			DrawWaterFallPoly(v);
		}
}

// DrawWaterFallPoly: one piece of RenderWaterFall: its four corners turned into the view, pale blue, the cloudy picture moving down it,
// kept with the see-through polygons.
void DrawWaterFallPoly(VECTORCH *v)
{
	POLYHEADER fakeHeader;
	fakeHeader.PolyFlags = iflag_transparent;
	fakeHeader.PolyColour = CloudyImageNumber;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
	static int wv = 0;

	for (unsigned int a = 0; a < 4; a++) {
		VerticesBuffer[a].A = 128;
		VerticesBuffer[a].U = (v[a].vz) << 11;
		VerticesBuffer[a].V = (v[a].vy << 10) - wv;
		TranslatePointIntoViewspace(&v[a]);
		VerticesBuffer[a].X = v[a].vx;
		VerticesBuffer[a].Y = v[a].vy;
		VerticesBuffer[a].Z = v[a].vz;
		VerticesBuffer[a].R = 200;
		VerticesBuffer[a].G = 200;
		VerticesBuffer[a].B = 255;
		VerticesBuffer[a].SpecularR = 0;
		VerticesBuffer[a].SpecularG = 0;
		VerticesBuffer[a].SpecularB = 0;
	}

	wv += NormalFrameTime * 2;
	RenderPolygon.NumberOfVertices = 4;
	//  GouraudTexturedPolygon_ClipWithZ();
	D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader, VerticesBuffer);
	/*
	    if (RenderPolygon.NumberOfVertices>=3)
	    {
	        GouraudTexturedPolygon_ClipWithNegativeX();
	        if (RenderPolygon.NumberOfVertices>=3)
	        {
	            GouraudTexturedPolygon_ClipWithPositiveY();
	            if (RenderPolygon.NumberOfVertices>=3)
	            {
	                GouraudTexturedPolygon_ClipWithNegativeY();
	                if (RenderPolygon.NumberOfVertices>=3)
	                {
	                    GouraudTexturedPolygon_ClipWithPositiveX();
	                    if (RenderPolygon.NumberOfVertices>=3)
	                    {
	                        D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader,RenderPolygon.Vertices);
	                    }
	                }
	            }
	        }
	    }
	*/
}

// RenderPredatorTargetingSegment: one of the three pieces of the Predator's targeting triangle (hud.cpp), turned by theta and placed on
// the smart sight's point, closer as scale grows; glowing white, or red with a second red edge once the target is locked (drawInRed).
void RenderPredatorTargetingSegment(int theta, int scale, int drawInRed)
{
	VECTOR2D offset[4];
	POLYHEADER fakeHeader;
	int centreX, centreY;

	int z = ONE_FIXED-scale;

	z = MUL_FIXED(MUL_FIXED(z, z), 2048);

	// Modified 2026-11-10 for the AvP port (#179): the triangle's height has a 3/4. SmartTarget (targeting.cpp) puts the sight's
	// height on the screen at 4/3 of the plain sum, because the 1999 game drew its world 4/3 tall and drew this triangle in that same
	// stretched space. This game draws the world without the stretch, through the same projection as this triangle (d3d.matProjection,
	// which the list D3D_ZBufferedGouraudPolygon_Output fills is drawn with), so the 4/3 is taken off here, as the gun's aim takes it off
	// (CalculateWhereGunIsPointing). Without it, the triangle stood 4/3 as far above or below the middle of the screen as its target, so
	// it slid off the target as the Predator looked up or down (seen on beta.1).
	// The first fix (2026-11-09) put this 3/4 in a second copy of this function, which was never compiled: it sat under
	// #ifdef USE_D3DVIEWTRANSFORM, and nothing defines that. The copy is gone, so this is the only one. (A note in it called the
	// vertical error in widescreen almost unnoticeable: that error was this 4/3.)
	centreY = MUL_FIXED((((SmartTargetSightY-(ScreenDescriptorBlock.SDB_Height<<15)) / Global_VDB_Ptr->VDB_ProjY) * 3) / 4, z);
	if (MIRROR_CHEATMODE) {
		centreX = MUL_FIXED(( - (SmartTargetSightX-(ScreenDescriptorBlock.SDB_Width<<15))) / Global_VDB_Ptr->VDB_ProjX, z);
	}
	else {
		centreX = MUL_FIXED((SmartTargetSightX-(ScreenDescriptorBlock.SDB_Width<<15)) / Global_VDB_Ptr->VDB_ProjX, z);
	}

	// Modified 2026-11-10 for the AvP port (#179): the triangle's depth isn't multiplied by the zoom. The 1999 game zoomed by
	// multiplying every depth in its world by CameraZoomScale (TranslationSetup's view matrix), and this triangle's with them, so the two
	// stayed together. This game zooms through the projection's field of view instead (UpdateProjectionMatrix, d3d_render.cpp), for the
	// world and for this triangle alike, and TranslationSetup no longer multiplies the world's depths. Multiplying this one alone put the
	// triangle 1/CameraZoomScale times as far out as its target, and drew it that much bigger, whenever the Predator zoomed in.

	{
		int a = 160;
		int b = 40;

		/* tan(30) = 1/sqrt(3), & 65536/(sqrt(3)) = 37837 */

		int y = MUL_FIXED(37837,a+20);

		offset[0].vx = -a+MUL_FIXED(113512,b);
		offset[0].vy = y-b;

		offset[1].vx = -offset[0].vx;
		offset[1].vy = y-b;

		offset[2].vx = a;
		offset[2].vy = y;

		offset[3].vx = -a;
		offset[3].vy = y;

		if (theta)
		{
			RotateVertex(&offset[0],theta);
			RotateVertex(&offset[1],theta);
			RotateVertex(&offset[2],theta);
			RotateVertex(&offset[3],theta);
		}

		if (MIRROR_CHEATMODE)
		{
			offset[0].vx = -offset[0].vx;
			offset[1].vx = -offset[1].vx;
			offset[2].vx = -offset[2].vx;
			offset[3].vx = -offset[3].vx;
		}
		VerticesBuffer[0].X = offset[0].vx+centreX;
		VerticesBuffer[0].Y = offset[0].vy+centreY;

		VerticesBuffer[1].X = offset[1].vx+centreX;
		VerticesBuffer[1].Y = offset[1].vy+centreY;

		VerticesBuffer[2].X = offset[2].vx+centreX;
		VerticesBuffer[2].Y = offset[2].vy+centreY;

		VerticesBuffer[3].X = offset[3].vx+centreX;
		VerticesBuffer[3].Y = offset[3].vy+centreY;
	}

	fakeHeader.PolyFlags = iflag_transparent;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_GLOWING;

	for (int i = 0; i < 4; i++)
	{
		VerticesBuffer[i].Z	= z;
		VerticesBuffer[i].R = 255;

		if (drawInRed)
		{
			VerticesBuffer[i].G	= 0;
			VerticesBuffer[i].B = 0;
		}
		else
		{
			VerticesBuffer[i].G	= 255;
			VerticesBuffer[i].B = 255;
		}

		VerticesBuffer[i].A = 128;
	}

	RenderPolygon.NumberOfVertices = 4;
/*
	GouraudPolygon_ClipWithZ();
	if(RenderPolygon.NumberOfVertices<3) return;
	GouraudPolygon_ClipWithNegativeX();
	if(RenderPolygon.NumberOfVertices<3) return;
	GouraudPolygon_ClipWithPositiveY();
	if(RenderPolygon.NumberOfVertices<3) return;
	GouraudPolygon_ClipWithNegativeY();
	if(RenderPolygon.NumberOfVertices<3) return;
	GouraudPolygon_ClipWithPositiveX();
	if(RenderPolygon.NumberOfVertices<3) return;
	D3D_ZBufferedGouraudPolygon_Output(&fakeHeader,RenderPolygon.Vertices);
*/
	D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, VerticesBuffer);

	if (drawInRed)
	{
		VerticesBuffer[0].X = MUL_FIXED(offset[3].vx,scale*8)+centreX;
		VerticesBuffer[0].Y = MUL_FIXED(offset[3].vy,scale*8)+centreY;

		VerticesBuffer[1].X = MUL_FIXED(offset[2].vx,scale*8)+centreX;
		VerticesBuffer[1].Y = MUL_FIXED(offset[2].vy,scale*8)+centreY;

		VerticesBuffer[2].X = offset[2].vx+centreX;
		VerticesBuffer[2].Y = offset[2].vy+centreY;

		VerticesBuffer[3].X = offset[3].vx+centreX;
		VerticesBuffer[3].Y = offset[3].vy+centreY;
	 
		for (int i = 0; i < 2; i++)
		{
			VerticesBuffer[i].Z	= z;
			VerticesBuffer[i].R = 255;
			VerticesBuffer[i].G	= 0;
			VerticesBuffer[i].B = 0;
			VerticesBuffer[i].A = 0;
		}
		for (int i = 2; i < 4; i++)
		{
			VerticesBuffer[i].Z	= z;
			VerticesBuffer[i].R = 255;
			VerticesBuffer[i].G	= 0;
			VerticesBuffer[i].B = 0;
			VerticesBuffer[i].A = 128;
		}
		RenderPolygon.NumberOfVertices = 4;
/*
		GouraudPolygon_ClipWithZ();
		if(RenderPolygon.NumberOfVertices<3) return;
		GouraudPolygon_ClipWithNegativeX();
		if(RenderPolygon.NumberOfVertices<3) return;
		GouraudPolygon_ClipWithPositiveY();
		if(RenderPolygon.NumberOfVertices<3) return;
		GouraudPolygon_ClipWithNegativeY();
		if(RenderPolygon.NumberOfVertices<3) return;
		GouraudPolygon_ClipWithPositiveX();
		if(RenderPolygon.NumberOfVertices<3) return;
		D3D_ZBufferedGouraudPolygon_Output(&fakeHeader,RenderPolygon.Vertices);
*/
		D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, VerticesBuffer);
	}
}

// RenderPredatorPlasmaCasterCharge: the plasma caster's charge as a glowing bar on the weapon, value of ONE_FIXED long, placed by the
// weapon part's place and turn.
void RenderPredatorPlasmaCasterCharge(int value, VECTORCH *worldOffsetPtr, MATRIXCH *orientationPtr)
{
	POLYHEADER fakeHeader;
	VECTORCH translatedPts[4];
	int halfWidth = 100;
	int halfHeight = 4;
	int z = -1;
	translatedPts[0].vx = -halfWidth;
	translatedPts[0].vy = z;
	translatedPts[0].vz = -halfHeight - 4;
	translatedPts[1].vx = -halfWidth + MUL_FIXED(value, 2 * halfWidth - 10);
	translatedPts[1].vy = z;
	translatedPts[1].vz = -halfHeight - 4;
	translatedPts[2].vx = -halfWidth + MUL_FIXED(value, 2 * halfWidth - 10);
	translatedPts[2].vy = z;
	translatedPts[2].vz = halfHeight - 4;
	translatedPts[3].vx = -halfWidth;
	translatedPts[3].vy = z;
	translatedPts[3].vz = halfHeight - 4;
	fakeHeader.PolyFlags = iflag_transparent;
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_GLOWING;
	{
		int i;

		for (i = 0; i < 4; i++) {
			VerticesBuffer[i].A = 255;
			RotateVector(&(translatedPts[i]), orientationPtr);
			translatedPts[i].vx += worldOffsetPtr->vx;
			translatedPts[i].vy += worldOffsetPtr->vy;
			translatedPts[i].vz += worldOffsetPtr->vz;
			TranslatePointIntoViewspace(&translatedPts[i]);
			VerticesBuffer[i].X = translatedPts[i].vx;
			VerticesBuffer[i].Y = translatedPts[i].vy;
			VerticesBuffer[i].Z = translatedPts[i].vz;
			VerticesBuffer[i].R = 32;
			VerticesBuffer[i].G = 0;
			VerticesBuffer[i].B = 0;
		}

		RenderPolygon.NumberOfVertices = 4;
	}
	{
		int outcode = QuadWithinFrustum();

		if (/*outcode*/1) {
			if (/*outcode!=2*/0) {
				GouraudPolygon_ClipWithZ();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				GouraudPolygon_ClipWithNegativeX();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				GouraudPolygon_ClipWithPositiveY();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				GouraudPolygon_ClipWithNegativeY();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				GouraudPolygon_ClipWithPositiveX();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, RenderPolygon.Vertices);
			} else {
				D3D_ZBufferedGouraudPolygon_Output(&fakeHeader, VerticesBuffer);
			}
		}
	}
}

// RenderLightFlare: a glow (corona) of this colour round a point of the world, nothing when the point is closer than 64 in front of the
// eye or behind it (AddCorona).
void RenderLightFlare(VECTORCH *positionPtr, uint32_t colour)
{
	int z;
	PARTICLE particle;
	VECTORCH point = *positionPtr;
	VECTORCHF tempVector;

#ifndef USE_D3DVIEWTRANSFORM
	TranslatePointIntoViewspace2(&point);

	tempVector.vx = point.vx;
	tempVector.vy = -point.vy;
	tempVector.vz = point.vz;
#else
	tempVector.vx = (float)point.vx;
	tempVector.vy = (float)-point.vy;
	tempVector.vz = (float)point.vz;

	TransformToViewspace(&tempVector);
#endif

	if (tempVector.vz < 64) {
		return;
	}

	particle.ParticleID = PARTICLE_LIGHTFLARE;
	particle.Colour = colour;
	//  sprintf(buf, "render fn %d %d %d\n",positionPtr->vx, positionPtr->vy, positionPtr->vz);
	//  OutputDebugString(buf);
	//  textprint("render fn %d %d %d\n",positionPtr->vx,positionPtr->vy,positionPtr->vz);
	z = point.vz;
	//  z = ONE_FIXED;
	//  centreX = DIV_FIXED(point.vx, point.vz);
	//  centreY = DIV_FIXED(point.vy, point.vz);
	//  sizeX = (ScreenDescriptorBlock.SDB_Width<<13) / Global_VDB_Ptr->VDB_ProjX;
	//  sizeY = MUL_FIXED(ScreenDescriptorBlock.SDB_Height<<13, 87381) / Global_VDB_Ptr->VDB_ProjY;
	{
		int outcode = QuadWithinFrustum();

		if (/*outcode*/1) { // bjd
			RenderPolygon.NumberOfVertices = 4;
			//          textprint("On Screen!\n");
			/*
			            // top left
			            VerticesBuffer[1].U = 192;
			            VerticesBuffer[1].V = 0;

			            // top right
			            VerticesBuffer[3].U = 255;
			            VerticesBuffer[3].V = 0;

			            // bottom right
			            VerticesBuffer[2].U = 255;
			            VerticesBuffer[2].V = 63;

			            // bottom left
			            VerticesBuffer[0].U = 192;
			            VerticesBuffer[0].V = 63;
			*/
			AddCorona(&particle, &tempVector);
		}
	}
}

#if VOLUMETRIC_FOG

// FogValue: how much of the line from the eye to a corner lies inside the fog's ball (FogPosition, FogMagnitude). Built only when
// VOLUMETRIC_FOG is 1, which it is not.
int FogValue(VECTORCH *vertexPtr)
{
	float a, b, c, d, lMax, lMin;
	VECTORCHF v;
	v.vx = vertexPtr->vx;
	v.vy = vertexPtr->vy;
	v.vz = vertexPtr->vz;
	a = (v.vx * v.vx + v.vy * v.vy + v.vz * v.vz) * 2.0;
	b = -2.0 * (v.vx * FogPosition.vx + v.vy * FogPosition.vy + v.vz * FogPosition.vz);
	{
		//      float s = MUL_FIXED(GetSin(CloakingPhase&4095),GetSin(CloakingPhase&4095));
		c = FogMagnitude - 10000.0 * 10000.0;
	}
	d = b * b - 2.0 * a * c;

	if (d < 0) {
		return 0;
	}

	d = sqrt(d);
	lMin = (-b - d) / (a);

	if (lMin > 1.0) {
		return 0;
	}

	lMax = (-b + d) / (a);

	if (lMax < 0.0) {
		return 0;
	} else if (lMax > 1.0) {
		if (lMin > 0.0) {
			float m;
			int f;
			m = Approximate3dMagnitude(vertexPtr);
			f2i(f, (lMax - lMin)*m);
			return f;
		} else {
			return Approximate3dMagnitude(vertexPtr);
		}
	} else { //(lMax<1.0)
		if (lMin > 0.0) {
			float m;
			int f;
			m = Approximate3dMagnitude(vertexPtr);
			f2i(f, (lMax - lMin)*m);
			return f;
		} else {
			float m;
			int f;
			m = Approximate3dMagnitude(vertexPtr);
			f2i(f, (lMax)*m);
			return f;
		}
	}
}
#endif

// Alpha: no code reads it now.
int Alpha[SPHERE_VERTICES];

// RenderExplosionSurface: an explosion's ball, each of its triangles drawn: burning while it bursts, then a smoke cloud fading with its
// life; white, green in night vision, purple in the Predator's visions.
void RenderExplosionSurface(VOLUMETRIC_EXPLOSION *explosionPtr)
{
	int red, green, blue;

	switch (CurrentVisionMode) {
		default:
		case VISION_MODE_NORMAL: {
			red   = 255;
			green = 255;
			blue  = 255;
			break;
		}

		case VISION_MODE_IMAGEINTENSIFIER: {
			red   = 0;
			green = 255;
			blue  = 0;
			break;
		}

		case VISION_MODE_PRED_THERMAL:
		case VISION_MODE_PRED_SEEALIENS:
		case VISION_MODE_PRED_SEEPREDTECH: {
			red   = 255;
			green = 0;
			blue  = 255;
			break;
		}
	}

	{
		POLYHEADER fakeHeader;
		VECTORCH *vSphere = SphereRotatedVertex;
		static int o = 0;
		o++;

		if (explosionPtr->ExplosionPhase) {
			fakeHeader.PolyFlags  = iflag_transparent;
			fakeHeader.PolyColour = BurningImageNumber;
			RenderPolygon.TranslucencyMode = TRANSLUCENCY_NORMAL;
		} else {
			fakeHeader.PolyFlags = iflag_transparent;
			fakeHeader.PolyColour = CloudyImageNumber;
			RenderPolygon.TranslucencyMode = TRANSLUCENCY_INVCOLOUR;
			red = explosionPtr->LifeTime / 256;
			green = explosionPtr->LifeTime / 256;
			blue = explosionPtr->LifeTime / 256;
		}

		for (int f = 0; f < SPHERE_VERTICES; f++) {
			*vSphere = explosionPtr->Position[f];
			TranslatePointIntoViewspace(vSphere);
			vSphere++;
		}

		for (int f = 0; f < SPHERE_FACES; f++) 
		{
			VECTORCH vertex[3];

			for (int i = 0; i < 3; i++) {
				int n = SphereFace[f].v[i];
				vertex[i] = SphereRotatedVertex[n];
			}

			for (int i = 0; i < 3; i++) 
			{
				int n = SphereFace[f].v[i];
				VerticesBuffer[i].X = vertex[i].vx;
				VerticesBuffer[i].Y = vertex[i].vy;
				VerticesBuffer[i].Z = vertex[i].vz;
				{
					int u = -(ONE_FIXED - explosionPtr->LifeTime) * 128 * 2;
					VerticesBuffer[i].U = (SphereAtmosU[n]);
					VerticesBuffer[i].V = (SphereAtmosV[n] + u);
				}
				{
					int d1 = VerticesBuffer[0].U - VerticesBuffer[1].U;
					int d2 = VerticesBuffer[0].U - VerticesBuffer[2].U;
					int d3 = VerticesBuffer[1].U - VerticesBuffer[2].U;
					int ad1 = d1, ad2 = d2, ad3 = d3;
					int i1 = 0, i2 = 0, i3 = 0;

					if (ad1 < 0) {
						ad1 = -ad1;
					}

					if (ad2 < 0) {
						ad2 = -ad2;
					}

					if (ad3 < 0) {
						ad3 = -ad3;
					}

					if (ad1 > (128 * (SPHERE_TEXTURE_WRAP - 1) + 64) * 65536) {
						if (d1 > 0) {
							i2 = 1;
						} else {
							i1 = 1;
						}
					}

					if (ad2 > (128 * (SPHERE_TEXTURE_WRAP - 1) + 64) * 65536) {
						if (d2 > 0) {
							i3 = 1;
						} else {
							i1 = 1;
						}
					}

					if (ad3 > (128 * (SPHERE_TEXTURE_WRAP - 1) + 64) * 65536) {
						if (d3 > 0) {
							i3 = 1;
						} else {
							i2 = 1;
						}
					}

					if (i1) {
						VerticesBuffer[0].U += 128 * 65536 * SPHERE_TEXTURE_WRAP;
					}

					if (i2) {
						VerticesBuffer[1].U += 128 * 65536 * SPHERE_TEXTURE_WRAP;
					}

					if (i3) {
						VerticesBuffer[2].U += 128 * 65536 * SPHERE_TEXTURE_WRAP;
					}
				}

				VerticesBuffer[i].A = explosionPtr->LifeTime / 256;
				VerticesBuffer[i].R = red;
				VerticesBuffer[i].G = green;
				VerticesBuffer[i].B = blue;
				VerticesBuffer[i].SpecularR = 0;
				VerticesBuffer[i].SpecularG = 0;
				VerticesBuffer[i].SpecularB = 0;

				// D3D_ZBufferedGouraudTexturedPolygon_Output no longer expects fixed point texture coordinates so convert them here
				VerticesBuffer[i].U >>= 16;
				VerticesBuffer[i].V >>= 16;
			}

			RenderPolygon.NumberOfVertices = 3;
			D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader, VerticesBuffer);
			/*
			            GouraudTexturedPolygon_ClipWithZ();
			            if (RenderPolygon.NumberOfVertices>=3)
			            {
			                GouraudTexturedPolygon_ClipWithNegativeX();
			                if (RenderPolygon.NumberOfVertices>=3)
			                {
			                    GouraudTexturedPolygon_ClipWithPositiveY();
			                    if (RenderPolygon.NumberOfVertices>=3)
			                    {
			                        GouraudTexturedPolygon_ClipWithNegativeY();
			                        if (RenderPolygon.NumberOfVertices>=3)
			                        {
			                            GouraudTexturedPolygon_ClipWithPositiveX();
			                            if (RenderPolygon.NumberOfVertices>=3)
			                            {
			                                D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader, RenderPolygon.Vertices);
			                            }
			                        }
			                    }
			                }
			            }
			*/
		}
	}
}

// RenderInsideAlienTongue: the inside of the Alien's tongue round the eye while it strikes (hud.cpp): four sides of a box ahead of the
// eye in the view's own space, glowing with the tongue's picture, coming closer and brighter as offset grows to ONE_FIXED.
void RenderInsideAlienTongue(int offset)
{
#define TONGUE_SCALE 1024
	int TonguePolyVertexList[4][4] = {
		{0, 3, 7, 4}, //+ve y
		{1, 2, 3, 0}, //+ve x
		{5, 6, 7, 4}, //-ve x
		{1, 2, 6, 5}, //-ve y
	};
	VECTORCH vertices[8] = {
		{ +TONGUE_SCALE, -TONGUE_SCALE, 0},
		{ +TONGUE_SCALE, +TONGUE_SCALE, 0},
		{ +TONGUE_SCALE, +TONGUE_SCALE, +TONGUE_SCALE * 4},
		{ +TONGUE_SCALE, -TONGUE_SCALE, +TONGUE_SCALE * 4},

		{ -TONGUE_SCALE, -TONGUE_SCALE, 0},
		{ -TONGUE_SCALE, +TONGUE_SCALE, 0},
		{ -TONGUE_SCALE, +TONGUE_SCALE, +TONGUE_SCALE * 4},
		{ -TONGUE_SCALE, -TONGUE_SCALE, +TONGUE_SCALE * 4},
	};
	VECTORCH translatedPts[8];
	POLYHEADER fakeHeader;
	int polyNumber;
	{
		int i = 7;

		do {
			translatedPts[i] = vertices[i];
			translatedPts[i].vz -= (ONE_FIXED - offset) / 16;
		} while (i--);
	}
	{
		fakeHeader.PolyFlags = 0;
		fakeHeader.PolyColour = AlienTongueImageNumber;
		RenderPolygon.TranslucencyMode = TRANSLUCENCY_GLOWING;
	}

	for (polyNumber = 0; polyNumber < 4; polyNumber++) {
		for (int i = 0; i < 4; i++) {
			int v = TonguePolyVertexList[polyNumber][i];

			VerticesBuffer[i].X = translatedPts[v].vx;
			VerticesBuffer[i].Y = translatedPts[v].vy;
			VerticesBuffer[i].Z = translatedPts[v].vz;
			VerticesBuffer[i].U = CuboidPolyVertexU[3][i];
			VerticesBuffer[i].V = CuboidPolyVertexV[3][i];
			VerticesBuffer[i].R = offset / 2048;
			VerticesBuffer[i].G = offset / 2048;
			VerticesBuffer[i].B = offset / 2048;
			VerticesBuffer[i].A = 255;
			VerticesBuffer[i].SpecularR = 0;
			VerticesBuffer[i].SpecularG = 0;
			VerticesBuffer[i].SpecularB = 0;
		}

		RenderPolygon.NumberOfVertices = 4;
		{
			D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader, VerticesBuffer);
			/*
			            GouraudTexturedPolygon_ClipWithZ();
			            if (RenderPolygon.NumberOfVertices<3) continue;
			            GouraudTexturedPolygon_ClipWithNegativeX();
			            if (RenderPolygon.NumberOfVertices<3) continue;
			            GouraudTexturedPolygon_ClipWithPositiveY();
			            if (RenderPolygon.NumberOfVertices<3) continue;
			            GouraudTexturedPolygon_ClipWithNegativeY();
			            if (RenderPolygon.NumberOfVertices<3) continue;
			            GouraudTexturedPolygon_ClipWithPositiveX();
			            if (RenderPolygon.NumberOfVertices<3) continue;
			            D3D_ZBufferedGouraudTexturedPolygon_Output(&fakeHeader,RenderPolygon.Vertices);
			*/
		}
	}
}

#define OCTAVES 3
// u, v: where each of the three cloud layers is on its picture, moved each frame by du, dv (set at random on the first RenderSky).
int u[OCTAVES];
int v[OCTAVES];   // see u
// du, dv: how fast each layer drifts, faster for the finer layers.
int du[OCTAVES];
int dv[OCTAVES];   // see du

// skySetup: the layers have their places and drifts.
bool skySetup = false;

// SkyColour_R, _G, _B: the level's cloud colour, 0 to 255 after RenderSky holds it there (projload.cpp reads it from the level).
int SkyColour_R = 200;
int SkyColour_G = 200;   // see SkyColour_R
int SkyColour_B = 200;   // see SkyColour_R

// THE CLOUDS TAKE THE SKY'S COLOUR (added 2026-12-14 for the AvP port: clouds that nothing lit were white; they take the air's colour,
// under any star). While a sun is up, under any kind of star,
// the level's own cloud colour is tinted by the colour the sky has this moment (sun_light.h SunLight_SkyFill: by day, at night, in a
// pulsar's flash, with what the air's afterglow holds): each of red, green and blue times the sky's own share of it out of 255. So the
// clouds take the sky's hue and go dark when nothing lights the sky, but are never brighter than the level made them. (The clouds are
// ADDED over the sky, so clouds in the sky's full colour doubled it: a pale blue day went almost white; and a level with dark clouds,
// such as a deathmatch level with no sky of its own, must keep them dark.) With no sun they keep the level's own colour, as in 1999.
// Made once a frame (RenderSky); cloudsFromTheSky says which it is, since the light the clouds are given already holds what a body in
// front of the sun takes from them (SunLight_CloudLight: dim in a total eclipse, never gone); with no sun the level's colour is dimmed here
// by SunLight_CloudsLeft
static int cloudColour[3] = { 200, 200, 200 };
// cloudsFromTheSky: this frame's cloudColour came from the sky's light (a sun is up), not from the level's colour.
static bool cloudsFromTheSky = false;

// One corner of the sky's colour and how much it shows: the sky's colour in a plain view, green through the image intensifier, blue in
// the predator's modes, as the game has always had it (made one function 2026-12-06 for the AvP port, for the dome below)
static void SkyCornerColour(RENDERVERTEX *corner, int alpha)
{
	switch (CurrentVisionMode) {
		default:
		case VISION_MODE_NORMAL: {
			corner->R = cloudColour[0];
			corner->G = cloudColour[1];
			corner->B = cloudColour[2];
			break;
		}

		case VISION_MODE_IMAGEINTENSIFIER: {
			corner->R = 0;
			corner->G = 255;
			corner->B = 0;
			break;
		}

		case VISION_MODE_PRED_THERMAL:
		case VISION_MODE_PRED_SEEALIENS:
		case VISION_MODE_PRED_SEEPREDTECH: {
			corner->R = 0;
			corner->G = 0;
			corner->B = 255;
			break;
		}
	}

	corner->A = alpha;
}

// THE SKY AS A DOME (added 2026-12-06 for the AvP port: the clouds and the sky as a huge dome, not a flat plane). The game lays
// its clouds on a flat sheet 1000 units over the eye (kSkyHeight), and a flat sheet runs away to a thin line at the horizon. On a frame
// lit per pixel the sheet is bent into a shell round the world instead, so the clouds curve down to meet the horizon; Gouraud is the
// classic look and keeps the flat sheet. The shell is the one sunPass.fxh lays the banks in a lattice on (THE SKY IS A DOME there), so
// the two agree: along a look whose height over the horizon has the sine up, the shell is t = sqrt(k*k*up*up + 2*k + 1) - k*up heights
// of the layer away, k being kDomeRadius (1 straight up, 3 at the horizon), and the picture is read where the flat sheet has it for the
// look's two ground parts times t, so straight overhead the two skies are the same. Like the sheet it moves with the eye and never turns
// with it, so nothing swims as the player turns.
// ITS PIECES: kDomeRings rings round the eye, cut by kDomeSpokes spokes, every piece flat. Ring r's sine is (1 - r / kDomeRings) squared,
// so the rings are close together low down and far apart overhead: low down the picture's place moves fastest as a look comes down to
// the horizon, so that is where a flat piece reads it most off. Where a piece isn't the shell the picture is read a little off: at most
// 0.98 texels of the finest of the three layers with these 16 rings and 64 spokes, 6.7 degrees over the horizon. For comparison, with
// the rings evenly spaced in the sine: 24 rings and 48 spokes, 1.95 texels; 12 and 24, 7.41 (all measured on the shell's own sums,
// scratch, 2026-12-06).
// THE CORNERS IT TAKES: the frame's one list holds 40,960 corners. Each corner of the dome is shared by the pieces that meet at it (one
// mesh a layer, D3D_SkyMesh_Output), so a layer is 1 + 16 x 64 = 1,025 corners and the three layers 3,075: fewer than the flat sheet's
// 5,292 (21 x 21 pieces of 4 corners, three layers). Drawn as pieces of 4 corners each, 24 rings and 48 spokes took 13,824, the list
// filled on the Colony's roof, and the weapon and arms, drawn last, went to the card early and were see-through to the sun (found
// 2026-12-06, "early flush" in the log).
static float const kDomeRadius = 4.0f;   // the world's radius in heights of the cloud layer; sunPass.fxh's kDomeRadius is the same
// kDomeRings: the rings round the eye (see above).
static int const kDomeRings = 16;
// kDomeSpokes: the spokes that cut them.
static int const kDomeSpokes = 64;
static int const kDomeCorners = 1 + kDomeRings * kDomeSpokes;                       // straight up, then each ring's: 1,025
static int const kDomeTriangles = kDomeSpokes + (kDomeRings - 1) * kDomeSpokes * 2;  // one round the top for each spoke, two a piece below: 1,984
static int const kSkyHeight = 1000;      // how high the cloud layer is over the eye, as the flat sheet in RenderSky has it
static uint32_t const kSkyDriftHeld = 0x3FFFFFFFu;   // the low 30 bits of the drift the dome reads its picture with (HELD TO 30 BITS, below)

static_assert(kDomeCorners <= 65536, "the card is given the dome's corner numbers as 16-bit numbers");

// The dome's corners and triangles. Corner 0 is straight up; corner 1 + (r - 1) * kDomeSpokes + s is ring r's (1 to kDomeRings, the last
// on the horizon) on spoke s (0 to kDomeSpokes - 1, round the eye)
struct SkyDomeMesh
{
	VECTORCH corners[kDomeCorners];             // from the eye, in the game's units with y down, as the game has it
	uint16_t triangles[kDomeTriangles * 3];     // three corner numbers each
};

// A corner's number: the callers give a ring of 0 to kDomeRings and a spoke of 0 to kDomeSpokes, which is spoke 0 again
static int SkyDomeCornerNumber(int ring, int spoke)
{
	return (ring <= 0) ? 0 : 1 + (ring - 1) * kDomeSpokes + spoke % kDomeSpokes;
}

// One triangle into the table, if it has room (it always has: kDomeTriangles counts the triangles made below)
static void SkyDomeTriangle(SkyDomeMesh &dome, int &numbers, int a, int b, int c)
{
	if (numbers < 0 || numbers > kDomeTriangles * 3 - 3)
	{
		return;
	}

	dome.triangles[numbers++] = (uint16_t)a;
	dome.triangles[numbers++] = (uint16_t)b;
	dome.triangles[numbers++] = (uint16_t)c;
}

// The dome, worked out the first time: it never changes
static SkyDomeMesh const &SkyDome()
{
	static SkyDomeMesh dome;
	static bool made = false;

	if (!made)
	{
		// straight up the shell is one height of the layer away: t = sqrt(16 + 9) - 4 = 1
		dome.corners[0].vx = 0;
		dome.corners[0].vy = -kSkyHeight;
		dome.corners[0].vz = 0;

		for (int r = 1; r <= kDomeRings; r++)
		{
			// the sine of the ring's height, under 1 down to 0, and its cosine: the root is never of a negative, as the sine is 0 to 1. The
			// root in t is of 2 * kDomeRadius + 1 at the least
			float const share = 1.0f - (float)r / (float)kDomeRings;
			float const up = share * share;
			float const level = sqrtf(1.0f - up * up);
			float const away = sqrtf(kDomeRadius * kDomeRadius * up * up + 2.0f * kDomeRadius + 1.0f) - kDomeRadius * up;

			for (int s = 0; s < kDomeSpokes; s++)
			{
				float const round = 6.2831853f * (float)s / (float)kDomeSpokes;
				VECTORCH &corner = dome.corners[SkyDomeCornerNumber(r, s)];

				corner.vx = (int)lrintf(kSkyHeight * away * level * cosf(round));
				corner.vy = (int)lrintf(-kSkyHeight * away * up);
				corner.vz = (int)lrintf(kSkyHeight * away * level * sinf(round));
			}
		}

		// Each piece's corners in the order the flat sheet gives its own, (r, s), (r, s + 1), (r + 1, s + 1), (r + 1, s), and cut into two
		// triangles the way the card is given a piece of 4 (the first three corners, then the first, third and fourth), so it faces the eye
		// the same way. Round the top the first two corners are both straight up, so only the second triangle is there
		int numbers = 0;

		for (int r = 0; r < kDomeRings; r++)
		{
			for (int s = 0; s < kDomeSpokes; s++)
			{
				int const a = SkyDomeCornerNumber(r, s), b = SkyDomeCornerNumber(r, s + 1);
				int const c = SkyDomeCornerNumber(r + 1, s + 1), d = SkyDomeCornerNumber(r + 1, s);

				if (r > 0)
				{
					SkyDomeTriangle(dome, numbers, a, b, c);
				}

				SkyDomeTriangle(dome, numbers, a, c, d);
			}
		}

		made = true;
	}

	return dome;
}

// The dome, for each of the sky's layers, drawn as the flat sheet's pieces are (RenderSky), as one mesh a layer
static void RenderSkyAsADome(POLYHEADER *header)
{
	SkyDomeMesh const &dome = SkyDome();
	static RENDERVERTEX corners[kDomeCorners];

	// where each corner is in the view: the same for the three layers, so worked out once a frame
	for (int c = 0; c < kDomeCorners; c++)
	{
		VECTORCH place = { dome.corners[c].vx + Global_VDB_Ptr->VDB_World.vx, dome.corners[c].vy + Global_VDB_Ptr->VDB_World.vy,
			dome.corners[c].vz + Global_VDB_Ptr->VDB_World.vz };

		TranslatePointIntoViewspace(&place);
		corners[c].X = place.vx;
		corners[c].Y = place.vy;
		corners[c].Z = place.vz;
	}

	int alpha = 255;

	for (int o = 0; o < OCTAVES; o++)
	{
		// The picture where the flat sheet has it for a corner's ground parts: the sheet's piece x runs from 2048 x - 1024 to 2048 x + 1024
		// across and its picture from u + size x to u + size (x + 1), size being 65536 * 128 for the first layer and twice the last for each
		// one after (16.16 texels), which is 4096 a unit for the first and twice the last for each after.
		// HELD TO 30 BITS (2026-12-06): u and v drift for as long as the level runs, and after about 45 minutes at the fastest drift they
		// wrap round past the largest int. A corner's sum must never wrap on its own: with one corner of a piece wrapped and the others not,
		// the card spreads the picture hundreds of times over across that piece, a stripe of noise. So the drift is taken to its low 30
		// bits, 0 to 16,384 texels: that is 128 widths of the game's own picture (128 texels a side) and 64 of ours (256, d3d_hud.h
		// THE SKY'S CLOUDS; any picture a power of two up to 16,384 a side divides it), so what is dropped moves the picture by whole widths,
		// which shows nothing. And the sum is made in 64 bits: 16,384 a unit on the finest layer times -1,976 (the horizon's -3,000 plus
		// 1,024) at the least, and under 2^30 plus 16,384 times 4,024 at the most, so it is always well inside an int
		int64_t const perUnit = (int64_t)4096 << o;
		int64_t const uHeld = (int64_t)((uint32_t)u[o] & kSkyDriftHeld);
		int64_t const vHeld = (int64_t)((uint32_t)v[o] & kSkyDriftHeld);

		// (the clouds' own share: in a day eclipse, as at dusk once the stars are out; sun_light.h THE SKY'S CLOUDS IN A DAY ECLIPSE)
		float const skyLeft = cloudsFromTheSky ? 1.0f : SunLight_CloudsLeft();

		for (int c = 0; c < kDomeCorners; c++)
		{
			SkyCornerColour(&corners[c], alpha);
			// under a star left a share of its light, the sky's picture is left the same share (sun_light.h, SunLight_SetSkyLeft)
			corners[c].R = (unsigned char)((float)corners[c].R * skyLeft);
			corners[c].G = (unsigned char)((float)corners[c].G * skyLeft);
			corners[c].B = (unsigned char)((float)corners[c].B * skyLeft);
			corners[c].U = (int)(uHeld + perUnit * (dome.corners[c].vx + 1024));
			corners[c].V = (int)(vHeld + perUnit * (dome.corners[c].vz + 1024));
		}

		D3D_SkyMesh_Output(header, corners, (uint32_t)kDomeCorners, dome.triangles, (uint32_t)(kDomeTriangles * 3));
		alpha /= 2;
	}
}

// RenderSky: the level's clouds: three layers drifting at their own speeds, in the level's colour (or the sky's, while a sun is up),
// added over the sky without writing depth. Lit per pixel they are the dome above; with Gouraud, a flat sheet of 21 by 21 pieces 1000
// over the eye.
void RenderSky(void)
{
	POLYHEADER fakeHeader;
	int o = 0;

	// if this is our first time in the function, initialise some values just the once
	if (!skySetup) {
		for (int i = 0; i < OCTAVES; i++) {
			u[i] = (FastRandom() & 65535) * 128;
			v[i] = (FastRandom() & 65535) * 128;
			du[i] = (((FastRandom() & 65535) - 32768) * (i + 1)) * 8;
			dv[i] = (((FastRandom() & 65535) - 32768) * (i + 1)) * 8;
		}
		skySetup = true;
	}

	// the clouds' colour this frame (THE CLOUDS TAKE THE SKY'S COLOUR, above)
	cloudsFromTheSky = SunLight_IsOn();

	// (the level file's numbers are read as they are, so they are kept to 0..255 here before anything multiplies them)
	int const level[3] = { SkyColour_R, SkyColour_G, SkyColour_B };

	for (int c = 0; c < 3; c++)
	{
		cloudColour[c] = level[c] < 0 ? 0 : (level[c] > 255 ? 255 : level[c]);
	}

	if (cloudsFromTheSky)
	{
		// (under a black hole, whose sky is black, the glow of its gas: sun_light.h, THE CLOUDS UNDER A BLACK HOLE)
		int sky[3];
		SunLight_CloudLight(sky);

		for (int c = 0; c < 3; c++)
		{
			int const tinted = cloudColour[c] * sky[c] / 255;

			cloudColour[c] = tinted < 0 ? 0 : (tinted > 255 ? 255 : tinted);
		}
	}

	// disable z-writes
	mainList->AddCommand(kCommandZWriteDisable);

	// set render states and texture
	fakeHeader.PolyFlags  = iflag_transparent;
	fakeHeader.PolyColour = SkyCloudsPicture();   // THE SKY'S CLOUDS (d3d_hud.h): ours, by its fixed name
	RenderPolygon.TranslucencyMode = TRANSLUCENCY_GLOWING;

	for (o = 0; o < OCTAVES; o++) {
		u[o] += MUL_FIXED(du[o], NormalFrameTime);
		v[o] += MUL_FIXED(dv[o], NormalFrameTime);
	}

	// on a frame lit per pixel, the sky is a dome (THE SKY AS A DOME, above); Gouraud keeps the flat sheet below
	if (LightingReallyDrawn() != kLightingGouraud)
	{
		RenderSkyAsADome(&fakeHeader);
		mainList->AddCommand(kCommandZWriteEnable);   // as the flat sheet's end does
		return;
	}

	for (int x = -10; x <= 10; x++)
	{
		for (int z = -10; z <= 10; z++)
		{
			int t = 255;
			int size = 65536 * 128;

			for (o = 0; o < OCTAVES; o++)
			{
				VECTORCH translatedPts[4] = {
					// x   // y  // z
					{-1024,-1000,-1024},
					{-1024,-1000, 1024},
					{ 1024,-1000, 1024},
					{ 1024,-1000,-1024},
				};

				for (int i = 0; i < 4; i++)
				{
					translatedPts[i].vx += 2048 * x;
					translatedPts[i].vz += 2048 * z;

					translatedPts[i].vx += Global_VDB_Ptr->VDB_World.vx;
					translatedPts[i].vy += Global_VDB_Ptr->VDB_World.vy;
					translatedPts[i].vz += Global_VDB_Ptr->VDB_World.vz;
					TranslatePointIntoViewspace(&translatedPts[i]);
					VerticesBuffer[i].X = translatedPts[i].vx;
					VerticesBuffer[i].Y = translatedPts[i].vy;
					VerticesBuffer[i].Z = translatedPts[i].vz;
					SkyCornerColour(&VerticesBuffer[i], t);
					VerticesBuffer[0].U = (u[o] + size * x);
					VerticesBuffer[0].V = (v[o] + size * z);
					VerticesBuffer[1].U = (u[o] + size * x);
					VerticesBuffer[1].V = (v[o] + size * (z + 1));
					VerticesBuffer[2].U = (u[o] + size * (x + 1));
					VerticesBuffer[2].V = (v[o] + size * (z + 1));
					VerticesBuffer[3].U = (u[o] + size * (x + 1));
					VerticesBuffer[3].V = (v[o] + size * z);
					RenderPolygon.NumberOfVertices = 4;
				}

				D3D_SkyPolygon_Output(&fakeHeader, VerticesBuffer);
				/*
				                GouraudTexturedPolygon_ClipWithZ();
				                if (RenderPolygon.NumberOfVertices>=3)
				                {
				                    GouraudTexturedPolygon_ClipWithNegativeX();
				                    if (RenderPolygon.NumberOfVertices>=3)
				                    {
				                        GouraudTexturedPolygon_ClipWithPositiveY();
				                        if (RenderPolygon.NumberOfVertices>=3)
				                        {
				                            GouraudTexturedPolygon_ClipWithNegativeY();
				                            if (RenderPolygon.NumberOfVertices>=3)
				                            {
				                                GouraudTexturedPolygon_ClipWithPositiveX();
				                                if (RenderPolygon.NumberOfVertices>=3)
				                                {
				                                    D3D_SkyPolygon_Output(&fakeHeader, RenderPolygon.Vertices);
				                                }
				                            }
				                        }
				                    }
				                }
				*/
				t /= 2;
				size *= 2;
			}
		}
	}

	// enable z-writes
	mainList->AddCommand(kCommandZWriteEnable);
}

// CreateStarArray: places the kNumStars stars at random round the eye, one ONE_FIXED away each, grey to white.
void CreateStarArray(void)
{
	SetSeededFastRandom(FastRandom());

	for (int i = 0; i < kNumStars; i++)
	{
		int phi = SeededFastRandom()&4095;

		StarArray[i].Position.vy = ONE_FIXED-(SeededFastRandom() & 131071);
		{
			float y = ((float)StarArray[i].Position.vy) / 65536.0f;
			y = sqrt(1-y*y);

			f2i(StarArray[i].Position.vx,(float)GetCos(phi)*y);
			f2i(StarArray[i].Position.vz,(float)GetSin(phi)*y);
		}
		StarArray[i].Colour = 0xff000000 + (FastRandom()&0x7f7f7f)+0x7f7f7f;
	}

#if 0 // test code, disabled
	SetSeededFastRandom(FastRandom());

	for (int i = 0; i < kNumStars; i++) {
		int phi = SeededFastRandom() & 4095;
		StarArray[i].Position.vy = ONE_FIXED - (SeededFastRandom() & 131071);
		{
			float y = ((float)StarArray[i].Position.vy) / 65536.0f;
			y = (float)(sqrt(1 - y * y));
			StarArray[i].Position.vx = ((float)GetCos(phi)) * y;
			StarArray[i].Position.vz = ((float)GetSin(phi)) * y;
		}
		StarArray[i].Colour = 0xff000000 + (FastRandom() & 0x7f7f7f) + 0x7f7f7f;
		/* bjd - unused
		        StarArray[i].Frequency = (FastRandom()&4095);
		        StarArray[i].Phase = FastRandom()&4095;
		*/
	}

	// load vbs
	D3DLVERTEX *starsVertex = NULL;
	uint16_t *starsIndex = NULL;
	d3d.starsVB->Lock((void **)&starsVertex);
	d3d.starsIB->Lock(&starsIndex);
	uint32_t sizeX = 256;

	// load em up
	for (int i = 0; i < kNumStars; i++) {
		starsList->AddItem(4, SpecialFXImageNumber, TRANSLUCENCY_OFF);
		// top left?
		starsVertex[0].x = StarArray[i].Position.vx;// - sizeX;
		starsVertex[0].y = StarArray[i].Position.vy;// - sizeX;
		starsVertex[0].z = StarArray[i].Position.vz;
		// top right
		starsVertex[1].x = StarArray[i].Position.vx;//+sizeX;
		starsVertex[1].y = StarArray[i].Position.vy;//-sizeX;
		starsVertex[1].z = StarArray[i].Position.vz;
		// bottom right
		starsVertex[2].x = StarArray[i].Position.vx;//+sizeX;
		starsVertex[2].y = StarArray[i].Position.vy;//+sizeX;
		starsVertex[2].z = StarArray[i].Position.vz;
		// bottom left
		starsVertex[3].x = StarArray[i].Position.vx;//-sizeX;
		starsVertex[3].y = StarArray[i].Position.vy;//+sizeX;
		starsVertex[3].z = StarArray[i].Position.vz;
		starsVertex[0].u = 192.0f;
		starsVertex[0].v = 0.0f;
		starsVertex[1].u = 255.0f;
		starsVertex[1].v = 0.0f;
		starsVertex[2].u = 255.0f;
		starsVertex[2].v = 63.0f;
		starsVertex[3].u = 192.0f;
		starsVertex[3].v = 63.0f;
		starsVertex[0].color = StarArray[i].Colour;
		starsVertex[1].color = StarArray[i].Colour;
		starsVertex[2].color = StarArray[i].Colour;
		starsVertex[3].color = StarArray[i].Colour;
		starsVertex[0].specular = RCOLOR_ARGB(0, 0, 0, 0);
		starsVertex[1].specular = RCOLOR_ARGB(255, 0, 0, 0);
		starsVertex[2].specular = RCOLOR_ARGB(255, 255, 0, 0);
		starsVertex[3].specular = RCOLOR_ARGB(0, 255, 0, 0);
		starsList->CreateIndices(starsIndex, 4);
	}

	d3d.starsVB->Unlock();
	d3d.starsIB->Unlock();
#endif
}

// A star's colour (0xAARRGGBB) with its red, green and blue taken down to a share of what they are, 0 to 1. Stars are drawn glowing (added
// to what is behind them: PARTICLE_STAR, TRANSLUCENCY_GLOWING), so that share of each colour is that share of the star (added 2026-12-08,
// a look proof: an eclipse fades the stars in)
static unsigned int StarColourShown(unsigned int colour, float shown)
{
	float const share = (shown > 0.0f) ? ((shown < 1.0f) ? shown : 1.0f) : 0.0f;
	unsigned int const red = (unsigned int)((float)((colour >> 16) & 0xffu) * share);
	unsigned int const green = (unsigned int)((float)((colour >> 8) & 0xffu) * share);
	unsigned int const blue = (unsigned int)((float)(colour & 0xffu) * share);

	return (colour & 0xff000000u) | (red << 16) | (green << 8) | blue;
}

// RenderStarfield: draws every star a body of the star system does not hide, as a small particle round the eye, as bright as the sky
// lets the stars show this moment (SkyLook_StarsShown).
void RenderStarfield()
{
	int sizeX;
	int sizeY;
	sizeX = 256;
	//  sizeY = MUL_FIXED(sizeX,87381);
	sizeY = sizeX;
	// as bright as the sky leaves them this moment (d3d_render.cpp, SkyLook_StarsShown)
	float const shown = SkyLook_StarsShown();

	for (int i = 0; i < kNumStars; i++) {
		VECTORCH position = StarArray[i].Position;

		// A BODY HIDES THE STARS BEHIND IT (sun_light.h, SunLight_HidesTheStar; added 2026-12-08): every star here is farther than any body
		// of a star system on the sky, so one behind a body's disc isn't drawn. Else, at an eclipse that brings the stars out by day, a body's
		// face, which lets the air behind it through, would let them through too. The way to the star is its place round the eye
		float const way[3] = { (float)position.vx, (float)position.vy, (float)position.vz };

		if (SunLight_HidesTheStar(way)) {
			continue;
		}

		PARTICLE particle;
		particle.ParticleID = PARTICLE_STAR;
		particle.Colour = StarColourShown((unsigned int)StarArray[i].Colour, shown);
		position.vx += Global_VDB_Ptr->VDB_World.vx;
		position.vy += Global_VDB_Ptr->VDB_World.vy;
		position.vz += Global_VDB_Ptr->VDB_World.vz;

#ifdef USE_D3DVIEWTRANSFORM
		VECTORCHF tempVector;

		//      VECTORCH translatedPosition = particlePtr->Position;
		tempVector.vx = (float)position.vx;
		tempVector.vy = (float)-position.vy;
		tempVector.vz = (float)position.vz;
		TransformToViewspace(&tempVector);

		position.vx = (int)tempVector.vx;
		position.vy = (int)tempVector.vy;
		position.vz = (int)tempVector.vz;
		//      TranslatePointIntoViewspace(&position);
		//      RotateVector(&position,&(Global_VDB_Ptr->VDB_Mat));
#else
		TranslatePointIntoViewspace(&position);
#endif

		VerticesBuffer[0].X = position.vx - sizeX;
		VerticesBuffer[0].Y = position.vy - sizeY;
		VerticesBuffer[0].Z = position.vz;
		VerticesBuffer[1].X = position.vx + sizeX;
		VerticesBuffer[1].Y = position.vy - sizeY;
		VerticesBuffer[1].Z = position.vz;
		VerticesBuffer[2].X = position.vx + sizeX;
		VerticesBuffer[2].Y = position.vy + sizeY;
		VerticesBuffer[2].Z = position.vz;
		VerticesBuffer[3].X = position.vx - sizeX;
		VerticesBuffer[3].Y = position.vy + sizeY;
		VerticesBuffer[3].Z = position.vz;

		int outcode = QuadWithinFrustum();

		if (/*outcode*/1) {
			RenderPolygon.NumberOfVertices = 4;
			//          textprint("On Screen!\n");
			VerticesBuffer[0].U = 192;
			VerticesBuffer[0].V = 0;
			VerticesBuffer[1].U = 255;
			VerticesBuffer[1].V = 0;
			VerticesBuffer[2].U = 255;
			VerticesBuffer[2].V = 63;
			VerticesBuffer[3].U = 192;
			VerticesBuffer[3].V = 63;

			if (/*outcode!=2*/0) {
				TexturedPolygon_ClipWithZ();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				TexturedPolygon_ClipWithNegativeX();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				TexturedPolygon_ClipWithPositiveY();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				TexturedPolygon_ClipWithNegativeY();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				TexturedPolygon_ClipWithPositiveX();

				if (RenderPolygon.NumberOfVertices < 3) {
					return;
				}

				//                  D3D_Particle_Output(&particle,RenderPolygon.Vertices);
				AddParticle(&particle, &RenderPolygon.Vertices[0]);
			}
			//              else D3D_Particle_Output(&particle,VerticesBuffer);
			else {
				AddParticle(&particle, VerticesBuffer);
			}
		}
	}
}

#if 0 // unused
// The force field's points and InitForceField are under #if 0: not built, and nothing calls InitForceField.
signed int ForceFieldPointDisplacement[15 * 3 + 1][16];
signed int ForceFieldPointDisplacement2[15 * 3 + 1][16];   // not built (see above)
signed int ForceFieldPointVelocity[15 * 3 + 1][16];   // not built
unsigned char ForceFieldPointColour1[15 * 3 + 1][16];   // not built
unsigned char ForceFieldPointColour2[15 * 3 + 1][16];   // not built

// InitForceField: would set every point of the force field at rest; not built, and its one call (particle.cpp) is commented out.
void InitForceField()
{
	for (int x = 0; x < 15 * 3 + 1; x++) {
		for (int y = 0; y < 16; y++) {
			ForceFieldPointDisplacement[x][y] = 0;
			ForceFieldPointDisplacement2[x][y] = 0;
			ForceFieldPointVelocity[x][y] = 0;
		}
	}
}
#endif

// LightIntensityAtPoint: how much light reaches a point of the world from every light of every object in play, by distance over
// each light's range; at most ONE_FIXED, at least the level's ambience and never under 10 * 256. The game uses it for the light on the
// player and for a marine's lamp.
int LightIntensityAtPoint(VECTORCH *pointPtr)
{
	int intensity = 0;
	int dist;
	DISPLAYBLOCK **activeBlockListPtr = ActiveBlockList;

	for (int i = NumActiveBlocks; i != 0; i--) {
		DISPLAYBLOCK *dispPtr = *activeBlockListPtr++;

		if (dispPtr->ObNumLights) {
			for (int j = 0; j < dispPtr->ObNumLights; j++) {
				LIGHTBLOCK *lptr = dispPtr->ObLights[j];
				VECTORCH disp = lptr->LightWorld;
				disp.vx -= pointPtr->vx;
				disp.vy -= pointPtr->vy;
				disp.vz -= pointPtr->vz;
				dist = Approximate3dMagnitude(&disp);

				// It divides by the light's range, so only for a range above 0. A level that loads can still have a light of range 0 here: a
				// level at a scale below 1 makes a range of 1 into 0 (the bounds trace, 2026-11-14), and such a light reaches nothing.
				// It's asked first, so the division never depends on the distance being what it should be. (Added 2026-11-14.)
				if (lptr->LightRange > 0 && dist < lptr->LightRange) {
					intensity = LightSumHeld(intensity, WideMulNarrowDiv(lptr->LightBright, lptr->LightRange - dist, lptr->LightRange));
				}
			}
		}
	}

	if (intensity > ONE_FIXED) {
		intensity = ONE_FIXED;
	} else if (intensity < GlobalAmbience) {
		intensity = GlobalAmbience;
	}

	/* KJL 20:31:39 12/1/97 - limit how dark things can be so blood doesn't go green */
	if (intensity < 10 * 256) {
		intensity = 10 * 256;
	}

	return intensity;
}


// ---- toy-shadows ------------------------------------------------------------------------------------------------

extern int ToyShadowsMode;   // which shadow view is shown, kToyViewFinal for the real picture (d3d_render.cpp)
extern int NumActiveLightElements;   // how many light elements (sparks, explosions) are lit (avpx/game/effects/lighting.cpp)
extern LIGHTELEMENT LightElementStorage[];   // those light elements (lighting.cpp)
extern int DrawingAReflection;   // the mirror's reflection is being drawn (view.cpp)
extern bool gunLayer;   // the gun's and the hands' polygons are being drawn (d3d_render.cpp)
extern int ToyShadowsLightsByPixel;   // chosen live lights leave the game's lighting and are added per pixel (d3d_render.cpp)
extern int ToyShadowsMaxLights;   // -shadowlights=N: how many steady lights, 1 to 20 (d3d_render.cpp)
extern int ToyShadowsMaxBrief;   // -shadowbrief=N: how many brief lights, 0 to 12 (d3d_render.cpp)
extern int LightScale;   // what every light is multiplied by (view.cpp)
extern int ToyShadowsFlareCap;   // -shadowflare=N: the brightest a flare's light gets, in percent (d3d_render.cpp)
extern int ToyShadowsFlareReach;   // -shadowflarereach=N: how far a flare's light goes, in percent (d3d_render.cpp)
extern int ToyShadowsCasters;   // -shadowcasters=N: what may cast shadows, 1 the level, 2 objects, 4 models (d3d_render.cpp)
extern int ToyShadowsInMirror;   // a body part is being drawn again as its reflection (kzsort.cpp sets it)

// toyMostLightsOnAnObject: the most lights one object has had, for the log (ToyShadows_NoteObjectLights).
static int toyMostLightsOnAnObject = 0;
// toyMostLightsInAFrame: the most active lights a frame has had, for the log's record line.
static int toyMostLightsInAFrame = 0;

// ToyShadows_NoteObjectLights: writes a log line each time an object has more lights than any before (only with the shadow views on).
void ToyShadows_NoteObjectLights()
{
	if (ToyShadowsMode && NumLightSourcesForObject > toyMostLightsOnAnObject)
	{
		toyMostLightsOnAnObject = NumLightSourcesForObject;

		char line[80];
		_snprintf(line, sizeof(line) - 1, "toy-shadows: most lights on one object so far: %d", toyMostLightsOnAnObject);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}
}

// The camera and the view of the frame the polygons came from, kept for when the lights are chosen at the end of the frame.
static float toyViewMatrix[12];
static float samplesViewMatrix[12];  // the view of the frame before, which is the one its polygons were seen from. See light_choice.h
extern LightChoiceSamples lightChoiceSamples;   // what was on screen, for choosing the lights that show the most (d3d_render.cpp)
extern int StaticSceneOn;   // -staticscene: the walls drawn from the fixed buffer (avpx/renderer/direct3d9/static_scene.cpp)
extern int ShadowLightsByNearest;   // -shadownearest: lights chosen by distance, as the game used to (d3d_render.cpp)
static float toyCameraPlace[3];   // where the camera was when toyViewMatrix was kept
// toyCameraWorld: the camera's place in the world when the lights were chosen.
static VECTORCH toyCameraWorld;

// Which modules ToyShadows_Collect took polygons from. Each module has a place here holding the number of the frame it was last
// collected on, so nothing needs wiping between frames, and "was it collected?" is only "does its number match this frame's?".
extern int ModuleArraySize;
// toyModuleLastCollected: for each module, the collecting frame it last gave polygons on (see above).
static std::vector<unsigned int> toyModuleLastCollected;
// toyCollectingFrame: this collecting frame's number.
static unsigned int toyCollectingFrame = 1;

// ToyNoteModuleCollected: notes that a module gave polygons this frame (the list is sized again when the level's module count changes;
// a module number outside it is not noted).
static void ToyNoteModuleCollected(const MODULE *module)
{
	if (toyModuleLastCollected.size() != (size_t)ModuleArraySize)
	{
		toyModuleLastCollected.assign(ModuleArraySize, 0);
	}

	if (module->m_index >= 0 && module->m_index < ModuleArraySize)
	{
		toyModuleLastCollected[module->m_index] = toyCollectingFrame;
	}
}

// ToyModuleWasCollected: whether a module gave polygons this frame.
static bool ToyModuleWasCollected(const MODULE *module)
{
	return module->m_index >= 0 && (size_t)module->m_index < toyModuleLastCollected.size()
		&& toyModuleLastCollected[module->m_index] == toyCollectingFrame;
}

// ToyShadows_NextCollectingFrame: starts a new collecting frame, so every module reads as not collected.
void ToyShadows_NextCollectingFrame()
{
	toyCollectingFrame++;
}

// While lights are gathered, and all the time when they go by distance (-shadownearest, or a frame with nothing to score them on, such as with shadows off), a light picked last frame counts
// as this many quarters of its real distance. When they go by score, light_choice.h has a number of its own that does the same job. Without this, two lights at about the same distance swap places as the camera moves, and every shadow
// from both of them jumps. Last frame's choices are only compared with, never read through, so a light that has since
// been thrown away does no harm.
static const int kToyStayQuarters = 3;

// ToyFoundLight: a light found while the lights are gathered: what carries it, whether it comes first, its order and its distance.
struct ToyFoundLight
{
	LIGHTBLOCK *light;
	void const *owner;  // what carries it, or nothing
	bool comesFirst;    // a flare, one of the player's own lights, or another marine's lamp that is a real light: these come ahead of any score
	int order;          // lowest first
	int distance;       // from the camera
};

// A light keeps one place on the list for as long as it's chosen, and a new light takes a free place. So everything that goes by place stays
// with its light: its colour in the debug views, and its line in the log. If the list were simply remade in order, every light below one that
// came or went would move up or down a place, and change colour, while nothing about it had changed. This says who's in each place, with
// nothing in a free place. These are only compared, never read through, for the reason kToyStayQuarters gives.
static LIGHTBLOCK *lightInPlace[kToyMostLights];
static bool placeHasPositions[kToyMostLights];   // whether the lamp in this place is one of those drawn from several positions
// placesChangedLastFrame: how many places changed light on the last frame, for the log.
static int placesChangedLastFrame = 0;
// placesChangedSinceReport: how many since the last report line.
static int placesChangedSinceReport = 0;

// For the log, to tell walking past lights from a light flipping on and off the list: the lights that left most recently, and when. A light that
// comes back soon after it left was flipping. Only compared, never read through.
static const int kLightsLeftKept = 64;
// kBackSoonFrames: a light back within this many frames of leaving counts as flipping.
static const int kBackSoonFrames = 60;
// lightsThatLeft: the latest kLightsLeftKept lights to leave the list, in a ring (nextLightThatLeft is the next to write).
static LIGHTBLOCK *lightsThatLeft[kLightsLeftKept];
// lightsLeftFrame: the frame (placesFrame) each of those left on.
static unsigned int lightsLeftFrame[kLightsLeftKept];
// nextLightThatLeft: where in the ring the next light that leaves goes.
static int nextLightThatLeft = 0;
// placesFrame: counts the frames the places were given out on.
static unsigned int placesFrame = 0;
// lightsBackSoon: how many lights came back soon after leaving since the last report.
static int lightsBackSoon = 0;

extern int ToyShadowsNearLights;   // -shadownearlights=N: how many lights besides flares get several positions (d3d_render.cpp)

// What the log says about the lights chosen most recently. These are copies, so the log never reads a light that may have gone.
struct ToyChosenNote
{
	int distance, range, bright, flags;
};

// toyChosen: the log's copy of each place's light (ToyChosenNote).
static ToyChosenNote toyChosen[kToyMostLights];
// toyNumChosen: how many places the list of chosen lights uses this frame.
static int toyNumChosen = 0;

// A light that only lasts a moment: a muzzle flash, remade with a new brightness every frame, or a light element such as
// sparks or an explosion. These have places of their own, because one taking a steady light's place, even for a frame, would
// make that light's shadows jump.
static bool ToyLightIsBrief(const LIGHTBLOCK *light)
{
	return (light->LightFlags & LFlag_Deallocate) != 0;
}

// Is this a flare? Another player's flare arrives as a ghost, and is a flare all the same.
bool ToyBlockIsFlare(const DISPLAYBLOCK *block)
{
	STRATEGYBLOCK const *owner = block->ObStrategyBlock;

	if (!owner)
	{
		return false;
	}

	if (owner->I_SBtype == I_BehaviourNetGhost && owner->SBdataptr)
	{
		return ((NETGHOSTDATABLOCK const *)owner->SBdataptr)->type == I_BehaviourFlareGrenade;
	}

	return owner->I_SBtype == I_BehaviourFlareGrenade;
}

// What this block's lights and polygons belong to, which tells a body from the lights it carries. A piece of the level belongs to
// nothing, even a door, which has a strategy block: it holds the lights of its room, and its polygons must still block them.
static void const *ToyOwnerOf(const DISPLAYBLOCK *block)
{
	return block->ObMyModule ? 0 : block->ObStrategyBlock;
}

// Could any of this light's range be on screen? The test is a deliberately wide view, about 127 degrees across in both
// directions, so that it never drops a light the camera can really see, whatever the field of view or the zoom. A wrong
// "no" would show as shadows popping off, and a wrong "yes" only costs a pass. A light behind the camera can still pass,
// because what counts is its whole range and not where it sits. A light with a place is tested a little wider, so that one right at the edge
// doesn't drop out and come back as the camera turns.
static bool ToyLightCanReachTheView(const LIGHTBLOCK *light, bool hasAPlace)
{
	float const kWideSlope = hasAPlace ? 2.5f : 2.0f;
	float const kPlaneScale = hasAPlace ? 2.693f : 2.236f;  // the square root of 1 + kWideSlope squared: turns the sums below into distances

	float const source[3] = { (float)light->LightWorld.vx, (float)light->LightWorld.vy, (float)light->LightWorld.vz };
	float view[3];
	TranslatePoint(source, view, toyViewMatrix);

	float const range = (float)light->LightRange;

	if (view[2] + range < 0.0f)
	{
		return false;  // all of it lies behind the camera
	}

	float const reach = range * kPlaneScale;

	return (fabs(view[0]) - view[2] * kWideSlope <= reach) && (fabs(view[1]) - view[2] * kWideSlope <= reach);
}

// ToyLightIsLit: whether a light gives anything: it has a brightness, a range above 0 and a colour.
static bool ToyLightIsLit(const LIGHTBLOCK *light)
{
	return light->LightBright && light->LightRange > 0 && (light->RedScale || light->GreenScale || light->BlueScale);
}

// A lamp with everything a lamp needs, except that its brightness is 0 just now.
static bool LightIsDarkForNow(const LIGHTBLOCK *light)
{
	return !light->LightBright && light->LightRange > 0 && (light->RedScale || light->GreenScale || light->BlueScale);
}

// LightHasAPlace: whether a light is in one of the places of the list now.
static bool LightHasAPlace(const LIGHTBLOCK *light)
{
	for (int place = 0; place < kToyMostLights; place++)
	{
		if (lightInPlace[place] == light)
		{
			return true;
		}
	}

	return false;
}

// ToyDistanceToCamera: a light's distance from the camera (toyCameraWorld), roughly (Approximate3dMagnitude).
static int ToyDistanceToCamera(const LIGHTBLOCK *light)
{
	VECTORCH toLight;
	toLight.vx = light->LightWorld.vx - toyCameraWorld.vx;
	toLight.vy = light->LightWorld.vy - toyCameraWorld.vy;
	toLight.vz = light->LightWorld.vz - toyCameraWorld.vz;

	return Approximate3dMagnitude(&toLight);
}

// Which kind of light this is, for the rule in light_choice.h. It comes from two real things. A placed light's has_corona is set when the level loads, if a polygon of its shape has
// iflag_light_corona (InitPlacedLight in bh_light.cpp). LFlag_AbsPos is given to a level light by setup_light_data in object_setup.cpp, and to nothing else in the game. Both start out in the
// level file, so a level could be crafted to say anything here. All that can do is say yes or no to a shadow on this player's own screen, and nothing else reads the answer. A placed light is
// looked for first, because a light's flags are copied from the file, so a crafted flag can't change what a lamp counts as. block is what carries the light, or nothing for a light element.
static LightKindForShadows KindOfLight(const LIGHTBLOCK *light, const DISPLAYBLOCK *block)
{
	STRATEGYBLOCK const *owner = block ? block->ObStrategyBlock : 0;

	if (owner && owner->I_SBtype == I_BehaviourPlacedLight && owner->SBdataptr)
	{
		return ((PLACED_LIGHT_BEHAV_BLOCK const *)owner->SBdataptr)->has_corona ? kLampWithACorona : kLampWithNoCorona;
	}

	if (light->LightFlags & LFlag_AbsPos)
	{
		return kLightFromTheLevel;
	}

	return kLightOfAnyOtherKind;
}

// What became of every light the choosing looked at on the latest frame, for the log.
struct LightsLookedAt
{
	int notAVisibleLamp;  // one of the map's lights with no corona, which the rule in light_choice.h holds back, whatever would have become of it next
	int notAVisibleLampInView;  // how many of those could have reached the view
	int dark;             // nothing to give just now
	int atTheCamera;      // so close that its shadows would all fall straight away from the eye
	int outOfView;        // nothing it lights can be on screen
	int lightNothing;     // it could reach the view, and nothing that was on screen last frame is in its reach
	int steadyInReach;    // lit and in view: these compete for the steady places
	int briefInReach;     // and these for the brief places
	int lampsInReach;     // how many of those competing are lamps with a corona
	int steadyChosen;
	int briefChosen;
};

// lightsThisFrame: what became of the lights the latest frame looked at.
static LightsLookedAt lightsThisFrame;

// Other marines' lamps as real lights, this frame: see ConsiderTheOtherLamps. Never in the game's own list of lights: that's what a marine's hit roll and the
// player's stealth read, so a lamp there would change the game. These only ever go on the list of lights the pictures are drawn with.
static LIGHTBLOCK otherLampLights[kLampMostReal];
static float otherLampAims[kLampMostReal][3];   // the way each one points
static int otherLampNumbers[kLampMostReal];              // which of the lamps in other_lamps.h each one is
static bool otherLampIsALight[kLampMostShown * 2];       // and which of those lamps really got a place on the list
static int numOtherLampLights = 0;   // how many of them there are this frame

// Which of those this is, or -1 for any other light
static int OtherLampLightNumber(const LIGHTBLOCK *light)
{
	for (int i = 0; i < numOtherLampLights; i++)
	{
		if (light == &otherLampLights[i])
		{
			return i;
		}
	}

	return -1;
}

// Keeps the nearest lights seen so far, in order, up to as many as can be scored: see KeepTheLightsThatShowMost. A light marked first goes ahead of every other, nearest of those first, and
// none of the tests below apply to it: a flare is always chosen, near or far. block is what carries the light, or nothing for a
// light element, which is on no block.
//
// A lamp that flickers goes dark for a moment and comes back. If that lost it its place, the next light in line would come in for that moment,
// and move from the game's lighting to ours and straight back. So a dark lamp that has a place keeps it, and competes for it just as if it were
// lit. A lamp that's been shot out is dark for good, and is treated the same way: it only gives up its place once enough other lights are
// clearly better, by score or by distance, or the camera leaves it behind.
static void ToyConsiderLight(LIGHTBLOCK *light, const DISPLAYBLOCK *block, ToyFoundLight *found, int *numFound, int most, int *inReach)
{
	bool const hasAPlace = LightHasAPlace(light);

	if (!ToyLightIsLit(light) && !(hasAPlace && LightIsDarkForNow(light)))
	{
		lightsThisFrame.dark++;
		return;
	}

	// The map's lights with no corona stay out of the list unless SHADOWAMBIENT is on. Leaving the list takes nothing away from the map: what lights it stays in the game's lighting. See light_choice.h.
	LightKindForShadows const kind = KindOfLight(light, block);

	if (!LightChoice_MayCast(kind, ShadowAmbientOn != 0))
	{
		lightsThisFrame.notAVisibleLamp++;

		if (ToyLightCanReachTheView(light, false))
		{
			lightsThisFrame.notAVisibleLampInView++;
		}

		return;
	}

	int const distance = ToyDistanceToCamera(light);
	int order = distance;

	if (block && ToyBlockIsFlare(block))
	{
		// A flare goes ahead of every lamp so that its shadows always move. One that can't reach the view has no shadows to move, and it would take
		// a lamp's place for nothing. In the game's lighting it's held to the same dim red, and lights nothing that can be seen.
		if (!ToyLightCanReachTheView(light, hasAPlace))
		{
			lightsThisFrame.outOfView++;
			return;
		}

		order = distance - 0x40000000;
	}
	else
	{
		// Something at the camera throws every shadow straight away from the eye, where it can't be seen, so it isn't worth a
		// place. That keeps out the glow on the alien's teeth, which is a light element at the player's spot. The player's own
		// lights, such as a muzzle flash, still count: they have to leave the game's lighting to be blocked like any other.
		if (block != Player)
		{
			if (distance < (hasAPlace ? 200 : 300))
			{
				lightsThisFrame.atTheCamera++;
				return;
			}

			if (!ToyLightCanReachTheView(light, hasAPlace))
			{
				lightsThisFrame.outOfView++;
				return;
			}
		}

		if (hasAPlace)
		{
			order = (int)(((long long)distance * kToyStayQuarters) / 4);
		}
	}

	(*inReach)++;

	if (kind == kLampWithACorona)
	{
		lightsThisFrame.lampsInReach++;
	}

	int place = *numFound;
	while (place > 0 && found[place - 1].order > order)
	{
		place--;
	}

	if (place >= most)
	{
		return;
	}

	int const last = (*numFound < most) ? (*numFound)++ : most - 1;
	for (int i = last; i > place; i--)
	{
		found[i] = found[i - 1];
	}

	found[place].light = light;
	found[place].owner = block ? ToyOwnerOf(block) : 0;
	found[place].comesFirst = block == Player || (block && ToyBlockIsFlare(block)) || OtherLampLightNumber(light) >= 0;
	found[place].order = order;
	found[place].distance = distance;
}

// A fixed point number as a fraction, kept between 0 and 1.
static float ToyFraction(int fixedPoint)
{
	float const fraction = (float)fixedPoint / 65536.0f;
	return (fraction < 0.0f) ? 0.0f : (fraction > 1.0f) ? 1.0f : fraction;
}

// How much light a light gives at full strength, for its score, with its colours counted as an eye counts them. A dark lamp is judged by how bright it'll be when it comes back, or it would score
// nothing and lose its place for a flicker. A live light can be brighter than 1: see ToyShadows_ChooseLights.
static float LightStrength(const LIGHTBLOCK *light)
{
	int const brightness = light->LightBright ? light->LightBright : light->LightBrightStore;
	float bright = ToyFraction(brightness);

	if (!(light->LightFlags & LFlag_PreLitSource))
	{
		float const live = (float)MUL_FIXED(brightness, LightScale) / 65536.0f;
		bright = (live < 0.0f) ? 0.0f : (live > 8.0f) ? 8.0f : live;
	}

	return bright * (0.3f * ToyFraction(light->RedScale) + 0.59f * ToyFraction(light->GreenScale) + 0.11f * ToyFraction(light->BlueScale));
}

// Cuts a list of the nearest lights down to the ones that put the most light on what was on screen last frame, best first, and gives back how many that is. See light_choice.h. With nothing to go by, as
// on the first frame of a level, or with walls that were never noted, or if -shadownearest asks, it goes by nearest, as the list already is. Only ever moves pointers around that it was given.
static int KeepTheLightsThatShowMost(ToyFoundLight *found, int numFound, int most, int *inReach)
{
	if (!LightChoice_HasSamples(lightChoiceSamples) || StaticSceneOn || ShadowLightsByNearest)
	{
		return (numFound < most) ? numFound : most;
	}

	LightChoiceCandidate candidates[kLightChoiceMostCandidates];
	int picked[kLightChoiceMostCandidates];
	int const howMany = (numFound < kLightChoiceMostCandidates) ? numFound : kLightChoiceMostCandidates;

	for (int i = 0; i < howMany; i++)
	{
		LIGHTBLOCK const *light = found[i].light;
		float const source[3] = { (float)light->LightWorld.vx, (float)light->LightWorld.vy, (float)light->LightWorld.vz };
		float view[3];

		TranslatePoint(source, view, samplesViewMatrix);

		bool const hasAPlace = LightHasAPlace(light);

		candidates[i].score = LightChoice_Score(lightChoiceSamples, view[0], -view[1], view[2], (float)light->LightRange, LightStrength(light), (light->LightFlags & LFlag_PreLitSource) != 0);
		candidates[i].comesFirst = found[i].comesFirst;
		candidates[i].hasAPlace = hasAPlace;
		candidates[i].keepsItsPlace = hasAPlace && LightIsDarkForNow(light);
	}

	int showNothing = 0;
	int const numPicked = LightChoice_Pick(candidates, howMany, most, picked, &showNothing);

	(*inReach) -= showNothing;
	lightsThisFrame.lightNothing += showNothing;

	ToyFoundLight kept[kLightChoiceMostCandidates];

	for (int i = 0; i < numPicked; i++)
	{
		kept[i] = found[picked[i]];
	}

	for (int i = 0; i < numPicked; i++)
	{
		found[i] = kept[i];
	}

	return numPicked;
}

// The lights chosen for this frame, already in the space the polygons are collected in. ToyShadows_ChooseLights works them out once
// and the shadow pass reads this copy at the end of the frame, so the lighting and the pass always agree on the same list.
static float toyChosenLights[kToyMostLights * kToyLightFloats];
// toyChosenOwners: what carries each place's light, or nothing; the shadow pass reads a copy.
static void const *toyChosenOwners[kToyMostLights];
// toyLightsByPixel: the chosen live lights added per pixel this frame, toyNumLightsByPixel of them.
static LIGHTBLOCK const *toyLightsByPixel[kToyMostLights];
// toyRoomName: the log's copy of the name of the room the player is in.
static char toyRoomName[32] = "none";
// levelViewRan: a level was shown since ToyShadows_TakeViewRan was last asked.
static bool levelViewRan = false;

// ToyShadows_RoomName: the room's name, for the log.
const char *ToyShadows_RoomName()
{
	return toyRoomName;
}

// What's being drawn at this moment, for the NORMAL LINES view's log: see normal_lines.h. Only asked for a polygon that was given its normals, so these are the ones it was drawn with.
void ToyShadows_WhatIsBeingDrawn(int *shapeNumber, int *behaviour, bool *hasPolygonList)
{
	*shapeNumber = Global_ODB_Ptr ? Global_ODB_Ptr->ObShape : -1;
	*behaviour = (Global_ODB_Ptr && Global_ODB_Ptr->ObStrategyBlock) ? (int)Global_ODB_Ptr->ObStrategyBlock->I_SBtype : -1;
	*hasPolygonList = Global_ShapeHeaderPtr && Global_ShapeHeaderPtr->sh_surfacepolygons;
}

// Has a level been shown since this was last asked? Menus and loading screens don't count.
bool ToyShadows_TakeViewRan()
{
	bool const ran = levelViewRan;
	levelViewRan = false;
	return ran;
}
// toyNumLightsByPixel: how many lights toyLightsByPixel holds.
static int toyNumLightsByPixel = 0;

// While shadows are on, a flare can still reach the game's lighting: one that wasn't chosen, which lights the room but casts no shadow, and
// any flare on glass or in a mirror. At the game's own brightness it would turn white, because a new flare is so bright that all three colours
// clip. So every flare is held to the cap, and stays the dim red chosen for it. This only changes the number the lighting reads this frame:
// UpdateObjectLights works that out afresh every frame from the flare's real brightness, so the flare itself isn't touched, and a save is
// no different. A card that can't add lights per pixel is held to the cap as well, and so is Gouraud lighting with shadows on, so they get the dim red too. The OFF view
// and the vision modes keep the game's own flares, except for the one frame after switching, while ToyShadowsLightsByPixel is still set.
static void ToyHoldFlaresToTheirCap()
{
	if (!ToyShadowsLightsByPixel && (!ToyShadowsMode || CurrentVisionMode != VISION_MODE_NORMAL))
	{
		return;
	}

	int const cap = (int)(((long long)ONE_FIXED * ToyShadowsFlareCap) / 100);

	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK *block = ActiveBlockList[i];

		if (!ToyBlockIsFlare(block))
		{
			continue;
		}

		for (int j = 0; j < block->ObNumLights; j++)
		{
			LIGHTBLOCK *light = block->ObLights[j];

			if (light->LightBright > cap && light->LightRange > 0)
			{
				light->BrightnessOverRange = BrightnessOverRangeHeld(MUL_FIXED(cap, LightScale), light->LightRange); // held: mathline.cpp
			}
		}
	}
}

// LightIsInPlaces: whether a light is in one of a list of places.
static bool LightIsInPlaces(LIGHTBLOCK *const *places, const LIGHTBLOCK *light)
{
	for (int place = 0; place < kToyMostLights; place++)
	{
		if (places[place] == light)
		{
			return true;
		}
	}

	return false;
}

// Gives each chosen light its place on the list: the one it already has, or else a free one. placeOf and hadPositions get one answer for each
// chosen light: which place it's in, and whether it was already one of the lamps with several positions. Gives back how many places the list
// needs, which is the last one in use and every place before it, so a free place in the middle is on the list. It's filled in as a dark light.
static int GiveLightsTheirPlaces(const ToyFoundLight *chosen, int numChosen, int *placeOf, bool *hadPositions)
{
	LIGHTBLOCK *newPlaces[kToyMostLights] = { 0 };

	placesFrame++;

	for (int i = 0; i < numChosen; i++)
	{
		placeOf[i] = -1;
		hadPositions[i] = false;

		for (int place = 0; place < kToyMostLights; place++)
		{
			if (lightInPlace[place] == chosen[i].light)
			{
				placeOf[i] = place;
				hadPositions[i] = placeHasPositions[place];
				newPlaces[place] = chosen[i].light;
				break;
			}
		}
	}

	// This can't run off the end: there are as many places as lights can be chosen, and each light has one.
	int firstFree = 0;

	for (int i = 0; i < numChosen; i++)
	{
		if (placeOf[i] < 0)
		{
			while (newPlaces[firstFree])
			{
				firstFree++;
			}

			placeOf[i] = firstFree;
			newPlaces[firstFree] = chosen[i].light;

			for (int left = 0; left < kLightsLeftKept; left++)
			{
				if (lightsThatLeft[left] == chosen[i].light && placesFrame - lightsLeftFrame[left] <= (unsigned int)kBackSoonFrames)
				{
					lightsBackSoon++;
					break;
				}
			}
		}
	}

	for (int place = 0; place < kToyMostLights; place++)
	{
		if (lightInPlace[place] && !LightIsInPlaces(newPlaces, lightInPlace[place]))
		{
			lightsThatLeft[nextLightThatLeft] = lightInPlace[place];
			lightsLeftFrame[nextLightThatLeft] = placesFrame;
			nextLightThatLeft = (nextLightThatLeft + 1) % kLightsLeftKept;
		}
	}

	int placesUsed = 0;
	int placesChanged = 0;

	for (int place = 0; place < kToyMostLights; place++)
	{
		if (newPlaces[place])
		{
			placesUsed = place + 1;
		}

		if (newPlaces[place] != lightInPlace[place])
		{
			placesChanged++;
		}

		lightInPlace[place] = newPlaces[place];
		placeHasPositions[place] = false;
	}

	placesChangedLastFrame = placesChanged;
	FrameTiming_CountPlacesChanged(placesChanged);
	placesChangedSinceReport += placesChanged;

	return placesUsed;
}

// Picks the lamps drawn from several positions: the nearest few, leaving out live lights, whichever way they're lit. Those are gone too soon for the shape of a
// shadow's edge to be seen, apart from flares added per pixel, which always have positions. A lamp that has them keeps them until another is clearly nearer, the
// same way a light keeps its place. Otherwise, two lamps about as near as each other would swap as the camera moved, and both their shadows
// would jump. Each position is another stencil pass, so this can't be every lamp.
static void PickLampsForPositions(const ToyFoundLight *chosen, int numChosen, const int *placeOf, const bool *hadPositions)
{
	bool picked[kToyMostLights] = { false };

	for (int round = 0; round < ToyShadowsNearLights; round++)
	{
		int nearest = -1;
		int nearestDistance = 0;

		for (int i = 0; i < numChosen; i++)
		{
			if (picked[i] || toyChosenLights[placeOf[i] * kToyLightFloats + 7] != 0.0f)
			{
				continue;
			}

			int const distance = hadPositions[i] ? (int)(((long long)chosen[i].distance * kToyStayQuarters) / 4) : chosen[i].distance;

			if (nearest < 0 || distance < nearestDistance)
			{
				nearest = i;
				nearestDistance = distance;
			}
		}

		if (nearest < 0)
		{
			return;
		}

		picked[nearest] = true;
		placeHasPositions[placeOf[nearest]] = true;
		toyChosenLights[placeOf[nearest] * kToyLightFloats + kLightManyPositions] = 1.0f;
	}
}

// ToyShadows_WorldAxes: the world's three directions in the light list's space (defined below).
void ToyShadows_WorldAxes(float *axes);

// The marine's shoulder lamp as a real light: see shoulder_lamp.h. It belongs to nothing in the game, so the game's own lighting never hears of it, and it's only ever added per pixel. That's why it only goes on the list when lights are being added per pixel:
// anywhere else it would be a shadow with no light to take away.
static LIGHTBLOCK shoulderLampLight;
// shoulderLampIsChosen: the shoulder lamp is one of this frame's chosen lights.
static bool shoulderLampIsChosen = false;

// ToyShadows_ShoulderLampIsChosen: whether it is.
bool ToyShadows_ShoulderLampIsChosen()
{
	return shoulderLampIsChosen;
}

// ConsiderTheShoulderLamp: puts the marine's shoulder lamp on the list of found lights as a real light, placed and aimed from the eyes,
// when lights are added per pixel and the lamp can be one (shoulder_lamp.h); most is the list's room.
static void ConsiderTheShoulderLamp(ToyFoundLight *found, int *numFound, int most)
{
	// With the shadows off it is still the same real light, only without its shadow (modified 2026-12-21 for the AvP port: it was left out then, and the
	// painted spot alone drew a different, smaller lamp; the cost is that, like every light without its shadow, it reaches what a wall hides from the shoulder)
	if (!ToyShadowsLightsByPixel || !ShoulderLamp_CanBeALight() || !Player)
	{
		return;
	}

	float axes[9];
	float const *const from = ShoulderLamp_PlaceFromEyes();

	ToyShadows_WorldAxes(axes);
	memset(&shoulderLampLight, 0, sizeof(shoulderLampLight));

	// The three directions of the view, as the world has them, so that it's always at the same place beside his eyes
	shoulderLampLight.LightWorld.vx = toyCameraWorld.vx + (int)(axes[0] * from[0] + axes[1] * from[1] + axes[2] * from[2]);
	shoulderLampLight.LightWorld.vy = toyCameraWorld.vy + (int)(axes[3] * from[0] + axes[4] * from[1] + axes[5] * from[2]);
	shoulderLampLight.LightWorld.vz = toyCameraWorld.vz + (int)(axes[6] * from[0] + axes[7] * from[1] + axes[8] * from[2]);
	shoulderLampLight.LightBright = (int)(ShoulderLamp_Flicker(RenderSeam_FlickerSeconds()) * (float)ONE_FIXED);   // the wall clock, unless -renderfixedtime
	shoulderLampLight.LightRange = (int)ShoulderLamp_Range();   // LAMPRANGE (modified 2026-12-21 for the AvP port: it was kShoulderLampRange, fixed)
	shoulderLampLight.RedScale = kShoulderLampRed;
	shoulderLampLight.GreenScale = kShoulderLampGreen;
	shoulderLampLight.BlueScale = kShoulderLampBlue;

	// Given as the player's, so that it counts even this close to the camera, and so that his own body doesn't throw a shadow from it
	ToyConsiderLight(&shoulderLampLight, Player, found, numFound, most, &lightsThisFrame.steadyInReach);
}

// ---- Other marines' lamp beams: see lamp_volume.h
//
// Each frame, the lamps shown (other_lamps.h) become beams in the view's numbers, the same numbers the light list and the shadows use. While
// the level is drawn, each wall a beam could meet is kept, and d3d_render.cpp draws the beams from those at the end of the frame. A frame
// with no lamp shown keeps no walls and draws nothing, so it's drawn exactly as it was before there were beams.

// LampBeam: one shown lamp's beam this frame: where it starts, its way, its strength and which lamp it is.
struct LampBeam
{
	float from[3];
	float aim[3];
	float strength;
	int lamp;        // which of the lamps in other_lamps.h it is
};

// The most walls kept for the beams in one frame. A room seldom has this many near a lamp, and any beyond it are left out: a beam then
// goes through them.
static const int kLampBeamMostWalls = 4096;

// lampBeams: this frame's beams, numLampBeams of them.
static LampBeam lampBeams[kLampMostShown];
// numLampBeams: how many beams there are.
static int numLampBeams = 0;
// lampBeamWalls: the walls near any beam this frame, numLampBeamWalls of them, which stop the beams' rays.
static LampVolumeTriangle lampBeamWalls[kLampBeamMostWalls];
static LampVolumeTriangle lampBeamWallsNearOne[kLampBeamMostWalls];   // the kept walls near the beam being made, so its rays test only those
// numLampBeamWalls: how many walls are kept.
static int numLampBeamWalls = 0;
// lampBeamWallsLeftOut: how many walls did not fit, for the log.
static int lampBeamWallsLeftOut = 0;

// The beams only last a frame. The menus and the intro end their frames the same way a level does, without choosing any lights, so without this
// they would go on drawing the last level's beams.
void LampBeams_Forget()
{
	numLampBeams = 0;
	numLampBeamWalls = 0;
	lampBeamWallsLeftOut = 0;
	numOtherLampLights = 0;
	memset(otherLampIsALight, 0, sizeof(otherLampIsALight));
}

// Where a lamp is and which way it points, in the numbers the light list uses. False if it has no direction to point in.
static bool OtherLampInView(OtherLamp const *lamp, float *from, float *aim)
{
	// A point a metre along its aim, to turn the aim into the view's numbers the same way as the place
	float const place[3] = { (float)lamp->place.vx, (float)lamp->place.vy, (float)lamp->place.vz };
	float const ahead[3] = { place[0] + (float)lamp->aim.vx * (1000.0f / 65536.0f), place[1] + (float)lamp->aim.vy * (1000.0f / 65536.0f), place[2] + (float)lamp->aim.vz * (1000.0f / 65536.0f) };
	float placeInView[3], aheadInView[3];

	TranslatePoint(place, placeInView, toyViewMatrix);
	TranslatePoint(ahead, aheadInView, toyViewMatrix);

	// The view's numbers have up the other way round from the game's, as the light list does
	float const way[3] = { aheadInView[0] - placeInView[0], -(aheadInView[1] - placeInView[1]), aheadInView[2] - placeInView[2] };
	float const length = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);

	if (!(length > 1.0f))
	{
		return false;
	}

	from[0] = placeInView[0];
	from[1] = -placeInView[1];
	from[2] = placeInView[2];
	aim[0] = way[0] / length;
	aim[1] = way[1] / length;
	aim[2] = way[2] / length;
	return true;
}

// The shown lamps, as this frame's beams. Called as the lights are chosen, once the view's matrix is this frame's.
static void LampBeams_ForThisFrame()
{
	LampBeams_Forget();

	// Only in the normal view: the vision modes draw their own way, and a beam means nothing in them
	if (CurrentVisionMode != VISION_MODE_NORMAL)
	{
		return;
	}

	for (int i = 0; i < OtherLamps_Count() && numLampBeams < kLampMostShown; i++)
	{
		OtherLamp const *const lamp = OtherLamps_At(i);
		LampBeam &beam = lampBeams[numLampBeams];

		if (OtherLampInView(lamp, beam.from, beam.aim))
		{
			beam.strength = lamp->strength;
			beam.lamp = i;
			numLampBeams++;
		}
	}
}

// Keeps the walls of one piece of the level that this frame's beams could meet. Called as each piece is drawn, with its corners already in the
// view's numbers. Only the level's own walls: marines and other things don't cut a beam yet.
static void LampBeams_TakeWalls(DISPLAYBLOCK *dptr, SHAPEHEADER *shapePtr)
{
	if (numLampBeams == 0 || !dptr->ObMyModule || gunLayer || DrawingAReflection || ToyShadowsInMirror || (shapePtr->shapeflags & (ShapeFlag_Sprite | ShapeFlag_SpriteR)))
	{
		return;
	}

	int numitems = shapePtr->numitems;
	int **itemArrayPtr = shapePtr->items;

	while (numitems-- > 0)
	{
		POLYHEADER const *const polyPtr = (POLYHEADER *)(*itemArrayPtr++);

		if (polyPtr->PolyFlags & (iflag_notvis | iflag_transparent | iflag_light_corona))
		{
			continue;
		}

		float pts[maxpolypts * 3];
		int count = 0;
		int const *vertexNumberPtr = &polyPtr->Poly1stPt;
		bool pointsAreSafe = true;

		while (*vertexNumberPtr != kTerminationMarker && count < maxpolypts)
		{
			// this number comes from a game file, so it's checked before it's used to find a point
			int const pointNumber = *vertexNumberPtr++;

			if (pointNumber < 0 || pointNumber >= shapePtr->numpoints || pointNumber >= maxrotpts)
			{
				pointsAreSafe = false;
				break;
			}

			VECTORCH const *const point = &RotatedPts[pointNumber];

			pts[count * 3 + 0] = (float)point->vx;
			pts[count * 3 + 1] = (float)-point->vy;
			pts[count * 3 + 2] = (float)point->vz;
			count++;
		}

		// A polygon's a fan of triangles from its first corner
		for (int corner = 1; pointsAreSafe && corner + 1 < count; corner++)
		{
			LampVolumeTriangle wall;

			memcpy(wall.a, &pts[0], sizeof(wall.a));
			memcpy(wall.b, &pts[corner * 3], sizeof(wall.b));
			memcpy(wall.c, &pts[(corner + 1) * 3], sizeof(wall.c));

			bool nearABeam = false;

			for (int b = 0; b < numLampBeams && !nearABeam; b++)
			{
				nearABeam = LampVolume_MayBeHit(wall, lampBeams[b].from, lampBeams[b].aim, kLampVolumeReach * (float)(ShoulderLamp_Range() / (double)kShoulderLampRange), (float)ShoulderLamp_ConeOutside());   // LAMPCONE's edge (modified 2026-12-21 for the AvP port)
			}

			if (!nearABeam)
			{
				continue;
			}

			if (numLampBeamWalls >= kLampBeamMostWalls)
			{
				lampBeamWallsLeftOut++;
				continue;
			}

			lampBeamWalls[numLampBeamWalls++] = wall;
		}
	}
}

// LampBeams_Count: how many beams there are this frame.
int LampBeams_Count()
{
	return numLampBeams;
}

// Makes beam number which's shape, for drawing: see LampVolume_Build. Says in first which of its triangles to start from, and gives back how many
// to draw, 0 for none.
int LampBeams_Make(int which, LampVolumeVertex *vertices, unsigned short *indices, int *first)
{
	*first = 0;

	if (which < 0 || which >= numLampBeams)
	{
		return 0;
	}

	LampBeam const &beam = lampBeams[which];

	// A lamp that's a real light on this frame lights the wall for itself, and its pool would light it twice. With lights per pixel, the player can
	// also turn the beams in the air off on the rendering page. With Gouraud lights the beam is a lamp's only light, so it always shows.
	bool const air = !ToyShadowsLightsByPixel || ShoulderLamp_BeamsAreWanted();
	bool const pool = !otherLampIsALight[beam.lamp];

	if (!air && !pool)
	{
		return 0;
	}

	// As wide as the real light: LAMPCONE's cone, which a network game keeps as built (modified 2026-12-21 for the AvP port: the beam had a fixed cone of its own)
	// ... and as far as the real light reaches: kLampVolumeReach at its range as built, scaled with LAMPRANGE (added 2026-12-21, in the review)
	LampVolume_Cone const cone = { (float)ShoulderLamp_ConeOutside(), (float)ShoulderLamp_ConeInside(), kLampVolumeReach * (float)(ShoulderLamp_Range() / (double)kShoulderLampRange) };
	int const wallsNear = LampVolume_KeepNear(lampBeamWalls, numLampBeamWalls, beam.from, beam.aim, cone.reach, cone.outside, lampBeamWallsNearOne, kLampBeamMostWalls);
	int const triangles = LampVolume_Build(beam.from, beam.aim, cone, beam.strength, lampBeamWallsNearOne, wallsNear, vertices, indices);

	return LampVolume_Parts(triangles, air, pool, first);
}

// LampBeams_WallsKept: how many walls were kept for the beams.
int LampBeams_WallsKept()
{
	return numLampBeamWalls;
}

// LampBeams_WallsLeftOut: how many were left out.
int LampBeams_WallsLeftOut()
{
	return lampBeamWallsLeftOut;
}

// Puts the nearest of the shown lamps forward as real lights, with shadows. They come first, so a lamp doesn't lose its place to a lamp on
// the wall, and they leave the rest of the places to the level. Only with lights added per pixel, which is what draws them, and only with shadow volumes in this
// view: with none, nothing stops a light, and a lamp would show what's on the other side of a wall.
static void ConsiderTheOtherLamps(ToyFoundLight *found, int *numFound, int most)
{
	if (!ToyShadowsLightsByPixel || !ToyShadows_VolumesInThisView() || !ShoulderLamp_RealLightIsWanted())
	{
		return;
	}

	for (int i = 0; i < OtherLamps_Count() && numOtherLampLights < kLampMostReal; i++)
	{
		OtherLamp const *const lamp = OtherLamps_At(i);
		int const number = numOtherLampLights;
		float from[3];

		if (!lamp->body || !OtherLampInView(lamp, from, otherLampAims[number]))
		{
			continue;
		}

		LIGHTBLOCK &light = otherLampLights[number];

		memset(&light, 0, sizeof(light));
		light.LightWorld = lamp->place;

		// Each marine's lamp flickers in its own time. Together, they'd look like one light with a loose wire.
		light.LightBright = (int)(ShoulderLamp_Flicker(RenderSeam_FlickerSeconds() + (double)(lamp->owner % 64)) * lamp->strength * (float)ONE_FIXED);
		light.LightRange = (int)ShoulderLamp_Range();   // as the player's lamp, LAMPRANGE (modified 2026-12-21 for the AvP port)
		light.RedScale = kShoulderLampRed;
		light.GreenScale = kShoulderLampGreen;
		light.BlueScale = kShoulderLampBlue;

		otherLampNumbers[number] = i;
		numOtherLampLights++;

		// Given as his, so that his own body doesn't throw a shadow from it
		ToyConsiderLight(&light, lamp->body, found, numFound, most, &lightsThisFrame.steadyInReach);
	}
}

// Chooses this frame's lights. view.cpp calls this after every light has been moved, and before anything has been lit. It has to be
// before: a live light can only leave the game's lighting for a frame it hasn't been used in yet, and a muzzle flash only has that
// one frame. The camera can't move after this point, because TranslationSetup is the only thing that sets ViewMatrix, and it runs
// once, before this.
//
// The map's own lights only count if they're lamps you can see, unless SHADOWAMBIENT is on: see light_choice.h.
// Up to 20 steady lights, the ones that put the most light on what's on screen, except that flares come ahead of all of them, near or far, so that a flare in
// flight always moves its shadows: the player can have 4 going at once (pmove.cpp). Then up to 12 brief lights of their own. A live
// light past those limits simply stays in the game's lighting, so nothing vanishes. Flares stay there too, but dimmed: see
// ToyHoldFlaresToTheirCap.
void ToyShadows_ChooseLights()
{
	memcpy(samplesViewMatrix, toyViewMatrix, sizeof(samplesViewMatrix));
	memcpy(toyViewMatrix, ViewMatrix, sizeof(toyViewMatrix));
	toyCameraPlace[0] = (float)Global_VDB_Ptr->VDB_World.vx;
	toyCameraPlace[1] = (float)Global_VDB_Ptr->VDB_World.vy;
	toyCameraPlace[2] = (float)Global_VDB_Ptr->VDB_World.vz;
	toyCameraWorld = Global_VDB_Ptr->VDB_World;

	// The log prints this on every report, menus too. A room's name lives in the level's memory, which is given back when the level
	// ends, so the log keeps a copy of its own. This function only runs while a level is showing, when the name is still good.
	extern MODULE *playerPherModule;
	_snprintf(toyRoomName, sizeof(toyRoomName) - 1, "%s", (playerPherModule && playerPherModule->name) ? playerPherModule->name : "none");
	toyRoomName[sizeof(toyRoomName) - 1] = 0;
	FrameTiming_SetRoom(toyRoomName);
	levelViewRan = true;

	toyNumChosen = 0;
	toyNumLightsByPixel = 0;
	memset(&lightsThisFrame, 0, sizeof(lightsThisFrame));

	// Whether the shoulder lamp is a real light is worked out again each frame. Once true it used to stay true, and the painted lamp then stood aside for good, even in a view where no real light is drawn.
	shoulderLampIsChosen = false;

	// Other marines' lamps, whatever the view: see other_lamps.h. NormalFrameTime is the last frame's length, with 65536 for a second.
	OtherLamps_Gather((float)NormalFrameTime / 65536.0f);
	LampBeams_ForThisFrame();

	// AvPx's echo mode for the Alien (echo_sense.h): the game sees the sense mode, and the frame's sounds are the only lights
	bool const echoMode = EchoSense_IsShowing();

	if (!ToyShadowsMode || (CurrentVisionMode != VISION_MODE_NORMAL && !echoMode))
	{
		LightChoice_Forget(&lightChoiceSamples);
		ToyHoldFlaresToTheirCap();
		return;
	}

	ToyFoundLight steady[kLightChoiceMostCandidates];
	ToyFoundLight brief[kLightChoiceMostCandidates];
	int numSteady = 0;
	int numBrief = 0;
	int const mostSteady = (ToyShadowsMaxLights < kToyMostSteadyLights) ? ToyShadowsMaxLights : kToyMostSteadyLights;
	int const mostBrief = (ToyShadowsMaxBrief < kToyMostBriefLights) ? ToyShadowsMaxBrief : kToyMostBriefLights;

	// In the echo mode the sounds come as the player's own lights, so they count however close to the player they are, as the player's hiss does, and the
	// level's lights and the lamps stay out. That mode's world goes on no shadow list, so it's noted as drawn here, or the light pass would
	// take the frame for one with nothing in it.
	if (echoMode)
	{
		LIGHTBLOCK *echoes[kToyMostSteadyLights];
		int const numEchoes = EchoSense_Lights(echoes, mostSteady, toyCameraWorld.vx, toyCameraWorld.vy, toyCameraWorld.vz);

		for (int i = 0; i < numEchoes; i++)
		{
			ToyConsiderLight(echoes[i], Player, steady, &numSteady, kLightChoiceMostCandidates, &lightsThisFrame.steadyInReach);
		}

		ToyShadows_NoteWorldDrawn();
	}

	for (int i = 0; !echoMode && i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK *block = ActiveBlockList[i];
		bool const isFlare = ToyBlockIsFlare(block);

		for (int j = 0; j < block->ObNumLights; j++)
		{
			LIGHTBLOCK *light = block->ObLights[j];

			if (!isFlare && ToyLightIsBrief(light))
			{
				ToyConsiderLight(light, block, brief, &numBrief, kLightChoiceMostCandidates, &lightsThisFrame.briefInReach);
			}
			else
			{
				ToyConsiderLight(light, block, steady, &numSteady, kLightChoiceMostCandidates, &lightsThisFrame.steadyInReach);
			}
		}
	}

	for (int i = 0; !echoMode && i < NumActiveLightElements; i++)
	{
		ToyConsiderLight(&LightElementStorage[i].LightBlock, 0, brief, &numBrief, kLightChoiceMostCandidates, &lightsThisFrame.briefInReach);
	}

	if (!echoMode)
	{
		ConsiderTheShoulderLamp(steady, &numSteady, kLightChoiceMostCandidates);
		ConsiderTheOtherLamps(steady, &numSteady, kLightChoiceMostCandidates);
	}

	LightChoice_KeepTheLargest(&lightChoiceSamples);
	numSteady = KeepTheLightsThatShowMost(steady, numSteady, mostSteady, &lightsThisFrame.steadyInReach);
	numBrief = KeepTheLightsThatShowMost(brief, numBrief, mostBrief, &lightsThisFrame.briefInReach);

	lightsThisFrame.steadyChosen = numSteady;
	lightsThisFrame.briefChosen = numBrief;

	// What the coming frame draws is what the next one's lights are judged by
	LightChoice_Forget(&lightChoiceSamples);

	ToyFoundLight chosen[kToyMostLights];
	int numChosen = 0;

	for (int i = 0; i < numSteady; i++)
	{
		chosen[numChosen++] = steady[i];
	}

	for (int i = 0; i < numBrief; i++)
	{
		chosen[numChosen++] = brief[i];
	}

	int placeOf[kToyMostLights];
	bool hadPositions[kToyMostLights];

	toyNumChosen = GiveLightsTheirPlaces(chosen, numChosen, placeOf, hadPositions);

	// To start with, every place reads as a dark light with nothing in it. Its range is 1 only so that nothing can divide by 0.
	for (int place = 0; place < toyNumChosen; place++)
	{
		float *out = &toyChosenLights[place * kToyLightFloats];

		memset(out, 0, kToyLightFloats * sizeof(float));
		out[3] = 1.0f;
		out[8] = 1.0f;
		toyChosenOwners[place] = 0;
		memset(&toyChosen[place], 0, sizeof(toyChosen[place]));
	}

	for (int i = 0; i < numChosen; i++)
	{
		LIGHTBLOCK const *light = chosen[i].light;
		int const place = placeOf[i];
		float *out = &toyChosenLights[place * kToyLightFloats];
		float const source[3] = { (float)light->LightWorld.vx, (float)light->LightWorld.vy, (float)light->LightWorld.vz };
		float view[3];

		TranslatePoint(source, view, toyViewMatrix);

		float const bright = ToyFraction(light->LightBright);

		out[0] = view[0];
		out[1] = -view[1];
		out[2] = view[2];
		out[3] = (float)((light->LightRange < kToyMostRange) ? light->LightRange : kToyMostRange);
		out[4] = bright * ToyFraction(light->RedScale);
		out[5] = bright * ToyFraction(light->GreenScale);
		out[6] = bright * ToyFraction(light->BlueScale);

		// 0 for a light baked into the walls, 1 for one the game works out live, like a muzzle flash
		bool const live = !(light->LightFlags & LFlag_PreLitSource);
		out[7] = live ? 1.0f : 0.0f;
		out[8] = 1.0f;
		out[kToyLightWorld + 0] = source[0];
		out[kToyLightWorld + 1] = source[1];
		out[kToyLightWorld + 2] = source[2];

		// A live light can be brighter than 1: an explosion is 4. What matters here is what the game really adds to the wall, so a
		// live light counts at its real brightness, worked out as the game works it out (view.cpp, UpdateObjectLights).
		if (live)
		{
			// A flare left in the game's lighting is held to its cap (ToyHoldFlaresToTheirCap), so the cap is all it adds to a wall. Counting its full brightness
			// would let its shadow take more of a wall's light than it ever gave. A flare added per pixel gets numbers of its own further down.
			int const flareCap = (int)(((long long)ONE_FIXED * ToyShadowsFlareCap) / 100);
			int const reallyAdds = (chosen[i].order < 0 && light->LightBright > flareCap) ? flareCap : light->LightBright;
			float const liveBright = (float)MUL_FIXED(reallyAdds, LightScale) / 65536.0f;
			float const weight = (liveBright < 0.0f) ? 0.0f : (liveBright > 8.0f) ? 8.0f : liveBright;

			out[4] = weight * ToyFraction(light->RedScale);
			out[5] = weight * ToyFraction(light->GreenScale);
			out[6] = weight * ToyFraction(light->BlueScale);
		}

		// 2: a live light left out of the game's lighting, which the shadow pass adds per pixel
		if (ToyShadowsLightsByPixel && live)
		{
			out[7] = 2.0f;
			toyLightsByPixel[toyNumLightsByPixel++] = light;

			// Only a flare has an order below 0. A flare's brightness is its seconds left divided by 4, from 4 down to nothing over
			// 16 seconds, with a flicker on top. So it's capped: at 1.5 a flare holds steady, with no flicker, until its last 6
			// seconds, and then fades out. The cap is also what gives a flare its look: its colour is a pink, and the game only
			// makes it white by being so bright that all three colours clip. This dim red look was chosen, so don't raise it
			// to match the game.
			if (chosen[i].order < 0)
			{
				float const cap = (float)ToyShadowsFlareCap / 100.0f;
				float const flareBright = (float)light->LightBright / 65536.0f;
				float const held = (flareBright < cap) ? flareBright : cap;

				out[3] *= (float)ToyShadowsFlareReach / 100.0f;
				out[4] = held * ToyFraction(light->RedScale);
				out[5] = held * ToyFraction(light->GreenScale);
				out[6] = held * ToyFraction(light->BlueScale);
				out[8] = 0.0f;
			}

			// 2: the lamp's own look, a cone
			if (light == &shoulderLampLight)
			{
				out[8] = 2.0f;
				shoulderLampIsChosen = true;

				// Aimed where his own lamp is aimed: how far from where he's looking, across and down. The shader works out the rest.
				out[kToyLightAim] = ShoulderLamp_AimAcross();
				out[kToyLightAim + 1] = ShoulderLamp_AimDown();
			}

			int const otherLamp = OtherLampLightNumber(light);

			// Another marine's lamp has the same look, aimed its own way. The 1 says these numbers are a direction, not how far from where the player's looking.
			if (otherLamp >= 0)
			{
				out[8] = 2.0f;
				out[kToyLightAim] = otherLampAims[otherLamp][0];
				out[kToyLightAim + 1] = otherLampAims[otherLamp][1];
				out[kToyLightAim + 2] = otherLampAims[otherLamp][2];
				out[kToyLightAim + 3] = 1.0f;
				otherLampIsALight[otherLampNumbers[otherLamp]] = true;
			}
		}

		toyChosenOwners[place] = chosen[i].owner;
		toyChosen[place].distance = chosen[i].distance;
		toyChosen[place].range = light->LightRange;
		toyChosen[place].bright = light->LightBright;
		toyChosen[place].flags = light->LightFlags;
	}

	PickLampsForPositions(chosen, numChosen, placeOf, hadPositions);
	ToyHoldFlaresToTheirCap();
}

// The largest each number has reached since the game started, whichever frames they were on. This is the log's answer to how many lights there really are.
static int mostInReach = 0;
static int mostInReachFrame = 0;   // the frame it was on
static char mostInReachRoom[sizeof(toyRoomName)] = "none";   // and the room
static int mostChosen = 0;   // the most lights chosen
static int mostSteady = 0;   // the most steady ones
static int mostBrief = 0;   // the most brief ones
static int framesNoted = 0;   // how many frames were noted
static int mostPasses = 0;   // the most passes the shadow pass drew
static float mostMilliseconds = 0.0f;   // the longest the shadow pass took

// The shadow pass calls this at the end of every frame it finishes.
void ShadowLights_NoteFrame(int frame, int passes, float milliseconds)
{
	int const inReach = lightsThisFrame.steadyInReach + lightsThisFrame.briefInReach;
	int const chosen = lightsThisFrame.steadyChosen + lightsThisFrame.briefChosen;

	if (inReach > mostInReach)
	{
		mostInReach = inReach;
		mostInReachFrame = frame;
		memcpy(mostInReachRoom, toyRoomName, sizeof(mostInReachRoom));
	}

	framesNoted++;
	mostChosen = (chosen > mostChosen) ? chosen : mostChosen;
	mostSteady = (lightsThisFrame.steadyChosen > mostSteady) ? lightsThisFrame.steadyChosen : mostSteady;
	mostBrief = (lightsThisFrame.briefChosen > mostBrief) ? lightsThisFrame.briefChosen : mostBrief;
	mostPasses = (passes > mostPasses) ? passes : mostPasses;
	mostMilliseconds = (milliseconds > mostMilliseconds) ? milliseconds : mostMilliseconds;
}

// The same numbers, for a Hudson run's result. How many frames comes first, because no shadow pass having run and a shadow pass finding no lights would otherwise read the same. The room goes last, as a name it has no limit on what's in it.
void ShadowLights_ForTheResult(char *line, int size)
{
	_snprintf(line, size - 1, "shadow_light_frames=%d allowed_steady=%d allowed_brief=%d most_in_reach=%d most_steady=%d most_brief=%d most_shadow_passes=%d most_shadow_ms=%.1f most_in_reach_frame=%d most_in_reach_room=%s",
		framesNoted, ToyShadowsMaxLights, ToyShadowsMaxBrief, mostInReach, mostSteady, mostBrief, mostPasses, mostMilliseconds, mostInReachFrame, mostInReachRoom);
	line[size - 1] = 0;
}

// Two lines for each report: what the choosing did on this frame and what it cost, then the most there have been. A light with no place left is
// still in the game's own lighting, so it hasn't gone dark. It just casts no shadow.
void ShadowLights_SayCounts(int frame, int passes, float screensOfTotal, float milliseconds, float frameMilliseconds)
{
	char line[640];  // the longest numbers still fit, and a longer line would only be cut short

	_snprintf(line, sizeof(line) - 1,
		"shadow lights: frame %d: %d in reach; chosen %d steady and %d brief, of %d and %d allowed; passed over: %d steady and %d brief with no place left, %d out of view, %d at the camera, %d dark, %d lighting nothing on screen; held back: %d of the map's lights with no corona, %d of them in view (SHADOWAMBIENT %s), %d lamps with a corona in reach; %d shadow passes, the light total covered %.1f screens, %.1f ms on the processor, %.1f ms a frame",
		frame, lightsThisFrame.steadyInReach + lightsThisFrame.briefInReach, lightsThisFrame.steadyChosen, lightsThisFrame.briefChosen, ToyShadowsMaxLights, ToyShadowsMaxBrief,
		lightsThisFrame.steadyInReach - lightsThisFrame.steadyChosen, lightsThisFrame.briefInReach - lightsThisFrame.briefChosen,
		lightsThisFrame.outOfView, lightsThisFrame.atTheCamera, lightsThisFrame.dark, lightsThisFrame.lightNothing,
		lightsThisFrame.notAVisibleLamp, lightsThisFrame.notAVisibleLampInView, ShadowAmbientOn ? "ON" : "OFF", lightsThisFrame.lampsInReach,
		passes, screensOfTotal, milliseconds, frameMilliseconds);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	_snprintf(line, sizeof(line) - 1,
		"shadow lights: the most in one frame so far: %d in reach (frame %d, room %s), %d chosen, %d shadow passes, %.1f ms on the processor",
		mostInReach, mostInReachFrame, mostInReachRoom, mostChosen, mostPasses, mostMilliseconds);
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// Gives the shadow pass this frame's list, and how many are on it. lights and owners have room for kToyMostLights each.
int ToyShadows_ChosenLights(float *lights, const void **owners)
{
	memcpy(lights, toyChosenLights, sizeof(toyChosenLights));
	memcpy(owners, toyChosenOwners, sizeof(toyChosenOwners));

	return toyNumChosen;
}

// Is this light being added per pixel this frame? If so, the game's own lighting has to leave it out, or it would count twice.
bool ToyShadows_LightIsByPixel(const LIGHTBLOCK *light)
{
	for (int i = 0; i < toyNumLightsByPixel; i++)
	{
		if (toyLightsByPixel[i] == light)
		{
			return true;
		}
	}

	return false;
}

// THE LIGHTS LEFT OUT FOR THE PER-PIXEL PASSES, GIVEN BACK TO WHAT CAN BE SEEN THROUGH (pixel_lights.h). LightSourcesInRangeOfObject (view.cpp)
// leaves a light out of an object's own lighting when the light is added per pixel (ToyShadows_LightIsByPixel, above), and notes it here. A
// see-through polygon isn't in the surface pictures those passes read, so its corners get the noted lights back here. Moved 2026-12-15 for
// the AvP port from pixel_lights.cpp, which only the Direct3D 9 build has: every other renderer had empty stand-ins (render_held.cpp), so
// with the per-pixel lights on, glass and other see-through polygons lost those lights there. Unchanged otherwise.

// The lights left out of the object being lit. Each one's LocalLP has been set for that object, the same as a light that stayed in.
static LIGHTBLOCK *lightsLeftOut[kToyMostLights];
// numLightsLeftOut: how many lights lightsLeftOut holds.
static int numLightsLeftOut = 0;

// PixelLights_ForgetLeftOut: empties the list of lights left out, for a new object.
void PixelLights_ForgetLeftOut()
{
	numLightsLeftOut = 0;
}

// PixelLights_NoteLeftOut: adds a light left out of the object being lit; past kToyMostLights it is not noted.
void PixelLights_NoteLeftOut(LIGHTBLOCK *light)
{
	if (numLightsLeftOut < kToyMostLights)
	{
		lightsLeftOut[numLightsLeftOut++] = light;
	}
}

// AddUpTo255: value and more added, held at 255.
static unsigned char AddUpTo255(unsigned char value, int more)
{
	int const total = value + more;
	return (unsigned char)((total > 255) ? 255 : total);
}

// The game's own sum for one corner (kshape.cpp, VertexIntensity_Standard_Opt), for the lights left out. This adds to the corner, and not to the
// shape's list of finished corners, because a solid polygon can share this point and mustn't get these lights. A flare comes here at its
// dim cap, because ToyHoldFlaresToTheirCap has already set the number read here.
void PixelLights_LightSeeThroughCorner(RENDERVERTEX *corner, int vertexNumber)
{
	if (!numLightsLeftOut)
	{
		return;
	}

	VECTORCH const *point = Global_ShapePoints + vertexNumber;
	VECTORCH const *normal = Global_ShapeVNormals ? Global_ShapeVNormals + vertexNumber : 0;
	int red = 0, green = 0, blue = 0;
	int glowRed = 0, glowGreen = 0, glowBlue = 0;

	for (int i = 0; i < numLightsLeftOut; i++)
	{
		LIGHTBLOCK const *light = lightsLeftOut[i];

		VECTORCH toLight;
		toLight.vx = light->LocalLP.vx - point->vx;
		toLight.vy = light->LocalLP.vy - point->vy;
		toLight.vz = light->LocalLP.vz - point->vz;

		int const distance = Approximate3dMagnitude(&toLight);

		if (distance >= light->LightRange)
		{
			continue;
		}

		int amount = MUL_FIXED(light->LightRange - distance, light->BrightnessOverRange);

		if (distance > 0 && normal)
		{
			int const facing = MUL_FIXED(normal->vx, toLight.vx) + MUL_FIXED(normal->vy, toLight.vy) + MUL_FIXED(normal->vz, toLight.vz);

			amount = (facing > 0) ? (WideMulNarrowDiv(amount, facing, distance) + amount / 4) / 2 : amount / 8;
		}

		int const r = MUL_FIXED(amount, light->RedScale);
		int const g = MUL_FIXED(amount, light->GreenScale);
		int const b = MUL_FIXED(amount, light->BlueScale);

		red = LightSumHeld(red, r);
		green = LightSumHeld(green, g);
		blue = LightSumHeld(blue, b);

		if (!(light->LightFlags & LFlag_PreLitSource) && !(light->LightFlags & LFlag_NoSpecular))
		{
			glowRed = LightSumHeld(glowRed, r);
			glowGreen = LightSumHeld(glowGreen, g);
			glowBlue = LightSumHeld(glowBlue, b);
		}
	}

	corner->R = AddUpTo255(corner->R, red >> 8);
	corner->G = AddUpTo255(corner->G, green >> 8);
	corner->B = AddUpTo255(corner->B, blue >> 8);
	corner->SpecularR = AddUpTo255(corner->SpecularR, glowRed >> 10);
	corner->SpecularG = AddUpTo255(corner->SpecularG, glowGreen >> 10);
	corner->SpecularB = AddUpTo255(corner->SpecularB, glowBlue >> 10);
}

// THE WATER'S LIGHTS (added 2026-12-05 for the AvP port, a PROOF: with lighting by pixel chosen the water is lit by it, and with Gouraud
// it is drawn as before). AvPx's water can be seen through, so it isn't in the surface pictures the light passes read, and no light is baked into it as into
// a wall: lightWater.psh lights it on its own, a tile at a time, from this table (AvPxWater_DrawOnCard, d3d_render.cpp). Every light that lights the walls
// beside it counts, each the way it lights them (lightShapes.fxh's shapes): the level's own lights, baked into the walls, with the bake's shape; the game's live
// lights left in its own lighting, with its straight fade; and the lights added per pixel this frame, as they were chosen (a flare's own look, the player's lamp's
// cone). Each one's numbers are the light list's (ToyShadows_ChooseLights, above): its place in the shaders' space, from this frame's view, and its colour
// times its brightness, held as the list holds them (a range at most kToyMostRange, a live brightness from 0 to 8). Nothing here comes from a level file that
// the list doesn't already hold the same way.
namespace
{
	float const kWaterShapeBaked = 0.0f;   // lightShapes.fxh's kShapeBaked, kShapeGame, kShapeFlare and kShapeCone
	float const kWaterShapeGame = 1.0f;   // a light of the game's own kind
	float const kWaterShapeFlare = 2.0f;   // a flare
	float const kWaterShapeCone = 3.0f;   // the marine's own shoulder lamp, a cone
	int const kWaterLightsWeighed = 256;   // the most lights weighed for one tile: any past them are left out, and counted

	// WaterLightFound: a light found for a tile of the water: its place, colour and shape, and how strong it is there.
	struct WaterLightFound
	{
		float place[4];    // x y z in the shaders' space, and one over its range
		float colour[4];   // red green blue times its brightness, and its shape
		float score;       // how strong it is at the tile: its brightest colour, less as the tile is further into its reach
	};

	// How far a point in the world is from the box (its least x y z, then its most), the real distance: 0 inside it
	double WaterBoxDistance(const float world[3], const int box[6])
	{
		double sum = 0.0;

		for (int axis = 0; axis < 3; axis++)
		{
			double const below = (double)box[axis] - (double)world[axis];
			double const above = (double)world[axis] - (double)box[axis + 3];
			double const out = below > 0.0 ? below : (above > 0.0 ? above : 0.0);

			sum += out * out;
		}

		return sqrt(sum);
	}
}

// box: the tile's least x y z and most x y z in the world, where its corners can be. places and colours: four numbers a light (WaterLightFound). The strongest
// at the box go first: past mostLights the rest go without, and *leftOut says how many. lampAim: the player's own lamp's aim (LampAim, lightShapes.fxh) when its
// cone is in the table; four 0s when it isn't. Gives back how many lights are in the table
int ToyShadows_WaterLights(const int box[6], float *places, float *colours, int mostLights, int *leftOut, float *lampAim)
{
	static WaterLightFound found[kWaterLightsWeighed];   // only the drawing thread asks, once a tile
	int count = 0;
	int past = 0;

	lampAim[0] = lampAim[1] = lampAim[2] = lampAim[3] = 0.0f;

	// one light, if it reaches the box and gives any light: world, its place in the world; view, its place in the shaders' space
	auto const add = [&](const float world[3], const float view[3], float range, const float colour[3], float shape)
	{
		float const brightest = colour[0] > colour[1] ? (colour[0] > colour[2] ? colour[0] : colour[2]) : (colour[1] > colour[2] ? colour[1] : colour[2]);
		double const howFar = WaterBoxDistance(world, box);

		if (!(range > 0.0f) || !(brightest > 0.0f) || howFar >= (double)range)
		{
			return;
		}

		if (count == kWaterLightsWeighed)
		{
			past++;
			return;
		}

		WaterLightFound &light = found[count++];

		light.place[0] = view[0];
		light.place[1] = view[1];
		light.place[2] = view[2];
		light.place[3] = 1.0f / range;
		light.colour[0] = colour[0];
		light.colour[1] = colour[1];
		light.colour[2] = colour[2];
		light.colour[3] = shape;
		light.score = brightest * (float)(1.0 - howFar / (double)range);
	};

	// The lights added per pixel this frame, from the list as chosen (the others on it are in the game's lighting, and are found below as the walls get them).
	// Their places from this frame's view, as the water's corners are (water.vsh's c0)
	for (int i = 0; i < toyNumChosen && i < kToyMostLights; i++)
	{
		const float *light = &toyChosenLights[i * kToyLightFloats];

		if (light[7] != 2.0f)
		{
			continue;
		}

		float view[3];

		TranslatePoint(&light[kToyLightWorld], view, ViewMatrix);
		view[1] = -view[1];

		// a flare's own look, the player's own lamp's cone (its aim from where he looks: 0 last); another marine's lamp is lit as a live light here
		bool const ownLamp = light[8] == 2.0f && light[kToyLightAim + 3] == 0.0f;
		float const shape = light[8] == 0.0f ? kWaterShapeFlare : (ownLamp ? kWaterShapeCone : kWaterShapeGame);

		if (ownLamp)
		{
			memcpy(lampAim, &light[kToyLightAim], 4 * sizeof(float));
		}

		add(&light[kToyLightWorld], view, light[3], &light[4], shape);
	}

	// Every other light: the level's own (baked into the walls) and the live ones the game lights the walls with, as the list would hold them
	auto const gameLight = [&](const LIGHTBLOCK *light)
	{
		if (!ToyLightIsLit(light) || ToyShadows_LightIsByPixel(light))
		{
			return;
		}

		float const world[3] = { (float)light->LightWorld.vx, (float)light->LightWorld.vy, (float)light->LightWorld.vz };
		float view[3];

		TranslatePoint(world, view, ViewMatrix);
		view[1] = -view[1];

		float const range = (float)((light->LightRange < kToyMostRange) ? light->LightRange : kToyMostRange);
		bool const baked = (light->LightFlags & LFlag_PreLitSource) != 0;
		float weight = ToyFraction(light->LightBright);

		// A live light at what it really adds to a wall, as the game works it out (and a flare held to its cap: ToyHoldFlaresToTheirCap): its brightness
		// over its range times its range, held from 0 to 8
		if (!baked)
		{
			double const real = (double)light->BrightnessOverRange * (double)light->LightRange / 65536.0 / 65536.0;

			weight = real < 0.0 ? 0.0f : (real > 8.0 ? 8.0f : (float)real);
		}

		float const colour[3] = { weight * ToyFraction(light->RedScale), weight * ToyFraction(light->GreenScale), weight * ToyFraction(light->BlueScale) };

		add(world, view, range, colour, baked ? kWaterShapeBaked : kWaterShapeGame);
	};

	for (int i = 0; i < NumActiveLightElements; i++)
	{
		gameLight(&LightElementStorage[i].LightBlock);
	}

	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK const *block = ActiveBlockList[i];

		for (int j = 0; j < block->ObNumLights; j++)
		{
			gameLight(block->ObLights[j]);
		}
	}

	// The strongest first, as many as there is room for
	int const kept = count < mostLights ? count : mostLights;

	for (int k = 0; k < kept; k++)
	{
		int best = k;

		for (int j = k + 1; j < count; j++)
		{
			best = found[j].score > found[best].score ? j : best;
		}

		WaterLightFound const chosen = found[best];

		found[best] = found[k];
		found[k] = chosen;
		memcpy(&places[k * 4], chosen.place, sizeof(chosen.place));
		memcpy(&colours[k * 4], chosen.colour, sizeof(chosen.colour));
	}

	*leftOut = past + (count - kept);
	return kept;
}

// Gives the world's x, y and z directions in the space the light list uses, three numbers each. A light's positions are set out
// along these, so they stay put in the world while the camera turns. The matrix's last column is its movement, which a direction
// doesn't have, and its middle row is the height, which that space has upside down.
void ToyShadows_WorldAxes(float *axes)
{
	for (int axis = 0; axis < 3; axis++)
	{
		axes[axis * 3 + 0] = toyViewMatrix[0 + axis];
		axes[axis * 3 + 1] = -toyViewMatrix[4 + axis];
		axes[axis * 3 + 2] = toyViewMatrix[8 + axis];
	}
}

// ToyShadows_ViewMatrix: the view kept when the lights were chosen, three rows of four.
void ToyShadows_ViewMatrix(float *matrix)
{
	memcpy(matrix, toyViewMatrix, sizeof(toyViewMatrix));
}

// ToyShadows_CameraPlace: where the camera was then.
void ToyShadows_CameraPlace(float *place)
{
	memcpy(place, toyCameraPlace, sizeof(toyCameraPlace));
}

// Breaks "active" down by kind, so the count means something. Writes a line each time the total passes its record, and every
// 300 frames. "Active" is the test LightSourcesInRangeOfObject starts from: lit, and on something the game is keeping active.
void ToyShadows_NoteFrameLights(int frame)
{
	if (!ToyShadowsMode)
	{
		return;
	}

	const int kMostSpots = 256;
	VECTORCH spots[kMostSpots];
	int numSpots = 0;
	int level = 0, objects = 0, flares = 0, brief = 0, onPlayer = 0, cameraInside = 0, canReach = 0;

	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK *block = ActiveBlockList[i];

		for (int j = 0; j < block->ObNumLights; j++)
		{
			LIGHTBLOCK const *light = block->ObLights[j];

			if (!ToyLightIsLit(light))
			{
				continue;
			}

			if (block == Player)
			{
				onPlayer++;
			}
			else if (ToyBlockIsFlare(block))
			{
				flares++;
			}
			else if (ToyLightIsBrief(light))
			{
				brief++;
			}
			else if (block->ObMyModule)
			{
				level++;
			}
			else
			{
				objects++;
			}

			if (ToyDistanceToCamera(light) < light->LightRange)
			{
				cameraInside++;
			}

			if (ToyLightCanReachTheView(light, false))
			{
				canReach++;
			}

			if (numSpots < kMostSpots)
			{
				spots[numSpots++] = light->LightWorld;
			}
		}
	}

	int const total = level + objects + flares + brief + onPlayer + NumActiveLightElements;
	bool const isRecord = total > toyMostLightsInAFrame;

	if (isRecord)
	{
		toyMostLightsInAFrame = total;
	}

	if (!isRecord && (frame % 300) != 0)
	{
		return;
	}

	// two lights in exactly the same place would be one light counted twice
	int sameSpot = 0;
	for (int i = 1; i < numSpots; i++)
	{
		for (int j = 0; j < i; j++)
		{
			if (spots[i].vx == spots[j].vx && spots[i].vy == spots[j].vy && spots[i].vz == spots[j].vz)
			{
				sameSpot++;
				break;
			}
		}
	}

	// which room the player is in, so a log can be read against the level, and whether a mirror is being drawn this frame
	char const *room = toyRoomName;

	char line[300];
	_snprintf(line, sizeof(line) - 1,
		"toy-lights: frame %d%s: %d active = %d level + %d objects + %d flares + %d brief + %d elements + %d on the player; camera inside the range of %d, %d can reach the view, %d share a spot; room %s, mirror %d",
		frame, isRecord ? " (most yet)" : "", total, level, objects, flares, brief, NumActiveLightElements, onPlayer, cameraInside, canReach, sameSpot, room, MirroringActive ? 1 : 0);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	// A lit lamp that keeps its place never counts here. A light coming onto the list or leaving it does, once.
	_snprintf(line, sizeof(line) - 1, "shadow lights: %d places on the list changed owner on the last frame, %d since the last report; %d lights came back within %d frames of leaving",
		placesChangedLastFrame, placesChangedSinceReport, lightsBackSoon, kBackSoonFrames);
	line[sizeof(line) - 1] = 0;
	LogString(line);
	placesChangedSinceReport = 0;
	lightsBackSoon = 0;

	for (int i = 0; i < toyNumChosen; i++)
	{
		if (!lightInPlace[i])
		{
			continue;
		}

		_snprintf(line, sizeof(line) - 1, "toy-lights:   chosen %d: %d away, range %d, brightness %d, flags %08x", i,
			toyChosen[i].distance, toyChosen[i].range, toyChosen[i].bright, toyChosen[i].flags);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}
}

// Is this a Predator with its cloak on, or another player's? These are the two tests ShapePipeline uses to draw one as a
// shimmer. The player needs no test: their own body is never drawn, because view.cpp leaves it off the list of things on
// screen, and the cloak test ShapePipeline has for the player only covers their weapon, which is left out anyway.
static bool ToyBlockIsCloaked(const DISPLAYBLOCK *block)
{
	STRATEGYBLOCK const *owner = block->ObStrategyBlock;

	if (!owner || !owner->SBdataptr)
	{
		return false;
	}

	if (owner->I_SBtype == I_BehaviourNetGhost)
	{
		return ((NETGHOSTDATABLOCK const *)owner->SBdataptr)->CloakingEffectiveness != 0;
	}

	if (owner->I_SBtype == I_BehaviourPredator)
	{
		return ((PREDATOR_STATUS_BLOCK const *)owner->SBdataptr)->CloakingEffectiveness != 0;
	}

	return false;
}

// What may this polygon do? kind says where it came from: the level, an object or a model.
static int ToyChooseKind(const DISPLAYBLOCK *block, int kind)
{
	if (kind != kToyCasterLevel && ToyBlockIsCloaked(block))
	{
		return kToyCasterCloaked;
	}

	return kind;
}

// Keeps a copy of every solid polygon of this shape for the end of the frame, in view space, so that it can cast a shadow and
// have shadows fall on it. AddShape calls this for the level and for placed objects, and AddHierarchicalShape calls it for
// each body part of a model. kind says which of those this is.
//
// Left out:
// - The player's weapon, and whatever else is drawn with it, such as a facehugger on the player's face: they hang in front
//   of the camera.
// - Anything drawn as a reflection, because it isn't really standing there.
// - The special vision modes, which don't show shadows.
// - Sprites, because they turn to face the camera, so their shadow would turn too.
// - A block with neither a piece of the level nor an owner. Those are made up for one draw, such as the alien's teeth, which
//   are drawn while gunLayer is off. ShapePipeline reads the same two blanks as "part of the player's own view". A spear stuck
//   in a wall and the grappling hook are made the same way, so they cast nothing either.
// Which shapes can use the planes they keep. A plane is in the shape's own numbers, and all that's added here is where the object is, so the
// object has to line up with the world, and a morphing object's corners don't stay still. Anything else works its planes out from its corners.
// So does everything while the mirror cheat is on: it flips the view left to right, which makes the list the same way round as the shape
// and not a mirror image of it, so every stored arrow would point the wrong way.
static SurfacePolygon const *ToyStoredPlanes(const SHAPEHEADER *shape, const MATRIXCH &matrix, bool morphing)
{
	extern MATRIXCH IdentityMatrix;

	if (!shape->sh_surfacepolygons || morphing || MIRROR_CHEATMODE || memcmp(&matrix, &IdentityMatrix, sizeof(MATRIXCH)) != 0)
	{
		return 0;
	}

	return shape->sh_surfacepolygons;
}

// A stored plane, moved to where its object is. Four numbers, as ToyShadows_AddCaster wants them.
static void ToyPlaneInWorld(const SurfacePolygon &polygon, const VECTORCH &place, float *plane)
{
	plane[0] = polygon.nx;
	plane[1] = polygon.ny;
	plane[2] = polygon.nz;
	plane[3] = polygon.distance + polygon.nx * (float)place.vx + polygon.ny * (float)place.vy + polygon.nz * (float)place.vz;
}

// ShadowReach_StartDrawnThing: the polygons added after this belong to a new thing on the list of what is drawn (d3d_render.cpp).
void ShadowReach_StartDrawnThing(const void *owner);

// Is this block staying where it is? One with no dynamics can't move by itself. Where it is doesn't matter here: a new place is simply a new shadow.
static bool BlockIsStill(const DISPLAYBLOCK *dptr)
{
	STRATEGYBLOCK const *owner = dptr->ObStrategyBlock;

	if (!owner || !owner->DynPtr)
	{
		return true;
	}

	DYNAMICSBLOCK const *dynamics = owner->DynPtr;

	return dynamics->Position.vx == dynamics->PrevPosition.vx && dynamics->Position.vy == dynamics->PrevPosition.vy && dynamics->Position.vz == dynamics->PrevPosition.vz;
}

// The corners of one polygon of a shape standing at place, in the world's numbers, written as x y z. Gives back how many there are, or 0 if the
// polygon can't be used. These are the shape's own numbers, not the rounded ones on the light list, so a corner two polygons share is the same
// corner to the last digit, whenever each of their prisms was made, and no crack of light can open between them. A kept polygon next to one that went
// the ordinary way, because the store was full, can be up to 0.87 from it at their edge, but only until the store has been emptied and refilled.
int ToyShadows_CornersInWorld(const void *shapePointer, int polygonNumber, const int *place, float *corners, int mostCorners)
{
	SHAPEHEADER const *shape = (SHAPEHEADER const *)shapePointer;

	if (polygonNumber < 0 || polygonNumber >= shape->numitems)
	{
		return 0;
	}

	POLYHEADER const *polygon = (POLYHEADER const *)shape->items[polygonNumber];
	VECTORCH const *points = (VECTORCH const *)*shape->points;
	int const *vertexNumberPtr = &polygon->Poly1stPt;
	int count = 0;

	while (*vertexNumberPtr != kTerminationMarker)
	{
		// this number comes from a game file, so it's checked before it's used to find a point
		int const pointNumber = *vertexNumberPtr++;

		if (count == mostCorners || pointNumber < 0 || pointNumber >= shape->numpoints)
		{
			return 0;
		}

		corners[count * 3 + 0] = (float)place[0] + (float)points[pointNumber].vx;
		corners[count * 3 + 1] = (float)place[1] + (float)points[pointNumber].vy;
		corners[count * 3 + 2] = (float)place[2] + (float)points[pointNumber].vz;
		count++;
	}

	return count;
}

// ToyModuleBallOnTheList: a module's ball turned to match the camera, in the numbers of the lights and polygons (defined below).
static ShadowReachBall ToyModuleBallOnTheList(const MODULE *module);

// A wall on the fixed buffer's route has no corners on the list, because it never went through the pipeline, so this is where its shadows are collected from.
// Its prisms are made from the shape itself, for each light that wants them.
void ToyShadows_CollectStaticModule(DISPLAYBLOCK *dptr, SHAPEHEADER *shapePtr)
{
	if (!ToyShadowsMode)
	{
		return;
	}

	MODULE const *module = dptr->ObMyModule;

	// without this it would be taken for a wall out of view, and cast twice
	ToyNoteModuleCollected(module);

	if (ToyShadowsCasters & (1 << kToyCasterLevel))
	{
		if (ToyShadows_VolumesInThisView())
		{
			ShadowGroup_StartWalked(shapePtr, shapePtr->sh_surfacelistnumber, &dptr->ObWorld.vx, shapePtr->numitems, module->m_ball, ToyModuleBallOnTheList(module));
		}
		else
		{
			ToyShadows_NoteWorldDrawn();
		}
	}
}

// One polygon of a shape standing at place, as the shadow code wants it, read from the shape with nothing drawn. Gives back how many corners it has, or 0 if it
// casts no shadow: the same ones ToyShadows_Collect leaves out. plane gets its stored plane, moved to the place, as ToyShadows_AddCaster wants it.
int ToyShadows_PolygonInWorld(const void *shapePointer, int polygonNumber, const int *place, float *corners, int mostCorners, float *plane, bool *twoSided)
{
	SHAPEHEADER const *shape = (SHAPEHEADER const *)shapePointer;

	if (polygonNumber < 0 || polygonNumber >= shape->numitems || !shape->sh_surfacepolygons)
	{
		return 0;
	}

	POLYHEADER const *polygon = (POLYHEADER const *)shape->items[polygonNumber];

	if (polygon->PolyFlags & (iflag_notvis | iflag_transparent | iflag_light_corona))
	{
		return 0;
	}

	VECTORCH const world = { place[0], place[1], place[2] };

	ToyPlaneInWorld(shape->sh_surfacepolygons[polygonNumber], world, plane);
	*twoSided = (polygon->PolyFlags & iflag_no_bfc) != 0;

	return ToyShadows_CornersInWorld(shapePointer, polygonNumber, place, corners, mostCorners);
}

// ---- for the shoot tool, -shadowshoot: see shadow_shoot.cpp ----

extern int maxshapes;   // how many places mainshapelist has (avpx/engine/world/compiled_shapes.cpp)
extern fixed_t GunMuzzleSightX, GunMuzzleSightY;   // where on the screen the gun's muzzle points, 16.16 (avpx/game/hud/hud.cpp)

// ShadowShoot_ShapeNumber: a shape's number in the level's list, or -1 when it is not there.
int ShadowShoot_ShapeNumber(const void *shape)
{
	for (int i = 0; shape && i < maxshapes; i++)
	{
		if (mainshapelist[i] == shape)
		{
			return i;
		}
	}

	return -1;
}

// An Alien has no sight, and its numbers are left over from whoever had one last.
void ShadowShoot_CrosshairPixel(int *x, int *y)
{
	bool const hasSight = AvP.PlayerType != I_Alien;

	*x = hasSight ? (int)(GunMuzzleSightX >> 16) : -1;
	*y = hasSight ? (int)(GunMuzzleSightY >> 16) : -1;
}

// alsoIgnore is one more thing the ray goes straight through, as well as the player: a marine the camera is looking out from, for one.
void ShadowShoot_FindTarget(const float *direction, ShootTarget *target, const void *alsoIgnore)
{
	memset(target, 0, sizeof(*target));
	target->shapeNumber = -1;
	target->polygon = -1;
	target->moduleNumber = -1;
	target->behaviour = -1;

	if (!Player || !Global_VDB_Ptr)
	{
		return;
	}

	VECTORCH place = Global_VDB_Ptr->VDB_World;
	VECTORCH aim = { (int)(direction[0] * 65536.0f), (int)(direction[1] * 65536.0f), (int)(direction[2] * 65536.0f) };

	// The game reads these right after it asks, so nothing should need them now. They're put back anyway, so that a shot can't change the game.
	VECTORCH const keptPoint = LOS_Point, keptNormal = LOS_ObjectNormal;
	int const keptLambda = LOS_Lambda, keptPolygon = LOS_PolygonNumber;
	DISPLAYBLOCK *const keptObject = LOS_ObjectHitPtr;
	SECTION_DATA *const keptSection = LOS_HModel_Section;

	FindPolygonInLineOfSight_TwoIgnores(&aim, &place, 0, Player, (DISPLAYBLOCK *)alsoIgnore);

	DISPLAYBLOCK const *hit = LOS_ObjectHitPtr;
	SECTION_DATA const *section = LOS_HModel_Section;
	int const polygonNumber = LOS_PolygonNumber;

	if (hit)
	{
		target->distance = LOS_Lambda;
		target->point[0] = LOS_Point.vx;
		target->point[1] = LOS_Point.vy;
		target->point[2] = LOS_Point.vz;
		target->arrow[0] = (float)LOS_ObjectNormal.vx / 65536.0f;
		target->arrow[1] = (float)LOS_ObjectNormal.vy / 65536.0f;
		target->arrow[2] = (float)LOS_ObjectNormal.vz / 65536.0f;
	}

	LOS_Point = keptPoint;
	LOS_ObjectNormal = keptNormal;
	LOS_Lambda = keptLambda;
	LOS_PolygonNumber = keptPolygon;
	LOS_ObjectHitPtr = keptObject;
	LOS_HModel_Section = keptSection;

	if (!hit)
	{
		return;
	}

	// The line of sight code tests a model's part by the shape in its plan, so that's what the polygon's number means. A part can have been given another shape since, and that's the one it casts.
	SHAPEHEADER const *shape = !section ? GetShapeData(hit->ObShape) : section->sempai->Shape;
	SHAPEHEADER const *shapeItCasts = (section && section->Shape) ? section->Shape : shape;

	if (!shape || polygonNumber < 0 || polygonNumber >= shape->numitems)
	{
		return;
	}

	// A module is never turned, and its shape's numbers are the world's, moved to where it is. Anything else has its own turn as well, as the line of sight code has it.
	bool const turned = section != 0 || !hit->ObMyModule;
	VECTORCH const standsAt = section ? section->World_Offset : hit->ObWorld;
	MATRIXCH turn = section ? section->SecMat : hit->ObMat;

	POLYHEADER const *polygon = (POLYHEADER const *)shape->items[polygonNumber];
	VECTORCH const *points = (VECTORCH const *)*shape->points;
	int const *vertexNumberPtr = &polygon->Poly1stPt;

	while (*vertexNumberPtr != kTerminationMarker)
	{
		// this number comes from a game file, so it's checked before it's used to find a point
		int const pointNumber = *vertexNumberPtr++;

		if (target->numCorners == kShootMostCorners || pointNumber < 0 || pointNumber >= shape->numpoints)
		{
			target->numCorners = 0;
			break;
		}

		VECTORCH corner = points[pointNumber];

		if (turned)
		{
			RotateVector(&corner, &turn);
		}

		target->corners[target->numCorners * 3 + 0] = (float)corner.vx + (float)standsAt.vx;
		target->corners[target->numCorners * 3 + 1] = (float)corner.vy + (float)standsAt.vy;
		target->corners[target->numCorners * 3 + 2] = (float)corner.vz + (float)standsAt.vz;
		target->numCorners++;
	}

	target->found = true;
	target->shape = shapeItCasts;
	target->partWasReplaced = shapeItCasts != shape;
	target->hasSimplerVersions = section != 0 && shapeItCasts->shape_degradation_array != 0;
	target->isMorphing = hit->ObMorphCtrl != 0;
	target->shapeNumber = ShadowShoot_ShapeNumber(shape);
	target->polygon = polygonNumber;
	target->moduleNumber = hit->ObMyModule ? hit->ObMyModule->m_index : -1;
	target->behaviour = hit->ObStrategyBlock ? (int)hit->ObStrategyBlock->I_SBtype : -1;
	target->flags = polygon->PolyFlags;
	target->isPartOfAModel = section != 0;

	if (!turned && shape->sh_surfacepolygons)
	{
		target->hasPlane = true;
		ToyPlaneInWorld(shape->sh_surfacepolygons[polygonNumber], standsAt, target->plane);
	}
}

// ToyShadows_Collect: takes the lamp beams' walls from a shape (in any view), then puts its polygons on the shadow casters' list: only
// in the normal view of the real picture, not for the gun, a reflection or a sprite, and only for a kind ToyShadowsCasters lets cast. Polygons
// that are hidden, see-through or a corona are left out, and so is a polygon with a corner number outside the shape (from the file).
void ToyShadows_Collect(DISPLAYBLOCK *dptr, SHAPEHEADER *shapePtr, int kind)
{
	// The beams' walls first, in any view, before the shadows' own tests leave
	LampBeams_TakeWalls(dptr, shapePtr);

	if (!ToyShadowsMode || gunLayer || DrawingAReflection || ToyShadowsInMirror || CurrentVisionMode != VISION_MODE_NORMAL)
	{
		return;
	}

	// kind is 0, 1 or 2 here, and the switch's 1, 2 and 4 are those same numbers written as single bits
	if (!(ToyShadowsCasters & (1 << kind)))
	{
		return;
	}

	if (!dptr->ObMyModule && !dptr->ObStrategyBlock)
	{
		return;
	}

	if (shapePtr->shapeflags & (ShapeFlag_Sprite | ShapeFlag_SpriteR))
	{
		return;
	}

	// With the shadow volumes off nothing casts, so the list isn't wanted. This comes after the tests above, so that a frame counts as the same kind of frame either way.
	if (!ToyShadows_VolumesInThisView())
	{
		ToyShadows_NoteWorldDrawn();
		return;
	}

	int const whatItMayDo = ToyChooseKind(dptr, kind);
	void const *owner = ToyOwnerOf(dptr);
	int polygonsKept = 0;

	ShadowReach_StartDrawnThing(owner);

	if (dptr->ObMyModule)
	{
		ToyNoteModuleCollected(dptr->ObMyModule);
	}

	SurfacePolygon const *stored = ToyStoredPlanes(shapePtr, dptr->ObMat, dptr->ObMorphCtrl != 0);
	bool const reportDue = ShadowReportIsDue();
	int const keptGroup = (stored && (whatItMayDo == kToyCasterLevel || whatItMayDo == kToyCasterObject) && BlockIsStill(dptr) && !(dptr->ObFlags & ObFlag_ArbRot)) ? ShadowGroup_Start(shapePtr, shapePtr->sh_surfacelistnumber, &dptr->ObWorld.vx) : -1;
	CasterSource const source = { dptr->ObShape, { dptr->ObWorld.vx, dptr->ObWorld.vy, dptr->ObWorld.vz }, dptr->ObStrategyBlock ? (int)dptr->ObStrategyBlock->I_SBtype : -1,
		stored ? "stored plane" : !shapePtr->sh_surfacepolygons ? "its shape has no list" : dptr->ObMorphCtrl ? "it's morphing" : "it's turned" };
	int numitems = shapePtr->numitems;
	int **itemArrayPtr = shapePtr->items;

	while (numitems-- > 0)
	{
		int const polygonNumber = shapePtr->numitems - 1 - numitems;
		POLYHEADER *polyPtr = (POLYHEADER *)(*itemArrayPtr++);

		if (polyPtr->PolyFlags & (iflag_notvis | iflag_transparent | iflag_light_corona))
		{
			continue;
		}

		float pts[maxpolypts * 3];
		int count = 0;
		int *vertexNumberPtr = &polyPtr->Poly1stPt;
		bool pointsAreSafe = true;

		while (*vertexNumberPtr != kTerminationMarker && count < maxpolypts)
		{
			// this number comes from a game file, so it's checked before it's used to find a point
			int const pointNumber = *vertexNumberPtr++;
			if (pointNumber < 0 || pointNumber >= shapePtr->numpoints || pointNumber >= maxrotpts)
			{
				pointsAreSafe = false;
				break;
			}

			VECTORCH const *point = &RotatedPts[pointNumber];
			pts[count * 3 + 0] = (float)point->vx;
			pts[count * 3 + 1] = (float)-point->vy;
			pts[count * 3 + 2] = (float)point->vz;
			count++;
		}

		if (pointsAreSafe)
		{
			float plane[4];

			if (stored)
			{
				ToyPlaneInWorld(stored[polygonNumber], dptr->ObWorld, plane);
			}

			// PolygonWithinFrustum is the game's own test, the one it's about to make on this polygon anyway, so the report can't disagree
			// with what really happens. That's why it's only asked on a report frame.
			CasterFacts const facts = { stored ? plane : 0, (polyPtr->PolyFlags & iflag_no_bfc) != 0, reportDue && PolygonWithinFrustum(polyPtr) != 0, keptGroup, polygonNumber, &source, shapePtr };

			ToyShadows_AddCaster(pts, count, whatItMayDo, owner, facts);
			polygonsKept++;
		}
	}

	if (kind == kToyCasterModel)
	{
		ToyShadows_NoteModelPart(dptr->ObStrategyBlock, polygonsKept);
	}
}

// A wall only reaches ToyShadows_Collect if it's drawn, so a wall that leaves the screen would stop casting, and its shadow would
// vanish from what's still on screen. The code below finds those walls and adds them as casters that are never drawn.

// ToyShadows_StartUnseenModule: starts a module of walls out of view, whose cast-only polygons follow; false when there is no room (d3d_render.cpp).
bool ToyShadows_StartUnseenModule(const ShadowReachBall &ball);
// ModuleShadowCanShow: whether a module's shadow could show, from any light on the list and any of its positions (d3d_render.cpp).
bool ModuleShadowCanShow(const ShadowReachBall &ball, const float *lights, int numLights, const float *axes);

extern int ToyShadowsLampSize;   // -shadowlampsize=N: how wide a lamp's light is (d3d_render.cpp)
extern int ToyShadowsFlareSize;   // -shadowflaresize=N: how wide a flare's light is (d3d_render.cpp)

// The most polygons a frame adds here. It only matters for lights with a huge range, which can reach most of a level. If the log
// shows exactly this many out of view, the limit was reached, and some walls were left out.
static const int kToyMostOutOfView = 20000;

// Whether this module can cast while it isn't drawn. It has to be a wall that stays put. Anything with a strategy block moves, or
// can, as doors and lifts do, and its shape here wouldn't match where it really is. A morphing shape's points change too. So those
// still cast only while drawn. An infinite module is the level's outer box and has no shape of its own, a dormant one is switched
// off, and one marked not visible wouldn't be drawn when in view either.
// Is this a module that stays exactly as it is for the whole level? Nothing controls it, nothing morphs it, and it's a real part of the level.
bool ModuleNeverMoves(const MODULE *module)
{
	if (!module || !module->m_mapptr)
	{
		return false;
	}

	if ((module->m_flags & (m_flag_infinite | m_flag_dormant)) || module->m_sbptr || module->m_mapptr->MapMorphHeader)
	{
		return false;
	}

	return !(module->m_mapptr->MapFlags & ObFlag_NotVis);
}

// ToyModuleCanCastUnseen: a module can cast while it is not drawn: it never moves and gave no polygons this frame.
static bool ToyModuleCanCastUnseen(const MODULE *module)
{
	return ModuleNeverMoves(module) && !ToyModuleWasCollected(module);
}

// Whether any of the chosen lights can reach this module's ball, which it's had since the level loaded. A ball is rougher than the module's box,
// but it can only let in too many, and the prism builder tests each polygon anyway. Both are in the world's numbers, so nothing has to be turned
// to match the camera just to find out that no light's anywhere near. A light drawn from several positions reaches a little further than its
// range, by the size of the light, so that's added.
static bool ToyModuleTouchesALight(const MODULE *module, const float *lights, int numLights)
{
	float const *ball = module->m_ball;
	float const lightSize = (float)((ToyShadowsLampSize > ToyShadowsFlareSize) ? ToyShadowsLampSize : ToyShadowsFlareSize) * 0.5f;

	for (int i = 0; i < numLights; i++)
	{
		float const *light = &lights[i * kToyLightFloats];

		if (LightOnListIsDark(light))
		{
			continue;
		}

		float const dx = ball[0] - light[kToyLightWorld + 0];
		float const dy = ball[1] - light[kToyLightWorld + 1];
		float const dz = ball[2] - light[kToyLightWorld + 2];
		float const reach = ball[3] + light[3] + lightSize;

		if (dx * dx + dy * dy + dz * dz < reach * reach)
		{
			return true;
		}
	}

	return false;
}

// This module's ball, turned to match the camera, in the same numbers as the lights and polygons.
static ShadowReachBall ToyModuleBallOnTheList(const MODULE *module)
{
	float view[3];
	TranslatePoint(module->m_ball, view, toyViewMatrix);

	ShadowReachBall const ball = { view[0], -view[1], view[2], module->m_ball[3] };
	return ball;
}

// Adds this module's solid polygons as casters, and gives back how many. Its points go through a list of our own, because
// RotatedPts holds what was last drawn, and the rest of the frame may still want it. All modules line up with the world's axes,
// so a point's place in the world is only the module's place plus the point.
static int ToyCollectUnseenModule(const MODULE *module)
{
	static float viewPoints[maxrotpts * 3];

	SHAPEHEADER const *shape = GetShapeData(module->m_mapptr->MapShape);

	if (!shape || !shape->points || !shape->points[0] || !shape->items)
	{
		return 0;
	}

	if (shape->numpoints < 0 || shape->numpoints > maxrotpts || (shape->shapeflags & (ShapeFlag_Sprite | ShapeFlag_SpriteR)))
	{
		return 0;
	}

	VECTORCH const &place = module->m_mapptr->MapWorld;
	int const *point = shape->points[0];

	for (int i = 0; i < shape->numpoints; i++)
	{
		float const source[3] = { (float)place.vx + (float)point[0], (float)place.vy + (float)point[1], (float)place.vz + (float)point[2] };
		float view[3];

		TranslatePoint(source, view, toyViewMatrix);
		viewPoints[i * 3 + 0] = view[0];
		viewPoints[i * 3 + 1] = -view[1];
		viewPoints[i * 3 + 2] = view[2];
		point += 3;
	}

	extern MATRIXCH IdentityMatrix;

	SurfacePolygon const *stored = ToyStoredPlanes(shape, IdentityMatrix, false);   // a module always lines up with the world
	int const keptGroup = stored ? ShadowGroup_Start(shape, shape->sh_surfacelistnumber, &place.vx) : -1;
	int polygonsAdded = 0;
	int numitems = shape->numitems;
	int **itemArrayPtr = shape->items;

	while (numitems-- > 0)
	{
		int const polygonNumber = shape->numitems - 1 - numitems;
		POLYHEADER *polyPtr = (POLYHEADER *)(*itemArrayPtr++);

		if (polyPtr->PolyFlags & (iflag_notvis | iflag_transparent | iflag_light_corona))
		{
			continue;
		}

		float pts[maxpolypts * 3];
		int count = 0;
		int *vertexNumberPtr = &polyPtr->Poly1stPt;
		bool pointsAreSafe = true;

		while (*vertexNumberPtr != kTerminationMarker && count < maxpolypts)
		{
			// this number comes from a game file, so it's checked before it's used to find a point
			int const pointNumber = *vertexNumberPtr++;

			if (pointNumber < 0 || pointNumber >= shape->numpoints)
			{
				pointsAreSafe = false;
				break;
			}

			memcpy(&pts[count * 3], &viewPoints[pointNumber * 3], 3 * sizeof(float));
			count++;
		}

		if (pointsAreSafe)
		{
			float plane[4];

			if (stored)
			{
				ToyPlaneInWorld(stored[polygonNumber], place, plane);
			}

			// a wall has no owner, and this one isn't being drawn
			CasterFacts const facts = { stored ? plane : 0, (polyPtr->PolyFlags & iflag_no_bfc) != 0, false, keptGroup, polygonNumber, 0, shape };

			ToyShadows_AddCaster(pts, count, kToyCasterCastOnly, 0, facts);
			polygonsAdded++;
		}
	}

	return polygonsAdded;
}

// Called once a frame, after the lights are read and everything that's on screen has been collected. Only a module whose shadow can land on
// something on screen is kept, because the rest would be work for the card with nothing to show for it. Gives back how many polygons that is.
// axes holds the world's three directions on the list. polygonsLeftOut gets how many were in a light's range and left out, for the log.
int ToyShadows_CollectOutOfView(const float *lights, int numLights, const float *axes, int *polygonsLeftOut)
{
	*polygonsLeftOut = 0;

	extern SCENE Global_Scene;

	// -shadowcasters can turn the level off, and these are the level
	if (!(ToyShadowsCasters & (1 << kToyCasterLevel)) || !Global_ModulePtr)
	{
		return 0;
	}

	SCENEMODULE const *scene = Global_ModulePtr[Global_Scene];

	if (!scene || !scene->sm_marray)
	{
		return 0;
	}

	int polygonsKept = 0;

	for (int i = 0; i < ModuleArraySize && polygonsKept < kToyMostOutOfView; i++)
	{
		MODULE const *module = scene->sm_marray[i];

		if (!ToyModuleCanCastUnseen(module) || !ToyModuleTouchesALight(module, lights, numLights))
		{
			continue;
		}

		ShadowReachBall const ball = ToyModuleBallOnTheList(module);

		if (!ModuleShadowCanShow(ball, lights, numLights, axes))
		{
			SHAPEHEADER const *shape = GetShapeData(module->m_mapptr->MapShape);
			*polygonsLeftOut += shape ? shape->numitems : 0;
			continue;
		}

		if (!ToyShadows_StartUnseenModule(ball))
		{
			break;
		}

		polygonsKept += ToyCollectUnseenModule(module);
	}

	return polygonsKept;
}
