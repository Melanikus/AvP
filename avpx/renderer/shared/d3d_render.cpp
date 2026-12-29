// AvP port by Barry Duncan.
// Modified 2026-12-18 for the AvP port:
//   the second console, which was never shown, is gone: the frame's end no longer draws it, and the player's keys no longer ask for
//   an input focus that nothing set (only that console set it; the on-screen keyboard is switched off)
// Modified 2026-12-15 for the AvP port:
//   builds on Linux too: the renderer's record (d3d) and the corners' structs are render_common.h's, the D3DX maths on the main path is
//   render_math.h's (R_Vec3TransformCoord and the rest), and what talks to Direct3D 9 itself is only built with it (USE_D3D9): a
//   function that only Direct3D 9 draws is empty without it, one that needs its device or types is left out, and the frame's own
//   path (the lists filled, drawn and handed to the render seam) is the same code everywhere
// Modified 2026-12-11 for the AvP port:
//   the level editor's box for its 3D view is refused when it starts left of or above the window (R_SetEditorMainViewport): the per-pixel
//   lights divide by the box's width plus twice its left (pixel_lights.cpp SetScreenConstant); the surface pictures' emptying for a view
//   drawn after the main one is named for what it does, the whole pictures (EmptyThePictures)
// Modified 2026-12-08 for the AvP port:
//   a list drawn early keeps its walls for the shoulder lamp when the lamp could be drawn this frame, which is known before the world is
//   drawn, not when it was asked for, which comes only after (SurfacePicturesMayBeDrawnThisFrame); the report's label says its corners
//   can be above 0 only on a frame whose pictures were switched on after it began, the lamp's key turning the lamp on among them
// Modified 2026-12-07 for the AvP port:
//   the shadow pass's report counts too a list drawn early before its frame's surface pictures were due, when they are drawn at the
//   frame's end after all: its walls never reached them either. Its label says on which frames that number can truly be above 0
// Modified 2026-12-06 for the AvP port:
//   the level editor's marks under AvPx's lighting (R_SetEditorTintLook, editor_kept_marks.h): with a lit look asked, the two writers of the level's polygons keep
//   each marked polygon to the end of the frame, and DrawTheKeptMarks draws its mark after the lights and the sun (look 2: the block drawn unlit first). The
//   game never asks for a look, so nothing is kept there and its frame is drawn as before
// Modified 2026-12-06 for the AvP port:
//   the console's PULSAR takes 100 to 120 turns a minute too, as it says, by reading its number with SunSums::PulsarTurnsFromWords
//   the shadow pass's report counts the lists drawn early on a frame whose surface pictures may be drawn, and their corners that never
//   reached the pictures (SurfacePicturesMayBeDrawnThisFrame)
//   such a list puts its walls into the surface pictures before it goes, after its solid polygons and before its see-through ones, and the
//   frame's later drawings add to them (KeepTheWallsOfAnEarlyDrawing), so the sun's pass no longer takes those walls for the sky
//   the gun and the hands are lit by the sun, a first look (THE SUN ON THE GUN)
// Modified 2026-11-19 for the AvP port:
//   the level editor's world lines: up to kEditorWorldLinesMost (524288, was 4096), drawn from a vertex buffer of their own with the view and projection on the card (DrawEditorWorldLines)
// Modified 2026-11-18 for the AvP port:
//   the level editor's polygon view distance (R_SetEditorFarPlane): the projection's far plane at the editor's view distance. The game never sets it
// Modified 2026-11-17 for the AvP port:
//   the level editor's No Textures (R_SetEditorFillUntextured, RenderList.cpp): after the list is drawn, its textured polygons are drawn again as lines in one plain colour, unlit
//   (DrawTheTexturedAsPlainLines), over the lit lines and around the filled untextured polygons. The game never sets it, so nothing here runs there
//   the level editor's line for a polygon whose picture can't be had (R_SetEditorDrawPolylines, kshape.cpp) is white, as inteng draws it
// Modified 2026-11-14 for the AvP port:
//   DrawFilledOutlines, the level editor's switch to draw each solid polygon's outline over it (DrawOutlinesOverTheSolids); 0, as the
//   game always has it, changes nothing; DrawFilledOutlinesColour, their colour, white unless the editor asks for another; and
//   DrawFilledOutlinesLit, whether that colour is shown in the level's own light
// Modified 2026-11-09 for the AvP port:
//   the stars are drawn behind everything the level draws again, as in 1999, instead of in front of any cliff further than 65 metres
//   away (#176, particle_depth.h)
//   the lights' coronas are drawn before the gun, on a screen list of their own, instead of last of all with the HUD, where they showed
//   through the gun and over the HUD (#178)
// Modified 2026-11-08 for the AvP port:
//   a polygon's corners are put in the middle of the texels they name, as the 1999 Direct3D code had them, so a smoothly filtered
//   edge no longer takes colour from the texture's other edge (#148, texel_centre.h); the same for particles, which share one sheet
// Modified 2026-11-03 for the AvP port:
//   a small menu letter is skipped when the font picture is missing or empty, instead of being drawn with
//   broken picture coordinates
// Modified 2026-11-04 for the AvP port:
//   with the surface pictures, a shadow's start depends on the polygon and the light, not on where the camera is
//   a still light and a still shape keep their shadow prisms on the graphics card, and the prisms are only worked out again if something moves
//   the same for a polygon's flat surface worked out each frame
//   walls drawn from the fixed buffer cast shadows from their shapes, with nothing on the caster list
//   with -keptsnap, a kept prism is finished each frame in the shader, from the same cut corners as the walls
//   particles and coronas are written into their lists before those lists are closed, not after. Every writer now
//   stops when its list says it has no room, and rain makes room the way the level's other shapes do. A frame that
//   couldn't start draws nothing, and an overlay in two parts goes whole or not at all
//   -shadowshoot: a key sends a ray through the crosshair, and the log says every shadow prism it goes through. It needs -dev
// Modified 2026-11-05 for the AvP port:
//   a comparison of the two routes for the walls says how many pixels had a surface, and an error if none did
//   -staticcomparedrop leaves half the walls out of the new route on the frames it compares, to prove the comparison notices
//   a network game puts back whatever the command line changed about how shadows and lights are drawn
//   where the routes differ, the comparison says where, how far a colour moved, and whether two polygons tie there
//   the LIGHTING and SHADOWS console commands, with L and H as their keys under -dev. See view_switches.h. LIGHTING replaces G's FINAL WITHOUT RELIEF view
//   with Gouraud lighting, chosen live lights stay in the game's own lighting
//   the shadow volumes can be turned off on their own. Nothing is collected for casting and no prism is built or drawn, and the lights go on as they were
//   the developer keys only work in a level being played, so a letter typed into a menu can't press them
//   a frame that couldn't start forgets what it collected for shadows, so it can't reach a later frame, or a later level
//   LIGHTING has four choices: Gouraud, per pixel, normals, and relief, which draws as normals for now
//   a new player starts with all of the new drawing off, and in that state no normals are written for it. The menu can ask for a change as the commands do
//   the developer tools show what walls hide, so none of them run in a network game
//   with Relief map, the solid polygons are drawn by a shader that marches through their height pictures, with the normals and tangents attached only for that draw
//   a Hudson run can ask what lighting is really being drawn, and take a picture of a frame before it goes to the screen
//   the marine's shoulder lamp is drawn on the finished picture of the world, under the HUD, and while it's on in Gouraud the surface pictures are drawn for it. See shoulder_lamp.h
//   it goes on before the gun, because drawn over it the lamp added the colour of the wall behind the gun, and the gun looked see-through
//   the developers' view moves from G to J, which no default control set uses, because G is now the marine's shoulder lamp
//   the LAMPFOLLOW command says how long the shoulder lamp takes to catch up with the view
//   the keys for the lighting, the shadows and the developers' views can be changed on the rendering page. The first two now work for everyone, and a control with the same key wins
//   the LAMPSPOTSIZE and LAMPINTENSITY commands say how big and how strong its spot is, playing alone. A network game keeps them as built
// Modified 2026-11-11 for the AvP port:
//   the LAMPLOOK command says how the player's own lamp looks when it could be a real light: the real light, the real light with the
//   painted spot over it, or painted only. A network game keeps it as built
// Modified 2026-11-14 for the AvP port (R-LAMP-1):
//   the LAMPSTRENGTH, LAMPHALFDISTANCE, LAMPCONE, LAMPSPILL, LAMPSHOULDER and LAMPSPOTHALFDISTANCE commands change the lamp's look, playing
//   alone. A network game keeps them as built, and they're put back before the painted lamp sends any of them
//   the glint where the painted lamp lands falls away with distance as its spot does
// Modified 2026-11-06 for the AvP port:
//   the shoulder lamp is drawn before the gun, because drawn over it the lamp added the colour of the wall behind the gun, and the gun looked see-through
//   up to 20 steady and 12 brief lights can cast shadows, and each light adds itself to the light total in a pass of its own, on the part of the screen it can reach
//   a card that can't add to a float picture draws shadows without the surface pictures, and -shadownofloatblend asks for that on any card, so it can be tried
//   each report says how many lights were in reach, which were chosen, which were passed over and why, and what the shadow passes took
//   the SHADOWAMBIENT console command, which says whether the map's lights that show no corona cast shadows. See light_choice.h
//   the SHADOWEVENGAP console command switches -shadowevengap while the game runs, and the tag always says which it is
//   the polygons on their way to the screen are noted, for choosing the lights that show the most. See light_choice.h
//   a frame with no light chosen has its world turned down like any other, so the screen doesn't jump brighter when the last light leaves the list
//   the NORMAL LINES view, after NORMALS on J, stands the normals the surface pass gets up as lines in the level. See normal_lines.h
//   the painted lamp has a wet glint, worked out per pixel, where its spot lands
//   the PIXELGLOW, PIXELCURVE and PIXELLEVEL commands change how a lamp's light looks per pixel, playing alone, and the tag shows them. A network game keeps them as built
// Modified 2026-11-07 for the AvP port:
//   other marines' lamp beams are added onto the finished picture of the world, before the gun, and nothing changes in a frame with none
//   the beams are added up in a picture of their own first, so that where they cross they're hardly brighter than one

// Modified 2026-11-07 for the AvP port:
//   error messages name this file by hand, from the top of the repository, instead of with __FILE__, which put the whole folder
//   it was built in, with the name of whoever built it, into the game
//   a tester's mark has its picture taken once the frame is drawn, before it's shown (mark_key.h)
// Modified 2026-11-08 for the AvP port:
//   the ALIEN WAYS view: with -dev -alienways, each alien's way is drawn through the level, coloured floor, wall and ceiling, never in a network
//   game (#109; alien_ways_view.h)
// Modified 2026-11-09 for the AvP port:
//   the tag on the top right, which says how the shadows and the lighting are set, is off until it's asked for (F7, or -dev
//   -statuson), so it no longer covers the game and the relay's line in play; F7 says in the log each time it shows or hides it
// Modified 2026-11-09 for the AvP port:
//   a run of Hudson playing a level on foot draws the way he means to walk and where he's been as real shapes in the level, with walls
//   hiding them (only in such a run: a normal game draws none of it)
// Modified 2026-11-08 for the AvP port:
//   an animated polygon's corners are read in 16.16, as CreateTxAnimUVArray now gives them, so flowing animated textures move smoothly
//   (#97). See texture_animation.h
// Modified 2026-12-01 for the AvP port:
//   a video screen's frame goes into its texture only through FMVTexture_CopyFrame (FmvCutscenes.h), which refuses a texture any row of it wouldn't fit
#include "console.h"
#include "debug_view.h"      // the normals view (2026-11-20)
#include "OnScreenKeyboard.h"
#include "TextureManager.h"
#include "r2base.h"
#include "Fonts.h"
#include <vector>
#include <map>
#include <algorithm>
#include <climits>   // INT_MAX: AvPx water's view reach is held at it
#include "logstring.h"
#include "render_list_cap.h"   // how many triangles and line corners one list may carry on the OpenGL renderer (its 1 MB cap)
#include "input.h"
#include "iofocus.h"
#include "RenderList.h"
#include "VertexBuffer.h"
#include "FmvCutscenes.h"
#include "menu_shape.h"   // the menus' one scale on a wide screen (MenuShape_WidthShare)
#include "surface_normals.h"
#include "shoulder_lamp.h"
#include "view_settings.h"
#include "surface_pictures.h"
#include "render_gl_surface_pictures.h"   // the surface pictures on OpenGL (any renderer but Direct3D 9: render_gl_surface_pictures.cpp, and its answers for a game with no screen in render_null_headless.cpp)
#ifndef USE_D3D9
#include "render_gl_passes.h"   // the shaders' registers, set by number (the relief drawing of the solids)
#endif
#include "shadow_gap.h"
#include "static_scene.h"
#include "shadow_shoot.h"
#include "shadow_shoot_sums.h"
#define UseLocalAssert FALSE
#include "ourasert.h"
#include <assert.h>
#include "menus.h"
#include "user_profile.h"
#include "menu_gfx.hpp"
#include "io.h"
#include "pheromone.h"
#include "tables.h"
#include "particle.h"
#include "avpx_data.h"   // AvPx's own water surfaces, from the level's AVPXDATA (2026-11-29)
#include "avpx_water_card.h"   // the sums AvPx's water on the card makes on the processor, tried by avpx_water_card_test (2026-11-29)
#include "avpx_list_room.h"    // the room AvPx's rain and waterfalls leave the rest of the frame, tried by render_list_test (2026-11-30)
#include "avpx_rain_roofs.h"   // where AvPx's rain can fall in each ticked module, a roof map made at the level's start (2026-11-29, a proof)
#include "avpx_rain_doors.h"   // how shut each of the level's doors is, for the rain (2026-11-30)
#include "avpx_rain_world.h"   // where one of AvPx's rain drops stops in the world, tried by avpx_rain_world_test (2026-11-30)
#include "avpx_water_stream.h" // the water's per-corner stream, its buffers made here on the card (added 2026-12-05 for the AvP port)
#include "avpx_weather_buildup.h"   // the build-up maps and the edges the water runs over, for the drips (the rain and snow proof of concept)
#include "hud_texel.h"   // the HUD's unfiltered pictures read half a step off their texels' edges (2026-12-29)
#include "avpx_weather_ask.h"   // what the run asked of the weather: rain or snow on every module (the rain and snow proof of concept, 2026-12-22)
#include "card_material.h"      // kAvPxWaterSkyLight: the sky's light on the water, which the rain takes too
#include "avpx_rain_card.h"   // the rain's corners and the sink they are written into, for every renderer (added 2026-12-15 for the AvP port)
#include "avpx_fall_card.h"   // a waterfall sheet's numbers, handed to whichever renderer draws it (added 2026-12-15 for the AvP port)
#include "avpx_water_draw.h"  // a water surface's and tile's numbers, handed to whichever renderer draws them (added 2026-12-15 for the AvP port)
#include "platform_time.h"    // Platform_Ticks, for the rain's log lines on any system (added 2026-12-15 for the AvP port)
#include "editor_kept_marks.h" // the level editor's marks kept to the end of the frame under AvPx's lighting, tried by render_list_test (added 2026-12-06 for the AvP port)
#include "kshape.h"
#include "3dc.h"
#include "inline.h"
#include "gamedef.h"
#include "dxlog.h"
#include "d3d_hud.h"
#include "hud_layout.h"
#define HAVE_VISION_H 1
#include "lighting.h"
#include "showcmds.h"
#include "frustum.h"
#include "texel_centre.h"
#include "particle_depth.h"
#include "render_common.h"   // the corners' structs and the renderer's record, d3d, on every system (added 2026-12-15 for the AvP port)
#include "ShaderManager.h"   // the shaders (EffectManager, kNullEffectID), which d3_func.h brought in before
#include "VertexDeclaration.h"
#include "IndexBuffer.h"
#ifdef USE_D3D9
#include "d3_func.h"   // the Direct3D 9 renderer itself (Modified 2026-12-15 for the AvP port: it came in through d3d_render.h before)
#endif
#include "d3d_render.h"
#include "pixel_lights.h"
#include "sun_light.h"
#include "star_globe.h"    // StarGlobe_Draw: the level editor's views of a level with no star system (D3D_DrawBackdrop)
#include "star_system.h"   // StarSystem::GlobeSeedOf
#include "pixel_look.h"
#include "light_reach.h"
#include "shadow_reach.h"
#include "shadow_marks.h"   // the shadow pass's drawing with any renderer other than Direct3D 9 (added 2026-12-15 for the AvP port)
#include "platform_time.h"  // Platform_Ticks: how long that drawing takes, on every system (added 2026-12-15 for the AvP port)
#include "frame_timing.h"
#include "shadow_debug.h"
#include "mark_key.h"
#include "shadow_tuning.h"
#include "texture_relief.h"
#include "view_switches.h"
#include "hudson.h"
#include "light_choice.h"

// The commit this was built from, for the tag on the screen. The build script writes this file, and it isn't in the repository.
#if __has_include("build_commit.h")
#include "build_commit.h"
#else
#define AVP_BUILD_COMMIT "not known"
#endif
#include "static_frame.h"
#include "hudson_vision.h"
#include "hudson_play.h"
#include "hudson_play_ribbon.h"
#include "underwater_view.h"   // the look under AvPx's water, over the gun and under the HUD (added 2026-12-05 for the AvP port)
#include "surface_static.h"
#include "static_level.h"
#include "normal_lines.h"
#include "snow_tint.h"   // the view key's WATER/SNOW PASSES place: the snow's layers each in a colour of their own
#include "snow_cover.h"   // its WATER/SNOW CUT place: the cover by the cut; and the console's WALLPATTERN
#include "height_fog.h"   // the console's HEIGHTFOG, and the fog's pass after the snow (height_fog_draw.cpp)
#include "snow_passes.h"  // the drips' pass, which can be left out for a look (-rendersnowoff=drips)
#include "avpx_snow_balls.h"   // the console's SNOWBALLS: the snow's edge drawn without its balls
#include "alien_ways.h"
#include "alien_ways_view.h"
#include "shadow_volumes.h"
#include "shadow_volumes_card.h"
#include "bh_types.h"
#include "lamp_volume.h"
#include "render_seam.h"   // RenderSeam_FlickerSeconds
#include "echo_sense.h"    // the Alien's echo mode (echo_sense.h)
#include "editor_sky_map.h"   // the level editor's Sky Map as a little model of the star system (EditorSkyMap_Draw)
#include "render_tripwire.h"   // Headless: a run with no screen asks no card (added 2026-12-03 for the AvP port)
#include "render_effects.h"    // Hudson's ribbon and the lamp beams with any renderer but Direct3D 9 (added 2026-12-15 for the AvP port)
#ifndef USE_D3D9
#include "render_gl_targets.h"     // GLTargetId: the frame's pictures that are drawn into (added 2026-12-15 for the AvP port)
#include "render_screen_passes.h"  // the whole-screen passes and their pictures, with any renderer but Direct3D 9
#include "light_passes.h"          // the wet glint where the shoulder lamp lands
#include "sun_pictures.h"          // the sun's two pictures as the whole-screen passes read them, with any renderer but Direct3D 9 (added 2026-12-15)
#endif

// This file's name in the error log, written by hand. __FILE__ would give the whole folder it was built in (C:\Users\<name>\...),
// and that would go into the game for anyone to read. tools/check-package-imports.ps1 refuses a package that names any such folder.
static const char kThisFile[] = "avpx/renderer/shared/d3d_render.cpp";

// frustumCull: no code reads it now.
bool frustumCull = false;
// gunLayer: the gun's and the hands' polygons are being drawn now (they go on weaponList).
bool gunLayer = false;
// THE SUN ON THE GUN (added 2026-12-06 for the AvP port; a first look): set when a polygon of the gun goes on weaponList on a frame the sun
// lights the gun, so the list is drawn with lightGunSun.psh, which reads the corners' facing; cleared with the list
static bool gunListFacesTheSun = false;

#define FMV_ON 0
#define FMV_SIZE 128

// FMVTextureHandle, NoiseTextureHandle: no code reads them now.
AVPTEXTURE FMVTextureHandle[4];
AVPTEXTURE NoiseTextureHandle;   // see FMVTextureHandle

// WaterXOrigin, WaterZOrigin: the corner of the stock water's mesh in the world, set where each level's water is drawn.
int WaterXOrigin;
int WaterZOrigin;   // see WaterXOrigin
// WaterUScale, WaterVScale: how fast the water's picture repeats across the mesh.
float WaterUScale;
float WaterVScale;   // see WaterUScale

// MeshZScale, MeshXScale: the size of one square of the water's or the waterfall's mesh, set for each level's water.
int MeshZScale;
int MeshXScale;   // see MeshZScale
// WaterFallBase: the height at which the waterfall's spray stops (particle.cpp reads it).
int WaterFallBase;

// MeshWorldVertex: where each of the water mesh's 256 corners reads the water's picture, from its place in the world, waved by its
// ripple.
VECTORCH MeshWorldVertex[256];
// MeshVertexColour: each corner's colour by the vision mode, and how see-through it is, less where a ripple lifts it.
uint32_t MeshVertexColour[256];

// WireFrameMode: the console's WIREFRAMEMODE: 0 off, 1 the level, 2 the objects, 3 everything drawn as lines.
int WireFrameMode;

// The level editor's Filled polyline switch (AVP_OpenInteng's View menu). At 0, the game's own way, each polygon is drawn once. At 1,
// each solid polygon's outline is drawn over it as well (DrawOutlinesOverTheSolids), so the person making a level sees every polygon's
// edges on the filled level. Only the editor sets it: the game never does, and nothing saves it or reads it from a file, the console or
// another player.
int DrawFilledOutlines = 0;

// The outlines' one colour, 0xRRGGBB (red in the high byte, blue in the low one): white, unless the level editor asks for another (its
// unlit wireframe is green). Only the editor sets it, like DrawFilledOutlines. Only the low 24 bits are read, so any number at all is a
// colour, and the outlines are always fully opaque. (Modified 2026-11-14 for the AvP port: the colour can be chosen.)
int DrawFilledOutlinesColour = 0xFFFFFF;

// Whether the outlines' colour is shown in the level's own light (1: the colour times each corner's light, the editor's lit green
// wireframe) or as it is (0, the default: one hard colour everywhere). Only the editor sets it; anything but 0 counts as 1.
int DrawFilledOutlinesLit = 0;

// How far toward the camera the outlines are pulled (D3DRS_DEPTHBIAS), so they win the depth test against the faces they lie on. The default is what the outlines always had;
// only the editor changes it, for the hidden-line look, where a faint fight with the black faces shows as a dashed edge.
float DrawFilledOutlinesDepthBias = -0.00001f;

// FMVParticleColour: the colour of the flames over the screen while the player burns (D3D_PlayerOnFireOverlay), set by the vision
// mode (vision.cpp).
uint32_t FMVParticleColour;

// kNumMeshVerts: the water mesh's corners: 16 by 16.
const int kNumMeshVerts = 256;
const uint32_t kNumMeshIndices = 15 * 15 * 6;   // the mesh's 15 x 15 squares, two triangles each (D3D_DrawMoltenMetalMesh_Unclipped): 1,350
// MeshVertex: the water mesh's corners: placed and rippled in the world, then turned into the view.
VECTORCH MeshVertex[kNumMeshVerts];

extern void DrawParticles();   // defined below
extern void DrawCoronas();   // defined below
extern bool IsDemoVersion();   // avpx/game/main/game.cpp: whether this is the demo

// NumberOfLandscapePolygons: view.cpp adds to it; no code reads it now.
int NumberOfLandscapePolygons;

// set to 'null' texture initially
texID_t currentWaterTexture = NO_TEXTURE;

// THE FARTHEST THE CAMERA DRAWS: 8 km (changed 2026-12-21 for the AvP port; it was 1 km since the Direct3D 9 port, before 2021). The card cuts a corner by its
// depth along the line of sight, so at 1 km a level's far scenery vanished looking straight at it and came back looking 25 degrees away: Colony's atmosphere
// processor is 1.09 to 1.14 km from ENT-03 (proplant, proctop, corona). Of the stock levels Breakout spreads 2.6 km, Colony 1.2 km and Stat101 1.03 km
// (their objects' places, shapes not counted). The near plane sets the depth picture's precision, so it is the same as before to the millimetre up to 1 km.
// render_start.cpp sets the same number at start; the stars sit at 90% of it (particle_depth.h).
const float zNear = 64.0f;
const float zFar  = 8000000.0f;

// extern variables
#ifdef USE_D3D9
extern D3DINFO    d3d;   // the renderer's record (d3_func.cpp)
#else
// Without Direct3D 9 the renderer's record lives here, in the file that draws with it (render_common.h; added 2026-12-15 for the AvP port)
RenderCommon d3d;
#endif
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;   // the screen's size
extern VIEWDESCRIPTORBLOCK* Global_VDB_Ptr;   // the view being drawn (view.cpp)
extern float CameraZoomScale;   // the zoom (kshape.cpp)
extern float p, o;   // the projection's stretch up and across (kshape.cpp)
extern DISPLAYBLOCK *Player;   // the player's object
extern DISPLAYBLOCK *ActiveBlockList[];   // the objects in play
extern DISPLAYBLOCK *OnScreenBlockList[];   // the objects on screen this frame
extern int HUDScaleFactor;   // the HUD's scale (d3d_hud.cpp)
extern int NumOnScreenBlocks;   // how many are on screen
extern char LevelName[];   // the level's name
extern int NumActiveBlocks;   // how many objects are in play
extern unsigned char GammaValues[256];   // the brightness table each corner's colour goes through
extern int GlobalAmbience;   // the level's ambient light
extern char CloakedPredatorIsMoving;   // named only: no code reads or sets it

// extern functions
extern void BuildFrustum();
extern BOOL LevelHasStars;   // the level has a starfield (projload.cpp)
extern void HandleRainShaft(MODULE *modulePtr, int bottomY, int topY, int numberOfRaindrops);   // particle.cpp: rain down one shaft
extern void RenderMirrorSurface(void);   // kshape.cpp: dirt on the smaller mirror
extern void RenderMirrorSurface2(void);   // kshape.cpp: dirt on the larger mirror
extern void RenderParticlesInMirror(void);   // particle.cpp: the particles' reflections
extern void CheckForObjectsInWater(int minX, int maxX, int minZ, int maxZ, int averageY);   // particle.cpp: the rings where things touch the water
extern void HandleRain(int numberOfRaindrops);   // particle.cpp: the rain round the player
extern void RenderSky(void);   // kshape.cpp: the level's clouds
extern void RenderStarfield(void);   // kshape.cpp: the stars
extern void ScanImagesForFMVs();   // FmvCutscenes.cpp: finds the level's pictures that show films
extern bool CheckPointIsInFrustum(R_VECTOR3 *point);   // whether a point is inside the frustum
extern bool CreateVolatileResources();   // d3_func.cpp: makes again what lives on the card alone
extern bool ReleaseVolatileResources();   // d3_func.cpp: lets go of it, before a reset
void ColourFillBackBuffer(int FillColour);   // clears the back buffer to one colour (d3_func.cpp)

int LightIntensityAtPoint(VECTORCH *pointPtr);   // kshape.cpp: the light that reaches a point
// currentCameraZoomScale: no code reads it now.
static float currentCameraZoomScale = 1.0f;

// mainVertex, mainIndex: the main list's corners and corner numbers, while its buffers are open (LockExecuteBuffer).
D3DLVERTEX *mainVertex = NULL;
uint16_t *mainIndex = NULL;   // see mainVertex

// orthoVertex, orthoIndex: the screen list's (the HUD's and the coronas').
ORTHOVERTEX *orthoVertex = NULL;
uint16_t *orthoIndex = NULL;   // see orthoVertex

// particleVertex, particleIndex: the particles' list's.
PARTICLEVERTEX *particleVertex = NULL;
uint16_t *particleIndex = NULL;   // see particleVertex

// decalVertex, decalIndex: the decals' list's.
DECAL_VERTEX *decalVertex = NULL;
uint16_t *decalIndex = NULL;   // see decalVertex

// pVb: the next free corner of the particles' buffer this frame.
static uint32_t pVb = 0;
// vb: the next free corner of the main buffer (the level's, the objects' and the gun's).
static uint32_t vb = 0;
// decalVb: the next free corner of the decals' buffer.
static uint32_t decalVb = 0;
// orthoVBOffset: the next free corner of the screen list's buffer.
static uint32_t orthoVBOffset = 0;
// NumberOfRenderedTriangles: no code reads it now.
static uint32_t NumberOfRenderedTriangles = 0;

// particleList: the particles.
RenderList *particleList = 0;
// mainList: the level and the objects.
RenderList *mainList  = 0;
// orthoList: the HUD and the rest of what is drawn on the screen itself, drawn after the gun.
RenderList *orthoList = 0;
// decalList: the decals.
RenderList *decalList  = 0;
// weaponList: the gun and the hands, drawn after the world (they share the main list's buffers).
RenderList *weaponList = 0;

// The lights' coronas, on a screen list of their own. It shares the screen list's buffers, but it's drawn before the gun, where orthoList,
// the HUD's, is drawn after it (#178: see ExecuteBuffer)
static RenderList *coronaList = 0;

static HRESULT LastError; // remove me eventually (when no more D3D calls exist in this file)

// set our std::vectors capacity allowing us to use them as regular arrays
void RenderListInit()
{
	mainList     = new RenderList("mainList",     400, &d3d.mainVB,  &d3d.mainIB,  &d3d.mainDecl);
	orthoList    = new RenderList("orthoList",    50,  &d3d.orthoVB, &d3d.orthoIB, &d3d.orthoDecl);
	coronaList   = new RenderList("coronaList",   50,  &d3d.orthoVB, &d3d.orthoIB, &d3d.orthoDecl);
	particleList = new RenderList("particleList", 200, &d3d.particleVB, &d3d.particleIB, &d3d.particleDecl);
	decalList    = new RenderList("decalList",    200, &d3d.decalVB, &d3d.decalIB, &d3d.decalDecl);
	weaponList   = new RenderList("weaponList",   80,  &d3d.mainVB,  &d3d.mainIB,  &d3d.mainDecl);
}

// RenderListDeInit: lets every list go.
void RenderListDeInit()
{
	delete particleList;
	particleList = 0;

	delete mainList;
	mainList = 0;

	delete orthoList;
	orthoList = 0;

	delete coronaList;
	coronaList = 0;

	delete decalList;
	decalList = 0;

	delete weaponList;
	weaponList = 0;
}

// renderParticle: a particle and its four corners, kept to be drawn with the others of its kind.
struct renderParticle
{
	PARTICLE		particle;
	PARTICLEVERTEX	vertices[4];
};

// particle buckets
std::vector<std::vector<renderParticle> > particleBucket;
// pbInit: particleBucket has its places (AddParticle).
bool pbInit = false;

// renderCorona: a light's glow kept to be drawn: the particle, its point in the view, its corners and how it is see-through.
struct renderCorona
{
	PARTICLE		particle;
	VECTORCHF		coronaPoint;
	uint32_t		numVerts;
	int				translucency;

	// Sorts the glows by how they are see-through, so each kind is drawn together.
	inline bool operator<(const renderCorona& rhs) const {return translucency < rhs.translucency;}
};

// particleArray: no code reads it now.
std::vector<renderParticle> particleArray;
// coronaArray: this frame's glows (AddCorona), drawn by DrawCoronas.
std::vector<renderCorona>   coronaArray;

// temp
inline float FMV_WPos2DC(int32_t pos)
{
	return (float(pos / (float)640) * 2) - 1;
}
// FMV_HPos2DC: a place down a screen 480 high as -1 to 1 (FMV_WPos2DC above does the same across one 640 wide).
inline float FMV_HPos2DC(int32_t pos)
{
	return (float(pos / (float)480) * 2) - 1;
}

// True only while the menus' starfield is drawn (menus.cpp, DrawMainMenusBackdrop), which keeps the screen's whole width while everything
// else of the menus keeps its true shape (menu_shape.h says why: chosen 2026-11-10). Each quad's place is worked out as it's
// drawn (DrawQuad), so this only has to be true around that one draw. Added 2026-11-10 for the AvP port.
bool MenuBackdropFullWidth = false;

// How much of the screen's width the menus' grid takes (menu_shape.h): the 4:3 part in the middle of a wider screen, so the grid has one
// scale both ways; the whole of a 4:3 or narrower one, as always. Films are drawn by FMV_WPos2DC, above, and keep the whole width, as does
// the starfield (MenuBackdropFullWidth). Added 2026-11-10 for the AvP port.
static float MenuWidthShare(void)
{
	return MenuShape_WidthShare(ScreenDescriptorBlock.SDB_Width, ScreenDescriptorBlock.SDB_Height, MenuBackdropFullWidth);
}

// True only while R_DrawScreenToChain fills a swap chain of its own, such as the map editor's panels. That screen is laid out in its own
// pixels whatever the game's menus are doing, so WPos2DC and HPos2DC below read each place as one of its pixels, as they do while a level
// is running. Without it, outside a running level, they read a place as a point on the menus' 640 by 480 grid stretched over the whole
// chain: on one 1024 wide, everything the editor's panels drew came out 1.6 times as far from the corner as it was placed, so a click on
// the right of its first menu's title opened the second (seen 2026-11-14). Added 2026-11-14 for the AvP port.
static bool drawingToChain = false;

// R-DRAW-CHAIN-1 D4 (renderer.h): the editor adds its panels to the game's own frame, so it asks for places in pixels for as long as it does
// (drawingToChain above says what that changes). Added 2026-11-15 for the AvP port.
void R_SetScreenPlacesInPixels(bool inPixels)
{
	drawingToChain = inPixels;
}

// convert a width pixel range value (eg 0-640) to device coordinate (eg -1.0 to 1.0)
inline float WPos2DC(int32_t pos)
{
//	if (mainMenu) {
	if (!drawingToChain && (GetAvPMenuState() != MENUSSTATE_STARTGAME)) {
		return ((float(pos / (float)640) * 2) - 1) * MenuWidthShare();
	}
	else {
		return (float(pos / (float)ScreenDescriptorBlock.SDB_Width) * 2) - 1;
	}
}

// convert a width pixel range value (eg 0-480) to device coordinate (eg -1.0 to 1.0)
inline float HPos2DC(int32_t pos)
{
//	if (mainMenu) {
	if (!drawingToChain && (GetAvPMenuState() != MENUSSTATE_STARTGAME)) {
		return (float(pos / (float)480) * 2) - 1;
	}
	else {
		return (float(pos / (float)ScreenDescriptorBlock.SDB_Height)* 2) - 1;
	}
}

// staticDecalsTest: nothing sets it, and its one reader is under #if 0.
bool staticDecalsTest = false;

// lock our dynamic vertex and index buffers, and reset counters and array indexes used to keep 
// track of the number of verts and indices in those buffers. Function could be renamed as 
// we no longer use an execute buffer
// A frame the lamp was switched on during hasn't written its normals, so its surface pictures would come out of whatever was left in the list
static bool surfaceNormalsWereWrittenThisFrame = false;

// What's on the game's list, for the NORMAL LINES view: see NoteCornersForNormalLines. J turns it on, which takes -dev, and a network game turns it off. Three numbers for each corner.
int NormalLinesOn = 0;

// WHICH OF THE SNOW'S AND THE WATER'S PLACES THE VIEW IS ON, by the game's own numbers (view_switches.h ViewPlace_SnowNumber): 0 none; 1 WATER/SNOW PASSES, the snow's
// developer tint on (snow_tint.h); 5 WATER/SNOW ALPHA TEST; 7 WATER MOTION; 8 WATER MOTION CHEVRONS; 9 WATER MOTION ON THE PICTURE; 2 WATER/SNOW CUT. The dev views' key sets it, which takes -dev, and
// a game anyone else can be in turns it off. What each place found when the view came to it is kept below, to put back when the view leaves it (View_GoToPlace).
static int SnowPassesViewOn = 0;
// (5: the snow's colour test view (snow_tint.h AvPxSnowAlphaTest_On), the level shaded red by its distance and every snow pass blue; whether it was on, and its launch timer, before it, to put back)
static bool SnowAlphaTestAtStart = false;
static long SnowAlphaSecondsAtStart = 0;
// (7, only when the card's material is water: the same colour view with the water as its motion map (card_material.h kAvPxCardViewMotion); the card's view as it
// was before it, to put back. 8: the motion map with a chevron in each cell whose water runs (kAvPxCardViewChevrons); 9: those two laid over the water in the
// real picture, the colour view off (kAvPxCardViewOnPicture); the same view to put back for all three)
static int CardViewAtStart = 0;

// The snow's colour test view leaves out the fog, the flakes, the particles, the gun and the HUD and paints the level by its distance: a view the other players do not have, so in a game anyone else
// can be in it is off whatever the launch said (-rendersnowalphatest, or J's place, which such a game cannot reach anyway: DevKeysCanAct). Asked where it is used as well as where the developer tools
// are put back, so a card with no stencil, which leaves ToyShadows_Draw before that, still has it off. Says so once, when it turns it off
extern bool Net_NobodyElseCanBeHere();   // networking.h: single player, or a skirmish with no socket open and nobody else in its list (net_alone.h)

static void KeepTheSnowColourViewOutOfNetworkGames()
{
	if (!Net_NobodyElseCanBeHere() && AvPxSnowAlphaTest_On())
	{
		AvPxSnowAlphaTest_On() = false;
		AvPxSnowAlphaTest_Seconds() = 0;
		SnowAlphaTestAtStart = false;   // (J's place, if it was held, puts back nothing)
		SnowAlphaSecondsAtStart = 0;
		LogString("snow alpha test: this is a network game, so it's off");
	}
}
// (2: the cover by the cut; what the cover was before it, to put it back)
static bool SnowCoverAtStart = false;

static int SkyLook_Colour();   // the backdrop's fill (below, with the sky's look): the height fog's colour starts from it

// NormalLinesPolygon: one polygon noted for the NORMAL LINES view: where its corners are in the game's list and in normalLinesCorners,
// and what it was drawn as.
struct NormalLinesPolygon
{
	uint32_t firstVertex;   // its first corner's place in the game's list of vertices, and so in the list of normals
	uint32_t corners;
	uint32_t firstCorner;   // and in normalLinesCorners
	int shapeNumber;        // what it was drawn as, for the log: see normal_lines.h
	int behaviour;
	bool hasPolygonList;
};

// kNormalLinesMostPolygons, kNormalLinesMostCorners: the most noted in one frame; the rest are counted in normalLinesNotNoted.
static const size_t kNormalLinesMostPolygons = 16384;
static const size_t kNormalLinesMostCorners = 65536;   // see kNormalLinesMostPolygons
static std::vector<NormalLinesPolygon> normalLinesPolygons;   // this frame's noted polygons
static std::vector<float> normalLinesCorners;   // their corners, three numbers each
static int normalLinesNotNoted = 0;   // how many polygons did not fit
static void DrawNormalLines();   // the NORMAL LINES view (below)
static void DrawAlienWays();   // the aliens' ways, -dev -alienwaysview (below)
struct EditorLineSlot;
static void DrawEditorWorldLines(EditorLineSlot &slot);   // the level editor's lines of one slot (below)
static void DrawEditorWorldTriangles();   // the level editor's filled triangles (below)
static std::vector<EditorWorldTriangle> editorWorldTriangles;   // R_SetEditorWorldTriangles: the level editor's filled flat triangles in the 3D view (empty in the game)
static std::vector<EditorWorldTriangle> editorWorldTrianglesLater;   // added 2026-12-08 for the AvP port, for the level editor's ground inset: R_SetEditorWorldTrianglesSlot(1, ...), for a view drawn after the main one
static void DrawEditorTrianglesOf(const std::vector<EditorWorldTriangle> &triangles, bool countGroups);   // one list of them (below)
// THE LEVEL EDITOR'S LINES, ONE LIST A VIEW (2026-11-21, for the live plot: the modules update on the map as they are built, and the little picture
// shows progress as volumes are placed on it). Slot 0 is R_SetEditorWorldLines' own list, as before; slot 1 is a second list for a view drawn after the main view
// (the plot's inset). Each slot keeps its own copy on the card, so one slot's lines changing never sends the other's again. A drawing gives lines only to the slot asked for:
// the frame's last drawing to editorFinalLinesSlot's (0, as before, until the editor says otherwise), an R_EditorFlushWorldWithLines drawing to its own, and the game's own
// early drawings (a list full in the middle of a frame) to none. Empty in the game: the game never sets lines.
static const int kEditorLineSlots = 2;
// EditorLineSlot: one view's lines of the level editor, and the card's copy of them (see above).
struct EditorLineSlot
{
	std::vector<EditorWorldLine> lines;   // the lines of one view, in the level's own places
	bool changed;                         // the lines are not the ones on the card yet (DrawEditorWorldLines puts them there)
	IDirect3DVertexBuffer9 *buffer;       // the card's copy (MANAGED: it lives through a lost device; the game's device is a plain IDirect3DDevice9)
	size_t room;                          // how many lines it has room for
	LPDIRECT3DDEVICE9 device;             // the device it was made on
};
// editorLineSlots: slot 0, the main view; slot 1, a view drawn after it.
static EditorLineSlot editorLineSlots[kEditorLineSlots] = {};
static int editorFinalLinesSlot = 0;     // R_SetEditorFinalLinesSlot: the slot the frame's last drawing draws (-1: none)
static int editorLinesThisFlush = -1;    // R_EditorFlushWorldWithLines: the slot the early drawing in hand draws (-1: none, as in every early drawing of the game's own)
static void LetGoOfEditorLinesBuffer(EditorLineSlot &slot);   // the card's copy of a slot's lines is let go (none are drawn any more)
extern float ViewMatrix[12];   // the camera's view of the level for this frame, set once by TranslationSetup (kshape.cpp)
void ToyShadows_WhatIsBeingDrawn(int *shapeNumber, int *behaviour, bool *hasPolygonList);   // kshape.cpp: the shape and the behaviour being drawn, for the log
char const *GetLoadedShapeName(int position);   // chunk_load.cpp: a shape's name from its place, for a developer's log

// LockExecuteBuffer: opens the frame's buffers for writing (the particles', the main list's, the screen list's and the decals'), the
// surface normals too when the shadow pass or the shoulder lamp may read them, and starts every list empty; false when the buffers are
// not there (while the card is got back).
static bool LockExecuteBuffer()
{
	ProcessorStageClock clock(kProcessorLocks);
	// While the game is getting the graphics card back, there are no buffers. The lists know what to do about that.
	if (!d3d.particleVB || !d3d.particleIB || !d3d.mainVB || !d3d.mainIB || !d3d.orthoVB || !d3d.orthoIB || !d3d.decalVB || !d3d.decalIB)
	{
		return false;
	}

	// lock particle vertex and index buffers
	d3d.particleVB->Lock((void**)&particleVertex);
	d3d.particleIB->Lock(&particleIndex);

	// lock main vertex and index buffers
	d3d.mainVB->Lock((void**)&mainVertex);

	// Only the shadow pass reads the normals. With its view off, none are written, and this leaves the game's frame the way it always was. The view only changes at the very end of a
	// frame, so nothing can start reading them on a frame that didn't write them: a frame turned on by J collected no polygons, so its pass has nothing to do.
	{
		extern int ToyShadowsMode;

		// NORMAL LINES reads what's written from here on. A frame can open these lists more than once, and only what's in them now reaches the surface pass.
		SurfaceNormals_KeepACopy(NormalLinesOn != 0);
		normalLinesCorners.clear();
		normalLinesPolygons.clear();
		normalLinesNotNoted = 0;

		// The shoulder lamp reads the surface pictures too, and in Gouraud nothing else will have asked for them
		if (ToyShadowsMode || ShoulderLamp_CouldBeDrawn())
		{
			SurfaceNormals_Lock();
			surfaceNormalsWereWrittenThisFrame = true;
		}
	}

	d3d.mainIB->Lock(&mainIndex);

	// lock ortho vertex and index buffers
	d3d.orthoVB->Lock((void**)&orthoVertex);
	d3d.orthoIB->Lock(&orthoIndex);

	d3d.decalVB->Lock((void**)&decalVertex);
	d3d.decalIB->Lock(&decalIndex);

#if 0
	if (!staticDecalsTest)
	{
		d3d.decalIB->Lock(&decalIndex);

		uint32_t vertexCount = 0;

		// generate indices
		for (int i = 0; i < (12288 * 2); i+=6)
		{
			decalIndex[i+0]   = 0 + vertexCount;//(vertexCount - (4) + (0));
			decalIndex[i+1] = 1 + vertexCount;//(vertexCount - (4) + (1));
			decalIndex[i+2] = 2 + vertexCount;//(vertexCount - (4) + (2));

//			vertexCount+=3;

			decalIndex[i+3] = 0 + vertexCount;//(vertexCount - (4) + (0));
			decalIndex[i+4] = 2 + vertexCount;//(vertexCount - (4) + (2));
			decalIndex[i+5] = 3 + vertexCount;//(vertexCount - (4) + (3));

			vertexCount+=4;
		}

//		staticDecalsTest = true;
	}
#endif

	// reset lists to empty state
	particleList->Reset();
	mainList->Reset();
	orthoList->Reset();
	coronaList->Reset();
	decalList->Reset();
	weaponList->Reset();
	gunListFacesTheSun = false;

	// reset counters and indexes
	vb = 0;
	decalVb = 0;
	orthoVBOffset = 0;
	pVb = 0;

    return true;
}

// unlock all dynamic vertex and index buffers. function could be renamed as no longer using execute buffers
static bool UnlockExecuteBufferAndPrepareForUse()
{
	// Particles and coronas are collected during the frame, and only now are their corners written into the lists.
	// They have to be written here, before anything below closes those lists. Writing to a closed list means writing
	// to memory the graphics card's driver has taken back, and the driver may be using that memory for something else.
	// The two sorts stay ahead of the writing, in the order they've always had, so everything draws in the same order.
	// This time still counts as drawing on the frame report, where it always has.
	{
		ProcessorStageClock writing(kProcessorDrawing);

		particleList->Sort();
		decalList->Sort();
//		mainList->Sort();

		DrawParticles();
		DrawCoronas();
	}

	ProcessorStageClock clock(kProcessorLocks);

	if (!d3d.particleVB || !d3d.particleIB || !d3d.mainVB || !d3d.mainIB || !d3d.orthoVB || !d3d.orthoIB || !d3d.decalVB || !d3d.decalIB)
	{
		return false;
	}

	// unlock particle vertex and index buffers
	d3d.particleVB->Unlock();
	d3d.particleIB->Unlock();

	// unlock main vertex and index buffers
	d3d.mainVB->Unlock();
	SurfaceNormals_Unlock();
	d3d.mainIB->Unlock();

	// unlock ortho vertex and index buffers
	d3d.orthoVB->Unlock();
	d3d.orthoIB->Unlock();

//	if (!staticDecalsTest)
	{
		d3d.decalIB->Unlock();
//		staticDecalsTest = true;
	}

	d3d.decalVB->Unlock();

	return true;
}

// True between the start of a frame and its end, if the frame could start. The graphics card can refuse to start one, and the game carries on running anyway.
static bool frameIsOpen = false;

static bool ExecuteBuffer();   // draws everything waiting in the lists, in the frame's order (below)
static bool MainDrawUsesHeights();   // whether the main draw goes through the height pictures (below)
static void DrawSolidsWithHeights();   // the solid polygons by the height-marching shader (below)

// Did the last main draw go through the heights? The tag says so, because Relief map being chosen doesn't mean it could be drawn.
static bool mainDrawUsedHeights = false;

// Added 2026-11-09 for the AvP port (#177): true while the frame is in its stretch of see-through polygons without depth
// (D3D_SeeThroughWithoutDepth_Begin and _End, below), so a list drawn and started again in the middle of the stretch gets its start again
static bool seeThroughWithoutDepth = false;

// Draws everything waiting in the lists and starts them again, for when a list is full in the middle of a frame. If the frame couldn't start, there's nothing to draw.
static void FlushLists()
{
	if (!frameIsOpen)
	{
		return;
	}

	// The level editor's line polygon being drawn when the list filled (RenderListLinesNow, kshape.cpp) marks only its own items: the particles and coronas
	// written into the lists now are not lines
	bool const linesNow = RenderListLinesNow;

	RenderListLinesNow = false;
	UnlockExecuteBufferAndPrepareForUse();
	ExecuteBuffer();
	LockExecuteBuffer();

	// The lists start empty again, and the glass still to come in the stretch has to go without depth too (#177)
	if (seeThroughWithoutDepth)
	{
		mainList->AddCommand(kCommandSeeThroughWithoutDepth);
	}

	RenderListLinesNow = linesNow;
}

// cot: the cotangent of an angle in radians, one over its tangent.
float cot(float in)
{
	return 1.0f / tan(in);
}

// toyFinalFlush: the lists are being drawn for the frame's end, not early because one was full.
static bool toyFinalFlush = false;

// Were the surface pictures drawn this frame? A picture left from an earlier frame would show the lamp on walls that aren't there any more.
static bool surfacePicturesAreFromThisFrame = false;

static void DrawShoulderLamp();   // the shoulder lamp's spot and cone (below)
static void DrawTheLampOnTheGlass();   // the lamp on the glass (below)
static bool shoulderLampDrawnThisFrame = false;   // the lamp's block below ran on this frame's last drawing, so the glass after it takes its light (added 2026-12-21 for the AvP port)
static void DrawLampBeams();   // the other marines' lamps' beams (below)
static void DrawUnderwater(bool gunDrawn);   // the look under AvPx's water (underwater_view.h; added 2026-12-05 for the AvP port)
static void DrawEditorOrthoViews();   // the level editor's flat views (below)
// editorOrthoOn: the level editor's flat views are on (R_SetEditorOrthoViews).
static bool editorOrthoOn = false;
static bool editorMainBoxOn = false;   // R_SetEditorMainViewport: the world is drawn into a box of the window
// editorMainBox: that box: left, top, width and height in pixels.
static int editorMainBox[4] = { 0, 0, 0, 0 };
static bool editorLaterViewThisFrame = false;   // added 2026-12-08 for the AvP port, for the level editor's ground inset: R_EditorClearBox said a view is drawn after the main one this frame (R_EditorLaterViewBox)
static bool backdropClearedThisFrame = false;   // FillTheBackdrop: the frame's first backdrop cleared the whole window; a later view's clears only its box
// A VIEW OF THE LEVEL WAS DRAWN THIS FRAME (added 2026-12-14 for the AvP port): every view starts with its backdrop (AvpShowViews calls
// D3D_DrawBackdrop), so this is set there and cleared as each frame begins. A frame with no view, as the press-any-key screen after a
// level loads, or a menu page, has no sky, so the sun's pass leaves it alone (SunIsDrawnThisFrame)
static bool levelViewDrawnThisFrame = false;
void LampBeams_Forget();   // kshape.cpp: forgets the beams of the last frame
static void DrawLampGlint(float strength, float wide, const float *aim, const float *spot);   // the wet glint where the painted lamp lands (below)
static void DrawSurfacePicturesForTheLamp();   // the surface pictures for the lamp and the sun (below)
bool ToyShadows_ShoulderLampIsChosen();   // kshape.cpp: the lamp is a real light this frame
static int toyEarlyFlushes = 0;     // how often the lists were drawn before the end of a frame, since the last report
// earlyFlushThisFrame: the lists were drawn early on this frame.
static bool earlyFlushThisFrame = false;
static long long earlyFlushesEver = 0;   // the same, never set back: AvPx's rain log line gives how many came in its 300 frames, which must be 0
// THE WALLS OF A LIST DRAWN EARLY (added 2026-12-06 for the AvP port; see SurfacePicturesMayBeDrawnThisFrame): since the last report, the
// lists drawn early on a frame whose surface pictures may be drawn, and how many of their corners never reached the pictures: must be 0.
// A list drawn before the frame's pictures were due counts too, when they are drawn after all (earlyListsNotKeptThisFrame, below).
// So the corners are above 0, truly, on one kind of frame, and the report's label names it: one whose pictures are switched on after it
// began, because a list that went before couldn't know (added 2026-12-07 for the AvP port). That is the view key at ToyShadows_Draw's
// start, a view switch that ViewSwitches_ApplyAsked applies, or, in a view that doesn't darken (the classic look), the shoulder lamp's
// key turning the lamp on: the key is read while the game is updated, after the frame's first list was opened without normals, so a
// first list drawn early can't keep its walls. With the lamp on in that view, every frame was such a frame until a list drawn early
// asked whether the lamp could be drawn, not whether it was asked for (modified 2026-12-08 for the AvP port; see
// SurfacePicturesMayBeDrawnThisFrame)
static int earlyListsOfPictureFrames = 0;
static unsigned long long cornersDrawnEarlyWithoutPictures = 0;   // their corners that never reached the pictures
static bool surfacePicturesHoldEarlyWalls = false;   // a list drawn early this frame has put its walls into the surface pictures
// A list drawn early whose walls were not kept, because the frame's surface pictures were not due when it went
// (SurfacePicturesMayBeDrawnThisFrame said no): this frame's, and their corners. If the frame's last drawing draws the pictures after all,
// those walls never reached them, and the report counts them with the rest (added 2026-12-07 for the AvP port)
static int earlyListsNotKeptThisFrame = 0;
static unsigned long long cornersNotKeptThisFrame = 0;   // and their corners
static bool SurfacePicturesMayBeDrawnThisFrame(LPDIRECT3DDEVICE9 device);   // whether this frame's surface pictures may be drawn (below)
static void KeepTheWallsOfAnEarlyDrawing();   // puts an early list's walls into the surface pictures (below)
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
static void EmptyThePictures(LPDIRECT3DDEVICE9 device, const D3DVIEWPORT9 &whole);   // (added 2026-12-08 for the AvP port, for the level editor's ground inset: R_EditorClearBox)
#endif   // USE_D3D9

// WHAT THE FRAME DRAWS AFTER AvPx's MAIN LIST WRITERS (the waterfall sheets; the rain is on the card), measured for the rain's log line. After them
// (AvPxMainList_NoteTheEnd) the main list's corners, the see-through polygons' corners still to come, and the early flushes so far are noted; the
// frame's last drawing (ExecuteBuffer) then measures what was added after the glass (the weapon, the HUD's models, the grappling hook), only when no
// early flush came in between
static bool afterAvPxOpen = false;
static uint32_t afterAvPxCorners = 0, afterAvPxGlass = 0;   // the main list's corners and the glass still to come, when AvPx's writers ended
static long long afterAvPxFlushes = 0;   // the early flushes so far then
static uint32_t afterAvPxMostGlass = 0, afterAvPxMostRest = 0;   // the most of each seen after them

// The allowance AvPx's waterfalls leave for the weapon and the HUD (avpx_list_room.h): learned from each frame's last drawing, and kept for the whole
// run (it never shrinks), so a level or a species that needs more is learned once
static uint32_t avpxRoomForTheHud = AvPxListRoom::kLeast;

// EVERY EARLY FLUSH NAMED IN THE LOG (2026-11-30, after the Predator storm runs: 2 of 2 runs of one build flushed, 0 of 5 of a build with this
// line, so the line is in every build): an early flush draws the walls before their lights and shadows, so it must never happen; when one does,
// its line says the frame, whether AvPx's main list writers were done, the list's corners, theirs at the end, the glass, the allowance, whether
// the weapon was being drawn and the polygon being written. At most kEarlyFlushLinesALevel lines a level
static int const kEarlyFlushLinesALevel = 20;
static int earlyFlushLines = 0;   // how many this level has had

// AvPxEarlyFlushLines_Forget: a new level may log its early flushes again.
void AvPxEarlyFlushLines_Forget()
{
	earlyFlushLines = 0;
}

extern bool gunLayer;   // defined above

// EarlyFlush_Say: the early flush's line in the log, at most kEarlyFlushLinesALevel a level.
static void EarlyFlush_Say()
{
	extern int GlobalFrameCounter;

	if (earlyFlushLines >= kEarlyFlushLinesALevel)
	{
		return;
	}

	earlyFlushLines++;
	LogString("early flush (must be 0): frame " + std::to_string(GlobalFrameCounter) + ", " + (afterAvPxOpen ? "after" : "before") + " AvPx's main list writers, "
	          + std::to_string(mainList ? mainList->GetVertexCount() : 0) + " corners in the list, " + std::to_string(afterAvPxCorners) + " when AvPx's ended, "
	          + std::to_string(afterAvPxGlass) + " of glass then, the allowance " + std::to_string(avpxRoomForTheHud) + ", the weapon "
	          + (gunLayer ? "being drawn" : "not being drawn") + ", a polygon of " + std::to_string(RenderPolygon.NumberOfVertices) + " corners"
	          + (earlyFlushLines == kEarlyFlushLinesALevel ? " (the last line this level)" : ""));
}
static void ToyShadows_Draw();   // the shadow pass (below)
static void DrawTheSun();   // the sun's pass (below)
static void DrawTheSkyBehindTheEditor();   // the sun and the sky's bodies behind the level editor's view (below)
static bool TheEditorsSkyIsDue();   // whether that is drawn this frame (below)
static bool SunIsDrawnThisFrame();   // whether the sun's pass runs this frame (below)
static bool GunSunIsLitThisFrame();   // whether the sun lights the gun this frame (below)
static void GunSun_PutOnTheCard(LPDIRECT3DDEVICE9 device);   // puts the sun's numbers and pictures on the card for lightGunSun.psh (below)
static void GunSun_TakeOffTheCard(LPDIRECT3DDEVICE9 device);   // takes them off again (below)
#ifndef USE_D3D9
static void GunSun_PutOnTheCardThroughTheSeam();   // the same with any other renderer (below)
static void GunSun_TakeOffTheCardThroughTheSeam();   // and off (below)
#endif
static void DrawOutlinesOverTheSolids();   // the level editor's outlines over the solid polygons (below)
static void DrawTheSelectedInGreen();   // the level editor's selected objects again, in green (below)
static void DrawTheKeptMarks();   // the level editor's marks kept under AvPx's lighting (below)
static void DrawTheTexturedAsPlainLines();   // the level editor's No Textures lines (below)

// THE LEVEL EDITOR'S MARKS UNDER AvPx's LIGHTING (R_SetEditorTintLook, renderer.h; editor_kept_marks.h says why). The look the editor asked for: 0 (the game's, and
// every unlit view), 1 or 2. With 1 or 2, D3D_ZBufferedGouraudTexturedPolygon_Output and D3D_ZBufferedGouraudPolygon_Output keep each marked polygon of the level
// they write, and DrawTheKeptMarks draws the marks after the lights and the sun. Room for 262,144 corners (about 7 MB): a large level's marks fill a few tens of
// thousands; any polygon past that isn't kept and keeps its mark the old way.
static int editorTintLook = 0;
static uint32_t const kEditorKeptCornersMost = 262144;   // the most corners kept
static EditorKeptMarks<D3DLVERTEX> editorKeptMarks(kEditorKeptCornersMost);   // the kept marks

// R_SetEditorTintLook: the look the editor asks for, 0, 1 or 2 (anything else is 0); a change forgets the marks kept.
void R_SetEditorTintLook(int look)
{
	int const asked = (look == 1 || look == 2) ? look : 0;

	if (asked != editorTintLook)
	{
		editorKeptMarks.Forget();
	}

	editorTintLook = asked;
}

// Set while one polygon is written: whether its item is kept (RenderListKeepNow, which AddItem reads), and back to not kept on every way out of the writer. Only a
// marked polygon of the level (not the weapon's) is kept, only with a lit look asked, only filled (the line draw modes and a polygon drawn as a line keep the old
// pass), and only when the keeper has room for it.
struct EditorMarkKeeping
{
	explicit EditorMarkKeeping(bool levelPolygon, uint32_t corners)   // decides it for one polygon
	{
		RenderListKeepNow = levelPolygon && editorTintLook != 0 && RenderListTintNow && !RenderListLinesNow && WireFrameMode == 0
		                    && editorKeptMarks.HasRoomFor(corners);
	}

	~EditorMarkKeeping() { RenderListKeepNow = false; }   // not kept, on every way out

	bool Keeps() const { return RenderListKeepNow; }   // whether this one is kept
};

extern bool EditorFillUntextured;   // RenderList.cpp: the level editor's No Textures fill (R_SetEditorFillUntextured)
extern int EditorSelectedCount;   // how many objects the editor has selected (below)
extern const struct section_data *EditorSelectedSection;   // hmodel.cpp: the selected hierarchy section (editor only)
extern int EditorHighlightedCount;   // how many polygons the editor highlights (below)
static void ToyForgetCasters();   // forgets the frame's shadow casters, for the next frame (below)
static void ViewSwitches_ApplyAsked();   // where LIGHTING and SHADOWS change, after the shadows (below)
static void ShadowStatus_Draw();   // the tag on the top right of the screen (below)
static void DrawTheSunsLabel();   // the sun's label (below)
static void DrawTheStatusLineOfHudsonsPlay();   // not named Hudson...: it is the game's own drawing, which check-hudson-asleep.ps1 would take for Hudson's
extern int ToyShadowsMode;   // which shadow view is shown (below)
void ToyShadows_NoteFrameLights(int frame);   // kshape.cpp: the log's count of the active lights by kind
static const int kFramesBetweenReports = 300;   // how often the shadow pass writes its report to the log
static int toyFrame = 0;            // counts the shadow pass's frames. Both reports use it, so what they say belongs together

// Draws Hudson on foot's ribbon: see hudson_play_ribbon.h. It goes through the same sum as the level's own polygons (TranslatePointIntoViewspace), so it lands exactly where the
// level is, and the depth buffer can compare the two. That's what makes a wall hide it. The main pixel shader wants a texture and there's none, so a plain one does for this. Everything
// this changes on the card is put back afterwards, because it's in the middle of the frame, and it only happens on such a run.
static void DrawHudsonPlayRibbon()
{
#ifdef USE_D3D9   // Direct3D 9's own drawing; any other renderer's is RenderEffects_DrawHudsonPlayRibbon (render_effects.cpp), in the #else below
	static std::vector<HudsonPlayRibbonCorner> corners;
	static std::vector<D3DLVERTEX> vertices;

	HudsonPlay_RibbonCorners(corners);

	if (corners.empty())
	{
		return;
	}

	vertices.resize(corners.size());

	for (size_t i = 0; i < corners.size(); i++)
	{
		VECTORCH place;

		place.vx = corners[i].x;
		place.vy = corners[i].y;
		place.vz = corners[i].z;
		TranslatePointIntoViewspace(&place);

		vertices[i].x = (float)place.vx;
		vertices[i].y = (float)-place.vy;
		vertices[i].z = (float)place.vz;
		vertices[i].color = RGBA_MAKE(corners[i].red, corners[i].green, corners[i].blue, 255);
		vertices[i].specular = RGBA_MAKE(0, 0, 0, 0);
		vertices[i].u = 0.0f;
		vertices[i].v = 0.0f;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	// A run with no screen (-renderheadless) has no card to draw the ribbon on: its stand-in device refuses the copy of the settings, so the
	// ribbon stops here without asking it, as it does for a card that refuses. Added 2026-12-03 for the AvP port.
	if (Headless || FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
	d3d.mainDecl->Set();

	device->SetPixelShader(NULL);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);

	// This is what makes a wall hide it. Turning it off would paint it over the wall.
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);

	// It can be looked at from any side
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(vertices.size() / 3), &vertices[0], sizeof(D3DLVERTEX));

	asItWas->Apply();
	asItWas->Release();
#else
	RenderEffects_DrawHudsonPlayRibbon();   // added 2026-12-15 for the AvP port
#endif   // USE_D3D9
}

// The level editor's switch for the fill mode (R_SetEditorFillFollowsWire, renderer.h). The game sets the card's fill mode (CheckWireFrameMode) as it ADDS
// polygons to the lists, and the lists are drawn later, often in several goes in one frame (a go each time the buffer fills, then the last one), each with
// whatever the last add left. The frame's last adds are the HUD's, which the game draws solid, so the last go, the nearest polygons, came out solid and
// textured while the earlier goes, the far ones, were lines. With this on, every go sets the fill from WireFrameMode itself before it draws the world, and puts
// it back to solid before the screen lists (HUD, panels). Only the editor sets it: the game's own way is exactly what it was.
static bool EditorFillFollowsWire = false;

// R_SetEditorFillFollowsWire: the level editor turns that switch on or off.
void R_SetEditorFillFollowsWire(bool on)
{
	EditorFillFollowsWire = on;
}

// EditorFillForTheWorld: with the switch on, the card's fill from WireFrameMode for the world, solid for the screen lists.
static void EditorFillForTheWorld(bool world)
{
	if (EditorFillFollowsWire)
	{
		CheckWireFrameMode(world ? WireFrameMode : 0);
	}
}

// ExecuteBuffer: draws what waits in the lists. Every drawing: the main list's solid polygons (through the height pictures when
// Relief map is chosen), the level editor's passes, the glass and the decals. The frame's last drawing (toyFinalFlush) also draws the
// shadow pass, the surface pictures, the sun, the level editor's sky and marks, the shoulder lamp, AvPx's falls, water and rain, and the
// debug views. Then every drawing draws the particles and the coronas, the last one the lamps' beams, every one the gun and the hands,
// the last one the look under the water, and every one the screen list, last.
static bool ExecuteBuffer()
{
	ProcessorStageClock clock(kProcessorDrawing);

	FrameTiming_CountMainVertices(vb);

	if (!toyFinalFlush)
	{
		toyEarlyFlushes++;
		earlyFlushesEver++;
		earlyFlushThisFrame = true;
		EarlyFlush_Say();
	}

	// the frame's last drawing after AvPx's rain: what was added after the rain and its glass, when nothing was drawn early in between
	if (toyFinalFlush && afterAvPxOpen)
	{
		uint32_t const corners = mainList ? mainList->GetVertexCount() : 0;
		bool const flushedEarly = earlyFlushesEver != afterAvPxFlushes;
		bool const measured = !flushedEarly && corners >= afterAvPxCorners + afterAvPxGlass;
		uint32_t const rest = measured ? corners - afterAvPxCorners - afterAvPxGlass : 0;

		if (measured)
		{
			afterAvPxMostGlass = afterAvPxGlass > afterAvPxMostGlass ? afterAvPxGlass : afterAvPxMostGlass;
			afterAvPxMostRest = rest > afterAvPxMostRest ? rest : afterAvPxMostRest;
		}

		// the next frame's allowance for the weapon and the HUD: doubled after a miss, a quarter over what was measured, never less
		avpxRoomForTheHud = AvPxListRoom::Next(avpxRoomForTheHud, measured, rest, flushedEarly);
		afterAvPxOpen = false;
	}

	// With shadows on, a frame's last drawing goes in the order solid polygons, decals, shadows, see-through polygons. Glass has to come
	// after the shadows, or they'd darken it as if it were part of the wall behind.
	// The level editor's sky pass (DrawTheSkyBehindTheEditor) goes where the sun's does, so on its frames the glass comes after it too: the 1999
	// glass lies over the sun and the bodies, as the game draws them
	// And on a frame the marine's shoulder lamp is drawn, in every lighting: the glass goes on after the lamp (DrawShoulderLamp, below), or the painted lamp adds the colour of the
	// wall behind a pane over the pane, and the glass is not seen under the lamp (a player's report of 2026-12-21: "Shoulderlamp lighting up a glass makes it invisible"; added
	// for the AvP port)
	bool const seeThroughLast = toyFinalFlush && (ToyShadowsMode != 0 || TheEditorsSkyIsDue() || ShoulderLamp_IsAskedForThisFrame());

	// A list drawn early whose walls go into the surface pictures (KeepTheWallsOfAnEarlyDrawing): its see-through polygons are drawn after
	// them too, as the frame's last drawing's are after its shadows, or a wall behind glass would be left out of the pictures
#ifdef USE_D3D9
	bool const earlyWallsKept = !toyFinalFlush && mainList->GetSize() && SurfacePicturesMayBeDrawnThisFrame(d3d.lpD3DDevice);
#else
	bool const earlyWallsKept = !toyFinalFlush && mainList->GetSize() && SurfacePicturesMayBeDrawnThisFrame(NULL);
#endif   // USE_D3D9
	bool const seeThroughAfter = seeThroughLast || earlyWallsKept;

	// A list drawn early whose walls aren't kept, because the frame's pictures aren't due now: noted, in case they are drawn at the
	// frame's end after all (the report then counts it, below)
	if (!toyFinalFlush && !earlyWallsKept && mainList->GetSize())
	{
		earlyListsNotKeptThisFrame++;
		cornersNotKeptThisFrame += mainList->GetVertexCount();
	}

	// The walls from the fixed buffer go once, after the solid polygons, whichever drawing of the frame gets there first. See static_scene.cpp.
	bool const wallsAreDue = StaticScene_WallsAreDue();

	// Relief map's way of drawing the solid polygons. Nothing below changes without it.
	bool const solidsUseHeights = MainDrawUsesHeights();

	EditorFillForTheWorld(true);

	// The editor's 3D view in a box of the window: the world's drawings go there, and the whole window comes back before the weapon's and the screen lists
#ifdef USE_D3D9
	D3DVIEWPORT9 wholeViewport;
	bool const inABox = editorMainBoxOn && d3d.lpD3DDevice && SUCCEEDED(d3d.lpD3DDevice->GetViewport(&wholeViewport));

	if (inABox)
	{
		D3DVIEWPORT9 box = wholeViewport;

		box.X = (DWORD)editorMainBox[0];
		box.Y = (DWORD)editorMainBox[1];
		box.Width = (DWORD)editorMainBox[2];
		box.Height = (DWORD)editorMainBox[3];
		d3d.lpD3DDevice->SetViewport(&box);
	}
#else
	// a card whose viewport is the renderer's to set: the box is the viewport for the world's drawings (R_StraightBoxViewport), and the whole window's comes back below
	bool const inABox = editorMainBoxOn && editorMainBox[2] > 0 && editorMainBox[3] > 0;

	if (inABox)
	{
		R_StraightBoxViewport(editorMainBox[0], editorMainBox[1], editorMainBox[2], editorMainBox[3]);
	}
#endif   // USE_D3D9

	if (mainList->GetSize())
	{
		if (solidsUseHeights)
		{
			DrawSolidsWithHeights();
		}
		else
		{
		// set main shaders to active; THE NORMAL COLOURS VIEW (debug_view.h, a run's normalcolours=yes): its own pair in their place, when they loaded, the same constant in
		// the same register. Render only: the list, its vertices and its order are the same either way
		effectID_t const listEffect = DebugView_NormalColours() && d3d.debugNormalsEffect != kNullEffectID ? d3d.debugNormalsEffect : d3d.mainEffect;

		d3d.effectSystem->SetActive(listEffect);

		// we don't need world matrix here as avp has done all the world transforms itself
		R_MATRIX matWorldViewProj = /*d3d.matView **/ d3d.matProjection;

		d3d.effectSystem->SetVertexShaderConstant(listEffect, 0, CONST_MATRIX, &matWorldViewProj);

		// draw our main list (level geometry, player weapon etc)
		mainList->Draw((seeThroughAfter || wallsAreDue) ? RenderList::kSolid : RenderList::kEverything);
		}
	}

	// The level editor's Filled polyline: each solid polygon's outline over it, for every drawing of the list, so a frame that fills its
	// list early still gets them all. The walls from the fixed buffer stand aside on such a frame (static_scene.cpp), so every wall is
	// in this list.
	if (DrawFilledOutlines && mainList->GetSize())
	{
		DrawOutlinesOverTheSolids();
	}

	// The level editor's No Textures: every textured polygon again as a plain unlit line over its lit one (the untextured ones were filled), before the tinted ones go over both
	if (EditorFillUntextured && WireFrameMode && mainList->GetSize())
	{
		DrawTheTexturedAsPlainLines();
	}

	// The editor's selected object, in green over the level
	if ((EditorSelectedCount || EditorHighlightedCount || EditorSelectedSection) && mainList->GetSize())
	{
		DrawTheSelectedInGreen();
	}

	if (wallsAreDue)
	{
#ifdef USE_D3D9
		StaticScene_DrawWalls(d3d.lpD3DDevice);
#endif   // USE_D3D9

		if (!seeThroughAfter && mainList->GetSize())
		{
			d3d.effectSystem->SetActive(d3d.mainEffect);
			d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);

			mainList->Draw(RenderList::kSeeThrough);
		}
	}

	// That way only drew the solid half. A frame's last drawing does the see-through half after the shadows, further down, and any earlier drawing has to do it here, or glass would
	// go missing from a frame with too many polygons for one list.
	if (solidsUseHeights && !seeThroughAfter && !wallsAreDue && mainList->GetSize())
	{
		d3d.effectSystem->SetActive(d3d.mainEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);

		mainList->Draw(RenderList::kSeeThrough);
	}

	// render any decals
	if (decalList->GetSize())
	{
		// set decal shaders as active
		d3d.effectSystem->SetActive(d3d.decalEffect);

		R_MATRIX matWorldViewProj = /*d3d.matView **/ d3d.matProjection;

		// pass the projection matrix to the vertex shader
		d3d.effectSystem->SetVertexShaderConstant(d3d.decalEffect, 0, CONST_MATRIX, &matWorldViewProj);

		ChangeZWriteEnable(ZWRITE_DISABLED);

		// daw the ortho list
		decalList->Draw();

		ChangeZWriteEnable(ZWRITE_ENABLED);
	}

	// A LIST DRAWN EARLY on a frame whose surface pictures may be drawn: counted for the shadow pass's report, and its walls put into the
	// pictures now, after its solid polygons and before its see-through ones, as the frame's last drawing does (KeepTheWallsOfAnEarlyDrawing)
	if (earlyWallsKept)
	{
		earlyListsOfPictureFrames++;
		KeepTheWallsOfAnEarlyDrawing();

		EditorFillForTheWorld(true);
		d3d.effectSystem->SetActive(d3d.mainEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
		mainList->Draw(RenderList::kSeeThrough);
	}

	if (toyFinalFlush)
	{
		FrameTiming_Mark(kStageScene);

		ProcessorStageClock shadowClock(kProcessorShadowPass);
		ToyShadows_Draw();
		ViewSwitches_ApplyAsked();
		DrawSurfacePicturesForTheLamp();

		// this frame's lists drawn early whose walls weren't kept: with the pictures drawn after all, those walls aren't in them, so the
		// shadow pass's report counts them with the rest (its next report, when this frame's was written above)
		if (surfacePicturesAreFromThisFrame)
		{
			earlyListsOfPictureFrames += earlyListsNotKeptThisFrame;
			cornersDrawnEarlyWithoutPictures += cornersNotKeptThisFrame;
		}

		DrawTheSun();
		DrawTheSkyBehindTheEditor();   // the level editor's classic-lit views: the sun and the bodies on the sky (never in the game)
		DrawTheKeptMarks();   // the level editor's marks under AvPx's lighting, after the lights and the sun (R_SetEditorTintLook): none in the game
	}

	// The marine's shoulder lamp, on the picture of the world's solid polygons, its shadows and its lights. Only on the last drawing of a frame, because a frame can be drawn in several goes when its buffers fill up.
	// BEFORE THE GLASS (moved here 2026-12-21 for the AvP port; it was drawn after the particles and the coronas, on the finished picture): the lamp lights a wall by adding the wall's own colour,
	// read from a picture of the walls, and a pane is not in that picture, so a lamp drawn over a pane added the colour of the wall behind it and the pane was not seen. Now the see-through
	// polygons go on after it (seeThroughLast is true on every frame the lamp is drawn), and a pane lies over the lit wall, as glass does. What is drawn after it (the glass, AvPx's water
	// and rain, the particles, the coronas) is not brightened by the painted spot; the real light lights the walls in the light passes, before all of these, as before.
	// It comes before the gun on purpose. The lamp lights a wall by adding the wall's own colour, read from a picture of the walls, at each spot on the screen. The gun and the hands aren't
	// in that picture, so a lamp drawn over them added the colour of the wall behind them, which made the gun look see-through. Now the gun goes on afterwards, whole and solid.
	// The price: the painted lamp doesn't light the gun at all.
	bool compareTheLamp = false;

	if (toyFinalFlush && ShoulderLamp_TakeThisFramesAnswer())
	{
		compareTheLamp = Hudson_LampCompareIsDue();

		if (compareTheLamp)
		{
			Hudson_SaveLampCompareScreen("before");
		}

		DrawShoulderLamp();
		shoulderLampDrawnThisFrame = true;

		if (compareTheLamp)
		{
			Hudson_SaveLampCompareScreen("after");
			Hudson_SaveLampCompareSurface(SurfacePictures_Colour());
		}
	}

	if (seeThroughLast && mainList->GetSize())
	{
		EditorFillForTheWorld(true);

		d3d.effectSystem->SetActive(d3d.mainEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);

		mainList->Draw(RenderList::kSeeThrough);

		// The lamp's light on the glass itself, over the panes just drawn, so a pane under the lamp is seen and lit, and the wall behind it stays lit (DrawTheLampOnTheGlass)
		if (shoulderLampDrawnThisFrame)
		{
			DrawTheLampOnTheGlass();
		}
	}

	if (toyFinalFlush)
	{
		shoulderLampDrawnThisFrame = false;
	}

	// AvPx's waterfall sheets and water on the card (avpx_data.h), once a frame, in its last drawing: after the solids, the shadows and the see-through polygons; then
	// AvPx's rain, the drops of the raining modules on screen, from its own buffer on the card (made once a level), never the main list
	if (toyFinalFlush && !EchoSense_IsShowing())   // none of it in AvPx's echo mode (echo_sense.h)
	{
		AvPxFall_DrawOnCard();
		FrameTiming_Mark(kStageAfter);   // the card's time for AvPx's water alone is between this mark and the next (frame_timing.h kStageWater; added 2026-12-05)
		AvPxWater_DrawOnCard();
		FrameTiming_Mark(kStageWater);
		// (each call of the weather's has its time on the processor (frame_timing.h kProcessor...) and a card mark after it (kStage...), so the cost of each is in the log's lines; the two snow alpha
		// test calls between them are in the time of the call whose mark follows them)
		{
			ProcessorStageClock clock(kProcessorCardStep);
			AvPxSnowCard_Step();          // the snow's build-up on the card, its steps for this frame (snow_card_draw.cpp; -dev -rendersnowcard), before it is drawn
		}

		FrameTiming_Mark(kStageWeatherStep);
		KeepTheSnowColourViewOutOfNetworkGames();   // the colour view is never drawn in a network game, even on a card that never reaches the developer tools' check

		{
			ProcessorStageClock clock(kProcessorFloodSnow);
			AvPxSnowAlphaTest_PaintTheLevelRed();   // the snow's alpha test only (snow_tint.h, -dev -rendersnowalphatest): the level flat red, its depth kept
			AvPxFloodSnow_DrawOnCard();   // the flood, the snow and the bridge strips (flood_snow_draw.cpp), under the rain
			AvPxWaterColumn_DrawOnCard();   // the water falling from each water source to its floor, over the water it pours onto and under the fog and the rain
		}

		FrameTiming_Mark(kStageFloodSnow);

		{
			ProcessorStageClock clock(kProcessorHeightFog);
			AvPxSnowAlphaTest_KeepTheFrame();   // (the alpha test only: the frame as it stands now, put back at the frame's end over all that follows)
			HeightFog_DrawOnCard(SkyLook_Colour());   // the height fog over all of it (height_fog_draw.cpp), the backdrop's colour its own; the flakes fade into it themselves
		}

		FrameTiming_Mark(kStageHeightFog);

		{
			ProcessorStageClock clock(kProcessorRain);
			AvPxRain_DrawOnCard();
		}

		FrameTiming_Mark(kStageRain);

		{
			ProcessorStageClock clock(kProcessorDrips);
			AvPxDrips_DrawOnCard();   // after the rain or the snow, in the same place (the rain and snow proof of concept)
		}

		FrameTiming_Mark(kStageDrips);

		{
			ProcessorStageClock clock(kProcessorCardCheck);
			AvPxSnowCard_DrawCheck();     // and the corner view that checks the card's snow against the processor's (the same switch)
		}

		FrameTiming_Mark(kStageCardCheck);
	}

	// The world is drawn: what follows (particles, coronas, the weapon, the HUD, the editor's panels) is drawn solid, as the game draws it
	EditorFillForTheWorld(false);

	// The level editor's Sky Map as a little model of the star system, its star globe and its balls (editor_sky_map.h), in the drawing of the
	// main view's lines: before the editor's triangles and lines, which pass behind and in front of the balls. Nothing set in the game, so
	// nothing here runs there
	EditorSkyMap_Draw(toyFinalFlush ? editorFinalLinesSlot : editorLinesThisFlush);

	// The developer's view of the normals. Only in a frame's last drawing, when the whole level is in the depth buffer, which is what lets a wall hide them, and ahead of the weapon, which clears it.
	if (toyFinalFlush && NormalLinesOn)
	{
		DrawNormalLines();
	}

	// The ALIEN WAYS view, the same way: in the frame's last drawing, so a wall hides a way behind it. Only with its own switch, -alienwaysview
	// (modified 2026-11-11 for the AvP port, #109: no player ever sees the lines, even with the ways on)
	if (toyFinalFlush && AlienWaysViewSwitchedOn)
	{
		DrawAlienWays();
	}

	// The level editor's filled triangles in the world (R_SetEditorWorldTriangles): in the frame's last drawing too, before its lines. Empty in the game, so nothing here runs there.
	// Added 2026-12-08 for the AvP port (the level editor's ground inset): the triangles go with the lines' slot, as the lines do. Slot 0's (R_SetEditorWorldTriangles'
	// own) with the drawing that draws slot 0's lines: the frame's last drawing, as before, or the main view's own early drawing when a view is drawn after it; slot 1's
	// (R_SetEditorWorldTrianglesSlot) with that later view. With no view after the main one the frame's last drawing draws slot 0, so nothing changes.
	int const trianglesSlot = toyFinalFlush ? editorFinalLinesSlot : editorLinesThisFlush;
	bool const laterViewAfterParticles = (trianglesSlot == 1);   // slot 1's triangles and lines are drawn after the particles (THE LATER VIEW'S, below)

	if (trianglesSlot == 0 && !editorWorldTriangles.empty())
	{
		DrawEditorWorldTriangles();
	}

	// The level editor's own lines in the world: the frame's last drawing draws editorFinalLinesSlot's (0, R_SetEditorWorldLines' own list, as before), and an
	// R_EditorFlushWorldWithLines drawing its own slot's, so the main view keeps its lines when a view is drawn after it (2026-11-21, for the live plot).
	// Empty in the game, and the game's own early drawings ask for no slot, so nothing here runs there.
	int const linesSlot = toyFinalFlush ? editorFinalLinesSlot : editorLinesThisFlush;

	if (!laterViewAfterParticles)
	{
		if (linesSlot >= 0 && linesSlot < kEditorLineSlots && !editorLineSlots[linesSlot].lines.empty())
		{
			DrawEditorWorldLines(editorLineSlots[linesSlot]);
		}
	}

	// Hudson on foot's ribbon. Only in a frame's last drawing, because earlier drawings don't have the whole level in the depth buffer yet. The gun clears the depth buffer, so this has to be ahead of it.
	if (toyFinalFlush && HudsonPlay_RibbonIsOn())
	{
		DrawHudsonPlayRibbon();
	}

	// render any particles
	if (particleList->GetSize())
	{
		// set main shaders to active
		d3d.effectSystem->SetActive(d3d.particleEffect);

		d3d.effectSystem->SetVertexShaderConstant(d3d.particleEffect, 0, CONST_MATRIX, &d3d.matProjection);

		// Draw the particles in the list
		particleList->Draw();
	}

	// THE LATER VIEW'S, AFTER THE PARTICLES (added 2026-12-14 for the AvP port: the level editor's ground inset on Sky Map had white specks all
	// over its ground at night). Slot 1 is a view drawn after the main view (the ground inset, the live plot's little view); its triangles and lines are
	// drawn here, where slot 0's are drawn before the particles. The sky's stars are particles (kshape.cpp RenderStarfield, about 65 m round the
	// eye) and the inset's ground is triangles that write no depth: drawn before the stars, the ground let every star under the horizon through
	// onto it. Drawn after them, the ground covers the sky under the horizon, as ground does, and the lines (its horizon ring) still go over the
	// ground. The game never sets slot 1, so nothing here runs there
	if (laterViewAfterParticles)
	{
		if (!editorWorldTrianglesLater.empty())
		{
			DrawEditorTrianglesOf(editorWorldTrianglesLater, false);
		}

		if (!editorLineSlots[1].lines.empty())
		{
			DrawEditorWorldLines(editorLineSlots[1]);
		}
	}

	// The lights' coronas, where 1999 drew its light flares: in front of the level, because each is a glow round a light, but behind the gun and the
	// HUD. They used to go on the HUD's own list, which is drawn last of all, so a corona showed through the gun and over the HUD (#178). Now
	// they're on a screen list of their own, drawn here. The gun's drawing below starts by clearing the depth, and covers them.
	if (coronaList->GetSize())
	{
		// the same projection as the HUD's, since a corona is a flat square on the screen
		d3d.effectSystem->SetActive(d3d.orthoEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.orthoEffect, 0, CONST_MATRIX, &d3d.matOrtho);

		coronaList->Draw();
	}

	// Other marines' lamp beams, on the finished picture of the world and before the gun, which they mustn't shine through. Only on the last
	// drawing of a frame, like the lamp above.
	if (toyFinalFlush)
	{
		DrawLampBeams();

		// The level editor's three orthographic views, over the level and under the weapon, the HUD and the panels (renderer.h)
		if (editorOrthoOn)
		{
			DrawEditorOrthoViews();
		}
	}

	// draw player weapon
	if (weaponList->GetSize())
	{
		// THE SUN ON THE GUN (added 2026-12-06 for the AvP port; a first look): on a frame the sun lights the gun, it is drawn with lightGun.vsh and
		// lightGunSun.psh, and the sun's numbers and pictures go on the card first (GunSun_PutOnTheCard); on every other, as it always was
		bool const gunInTheSun = gunListFacesTheSun && d3d.lightGunSunEffect != kNullEffectID;
		effectID_t const gunEffect = gunInTheSun ? d3d.lightGunSunEffect : d3d.mainEffect;

		if (gunInTheSun)
		{
#ifdef USE_D3D9
			GunSun_PutOnTheCard(d3d.lpD3DDevice);
#else
			GunSun_PutOnTheCardThroughTheSeam();
#endif
		}

		// set main shaders to active
		d3d.effectSystem->SetActive(gunEffect);

		R_MATRIX matWorldViewProj;

		// bjd - 15/01/2013 - AvP would adjust the projection to a 'wide' projection before rendering the Aliens
		// claws and tail. This is a hacky way to do that with the new rendering system
		if (AvP.PlayerType == I_Alien) {
			matWorldViewProj = /*d3d.matView **/ d3d.matAlienWeaponProjection;
		} else {
			matWorldViewProj = /*d3d.matView **/ d3d.matProjection;
		}

		d3d.effectSystem->SetVertexShaderConstant(gunEffect, 0, CONST_MATRIX, &matWorldViewProj);

		R_ClearZBuffer();

		// draw our main list (level geometry, player weapon etc)
		weaponList->Draw();

		if (gunInTheSun)
		{
#ifdef USE_D3D9
			GunSun_TakeOffTheCard(d3d.lpD3DDevice);
#else
			GunSun_TakeOffTheCardThroughTheSeam();
#endif
		}
	}

	// UNDER THE WATER (added 2026-12-05 for the AvP port): over the world and the gun, under the HUD, on a frame's last drawing only, and not in
	// the level editor's boxed view (underwater_view.h)
	if (toyFinalFlush && !inABox)
	{
		DrawUnderwater(weaponList->GetSize() != 0);
	}

#ifdef USE_D3D9
	if (inABox)
	{
		d3d.lpD3DDevice->SetViewport(&wholeViewport);
	}
#else
	if (inABox)
	{
		R_StraightWholeViewport();
	}
#endif   // USE_D3D9

	if (compareTheLamp)
	{
		Hudson_SaveLampCompareScreen("final");
	}

	if (toyFinalFlush && Hudson_NetPictureIsDue())
	{
		Hudson_SaveLampCompareScreen(Hudson_NetPictureKind());
	}

	// render any orthographic quads
	if (orthoList->GetSize())
	{
		// set orthographic projection shaders as active
		d3d.effectSystem->SetActive(d3d.orthoEffect);

		// pass the orthographic projection matrix to the vertex shader
		d3d.effectSystem->SetVertexShaderConstant(d3d.orthoEffect, 0, CONST_MATRIX, &d3d.matOrtho);

		// daw the ortho list
		orthoList->Draw();
	}

	return true;
}

// DrawFmvFrame: draws a film's frame in the middle of a 640 by 480 screen, straight to the card, from its three pictures (the full-size
// Y and the two quarter-size U and V) through the film's shader, which turns them into colour (FmvCutscenes.cpp calls it).
void DrawFmvFrame(uint32_t frameWidth, uint32_t frameHeight, const std::vector<texID_t> &textureIDs)
{
#ifdef _XBOX
	return;
#endif

	// offset the video vertically in the centre of the screen
	uint32_t topX, topY;

//	uint32_t wScale = ScreenDescriptorBlock.SDB_Width / 640;
//	uint32_t yScale = ScreenDescriptorBlock.SDB_Height / 480;
	/*
	if (mainMenu) {
		topX = (640 - frameWidth) / 2;
		topY = (480 - frameHeight) / 2;
	} else {
		topX = (ScreenDescriptorBlock.SDB_Width  - frameWidth) / 2;
		topY = (ScreenDescriptorBlock.SDB_Height - frameHeight) / 2;
	}

	float x1 = WPos2DC(topX);
	float y1 = HPos2DC(topY);

	float x2 = WPos2DC(topX + frameWidth);
	float y2 = HPos2DC(topY + frameHeight);
	*/

//	frameWidth *= wScale;
//	frameHeight *= yScale;

	topX = (/*ScreenDescriptorBlock.SDB_Width*/640  - frameWidth) / 2;
	topY = (/*ScreenDescriptorBlock.SDB_Height*/480 - frameHeight) / 2;

	float x1 = FMV_WPos2DC(topX);
	float y1 = FMV_HPos2DC(topY);

	float x2 = FMV_WPos2DC(topX + frameWidth);
	float y2 = FMV_HPos2DC(topY + frameHeight);

	// for non power of 2 texture UV adjustment - get top two textures (tex 2 and 3 should be the same resolution)
	Texture tempTexture  = Tex_GetTextureDetails(textureIDs[0]);
	Texture tempTexture2 = Tex_GetTextureDetails(textureIDs[1]);

	FMVVERTEX fmvVerts[4];

	// bottom left
	fmvVerts[0].x = x1;
	fmvVerts[0].y = y2;
	fmvVerts[0].z = 1.0f;
	fmvVerts[0].u1 = 0.0f;
	fmvVerts[0].v1 = (1.0f / tempTexture.realHeight) * tempTexture.height;

	fmvVerts[0].u2 = 0.0f;
	fmvVerts[0].v2 = (1.0f / tempTexture2.realHeight) * tempTexture2.height;

	fmvVerts[0].u3 = 0.0f;
	fmvVerts[0].v3 = (1.0f / tempTexture2.realHeight) * tempTexture2.height;

	// top left
	fmvVerts[1].x = x1;
	fmvVerts[1].y = y1;
	fmvVerts[1].z = 1.0f;
	fmvVerts[1].u1 = 0.0f;
	fmvVerts[1].v1 = 0.0f;

	fmvVerts[1].u2 = 0.0f;
	fmvVerts[1].v2 = 0.0f;

	fmvVerts[1].u3 = 0.0f;
	fmvVerts[1].v3 = 0.0f;

	// bottom right
	fmvVerts[2].x = x2;
	fmvVerts[2].y = y2;
	fmvVerts[2].z = 1.0f;
	fmvVerts[2].u1 = (1.0f / tempTexture.realWidth)  * tempTexture.width;
	fmvVerts[2].v1 = (1.0f / tempTexture.realHeight) * tempTexture.height;

	fmvVerts[2].u2 = (1.0f / tempTexture2.realWidth)  * tempTexture2.width;
	fmvVerts[2].v2 = (1.0f / tempTexture2.realHeight) * tempTexture2.height;

	fmvVerts[2].u3 = (1.0f / tempTexture2.realWidth)  * tempTexture2.width;
	fmvVerts[2].v3 = (1.0f / tempTexture2.realHeight) * tempTexture2.height;

	// top right
	fmvVerts[3].x = x2;
	fmvVerts[3].y = y1;
	fmvVerts[3].z = 1.0f;
	fmvVerts[3].u1 = (1.0f / tempTexture.realWidth) * tempTexture.width;
	fmvVerts[3].v1 = 0.0f;

	fmvVerts[3].u2 = (1.0f / tempTexture2.realWidth) * tempTexture2.width;
	fmvVerts[3].v2 = 0.0f;

	fmvVerts[3].u3 = (1.0f / tempTexture2.realWidth) * tempTexture2.width;
	fmvVerts[3].v3 = 0.0f;

	d3d.fmvDecl->Set();

	// set the YUV->RGB FMV shader
	d3d.effectSystem->SetActive(d3d.fmvEffect);

	// set orthographic projection
	d3d.effectSystem->SetVertexShaderConstant(d3d.fmvEffect, 0, CONST_MATRIX, &d3d.matOrtho);

	// set the texture
	for (size_t i = 0; i < textureIDs.size(); i++)
	{
		R_SetTexture(i, textureIDs[i]);
		ChangeTextureAddressMode(i, TEXTURE_CLAMP);
		ChangeFilteringMode(i, FILTERING_BILINEAR_OFF);
	}

	ChangeTranslucencyMode(TRANSLUCENCY_OFF);

#ifdef USE_D3D9   // drawn straight to the card from memory: Direct3D 9's own call, and R_DrawStripFromMemory with any other renderer
	LastError = d3d.lpD3DDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, &fmvVerts[0], sizeof(FMVVERTEX));
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		OutputDebugString("DrawPrimitiveUP failed\n");
	}
#else
	// only with the film's own shader pair: if it could not be made (its GLSL file missing, or not compiled), the renderer has said so once,
	// SetActive above changed nothing, and a draw would use the pair set last
	if (d3d.fmvDecl && d3d.fmvEffect != kNullEffectID)
	{
		R_DrawStripFromMemory(*d3d.fmvDecl, &fmvVerts[0], 2, sizeof(FMVVERTEX));
	}
#endif   // USE_D3D9
}

// DrawProgressBar: the part srcRect of a picture, at destRect on the screen, on the screen list (the loading bar).
void DrawProgressBar(const RECT &srcRect, const RECT &destRect, texID_t textureID)
{
	float x1 = WPos2DC(destRect.left);
	float y1 = HPos2DC(destRect.top);

	float x2 = WPos2DC(destRect.right);
	float y2 = HPos2DC(destRect.bottom);

	Texture thisTexture = Tex_GetTextureDetails(textureID);

	float RecipW = 1.0f / thisTexture.realWidth;
	float RecipH = 1.0f / thisTexture.realHeight;

	if (!orthoList->AddItem(4, textureID, TRANSLUCENCY_OFF, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
		return;
	}

	RCOLOR colour = RCOLOR_XRGB(255, 255, 255);

	// bottom left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((thisTexture.width - srcRect.left) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((thisTexture.height - srcRect.bottom) * RecipH);
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((thisTexture.width - srcRect.left) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((thisTexture.height - srcRect.top) * RecipH);
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((thisTexture.width - srcRect.right) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((thisTexture.height - srcRect.bottom) * RecipH);
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((thisTexture.width - srcRect.right) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((thisTexture.height - srcRect.top) * RecipH);
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// DrawTallFontCharacter: one letter of the tall font, from its place on the font's picture, white and as see-through as alpha (in
// 65536ths), on the screen list.
void DrawTallFontCharacter(uint32_t topX, uint32_t topY, texID_t textureID, uint32_t texU, uint32_t texV, uint32_t charWidth, uint32_t charHeight, uint32_t alpha)
{
	alpha = (alpha / 256);
	if (alpha > 255) {
		alpha = 255;
	}

	RCOLOR colour = RCOLOR_ARGB(alpha, 255, 255, 255);

	Texture tempTexture = Tex_GetTextureDetails(textureID);

	float RecipW = 1.0f / tempTexture.realWidth;
	float RecipH = 1.0f / tempTexture.realHeight;

	float x1 = WPos2DC(topX);
	float y1 = HPos2DC(topY);

	float x2 = WPos2DC(topX + charWidth);
	float y2 = HPos2DC(topY + charHeight);

	if ((/*d3d.supportsShaders*/1 ) && (!IsDemoVersion()))
	{
		R_SetTexture(0, textureID);
		R_SetTexture(1, AVPMENUGFX_CLOUDY);

		// set vertex declaration
		d3d.tallTextDecl->Set();

		// set orthographic projection shaders as active
		d3d.effectSystem->SetActive(d3d.tallTextEffect);

		// we need to pass these values as floats
		float CloakingPhaseF = static_cast<float>(CloakingPhase);
		float topXF = static_cast<float>(topX);

		d3d.effectSystem->SetVertexShaderConstant(d3d.tallTextEffect, 0, CONST_FLOAT,  &CloakingPhaseF);
		d3d.effectSystem->SetVertexShaderConstant(d3d.tallTextEffect, 1, CONST_MATRIX, &d3d.matOrtho);
		d3d.effectSystem->SetVertexShaderConstant(d3d.tallTextEffect, 2, CONST_FLOAT,  &topXF);

		ChangeTextureAddressMode(0, TEXTURE_CLAMP);
		ChangeTextureAddressMode(1, TEXTURE_WRAP);
		ChangeTranslucencyMode(TRANSLUCENCY_GLOWING);
		ChangeFilteringMode(0, FILTERING_BILINEAR_ON);
		ChangeFilteringMode(1, FILTERING_BILINEAR_ON);

		TALLFONT textQuad[4];

		// bottom left
		textQuad[0].x = x1;
		textQuad[0].y = y2;
		textQuad[0].z = 1.0f;
		textQuad[0].colour = colour;
		textQuad[0].u1 = (float)((texU) * RecipW);
		textQuad[0].v1 = (float)((texV + charHeight) * RecipH);

		textQuad[0].u2 = 0.0f;
		textQuad[0].v2 = 1.0f;

		// top left
		textQuad[1].x = x1;
		textQuad[1].y = y1;
		textQuad[1].z = 1.0f;
		textQuad[1].colour = colour;
		textQuad[1].u1 = (float)((texU) * RecipW);
		textQuad[1].v1 = (float)((texV) * RecipH);

		textQuad[1].u2 = 0.0f;
		textQuad[1].v2 = 0.0f;

		// bottom right
		textQuad[2].x = x2;
		textQuad[2].y = y2;
		textQuad[2].z = 1.0f;
		textQuad[2].colour = colour;
		textQuad[2].u1 = (float)((texU + charWidth) * RecipW);
		textQuad[2].v1 = (float)((texV + charHeight) * RecipH);

		textQuad[2].u2 = 1.0f;
		textQuad[2].v2 = 1.0f;

		// top right
		textQuad[3].x = x2;
		textQuad[3].y = y1;
		textQuad[3].z = 1.0f;
		textQuad[3].colour = colour;
		textQuad[3].u1 = (float)((texU + charWidth) * RecipW);
		textQuad[3].v1 = (float)((texV) * RecipH);

		textQuad[3].u2 = 1.0f;
		textQuad[3].v2 = 0.0f;

#ifdef USE_D3D9   // drawn straight to the card from memory: Direct3D 9's own call, and R_DrawStripFromMemory with any other renderer
		LastError = d3d.lpD3DDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, textQuad, sizeof(TALLFONT));
		if (FAILED(LastError)) 
		{
			OutputDebugString("DrawTallFontCharacter quad draw failed\n");
		}
#else
		// only with the tall letters' own shader pair: if it could not be made, the renderer has said so once, and a draw would use the pair set last
		if (d3d.tallTextDecl && d3d.tallTextEffect != kNullEffectID && !R_DrawStripFromMemory(*d3d.tallTextDecl, textQuad, 2, sizeof(TALLFONT)))
		{
			OutputDebugString("DrawTallFontCharacter quad draw failed\n");
		}
#endif   // USE_D3D9
	}
	else
	{
		if (!orthoList->AddItem(4, textureID, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
			return;
		}

		// bottom left
		orthoVertex[orthoVBOffset].x = x1;
		orthoVertex[orthoVBOffset].y = y2;
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = (float)((texU) * RecipW);
		orthoVertex[orthoVBOffset].v = (float)((texV + charHeight) * RecipH);
		orthoVBOffset++;

		// top left
		orthoVertex[orthoVBOffset].x = x1;
		orthoVertex[orthoVBOffset].y = y1;
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = (float)((texU) * RecipW);
		orthoVertex[orthoVBOffset].v = (float)((texV) * RecipH);
		orthoVBOffset++;

		// bottom right
		orthoVertex[orthoVBOffset].x = x2;
		orthoVertex[orthoVBOffset].y = y2;
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = (float)((texU + charWidth) * RecipW);
		orthoVertex[orthoVBOffset].v = (float)((texV + charHeight) * RecipH);
		orthoVBOffset++;

		// top right
		orthoVertex[orthoVBOffset].x = x2;
		orthoVertex[orthoVBOffset].y = y1;
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = (float)((texU + charWidth) * RecipW);
		orthoVertex[orthoVBOffset].v = (float)((texV) * RecipH);
		orthoVBOffset++;

		orthoList->CreateOrthoIndices(orthoIndex);
	}
}

// SetupFMVTexture: gives a film shown on a level's screen its 128 by 128 buffer of colours, and no sound.
void SetupFMVTexture(FMVTEXTURE *ftPtr)
{
	ftPtr->RGBBuffer = new uint8_t[128 * 128 * sizeof(uint32_t)];
	ftPtr->SoundVolume = 0;
}

// UpdateFMVTexture: the next frame of a film shown on a level's screen, copied into its picture only when it fits what the card made
// (FMVTexture_CopyFrame); a frame that does not fit leaves the picture as it was, and says so once.
void UpdateFMVTexture(FMVTEXTURE *ftPtr)
{
	assert(ftPtr);

	if (!ftPtr) {
		return;
	}

	if (!NextFMVTextureFrame(ftPtr)) {
	 	return;
	}

	uint32_t width = 0;
	uint32_t height = 0;
	Tex_GetDimensions(ftPtr->textureID, width, height);

	// what the card really made: its bits a texel, and its size, which can be more than was asked for (or less, at a card's limit)
	Texture const &made = Tex_GetTextureDetails(ftPtr->textureID);
	uint32_t const bitsPerPixel = made.bitsPerPixel;
	uint32_t const realWidth = made.realWidth;
	uint32_t const realHeight = made.realHeight;

	uint8_t *originalPtr = 0;
	uint32_t pitch = 0;

	if (!Tex_Lock(ftPtr->textureID, &originalPtr, &pitch, TextureLock_Discard))
	{
		// don't touch the pointer if the lock failed
		return;
	}

	// THE FRAME ONLY INTO A TEXTURE IT FITS (FMVTexture_CopyFrame checks each row against the lock's pitch and what the card made).
	// A refused one stays as it was, said once a run
	if (!FMVTexture_CopyFrame(ftPtr->RGBBuffer, width, height, originalPtr, pitch, bitsPerPixel, realWidth, realHeight))
	{
		static bool refusalSaid = false;

		if (!refusalSaid)
		{
			refusalSaid = true;
			LogString("film screen: texture " + std::to_string((unsigned long long)ftPtr->textureID) + " (" + std::to_string(width) + " x " + std::to_string(height) + ", made " +
				std::to_string(realWidth) + " x " + std::to_string(realHeight) + " at " + std::to_string(bitsPerPixel) + " bits a texel, locked rows of " + std::to_string(pitch) +
				" bytes) can't hold a film's frame, so nothing is drawn into it (said once a run)");
		}
	}

	Tex_Unlock(ftPtr->textureID);
}

// DrawFadeQuad: the whole screen in black, as see-through as alpha (in 65536ths), on the screen list (the fades).
void DrawFadeQuad(uint32_t topX, uint32_t topY, uint32_t alpha)
{
	alpha = alpha / 256;
	if (alpha > 255) {
		alpha = 255;
	}

	RCOLOR colour = RCOLOR_ARGB(alpha,0,0,0);

	if (!orthoList->AddItem(4, NO_TEXTURE, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = 1.0f;;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// DrawFontQuad: one letter of a font at its place on the screen, from the corners of its place on the picture (uvArray).
void DrawFontQuad(uint32_t x, uint32_t y, uint32_t charWidth, uint32_t charHeight, texID_t textureID, float *uvArray, uint32_t colour, enum TRANSLUCENCY_TYPE translucencyType)
{
	float x1 = WPos2DC(x);
	float y1 = HPos2DC(y);

	float x2 = WPos2DC(x + charWidth);
	float y2 = HPos2DC(y + charHeight);

	if (!orthoList->AddItem(4, textureID, translucencyType, FILTERING_BILINEAR_OFF, TEXTURE_CLAMP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = uvArray[0];
	orthoVertex[orthoVBOffset].v = uvArray[1];
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = uvArray[2];
	orthoVertex[orthoVBOffset].v = uvArray[3];
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = uvArray[4];
	orthoVertex[orthoVBOffset].v = uvArray[5];
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = uvArray[6];
	orthoVertex[orthoVBOffset].v = uvArray[7];
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// DrawQuad: a picture, whole, at a place and size on the screen, in a colour, on the screen list.
void DrawQuad(uint32_t x, uint32_t y, uint32_t width, uint32_t height, texID_t textureID, uint32_t colour, enum TRANSLUCENCY_TYPE translucencyType)
{
	float x1 = WPos2DC(x);
	float y1 = HPos2DC(y);

	float x2 = WPos2DC(x + width);
	float y2 = HPos2DC(y + height);

	Texture tempTexture = Tex_GetTextureDetails(textureID);

	if (!orthoList->AddItem(4, textureID, translucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = (1.0f / tempTexture.realHeight) * tempTexture.height;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (1.0f / tempTexture.realWidth) * tempTexture.width;
	orthoVertex[orthoVBOffset].v = (1.0f / tempTexture.realHeight) * tempTexture.height;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (1.0f / tempTexture.realWidth) * tempTexture.width;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// See renderer.h: DrawQuad, with filtering off. (Added 2026-11-16 for the AvP port.)
void DrawQuadSharp(uint32_t x, uint32_t y, uint32_t width, uint32_t height, texID_t textureID, uint32_t colour, enum TRANSLUCENCY_TYPE translucencyType)
{
	float x1 = WPos2DC(x);
	float y1 = HPos2DC(y);

	float x2 = WPos2DC(x + width);
	float y2 = HPos2DC(y + height);

	Texture tempTexture = Tex_GetTextureDetails(textureID);

	if (!orthoList->AddItem(4, textureID, translucencyType, FILTERING_BILINEAR_OFF, TEXTURE_CLAMP)) {
		return;
	}

	float const u = (1.0f / tempTexture.realWidth) * tempTexture.width;
	float const v = (1.0f / tempTexture.realHeight) * tempTexture.height;
	float const xs[4] = { x1, x1, x2, x2 };
	float const ys[4] = { y2, y1, y2, y1 };
	float const us[4] = { 0.0f, 0.0f, u, u };
	float const vs[4] = { v, 0.0f, v, 0.0f };

	// bottom left, top left, bottom right, top right: as DrawQuad
	for (int corner = 0; corner < 4; corner++)
	{
		orthoVertex[orthoVBOffset].x = xs[corner];
		orthoVertex[orthoVBOffset].y = ys[corner];
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = us[corner];
		orthoVertex[orthoVBOffset].v = vs[corner];
		orthoVBOffset++;
	}

	orthoList->CreateOrthoIndices(orthoIndex);
}

// DrawAlphaMenuQuad: a menu's picture at its own size, white and as see-through as alpha (in 65536ths).
void DrawAlphaMenuQuad(uint32_t topX, uint32_t topY, texID_t textureID, uint32_t alpha)
{
	// textures actual height/width (whether it's non power of two or not)
	uint32_t textureWidth, textureHeight;
	Tex_GetDimensions(textureID, textureWidth, textureHeight);

	alpha = (alpha / 256);
	if (alpha > 255) {
		alpha = 255;
	}

	DrawQuad(topX, topY, textureWidth, textureHeight, textureID, RCOLOR_ARGB(alpha, 255, 255, 255), TRANSLUCENCY_GLOWING);
}

// DrawMenuTextGlow: the glow behind a menu's text: its left end, its middle stretched size times, and its right end.
void DrawMenuTextGlow(uint32_t topLeftX, uint32_t topLeftY, uint32_t size, uint32_t alpha)
{
	uint32_t textureWidth  = 0;
	uint32_t textureHeight = 0;

	if (alpha > ONE_FIXED) { // ONE_FIXED = 65536
		alpha = ONE_FIXED;
	}

	alpha = (alpha / 256);
	if (alpha > 255) {
		alpha = 255;
	}

	// textures original resolution (if it's a non power of 2, these will be the non power of 2 values)
	Tex_GetDimensions(AVPMENUGFX_GLOWY_LEFT, textureWidth, textureHeight);

	// do the text alignment justification
	topLeftX -= textureWidth;

	DrawQuad(topLeftX, topLeftY, textureWidth, textureHeight, AVPMENUGFX_GLOWY_LEFT, RCOLOR_ARGB(alpha, 255, 255, 255), TRANSLUCENCY_GLOWING);

	// now do the middle section
	topLeftX += textureWidth;

	Tex_GetDimensions(AVPMENUGFX_GLOWY_MIDDLE, textureWidth, textureHeight);

	DrawQuad(topLeftX, topLeftY, textureWidth * size, textureHeight, AVPMENUGFX_GLOWY_MIDDLE, RCOLOR_ARGB(alpha, 255, 255, 255), TRANSLUCENCY_GLOWING);

	// now do the right section
	topLeftX += textureWidth * size;

	Tex_GetDimensions(AVPMENUGFX_GLOWY_RIGHT, textureWidth, textureHeight);

	DrawQuad(topLeftX, topLeftY, textureWidth, textureHeight, AVPMENUGFX_GLOWY_RIGHT, RCOLOR_ARGB(alpha, 255, 255, 255), TRANSLUCENCY_GLOWING);
}

// DrawSmallMenuCharacter: one letter of the small menu font (aa_font), in a colour, from its place on the font's picture; nothing
// when the font's picture is missing.
void DrawSmallMenuCharacter(uint32_t topX, uint32_t topY, uint32_t texU, uint32_t texV, uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha)
{
	alpha = (alpha / 256);
	red   = (red   / 256);
	green = (green / 256);
	blue  = (blue  / 256);

	// clamp if needed
	if (alpha > 255) alpha = 255;
	if (red   > 255) red   = 255;
	if (green > 255) green = 255;
	if (blue  > 255) blue  = 255;

	RCOLOR colour = RCOLOR_ARGB(alpha, 255, 255, 255);

	uint32_t font_height = HUD_FONT_HEIGHT;
	uint32_t font_width  = HUD_FONT_WIDTH;

	// aa_font.bmp is 256 x 256
	uint32_t textureWidth  = 0;
	uint32_t textureHeight = 0;

	Tex_GetDimensions(AAFontImageNumber, textureWidth, textureHeight);

	// the font texture is missing or empty: draw nothing rather than inf/NaN texture coordinates
	if (textureWidth == 0 || textureHeight == 0) {
		return;
	}

	float RecipW = 1.0f / textureWidth; // 0.00390625
	float RecipH = 1.0f / textureHeight;

	float x1 = WPos2DC(topX);
	float y1 = HPos2DC(topY);

	float x2 = WPos2DC(topX + font_width);
	float y2 = HPos2DC(topY + font_height);

	if (!orthoList->AddItem(4, AAFontImageNumber, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((texU) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((texV + font_height) * RecipH);
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = x1;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((texU) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((texV) * RecipH);
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((texU + font_height) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((texV + font_height) * RecipH);
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = x2;
	orthoVertex[orthoVBOffset].y = y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = (float)((texU + font_width) * RecipW);
	orthoVertex[orthoVBOffset].v = (float)((texV) * RecipH);
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// TransformToViewspace: turns a point of the world into the view, by the renderer's view (d3d.matView).
void TransformToViewspace(VECTORCHF *vector)
{
	R_VECTOR3 output;
	R_VECTOR3 input(vector->vx, vector->vy, vector->vz);

	R_Vec3TransformCoord(&output, &input, &d3d.matView);

	vector->vx = output.x;
	vector->vy = output.y;
	vector->vz = output.z;
}

// The level editor's polygon view distance (R_SetEditorFarPlane, renderer.h): 0 is the game's own farthest, zFar
static float editorFarPlane = 0.0f;

// R_SetEditorFarPlane: the level editor's farthest distance; anything not between zNear and zFar means the game's own.
void R_SetEditorFarPlane(float millimetres)
{
	editorFarPlane = (millimetres > zNear && millimetres < zFar) ? millimetres : 0.0f;
}

// UpdateProjectionMatrix: the renderer's projection: the field of view times CameraZoomScale, the window's or the editor's box's
// shape, stretched by p and o, from zNear to zFar (or the editor's far plane, when it set one).
void UpdateProjectionMatrix()
{
	// manually generate the perspective matrix as per http://msdn.microsoft.com/en-us/library/bb205350(VS.85).aspx
	float fovY = R_ToRadian(d3d.fieldOfView * CameraZoomScale);

	// THE ASPECT IS THE BOX'S WHILE THE LEVEL EDITOR DRAWS INTO ONE (Modified 2026-12-14 for the AvP port): every view the editor draws in a box of
	// its window (its 3D view, the Sky Map's ground inset) is set up again here before it is drawn (TranslationSetup), and this took the whole
	// window's width to height, so a box of another shape drew its world and its sky stretched: a round planet in a 606 by 454 inset of an 1800
	// by 720 window came out 0.53 as wide as tall (1.335 over 2.5). The box's own shape now, as R_SetEditorMainViewport sets it; the game itself never draws
	// into a box, so a player's view is the window's as before
	bool const inABox = editorMainBoxOn && editorMainBox[2] > 0 && editorMainBox[3] > 0;
	float aspect = inABox ? (float)editorMainBox[2] / (float)editorMainBox[3] : (float)ScreenDescriptorBlock.SDB_Width / (float)ScreenDescriptorBlock.SDB_Height;
	float yScale = cot(fovY/2.0f);

	float originalYScale = yScale;
	yScale *= p;

	float xScale = originalYScale / aspect;
	aspect /= p;

	xScale *= o;

	// column 1
	d3d.matProjection._11 = xScale;
	d3d.matProjection._21 = 0.0f;
	d3d.matProjection._31 = 0.0f;
	d3d.matProjection._41 = 0.0f;

	// column 2
	d3d.matProjection._12 = 0.0f;
	d3d.matProjection._22 = yScale;
	d3d.matProjection._32 = 0.0f;
	d3d.matProjection._42 = 0.0f;

	// column 3
	d3d.matProjection._13 = 0.0f;
	d3d.matProjection._23 = 0.0f;
	d3d.matProjection._33 = zFar/(zFar-zNear);
	d3d.matProjection._43 = -zNear*zFar/(zFar-zNear);

	// The level editor's polygon view distance: the far plane at the view distance, so what is past it is cut away polygon by polygon (inteng's hazing bit 0x100 with
	// VDB_H1 = VDB_H2 = the view distance). The game never sets it.
	if (editorFarPlane > 0.0f)
	{
		d3d.matProjection._33 = editorFarPlane/(editorFarPlane-zNear);
		d3d.matProjection._43 = -zNear*editorFarPlane/(editorFarPlane-zNear);
	}

	// column 4
	d3d.matProjection._14 = 0.0f;
	d3d.matProjection._24 = 0.0f;
	d3d.matProjection._34 = 1.0f;
	d3d.matProjection._44 = 0.0f;
}

// UpdateViewMatrix: the renderer's view (d3d.matView) from the game's ViewMatrix, its three ways made square to one another.
void UpdateViewMatrix(float *viewMat)
{	
	/*
	 * 09/11/11
	 * We inverted vecFront's Y component because vecUp is upside down (VecUp points to -Y).
	 * We forgot to invert vecRight's Y component, an error that could only be noticed with 
	 * the alien climbing a wall and looking to the Up axis relative to that wall. The error 
	 * was due the different axis between world player orientation and local camera matrix.
	 */ 
	R_VECTOR3 vecRight	(viewMat[0], -viewMat[1], viewMat[2]);
	R_VECTOR3 vecUp		(viewMat[4],  viewMat[5], viewMat[6]);
	R_VECTOR3 vecFront	(viewMat[8], -viewMat[9], viewMat[10]);
	R_VECTOR3 vecPosition (viewMat[3], -viewMat[7], viewMat[11]);

	R_Vec3Normalize(&vecFront, &vecFront);

	R_Vec3Cross(&vecUp, &vecFront, &vecRight);
	R_Vec3Normalize(&vecUp, &vecUp);

	R_Vec3Cross(&vecRight, &vecUp, &vecFront);
	R_Vec3Normalize(&vecRight, &vecRight);

	// right
	d3d.matView._11 = vecRight.x;
	d3d.matView._21 = vecRight.y;
	d3d.matView._31 = vecRight.z;

	// up
	d3d.matView._12 = vecUp.x;
	d3d.matView._22 = vecUp.y;
	d3d.matView._32 = vecUp.z;

	// front
	d3d.matView._13 = vecFront.x;
	d3d.matView._23 = vecFront.y;
	d3d.matView._33 = vecFront.z;

	// 4th
	d3d.matView._14 = 0.0f;
	d3d.matView._24 = 0.0f;
	d3d.matView._34 = 0.0f;
	d3d.matView._44 = 1.0f;

	d3d.matView._41 = -R_Vec3Dot(&vecPosition, &vecRight);
	d3d.matView._42 = -R_Vec3Dot(&vecPosition, &vecUp);
	d3d.matView._43 = -R_Vec3Dot(&vecPosition, &vecFront);
}

// DrawCoronas: writes this frame's glows (coronaArray) into the glows' screen list, four corners each from the special effects'
// picture, with depth writing off around them, then empties coronaArray.
void DrawCoronas()
{
	if (!coronaArray.size()) {
		return;
	}

	uint32_t numVertsBackup = RenderPolygon.NumberOfVertices;

	RCOLOR colour;

	uint32_t texWidth, texHeight;
	Tex_GetDimensions(SpecialFXImageNumber, texWidth, texHeight);

	float RecipW = 1.0f / (float) texWidth;
	float RecipH = 1.0f / (float) texHeight;

	// set a command to disable z-writes. The coronas go on their own list, drawn before the gun (#178: see ExecuteBuffer)
	coronaList->AddCommand(kCommandZWriteDisable);

	for (size_t i = 0; i < coronaArray.size(); i++)
	{
		PARTICLE_DESC *particleDescPtr = &ParticleDescription[coronaArray[i].particle.ParticleID];

		renderCorona &thisCorona = coronaArray[i];

		assert (thisCorona.numVerts == 4);

		if (particleDescPtr->IsLit && !(thisCorona.particle.ParticleID == PARTICLE_ALIEN_BLOOD && CurrentVisionMode == VISION_MODE_PRED_SEEALIENS))
		{
			int intensity = LightIntensityAtPoint(&thisCorona.particle.Position);
			if (thisCorona.particle.ParticleID == PARTICLE_SMOKECLOUD || thisCorona.particle.ParticleID == PARTICLE_ANDROID_BLOOD)
			{
				colour = RGBA_MAKE
						(
							MUL_FIXED(intensity, thisCorona.particle.ColourComponents.Red),
							MUL_FIXED(intensity, thisCorona.particle.ColourComponents.Green),
							MUL_FIXED(intensity, thisCorona.particle.ColourComponents.Blue),
							thisCorona.particle.ColourComponents.Alpha
						);
			}
			else
			{
				colour = RGBA_MAKE
						(
							MUL_FIXED(intensity, particleDescPtr->RedScale[CurrentVisionMode]),
							MUL_FIXED(intensity, particleDescPtr->GreenScale[CurrentVisionMode]),
							MUL_FIXED(intensity, particleDescPtr->BlueScale[CurrentVisionMode]),
							particleDescPtr->Alpha
						);
			}
		}
		else
		{
			colour = thisCorona.particle.Colour;
		}

		if (RAINBOWBLOOD_CHEATMODE)
		{
			colour = RGBA_MAKE
						(
							FastRandom()&255,
							FastRandom()&255,
							FastRandom()&255,
							particleDescPtr->Alpha
						);
		}

		// transform our coronas worldview position into projection then viewport space
		R_VECTOR3 transformedPoint;

		transformedPoint.x = thisCorona.coronaPoint.vx;
		transformedPoint.y = thisCorona.coronaPoint.vy;
		transformedPoint.z = thisCorona.coronaPoint.vz;

		float centreX = transformedPoint.x / transformedPoint.z;
		float centreY = transformedPoint.y / transformedPoint.z;

		R_MATRIX finalMatrix = d3d.matProjection * d3d.matViewPort;

		// already view transformed, do projection transform and viewport transform
		R_Vec3TransformCoord(&transformedPoint, &transformedPoint, &finalMatrix);

		// generate the quad around this point
		uint32_t size = 100;

		uint32_t sizeX = (ScreenDescriptorBlock.SDB_Width / 100) * 10;
		uint32_t sizeY = sizeX;//(ScreenDescriptorBlock.SDB_Height / 100) * 11;

		if (!coronaList->AddItem(4, SpecialFXImageNumber, (enum TRANSLUCENCY_TYPE)particleDescPtr->TranslucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
			continue; // no room for this one, and the end of this function still has to run
		}

		// bottom left
		orthoVertex[orthoVBOffset].x = WPos2DC(transformedPoint.x - sizeX);
		orthoVertex[orthoVBOffset].y = HPos2DC(transformedPoint.y + sizeY);
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = 192.0f * RecipW;
		orthoVertex[orthoVBOffset].v = 63.0f * RecipH;
		orthoVBOffset++;

		// top left
		orthoVertex[orthoVBOffset].x = WPos2DC(transformedPoint.x - sizeX);
		orthoVertex[orthoVBOffset].y = HPos2DC(transformedPoint.y - sizeY);
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = 192.0f * RecipW;
		orthoVertex[orthoVBOffset].v = 0.0f * RecipH;
		orthoVBOffset++;

		// bottom right
		orthoVertex[orthoVBOffset].x = WPos2DC(transformedPoint.x + sizeX);
		orthoVertex[orthoVBOffset].y = HPos2DC(transformedPoint.y + sizeY);
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = 255.0f * RecipW;
		orthoVertex[orthoVBOffset].v = 63.0f * RecipH;
		orthoVBOffset++;

		// top right
		orthoVertex[orthoVBOffset].x = WPos2DC(transformedPoint.x + sizeX);
		orthoVertex[orthoVBOffset].y = HPos2DC(transformedPoint.y - sizeY);
		orthoVertex[orthoVBOffset].z = 1.0f;
		orthoVertex[orthoVBOffset].colour = colour;
		orthoVertex[orthoVBOffset].u = 255.0f * RecipW;
		orthoVertex[orthoVBOffset].v = 0.0f * RecipH;
		orthoVBOffset++;

		coronaList->CreateOrthoIndices(orthoIndex);
	}

	coronaArray.clear();

	// set a command to enable z-writes
	coronaList->AddCommand(kCommandZWriteEnable);

	// restore RenderPolygon.NumberOfVertices value...
	RenderPolygon.NumberOfVertices = numVertsBackup;
}

// DrawParticles: writes the particles kept this frame into the particles' list, a kind of see-through at a time, with depth writing off
// around them, then empties the buckets.
void DrawParticles()
{
	if (!particleBucket.size()) {
		return;
	}

	// set command to disable z-writes
	particleList->AddCommand(kCommandZWriteDisable);

	// loop particles and add them to vertex buffer
	for (size_t i = 0; i < NUM_TRANSLUCENCY_TYPES; i++)
	{
		for (size_t j = 0; j < particleBucket[i].size(); j++)
		{
			D3D_Particle_Output(&particleBucket[i][j].particle, &particleBucket[i][j].vertices[0]);
		}
	}

	// set command to disable z-writes
	particleList->AddCommand(kCommandZWriteEnable);

	for (size_t i = 0; i < NUM_TRANSLUCENCY_TYPES; i++)
	{
		particleBucket[i].clear();
	}
}

// Notes where a polygon on the game's list goes, for the NORMAL LINES view, which comes before the numbers are handed to the card. Only for what the surface pass draws again: solid polygons that aren't the
// weapon. It has one limit, for what's on the list at once, and what doesn't fit is said in the log. See normal_lines.h.
static void NoteCornersForNormalLines(const RENDERVERTEX *corners, uint32_t count, int translucency)
{
	if (!NormalLinesOn || gunLayer || translucency != TRANSLUCENCY_OFF)
	{
		return;
	}

	if (normalLinesPolygons.size() >= kNormalLinesMostPolygons || normalLinesCorners.size() / 3 + count > kNormalLinesMostCorners)
	{
		normalLinesNotNoted++;
		return;
	}

	NormalLinesPolygon polygon = { (uint32_t)vb, count, (uint32_t)(normalLinesCorners.size() / 3), -1, -1, false };

	ToyShadows_WhatIsBeingDrawn(&polygon.shapeNumber, &polygon.behaviour, &polygon.hasPolygonList);
	normalLinesPolygons.push_back(polygon);

	// the same three sums as the game's list, below
	for (uint32_t i = 0; i < count; i++)
	{
		normalLinesCorners.push_back((float)corners[i].X);
		normalLinesCorners.push_back((float)-corners[i].Y);
		normalLinesCorners.push_back((float)corners[i].Z);
	}
}

// Writes down a polygon's normals, if it goes in the surface pictures. Only a real polygon of the shape being drawn has normals to look up,
// and shapePolygon is its place in that shape. The other callers make their polygons up on the spot, like an explosion's, and those have no
// corner numbers, so they leave it at -1. A see-through polygon can be drawn long after its shape, when the shape's normals are no longer
// the current ones. It never reaches the pictures, and nor does the weapon, so neither needs a normal.
static void WriteSurfaceNormals(const POLYHEADER *polygon, int shapePolygon)
{
	if (shapePolygon >= 0 && !gunLayer && RenderPolygon.TranslucencyMode == TRANSLUCENCY_OFF)
	{
		SurfaceNormals_WritePolygon(polygon, shapePolygon, vb, RenderPolygon.NumberOfVertices);
	}
}

// How many of a polygon's corner numbers make one texel of its picture. An animated texture's corners come from CreateTxAnimUVArray
// (kshape.cpp) in 16.16 fixed point, 65536 to a texel, so that a flowing one can move by less than a texel at a time, as it did in 1999.
// Every other polygon's are whole texels. See texture_animation.h (#97).
static float CornerNumbersPerTexel(const POLYHEADER *polygon)
{
	return (polygon->PolyFlags & iflag_txanim) ? 65536.0f : 1.0f;
}

// D3D_ZBufferedGouraudTexturedPolygon_Output: writes one textured polygon (the level's, an object's or the gun's: weaponList while
// gunLayer is on) into the main list, its corners' light through the brightness table; draws the lists first when there is no room.
void D3D_ZBufferedGouraudTexturedPolygon_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr, int shapePolygon)
{
	// bjd - This is the function responsible for drawing level geometry and the players weapon
	if (!mainList->Check(RenderPolygon.NumberOfVertices)) {
		FlushLists();
	}

	texID_t textureID = (inputPolyPtr->PolyColour & ClrTxDefn);

	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	float RecipW = 1.0f / ((float)texWidth * CornerNumbersPerTexel(inputPolyPtr));
	float RecipH = 1.0f / ((float)texHeight * CornerNumbersPerTexel(inputPolyPtr));

	EditorMarkKeeping const keeping(!gunLayer, RenderPolygon.NumberOfVertices);   // the level editor's lit looks only: never in the game

	if (gunLayer) {
		if (!weaponList->AddItem(RenderPolygon.NumberOfVertices, textureID, RenderPolygon.TranslucencyMode)) {
			return;
		}
	} else {
		if (!mainList->AddItem(RenderPolygon.NumberOfVertices, textureID, RenderPolygon.TranslucencyMode)) {
			return;
		}
	}

	WriteSurfaceNormals(inputPolyPtr, shapePolygon);
	NoteCornersForNormalLines(renderVerticesPtr, RenderPolygon.NumberOfVertices, RenderPolygon.TranslucencyMode);

	// THE SUN ON THE GUN (a first look): on a frame the sun lights the gun, its list is drawn with lightGunSun.psh, and a solid polygon of the
	// gun carries how squarely each corner faces the sun in its specular colour's alpha, which the game never used (always 0). Every other
	// polygon keeps 0 there, because pixel.psh adds that alpha to the picture's own. So a see-through part of the gun (a glow, a muzzle
	// flash) gets no facing, but it is in the same list: outdoors it still gets the shade's share, and is that much brighter in open
	// shade. A limit of this first look, for the look on screen to judge
	bool const gunInTheSun = gunLayer && GunSunIsLitThisFrame();
	bool const facesTheSun = gunInTheSun && RenderPolygon.TranslucencyMode == TRANSLUCENCY_OFF;

	gunListFacesTheSun = gunListFacesTheSun || gunInTheSun;

	for (uint32_t i = 0; i < RenderPolygon.NumberOfVertices; i++)
	{
		RENDERVERTEX *vertices = &renderVerticesPtr[i];

		mainVertex[vb].x = (float)vertices->X;
		mainVertex[vb].y = (float)-vertices->Y;
		mainVertex[vb].z = (float)vertices->Z;

		// gamma testing
//		mainVertex[vb].color = RGBA_MAKE(vertices->R, vertices->G, vertices->B, vertices->A);
//		mainVertex[vb].specular = RGBA_MAKE(vertices->SpecularR, vertices->SpecularG, vertices->SpecularB, /*255*/0);

		mainVertex[vb].color = RGBA_MAKE(GammaValues[vertices->R], GammaValues[vertices->G], GammaValues[vertices->B], vertices->A);
		mainVertex[vb].specular = RGBA_MAKE(GammaValues[vertices->SpecularR], GammaValues[vertices->SpecularG], GammaValues[vertices->SpecularB], facesTheSun ? vertices->SunFacing : 0);

		// The middle of the texel the corner names, as the 1999 Direct3D code had it: see texel_centre.h (#148)
		mainVertex[vb].u = TexelCentre(vertices->U, 1.0f, RecipW);
		mainVertex[vb].v = TexelCentre(vertices->V, 1.0f, RecipH);
		vb++;
	}

	if (gunLayer) {
		weaponList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);
	} else {
		mainList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);
	}

	// The level editor's lit looks: the marked polygon kept for its mark at the end of the frame, its corners where they were just written, in the colour the unlit
	// view gives every corner (full bright: VertexIntensity_FullBright, kshape.cpp, then the same gamma as above)
	if (keeping.Keeps())
	{
		EditorKeptMarkLook const look = { textureID, RenderPolygon.TranslucencyMode, FILTERING_BILINEAR_ON, TEXTURE_WRAP, RenderListTintColour };

		editorKeptMarks.Keep(look, RenderPolygon.NumberOfVertices, [&](uint32_t i) {
			RENDERVERTEX const *const corner = &renderVerticesPtr[i];
			D3DLVERTEX kept;

			kept.x = (float)corner->X;
			kept.y = (float)-corner->Y;
			kept.z = (float)corner->Z;
			kept.color = RGBA_MAKE(GammaValues[255], GammaValues[255], GammaValues[255], corner->A);
			kept.specular = RGBA_MAKE(GammaValues[0], GammaValues[0], GammaValues[0], 0);
			kept.u = TexelCentre(corner->U, 1.0f, RecipW);
			kept.v = TexelCentre(corner->V, 1.0f, RecipH);
			return kept;
		});
	}
}

// D3D_ZBufferedGouraudPolygon_Output: the same for a polygon with no picture (the Predator's targeting triangle, for one).
void D3D_ZBufferedGouraudPolygon_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr, int shapePolygon)
{
	// responsible for drawing predators lock on triangle, for one
	if (!mainList->Check(RenderPolygon.NumberOfVertices)) {
		FlushLists();
	}

	// Take header information
	int32_t flags = inputPolyPtr->PolyFlags;

	EditorMarkKeeping const keeping(!gunLayer, RenderPolygon.NumberOfVertices);   // the level editor's lit looks only: never in the game

	if (!mainList->AddItem(RenderPolygon.NumberOfVertices, NO_TEXTURE, RenderPolygon.TranslucencyMode)) {
		return;
	}

	// With no texture, this reads the white one, so the surface pictures hold it as white. It's still a real surface, and the lights left out
	// of the game's lighting for its shape are added from those pictures.
	WriteSurfaceNormals(inputPolyPtr, shapePolygon);
	NoteCornersForNormalLines(renderVerticesPtr, RenderPolygon.NumberOfVertices, RenderPolygon.TranslucencyMode);

	for (uint32_t i = 0; i < RenderPolygon.NumberOfVertices; i++)
	{
		RENDERVERTEX *vertices = &renderVerticesPtr[i];

		mainVertex[vb].x = (float)vertices->X;
		mainVertex[vb].y = (float)-vertices->Y;
		mainVertex[vb].z = (float)vertices->Z;

		if (RenderListLinesNow)
		{
			mainVertex[vb].color = RGBA_MAKE(255, 255, 255, 255);   // the level editor's polygon whose picture isn't known: a WHITE line, as inteng draws it (its colour word is 0xffffffff)
		}
		else if (flags & iflag_transparent)
		{
	  		mainVertex[vb].color = RGBA_MAKE(vertices->R, vertices->G, vertices->B, vertices->A);
		}
		else
		{
			mainVertex[vb].color = RGBA_MAKE(vertices->R, vertices->G, vertices->B, 255);
		}

		mainVertex[vb].specular = RGBA_MAKE(0, 0, 0, 0);
		mainVertex[vb].u = 0.0f;
		mainVertex[vb].v = 0.0f;
		vb++;
	}

	mainList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);

	// The level editor's lit looks: the marked polygon kept for its mark at the end of the frame, in the colour the unlit view gives it (full bright, as above)
	if (keeping.Keeps())
	{
		EditorKeptMarkLook const look = { NO_TEXTURE, RenderPolygon.TranslucencyMode, FILTERING_BILINEAR_ON, TEXTURE_WRAP, RenderListTintColour };

		editorKeptMarks.Keep(look, RenderPolygon.NumberOfVertices, [&](uint32_t i) {
			RENDERVERTEX const *const corner = &renderVerticesPtr[i];
			D3DLVERTEX kept;

			kept.x = (float)corner->X;
			kept.y = (float)-corner->Y;
			kept.z = (float)corner->Z;
			kept.color = RGBA_MAKE(255, 255, 255, (flags & iflag_transparent) ? corner->A : 255);
			kept.specular = RGBA_MAKE(0, 0, 0, 0);
			kept.u = 0.0f;
			kept.v = 0.0f;
			return kept;
		});
	}
}

// D3D_PredatorThermalVisionPolygon_Output: writes a polygon of the heat vision, solid and with no picture, in the corners' own colours.
void D3D_PredatorThermalVisionPolygon_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr)
{
	if (!mainList->Check(RenderPolygon.NumberOfVertices)) {
		FlushLists();
	}

	if (!mainList->AddItem(RenderPolygon.NumberOfVertices, NO_TEXTURE, TRANSLUCENCY_OFF)) {
		return;
	}

	NoteCornersForNormalLines(renderVerticesPtr, RenderPolygon.NumberOfVertices, TRANSLUCENCY_OFF);

	for (uint32_t i = 0; i < RenderPolygon.NumberOfVertices; i++)
	{
		RENDERVERTEX *vertices = &renderVerticesPtr[i];

		mainVertex[vb].x = (float)vertices->X;
		mainVertex[vb].y = (float)-vertices->Y;
		mainVertex[vb].z = (float)vertices->Z;

		mainVertex[vb].color = RGBA_MAKE(vertices->R, vertices->G, vertices->B, vertices->A);
		mainVertex[vb].specular = RCOLOR_ARGB(0,0,0,0);
		mainVertex[vb].u = 0.0f;
		mainVertex[vb].v = 0.0f;
		vb++;
	}

	mainList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);
}

// D3D_ZBufferedCloakedPolygon_Output: writes a cloaked body's textured polygon, see-through by its corners' alpha.
void D3D_ZBufferedCloakedPolygon_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr)
{
	if (!mainList->Check(RenderPolygon.NumberOfVertices)) {
		FlushLists();
	}

	// We assume bit 15 (TxLocal) HAS been
	// properly cleared this time...
	texID_t textureID = (inputPolyPtr->PolyColour & ClrTxDefn);

	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	// an animated polygon's corners are in 16.16 (see CornerNumbersPerTexel)
	float RecipW = 1.0f / ((float)texWidth * CornerNumbersPerTexel(inputPolyPtr));
	float RecipH = 1.0f / ((float)texHeight * CornerNumbersPerTexel(inputPolyPtr));

//	mainList->AddItem(RenderPolygon.NumberOfVertices, textureID, TRANSLUCENCY_NORMAL);
	if (gunLayer) {
		if (!weaponList->AddItem(RenderPolygon.NumberOfVertices, textureID, TRANSLUCENCY_NORMAL)) {
			return;
		}
	} else {
		if (!mainList->AddItem(RenderPolygon.NumberOfVertices, textureID, TRANSLUCENCY_NORMAL)) {
			return;
		}
	}

	for (uint32_t i = 0; i < RenderPolygon.NumberOfVertices; i++)
	{
		RENDERVERTEX *vertices = &renderVerticesPtr[i];

		mainVertex[vb].x = (float)vertices->X;
		mainVertex[vb].y = (float)-vertices->Y;
		mainVertex[vb].z = (float)vertices->Z;

	   	mainVertex[vb].color = RGBA_MAKE(vertices->R, vertices->G, vertices->B, vertices->A);
		mainVertex[vb].specular = RGBA_MAKE(0,0,0,/*255*/0);

		// The middle of the texel the corner names, as for every textured polygon: see texel_centre.h (#148)
		mainVertex[vb].u = TexelCentre(vertices->U, 1.0f, RecipW);
		mainVertex[vb].v = TexelCentre(vertices->V, 1.0f, RecipH);
		vb++;
	}

//	mainList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);

	if (gunLayer) {
		weaponList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);
	} else {
		mainList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);
	}
}

// D3D_Rectangle: a plain rectangle on the screen, in a colour and as see-through as a (the HUD).
void D3D_Rectangle(int x0, int y0, int x1, int y1, int r, int g, int b, int a)
{
	float new_x1 = WPos2DC(x0);
	float new_y1 = HPos2DC(y0);

	float new_x2 = WPos2DC(x1);
	float new_y2 = HPos2DC(y1);

	if (!orthoList->AddItem(4, NO_TEXTURE, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = new_x1;
	orthoVertex[orthoVBOffset].y = new_y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(r,g,b,a);
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = new_x1;
	orthoVertex[orthoVBOffset].y = new_y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(r,g,b,a);
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = new_x2;
	orthoVertex[orthoVBOffset].y = new_y2;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(r,g,b,a);
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = new_x2;
	orthoVertex[orthoVBOffset].y = new_y1;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(r,g,b,a);
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// D3D_HUDQuad_Output: a HUD picture on four corners of the screen, glowing, with the filtering asked for. An unfiltered one has its texture places moved, along
// each side, half a step from its texels' edges, where Direct3D 9 and OpenGL chose different texels (hud_texel.h; changed 2026-12-29 for the AvP port)
void D3D_HUDQuad_Output(texID_t textureID, struct VertexTag *quadVerticesPtr, uint32_t colour, enum FILTERING_MODE_ID filteringType)
{
	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	float RecipW = 1.0f / texWidth;
	float RecipH = 1.0f / texHeight;
	float shiftU = 0.0f, shiftV = 0.0f;

	// AN UNFILTERED QUAD: each side's shift from where its corners lie on the screen, as WPos2DC and HPos2DC put them (hud_texel.h). Only a quad lying square
	// on the screen, its first corner top left and its second top right, as the HUD's are; any other is left as it was
	if (filteringType == FILTERING_BILINEAR_OFF && quadVerticesPtr[0].Y == quadVerticesPtr[1].Y && quadVerticesPtr[0].X == quadVerticesPtr[3].X
		&& quadVerticesPtr[0].U == quadVerticesPtr[3].U && quadVerticesPtr[0].V == quadVerticesPtr[1].V)
	{
		HudScreen const screen = { drawingToChain || GetAvPMenuState() == MENUSSTATE_STARTGAME, ScreenDescriptorBlock.SDB_Width, ScreenDescriptorBlock.SDB_Height, MenuBackdropFullWidth };
		long long left = 0, right = 0, top = 0, bottom = 0, across = 1, down = 1;

		HudAcross(screen, quadVerticesPtr[0].X, &left, &across);
		HudAcross(screen, quadVerticesPtr[1].X, &right, &across);
		HudDown(screen, quadVerticesPtr[0].Y, &top, &down);
		HudDown(screen, quadVerticesPtr[3].Y, &bottom, &down);
		shiftU = (float)HudSideShift(left, right, across, quadVerticesPtr[0].U, quadVerticesPtr[1].U);
		shiftV = (float)HudSideShift(top, bottom, down, quadVerticesPtr[0].V, quadVerticesPtr[3].V);
	}

	if (!orthoList->AddItem(4, textureID, TRANSLUCENCY_GLOWING, filteringType, TEXTURE_CLAMP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = WPos2DC(quadVerticesPtr[3].X);
	orthoVertex[orthoVBOffset].y = HPos2DC(quadVerticesPtr[3].Y);
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = ((float)quadVerticesPtr[3].U + shiftU) * RecipW;
	orthoVertex[orthoVBOffset].v = ((float)quadVerticesPtr[3].V + shiftV) * RecipH;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = WPos2DC(quadVerticesPtr[0].X);
	orthoVertex[orthoVBOffset].y = HPos2DC(quadVerticesPtr[0].Y);
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = ((float)quadVerticesPtr[0].U + shiftU) * RecipW;
	orthoVertex[orthoVBOffset].v = ((float)quadVerticesPtr[0].V + shiftV) * RecipH;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = WPos2DC(quadVerticesPtr[2].X);
	orthoVertex[orthoVBOffset].y = HPos2DC(quadVerticesPtr[2].Y);
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = ((float)quadVerticesPtr[2].U + shiftU) * RecipW;
	orthoVertex[orthoVBOffset].v = ((float)quadVerticesPtr[2].V + shiftV) * RecipH;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = WPos2DC(quadVerticesPtr[1].X);
	orthoVertex[orthoVBOffset].y = HPos2DC(quadVerticesPtr[1].Y);
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = ((float)quadVerticesPtr[1].U + shiftU) * RecipW;
	orthoVertex[orthoVBOffset].v = ((float)quadVerticesPtr[1].V + shiftV) * RecipH;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// D3D_DrawParticle_Rain: one raindrop as a thin see-through triangle from where it was to where it is, into the main list, when it is in
// the frustum; draws the lists first when there is no room (none in AvPx's echo mode).
void D3D_DrawParticle_Rain(PARTICLE *particlePtr, VECTORCH *prevPositionPtr)
{
	// AvPx's echo mode (echo_sense.h): no rain particle is drawn
	if (EchoSense_IsShowing())
	{
		return;
	}

	VECTORCH vertices[3];
	vertices[0] = *prevPositionPtr;

	// translate second vertex into view space
	TranslatePointIntoViewspace(&vertices[0]);

#ifndef USE_D3DVIEWTRANSFORM
	// is particle within normal view frustum?
	if ((-vertices[0].vx <= vertices[0].vz)
	&& (vertices[0].vx <= vertices[0].vz)
	&& (-vertices[0].vy <= vertices[0].vz)
	&& (vertices[0].vy <= vertices[0].vz))
#endif
	{
		vertices[1] = particlePtr->Position;
		vertices[2] = particlePtr->Position;
		vertices[1].vx += particlePtr->Offset.vx;
		vertices[2].vx -= particlePtr->Offset.vx;
		vertices[1].vz += particlePtr->Offset.vz;
		vertices[2].vz -= particlePtr->Offset.vz;

		// translate particle into view space
		TranslatePointIntoViewspace(&vertices[1]);
		TranslatePointIntoViewspace(&vertices[2]);

		// A raindrop is three corners and a level can have 999 drops, so rain can reach the end of the main list like
		// anything else in the level. When it does, what's waiting is drawn and the list starts again.
		if (!mainList->Check(3)) {
			FlushLists();
		}

		if (!mainList->AddItem(3, NO_TEXTURE, TRANSLUCENCY_NORMAL)) {
			return;
		}

		VECTORCH *verticesPtr = vertices;

		for (uint32_t i = 0; i < 3; i++)
		{
			mainVertex[vb].x = (float)verticesPtr->vx;
			mainVertex[vb].y = (float)-verticesPtr->vy;
			mainVertex[vb].z = (float)verticesPtr->vz;

			if (i==3)
			{
				mainVertex[vb].color = RGBA_MAKE(0, 255, 255, 32);
			}
			else
			{
				mainVertex[vb].color = RGBA_MAKE(255, 255, 255, 32);
			}

			mainVertex[vb].specular = RGBA_MAKE(0,0,0,0);
			mainVertex[vb].u = 0.0f;
			mainVertex[vb].v = 0.0f;

			vb++;
			verticesPtr++;
		}

		mainList->CreateIndices(mainIndex, 3);
	}
}

// Modified 2026-11-09 for the AvP port (#177): these two stay empty. In the 1999 game they drew what was waiting, turned depth
// writes off (Setup) and on again (End), and End drew the particles. Here the particles are drawn once, after everything else, and the
// calls come in another order (HandleDecalSystem after HandleParticleSystem), so bodies here would leave depth writes off into the next
// frame. The one stretch that mattered, see-through polygons and particles, is D3D_SeeThroughWithoutDepth_Begin and _End below.
void D3D_DecalSystem_Setup()
{
/*
	UnlockExecuteBufferAndPrepareForUse();
	ExecuteBuffer();
	LockExecuteBuffer();
*/
}

// D3D_DecalSystem_End: does nothing now (see below).
void D3D_DecalSystem_End()
{
//	DrawParticles();
//	DrawCoronas();
/*
	UnlockExecuteBufferAndPrepareForUse();
	ExecuteBuffer();
	LockExecuteBuffer();
*/
}

// Added 2026-11-09 for the AvP port (#177): the stretch of see-through polygons and particles. The 1999 game drew it with depth
// writes off (D3D_DecalSystem_Setup and _End above, around OutputTranslucentPolyList and the particles), so particles behind glass still
// showed. Here the particles are drawn after the whole main list, so glass that wrote depth hid them: marines firing behind a window
// showed no muzzle flash. Between Begin and End, see-through polygons don't write depth; solid ones still do, because this game
// draws the walls of the fixed buffer and the shadows after the solid polygons, and a solid one without depth would be painted over.
// The one difference from 1999 left: a particle behind glass is drawn over the pane rather than under it. A glowing particle looks the
// same either way; smoke isn't dimmed by the pane.
void D3D_SeeThroughWithoutDepth_Begin()
{
	seeThroughWithoutDepth = true;
	mainList->AddCommand(kCommandSeeThroughWithoutDepth);
}

// D3D_SeeThroughWithoutDepth_End: the stretch ends: see-through polygons write depth again.
void D3D_SeeThroughWithoutDepth_End()
{
	seeThroughWithoutDepth = false;
	mainList->AddCommand(kCommandSeeThroughWithDepth);
}

// D3D_Decal_Output: writes one decal (a bullet mark, blood) into the decals' list from its own picture or the special effects' (none in
// AvPx's echo mode).
void D3D_Decal_Output(DECAL *decalPtr, RENDERVERTEX *renderVerticesPtr)
{
	// AvPx's echo mode (echo_sense.h): no decal is drawn (bullet holes, blood on the walls). Drawing only: the decal itself stays
	if (EchoSense_IsShowing())
	{
		return;
	}

	// function responsible for bullet marks on walls, etc
	DECAL_DESC *decalDescPtr = &DecalDescription[decalPtr->DecalID];

	texID_t textureID = SpecialFXImageNumber;

	float RecipW = 1.0f;
	float RecipH = 1.0f;
	RCOLOR colour;

	assert(RenderPolygon.NumberOfVertices == 4);

	if (decalPtr->DecalID == DECAL_SHAFTOFLIGHT || decalPtr->DecalID == DECAL_SHAFTOFLIGHT_OUTER)
	{
		textureID = NO_TEXTURE;
	}
	else
	{
		uint32_t texWidth, texHeight;
		Tex_GetDimensions(textureID, texWidth, texHeight);

		RecipW = 1.0f / (float) texWidth;
		RecipH = 1.0f / (float) texHeight;
	}

	if (decalDescPtr->IsLit)
	{
		int intensity = LightIntensityAtPoint(decalPtr->Vertices);
		colour = RGBA_MAKE
	  		  	(
	  		   		MUL_FIXED(intensity, decalDescPtr->RedScale[CurrentVisionMode]),
	  		   		MUL_FIXED(intensity, decalDescPtr->GreenScale[CurrentVisionMode]),
	  		   		MUL_FIXED(intensity, decalDescPtr->BlueScale[CurrentVisionMode]),
	  		   		decalDescPtr->Alpha
	  		   	);
	}
	else
	{
		colour = RGBA_MAKE
			  	(
			   		decalDescPtr->RedScale[CurrentVisionMode],
			   		decalDescPtr->GreenScale[CurrentVisionMode],
			   		decalDescPtr->BlueScale[CurrentVisionMode],
			   		decalDescPtr->Alpha
			   	);
	}

	if (RAINBOWBLOOD_CHEATMODE)
	{
		colour = RGBA_MAKE
				(
					FastRandom()&255,
					FastRandom()&255,
					FastRandom()&255,
					decalDescPtr->Alpha
				);
	}

	if (!decalList->AddItem(RenderPolygon.NumberOfVertices, textureID, decalDescPtr->TranslucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
		return;
	}

	for (uint32_t i = 0; i < RenderPolygon.NumberOfVertices; i++)
	{
		RENDERVERTEX *vertices = &renderVerticesPtr[i];

		decalVertex[decalVb].x = (float)vertices->X;
		decalVertex[decalVb].y = (float)-vertices->Y;
		decalVertex[decalVb].z = (float)vertices->Z;

		decalVertex[decalVb].colour = colour;

		// The middle of the texel the corner names: see texel_centre.h (#148)
		decalVertex[decalVb].u = TexelCentre(vertices->U, 1.0f, RecipW);
		decalVertex[decalVb].v = TexelCentre(vertices->V, 1.0f, RecipH);
		decalVb++;
	}

	decalList->CreateIndices(decalIndex, RenderPolygon.NumberOfVertices);
}

// AddCorona: keeps a glow (its particle, its point in the view and how it is see-through) to be written by DrawCoronas (none in AvPx's
// echo mode).
void AddCorona(PARTICLE *particlePtr, VECTORCHF *coronaPoint)
{
	// AvPx's echo mode (echo_sense.h): only what a sound lights shows, so no glow is drawn. Drawing only: the particle itself goes on
	if (EchoSense_IsShowing())
	{
		return;
	}

	renderCorona newCorona;

	newCorona.numVerts = RenderPolygon.NumberOfVertices;
	newCorona.particle = *particlePtr;

	memcpy(&newCorona.coronaPoint, coronaPoint, sizeof(VECTORCHF));
	newCorona.translucency = ParticleDescription[particlePtr->ParticleID].TranslucencyType;

	coronaArray.push_back(newCorona);
}

// AddParticle: keeps a particle and its four corners in the bucket of its kind of see-through, for DrawParticles (none in AvPx's echo
// mode).
void AddParticle(PARTICLE *particlePtr, RENDERVERTEX *renderVerticesPtr)
{
	// AvPx's echo mode (echo_sense.h): no particle is drawn (muzzle flashes, sparks, blood, smoke). Drawing only: the particle itself goes on
	if (EchoSense_IsShowing())
	{
		return;
	}

	if (!pbInit)
	{
		particleBucket.resize(NUM_TRANSLUCENCY_TYPES);
		pbInit = true;
	}

	renderParticle newParticle;
	newParticle.particle = *particlePtr;

	// copy vertex data
	for (int i = 0; i < 4; i++)
	{
		newParticle.vertices[i].x = (float)renderVerticesPtr->X;
		newParticle.vertices[i].y = (float)renderVerticesPtr->Y;
		newParticle.vertices[i].z = (float)renderVerticesPtr->Z;
		newParticle.vertices[i].u = (float)renderVerticesPtr->U;
		newParticle.vertices[i].v = (float)renderVerticesPtr->V;
		renderVerticesPtr++;
	}

	uint32_t transID = ParticleDescription[particlePtr->ParticleID].TranslucencyType;

	// add to correct bucket
	particleBucket[transID].push_back(newParticle);
}

// D3D_Particle_Output: writes one particle into the particles' list, from the special effects' picture, in its description's colour
// and kind of see-through.
static void D3D_Particle_Output(PARTICLE *particlePtr, PARTICLEVERTEX *renderVerticesPtr)
{
	// steam jets, pulse rifle muzzle flash, wall lights, fire (inc aliens on fire) etc
	PARTICLE_DESC *particleDescPtr = &ParticleDescription[particlePtr->ParticleID];

	uint32_t texWidth, texHeight;
	Tex_GetDimensions(SpecialFXImageNumber, texWidth, texHeight);

	float RecipW = 1.0f / (float) texWidth;
	float RecipH = 1.0f / (float) texHeight;

	if (!particleList->AddItem(4, SpecialFXImageNumber, (enum TRANSLUCENCY_TYPE)particleDescPtr->TranslucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
		return;
	}

	RCOLOR colour;

	if (particleDescPtr->IsLit && !(particlePtr->ParticleID == PARTICLE_ALIEN_BLOOD && CurrentVisionMode == VISION_MODE_PRED_SEEALIENS))
	{
		int intensity = LightIntensityAtPoint(&particlePtr->Position);
		if (particlePtr->ParticleID == PARTICLE_SMOKECLOUD || particlePtr->ParticleID == PARTICLE_ANDROID_BLOOD)
		{
			colour = RGBA_MAKE
				  	(
				   		MUL_FIXED(intensity, particlePtr->ColourComponents.Red),
				   		MUL_FIXED(intensity, particlePtr->ColourComponents.Green),
				   		MUL_FIXED(intensity, particlePtr->ColourComponents.Blue),
				   		particlePtr->ColourComponents.Alpha
				   	);
		}
		else
		{
			colour = RGBA_MAKE
				  	(
				   		MUL_FIXED(intensity, particleDescPtr->RedScale[CurrentVisionMode]),
				   		MUL_FIXED(intensity, particleDescPtr->GreenScale[CurrentVisionMode]),
				   		MUL_FIXED(intensity, particleDescPtr->BlueScale[CurrentVisionMode]),
				   		particleDescPtr->Alpha
				   	);
		}
	}
	else
	{
		colour = particlePtr->Colour;
	}

	if (RAINBOWBLOOD_CHEATMODE)
	{
		colour = RGBA_MAKE
					(
						FastRandom()&255,
						FastRandom()&255,
						FastRandom()&255,
						particleDescPtr->Alpha
					);
	}

	for (uint32_t i = 0; i < 4; i++)
	{
		PARTICLEVERTEX *vertices = &renderVerticesPtr[i];

		// A particle drawn at the back (the stars) is moved out along its own line from the eye, behind everything the level draws, as 1999
		// drew it: see particle_depth.h (#176). It covers the same pixels. Every other particle stays where it is. The only particle drawn in
		// front, the light flare, doesn't come through here: it's a corona, drawn by DrawCoronas.
		float const outToTheBack = particleDescPtr->IsDrawnAtBack ? ParticleDepth_AtTheBack(vertices->z, zNear, zFar) : 1.0f;

		particleVertex[pVb].x = vertices->x * outToTheBack;
		particleVertex[pVb].y = -vertices->y * outToTheBack;
		particleVertex[pVb].z = vertices->z * outToTheBack;

		particleVertex[pVb].colour = colour;

		// The middle of the texel the corner names, as 1999's particles had it: see texel_centre.h (#148). A particle's picture is one part
		// of a sheet shared with others, so an edge on a texel line mixed in the next picture's edge, and clamping doesn't help inside a
		// sheet. Its corners are whole texel numbers, copied into floats by AddParticle.
		particleVertex[pVb].u = TexelCentre((int)vertices->u, 1.0f, RecipW);
		particleVertex[pVb].v = TexelCentre((int)vertices->v, 1.0f, RecipH);
		pVb++;
	}

	// 3: Create Indices
	particleList->CreateIndices(particleIndex, 4);
}

// PostLandscapeRendering: after the level, the stock levels' own water, waterfall, rain and mirror dirt, each by the level's and the
// module's name (fall, invasion_a, derelict, genshd1), then AvPx's rain, waterfalls and water, once a frame (none in AvPx's echo
// mode).
void PostLandscapeRendering()
{
	// AvPx's echo mode (echo_sense.h): no water, waterfall or rain is drawn, as only what a sound lights shows
	if (EchoSense_IsShowing())
	{
		return;
	}

	int numOfObjects = NumOnScreenBlocks;

	if (!strcmp(LevelName,"fall") || !strcmp(LevelName,"fall_m"))
	{
		bool drawWaterFall = false;
		bool drawStream    = false;

		while (numOfObjects)
		{
			DISPLAYBLOCK *objectPtr = OnScreenBlockList[--numOfObjects];
			MODULE *modulePtr = objectPtr->ObMyModule;

			// if it's a module, which isn't inside another module
			if (modulePtr && modulePtr->name)
			{
				if ((!strcmp(modulePtr->name, "fall01"))
				  ||(!strcmp(modulePtr->name, "well01"))
				  ||(!strcmp(modulePtr->name, "well02"))
				  ||(!strcmp(modulePtr->name, "well03"))
				  ||(!strcmp(modulePtr->name, "well04"))
				  ||(!strcmp(modulePtr->name, "well05"))
				  ||(!strcmp(modulePtr->name, "well06"))
				  ||(!strcmp(modulePtr->name, "well07"))
				  ||(!strcmp(modulePtr->name, "well08"))
				  ||(!strcmp(modulePtr->name, "well")))
				{
					drawWaterFall = true;
				}
				else if ((!strcmp(modulePtr->name, "stream02"))
				       ||(!strcmp(modulePtr->name, "stream03"))
				       ||(!strcmp(modulePtr->name, "watergate")))
				{
		   			drawStream = true;
				}
			}
		}

		if (drawWaterFall)
		{
	   		//UpdateWaterFall();
			WaterFallBase = 109952;

			MeshZScale = (66572 - 51026)/15;
			MeshXScale = (109952 + 3039)/45;

	   		D3D_DrawWaterFall(175545, -3039, 51026);
		}
		if (drawStream)
		{
			int x = 68581;
			int y = 12925;
			int z = 93696;
			MeshXScale = (87869-68581);
			MeshZScale = (105385-93696);

			CheckForObjectsInWater(x, x+MeshXScale, z, z+MeshZScale, y);

			WaterXOrigin = x;
			WaterZOrigin = z;
			WaterUScale = 4.0f / (float)MeshXScale;
			WaterVScale = 4.0f / (float)MeshZScale;
		 	MeshXScale /= 4;
		 	MeshZScale /= 2;

			currentWaterTexture = ChromeImageNumber;

		 	D3D_DrawWaterPatch(x, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale*2, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale*3, y, z);
		 	D3D_DrawWaterPatch(x, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale*2, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale*3, y, z+MeshZScale);
		}
	}
	else if (!_stricmp(LevelName,"invasion_a"))
	{
		bool drawWater    = false;
		bool drawEndWater = false;

		while (numOfObjects)
		{
			DISPLAYBLOCK *objectPtr = OnScreenBlockList[--numOfObjects];
			MODULE *modulePtr = objectPtr->ObMyModule;

			// if it's a module, which isn't inside another module
			if (modulePtr && modulePtr->name)
			{
				if ((!strcmp(modulePtr->name, "hivepool"))
				  ||(!strcmp(modulePtr->name, "hivepool04")))
				{
					drawWater = true;
					break;
				}
				else
				{
					if (!strcmp(modulePtr->name, "shaftbot"))
					{
						drawEndWater = true;
					}
					if ((!_stricmp(modulePtr->name, "shaft01"))
					 ||(!_stricmp(modulePtr->name, "shaft02"))
					 ||(!_stricmp(modulePtr->name, "shaft03"))
					 ||(!_stricmp(modulePtr->name, "shaft04"))
					 ||(!_stricmp(modulePtr->name, "shaft05"))
					 ||(!_stricmp(modulePtr->name, "shaft06")))
					{
						HandleRainShaft(modulePtr, -11726,-107080,10);
						drawEndWater = true;
						break;
					}
				}
			}
		}

		if (drawWater)
		{
			int x = 20767;
			int y = -36000+200;
			int z = 30238;
			MeshXScale = (36353-20767);
			MeshZScale = (41927-30238);
				
			CheckForObjectsInWater(x, x+MeshXScale, z, z+MeshZScale, y);

			WaterXOrigin = x;
			WaterZOrigin = z;
			WaterUScale = 4.0f / (float)MeshXScale;
			WaterVScale = 4.0f / (float)MeshZScale;
		 	MeshXScale /= 4;
		 	MeshZScale /= 2;

			currentWaterTexture = ChromeImageNumber;

		 	D3D_DrawWaterPatch(x, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale*2, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale*3, y, z);
		 	D3D_DrawWaterPatch(x, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale*2, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale*3, y, z+MeshZScale);
		}
		else if (drawEndWater)
		{
			int x = -15471;
			int y = -11720-500;
			int z = -55875;
			MeshXScale = (15471-1800);
			MeshZScale = (55875-36392);

			CheckForObjectsInWater(x, x+MeshXScale, z, z+MeshZScale, y);

			WaterXOrigin = x;
			WaterZOrigin = z;
			WaterUScale = 4.0f / (float)(MeshXScale+1800-3782);
			WaterVScale = 4.0f / (float)MeshZScale;
		 	MeshXScale /= 4;
		 	MeshZScale /= 2;

			currentWaterTexture = WaterShaftImageNumber;

		 	D3D_DrawWaterPatch(x, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale*2, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale*3, y, z);
		 	D3D_DrawWaterPatch(x, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale*2, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale*3, y, z+MeshZScale);
		}
	}
	else if (!_stricmp(LevelName, "derelict"))
	{
		bool drawMirrorSurfaces = false;
		bool drawWater = false;

		while (numOfObjects)
		{
			DISPLAYBLOCK *objectPtr = OnScreenBlockList[--numOfObjects];
			MODULE *modulePtr = objectPtr->ObMyModule;

			// if it's a module, which isn't inside another module
			if (modulePtr && modulePtr->name)
			{
			  	if ((!_stricmp(modulePtr->name, "start-en01"))
			  	  ||(!_stricmp(modulePtr->name, "start")))
				{
					drawMirrorSurfaces = true;
				}
				else if (!_stricmp(modulePtr->name, "water-01"))
				{
					drawWater = true;
					HandleRainShaft(modulePtr, 32000, 0, 16);
				}
			}
		}

		if (drawMirrorSurfaces)
		{
			// dirt on mirror in marines room
			// Modified 2026-11-09 for the AvP port (#177): the mirror's dirt is see-through, and drawn before the particles,
			// so with depth it hid the smoke and flashes in the mirror. The 1999 game drew those particles before the dirt went on.
			D3D_SeeThroughWithoutDepth_Begin();
			RenderParticlesInMirror();
			RenderMirrorSurface();
			RenderMirrorSurface2();
			D3D_SeeThroughWithoutDepth_End();
		}
		if (drawWater)
		{
			int x = -102799;
			int y = 32000;
			int z = -200964;
			MeshXScale = (102799-87216);
			MeshZScale = (200964-180986);

			CheckForObjectsInWater(x, x+MeshXScale, z, z+MeshZScale, y);

			WaterXOrigin = x;
			WaterZOrigin = z;
			WaterUScale = 4.0f / (float)MeshXScale;
			WaterVScale = 4.0f / (float)MeshZScale;
		 	MeshXScale /= 2;
		 	MeshZScale /= 2;

			currentWaterTexture = ChromeImageNumber;

		 	D3D_DrawWaterPatch(x, y, z);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z);
		 	D3D_DrawWaterPatch(x, y, z+MeshZScale);
		 	D3D_DrawWaterPatch(x+MeshXScale, y, z+MeshZScale);
		}
	}
	else if (!_stricmp(LevelName, "genshd1"))
	{
		bool drawWater = false;

		while (numOfObjects)
		{
			DISPLAYBLOCK *objectPtr = OnScreenBlockList[--numOfObjects];
			MODULE *modulePtr = objectPtr->ObMyModule;

			// if it's a module, which isn't inside another module
			if (modulePtr && modulePtr->name)
			{
				if ((!_stricmp(modulePtr->name, "largespace"))
				  ||(!_stricmp(modulePtr->name, "proc13"))
				  ||(!_stricmp(modulePtr->name, "trench01"))
				  ||(!_stricmp(modulePtr->name, "trench02"))
				  ||(!_stricmp(modulePtr->name, "trench03"))
				  ||(!_stricmp(modulePtr->name, "trench04"))
				  ||(!_stricmp(modulePtr->name, "trench05"))
				  ||(!_stricmp(modulePtr->name, "trench06"))
				  ||(!_stricmp(modulePtr->name, "trench07"))
				  ||(!_stricmp(modulePtr->name, "trench08"))
				  ||(!_stricmp(modulePtr->name, "trench09")))
				{
					HandleRain(999);
					break;
				}
			}
		}
	}

	// AvPx's own rain, ONCE A FRAME: which raining modules are on screen, and the rain's clock; their drops are drawn on the card in the frame's
	// last drawing (AvPxRain_DrawOnCard), never into the main list
	AvPxRain_Draw();

	// AvPx's waterfalls, ONCE A FRAME, before the water too (their sheets are drawn on the card); then what the frame draws after this point
	// is measured from here (AvPx itself writes nothing to the main list now)
	AvPxFall_Draw();
	AvPxMainList_NoteTheEnd();

	// AvPx's own water surfaces, ONCE A FRAME, on any level whose AVPXDATA has them (avpx_data.h). Not in D3D_DrawWaterTest, which kzsort calls
	// for every drawn module (kzsort.cpp:46): there it ran about 26 times a frame on Stranded, stacking 26 half see-through layers (opaque), making
	// 26 ripples a frame for a walking player and costing 26 times over (found 2026-11-29; the measure: 26 calls a frame, 7fd20ca3)
	AvPxWater_Draw();
}

// D3D_DrawWaterTest: on genshd1 only, the stock water of module 05: its rings, four patches of the mesh with the water shaft's picture,
// and the rain down the shaft (kzsort.cpp calls it for each module).
void D3D_DrawWaterTest(MODULE *testModulePtr)
{
	if (!strcmp(LevelName, "genshd1"))
	{
		MODULE *modulePtr = testModulePtr;

		if (modulePtr && modulePtr->name)
		{
			if (!strcmp(modulePtr->name,"05"))
			{
				int y = modulePtr->m_maxy+modulePtr->m_world.vy-500;
		   		int x = modulePtr->m_minx+modulePtr->m_world.vx;
		   		int z = modulePtr->m_minz+modulePtr->m_world.vz;
				MeshXScale = (7791 - -7794);
				MeshZScale = (23378 - 7793);
				{
					CheckForObjectsInWater(x, x+MeshXScale, z, z+MeshZScale, y);
				}

				currentWaterTexture = WaterShaftImageNumber;

				WaterXOrigin=x;
				WaterZOrigin=z;
				WaterUScale = 4.0f/(float)(MeshXScale);
				WaterVScale = 4.0f/(float)MeshZScale;

				MeshXScale/=2;
				MeshZScale/=2;
				D3D_DrawWaterPatch(x, y, z);
				D3D_DrawWaterPatch(x+MeshXScale, y, z);
				D3D_DrawWaterPatch(x, y, z+MeshZScale);
				D3D_DrawWaterPatch(x+MeshXScale, y, z+MeshZScale);

				HandleRainShaft(modulePtr, y,-21000,1);
			}
		}
	}

}

// D3D_DrawWaterPatch: one patch of the stock water, 16 by 16 corners from its corner in the world: each lifted by the ripples, coloured
// by the vision mode, and drawn as the molten metal mesh is (D3D_DrawMoltenMetalMesh_Unclipped).
void D3D_DrawWaterPatch(int xOrigin, int yOrigin, int zOrigin)
{
	int i = 0;

	for (uint32_t x = 0; x < 16; x++)
	{
		for (uint32_t z = 0; z < 16; z++)
		{
			VECTORCH *point = &MeshVertex[i];

			point->vx = xOrigin + (x*MeshXScale)/15;
			point->vz = zOrigin + (z*MeshZScale)/15;

			int offset = 0;

 			offset += EffectOfRipples(point);

			point->vy = yOrigin + offset;

			int alpha = 128 - offset / 4;

			switch (CurrentVisionMode)
			{
				default:
				case VISION_MODE_NORMAL:
				{
					MeshVertexColour[i] = RGBA_MAKE(255, 255, 255, alpha);
					break;
				}
				case VISION_MODE_IMAGEINTENSIFIER:
				{
					MeshVertexColour[i] = RGBA_MAKE(0, 51 ,0, alpha);
					break;
				}
				case VISION_MODE_PRED_THERMAL:
				case VISION_MODE_PRED_SEEALIENS:
				case VISION_MODE_PRED_SEEPREDTECH:
				{
					MeshVertexColour[i] = RGBA_MAKE(0, 0, 28, alpha);
				  	break;
				}
			}

			MeshWorldVertex[i].vx = ((point->vx - WaterXOrigin)/4 + MUL_FIXED(GetSin((point->vy*16) & 4095), 128));
			MeshWorldVertex[i].vy = ((point->vz - WaterZOrigin)/4 + MUL_FIXED(GetSin((point->vy*16+200) & 4095), 128));

			TranslatePointIntoViewspace(point);

			i++;
		}
	}

	D3D_DrawMoltenMetalMesh_Unclipped();
}

// AvPx's water surfaces, from the level's own AVPXDATA (avpx_data.h; 2026-11-29), ON THE CARD (2026-11-29: the same look as the water of
// 1997, through the card in place of the same algorithm on the processor).
//
// Stock water is worked out by the processor: every corner of every 16 x 16 patch, every frame (D3D_DrawWaterPatch), into the main list,
// which holds 20,480 corners, so a big pool filled it and drew the lists out early (the 56caffd0 lesson). AvPx's water goes to the card:
// - one small grid of 128 x 128 corners, made once, is the only shape. A surface is drawn as many tiles of it as it needs, each put in
//   its place by the card, so a pool of any size, and any number of them, costs no memory and never touches the main list;
// - water.vsh moves every corner as stock's EffectOfRipples does (its two waves, and the ripples that can reach the tile) and gives it
//   stock's see-through and stock's picture, nudged by the waves as D3D_DrawWaterPatch nudges it, at stock's 500-unit squares everywhere;
// - a tile out of view isn't drawn; it is drawn once a frame, in the frame's last drawing, after the see-through polygons (ExecuteBuffer).
// What stock water does to play stays on the processor, once a frame: CheckForObjectsInWater (ripples, fire put out, flares float, splash
// sounds, the cloak).
extern RIPPLE RippleStorage[];
extern int const RippleStorageSize;   // particle.cpp's MAX_NO_OF_RIPPLES
extern void TranslatePointIntoViewspace2(VECTORCH *pointPtr);   // kshape.cpp: a point of the world into the view

// THE WATER'S LIGHTS, a tile at a time, for the water lit per pixel (kshape.cpp; added 2026-12-05 for the AvP port)
int ToyShadows_WaterLights(const int box[6], float *places, float *colours, int mostLights, int *leftOut, float *lampAim);
int const kWaterMostLights = 24;   // lightWater.psh's LightPlaces[24] and LightColours[24], in c30 and c54

// THE SUN ON THE WATER (added 2026-12-05 for the AvP port; lightWater.psh, lightWaterSun.psh): its kSunNumbers in the ten registers from c78,
// after the lights', and its shadow picture and sky picture on samplers 4 and 5, read point by point to their edges as the sun's own pass reads
// them (pixel_lights.cpp ReadPicture). SunForTheWater is further down, beside the card's saved settings it uses
int const kWaterSunConstants = 78;
int const kWaterSunShadowSampler = 4, kWaterSunSkySampler = 5;   // the stages of the sun's two pictures
static_assert(kWaterSunConstants >= 30 + 2 * kWaterMostLights, "the sun's numbers would lie over the water's lights");
// SunForTheWater: the sun's numbers and its two pictures for the water (defined further down).
static bool SunForTheWater(LPDIRECT3DDEVICE9 device, float *numbers, IDirect3DTexture9 **shadowPicture, IDirect3DTexture9 **skyPicture);

// THE WATER'S WIRE IN THE GAME (the console's WATERWIRE, the launch word -renderwaterwire; added 2026-12-05 for the AvP port, a test build's look, asked
// for as "regular triangles will make it easier for humans and robots to see/understand" the shape of the waves): AvPx's water drawn as its own triangles'
// lines, by the same draws, with the same shaders and shading, in Gouraud and per pixel alike (AvPxWater_DrawOnCard). Off unless asked for, and nothing of
// it is in a level file. The level editor's own wire (R_SetEditorWaterWire) is a different thing, and stays as it was
static bool waterWireAll = false;

// WaterWire_Set: turns the water's wire on or off (the console's WATERWIRE, the launch word -renderwaterwire).
void WaterWire_Set(bool on)
{
	waterWireAll = on;
}

// THE WIND ON THE WATER, FOR NOW (the console's WATERWIND, the launch words -renderwaterwind, -renderwaterwindoff and -renderwaterwind=<direction>,
// <strength>,<size>; added 2026-12-05 for the AvP port, so the wind's sea could be looked at before the level file carried a wind): toward seaWindDirection degrees (from +z toward +x) at
// seaWindStrength, 0 to 100, its sea seaWindSize, 0 to 1000 (its rise in tens of units at strength 100; 0 the sea as it was: avpx_water_card.h
// THE SEA'S SIZE; the size added 2026-12-05 for the AvP port), on every AvPx surface whose record carries no wind of its own (avpx_water_card.h
// WindSea). A surface's record can carry its own since layout 6: its wind_direction, wind_strength and wind_size (THE SEA ON ONE SURFACE, below).
// ON FROM THE START, toward 90 at 50, so a surface with no wind of its own shows the sea, not stock's bands (the fix for the bands is the base, and
// the rest goes on from there). 0 (WATERWIND OFF, -renderwaterwindoff) is no wind on any surface, its own too, for a control:
// stock's two waves. These three numbers are the game's own, never a level file's
static int seaWindDirection = 90;
static int seaWindStrength = 50;   // 0 to 100
static int seaWindSize = 0;   // 0 to AvPxWaterCard::kMostSeaSize

// THE SEA'S OWN CLOCK (added 2026-12-05 for the AvP port): the game's frame time added up in 64 bits, 65536 a second, once a frame, for the wind's
// waves. Never CloakingPhase times a speed: that is a plain int, never kept inside a turn, so it wraps after about 12 days of play, and waves at
// speeds that aren't whole would jump there (stock's two still run on it, as they always did)
static long long seaTicks = 0;
static int seaTickedFrame = -1;   // the frame they were last added on

// The sea's clock, read: ticked once a frame by whichever reads it first in that frame, the card (AvPxWater_DrawOnCard) or the view's waterline
// (AvPxWater_SeaYAt; added 2026-12-05 for the AvP port), so both see the same time. A frame's time is never taken as less than nothing
static long long AvPxWater_SeaTicks()
{
	extern int GlobalFrameCounter;

	if (GlobalFrameCounter != seaTickedFrame)
	{
		seaTickedFrame = GlobalFrameCounter;
		seaTicks += NormalFrameTime > 0 ? NormalFrameTime : 0;
	}

	return seaTicks;
}

// WaterWind_Set: the console's WATERWIND: a direction of 0 to 359, a strength of 0 to 100 and a size within the card's most; anything
// else turns the wind off. Says the wind in the log.
void WaterWind_Set(int direction, int strength, int size)
{
	bool const real = direction >= 0 && direction <= 359 && strength >= 0 && strength <= 100 && size >= 0 && size <= AvPxWaterCard::kMostSeaSize;

	seaWindDirection = real ? direction : seaWindDirection;
	seaWindStrength = real ? strength : 0;
	seaWindSize = real ? size : seaWindSize;
	LogString("AvPx water: the wind " + (seaWindStrength ? "toward " + std::to_string(seaWindDirection) + " degrees at strength " + std::to_string(seaWindStrength)
	          + ", its sea's size " + std::to_string(seaWindSize) : std::string("off: stock's two waves")) + (real ? "" : " (a wind that can't be was asked for)"));
}

// THE SEA ON ONE SURFACE (added 2026-12-05 for the AvP port): the surface's own wind when its record carries one (layout 6's wind_direction,
// wind_strength and wind_size, its sea's size), else the console's (WATERWIND, on from the start). The console's wind turned off (-renderwaterwindoff, or WATERWIND at 0) turns
// every surface's off, for a control. No wind: none, and stock's two waves, as always. The card, the view's waterline and the sea's highest
// point all ask here, so all three see the same sea
static AvPxWaterCard::Sea AvPxWater_SurfaceSea(AvPxWaterSurface const &surface, float scale)
{
	bool const ownWind = surface.windStrength > 0 && seaWindStrength > 0;
	int const toward = ownWind ? surface.windDirection : seaWindDirection;
	int const strength = ownWind ? surface.windStrength : seaWindStrength;
	int const size = ownWind ? surface.windSize : seaWindSize;

	return AvPxWaterCard::WindSea(toward, strength, size, surface.square, surface.sharpness, scale);
}

// ONLY WHAT IS IN VIEW (the flood's 12 fps, 11-29): a flat rectangle's four corners into view space; when all four are behind the eye, or
// all past the same edge of the view, none of it can be seen. The waves and rings move a corner up or down by at most reach (since 2026-12-05
// for the AvP port: up as high as they add up to, down to the surface's floor; it was the height cut), so each test keeps a margin of the
// reach and 744 more (1000 at stock's 256, as it always was).
// THE VIEW'S OWN EDGES (modified 2026-12-05 for the AvP port, so the view test runs at the game's real field of view): the edges are
// those of the projection this frame draws the water with (d3d.matProjection, UpdateProjectionMatrix: its field of view times the zoom, the
// screen's shape, the Predator's vision change; in the level editor, its view's own box). So the widest view the game draws, the alien's
// 105 degrees on a wide screen, is always inside them, and the scope's narrow one leaves more out. A corner is past an edge when it lies more
// than the margin outside that edge's plane. Before, the edges were a half-angle of about 72 degrees on every side: wider than the marine's
// view (37.5 degrees up and down, 53.7 across on a 16:9 screen), but narrower than the alien's across a 32:9 screen (77.8). A projection
// that can't be real (a scale of 0 or less, or not a number) keeps those old edges
static bool AvPxWater_PatchInView(int x0, int z0, int x1, int z1, int y, int reach)
{
	VECTORCH corner[4] = { { x0, y, z0 }, { x1, y, z0 }, { x0, y, z1 }, { x1, y, z1 } };
	int behind = 0, left = 0, right = 0, above = 0, below = 0;
	long long const margin = 744LL + reach;

	// The projection's two scales: a point is on screen while its across times the first, and its up or down times the second, are at most
	// its depth. An edge's plane passes through the eye, and a point at (x, depth) lies (x x scale - depth) / sqrt(scale x scale + 1) past
	// it. A NaN fails both comparisons, so it isn't real; 1,000,000 is far past the narrowest view (the scope's 0.02 zoom: about 152)
	double const across = d3d.matProjection._11, down = d3d.matProjection._22;
	bool const real = across > 0.0 && down > 0.0 && across < 1000000.0 && down < 1000000.0;
	double const acrossMargin = (double)margin * sqrt(across * across + 1.0), downMargin = (double)margin * sqrt(down * down + 1.0);

	for (int c = 0; c < 4; c++)
	{
		TranslatePointIntoViewspace2(&corner[c]);
		long long const depth = corner[c].vz;
		behind += depth < -margin;

		if (real)
		{
			double const x = (double)corner[c].vx, upDown = (double)corner[c].vy, z = (double)depth;
			left += -x * across - z > acrossMargin;
			right += x * across - z > acrossMargin;
			above += -upDown * down - z > downMargin;
			below += upDown * down - z > downMargin;
		}
		else
		{
			long long const wide = 3 * depth + margin;   // the old edges: a half-angle of about 72 degrees
			left += corner[c].vx < -wide;
			right += corner[c].vx > wide;
			above += corner[c].vy < -wide;
			below += corner[c].vy > wide;
		}
	}

	return !(behind == 4 || left == 4 || right == 4 || above == 4 || below == 4);
}

static bool waterOnScreen[kAvPxWaterMostSurfaces];   // this frame's: the surfaces one of whose modules is on screen (AvPxWater_Draw)
static std::vector<char> waterModulesOnScreen[kAvPxWaterMostSurfaces];   // this frame's, a surface's: 1 for each of its modules on screen, in its
                                                                        // modules' order (AvPxWater_Draw; added 2026-12-05 for the AvP port)

// A level's end, and the start of every read (avpx_data.h; added 2026-12-06 for the AvP port): every surface's mark, not only the last
// level's count of them, so a surface of the next level is never drawn by a mark the last one left
void AvPxWater_ForgetMarks()
{
	for (int s = 0; s < kAvPxWaterMostSurfaces; s++)
	{
		waterOnScreen[s] = false;
		waterModulesOnScreen[s].clear();
	}
}

// A TILE ONLY WHILE A MODULE UNDER IT IS ON SCREEN (added 2026-12-05 for the AvP port: the visible modules' boxes already say what need not be
// drawn or updated): the game draws a module's walls only while that module is on screen,
// so water lying only over modules that aren't can't be seen either. A tile over no module at all isn't drawn either, and *overNone says so
// (for the log; modified 2026-12-05 for the AvP port): it lies outside every room of the level, so a level's water shows only over its
// rooms, and a mapper who wants it seen further gives the surface a module there. A surface whose lists weren't worked out (projload.cpp
// WaterTileModules), or whose sea carries its corners sideways further than its lists were widened for (sideways past tileModulesReach;
// modified 2026-12-05 for the AvP port), is drawn as the view test says. Every place read from the lists is held inside them first
static bool AvPxWater_TileModuleOnScreen(AvPxWaterSurface const &surface, std::vector<char> const &onScreen, int tx, int tz, int sideways, bool *overNone)
{
	size_t const tiles = (size_t)surface.tilesX * (size_t)surface.tilesZ;

	*overNone = false;

	if (tx < 0 || tz < 0 || tx >= surface.tilesX || tz >= surface.tilesZ || surface.tileModulesFrom.size() != tiles + 1
	    || sideways > surface.tileModulesReach)
	{
		return true;
	}

	size_t const t = (size_t)tz * (size_t)surface.tilesX + (size_t)tx;
	int const from = surface.tileModulesFrom[t], to = surface.tileModulesFrom[t + 1];

	if (from >= to)
	{
		// over no module at all (added 2026-12-05 for the AvP port: water only within the visible modules' boxes)
		*overNone = true;
		return false;
	}

	for (int k = from; k < to && k >= 0 && (size_t)k < surface.tileModules.size(); k++)
	{
		int const m = surface.tileModules[(size_t)k];

		if (m >= 0 && (size_t)m < onScreen.size() && onScreen[(size_t)m])
		{
			return true;
		}
	}

	return false;
}

// THE LEVEL EDITOR'S WATER (R_SetEditorWater, renderer.h; 2026-12-01: no deformable water in the editor, only water animated smoothly, and the water shown or
// hidden from its Water Options window). Shown or not: every AvPx water surface and waterfall, their sheets, spray and foot ripples. Flat or not: a water surface's
// corners stand at its height, and the map makes no ripple on it (CheckForObjectsInWater isn't asked); the waves still move its picture, and a ripple the editor
// makes (its dip) or a waterfall's foot makes still moves its corners (water.vsh, c11). The game never calls the setter, so it draws as it always did: shown, not flat.
// Modified 2026-12-01 for the AvP port
static bool editorWaterShown = true;
static bool editorWaterFlat = false;   // the editor asks for it flat
static int editorWaterTilesDrawn = 0;    // this frame's water tiles and waterfall sheets, counted by the draws themselves (R_EditorWaterDrawn): what the
static int editorWaterSheetsDrawn = 0;   // card was asked to draw, not what the switch says

// R_SetEditorWater: the level editor shows or hides AvPx's water, and lays it flat.
void R_SetEditorWater(bool shown, bool flat)
{
	editorWaterShown = shown;
	editorWaterFlat = flat;
}

// THE LEVEL EDITOR'S WATER WIRE (R_SetEditorWaterWire, renderer.h; added 2026-12-05 for the AvP port: the water's own triangles drawn as lines, not a
// grid drawn on top of the water): while its Water Options window is open, the chosen surface's own squares are drawn a second time, as
// lines, by the same vertex shader with the same numbers, so every line stands where the water's corners stand and moves with them. Each square is two
// triangles, so its diagonal shows too. The lines are black and solid (the shader's picture times a black colour, nothing blended), and drawn a little
// nearer than the water, so the two don't fight over the same depth. While any wire is asked for, the flat look is off: the waves move the corners too
// (AvPxWater_DrawOnCard). The game never calls the setter: no wire
static int editorWaterWire = kEditorWaterWireNone;
static int editorWaterWireTiles = 0, editorWaterWireDraws = 0, editorWaterWireSquares = 0;   // this frame's, counted by the wire's draws themselves

// R_SetEditorWaterWire: the surface whose wire the level editor draws, or kEditorWaterWireNone.
void R_SetEditorWaterWire(int surface)
{
	editorWaterWire = surface;
}

// R_EditorWaterWireDrawn: this frame's wire, counted by its draws: tiles, draws and squares, each only when asked for.
void R_EditorWaterWireDrawn(int *tiles, int *draws, int *squares)
{
	// each one only when asked for, as R_EditorWaterDrawn below (modified 2026-12-05 for the AvP port)
	if (tiles)
	{
		*tiles = editorWaterWireTiles;
	}

	if (draws)
	{
		*draws = editorWaterWireDraws;
	}

	if (squares)
	{
		*squares = editorWaterWireSquares;
	}
}

// R_EditorWaterDrawn: this frame's water tiles and waterfall sheets, counted by the draws themselves.
void R_EditorWaterDrawn(int *tiles, int *sheets)
{
	if (tiles)
	{
		*tiles = editorWaterTilesDrawn;
	}

	if (sheets)
	{
		*sheets = editorWaterSheetsDrawn;
	}
}

// THE LEVEL EDITOR'S GLASS (renderer.h; added 2026-12-14 for the AvP port). The game draws the level's see-through polygons (its glass: iflag_transparent,
// half strength over what is behind it, kshape.cpp) only from OutputTranslucentPolyList, in its HUD's particle pass (hud.cpp MaintainHUD -> particle.cpp
// HandleParticleSystem), which the editor never runs: so the editor drew no glass at all, and the sky through a window was twice as bright as the game's
// (measured 2026-12-14 at the Sulaco's front window: the game's sky 0.49 to 0.51 of the editor's, with the game's shadow pass off). The editor calls this
// after each view's world (AvpShowViews), before that view's lists are drawn: the list holds that view's glass then (kzsort.cpp clears it as a view
// starts). Drawn as the game draws it, with no depth written (D3D_SeeThroughWithoutDepth_Begin and _End), and with no particles: the editor runs none.
// Then the list is emptied, so nothing draws it twice. The game never calls it
extern void OutputTranslucentPolyListWithoutParticles(void);
extern void ClearTranslucentPolyList(void);   // kshape.cpp: empties the list of glass

// R_EditorSeeThroughFrame: the level editor's glass, drawn as the game draws it with no particles, then the list emptied (see above).
void R_EditorSeeThroughFrame()
{
	D3D_SeeThroughWithoutDepth_Begin();
	OutputTranslucentPolyListWithoutParticles();
	D3D_SeeThroughWithoutDepth_End();
	ClearTranslucentPolyList();
}

// THE LEVEL EDITOR'S ONCE-A-FRAME WATER (renderer.h). The game reaches AvPxFall_Draw and AvPxWater_Draw only from PostLandscapeRendering, in its HUD's particle
// pass (hud.cpp MaintainHUD -> particle.cpp HandleParticleSystem), which the editor never runs: so the editor drew no AvPx water surface and no waterfall at all
// (measured 2026-12-01: 0 tiles and 0 sheets on every frame of OpenInteng's 12 water scenarios). The editor calls this instead, once a frame, after its main
// view's world (AvpShowViews), so the surfaces and falls on screen are this frame's. draw false: none this frame (the plot preview's inset, a frame with no level):
// the surfaces' on-screen marks are cleared, so the frame's last drawing (AvPxWater_DrawOnCard) draws none of an earlier frame's. The game never calls it.
// Modified 2026-12-01 for the AvP port
void R_EditorWaterFrame(bool draw)
{
	if (draw)
	{
		AvPxFall_Draw();    // as PostLandscapeRendering: the waterfalls first,
		AvPxWater_Draw();   // then the water surfaces
		return;
	}

	for (int s = 0; s < kAvPxWaterMostSurfaces; s++)
	{
		waterOnScreen[s] = false;
	}

	editorWaterTilesDrawn = 0;    // none this frame: a frame with no last drawing (no level) zeroes nothing else
	editorWaterSheetsDrawn = 0;
	editorWaterWireTiles = editorWaterWireDraws = editorWaterWireSquares = 0;
}

// AvPxWater_Draw: once a frame, for each of AvPx's water surfaces: which of its modules are on screen, whether it is drawn (not when the
// editor hides it), and its own rings where things touch it (not when the editor lays it flat).
void AvPxWater_Draw()
{
	for (int s = 0; s < AvPxWaterSurfaceCount && s < kAvPxWaterMostSurfaces; s++)
	{
		AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
		bool onScreen = false;
		std::vector<char> &modulesOnScreen = waterModulesOnScreen[s];   // which of its modules are, for its tiles (modified 2026-12-05 for the AvP port)

		modulesOnScreen.assign(surface.modules.size(), 0);

		for (int i = 0; i < NumOnScreenBlocks; i++)
		{
			MODULE const *const module = OnScreenBlockList[i]->ObMyModule;

			for (size_t m = 0; module && m < surface.modules.size(); m++)
			{
				if (surface.modules[m] == module)
				{
					modulesOnScreen[m] = 1;
					onScreen = true;
				}
			}
		}

		waterOnScreen[s] = onScreen && editorWaterShown;   // hidden in the editor: nothing of it is drawn (AvPxWater_DrawOnCard)

		if (waterOnScreen[s] && !editorWaterFlat)
		{
			CheckForObjectsInAvPxWater(surface.xMin, surface.xMax, surface.zMin, surface.zMax, surface.y, surface.rippleSpread, surface.rippleFade);   // its own rings
		}
	}
}

// A GRID ON THE CARD: across x across corners, each its own place in the grid, (x, z), 0 to across - 1 each way, and the triangles of its
// (across - 1) x (across - 1) squares, two a square: (i, i + 1, next) and (i + 1, next + 1, next), next being the corner under i. The water draws
// each tile of a surface with one (128 x 128, water.vsh), the waterfalls each sheet with another (16 x 16, waterfall.vsh). Made once on the card
// the game draws with, in the card's managed memory (kept through a lost card), and made again on a new card.
// The squares are listed row after row, or in `order` when one is given (each square as z x (across - 1) + x): the water's grid lists them
// quarter by quarter (AvPxWaterCard::Quarters), so any quarter of a tile is one run of its triangles (added 2026-12-04 for the AvP port)
struct CardGrid
{
	IDirect3DVertexBuffer9 *corners = 0;
	IDirect3DIndexBuffer9 *indices = 0;
	LPDIRECT3DDEVICE9 device = 0;   // the card it was made on
};

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// CardGrid_Ready: makes the grid on this card when it is not there yet (see above), its squares row by row or in order; false when the
// card refuses.
static bool CardGrid_Ready(CardGrid *grid, int across, LPDIRECT3DDEVICE9 device, int const *order)
{
	if (device == grid->device && grid->corners && grid->indices)
	{
		return true;
	}

	if (grid->corners)
	{
		grid->corners->Release();
		grid->corners = 0;
	}

	if (grid->indices)
	{
		grid->indices->Release();
		grid->indices = 0;
	}

	grid->device = 0;

	// The index numbers are 16 bits, so every corner has to be one of them (the water's 16,384, the waterfall's 256)
	if (across < 2 || across > 256)
	{
		return false;
	}

	int const squares = across - 1;
	UINT const cornerBytes = (UINT)(across * across) * 2 * sizeof(float);
	UINT const indexCount = (UINT)(squares * squares) * 6;   // the water's 96,774, the waterfall's 1,350

	if (FAILED(device->CreateVertexBuffer(cornerBytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &grid->corners, NULL))
	    || FAILED(device->CreateIndexBuffer(indexCount * sizeof(uint16_t), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &grid->indices, NULL)))
	{
		return false;   // the next frame tries again: the buffers made so far are let go of first
	}

	float *corners = 0;
	uint16_t *indices = 0;

	if (FAILED(grid->corners->Lock(0, 0, (void **)&corners, 0)))
	{
		return false;
	}

	for (int z = 0; z < across; z++)
	{
		for (int x = 0; x < across; x++)
		{
			*corners++ = (float)x;
			*corners++ = (float)z;
		}
	}

	grid->corners->Unlock();

	if (FAILED(grid->indices->Lock(0, 0, (void **)&indices, 0)))
	{
		return false;
	}

	for (int s = 0; s < squares * squares; s++)
	{
		int const square = order ? order[s] : s, x = square % squares, z = square / squares;
		uint16_t const i = (uint16_t)(z * across + x), next = (uint16_t)(i + across);
		*indices++ = i;
		*indices++ = (uint16_t)(i + 1);
		*indices++ = next;
		*indices++ = (uint16_t)(i + 1);
		*indices++ = (uint16_t)(next + 1);
		*indices++ = next;
	}

	grid->indices->Unlock();
	grid->device = device;
	return true;
}
#endif   // USE_D3D9

// THE WATER'S GRID: 128 x 128 corners, each its place in the tile (0 to 127 across, 0 to 127 deep)
int const kWaterTileCorners = kAvPxWaterTileSquares + 1;
// waterGrid: the water's grid on the card.
static CardGrid waterGrid;

int const kWaterMostRipplesATile = 200;   // water.vsh's Ripples[200], registers c12 to c211

// THE WATER'S QUARTERS (AvPxWaterCard::Quarters; added 2026-12-04 for the AvP port): the tree of a tile's quarters, and the grid's squares in
// its order, worked out once
static AvPxWaterCard::Quarter waterQuarters[AvPxWaterCard::kQuarters];
static int waterSquareOrder[kAvPxWaterTileSquares * kAvPxWaterTileSquares];   // the grid's squares in the quarters' order
static bool waterQuartersMade = false;   // those two are worked out

// THIS FRAME'S RINGS, as the card's sums read them (avpx_water_card.h): AvPx's surfaces' own pool, newest first, then stock's (100 places;
// room for 256). And for each depth of quarters, the rings that can reach the quarter being split there
int const kWaterStockRingsRoom = 256;
static AvPxWaterCard::Ripple waterRings[AvPxWaterCard::kMostRings + kWaterStockRingsRoom];   // this frame's rings
static AvPxWaterCard::Ripple waterRingsReaching[AvPxWaterCard::kQuarterDepth][AvPxWaterCard::kMostRings + kWaterStockRingsRoom];   // those that reach the quarter being split, at each depth

// What the log line adds up: the parts of tiles drawn, the rings handed to the card, the most for one draw, those left out where the smallest
// quarter still had more than 200, and the parts whose waves and rings, all at their deepest at once, would reach the surface's floor
struct WaterAreaCounts
{
	long long areas = 0, ripples = 0, past = 0, overFloor = 0;
	int most = 0;
};

// QUARTER q OF A TILE (0: the whole tile; added 2026-12-04 for the AvP port): drawn with the rings that can reach it, in the order given (newest
// first). When more than the card's 200 can, and it isn't yet the smallest (AvPxWaterCard::kQuarterDepth), its four quarters are drawn instead,
// each looking only at the rings that reach this one; at the smallest, those past the 200 are left out and counted. The tile's own numbers
// (c7 to c10) are already set; colour is c10's, put back after the editor's wire (wire: draw it, added 2026-12-05 for the AvP port). Gives false when the
// card refused a draw
// What draws a part of a tile once its rings are chosen: Direct3D 9's sends them to its registers and draws; OpenGL's (render_gl_water.cpp) to its uniforms
class WaterAreaSink
{
public:
	virtual ~WaterAreaSink() {}   // nothing of its own to let go

	// the rings that reach quarter q of the tile, written of them (at most 200); false when the card refused the draw
	virtual bool Draw(float const *ripples, int written, int q) = 0;
};

// QUARTER q OF A TILE (0: the whole tile; added 2026-12-04 for the AvP port): drawn with the rings that can reach it, in the order given (newest
// first). When more than the card's 200 can, and it isn't yet the smallest (AvPxWaterCard::kQuarterDepth), its four quarters are drawn instead,
// each looking only at the rings that reach this one; at the smallest, those past the 200 are left out and counted. The tile's own numbers
// are already set. The choosing is the same for both renderers; the draw is the sink's (since 2026-12-15 for the AvP port). Gives false when the card refused a draw
static bool AvPxWater_WalkArea(WaterAreaSink &sink, AvPxWaterCard::Tile const &tile, int square, int q, int depth,
                               AvPxWaterCard::Ripple const *rings, int count, float scale, int floorDepth, WaterAreaCounts *counts, float waves)
{
	AvPxWaterCard::Tile area;

	if (!AvPxWaterCard::AreaOf(tile, square, waterQuarters[q], &area))
	{
		return true;   // folded flat onto the surface's far edge: nothing of it shows
	}

	static float ripples[kWaterMostRipplesATile * 4];
	int past = 0;
	int const written = AvPxWaterCard::RipplesForArea(rings, count, tile, area, kWaterMostRipplesATile, ripples, &past);

	if (past && depth < AvPxWaterCard::kQuarterDepth)
	{
		AvPxWaterCard::Ripple *const reaching = waterRingsReaching[depth];
		int const reached = AvPxWaterCard::RipplesReaching(rings, count, area, reaching);
		bool worked = true;

		for (int part = 4 * q + 1; worked && part <= 4 * q + 4; part++)
		{
			worked = AvPxWater_WalkArea(sink, tile, square, part, depth + 1, reaching, reached, scale, floorDepth, counts, waves);
		}

		return worked;
	}

	float stack = waves;   // its waves all at their highest (stock's two: 32 and 16; the wind's sea: its rise), and every ring at its whole height

	for (int r = 0; r < written; r++)
	{
		stack += ripples[r * 4 + 3];
	}

	counts->areas++;
	counts->ripples += written;
	counts->past += past;
	counts->overFloor += stack * scale > (float)floorDepth ? 1 : 0;
	counts->most = written > counts->most ? written : counts->most;

	return sink.Draw(ripples, written, q);
}

#ifdef USE_D3D9   // Direct3D 9's own sink
// D3DWaterAreaSink: draws one part of a tile on Direct3D 9: its rings into c12 on, then the quarter's triangles, and the editor's
// wire over it when asked.
class D3DWaterAreaSink : public WaterAreaSink
{
public:
	// wire: the editor's wire as well (R_SetEditorWaterWire, above); colour: c10's, put back after it
	D3DWaterAreaSink(LPDIRECT3DDEVICE9 theDevice, bool wireToo, float const *theColour) : device(theDevice), wire(wireToo), colour(theColour)
	{
	}

	bool Draw(float const *ripples, int written, int q)   // one part, with its rings
	{
		if (written)
		{
			device->SetVertexShaderConstantF(12, ripples, written);
		}

		int const loop[4] = { written, 0, 1, 0 };
		device->SetVertexShaderConstantI(0, loop, 1);

		bool const drew = SUCCEEDED(device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, kWaterTileCorners * kWaterTileCorners, waterQuarters[q].first * 6,
		                                                         waterQuarters[q].squares * 2));

		if (!drew || !wire)
		{
			return drew;
		}

		// THE EDITOR'S WIRE (R_SetEditorWaterWire, above; added 2026-12-05 for the AvP port): the same squares again as lines, with the same numbers. Black (the
		// colour's w, the waves' turn, kept), nothing blended, and a little nearer than the water (D3DRS_DEPTHBIAS: a card without it draws them at the same
		// depth). Everything is put back as it was for the next draw: the fill as it was read here, since the editor's own wire draw mode sets it too
		float const black[4] = { 0.0f, 0.0f, 0.0f, colour[3] };
		float const nearer = -0.00005f;
		DWORD nearerBits = 0, fillWas = D3DFILL_SOLID, biasWas = 0;

		memcpy(&nearerBits, &nearer, sizeof(nearerBits));
		device->GetRenderState(D3DRS_FILLMODE, &fillWas);
		device->GetRenderState(D3DRS_DEPTHBIAS, &biasWas);
		device->SetVertexShaderConstantF(10, black, 1);
		ChangeTranslucencyMode(TRANSLUCENCY_OFF);
		device->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
		device->SetRenderState(D3DRS_DEPTHBIAS, nearerBits);

		bool const wired = SUCCEEDED(device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, kWaterTileCorners * kWaterTileCorners, waterQuarters[q].first * 6,
		                                                          waterQuarters[q].squares * 2));

		device->SetRenderState(D3DRS_DEPTHBIAS, biasWas);
		device->SetRenderState(D3DRS_FILLMODE, fillWas);
		ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
		device->SetVertexShaderConstantF(10, colour, 1);

		// The water itself was drawn: a wire the card refused only shows in the counts (fewer draws than tiles), and never stops the rest of the frame's
		// water nor gets it logged as a refused tile (modified 2026-12-05 for the AvP port)
		editorWaterWireDraws += wired ? 1 : 0;
		editorWaterWireSquares += wired ? waterQuarters[q].squares : 0;
		return drew;

	}

private:
	LPDIRECT3DDEVICE9 device;
	bool wire;
	float const *colour;
};
#endif   // USE_D3D9

// THE WATER'S PER-CORNER STREAM ON THE CARD (avpx_water_stream.h; added 2026-12-05 for the AvP port): the buffers the level's plan asks for
// (AvPxWaterStreamPlanMade), each a tile's 128 x 128 corners of 8 bytes, read by water.vsh and lightWater.vsh as stream 1 (TEXCOORD1, waterEdgeDecl)
// beside the grid. They are made in the card's managed memory, so a lost card keeps them: at the level's start (AvPxWater_MakeStreamOnCard), and again
// for a new card or a new plan when the water is drawn. The first is always the neutral one (the water as it was before the stream), made even with no
// plan (the level editor), so every tile has one to read: a tile whose own buffer the card wouldn't make reads it. With not even that one, the water
// isn't drawn at all, as a draw must never read a stream that isn't there, and the log says so. Each buffer holds a reference to the card it was made
// on, so that card lives until they are let go of, and a new card can never take its place in memory and be taken for it.
static std::vector<IDirect3DVertexBuffer9 *> waterStreamBuffers;   // one for each of the plan's buffers, in its order; 0 where the card wouldn't make one
static LPDIRECT3DDEVICE9 waterStreamDevice = 0;                    // the card they were made on
static long long waterStreamPlan = -1;                              // the plan they were made for (AvPxWaterStreamPlanCount)
static bool waterStreamTried = false;                               // made, or tried, for this card and plan: a failure isn't tried again every frame

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// WaterStream_Release: lets the stream's buffers on the card go.
static void WaterStream_Release()
{
	for (IDirect3DVertexBuffer9 *&buffer : waterStreamBuffers)
	{
		if (buffer)
		{
			buffer->Release();
			buffer = 0;
		}
	}

	waterStreamBuffers.clear();
	waterStreamDevice = 0;
	waterStreamPlan = -1;
	waterStreamTried = false;
}

// The stream's buffers for this card and the level's plan, made when they aren't: true when at least the neutral one is there
static bool WaterStream_Ready(LPDIRECT3DDEVICE9 device)
{
	if (waterStreamTried && waterStreamDevice == device && waterStreamPlan == AvPxWaterStreamPlanCount)
	{
		return !waterStreamBuffers.empty() && waterStreamBuffers[0] != 0;
	}

	WaterStream_Release();
	waterStreamDevice = device;
	waterStreamPlan = AvPxWaterStreamPlanCount;
	waterStreamTried = true;

	if (!device)
	{
		return false;
	}

	LARGE_INTEGER started, ended, perSecond;
	QueryPerformanceFrequency(&perSecond);
	QueryPerformanceCounter(&started);

	AvPxWaterStreamPlan const &plan = AvPxWaterStreamPlanMade;
	size_t const count = plan.buffers.empty() ? 1 : plan.buffers.size();   // with no plan, the neutral one alone
	UINT const bytes = (UINT)(kAvPxWaterStreamCorners * sizeof(AvPxWaterCorner));
	long long refused = 0;

	waterStreamBuffers.assign(count, 0);

	for (size_t b = 0; b < count; b++)
	{
		AvPxWaterStreamBuffer const one = b < plan.buffers.size() ? plan.buffers[b] : AvPxWaterStreamBuffer();
		IDirect3DVertexBuffer9 *buffer = 0;
		AvPxWaterCorner *corners = 0;

		if (FAILED(device->CreateVertexBuffer(bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &buffer, NULL)) || !buffer)
		{
			refused++;
			continue;
		}

		if (FAILED(buffer->Lock(0, 0, (void **)&corners, 0)) || !corners)
		{
			buffer->Release();
			refused++;
			continue;
		}

		AvPxWaterStream_Fill(AvPxWaterEdgesMade, plan.surfaces, one, corners);
		buffer->Unlock();
		waterStreamBuffers[b] = buffer;
	}

	QueryPerformanceCounter(&ended);
	LogString("AvPx water stream on the card: " + std::to_string((long long)count - refused) + " of " + std::to_string(count) + " buffers made ("
	          + std::to_string(((long long)count - refused) * (long long)bytes / 1024) + " KB of the card's managed memory) in "
	          + std::to_string(1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart) + " ms"
	          + (refused ? std::string("; the tiles of the ones refused read the neutral one") : std::string())
	          + (waterStreamBuffers[0] ? std::string() : std::string("; not even the neutral one, so AvPx's water isn't drawn")));
	return waterStreamBuffers[0] != 0;
}
#endif   // USE_D3D9

// The buffer the card reads for tile (tx, tz) of surface s: the plan's, or the neutral one (0) where the card has none made for it
static int WaterStream_BufferOf(int s, int tx, int tz)
{
	int const b = AvPxWaterStream_BufferOf(AvPxWaterStreamPlanMade, s, AvPxWater_StreamSurfaceOf(s), tx, tz);

	return (size_t)b < waterStreamBuffers.size() && waterStreamBuffers[(size_t)b] ? b : 0;
}

// AvPxWater_MakeStreamOnCard: makes the per-corner stream's buffers on the card for the plan made (nothing in a run with no screen).
void AvPxWater_MakeStreamOnCard()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	// A run with no screen (-renderheadless) has no card, and these buffers are only for drawing the water: the plan the game itself
	// reads (AvPxWater_PlanStream) is made before this. So no card is asked for them. Added 2026-12-15 for the AvP port.
	if (Headless)
	{
		return;
	}

	WaterStream_Ready(d3d.lpD3DDevice);
#endif   // USE_D3D9
}

// AvPxWaterStream_CornerCalm: how calm corner (i, j) of tile (tx, tz) of surface s is, from the stream; false for a surface or a tile
// that is not there.
bool AvPxWaterStream_CornerCalm(int s, int tx, int tz, int i, int j, int *calm)
{
	AvPxWaterStreamSurface const surface = AvPxWater_StreamSurfaceOf(s);

	if (!calm || s < 0 || s >= AvPxWaterSurfaceCount || tx < 0 || tz < 0 || tx >= surface.tilesX || tz >= surface.tilesZ)
	{
		return false;
	}

	// the buffer the card reads: the plan's; once the card has made this plan's buffers, the neutral one where it couldn't make that one, and none at
	// all without the neutral one (the water isn't drawn then)
	int b = AvPxWaterStream_BufferOf(AvPxWaterStreamPlanMade, s, surface, tx, tz);

	if (waterStreamTried && waterStreamPlan == AvPxWaterStreamPlanCount)
	{
		if (waterStreamBuffers.empty() || !waterStreamBuffers[0])
		{
			return false;
		}

		b = WaterStream_BufferOf(s, tx, tz);
	}

	AvPxWaterStreamPlan const &plan = AvPxWaterStreamPlanMade;
	AvPxWaterStreamBuffer const one = b > 0 && (size_t)b < plan.buffers.size() ? plan.buffers[(size_t)b] : AvPxWaterStreamBuffer();
	int const byte = AvPxWaterStream_CalmOf(AvPxWaterEdgesMade, plan.surfaces, one, i, j);

	if (byte < 0)
	{
		return false;
	}

	*calm = byte;
	return true;
}

// THIS FRAME'S NUMBERS EVERY SURFACE SHARES (since 2026-12-15 for the AvP port, so Direct3D 9 and OpenGL read them from one place): stock's colours for the vision
// modes, the cloaking phase (the waves' clock), and the rings in use (waterRings, the pool the card's sums read: AvPx's own, newest first, then stock's)
static void WaterFrame_Numbers(float *redOut, float *greenOut, float *blueOut, int *phaseOut, int *poolSizeOut)
{
	extern int CloakingPhase;

	// Stock's colours for the vision modes (D3D_DrawWaterPatch)
	float red = 1.0f, green = 1.0f, blue = 1.0f;

	switch (CurrentVisionMode)
	{
		case VISION_MODE_IMAGEINTENSIFIER:
			red = 0.0f; green = 51.0f / 255.0f; blue = 0.0f;
			break;
		case VISION_MODE_PRED_THERMAL:
		case VISION_MODE_PRED_SEEALIENS:
		case VISION_MODE_PRED_SEEPREDTECH:
			red = 0.0f; green = 0.0f; blue = 28.0f / 255.0f;
			break;
		default:
			break;
	}

	int const phase = CloakingPhase;

	// This frame's rings (waterRings): AvPx's surfaces' own, newest first, so where the smallest quarter still has more than the card takes,
	// the oldest, faded the most, are the ones left out; then stock's pool, as the card always read it
	int poolSize = 0;
	int const avpxRings = AvPxRingsInUse < AvPxWaterCard::kMostRings ? AvPxRingsInUse : AvPxWaterCard::kMostRings;
	int const stockRings = RippleStorageSize < kWaterStockRingsRoom ? RippleStorageSize : kWaterStockRingsRoom;

	for (int r = avpxRings - 1; r >= 0; r--)
	{
		RIPPLE const &ring = AvPxRingStorage[r];
		waterRings[poolSize++] = AvPxWaterCard::Ripple{ ring.Active, ring.X, ring.Z, ring.Amplitude, ring.Radius };
	}

	for (int r = 0; r < stockRings; r++)
	{
		waterRings[poolSize++] = AvPxWaterCard::Ripple{ RippleStorage[r].Active, RippleStorage[r].X, RippleStorage[r].Z, RippleStorage[r].Amplitude, RippleStorage[r].Radius };
	}
	*redOut = red;
	*greenOut = green;
	*blueOut = blue;
	*phaseOut = phase;
	*poolSizeOut = poolSize;
}

// One surface's numbers (what water.vsh gets once for all its tiles) and what the view tests and the tiles go on to read
struct WaterSurfaceDraw
{
	AvPxWaterSurfaceNumbers numbers;
	AvPxWaterCard::Sea sea;
	float scale;
	int reach;      // how far its corners can move, for the view test
	int sideways;   // and sideways, by the wind's crests
	long long swell;
};

static_assert(AvPxWaterCard::kMostWaves == kAvPxWaterDrawMostWaves, "the numbers' room for the waves is the card's Waves[12]");

// WaterSurface_Make: one surface's numbers for the card this frame: its swell's pace, its height and floor, its shape, its waves and
// its light.
static void WaterSurface_Make(AvPxWaterSurface const &surface, int phase, int poolSize, WaterSurfaceDraw *out)
{
	out->swell = AvPxWaterCard::SwellPhase(phase, surface.swellSpeed);   // its waves' own pace: the game's clock is only read (avpx_water_card.h)

	// Its height (water.vsh's c212; added 2026-12-04 for the AvP port): its waves and rings at its percent of stock's, and its floor, how far
	// below the surface a trough may go (the record's floor_depth, 800 by default; since 2026-12-05 for the AvP port, in place of the height cut);
	// and its shape (added 2026-12-05 for the AvP port): its sharpness, the sine's power (1 is the sine itself), and its rings' eased edge, 0 to 1
	out->scale = AvPxWaterCard::HeightScale(surface.height);
	out->numbers.texture = (uint32_t)surface.texture;
	out->numbers.height[0] = out->scale;
	out->numbers.height[1] = (float)surface.floorDepth;
	out->numbers.height[2] = (float)surface.sharpness / 100.0f;
	out->numbers.height[3] = (float)surface.ringEdge / 100.0f;

	// THE WIND'S SEA on it (avpx_water_card.h WindSea; added 2026-12-05 for the AvP port): the surface's own wind when its record carries one,
	// else the console's (AvPxWater_SurfaceSea; modified 2026-12-05 for the AvP port)
	out->sea = AvPxWater_SurfaceSea(surface, out->scale);

	// HOW FAR ITS CORNERS CAN MOVE, for the view test (AvPxWater_PatchInView; added 2026-12-05 for the AvP port): up, as high as its two
	// waves (32 + 16) and every ring that can reach the surface add up to, at its height; down, to its floor. A ring further than its radius
	// from the surface's rectangle adds nothing (AvPxWaterCard::Reaches). Summed in 64 bits; held at INT_MAX
	AvPxWaterCard::Tile const whole = { surface.xMin, surface.zMin, (long long)surface.xMax - surface.xMin, (long long)surface.zMax - surface.zMin };
	long long rise = out->sea.count ? (long long)ceil(out->sea.rise) : 48;   // its waves: stock's two (32 + 16), or the wind's sea (since 2026-12-05)

	for (int r = 0; r < poolSize; r++)
	{
		if (AvPxWaterCard::Reaches(waterRings[r], whole))
		{
			long long const amplitude = waterRings[r].amplitude;
			rise += amplitude < 0 ? -amplitude : amplitude;
		}
	}

	out->sideways = (int)ceil(out->sea.sideways);   // and sideways, by the wind's crests (0 with no wind; added 2026-12-05 for the AvP port)
	double const up = ceil((double)rise * out->scale);
	double const moves = (up > (double)surface.floorDepth ? up : (double)surface.floorDepth) + out->sideways;
	out->reach = moves < (double)INT_MAX ? (int)moves : INT_MAX;

	// its waves' ways and moves (waterWaves.fxh WaveWays, c225 on: all 0 with no wind), whether there is wind (Wind, c241), and how many waves (i1)
	memset(out->numbers.ways, 0, sizeof out->numbers.ways);
	out->numbers.waveCount = out->sea.count ? out->sea.count : 2;
	out->numbers.wind[0] = out->sea.count ? 1.0f : 0.0f;
	out->numbers.wind[1] = (float)out->sea.sideways;
	out->numbers.wind[2] = 0.0f;
	out->numbers.wind[3] = 0.0f;

	for (int j = 0; j < out->sea.count; j++)
	{
		out->numbers.ways[j * 4 + 0] = out->sea.waves[j].wayX;
		out->numbers.ways[j * 4 + 1] = out->sea.waves[j].wayZ;
		out->numbers.ways[j * 4 + 2] = out->sea.waves[j].move;
		out->numbers.ways[j * 4 + 3] = out->sea.waves[j].gusty ? 1.0f : 0.0f;
	}
}

// One tile's numbers (what water.vsh gets for each tile, beside its rings)
static void WaterTile_Make(AvPxWaterSurface const &surface, WaterSurfaceDraw const &drawn, AvPxWaterCard::Tile const &where, float red, float green, float blue,
                           AvPxWaterTileNumbers *out)
{
	long long const x0 = where.x0, z0 = where.z0, reachX = where.reachX, reachZ = where.reachZ;
	AvPxWaterCard::Sea const &sea = drawn.sea;
	long long const swell = drawn.swell;

	// The picture: over the record's own rectangle, from the repeat the tile starts in (avpx_water_card.h)
	AvPxWaterCard::Picture const onPicture = AvPxWaterCard::PictureAt(x0, z0, surface.textureRepeat, surface.textureXMin, surface.textureZMin,
	                                                                  surface.textureXMax, surface.textureZMax);

	out->tile[0] = (float)x0;
	out->tile[1] = (float)z0;
	out->tile[2] = (float)surface.square;
	out->tile[3] = (float)surface.y;
	out->reach[0] = (float)reachX;
	out->reach[1] = (float)reachZ;
	out->reach[2] = 0.0f;
	out->reach[3] = 0.0f;

	// THE SEA'S WAVES at this tile (waterWaves.fxh Waves, c213 on, their count in i1; added 2026-12-05 for the AvP port): each one's turn at the
	// tile's first corner. With no wind stock's two, as they always were; with wind the sea's, from its own 64-bit clock (seaTicks) at the
	// surface's swell speed, and the gusts' two (Gusts, c242). And the surface's own rectangle from here (SeaSides, c244), where the wind's
	// moves ease to nothing
	memset(out->waves, 0, sizeof out->waves);
	memset(out->gusts, 0, sizeof out->gusts);
	out->waves[0] = 1.0f;
	out->waves[1] = 1.0f;
	out->waves[2] = 32.0f;
	out->waves[3] = AvPxWaterCard::Turn(x0 + z0 + swell);
	out->waves[4] = 1.0f;
	out->waves[5] = -2.0f;
	out->waves[6] = 16.0f;
	out->waves[7] = AvPxWaterCard::Turn(x0 - 2 * z0 + swell / 2);
	out->sides[0] = (float)(surface.xMin - x0);
	out->sides[1] = (float)(surface.zMin - z0);
	out->sides[2] = (float)(surface.xMax - x0);
	out->sides[3] = (float)(surface.zMax - z0);

	for (int j = 0; j < sea.count; j++)
	{
		out->waves[j * 4 + 0] = sea.waves[j].stepsX;
		out->waves[j * 4 + 1] = sea.waves[j].stepsZ;
		out->waves[j * 4 + 2] = sea.waves[j].height;
		out->waves[j * 4 + 3] = AvPxWaterCard::SeaTurn(sea.waves[j], x0, z0, seaTicks, surface.swellSpeed);
	}

	for (int g = 0; sea.count && g < 2; g++)
	{
		out->gusts[g * 4 + 0] = sea.gusts[g].stepsX;
		out->gusts[g * 4 + 1] = sea.gusts[g].stepsZ;
		out->gusts[g * 4 + 3] = AvPxWaterCard::SeaTurn(sea.gusts[g], x0, z0, seaTicks, surface.swellSpeed);
	}

	out->picture[0] = onPicture.x;
	out->picture[1] = onPicture.z;
	out->picture[2] = onPicture.scaleX;
	out->picture[3] = onPicture.scaleZ;
	out->colour[0] = red;
	out->colour[1] = green;
	out->colour[2] = blue;
	out->colour[3] = AvPxWaterCard::Turn(16LL * surface.y);
}

#ifndef USE_D3D9
// ---- OpenGL's AvPxWater_DrawOnCard (added 2026-12-15 for the AvP port): the same frame of water, the plain water only for now (not lit per pixel, no sun, no editor's
// look or wire), through render_gl_water.cpp. What is chosen (which surfaces and tiles, which rings, which numbers) is the code above, read by both renderers

// The per-corner stream's buffers on OpenGL's card: one for each of the plan's buffers (WaterStream_Ready's twin), made when the plan's count changes
static std::vector<uint32_t> waterStreamGL;
static long long waterStreamGLPlan = -1;   // the plan they were made for
static bool waterStreamGLTried = false;   // made, or tried, for this plan

// WaterStreamGL_Ready: makes the stream's buffers on OpenGL's card when the plan's count changes, the neutral one at least; false when
// not even that could be made.
static bool WaterStreamGL_Ready()
{
	if (waterStreamGLTried && waterStreamGLPlan == AvPxWaterStreamPlanCount)
	{
		return !waterStreamGL.empty() && waterStreamGL[0] != 0;
	}

	for (uint32_t const stream : waterStreamGL)
	{
		AvPxWaterGL_ReleaseStream(stream);
	}

	waterStreamGL.clear();
	waterStreamGLPlan = AvPxWaterStreamPlanCount;
	waterStreamGLTried = true;

	AvPxWaterStreamPlan const &plan = AvPxWaterStreamPlanMade;
	size_t const count = plan.buffers.empty() ? 1 : plan.buffers.size();   // with no plan, the neutral one alone
	std::vector<AvPxWaterCorner> corners((size_t)kAvPxWaterStreamCorners);
	long long refused = 0;

	waterStreamGL.assign(count, 0);

	for (size_t b = 0; b < count; b++)
	{
		AvPxWaterStreamBuffer const one = b < plan.buffers.size() ? plan.buffers[b] : AvPxWaterStreamBuffer();

		AvPxWaterStream_Fill(AvPxWaterEdgesMade, plan.surfaces, one, corners.data());
		waterStreamGL[b] = AvPxWaterGL_MakeStream(corners.data(), corners.size() * sizeof(AvPxWaterCorner));
		refused += waterStreamGL[b] ? 0 : 1;
	}

	LogString("AvPx water stream on OpenGL: " + std::to_string((long long)count - refused) + " of " + std::to_string(count) + " buffers made"
	          + (refused ? std::string("; the tiles of the ones refused read the neutral one") : std::string())
	          + (waterStreamGL[0] ? std::string() : std::string("; not even the neutral one, so AvPx's water isn't drawn")));
	return waterStreamGL[0] != 0;
}

// The buffer tile (tx, tz) of surface s reads: the plan's, or the neutral one (0) where OpenGL has none made for it
static uint32_t WaterStreamGL_Of(int s, int tx, int tz)
{
	int const b = AvPxWaterStream_BufferOf(AvPxWaterStreamPlanMade, s, AvPxWater_StreamSurfaceOf(s), tx, tz);

	if (waterStreamGL.empty())
	{
		return 0;
	}

	return b >= 0 && (size_t)b < waterStreamGL.size() && waterStreamGL[(size_t)b] ? waterStreamGL[(size_t)b] : waterStreamGL[0];
}

// OpenGLWaterAreaSink: draws one part of a tile on OpenGL, through render_gl_water.cpp.
class OpenGLWaterAreaSink : public WaterAreaSink
{
public:
	// Draws the rings that reach quarter q of the tile, through render_gl_water.cpp; false when the card refused it.
	bool Draw(float const *ripples, int written, int q)
	{
		return AvPxWaterGL_Area(ripples, written, (uint32_t)waterQuarters[q].first, (uint32_t)waterQuarters[q].squares);
	}
};

// AvPxWater_DrawOnOpenGL: AvPx's water on OpenGL: the same surfaces, tiles, rings and numbers as on Direct3D 9, drawn plain (not lit
// per pixel, no sun, no editor's look or wire).
static void AvPxWater_DrawOnOpenGL()
{
	static bool toldNoGrid = false, toldNoStream = false, toldFirst = false;

	// the sea's own clock (above), once a frame, whether or not any water is on screen
	AvPxWater_SeaTicks();

	bool any = false;

	for (int s = 0; s < AvPxWaterSurfaceCount && s < kAvPxWaterMostSurfaces; s++)
	{
		any = any || waterOnScreen[s];
	}

	if (!any)
	{
		return;
	}

	if (!waterQuartersMade)
	{
		AvPxWaterCard::Quarters(waterQuarters, waterSquareOrder);
		waterQuartersMade = true;
	}

	if (!AvPxWaterGL_MakeGrid(waterSquareOrder, kWaterTileCorners))
	{
		return;
	}

	if (!WaterStreamGL_Ready())
	{
		if (!toldNoStream)
		{
			LogString("AvPx water on OpenGL: OpenGL would not make the water's per-corner stream, not even its neutral buffer, so AvPx's water isn't drawn");
			toldNoStream = true;
		}

		return;
	}

	// THE WATER LIT PER PIXEL, as Direct3D 9's draw decides it (AvPxWater_DrawOnCard): while the walls' lights are added per pixel, in normal vision. Gouraud, the vision modes and the level
	// editor's looks draw the plain water
	static_assert(kWaterMostLights == kAvPxWaterDrawMostLights, "the numbers' room for the lights is the shader's LightPlaces[24]");

	bool const lit = AvPxWaterGL_LitReady() && CurrentVisionMode == VISION_MODE_NORMAL && !editorWaterFlat && editorWaterWire == kEditorWaterWireNone &&
		LightingReallyDrawn() != kLightingGouraud;
	AvPxWaterLitFrame litFrame;

	litFrame.sun = false;
	litFrame.sunShadowTexture = litFrame.sunSkyTexture = 0;

	if (lit)
	{
		PixelLook_Numbers(litFrame.look);
		ShoulderLamp_LightNumbers(litFrame.lamp);

		// THE SUN ON THE WATER (Direct3D 9's draw has the same lines, with SunForTheWater): on a frame the sun lights the walls (SunIsDrawnThisFrame), the lit water takes it too, drawn with
		// lightWaterSun.psh.glsl, since the water is seen through and the sun's pass over the screen never reaches it. Asking can make the sun's pictures first, which puts back every
		// setting it changes (render_gl_sun_pictures.cpp). With no sun or no pictures this frame, the lit water is drawn as without it
		static_assert(kSunNumbers == kAvPxWaterDrawSunNumbers, "the numbers' room for the sun is the pass's kSunNumbers");

		IDirect3DTexture9 *sunShadows = 0, *sunSky = 0;

		if (SunIsDrawnThisFrame() && AvPxWaterGL_SunReady() && SunLight_IsOn() && SunLight_ForThisFrame(0, litFrame.sunNumbers, &sunShadows, &sunSky) && sunShadows && sunSky)
		{
			int sky[3] = { 0, 0, 0 };

			SunLight_SkyFill(sky);   // the sky's colour this frame, for the water to mirror

			litFrame.skyMirror[0] = (float)sky[0] / 255.0f;
			litFrame.skyMirror[1] = (float)sky[1] / 255.0f;
			litFrame.skyMirror[2] = (float)sky[2] / 255.0f;
			litFrame.skyMirror[3] = 0.0f;
			litFrame.sunShadowTexture = GLTarget_TextureOfHandle(sunShadows);
			litFrame.sunSkyTexture = GLTarget_TextureOfHandle(sunSky);
			litFrame.sun = litFrame.sunShadowTexture != 0 && litFrame.sunSkyTexture != 0;
		}
	}

	if (!AvPxWaterGL_Begin(lit ? &litFrame : 0))
	{
		return;
	}

	float red = 1.0f, green = 1.0f, blue = 1.0f;
	int phase = 0, poolSize = 0;

	WaterFrame_Numbers(&red, &green, &blue, &phase, &poolSize);

	OpenGLWaterAreaSink sink;
	long long litTiles = 0, litLights = 0;
	WaterAreaCounts measured;
	long long tiles = 0;

	for (int s = 0; s < AvPxWaterSurfaceCount && s < kAvPxWaterMostSurfaces; s++)
	{
		if (!waterOnScreen[s])
		{
			continue;
		}

		AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
		WaterSurfaceDraw drawn;

		WaterSurface_Make(surface, phase, poolSize, &drawn);

		if (!AvPxWaterGL_Surface(drawn.numbers))
		{
			continue;
		}

		for (int tx = 0; tx < surface.tilesX; tx++)
		{
			for (int tz = 0; tz < surface.tilesZ; tz++)
			{
				AvPxWaterCard::Tile const where = AvPxWaterCard::TileAt(surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.square, tx, tz);
				long long const x0 = where.x0, z0 = where.z0, reachX = where.reachX, reachZ = where.reachZ;

				if (!AvPxWater_PatchInView((int)x0, (int)z0, (int)(x0 + reachX), (int)(z0 + reachZ), surface.y, drawn.reach))
				{
					continue;
				}

				bool overNone = false;

				if (!AvPxWater_TileModuleOnScreen(surface, waterModulesOnScreen[s], tx, tz, drawn.sideways, &overNone))
				{
					continue;
				}

				AvPxWaterTileNumbers tileNumbers;

				WaterTile_Make(surface, drawn, where, red, green, blue, &tileNumbers);

				// Lit (Direct3D 9's draw has the same lines): every light that reaches the box the tile's corners can move in, the strongest first, and the floor's baked light at the
				// tile's four corners (its first corner, then along x, then along z, then the far one; 0 at every corner when the surface has none, or a list that doesn't match its tiles)
				AvPxWaterLitTile litTile;

				if (lit)
				{
					long long const top = (long long)surface.y - drawn.reach, bottom = (long long)surface.y + drawn.reach;
					int const box[6] = { (int)(x0 - drawn.sideways), (int)(top < INT_MIN ? INT_MIN : top), (int)(z0 - drawn.sideways),
					                     (int)(x0 + reachX + drawn.sideways), (int)(bottom > INT_MAX ? INT_MAX : bottom), (int)(z0 + reachZ + drawn.sideways) };
					int leftOut = 0;

					litTile.lights = ToyShadows_WaterLights(box, litTile.places, litTile.colours, kWaterMostLights, &leftOut, litTile.aim);

					for (int k = 0; k < 16; k++)
					{
						litTile.floorBase[k] = 0.0f;
					}

					size_t const cornersX = (size_t)surface.tilesX + 1;

					if (surface.floorBase.size() == cornersX * ((size_t)surface.tilesZ + 1) * 3)
					{
						size_t const at[4] = { (size_t)tz * cornersX + (size_t)tx, (size_t)tz * cornersX + (size_t)tx + 1,
						                       ((size_t)tz + 1) * cornersX + (size_t)tx, ((size_t)tz + 1) * cornersX + (size_t)tx + 1 };

						for (int k = 0; k < 4; k++)
						{
							for (int c = 0; c < 3; c++)
							{
								litTile.floorBase[k * 4 + c] = surface.floorBase[at[k] * 3 + c];
							}
						}
					}

					litTiles++;
					litLights += litTile.lights;
				}

				if (!AvPxWaterGL_Tile(WaterStreamGL_Of(s, tx, tz), tileNumbers, lit ? &litTile : 0))
				{
					continue;
				}

				// The whole tile with the rings that can reach it, in quarters when more than 200 can
				AvPxWater_WalkArea(sink, where, surface.square, 0, 0, waterRings, poolSize, drawn.scale, surface.floorDepth, &measured, drawn.sea.count ? (float)drawn.sea.rise : 48.0f);
				tiles++;
			}
		}
	}

	AvPxWaterGL_End();

	if (tiles && !toldFirst)
	{
		LogString("AvPx water on OpenGL: the first frame of water: " + std::to_string(tiles) + " tiles, " + std::to_string(measured.areas) + " parts of them, " + std::to_string(measured.ripples)
		          + " ripples handed over, " + std::to_string(poolSize) + " rings in use");
		toldFirst = true;
	}

	static bool toldLit = false;

	if (lit && litTiles && !toldLit)
	{
		LogString("AvPx water on OpenGL: the water lit per pixel, from the first frame the lights are added per pixel: " + std::to_string(litTiles) + " tiles, " + std::to_string(litLights)
		          + " lights between them (lightWater.vsh.glsl and lightWater.psh.glsl)");
		toldLit = true;
	}

	static bool toldSun = false;

	if (lit && litFrame.sun && litTiles && !toldSun)
	{
		LogString("AvPx water on OpenGL: the sun on the water, from the first frame it lights the walls: " + std::to_string(litTiles) + " tiles (lightWaterSun.psh.glsl)");
		toldSun = true;
	}
}
#endif   // not USE_D3D9

// THE LOG LINE, every 300 frames with water on screen: the surfaces and tiles drawn a frame, the ripples handed to the card (and any left out
// where the smallest quarter still had more than the 200 a draw takes), and the processor's time here
void AvPxWater_DrawOnCard()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	static int measuredFrames = 0;
	static long long measuredSurfaces = 0, measuredTiles = 0;
	static long long measuredLitFrames = 0, measuredLitTiles = 0, measuredLitLights = 0, measuredLitLeftOut = 0;   // the water lit per pixel (added 2026-12-05)
	static long long measuredLitDark = 0;   // of those tiles, the ones no light reached (added 2026-12-05 for the AvP port)
	static long long measuredSunFrames = 0;   // of the lit frames, the ones the sun was on the water (added 2026-12-05 for the AvP port)
	static long long measuredOutOfView = 0;   // the tiles of surfaces on screen that the view test left out (added 2026-12-05 for the AvP port)
	static long long measuredModulesOff = 0;  // and of those in view, the ones over none of the modules on screen (added 2026-12-05 for the AvP port)
	static long long measuredOverNone = 0;    // and of those in view, the ones over no module at all (added 2026-12-05 for the AvP port)
	static WaterAreaCounts measured;
	static double measuredMs = 0.0;
	static bool toldNoEffect = false, toldNoGrid = false, toldNoStream = false;
	static long long measuredNoStream = 0;   // tiles not drawn, the card refusing their stream (added 2026-12-05 for the AvP port)
	extern int CloakingPhase;

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	bool any = false;

	// the sea's own clock (above), once a frame, whether or not any water is on screen
	AvPxWater_SeaTicks();

	editorWaterTilesDrawn = 0;   // this frame's, counted below as each tile is drawn
	editorWaterWireTiles = editorWaterWireDraws = editorWaterWireSquares = 0;

	for (int s = 0; s < AvPxWaterSurfaceCount && s < kAvPxWaterMostSurfaces; s++)
	{
		any = any || waterOnScreen[s];
	}

	if (!any || !device)
	{
		return;
	}

	if (d3d.waterEffect == kNullEffectID)
	{
		if (!toldNoEffect)
		{
			LogString("AvPx water: shaders/water.vsh didn't load, so AvPx's water isn't drawn");
			toldNoEffect = true;
		}

		return;
	}

	if (!waterQuartersMade)
	{
		AvPxWaterCard::Quarters(waterQuarters, waterSquareOrder);
		waterQuartersMade = true;
	}

	if (!CardGrid_Ready(&waterGrid, kWaterTileCorners, device, waterSquareOrder))   // its squares quarter by quarter
	{
		if (!toldNoGrid)
		{
			LogString("AvPx water: the card wouldn't make the water's grid, so AvPx's water isn't drawn (tried again every frame)");
			toldNoGrid = true;
		}

		return;
	}

	// THE STREAM (above): made for this card and the level's plan if it isn't; without even its neutral buffer, no water is drawn
	if (!WaterStream_Ready(device))
	{
		if (!toldNoStream)
		{
			LogString("AvPx water: the card wouldn't make the water's per-corner stream, not even its neutral buffer, so AvPx's water isn't drawn");
			toldNoStream = true;
		}

		return;
	}

	LARGE_INTEGER started, ended, perSecond;
	QueryPerformanceCounter(&started);
	measuredFrames++;

	// THE WATER'S WIRE (WATERWIRE, above): every draw below as lines, and the fill put back as it was after them
	DWORD fillBefore = D3DFILL_SOLID;

	device->GetRenderState(D3DRS_FILLMODE, &fillBefore);

	if (waterWireAll)
	{
		device->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
	}

	// THE WATER LIT PER PIXEL (added 2026-12-05 for the AvP port, a PROOF: with lighting by pixel chosen the water is lit by it, and with Gouraud it
	// is drawn as before): while the walls' lights are added per pixel, in normal vision, the water is drawn by lightWater.vsh and
	// lightWater.psh, lit by every light that reaches each tile (ToyShadows_WaterLights, kshape.cpp: the level's own lights too, as none is baked into the
	// water). Gouraud, the vision modes, the level editor (which never chooses a lighting, and whose flat look and wire are its own), and a card or a folder
	// without the two shaders draw it as it always was, with water.vsh and pixel.psh
	bool const lit = d3d.lightWaterEffect != kNullEffectID && CurrentVisionMode == VISION_MODE_NORMAL && !editorWaterFlat &&
		editorWaterWire == kEditorWaterWireNone && LightingReallyDrawn() != kLightingGouraud;

	// THE SUN ON THE WATER (added 2026-12-05 for the AvP port): on a frame the sun lights the walls (SunIsDrawnThisFrame), the lit water takes it
	// too, drawn with lightWaterSun.psh: lightWater.psh with the sun's own sum (sunPass.fxh's) at the water's place and the way its waves face,
	// since the water is seen through and the sun's pass over the screen never reaches it. Gouraud never: the classic look has no sun. With no
	// sun this frame, or no such shader, the water is drawn with lightWater.psh exactly as before
	float sunNumbers[kSunNumbers];
	IDirect3DTexture9 *sunShadows = 0, *sunSky = 0;
	bool const sunny = lit && SunIsDrawnThisFrame() && d3d.lightWaterSunEffect != kNullEffectID &&
		SunForTheWater(device, sunNumbers, &sunShadows, &sunSky) && sunShadows && sunSky;

	d3d.effectSystem->SetActive(lit ? (sunny ? d3d.lightWaterSunEffect : d3d.lightWaterEffect) : d3d.waterEffect);

	// the two samplers' settings as they were, put back after the water (below)
	D3DSAMPLERSTATETYPE const sunSamplerStates[5] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };
	DWORD const sunSamplerReading[5] = { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP };
	int const sunSamplers[2] = { kWaterSunShadowSampler, kWaterSunSkySampler };
	DWORD sunSamplerWas[2][5] = { { 0 } };

	if (lit)
	{
		// how a light looks (pixel_look.h) and the lamp's cone (shoulder_lamp.h), as the light passes are sent them; the lamp's aim a tile at a time, below
		float look[4];
		float const noAim[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		PixelLook_Numbers(look);
		device->SetPixelShaderConstantF(5, look, 1);
		device->SetPixelShaderConstantF(25, noAim, 1);
		PixelLights_SetLampLook(device);   // the lamp's cone, sent from pixel_lights.cpp, the one place that sends it
		measuredLitFrames++;

		// the sun's numbers and its two pictures, the same for every tile
		if (sunny)
		{
			IDirect3DTexture9 *const pictures[2] = { sunShadows, sunSky };

			device->SetPixelShaderConstantF(kWaterSunConstants, sunNumbers, kSunNumbers / 4);

			// the sky's colour this frame, for the water to mirror (lightWater.psh, THE SKY IN THE WATER): the register after the sun's
			int sky[3] = { 0, 0, 0 };

			SunLight_SkyFill(sky);

			float const skyMirror[4] = { (float)sky[0] / 255.0f, (float)sky[1] / 255.0f, (float)sky[2] / 255.0f, 0.0f };

			device->SetPixelShaderConstantF(kWaterSunConstants + kSunNumbers / 4, skyMirror, 1);

			for (int k = 0; k < 2; k++)
			{
				device->SetTexture(sunSamplers[k], pictures[k]);

				for (int n = 0; n < 5; n++)
				{
					device->GetSamplerState(sunSamplers[k], sunSamplerStates[n], &sunSamplerWas[k][n]);
					device->SetSamplerState(sunSamplers[k], sunSamplerStates[n], sunSamplerReading[n]);
				}
			}

			measuredSunFrames++;
		}
	}

	// the level editor's flat look (R_SetEditorWater; water.vsh's c11): set every frame, as another shader may have used the register. Off while the editor's
	// wire is asked for, so the waves move the corners and the lines show what they do (R_SetEditorWaterWire)
	bool const flat = editorWaterFlat && editorWaterWire == kEditorWaterWireNone;
	float const editorLook[4] = { flat ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };
	device->SetVertexShaderConstantF(11, editorLook, 1);

	// The game's view and projection, as the level's fixed walls get them (SurfaceStatic_SetShaderNumbers), but this frame's own ViewMatrix
	device->SetVertexShaderConstantF(0, ViewMatrix, 3);
	D3DXMATRIX down;
	D3DXMatrixTranspose(&down, &d3d.matProjection);
	device->SetVertexShaderConstantF(3, (const float *)&down, 4);

	// the grid (stream 0) and the per-corner stream (stream 1, set a tile at a time below): waterEdgeDecl
	bool worked = d3d.waterEdgeDecl && d3d.waterEdgeDecl->declaration && d3d.waterEdgeDecl->Set();
	worked = SUCCEEDED(device->SetStreamSource(0, waterGrid.corners, 0, 2 * sizeof(float))) && worked;
	worked = SUCCEEDED(device->SetIndices(waterGrid.indices)) && worked;

	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
	ChangeFilteringMode(0, FILTERING_BILINEAR_ON);
	ChangeTextureAddressMode(0, TEXTURE_WRAP);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	// the vision's colours, the cloaking phase and this frame's rings: the same for both renderers (WaterFrame_Numbers)
	float red = 1.0f, green = 1.0f, blue = 1.0f;
	int phase = 0, poolSize = 0;

	WaterFrame_Numbers(&red, &green, &blue, &phase, &poolSize);

	for (int s = 0; worked && s < AvPxWaterSurfaceCount && s < kAvPxWaterMostSurfaces; s++)
	{
		if (!waterOnScreen[s])
		{
			continue;
		}

		AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
		bool const wire = editorWaterWire == kEditorWaterWireEvery || editorWaterWire == s;   // the editor's wire on it (none in the game)
		WaterSurfaceDraw drawn;   // its numbers, the same for both renderers (WaterSurface_Make)

		WaterSurface_Make(surface, phase, poolSize, &drawn);

		AvPxWaterCard::Sea const &sea = drawn.sea;
		float const scale = drawn.scale;
		int const sideways = drawn.sideways, reach = drawn.reach;
		int const waveCount = drawn.numbers.waveCount;
		R_SetTexture(0, (texID_t)surface.texture);
		measuredSurfaces++;

		device->SetVertexShaderConstantF(212, drawn.numbers.height, 1);
		device->SetVertexShaderConstantF(225, drawn.numbers.ways, waveCount);
		device->SetVertexShaderConstantF(241, drawn.numbers.wind, 1);

		int const waveLoop[4] = { waveCount, 0, 1, 0 };

		device->SetVertexShaderConstantI(1, waveLoop, 1);

		static_assert(AvPxWaterCard::kTileSquares == kAvPxWaterTileSquares, "the card's sums and the reader's tiles are the same grid");

		for (int tx = 0; worked && tx < surface.tilesX; tx++)
		{
			for (int tz = 0; worked && tz < surface.tilesZ; tz++)
			{
				// the reader keeps every number here small (AvPxRules::WaterTiles: at most 4096 tiles); avpx_water_card.h's sums are 64-bit
				AvPxWaterCard::Tile const where = AvPxWaterCard::TileAt(surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.square, tx, tz);
				long long const x0 = where.x0, z0 = where.z0, reachX = where.reachX, reachZ = where.reachZ;

				if (!AvPxWater_PatchInView((int)x0, (int)z0, (int)(x0 + reachX), (int)(z0 + reachZ), surface.y, reach))
				{
					measuredOutOfView++;
					continue;
				}

				bool overNone = false;

				if (!AvPxWater_TileModuleOnScreen(surface, waterModulesOnScreen[s], tx, tz, sideways, &overNone))
				{
					// in view, but over none of the modules on screen, or over no module at all (added 2026-12-05 for the AvP port)
					measuredModulesOff += overNone ? 0 : 1;
					measuredOverNone += overNone ? 1 : 0;
					continue;
				}

				// ITS STREAM (stream 1, beside the grid): its own buffer, a shared one, or the neutral one (WaterStream_Ready made at least that); a tile is
				// never drawn reading a stream that isn't there
				int const streamBuffer = WaterStream_BufferOf(s, tx, tz);
				IDirect3DVertexBuffer9 *const stream = (size_t)streamBuffer < waterStreamBuffers.size() ? waterStreamBuffers[(size_t)streamBuffer] : 0;

				if (!stream || FAILED(device->SetStreamSource(1, stream, 0, sizeof(AvPxWaterCorner))))
				{
					measuredNoStream++;
					continue;
				}

				// Lit (above): every light that reaches the box the tile's corners can move in, the strongest first (lightWater.psh: its count in i0,
				// for the loop, and in c29, where it stops)
				if (lit)
				{
					long long const top = (long long)surface.y - reach, bottom = (long long)surface.y + reach;
					int const box[6] = { (int)(x0 - sideways), (int)(top < INT_MIN ? INT_MIN : top), (int)(z0 - sideways),
					                     (int)(x0 + reachX + sideways), (int)(bottom > INT_MAX ? INT_MAX : bottom), (int)(z0 + reachZ + sideways) };
					float places[kWaterMostLights * 4];
					float colours[kWaterMostLights * 4];
					float aim[4];
					int leftOut = 0;
					int const lights = ToyShadows_WaterLights(box, places, colours, kWaterMostLights, &leftOut, aim);
					int const loop[4] = { lights, 0, 1, 0 };
					float const count[4] = { (float)lights, 0.0f, 0.0f, 0.0f };

					if (lights > 0)
					{
						device->SetPixelShaderConstantF(30, places, lights);
						device->SetPixelShaderConstantF(30 + kWaterMostLights, colours, lights);
					}

					device->SetPixelShaderConstantF(25, aim, 1);
					device->SetPixelShaderConstantI(0, loop, 1);
					device->SetPixelShaderConstantF(29, count, 1);
					measuredLitTiles++;
					measuredLitLights += lights;
					measuredLitLeftOut += leftOut;
					measuredLitDark += lights == 0 ? 1 : 0;

					// THE FLOOR'S BAKED LIGHT at the tile's four corners (lightWater.vsh's FloorBase, c237 to c240; projload.cpp WaterFloorBase, a coarse first
					// version, added 2026-12-05 for the AvP port): its first corner, then along x, then along z, then the far one. 0 at every corner when the
					// surface has none, or a list that doesn't match its tiles
					float base[16] = { 0.0f };
					size_t const cornersX = (size_t)surface.tilesX + 1;

					if (surface.floorBase.size() == cornersX * ((size_t)surface.tilesZ + 1) * 3)
					{
						size_t const at[4] = { (size_t)tz * cornersX + (size_t)tx, (size_t)tz * cornersX + (size_t)tx + 1,
						                       ((size_t)tz + 1) * cornersX + (size_t)tx, ((size_t)tz + 1) * cornersX + (size_t)tx + 1 };

						for (int k = 0; k < 4; k++)
						{
							for (int c = 0; c < 3; c++)
							{
								base[k * 4 + c] = surface.floorBase[at[k] * 3 + c];
							}
						}
					}

					device->SetVertexShaderConstantF(237, base, 4);
				}

				// this tile's numbers, the same for both renderers (WaterTile_Make), set into the registers
				AvPxWaterTileNumbers tileNumbers;

				WaterTile_Make(surface, drawn, where, red, green, blue, &tileNumbers);

				device->SetVertexShaderConstantF(213, tileNumbers.waves, waveCount);
				device->SetVertexShaderConstantF(242, tileNumbers.gusts, 2);
				device->SetVertexShaderConstantF(244, tileNumbers.sides, 1);
				device->SetVertexShaderConstantF(7, tileNumbers.tile, 1);
				device->SetVertexShaderConstantF(8, tileNumbers.reach, 1);
				device->SetVertexShaderConstantF(9, tileNumbers.picture, 1);
				device->SetVertexShaderConstantF(10, tileNumbers.colour, 1);

				// The whole tile with the rings that can reach it (avpx_water_card.h: those further than their radius from it in x or z add
				// nothing); in quarters when more than 200 can
				D3DWaterAreaSink sink(device, wire, tileNumbers.colour);

				worked = AvPxWater_WalkArea(sink, where, surface.square, 0, 0, waterRings, poolSize, scale, surface.floorDepth, &measured, sea.count ? (float)sea.rise : 48.0f);
				measuredTiles++;
				editorWaterTilesDrawn++;
				editorWaterWireTiles += wire ? 1 : 0;
			}
		}
	}

	device->SetStreamSource(0, NULL, 0, 0);
	device->SetStreamSource(1, NULL, 0, 0);
	device->SetRenderState(D3DRS_FILLMODE, fillBefore);

	// THE SUN ON THE WATER (above): its pictures off their samplers, as the game's light passes leave them (nothing stays on a sampler while
	// its picture may be drawn on again), and the samplers' settings as they were
	if (sunny)
	{
		for (int k = 0; k < 2; k++)
		{
			device->SetTexture(sunSamplers[k], NULL);

			for (int n = 0; n < 5; n++)
			{
				device->SetSamplerState(sunSamplers[k], sunSamplerStates[n], sunSamplerWas[k][n]);
			}
		}
	}

	QueryPerformanceCounter(&ended);
	QueryPerformanceFrequency(&perSecond);
	measuredMs += 1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart;

	if (!worked)
	{
		LogString("AvPx water: the card refused a tile, so the rest of this frame's water isn't drawn");
	}

	if (measuredFrames == 300)
	{
		LogString("AvPx water on the card: over 300 frames with water on screen, " + std::to_string(measuredMs / 300.0) + " ms a frame here (the processor), "
		          + std::to_string(measuredSurfaces / 300.0) + " surfaces and " + std::to_string(measuredTiles / 300.0) + " tiles of "
		          + std::to_string(kWaterTileCorners * kWaterTileCorners) + " corners a frame, " + std::to_string(measured.areas / 300.0)
		          + " draws a frame (a tile, or its quarters where more than " + std::to_string(kWaterMostRipplesATile) + " rings reach it), "
		          + std::to_string(measured.ripples / 300.0) + " ripples handed to the card a frame, at most " + std::to_string(measured.most)
		          + " for a draw, " + std::to_string(measured.past) + " left out where the smallest quarter still had more, "
		          + std::to_string(AvPxRingsLeftOut) + " rings left out as AvPx's " + std::to_string(AvPxWaterCard::kMostRings)
		          + " were in use; " + std::to_string(measured.overFloor) + " of the draws had waves and rings that, all at their deepest at once, "
		          + "would reach their floor (a trough stops there)");

		// the water lit per pixel (added 2026-12-05 for the AvP port): how often, and how many lights a tile had
		LogString("AvPx water lit per pixel: " + std::to_string(measuredLitFrames) + " of the 300 frames, " + std::to_string(measuredLitTiles) + " tiles lit, "
		          + std::to_string(measuredLitTiles ? (double)measuredLitLights / (double)measuredLitTiles : 0.0) + " lights a tile, at most "
		          + std::to_string(kWaterMostLights) + "; " + std::to_string(measuredLitLeftOut) + " left out past them (the weakest at their tile); "
		          + std::to_string(measuredLitDark) + " tiles no light reached; the sun on the water in " + std::to_string(measuredSunFrames)
		          + " of the lit frames");

		// the tiles left out (added 2026-12-05 for the AvP port): of the surfaces on screen, the tiles a frame the view test left out, then of
		// those in view, the ones over modules none of which is on screen, and the ones over no module at all
		LogString("AvPx water's tiles left out: " + std::to_string(measuredOutOfView / 300.0) + " a frame out of view (AvPxWater_PatchInView), "
		          + std::to_string(measuredModulesOff / 300.0) + " a frame in view but over no module on screen, " + std::to_string(measuredOverNone / 300.0)
		          + " a frame in view but over no module at all (AvPxWater_TileModuleOnScreen)");
		if (measuredNoStream > 0)
		{
			LogString("AvPx water stream: " + std::to_string(measuredNoStream) + " tiles in the 300 frames not drawn, the card refusing their stream");
		}

		measuredNoStream = 0;
		measuredFrames = 0;
		measuredSurfaces = measuredTiles = 0;
		measuredLitFrames = measuredLitTiles = measuredLitLights = measuredLitLeftOut = measuredLitDark = measuredSunFrames = 0;
		measuredOutOfView = measuredModulesOff = measuredOverNone = 0;
		measured = WaterAreaCounts();
		AvPxRingsLeftOut = 0;
		measuredMs = 0.0;
	}
#else
	// OpenGL's own (above): the plain water through render_gl_water.cpp
	AvPxWater_DrawOnOpenGL();
#endif   // USE_D3D9
}

// THE WATER'S HEIGHT AT A POINT, FOR THE VIEW'S WATERLINE (added 2026-12-05 for the AvP port; avpx_water_card.h SeaDrawnAt says how): surface s's
// water at world (x, z), in world y, as the card draws it this frame, triangle for triangle: its waves (the wind's sea, or stock's two with no wind),
// the wind's sideways moves, and every ring the card's pool holds, at the surface's height, never deeper than its floor. False, with *y untouched,
// for a surface that isn't one, or a point outside its rectangle (the moves never carry water past it) or not a number (Tao 3: the point comes from
// the eye's place).
// It reads the same clocks as the card: the game's CloakingPhase for stock's two waves, and the sea's own (AvPxWater_SeaTicks) for the wind's.
// With wind, each corner's waves are faded by the same calm byte the card reads from the per-corner stream (AvPxWaterStream_CornerCalm; modified
// 2026-12-05 for the AvP port); false where there is no stream, as the card then draws no water

// The surface's numbers as the card has them this frame (surface s, for its calm)
static AvPxWaterCard::SeaSurface AvPxWater_SeaSurfaceOf(int s, AvPxWaterSurface const &surface)
{
	extern int CloakingPhase;
	AvPxWaterCard::SeaSurface sea;

	sea.calmAt = AvPxWaterStream_CornerCalm;
	sea.calmSurface = s;
	sea.heightScale = AvPxWaterCard::HeightScale(surface.height);
	sea.sea = AvPxWater_SurfaceSea(surface, sea.heightScale);
	sea.stockSwell = AvPxWaterCard::SwellPhase(CloakingPhase, surface.swellSpeed);
	sea.ticks = AvPxWater_SeaTicks();
	sea.swellPercent = surface.swellSpeed;
	sea.square = surface.square;
	sea.sharpness = surface.sharpness;
	sea.ringEdge = surface.ringEdge;
	sea.floorDepth = surface.floorDepth;
	sea.xMin = surface.xMin;
	sea.zMin = surface.zMin;
	sea.xMax = surface.xMax;
	sea.zMax = surface.zMax;
	return sea;
}

// AvPxWater_SeaYAt: the height the drawn water of surface s has at (x, z) now, its waves and rings as the card draws them, for the view's
// waterline; false for a surface that is not there, or a place outside its box.
bool AvPxWater_SeaYAt(int s, double x, double z, double *y)
{
	if (s < 0 || s >= AvPxWaterSurfaceCount || s >= kAvPxWaterMostSurfaces || !y)
	{
		return false;
	}

	AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];

	if (!(x >= surface.xMin && x <= surface.xMax && z >= surface.zMin && z <= surface.zMax))
	{
		return false;
	}

	AvPxWaterCard::SeaSurface const sea = AvPxWater_SeaSurfaceOf(s, surface);

	// the rings that can reach the corners the drawn water at (x, z) is made from (within the wind's moves and kSeaLook + 1 squares of it), from the
	// pools the card reads (AvPxWater_DrawOnCard): AvPx's surfaces' own, then stock's
	static AvPxWaterCard::Ripple ringsNear[AvPxWaterCard::kMostRings + kWaterStockRingsRoom];
	double const margin = (AvPxWaterCard::kSeaLook + 1.0) * surface.square + sea.sea.sideways + 1.0;
	AvPxWaterCard::Tile const around = { (long long)floor(x - margin), (long long)floor(z - margin), (long long)ceil(2.0 * margin), (long long)ceil(2.0 * margin) };
	int const avpxRings = AvPxRingsInUse < AvPxWaterCard::kMostRings ? AvPxRingsInUse : AvPxWaterCard::kMostRings;
	int const stockRings = RippleStorageSize < kWaterStockRingsRoom ? RippleStorageSize : kWaterStockRingsRoom;
	int count = 0;

	for (int r = 0; r < avpxRings + stockRings; r++)
	{
		RIPPLE const &ring = r < avpxRings ? AvPxRingStorage[r] : RippleStorage[r - avpxRings];
		AvPxWaterCard::Ripple const one = { ring.Active, ring.X, ring.Z, ring.Amplitude, ring.Radius };

		if (AvPxWaterCard::Reaches(one, around))
		{
			ringsNear[count++] = one;
		}
	}

	AvPxWaterCard::SeaDrawn drawn;

	if (!AvPxWaterCard::SeaDrawnAt(sea, ringsNear, count, x, z, &drawn))
	{
		return false;
	}

	*y = (double)surface.y + drawn.offset;
	return true;
}

// The most surface s's water can stand off its still y this frame, up or down, in *most, as the card's view test works it out: all its waves and
// every ring that can reach it adding up at once, at its height (down, it stops at its floor as well). The wind's sideways moves change no height.
// False, with *most untouched, for a surface that isn't one
bool AvPxWater_SeaMost(int s, double *most)
{
	if (s < 0 || s >= AvPxWaterSurfaceCount || s >= kAvPxWaterMostSurfaces || !most)
	{
		return false;
	}

	AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
	float const scale = AvPxWaterCard::HeightScale(surface.height);
	AvPxWaterCard::Sea const sea = AvPxWater_SurfaceSea(surface, scale);
	AvPxWaterCard::Tile const whole = { surface.xMin, surface.zMin, (long long)surface.xMax - surface.xMin, (long long)surface.zMax - surface.zMin };
	long long rise = sea.count ? (long long)ceil(sea.rise) : 48;
	int const avpxRings = AvPxRingsInUse < AvPxWaterCard::kMostRings ? AvPxRingsInUse : AvPxWaterCard::kMostRings;
	int const stockRings = RippleStorageSize < kWaterStockRingsRoom ? RippleStorageSize : kWaterStockRingsRoom;

	for (int r = 0; r < avpxRings + stockRings; r++)
	{
		RIPPLE const &ring = r < avpxRings ? AvPxRingStorage[r] : RippleStorage[r - avpxRings];

		if (AvPxWaterCard::Reaches(AvPxWaterCard::Ripple{ ring.Active, ring.X, ring.Z, ring.Amplitude, ring.Radius }, whole))
		{
			long long const amplitude = ring.Amplitude;
			rise += amplitude < 0 ? -amplitude : amplitude;
		}
	}

	*most = ceil((double)rise * scale);
	return true;
}

// AvPx's RAIN IN THE WORLD, ON THE CARD (2026-11-30: in the world's own space, up to 1000 drops per 100 m2).
//
// Every raining module keeps its drops over its OPEN SKY (its roof map's cells open to the rain; with none, its whole box), at its own intensity: its
// stretch of the pool is shared out per open sky when the drops are made (RainWorld_Make, AvPxRainWorld::SharesPerOpenSky). The drops live in one buffer
// on the card, made once a level, at its start (AvPxRain_MakeOnCard) or when its rain is first drawn if not then: a drop is a fixed column in the
// world, where it starts at its module's top and the y it stops at. That stop is found by following the drop's slant (stock's drift, 5 m a second in x
// against 15 to 23 down) through the roof map, so it never falls under a roof, nor past the module's box. rain.vsh moves every drop down its column
// by the time alone and draws it as the game's own rain is drawn; far away it thins out by each drop's rank and fades, so it never ends at a line. Each
// frame only the modules on screen are drawn (AvPxRain_DrawOnCard, in the frame's last drawing). Nothing of it is in the main list.
static IDirect3DVertexBuffer9 *rainWorldBuffer = 0;
static LPDIRECT3DDEVICE9 rainWorldDevice = 0;   // the card it was made on
static int rainWorldPool = 0;                    // the level's drops, every module's stretch together (the reader's shares by box, then RainWorld_Make's
                                                 // per open sky: at most kAvPxRainMostDrops)
static bool rainWorldTried = false;              // RainWorld_Make has run for this level (made or not: it isn't tried again every frame)
static std::vector<char> rainOnScreen;           // this frame: each raining module, whether it is on screen
static double rainTime = 0.0;                    // the rain's own clock, in seconds since the level's rain was read
static std::vector<AvPxRainWorld::Box> rainReach;   // each raining module's rain column box (AvPxRainWorld::RainReach): drawn when it comes within
                                                    // kAvPxRainNoneDrawn of the camera, on screen or not

// RainWorldCorner, one corner of one drop as rain.vsh takes it, is in avpx_rain_card.h, with the sink the drops are written into (moved there 2026-12-15 for the AvP port)

// RainWorld_Release: lets the rain's buffer on the card go.
static void RainWorld_Release()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	if (rainWorldBuffer)
	{
		rainWorldBuffer->Release();
		rainWorldBuffer = 0;
	}

	rainWorldDevice = 0;
#else
	AvPxRainGL_Forget();   // OpenGL's own: the drops it holds (render_gl_rain.cpp)
#endif   // USE_D3D9
}

// The rain's measure for its log line (AvPxRain_Draw). It is made new with each level's pool, so a level's lines count only that level's own
// frames: the early flushes of the level before, or of the menus between, never land in its first line
struct AvPxRainMeasure
{
	int frames = 0;                                  // frames since the last line
	int lastFrame = -1;
	long long onScreen = 0, drawn = 0, nearOnly = 0;   // nearOnly: drawn by distance alone, not on AvP's screen list
	double cardMs = 0.0;
	long long earlyFlushesAtLastLine = -1;           // -1: taken at the level's first frame of rain
};

// rainMeasure: what the rain's log line adds up.
static AvPxRainMeasure rainMeasure;

// THE ROOM AvPx's MAIN LIST WRITERS LEAVE FOR THE REST OF THE FRAME (a broken feature in a release candidate holds the release). AvPx's waterfall sheets are drawn after the landscape, and the game still adds to the same list after them: the see-through
// polygons (OutputTranslucentPolyList, right after), then the weapon and the HUD's models (MaintainHUD, hud.cpp: the weapon list shares the main
// list's corners). Those are the game's own writers, so when they find the list full they draw it out early, and a mid-frame flush draws the
// walls before their lights and shadows: the 11-29 dark walls. The Colony storm (2026-11-30, LargeSpace at 100 drops per 100 m2) did exactly that
// with the rain, when it was in the main list: 20,479 of its 20,480 corners and 6 early flushes in 300 frames; the same view without it, 0.
// So AvPx asks for its own corners AND this room: the see-through polygons already waiting (their exact corners, kshape.cpp) and the allowance
// for the weapon and the HUD, which are drawn after and can't be counted yet (avpxRoomForTheHud, learned: avpx_list_room.h). glass, when asked
// for, is the see-through polygons' part
extern int TranslucentPolygons_Corners(void);

// AvPxMainList_RoomToLeave: how many corners of the main list AvPx's writers leave free: the glass still to come and the weapon's and
// the HUD's allowance (see above); glass, when asked for, gets the glass's part.
static uint32_t AvPxMainList_RoomToLeave(uint32_t *glass = nullptr)
{
	int const waiting = TranslucentPolygons_Corners();
	uint32_t const corners = waiting > 0 ? (uint32_t)waiting : 0;

	if (glass)
	{
		*glass = corners;
	}

	return corners + avpxRoomForTheHud;
}

// After AvPx's last main list writer (the waterfall sheets): what the frame draws after it is measured by its last drawing (ExecuteBuffer)
void AvPxMainList_NoteTheEnd()
{
	if (!mainList)
	{
		return;
	}

	afterAvPxOpen = true;
	afterAvPxCorners = mainList->GetVertexCount();
	afterAvPxGlass = AvPxMainList_RoomToLeave() - avpxRoomForTheHud;
	afterAvPxFlushes = earlyFlushesEver;
}

// AvPxRain_ForgetDrops: forgets the last level's rain and takes this level's number of drops (0 when it is not 0 to kAvPxRainMostDrops).
void AvPxRain_ForgetDrops(int drops)
{
	// the last level's drops let go of; this level's are made at its start (AvPxRain_MakeOnCard), or when its rain is first drawn if not then
	RainWorld_Release();
	rainWorldPool = drops >= 0 && drops <= kAvPxRainMostDrops ? drops : 0;
	rainWorldTried = false;
	rainOnScreen.clear();
	rainReach.clear();
	rainTime = 0.0;
	rainMeasure = AvPxRainMeasure();
	AvPxEarlyFlushLines_Forget();
}

// Every drop of every raining module, written into a new buffer on the card (managed, so a reset of the device keeps it).
// First the drops are shared out PER OPEN SKY (AvPxRainWorld::SharesPerOpenSky): each module's area open to the sky at its own
// intensity, every share shrunk alike when the level asks for more than kAvPxRainMostDrops, so the pool fills and two rooms of one intensity rain alike
// under their skies. Each module's stretch (firstDrop, drops) is laid out again from those shares, one after another, and the buffer is made for them.
// A drop then gets 8 tries at a random place over a random cell open to the sky (with no roof map, anywhere in the box) with a fall of at least
// kAvPxRoofLeastFall. A place past the box's edge, in a cell the box cuts, is a failed try (moved onto the edge, such places made a curtain of
// rain on that face). A drop that finds none is written with no fall, and rain.vsh draws nothing of it. Its fall is followed down its slant in at most
// AvPxRainWorld::kMostSteps steps (Tao 3: a hostile box as tall as the reader takes still costs that).

// Made into a sink: Direct3D 9 gives one that makes a buffer on its card (D3DRainSink, below), OpenGL one that keeps the drops and sends them to its own (render_gl_rain.cpp).
static bool RainWorld_Make(AvPxRainSink &sink)
{
	if (rainWorldPool <= 0)
	{
		return false;
	}

	int const count = AvPxRainModuleCount < kAvPxRainMostModules ? AvPxRainModuleCount : kAvPxRainMostModules;
	unsigned long long levelHash = 0xCBF29CE484222325ULL;   // THE LEVEL'S SEED: its rain data, every module's index, box and intensity, in order

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &q = AvPxRainModules[r];
		int const v[8] = { q.index, q.xMin, q.yMin, q.zMin, q.xMax, q.yMax, q.zMax, q.intensity };

		levelHash = AvPxRainWorld::RainFnv64(levelHash, v, sizeof v);
	}

	std::vector<AvPxRainWorld::Box> boxes;
	std::vector<AvPxRoofMap const *> roofMaps;
	std::vector<int> intensities;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		AvPxRainWorld::Box box;

		box.xMin = rain.xMin;
		box.yMin = rain.yMin;
		box.zMin = rain.zMin;
		box.xMax = rain.xMax;
		box.yMax = rain.yMax;
		box.zMax = rain.zMax;
		boxes.push_back(box);

		// a roof map that can't be cut into cells is no roof map: the module rains in its whole box
		bool const mapped = r < (int)AvPxRainRoofs.size() && AvPxRainRoofs[(size_t)r].cellsX > 0 && AvPxRainRoofs[(size_t)r].cellsZ > 0 && AvPxRainRoofs[(size_t)r].cell > 0;

		roofMaps.push_back(mapped ? &AvPxRainRoofs[(size_t)r] : nullptr);
		intensities.push_back(rain.intensity);
	}

	// THE OVERLAP RULE (2026-11-30): with every module ticked and the line from the sky, two modules whose boxes share an x, z would
	// both land drops on the same roof: double rain. Over a point, rain lands on the highest face any raining room's map meets there, and that landing
	// belongs to the FIRST room, in the level's order, whose box holds it, or, when it met nothing (a box's bottom), to the room below it
	// (AvPxRainWorld::PointOwner, LandingOwner). Each module rains from a copy of its map keeping only the open cells not wholly another's
	// (CellOwnedByAnother), and shares the pool by those; a drop whose own landing place is another's is a failed try (below). The log line counts what
	// was left to another room. THE GRID: every raining box in a coarse grid, so the rule and the drops' walks read only the
	// rooms over an x, z, all of it under one bound of room reads (Tao 3)
	AvPxRainWorld::RoomGrid roomGrid;

	roomGrid.Build(boxes);

	long long roomReadsLeft = AvPxRainWorld::kMostRoomReads, pointsPastBound = 0;

	// The raining rooms (every box and map, through the grid, under the bound): what the rule reads, and a drop's walk off its own map
	AvPxRainWorld::Others others;

	others.boxes = &boxes;
	others.maps = &roofMaps;
	others.grid = &roomGrid;
	others.readsLeft = &roomReadsLeft;
	others.pastBudget = &pointsPastBound;

	std::vector<AvPxRoofMap> ownedMaps((size_t)count);   // never resized below, so the pointers into it hold
	long long doubleCells = 0, doubleArea = 0;
	int64_t ownStarted, ownEnded, ownPerSecond;

	ownStarted = Platform_Ticks();

	for (int r = 0; r < count; r++)
	{
		if (!roofMaps[(size_t)r])
		{
			continue;
		}

		AvPxRoofMap const &map = *roofMaps[(size_t)r];
		AvPxRoofMap &mine = ownedMaps[(size_t)r];
		AvPxRainWorld::Box const &box = boxes[(size_t)r];

		mine = map;   // the whole map (stops, landings, doors), then only its own open cells
		mine.open.clear();

		for (int const k : map.open)
		{
			if (k < 0 || k >= map.cellsX * map.cellsZ || (size_t)k >= map.stop.size())
			{
				continue;
			}

			if (AvPxRainWorld::CellOwnedByAnother(others, r, map, k))
			{
				doubleCells++;
				doubleArea += (long long)map.cell * map.cell;
			}
			else
			{
				mine.open.push_back(k);
			}
		}

		roofMaps[(size_t)r] = &mine;
	}

	ownEnded = Platform_Ticks();
	ownPerSecond = Platform_TicksPerSecond();
	LogString("AvPx rain: the overlap rule: " + std::to_string(doubleCells) + " open cells (" + std::to_string(doubleArea / 1000000)
	          + " m2) wholly another room's and left to it (double rain avoided), in "
	          + std::to_string(ownPerSecond ? 1000.0 * (double)(ownEnded - ownStarted) / (double)ownPerSecond : 0.0) + " ms");

	// A STORM ROUND THE EYE (the rain and snow proof of concept, 2026-12-22): when the run asked for weather on every module, the pool is not shared out by open area alone, which would
	// give a level's far corners the flakes the player stands in. Each module's intensity is weighted by how far its box is from the camera, the player's place when this is first made:
	// whole within 35 metres, down to a twentieth at 120 metres and more. The pool is the same; most of it falls where he is
	std::vector<char> nearEye((size_t)count, 0);   // the modules within 35 metres of the eye, for the log

	if (AvPxWeather_Ask().kind != AvPxWeatherAsk::None)
	{
		double const eyeX = (double)Global_VDB_Ptr->VDB_World.vx, eyeZ = (double)Global_VDB_Ptr->VDB_World.vz;

		for (int r = 0; r < count && r < (int)intensities.size(); r++)
		{
			AvPxRainModule const &box = AvPxRainModules[r];
			double const dx = eyeX < box.xMin ? box.xMin - eyeX : (eyeX > box.xMax ? eyeX - box.xMax : 0.0);
			double const dz = eyeZ < box.zMin ? box.zMin - eyeZ : (eyeZ > box.zMax ? eyeZ - box.zMax : 0.0);
			double const away = sqrt(dx * dx + dz * dz);
			double const weight = away <= 35000.0 ? 1.0 : (away >= 120000.0 ? 0.05 : 1.0 - 0.95 * (away - 35000.0) / 85000.0);

			intensities[(size_t)r] = intensities[(size_t)r] > 0 ? (int)(intensities[(size_t)r] * weight) + 1 : 0;
			nearEye[(size_t)r] = away <= 35000.0 ? 1 : 0;
		}
	}

	std::vector<int> const shares = AvPxRainWorld::SharesPerOpenSky(boxes, roofMaps, intensities, kAvPxRainMostDrops, AvPxWeather_Ask().kind == AvPxWeatherAsk::None ? 1 : 3);
	int pool = 0;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule &rain = AvPxRainModules[r];

		rain.firstDrop = pool;
		rain.drops = r < (int)shares.size() ? shares[(size_t)r] : 0;
		pool += rain.drops;   // together at most kAvPxRainMostDrops (RainDrops never shares out more than its pool)
	}

	rainWorldPool = pool;

	// THE STORM, in numbers, for the log: the flakes within 35 metres of the eye, the open sky they fall from, and what that makes in the air (their column is the lowest 12 metres of the fall)
	if (AvPxWeather_Ask().kind != AvPxWeatherAsk::None)
	{
		long long nearDrops = 0, nearArea = 0;

		for (int r = 0; r < count; r++)
		{
			if (nearEye[(size_t)r])
			{
				nearDrops += AvPxRainModules[r].drops;
				nearArea += AvPxRainWorld::OpenArea(boxes[(size_t)r], roofMaps[(size_t)r]);
			}
		}

		double const squareMetres = (double)nearArea / 1000000.0;

		LogString("AvPx weather: " + std::to_string(pool) + " " + (AvPxWeather_Ask().kind == AvPxWeatherAsk::Snow ? "flakes" : "drops") + " in the level; within 35 metres of the eye "
		          + std::to_string(nearDrops) + " from " + std::to_string((long long)squareMetres) + " square metres of open sky: "
		          + std::to_string(squareMetres > 0.0 ? (double)nearDrops / squareMetres : 0.0) + " for each square metre, about "
		          + std::to_string(squareMetres > 0.0 ? (double)nearDrops / squareMetres / 12.0 : 0.0) + " for each cubic metre of air above it");
	}

	if (pool <= 0)
	{
		LogString("AvPx rain: no raining module has a cell open to the sky, so no drops are made");
		return true;   // nothing to draw: there is no buffer, and it isn't tried again this level
	}

	uint32_t const bytes = (uint32_t)pool * 3 * sizeof(RainWorldCorner);   // at most 131,072 x 132 bytes (3 corners of 44): 17.3 MB

	RainWorldCorner *const corners = sink.Begin(bytes);

	if (!corners)
	{
		return false;
	}

	int64_t started, ended, perSecond;
	started = Platform_Ticks();
	memset(corners, 0, bytes);

	long long made = 0, unmade = 0, pastTheBox = 0, notItsOwn = 0;
	std::vector<int> madeIn((size_t)count, 0);   // each module's drops made, for its log line

	// RAIN FROM THE SKY (2026-11-30: drops fall from the sky's height). The level's sky is its highest raining box top; each module's is that, held to at most
	// 64 m above its own top (Tao 3: a hostile box can't put the sky kilometres up), and the roof map runs its lines from the same height, so a
	// cell's stop is where a drop from the sky lands. A drop picks its landing over an open cell first and starts UPWIND at the sky (its x less its
	// drift over the fall), so a long fall never drifts out of its module before it lands. eyeSky and eyeBox measure the rain at eye level: each
	// column's share of time in its bottom 3 m, summed (a drop's phase is uniform), from the sky and if the same column began at its box top
	long long levelSky = 0;

	for (int r = 0; r < count; r++)
	{
		levelSky = r == 0 || AvPxRainModules[r].yMin < levelSky ? AvPxRainModules[r].yMin : levelSky;
	}

	levelSky = AvPxRainSkyKnown ? AvPxRainSky : levelSky;   // the roof map's own sky, so drops start where its lines do; else the raining tops'

	rainReach.assign((size_t)count, AvPxRainWorld::Box());

	// THE DOORS: the highest shut door face over any raining cell (the smallest doorStop where a door is), to count the drops whose path, below it,
	// is where no raining room's map holds it (a door there isn't read), and how many drops pass each door
	long long highestDoor = 0;
	bool anyDoor = false;
	long long doorDrops[AvPxRainDoors::kMost + 1] = {};
	long long pathsUnread = 0;

	for (int r = 0; r < count; r++)
	{
		AvPxRoofMap const *const map = roofMaps[(size_t)r];

		for (size_t c = 0; map && c < map->doorSlot.size() && c < map->doorStop.size(); c++)
		{
			if (map->doorSlot[c] != 0 && (!anyDoor || map->doorStop[c] < highestDoor))
			{
				highestDoor = map->doorStop[c];
				anyDoor = true;
			}
		}
	}
	double eyeSky = 0.0, eyeBox = 0.0;
	long long eyeOpen = 0;   // the open sky of the modules with drops, in square units

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		AvPxRoofMap const *const roofs = roofMaps[(size_t)r];

		// Laid out just above, inside the pool; checked again here, as nothing is written past it. A module with a roof map but no open cell has no share
		if (rain.drops <= 0 || rain.firstDrop < 0 || rain.drops > pool - rain.firstDrop || (roofs && roofs->open.empty()))
		{
			continue;
		}

		AvPxRainWorld::Box const &box = boxes[(size_t)r];
		long long const sky = AvPxRainWorld::SkyStart(levelSky, box.yMin);
		// the most drift a drop of this module can have (stock's steepest slant, (255 + 5000) / 15000, through its wind), and toward where
		double mostX = 0.0, mostZ = 0.0;

		AvPxRainWorld::Drift(rain.windDirection, rain.windLean, 5255.0 / 15000.0, &mostX, &mostZ);

		double const mostDrift = sqrt(mostX * mostX + mostZ * mostZ);

		rainReach[(size_t)r] = AvPxRainWorld::RainReach(box, sky, mostDrift, mostDrift > 0.0 ? mostX / mostDrift : 0.0, mostDrift > 0.0 ? mostZ / mostDrift : 0.0);

		AvPxRainWorld::SeedStream drops;   // this module's own stream: the same on every run and machine for the same level

		others.self = r;

		drops.state = levelHash ^ ((unsigned long long)(unsigned)rain.index * 0x9E3779B97F4A7C15ULL);
		eyeOpen += AvPxRainWorld::OpenArea(box, roofs);

		// each at most 2^25 (the reader's bounds), and more than 0
		int const width = rain.xMax - rain.xMin, depth = rain.zMax - rain.zMin;

		for (int d = rain.firstDrop; d < rain.firstDrop + rain.drops; d++)
		{
			bool found = false;
			int x0 = 0, z0 = 0, stopY = 0, speed = 0, landX = 0, doorStopY = 0, doorSlot = 0, startZ = 0;
			bool unread = false;
			double driftX = 0.0, driftZ = 0.0;   // for each unit it falls (AvPxRainWorld::Drift)

			for (int attempt = 0; attempt < 8 && !found; attempt++)
			{
				if (roofs)
				{
					int const k = roofs->open[(size_t)(drops.Int() % (int)roofs->open.size())];
					int const intoX = drops.Int() % roofs->cell, intoZ = drops.Int() % roofs->cell;
					long long x = 0, z = 0;

					if (!AvPxRainWorld::PointInOpenCell(box, *roofs, k, intoX, intoZ, &x, &z))
					{
						pastTheBox++;
						continue;   // past the box's edge, in a cell the box cuts: a failed try
					}

					// THE OVERLAP RULE, drop by drop (PointOwner): over its landing place the drop lands on the highest face any raining room's map meets
					// there, and that landing has one owner. A drop whose landing is another room's is a failed try, so no spot is rained by two rooms, and
					// none falls through a face another room's map meets there. Not known (the bound spent): its own map's stop, as before
					long long landing = roofs->stop[(size_t)k];   // where the roof map's line from the sky met its first face, in this room's map
					int const owner = AvPxRainWorld::PointOwner(others, x, z, &landing);

					if (owner >= 0 && owner != r)
					{
						notItsOwn++;
						continue;
					}

					landX = (int)x;   // inside the box: within +-2^24
					z0 = (int)z;
					stopY = (int)landing;   // a stop of a raining room's map: within +-2^24
				}
				else
				{
					landX = rain.xMin + drops.Int() % width;
					z0 = rain.zMin + drops.Int() % depth;
					stopY = rain.yMax;   // no roof map: the box's floor
				}

				speed = (drops.Int() & 8191) + 15000;                     // stock's: 15 to 23 metres a second down
				double const stockSlant = (double)((drops.Int() & 255) + 5000) / (double)speed;   // and stock's drift: 5 a second

				AvPxRainWorld::Drift(rain.windDirection, rain.windLean, stockSlant, &driftX, &driftZ);   // its module's wind (versions 1, 2: stock's)

				// it lands at (landX, stopY, z0) and starts at the sky, upwind by its drift over the fall
				found = stopY - sky >= kAvPxRoofLeastFall;
				x0 = (int)AvPxRainWorld::StartUpwind(landX, driftX, (long long)stopY - sky);   // within +-2^24 plus the most drift
				startZ = (int)AvPxRainWorld::StartUpwind(z0, driftZ, (long long)stopY - sky);

				// THE WALK FROM THE SKY (avpx_rain_world.h): along its slanted path, where it really lands (an upwind roof's edge on the way) and the door it
				// passes, if any (a morph door: the rain ends on it while it is shut)
				if (found && roofs)
				{
					AvPxRainWorld::PathEnd const end = AvPxRainWorld::WalkFromSky(box, *roofs, x0, startZ, driftX, driftZ, sky, stopY, &others);

					stopY = (int)end.stop;   // between the sky and its chosen landing: within +-2^24
					doorSlot = AvPxRainDoors::Slot(end.doorSlot);
					doorStopY = doorSlot ? end.doorStop : 0;
					unread = anyDoor && end.deepestOffMap >= highestDoor;
					found = stopY - sky >= kAvPxRoofLeastFall;
				}
			}

			if (!found)
			{
				unmade++;
				continue;   // its corners stay all 0: no fall, and rain.vsh draws nothing of it
			}

			doorDrops[doorSlot >= 0 && doorSlot <= AvPxRainDoors::kMost ? doorSlot : 0]++;
			pathsUnread += unread ? 1 : 0;

			float const phase = (float)(drops.Int() & 65535) / 65536.0f;
			float const rank = (float)(drops.Int() & 65535) / 65536.0f;

			for (int c = 0; c < 3; c++)
			{
				RainWorldCorner &corner = corners[(size_t)d * 3 + (size_t)c];

				corner.x = (float)x0;
				corner.z = (float)startZ;
				corner.top = (float)sky;
				corner.stop = (float)stopY;
				corner.speed = (float)speed;
				corner.phase = phase;
				corner.rankAndCorner = rank + (float)c;
				corner.slant = (float)driftX;
				corner.driftZ = (float)driftZ;
				corner.doorStop = (float)doorStopY;
				corner.doorSlot = (float)doorSlot;
			}

			made++;
			madeIn[(size_t)r]++;

			double const fallSky = (double)(stopY - sky), fallBox = (double)(stopY - box.yMin);

			eyeSky += (fallSky < 3000.0 ? fallSky : 3000.0) / fallSky;
			eyeBox += fallBox >= (double)kAvPxRoofLeastFall ? (fallBox < 3000.0 ? fallBox : 3000.0) / fallBox : 0.0;
		}
	}

	unsigned long long const bufferHash = AvPxRainWorld::RainFnv64(0xCBF29CE484222325ULL, corners, bytes);   // every byte of every drop

	sink.End();

	LogString("AvPx rain: the level's seed: its rain data hashes to " + std::to_string(levelHash) + ", the buffer of " + std::to_string(pool)
	          + " drops to " + std::to_string(bufferHash) + " (the same on every run and machine for the same level)");

	ended = Platform_Ticks();
	perSecond = Platform_TicksPerSecond();
	// THE SHARES, ROOM BY ROOM (2026-11-30: "Log the per-room shares, check they're alike"): each module with drops, by its index (the reader's
	// own line names it), its area open to the sky, its share and what was made of it, and its share per 100 m2 of that sky. Over the cap every room's is
	// alike, but for RainDrops cutting each one to a whole drop and keeping one for every room first (a small room's can be a little under, or over by that
	// one). A room with no cell open to the sky has none, as it should; a room WITH open sky that got none is STARVED (the pool ran out before it), which
	// must never be, as RainDrops keeps one for every room while they are fewer than the pool's drops: each starved room gets its own line, and the last
	// line counts both
	int dryModules = 0, starvedModules = 0;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		long long const open = AvPxRainWorld::OpenArea(boxes[(size_t)r], roofMaps[(size_t)r]);   // in square units, at most 2^50

		if (open <= 0)
		{
			dryModules++;
			continue;
		}

		if (rain.drops <= 0)
		{
			starvedModules++;
			LogString("AvPx rain: module #" + std::to_string(rain.index) + ": " + std::to_string(open / 1000000)
			          + " m2 open to the sky, but STARVED: no drops, the pool was all shared out before it (must never be)");
			continue;
		}

		// per 100 m2 (10^8 square units) in hundredths: at most 2^17 drops x 10^10, inside 64 bits
		long long const hundredths = (long long)rain.drops * 10000000000LL / open;
		std::string const part = std::to_string(hundredths % 100);

		LogString("AvPx rain: module #" + std::to_string(rain.index) + ": " + std::to_string(open / 1000000) + " m2 open to the sky, " + std::to_string(rain.drops)
		          + " drops shared to it, " + std::to_string(madeIn[(size_t)r]) + " made; " + std::to_string(hundredths / 100) + "." + (part.size() < 2 ? "0" : "") + part
		          + " drops per 100 m2 of its sky");
	}

	LogString("AvPx rain: " + std::to_string(dryModules) + " of the raining modules have no cell open to the sky, so no drops; " + std::to_string(starvedModules)
	          + " with open sky got none, the pool all shared out (must be 0)");

	std::string doorSays;

	for (int s = 1; s <= AvPxRainDoors::kMost; s++)
	{
		doorSays += doorDrops[s] ? " door " + std::to_string(s) + ": " + std::to_string(doorDrops[s]) + " drops;" : "";
	}

	LogString("AvPx rain: the doors: " + std::string(anyDoor ? "the highest shut door face at y " + std::to_string(highestDoor) : "no door over any raining cell")
	          + ";" + doorSays + " " + std::to_string(doorDrops[0]) + " drops under no door; " + std::to_string(pathsUnread)
	          + " drops whose path, below the highest door, is where no raining room's map holds it (a door there isn't read)");
	LogString("AvPx rain: the overlap rule and the drops' walks read " + std::to_string(AvPxRainWorld::kMostRoomReads - roomReadsLeft) + " rooms (the bound: "
	          + std::to_string(AvPxRainWorld::kMostRoomReads) + ", Tao 3; " + (roomReadsLeft > 0 ? "not spent" : "SPENT: past it a landing was its own room's") + "); "
	          + std::to_string(pointsPastBound) + " off-map points past it were read as no room's");

	double const eyeVolume = (double)eyeOpen / 1e6 * 3.0;   // m3: the open sky in m2, 3 m deep

	LogString("AvPx rain: the level's sky at y " + std::to_string(levelSky) + " (" + std::to_string(-levelSky / 1000) + " m up), each module's at most 64 m"
	          + " above its own top; at eye level (each column's bottom 3 m, time-averaged) " + std::to_string(eyeVolume > 0.0 ? eyeSky / eyeVolume : 0.0)
	          + " drops per m3 from the sky, " + std::to_string(eyeVolume > 0.0 ? eyeBox / eyeVolume : 0.0) + " if each column began at its box top, over "
	          + std::to_string(eyeOpen / 1000000) + " m2 of open sky");

	LogString("AvPx rain: " + std::to_string(pool) + " drops shared out per open sky over " + std::to_string(count) + " raining modules (at most "
	          + std::to_string(kAvPxRainMostDrops) + "), " + std::to_string(made) + " made in the world, " + std::to_string(unmade) + " not made for want of a fall of "
	          + std::to_string(kAvPxRoofLeastFall) + " under the open sky in 8 tries, " + std::to_string(pastTheBox) + " tries past a box's edge and " + std::to_string(notItsOwn)
	          + " on another room's part of a cell tried again, "
	          + std::to_string(bytes / 1024)
	          + " KB on the card, in " + std::to_string(perSecond ? 1000.0 * (double)(ended - started) / (double)perSecond : 0.0) + " ms");
	return true;
}

// For the OpenGL renderer (render_gl_rain.cpp): the same drops, into its own sink
bool AvPxRain_MakeThrough(AvPxRainSink &sink)
{
	return RainWorld_Make(sink);
}

#ifdef USE_D3D9   // Direct3D 9's own sink: a managed buffer on its card, locked while the drops are written, let go of by RainWorld_Release
// D3DRainSink: the drops written into a managed buffer on the Direct3D 9 card, locked while they are written.
class D3DRainSink : public AvPxRainSink
{
public:
	// A sink that draws on this device.
	explicit D3DRainSink(LPDIRECT3DDEVICE9 theDevice) : device(theDevice)
	{
	}

	RainWorldCorner *Begin(uint32_t bytes)   // makes and locks the buffer; nothing when the card refuses either
	{
		if (FAILED(device->CreateVertexBuffer(bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &rainWorldBuffer, NULL)))
		{
			rainWorldBuffer = 0;
			return 0;
		}

		RainWorldCorner *corners = 0;

		if (FAILED(rainWorldBuffer->Lock(0, 0, (void **)&corners, 0)) || !corners)
		{
			RainWorld_Release();
			return 0;
		}

		return corners;
	}

	void End()   // unlocks it, on this card
	{
		rainWorldBuffer->Unlock();
		rainWorldDevice = device;
	}

private:
	LPDIRECT3DDEVICE9 device;
};
#endif   // USE_D3D9

// At the level's start, right after its roof maps are made (game.cpp): the rain's buffer made then, while the level loads, not on the first frame the
// rain is on screen (30 to 39 ms on Colony at 1000 per 100 m2, two frames). A make that fails here is not tried again this
// level (its log line says so); a level with no device yet, or a new device, gets it made when its rain is first drawn
void AvPxRain_MakeOnCard()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (rainWorldBuffer || rainWorldPool <= 0 || !device)
	{
		return;
	}

	rainWorldTried = true;

	D3DRainSink sink(device);

	if (!RainWorld_Make(sink))
	{
		LogString("AvPx rain: the card wouldn't make the rain's buffer at the level's start, so AvPx's rain isn't drawn this level");
	}
#else
	AvPxRainGL_Make(rainWorldPool);   // OpenGL's own (render_gl_rain.cpp), when the level has drops
#endif   // USE_D3D9
}

// Each frame, after the landscape: which raining modules are on screen (their drops are drawn in the frame's last drawing), and the rain's clock.
// THE LOG LINE, every 300 frames: the raining modules on screen a frame, the drops drawn a frame (theirs, before rain.vsh thins the far ones), the card's
// milliseconds a frame (the processor's side of the drawing), and the frames' early flushes (must be 0), with what the frame drew after AvPx's main list
// writers and the room they are left
void AvPxRain_Draw()
{
	extern int GlobalFrameCounter;
	AvPxRainMeasure &m = rainMeasure;

	rainOnScreen.assign((size_t)(AvPxRainModuleCount < kAvPxRainMostModules ? AvPxRainModuleCount : kAvPxRainMostModules), 0);

	if (!AvPxRainModuleCount || rainWorldPool <= 0)
	{
		return;
	}

	if (GlobalFrameCounter != m.lastFrame)
	{
		m.lastFrame = GlobalFrameCounter;
		m.frames++;
		rainTime += (double)NormalFrameTime / 65536.0;
		rainTime = rainTime < 3600.0 ? rainTime : rainTime - 3600.0;   // the card's float keeps its hundredths of a second this way
	}

	if (m.earlyFlushesAtLastLine < 0)
	{
		m.earlyFlushesAtLastLine = earlyFlushesEver;
	}

	for (int r = 0; r < (int)rainOnScreen.size(); r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		bool onScreen = false;

		for (int i = 0; i < NumOnScreenBlocks && !onScreen; i++)
		{
			onScreen = OnScreenBlockList[i]->ObMyModule == rain.module;
		}

		// or its rain's column box comes within kAvPxRainNoneDrawn of the camera, so the sky over a module AvP doesn't draw still rains
		bool byDistance = false;

		if (!onScreen && (size_t)r < rainReach.size())
		{
			byDistance = AvPxRainWorld::WithinReach(rainReach[(size_t)r], Global_VDB_Ptr->VDB_World.vx, Global_VDB_Ptr->VDB_World.vy,
			                                         Global_VDB_Ptr->VDB_World.vz, kAvPxRainNoneDrawn);
			onScreen = byDistance;
		}

		if (onScreen && rain.drops > 0)
		{
			rainOnScreen[(size_t)r] = 1;
			m.onScreen++;
			m.drawn += rain.drops;
			m.nearOnly += byDistance ? 1 : 0;
		}
	}

	if (m.frames == 300)
	{
		LogString("AvPx rain: over 300 frames, " + std::to_string(m.onScreen / 300.0) + " raining modules on screen a frame (" + std::to_string(m.nearOnly / 300.0)
	          + " of them by distance alone), of " + std::to_string(AvPxRainModuleCount)
		          + ", " + std::to_string(m.drawn / 300) + " of the level's " + std::to_string(rainWorldPool) + " drops drawn a frame (the far ones thinned on the card); "
		          + std::to_string(m.cardMs / 300.0) + " ms a frame asking the card; " + std::to_string(earlyFlushesEver - m.earlyFlushesAtLastLine)
		          + " early flushes (must be 0); after AvPx's main list writers the frame drew at most " + std::to_string(afterAvPxMostGlass)
		          + " corners of see-through polygons and " + std::to_string(afterAvPxMostRest) + " more (the weapon, the HUD), and they leave it the glass and "
		          + std::to_string(avpxRoomForTheHud) + " (learned, " + std::to_string(AvPxListRoom::kLeast) + " to " + std::to_string(AvPxListRoom::kMost) + ")");
		m.frames = 0;
		m.onScreen = m.drawn = m.nearOnly = 0;
		m.cardMs = 0.0;
		m.earlyFlushesAtLastLine = earlyFlushesEver;
		afterAvPxMostGlass = afterAvPxMostRest = 0;
	}
}

// In the frame's last drawing (ExecuteBuffer), after the see-through polygons and the water: the drops of the raining modules on screen, from the
// rain's buffer, moved and drawn by rain.vsh, seen through, writing no depth
void AvPxRain_DrawOnCard()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	static bool toldNoEffect = false;
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	// SNOW (-renderweather=snow, the proof of concept): the same drops' buffer, drawn as flakes by snow.vsh and snow.psh
	bool const snow = AvPxWeather_Ask().kind == AvPxWeatherAsk::Snow;
	effectID_t const effect = snow ? d3d.snowEffect : d3d.rainEffect;
	bool any = false;

	for (size_t r = 0; r < rainOnScreen.size() && !any; r++)
	{
		any = rainOnScreen[r] != 0;
	}

	if (!any || !device || rainWorldPool <= 0)
	{
		return;
	}

	if (effect == kNullEffectID)
	{
		if (!toldNoEffect)
		{
			LogString(snow ? "AvPx snow: shaders/snow.vsh or snow.psh didn't load, so AvPx's snow isn't drawn" : "AvPx rain: shaders/rain.vsh didn't load, so AvPx's rain isn't drawn");
			toldNoEffect = true;
		}

		return;
	}

	// made once a level, on the device it is drawn with (a new device gets it made again)
	if (rainWorldBuffer && rainWorldDevice != device)
	{
		RainWorld_Release();
		rainWorldTried = false;
	}

	if (!rainWorldBuffer && !rainWorldTried)
	{
		rainWorldTried = true;

		D3DRainSink sink(device);

		if (!RainWorld_Make(sink))
		{
			LogString("AvPx rain: the card wouldn't make the rain's buffer, so AvPx's rain isn't drawn this level");
		}
	}

	if (!rainWorldBuffer)
	{
		return;
	}

	LARGE_INTEGER started, ended, perSecond;
	QueryPerformanceCounter(&started);

	d3d.effectSystem->SetActive(effect);

	// The game's view and projection, as the water gets them
	device->SetVertexShaderConstantF(0, ViewMatrix, 3);
	D3DXMATRIX down;
	D3DXMatrixTranspose(&down, &d3d.matProjection);
	device->SetVertexShaderConstantF(3, (const float *)&down, 4);

	float const camera[4] = { (float)Global_VDB_Ptr->VDB_World.vx, (float)Global_VDB_Ptr->VDB_World.vy, (float)Global_VDB_Ptr->VDB_World.vz, (float)rainTime };
	// the last number is the rain's see-through; for snow it is the share of the flakes that are single crystals, 0 to 1
	// THE RAIN SEEN FOLLOWS THE RAIN THE CARD FILLS WITH (card_material.h AvPxRain_LookFor): how many times over the drops are drawn and how much of a streak is seen, from
	// the mm an hour the card is fed (or the launch word's). Snow's flakes are not part of it: once, as they were
	AvPxRainLook const rainLook = AvPxRain_LookFor(snow ? 0.0 : AvPxRain_LookMmPerHour(AvPxCardWater_RainMmPerHour()));
	float const look[4] = { (float)NormalFrameTime / 65536.0f, (float)kAvPxRainAllDrawn, (float)kAvPxRainNoneDrawn, snow ? (float)AvPxWeather_Ask().crystalShare / 100.0f : rainLook.alpha };

	if (!snow)
	{
		// said in the log when it changes (a new level, or the first frame), so a run shows which rain it drew
		static int saidPasses = 0;
		static float saidAlpha = 0.0f;

		if (saidPasses != rainLook.passes || saidAlpha != rainLook.alpha)
		{
			saidPasses = rainLook.passes;
			saidAlpha = rainLook.alpha;
			LogString("AvPx rain: drawn as " + std::to_string((int)AvPxRain_LookMmPerHour(AvPxCardWater_RainMmPerHour())) + " mm an hour (the card fills with "
			          + std::to_string((int)AvPxCardWater_RainMmPerHour()) + "; 0: not water on the card, the rain as it always was): the drops " + std::to_string(rainLook.passes)
			          + " times over, a streak seen at " + std::to_string((int)(rainLook.alpha * 255.0f + 0.5f)) + " of 255");
		}
	}

	device->SetVertexShaderConstantF(7, camera, 1);
	device->SetVertexShaderConstantF(8, look, 1);

	// (THE RAIN'S COLOUR, the sky the water mirrors under the same sky's light as the water on the ground, goes to rain.vsh's Sky c41 with each drawing below; the snow's
	// own shader keeps its flakes' sizes in that register and is given them below)

	// THE DOORS: how shut each of the level's doors is, c9 up (AvPxRainDoors_Fill: every slot written, one with no door reads 1)
	float doors[AvPxRainDoors::kMost][4];

	AvPxRainDoors_Fill(doors, AvPxRainDoors::kMost);
	device->SetVertexShaderConstantF(9, &doors[0][0], AvPxRainDoors::kMost);

	bool worked = d3d.rainDecl->Set();
	worked = SUCCEEDED(device->SetStreamSource(0, rainWorldBuffer, 0, sizeof(RainWorldCorner))) && worked;

	if (worked)
	{
		DWORD cull = D3DCULL_NONE;

		device->GetRenderState(D3DRS_CULLMODE, &cull);
		R_SetTexture(0, NO_TEXTURE);

		// SNOW'S CRYSTALS: the atlas of 63 crystals, a picture file read once (graphics/AvPx/snow/snow-crystals-128.png, 8 by 8 slots of 128 pixels); when it isn't there the flakes are soft dots
		// and the log says so once
		if (snow)
		{
			static texID_t atlas = MISSING_TEXTURE;
			static int framesToTry = 0;
			char const *const atlasFile = "graphics/AvPx/snow/snow-crystals-128.png";

			if (atlas == MISSING_TEXTURE && framesToTry <= 0)
			{
				atlas = Tex_CreateFromFile(atlasFile);
				framesToTry = 900;   // missing: tried again in 15 seconds, not every frame

				LogString(atlas == MISSING_TEXTURE ? std::string("AvPx snow: ") + atlasFile + " isn't there, so the flakes are soft dots" : std::string("AvPx snow: the crystals are from ") + atlasFile);
			}

			framesToTry--;

			float const useAtlas[4] = { atlas != MISSING_TEXTURE ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };

			// each slot's half-width in world units, 4 to a register (c41 up): its size against the others from the atlas file's json (scale), times 20 units for a crystal and 100 for a clump,
			// by the 64 over 60 of the picture's margin: crystals about a centimetre, clumps five times that (twice what they were: they build up as puddles on the floor)
			static const float slotScale[64] = { 0.501, 0.501, 0.501, 0.504, 0.497, 0.491, 0.506, 0.504, 0.509, 0.503, 0.509, 0.510, 0.505, 0.507, 0.506, 0.507, 0.583, 0.577, 0.548, 0.539, 0.493, 0.530, 0.528, 0.499, 0.488, 0.480, 0.535, 0.504, 0.501, 0.495, 0.500, 0.502, 0.597, 0.609, 0.530, 0.549, 0.543, 0.465, 0.462, 0.568, 0.481, 0.624, 0.537, 0.570, 0.606, 0.630, 0.623, 0.594, 0.934, 0.520, 0.494, 0.557, 0.605, 0.549, 0.586, 0.493, 0.476, 0.499, 0.512, 0.491, 0.867, 0.525, 0.529, 0.0 };
			static float slotHalf[64];

			for (int s = 0; s < 64; s++)
			{
				slotHalf[s] = slotScale[s] * (s < 48 ? 20.0f : 100.0f) * (64.0f / 60.0f);
			}

			device->SetVertexShaderConstantF(41, slotHalf, 16);

			// the height fog the flakes fade into (height_fog.h): every frame, so with the fog off c58 says none and nothing old is read
			float fogLook[8];
			HeightFog_FlakeLook(fogLook);
			device->SetVertexShaderConstantF(57, fogLook, 2);

			device->SetPixelShaderConstantF(0, useAtlas, 1);

			if (atlas != MISSING_TEXTURE)
			{
				R_SetTexture(0, atlas);
			}
		}

		ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
		ChangeZWriteEnable(ZWRITE_DISABLED);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

		// RAIN ENDS WHERE IT MEETS THE WATER (rain.vsh): where the card's build-up is water, the rain's vertex shader is handed the card's depth and cells
		// pictures and where the map lies, and leaves out a drop that has fallen below a pool's level at its landing. The pictures go to the vertex shader's
		// first two samplers, read by the nearest texel and held at their edges, and are taken off again after the draw (the card writes to them next frame).
		// With no card's water, or a picture missing, the map's numbers are all 0 and the shader reads nothing. Snow's own shader has its flakes' sizes in
		// these registers, and is sent none of this
		IDirect3DTexture9 *cardDepth = nullptr, *cardCells = nullptr;
		float cardMapPlace[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, cardMapSize[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, cardRows[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		bool const endsAtWater = !snow && AvPxCardWater_On() && AvPxCardWater_MapOnCard(&cardDepth, &cardCells, cardMapPlace, cardMapSize, cardRows);
		DWORD const cardSamplers[2] = { D3DVERTEXTEXTURESAMPLER0, D3DVERTEXTEXTURESAMPLER1 };
		D3DSAMPLERSTATETYPE const cardStates[5] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };
		DWORD const cardWanted[5] = { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP };
		DWORD cardWas[2][5] = {};

		if (!snow)
		{
			float const noMap[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

			device->SetVertexShaderConstantF(42, endsAtWater ? cardMapPlace : noMap, 1);
			device->SetVertexShaderConstantF(43, endsAtWater ? cardMapSize : noMap, 1);
			device->SetVertexShaderConstantF(44, endsAtWater ? cardRows : noMap, 1);   // rain.vsh's CardRows: the card's pictures hold every sheet; the rain reads the first (water_tall.h)
		}

		if (endsAtWater)
		{
			for (int s = 0; s < 2; s++)
			{
				for (int k = 0; k < 5; k++)
				{
					device->GetSamplerState(cardSamplers[s], cardStates[k], &cardWas[s][k]);
					device->SetSamplerState(cardSamplers[s], cardStates[k], cardWanted[k]);
				}
			}

			device->SetTexture(D3DVERTEXTEXTURESAMPLER0, cardDepth);
			device->SetTexture(D3DVERTEXTEXTURESAMPLER1, cardCells);
		}

		// once for the rain as it always was; heavier rain draws the same drops again, each time moved further down their own columns (rainLook, above). Snow: once
		int const passes = snow ? 1 : rainLook.passes;

		for (int pass = 0; pass < passes && pass < kAvPxRainMostPasses; pass++)
		{
			if (!snow)
			{
				float const sky[4] = { kAvPxWaterSkyLight, AvPxRain_PassShift(pass), kAvPxRainNearWidth, 0.0f };   // (z: a streak near the eye is thin, rain.vsh)

				device->SetVertexShaderConstantF(41, sky, 1);
			}

			for (int r = 0; r < (int)rainOnScreen.size() && r < AvPxRainModuleCount; r++)
			{
				AvPxRainModule const &rain = AvPxRainModules[r];

				if (!rainOnScreen[(size_t)r] || rain.drops <= 0 || rain.firstDrop < 0 || rain.drops > rainWorldPool - rain.firstDrop)
				{
					continue;
				}

				device->DrawPrimitive(D3DPT_TRIANGLELIST, (UINT)rain.firstDrop * 3, (UINT)rain.drops);
			}
		}

		if (endsAtWater)
		{
			device->SetTexture(D3DVERTEXTEXTURESAMPLER0, NULL);
			device->SetTexture(D3DVERTEXTEXTURESAMPLER1, NULL);

			for (int s = 0; s < 2; s++)
			{
				for (int k = 0; k < 5; k++)
				{
					device->SetSamplerState(cardSamplers[s], cardStates[k], cardWas[s][k]);
				}
			}
		}

		ChangeZWriteEnable(ZWRITE_ENABLED);
		device->SetRenderState(D3DRS_CULLMODE, cull);
	}

	QueryPerformanceCounter(&ended);
	QueryPerformanceFrequency(&perSecond);
	rainMeasure.cardMs += perSecond.QuadPart ? 1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart : 0.0;
#else
	// OpenGL's own (render_gl_rain.cpp): the modules on screen this frame, the pool of drops, the rain's clock
	AvPxRainGL_Draw(rainOnScreen.data(), rainOnScreen.size(), rainWorldPool, rainTime);
#endif   // USE_D3D9
}

// THE DRIPS AT EDGES (the rain and snow proof of concept, 2026-12-22): where water runs over a lip with nothing under it (avpx_weather_buildup.h, AvPxBuildUpLips with
// flush 0), it falls free to the ground below: single drops at a trickle, a thin stream when the flow is strong. A LOOK ONLY: the build-up already moves the water
// over the lip to the cell below after its fall time, and this adds none to any map. Each drop is the rain's drop (the same corners, the same shader, rain.vsh): a slanted
// line from the lip's y to the foot's y, moved down it by the clock alone, at the speed that makes the fall take the lip's own fallSeconds. Made again every frame from
// the lips that have water on them (a few hundred at most), written straight to the card with no buffer kept.
static void AvPxDrips_MakeDrops(std::vector<RainWorldCorner> *corners)
{
	for (const AvPxBuildUpLip &lip : AvPxBuildUpLips)
	{
		int const fall = lip.footY - lip.y;   // y grows down: the foot is below the lip, so more

		if (lip.flush || lip.flow <= 0 || fall < 100 || lip.fallSeconds <= 0.0f || lip.width <= 0)
		{
			continue;
		}

		// A trickle (flow under 120): one to three separate drops. A stream (120 and over): a column of 6 to 22, so close that it reads as water running
		int const drops = lip.flow < 120 ? 1 + lip.flow / 40 : 6 + (lip.flow - 120) / 8;
		float const speed = (float)fall / lip.fallSeconds;
		float const nx = (float)lip.nx / 1000.0f, nz = (float)lip.nz / 1000.0f;

		for (int d = 0; d < drops; d++)
		{
			// where along the lip: spread across its width, each drop its own place; and out from the lip's face a few centimetres, so it falls clear of the wall
			float const along = (((float)((d * 7 + (lip.x ^ lip.z)) % 16)) / 15.0f - 0.5f) * (float)lip.width * (lip.flow < 120 ? 1.0f : 0.15f);
			float const startX = (float)lip.x + nx * 60.0f - nz * along;
			float const startZ = (float)lip.z + nz * 60.0f + nx * along;
			float const phase = (float)d / (float)drops + (float)(((lip.x * 31 + lip.z * 17) & 255)) / 256.0f / (float)drops;
			float const rank = 0.01f + 0.5f * (float)d / (float)(drops > 1 ? drops : 1);   // under the rain's share at every distance a drip is drawn from

			for (int corner = 0; corner < 3; corner++)
			{
				RainWorldCorner c = {};

				c.x = startX;
				c.z = startZ;
				c.top = (float)lip.y;
				c.stop = (float)lip.footY;
				c.speed = speed;
				c.phase = phase - floorf(phase);
				c.rankAndCorner = (float)corner + rank;
				c.slant = 0.0f;
				c.doorStop = 0.0f;
				c.doorSlot = 0.0f;
				c.driftZ = 0.0f;
				corners->push_back(c);
			}
		}
	}
}

void AvPxDrips_DrawOnCard()
{
#ifdef USE_D3D9   // Direct3D 9 only, as the rain is for now
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (!device || d3d.rainEffect == kNullEffectID || AvPxWeather_Ask().kind == AvPxWeatherAsk::None || AvPxBuildUpLips.empty() || !AvPxSnowPassOn(kSnowPassDrips) || AvPxCardWater_On())
	{
		return;   // (or left out for a look, -rendersnowoff=drips: snow_passes.h; or water on the card: its falls are the card's own, drawn from what the card sheds at each lip, and these drops
		          // came from the processor's flood, which is not stepped then)
	}

	static std::vector<RainWorldCorner> corners;

	corners.clear();
	AvPxDrips_MakeDrops(&corners);

	if (corners.empty())
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.rainEffect);

	device->SetVertexShaderConstantF(0, ViewMatrix, 3);
	D3DXMATRIX down;
	D3DXMatrixTranspose(&down, &d3d.matProjection);
	device->SetVertexShaderConstantF(3, (const float *)&down, 4);

	// the rain's own look, but each drop's streak a little longer (so a stream reads as running water) and more seen
	float const camera[4] = { (float)Global_VDB_Ptr->VDB_World.vx, (float)Global_VDB_Ptr->VDB_World.vy, (float)Global_VDB_Ptr->VDB_World.vz, (float)rainTime };
	float const look[4] = { 0.04f, (float)kAvPxRainAllDrawn, (float)kAvPxRainNoneDrawn, 110.0f / 255.0f };

	device->SetVertexShaderConstantF(7, camera, 1);
	device->SetVertexShaderConstantF(8, look, 1);

	// (the drips are the rain's drops in the rain's own shader: the same colour, the sky the water mirrors under the same light)
	float const sky[4] = { kAvPxWaterSkyLight, 0.0f, 0.0f, 0.0f };

	device->SetVertexShaderConstantF(41, sky, 1);
	// (and no card's water for a drip to end at: the map's numbers all 0, so rain.vsh reads no picture; the drips are not drawn where the build-up is water)
	float const noMap[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

	device->SetVertexShaderConstantF(42, noMap, 2);

	// no door is shut for a drip: the slot every drop has is 0, which reads no door, so c9 up is not read; written once as the rain does so a stale value is never read
	float doors[AvPxRainDoors::kMost][4];

	AvPxRainDoors_Fill(doors, AvPxRainDoors::kMost);
	device->SetVertexShaderConstantF(9, &doors[0][0], AvPxRainDoors::kMost);

	if (d3d.rainDecl->Set())
	{
		DWORD cull = D3DCULL_NONE;

		device->GetRenderState(D3DRS_CULLMODE, &cull);
		R_SetTexture(0, NO_TEXTURE);
		ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
		ChangeZWriteEnable(ZWRITE_DISABLED);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(corners.size() / 3), corners.data(), sizeof(RainWorldCorner));

		static bool toldDrips = false;   // the pass's one line (snow_passes.h)

		if (!toldDrips)
		{
			LogString("AvPx snow pass: drips drawn: " + std::to_string(corners.size() / 3) + " triangles, reads the build-up's lips (AvPxBuildUpLips, at its 1 m cells) (said once)");
			toldDrips = true;
		}

		ChangeZWriteEnable(ZWRITE_ENABLED);
		device->SetRenderState(D3DRS_CULLMODE, cull);
	}
#endif   // USE_D3D9
}

// AvPx's waterfalls (avpx_data.h). Each fall's spray drops are its own stretch of this array, which the reader keeps inside it; a drop
// whose sprayBorn is false has never been born. None of the game's own particles is used, and none of Fall's code (its rock, WaterFallBase)
static PARTICLE AvPxSprayDrops[kAvPxFallMostSprayDrops];
static bool sprayBorn[kAvPxFallMostSprayDrops];   // whether each drop has been born
static double fallScrolled[kAvPxFallMost];   // how far each sheet's picture has run down, inside one repeat of it
static int fallRippleShare[kAvPxFallMost];   // the part of a ripple carried to the next frame, in 1/65536ths, so no frame rate loses them
static bool fallOnScreen[kAvPxFallMost];     // this frame's: the sheets one of whose modules is on screen (AvPxFall_Draw), drawn on the card (AvPxFall_DrawOnCard)

// AvPxFall_ForgetSpray: every spray drop unborn, and every sheet's run, ripple share and on-screen mark back to nothing, for a new level.
void AvPxFall_ForgetSpray()
{
	for (int i = 0; i < kAvPxFallMostSprayDrops; i++)
	{
		sprayBorn[i] = false;
	}

	for (int i = 0; i < kAvPxFallMost; i++)
	{
		fallScrolled[i] = 0.0;
		fallRippleShare[i] = 0;
		fallOnScreen[i] = false;
	}
}

// THE SHEETS ON THE CARD (2026-12-01: the waterfall on the card too). Until then each sheet was written into the main list, and the
// main list counted its index numbers as a polygon's ((corners - 2) x 3, GetNumIndices), fewer than its 6 a square, so the card drew only the first
// ones: every sheet more than one square across and down lost its last (cols - 1) x (rows - 1) triangles, at its foot (square patches missing,
// moving as the waterfall's size changed). Now each sheet is one draw of one small grid made once
// on the card, 16 x 16 corners (kFallGridCorners); waterfall.vsh puts each corner where the sheet's own cols x rows grid puts it (SheetGridFor,
// the tests' SheetCorner), folds the corners past it onto its last column and row, and lays the picture as SheetPicture does. AvPxFall_Draw marks the sheets
// on screen and runs their pictures down; AvPxFall_DrawOnCard draws them, in the frame's last drawing, just before the water. Nothing of it is in
// the main list
int const kFallGridCorners = AvPxWaterCard::kSheetMostSquares + 1;
// fallGrid: the waterfalls' grid on the card.
static CardGrid fallGrid;
static long long fallSheetsOnCard = 0;     // sheets the card drew, for AvPxFall_Draw's log line

// One sheet's numbers, as waterfall.vsh takes them (its registers c7 to c10), for the renderer that draws it (avpx_fall_card.h): where its lip is, how tall it is, how its picture
// runs down it, its colour. Both renderers read them from here, so a sheet is the same on either.
static void FallSheetNumbers(int f, AvPxFallSheet *out)
{
	AvPxFall const &fall = AvPxFalls[f];
	int const length = fall.to - fall.from, height = fall.bottomY - fall.topY;   // each at most 2^25 and more than 0 (the reader)
	AvPxWaterCard::SheetGrid const grid = AvPxWaterCard::SheetGridFor(length, height);   // the sheet's sums: avpx_water_card.h
	float u = 0.0f, v = 0.0f, uPerUnit = 0.0f, vPerUnit = 0.0f;

	// The picture at the sheet's first corner (the lip's start, the top), and how it grows along and down (waterfall.vsh's Picture)
	AvPxWaterCard::SheetPicture(fall.from, fall.topY, fall.textureRepeat, fall.textureFrom, fall.textureTo, fall.textureTop, fall.textureBottom,
	                            fallScrolled[f], &u, &v);
	AvPxWaterCard::SheetPictureSteps(fall.textureRepeat, fall.textureFrom, fall.textureTo, fall.textureTop, fall.textureBottom, &uPerUnit, &vPerUnit);

	out->place[0] = (float)fall.from;
	out->place[1] = (float)fall.topY;
	out->place[2] = (float)fall.at;
	out->place[3] = fall.along == 0 ? 0.0f : 1.0f;
	out->size[0] = (float)length;
	out->size[1] = (float)height;
	out->size[2] = (float)grid.cols;
	out->size[3] = (float)grid.rows;
	out->picture[0] = u;
	out->picture[1] = v;
	out->picture[2] = uPerUnit;
	out->picture[3] = vPerUnit;
	out->colour[0] = 1.0f;
	out->colour[1] = 1.0f;
	out->colour[2] = 1.0f;
	out->colour[3] = (float)fall.alpha / 255.0f;
	out->texture = (uint32_t)fall.texture;
}

// AvPxFall_DrawOnCard: AvPx's waterfall sheets on screen, drawn on the card by waterfall.vsh in the frame's last drawing, just before the
// water (Direct3D 9 only, for now).
void AvPxFall_DrawOnCard()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	static bool toldNoEffect = false, toldNoGrid = false, toldRefused = false;

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	// THIS FRAME'S MARKS, taken and cleared before anything below can return. Each frame's marks are drawn once, and a frame that marks none (a menu's
	// or a film's, which run no HUD pass; the level editor's with its water hidden) draws none. A frame this returns from early (no device, no shader,
	// a card that won't make the grid) so leaves no mark for the next. (Modified 2026-12-01: the
	// marks were cleared only after a draw, so the next frame that marked none drew an earlier frame's sheets once.)
	bool marked[kAvPxFallMost];
	bool any = false;

	for (int f = 0; f < kAvPxFallMost; f++)
	{
		marked[f] = fallOnScreen[f] && f < AvPxFallCount;
		fallOnScreen[f] = false;
		any = any || marked[f];
	}

	if (!any || !device)
	{
		return;
	}

	if (d3d.fallEffect == kNullEffectID || !d3d.waterDecl)
	{
		if (!toldNoEffect)
		{
			LogString("AvPx waterfalls: shaders/waterfall.vsh didn't load, so AvPx's waterfall sheets aren't drawn");
			toldNoEffect = true;
		}

		return;
	}

	if (!CardGrid_Ready(&fallGrid, kFallGridCorners, device, nullptr))   // row after row: a sheet is always drawn whole
	{
		if (!toldNoGrid)
		{
			LogString("AvPx waterfalls: the card wouldn't make the sheets' grid, so AvPx's waterfall sheets aren't drawn (tried again every frame)");
			toldNoGrid = true;
		}

		return;
	}

	d3d.effectSystem->SetActive(d3d.fallEffect);

	// The game's view and projection, as the water gets them (AvPxWater_DrawOnCard)
	device->SetVertexShaderConstantF(0, ViewMatrix, 3);
	D3DXMATRIX down;
	D3DXMatrixTranspose(&down, &d3d.matProjection);
	device->SetVertexShaderConstantF(3, (const float *)&down, 4);

	bool worked = d3d.waterDecl->Set();
	worked = SUCCEEDED(device->SetStreamSource(0, fallGrid.corners, 0, 2 * sizeof(float))) && worked;
	worked = SUCCEEDED(device->SetIndices(fallGrid.indices)) && worked;

	// As the main list drew a sheet: see-through by its alpha, the picture repeating, both sides, and its depth written, so the water drawn right
	// after it can't show over it (set here, not left to what the draws before it happened to leave)
	DWORD cull = D3DCULL_NONE;

	device->GetRenderState(D3DRS_CULLMODE, &cull);
	ChangeZWriteEnable(ZWRITE_ENABLED);
	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
	ChangeFilteringMode(0, FILTERING_BILINEAR_ON);
	ChangeTextureAddressMode(0, TEXTURE_WRAP);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	for (int f = 0; worked && f < AvPxFallCount && f < kAvPxFallMost; f++)
	{
		if (!marked[f])
		{
			continue;
		}

		AvPxFallSheet sheet;

		FallSheetNumbers(f, &sheet);
		R_SetTexture(0, (texID_t)sheet.texture);
		device->SetVertexShaderConstantF(7, sheet.place, 1);
		device->SetVertexShaderConstantF(8, sheet.size, 1);
		device->SetVertexShaderConstantF(9, sheet.picture, 1);
		device->SetVertexShaderConstantF(10, sheet.colour, 1);

		worked = SUCCEEDED(device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, kFallGridCorners * kFallGridCorners, 0,
		                                                AvPxWaterCard::kSheetMostSquares * AvPxWaterCard::kSheetMostSquares * 2));
		fallSheetsOnCard += worked ? 1 : 0;
		editorWaterSheetsDrawn += worked ? 1 : 0;
	}

	device->SetStreamSource(0, NULL, 0, 0);
	device->SetRenderState(D3DRS_CULLMODE, cull);

	if (!worked && !toldRefused)
	{
		LogString("AvPx waterfalls: the card refused a sheet, so the rest of that frame's sheets weren't drawn (said once)");
		toldRefused = true;
	}
#else
	// OpenGL's own (render_gl_fall.cpp): this frame's marks, taken and cleared as above, and the numbers of each marked sheet
	AvPxFallSheet sheets[kAvPxFallMost];
	size_t count = 0;

	for (int f = 0; f < kAvPxFallMost; f++)
	{
		bool const marked = fallOnScreen[f] && f < AvPxFallCount;

		fallOnScreen[f] = false;

		if (marked)
		{
			FallSheetNumbers(f, &sheets[count++]);
		}
	}

	AvPxFallGL_Draw(sheets, count);
#endif   // USE_D3D9
}

// Each frame, after the rain and before the water: marks the sheets on screen (the card draws them in the frame's last drawing,
// AvPxFall_DrawOnCard), runs their pictures down, moves the spray and makes the foot's ripples. THE LOG LINE, every 300 frames: the sheets on
// screen and those the card drew, the spray drops drawn and the ripples made
void AvPxFall_Draw()
{
	static int measuredFrames = 0;
	static int lastFrame = -1;
	static long long measuredSheets = 0, measuredSpray = 0, measuredRipples = 0;
	extern int GlobalFrameCounter;

	editorWaterSheetsDrawn = 0;   // this frame's, counted by the card's draw as each sheet is drawn (AvPxFall_DrawOnCard)

	if (!AvPxFallCount || !editorWaterShown)   // hidden in the level editor (R_SetEditorWater): no sheet, spray or foot ripple
	{
		return;
	}

	if (GlobalFrameCounter != lastFrame)
	{
		// THE LOG LINE, at the start of the frame after the 300th: each frame's sheets are drawn on the card after this (AvPxFall_DrawOnCard, in its
		// last drawing), so only now are all 300 frames' card draws counted with their marks (written at the end of the
		// 300th, its first line read 0.996667 drawn for 1 on screen)
		if (measuredFrames == 300)
		{
			LogString("AvPx waterfalls: over 300 frames, " + std::to_string(measuredSheets / 300.0) + " sheets on screen a frame, " + std::to_string(fallSheetsOnCard / 300.0)
			          + " drawn on the card a frame, " + std::to_string(measuredSpray / 300) + " spray drops a frame, " + std::to_string(measuredRipples) + " ripples made, of "
			          + std::to_string(AvPxFallCount) + " falls");
			measuredFrames = 0;
			measuredSheets = measuredSpray = measuredRipples = 0;
			fallSheetsOnCard = 0;
		}

		lastFrame = GlobalFrameCounter;
		measuredFrames++;
	}

	PARTICLE_DESC const &spray = ParticleDescription[PARTICLE_WATERFALLSPRAY];

	for (int f = 0; f < AvPxFallCount && f < kAvPxFallMost; f++)
	{
		AvPxFall const &fall = AvPxFalls[f];
		bool onScreen = false;

		for (int i = 0; i < NumOnScreenBlocks && !onScreen; i++)
		{
			MODULE const *const module = OnScreenBlockList[i]->ObMyModule;

			onScreen = module && std::find(fall.modules.begin(), fall.modules.end(), module) != fall.modules.end();
		}

		fallOnScreen[f] = onScreen;

		if (!onScreen)
		{
			continue;
		}

		// The picture runs down: kept inside one repeat of it, so the numbers stay small however long the level runs
		fallScrolled[f] = AvPxWaterCard::SheetScrolled(fallScrolled[f], fall.scroll, NormalFrameTime, fall.textureRepeat, fall.textureTop, fall.textureBottom);

		measuredSheets++;   // the card draws it in the frame's last drawing (AvPxFall_DrawOnCard)

		// THE FOOT: on its water's height when it lands in AvPx water, else at the sheet's foot
		int const footY = fall.water >= 0 ? AvPxWaterSurfaces[fall.water].y : fall.bottomY;
		int const length = fall.to - fall.from;

		// THE SPRAY: each drop rises from the foot, is thrown a little to the side the fall pours to, and falls back; when it falls below
		// the foot or its life ends it is born again at once. Every drop is always in the air, so as many are seen at any frame rate
		if (fall.drops > 0 && fall.firstDrop >= 0 && fall.drops <= kAvPxFallMostSprayDrops - fall.firstDrop)
		{
			for (int d = fall.firstDrop; d < fall.firstDrop + fall.drops; d++)
			{
				PARTICLE &drop = AvPxSprayDrops[d];
				drop.LifeTime -= NormalFrameTime;

				if (!sprayBorn[d] || drop.LifeTime <= 0 || drop.Position.vy > footY)
				{
					int const place = fall.from + FastRandom() % length;
					int const out = fall.at + fall.pours * (FastRandom() % 300);

					drop.Position = fall.along == 0 ? VECTORCH{ place, footY - 50, out } : VECTORCH{ out, footY - 50, place };
					drop.Velocity.vy = -(1500 + (FastRandom() & 2047));            // up at 1.5 to 3.5 metres a second
					int const throwOut = fall.pours * (500 + (FastRandom() & 1023));   // out at 0.5 to 1.5 metres a second
					int const sideways = (FastRandom() & 511) - 256;
					drop.Velocity.vx = fall.along == 0 ? sideways : throwOut;
					drop.Velocity.vz = fall.along == 0 ? throwOut : sideways;
					// half a second to a second and a half; the first time, part of that already gone, so they aren't born all at once
					drop.LifeTime = ONE_FIXED / 2 + (FastRandom() % ONE_FIXED);
					drop.LifeTime = sprayBorn[d] ? drop.LifeTime : (FastRandom() % drop.LifeTime) + 1;
					drop.ParticleID = PARTICLE_WATERFALLSPRAY;
					drop.Size = spray.Size;
					sprayBorn[d] = true;
				}

				drop.Colour = RGBA_MAKE(spray.RedScale[CurrentVisionMode], spray.GreenScale[CurrentVisionMode], spray.BlueScale[CurrentVisionMode], spray.Alpha);
				drop.Position.vx += MUL_FIXED(drop.Velocity.vx, NormalFrameTime);
				drop.Position.vy += MUL_FIXED(drop.Velocity.vy, NormalFrameTime);
				drop.Position.vz += MUL_FIXED(drop.Velocity.vz, NormalFrameTime);
				drop.Velocity.vy += MUL_FIXED(10000 + (FastRandom() & 511), NormalFrameTime);   // stock spray's gravity
				drop.Offset.vx = drop.Position.vx - drop.Velocity.vx / 4;                     // drawn as a streak, as stock spray is
				drop.Offset.vy = drop.Position.vy - drop.Velocity.vy / 4;
				drop.Offset.vz = drop.Position.vz - drop.Velocity.vz / 4;

				RenderParticle(&drop);   // the particle list: a drop it has no room for is left out there, never drawn early
				measuredSpray++;
			}
		}

		// RIPPLES where the foot meets its water: 8 a second, the part of one carried to the next frame, at most 4 in one frame
		if (fall.water >= 0 && fall.water < AvPxWaterSurfaceCount)
		{
			int const now = AvPxWaterCard::FallRipplesNow(&fallRippleShare[f], NormalFrameTime);   // the pace: avpx_water_card.h
			AvPxWaterSurface const &foot = AvPxWaterSurfaces[fall.water];   // the water it lands in: its rings spread and fade as that surface's own

			for (int n = 0; n < now; n++)
			{
				int const place = fall.from + FastRandom() % length;
				AddRippleAt(fall.along == 0 ? place : fall.at, fall.along == 0 ? fall.at : place, 100, foot.rippleSpread, foot.rippleFade);
				measuredRipples++;
			}
		}
	}
}

// D3D_DrawWaterFall: the stock waterfall of fall: this frame's share of 250 spray particles a second, made at random along its lip.
void D3D_DrawWaterFall(int xOrigin, int yOrigin, int zOrigin)
{
	uint32_t nRequired = MUL_FIXED(250, NormalFrameTime);

	for (uint32_t i = 0; i < nRequired; i++)
	{
		VECTORCH velocity;
		VECTORCH position;
		position.vx = xOrigin;
		position.vy = yOrigin-(FastRandom()&511);//+45*MeshXScale;
		position.vz = zOrigin+(FastRandom()%(15*MeshZScale));

		velocity.vy = (FastRandom()&511)+512;//-((FastRandom()&1023)+2048)*8;
		velocity.vx = ((FastRandom()&511)+256)*2;
		velocity.vz = 0;//-((FastRandom()&511))*8;
		MakeParticle(&position, &velocity, PARTICLE_WATERFALLSPRAY);
	}
}

// The backdrop's fill. The level editor's split screen draws several views into boxes of ONE frame (R_SetEditorMainViewport, each through
// AvpShowViews): the first fills the whole window as the game does, a later one only its own box, or each view would wipe the ones drawn
// before it (the whole window is the viewport here: the box is set only while the lists are drawn). The game itself has one view a
// frame, so it never gets past the first.
// THE SKY'S LOOK (the console's SKY, SKYCLOUDS and SKYSTARS; added 2026-12-05 for the AvP port, until a level file carries one). A level
// says only whether its sky has stars; without them it gets the moving clouds, over black. Here each part can be asked for on its own:
// -1 is "as the level has it", 0 off, 1 on. The sky's colour is what is filled in behind them; -1 in its red means none was typed.
static int skyStarsAsked = -1;
static int skyCloudsAsked = -1;   // the clouds: -1, 0 or 1
static int skyColourAsked[3] = { -1, 0, 0 };   // the colour behind them, red, green and blue; -1 in red for none typed

// The colour to fill in behind the sky, as the card takes it: the typed one, or the sky this sun gives while a sun is up, or the level's black
static int SkyLook_Colour()
{
	int underTheSun[3] = { 0, 0, 0 };

	if (skyColourAsked[0] < 0 && SunLight_IsOn())
	{
		// the sky under this star and air, with what a lattice's cargo adds and a pulsar's flashing
		SunLight_SkyFill(underTheSun);
	}

	int const *const colour = (skyColourAsked[0] >= 0) ? skyColourAsked : SunLight_IsOn() ? underTheSun : 0;

	return colour ? (int)(0xFF000000u | ((uint32_t)(colour[0] & 0xFF) << 16) | ((uint32_t)(colour[1] & 0xFF) << 8) | (uint32_t)(colour[2] & 0xFF)) : 0;   // D3DCOLOR_XRGB
}

// Whether a part of the sky is drawn: as asked, or else as the level has it. By day (a sun up) the stars are out of sight unless asked for.
static bool SkyLook_Shows(int asked, bool levelHasIt, bool showsByDay)
{
	if (asked >= 0)
	{
		return asked != 0;
	}

	return levelHasIt && (showsByDay || !SunLight_HidesTheStars());
}

// How bright the level's stars are drawn, 0 to 1 (kshape.cpp, RenderStarfield): all of them when SKYSTARS asked for them at the console,
// or else as much as the sun leaves them (SunLight_StarsShow: an eclipse fades them in; added 2026-12-08, a look proof)
float SkyLook_StarsShown()
{
	// times what the air the sky is drawn with lets through (SunLight_StarsThroughTheAir, added 2026-12-14): a thin air shows nearly all of
	// them, a thick or coloured one few or none
	return (skyStarsAsked >= 0) ? 1.0f : SunLight_StarsShow() * SunLight_StarsThroughTheAir();
}

// THE BACKDROP IS PAINTED, NOT CLEARED (PaintTheBackdrop, below, says why): false when it wasn't, so the caller clears in the colour
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// PaintTheBackdrop: paints the backdrop's colour over the box (defined further down).
static bool PaintTheBackdrop(LPDIRECT3DDEVICE9 device, int colour, const D3DRECT *box);
#endif   // USE_D3D9

// FillTheBackdrop: the backdrop in one colour: a view drawn after the main one paints only its own box (see the comment inside); the
// first view of a frame has the whole window, cleared as the frame began.
static void FillTheBackdrop(int colour)
{
#ifdef USE_D3D9
	// A VIEW DRAWN AFTER THE MAIN ONE (the level editor's ground inset or live plot inset: R_EditorClearBox) paints only its own box, whether or not
	// the main view painted a backdrop. (Modified 2026-12-12 for the AvP port: a main view whose camera was outside every room and saw no sky painted
	// none, so the flag was still down and the inset's sky painted the WHOLE window over the main view: the editor's Sky Map came out black on a level
	// whose rooms don't reach the middle of its star system.) Every frame starts cleared (R_BeginScene), so the main view needs no paint of its own.
	if ((backdropClearedThisFrame || editorLaterViewThisFrame) && editorMainBoxOn && d3d.lpD3DDevice)
	{
		D3DRECT const box = { editorMainBox[0], editorMainBox[1], editorMainBox[0] + editorMainBox[2], editorMainBox[1] + editorMainBox[3] };

		if (!PaintTheBackdrop(d3d.lpD3DDevice, colour, &box))
		{
			d3d.lpD3DDevice->Clear(1, &box, D3DCLEAR_TARGET, (D3DCOLOR)colour, 1.0f, 0);
		}

		return;
	}

	backdropClearedThisFrame = true;

	if (!d3d.lpD3DDevice || !PaintTheBackdrop(d3d.lpD3DDevice, colour, NULL))
	{
		ColourFillBackBuffer(colour);
	}
#else
	// Without Direct3D 9 nothing paints the sky's gradient; the colour is all the backdrop has. A view drawn after the main one (the level editor's ground inset) fills only its box, as
	// above, or it would wipe the view drawn before it; the first view fills the whole window
	if ((backdropClearedThisFrame || editorLaterViewThisFrame) && editorMainBoxOn)
	{
		R_StraightClearBox(editorMainBox[0], editorMainBox[1], editorMainBox[2], editorMainBox[3], (unsigned int)colour, false);
		return;
	}

	backdropClearedThisFrame = true;
	ColourFillBackBuffer(colour);
#endif   // USE_D3D9
}

static bool EditorLaterViewIsAllSky();   // below, beside the level editor's hidden blocks

// THE BACKDROP'S WAY (added 2026-12-14): what the last D3D_DrawBackdrop did, in words, so a test or the editor can say whether a
// view's sky reached the level's clouds (RenderSky) or its stars, or why not. Only ever one of the words below
static char const *backdropWay = "not drawn yet";

// D3D_BackdropWay: what the last D3D_DrawBackdrop did, in words.
char const *D3D_BackdropWay()
{
	return backdropWay;
}

static bool editorSkyBehind = false;   // R_SetEditorSkyBehind (renderer.h)

// R_SetEditorSkyBehind: the level editor asks for the sun and the sky's bodies behind its classic-lit views.
void R_SetEditorSkyBehind(bool on)
{
	editorSkyBehind = on;
}

// THE NEBULA FROM A SHIP, in the level editor's box when its 3D view is drawn into one (R_SetEditorMainViewport): the world's viewport is set
// to the box only when the lists are drawn, so here the globe is drawn through the box's viewport, and the whole one is put back. With
// noSystem (the level editor's views of a level with no star system), Sky Map's globe for one with no name
static bool DrawTheNebulaBackdrop(bool noSystem = false)
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	D3DVIEWPORT9 whole;
	bool const inABox = editorMainBoxOn && device && SUCCEEDED(device->GetViewport(&whole));

	if (inABox)
	{
		D3DVIEWPORT9 box = whole;

		box.X = (DWORD)editorMainBox[0];
		box.Y = (DWORD)editorMainBox[1];
		box.Width = (DWORD)editorMainBox[2];
		box.Height = (DWORD)editorMainBox[3];
		device->SetViewport(&box);
	}

	bool const drawn = noSystem ? (device && StarGlobe_Draw(device, StarSystem::GlobeSeedOf(StarSystem::System{}), true)) : SunLight_DrawTheNebula(device);

	if (inABox)
	{
		device->SetViewport(&whole);
	}

	return drawn;
#else
	// OpenGL's (render_gl_star_globe.cpp, the same globe from the same numbers): where a ship is the system's home (SunLight_NebulaNow says whether one is, and gives the system's own number),
	// or, for the level editor's views of a level with no star system (noSystem), Sky Map's globe for one with no name, in the editor's box when its 3D view is drawn into one
	bool const inABox = editorMainBoxOn && editorMainBox[2] > 0 && editorMainBox[3] > 0;
	unsigned int globeSeed = 0;

	if (inABox)
	{
		R_StraightBoxViewport(editorMainBox[0], editorMainBox[1], editorMainBox[2], editorMainBox[3]);
	}

	bool const drawn = noSystem ? StarGlobe_Draw(NULL, StarSystem::GlobeSeedOf(StarSystem::System{}), true) : (SunLight_NebulaNow(&globeSeed) && StarGlobe_Draw(NULL, globeSeed, true));

	if (inABox)
	{
		R_StraightWholeViewport();
	}

	return drawn;
#endif   // USE_D3D9
}

// D3D_DrawBackdrop: the start of every view of the level: notes that a view was drawn, then fills what is behind everything, and
// backdropWay says how: a cheat's own (nothing), echo (black), wire frame, tears, or the sky (plain, the nebula, the globe, the stars
// and the clouds, as the level and the console's SKY ask), or no sky module seen.
void D3D_DrawBackdrop(void)
{
	levelViewDrawnThisFrame = true;   // every view of the level comes here first, whatever its backdrop turns out to be
	backdropWay = "a cheat's own";

	if (TRIPTASTIC_CHEATMODE || MOTIONBLUR_CHEATMODE)
		return;

	// AvPx's echo mode for the Alien (echo_sense.h): black behind everything, every frame, and no sky or stars, so only what a sound lights shows
	if (EchoSense_IsShowing())
	{
		backdropWay = "echo";
		FillTheBackdrop(0);
		return;
	}

	if (WireFrameMode)
	{
		backdropWay = "wire frame";
   		FillTheBackdrop(0);
		return;
	}
	else if (ShowDebuggingText.Tears)
	{
		backdropWay = "tears";
		FillTheBackdrop((63<<5));
		return;
	}

	// THE LEVEL EDITOR'S GROUND INSET IS ALL SKY (added 2026-12-14 for the AvP port, reported that day, the inset all black but the sun: "why is
	// the sky black on sun like planet and earth like atmosphere?"): a view drawn after the main one that hides every room is the home's sky
	// seen from its ground, so its backdrop is painted whatever room its eye stands in. Below, the game's own rule: only while a room with sky
	// is seen, as it always was (our choice, so a player's view in a closed room stays as the level has it)
	bool needToDrawBackdrop = editorSkyBehind || EditorLaterViewIsAllSky();

	int numOfObjects = needToDrawBackdrop ? 0 : NumActiveBlocks;
	while (numOfObjects--)
	{
		DISPLAYBLOCK *objectPtr = ActiveBlockList[numOfObjects];
		MODULE *modulePtr = objectPtr->ObMyModule;

		if (modulePtr && (ModuleCurrVisArray[modulePtr->m_index] == 2) && modulePtr->m_flags & MODULEFLAG_SKY)
		{
			needToDrawBackdrop = true;
			break;
		}
	}
	if (needToDrawBackdrop)
	{
		// THE SKY'S LOOK (added 2026-12-05 for the AvP port; see SkyLook below). As the level has it: black behind, then its stars if it has
		// them, or else the moving clouds. The console can give the sky a colour and switch the stars and the clouds each on its own, and a
		// sun switched on gives a day's sky unless one was typed. The colour is only for a plain view: a vision mode keeps its own black.
		// AT NIGHT WITH CLOUDS, THE STARS BEHIND THEM (added 2026-12-14: at night, the starfield shows behind the clouds): a level with a star system on (SunLight_SkyBodiesUp) has stars as well as its clouds, so once its sun
		// hides them no more (night) they are drawn, and its clouds over them. The rule is ours, so a level with no system keeps the 1999 rule
		// exactly: its stars, or else its clouds. The clouds are drawn as added light, so a star shows through even a thick cloud
		FillTheBackdrop(CurrentVisionMode == VISION_MODE_NORMAL ? SkyLook_Colour() : 0);
		backdropWay = "sky, plain";

		// THE NEBULA FROM A SHIP (sun_light.h SunLight_DrawTheNebula; added 2026-12-14): with a ship as the home, Sky Map's globe of stars
		// and gas clouds is the backdrop, and its stars are the sky's: the game's own starfield is not drawn over them (our choice: one set of
		// stars, the globe's, as Sky Map shows them); and no clouds over it: a ship is in space, under no sky of the level's
		if (DrawTheNebulaBackdrop())
		{
			backdropWay = "sky, nebula";
			return;
		}
		// the level editor's view of a level with no star system: Sky Map's globe where the game would show its stars, as Sky Map shows the
		// space the system will be made in. A level whose sky is clouds keeps them: they are its own outside
		else if (editorSkyBehind && !SunLight_SkyBodiesUp() && SkyLook_Shows(skyStarsAsked, LevelHasStars != 0, false) && DrawTheNebulaBackdrop(true))
		{
			backdropWay = "sky, globe";
			return;
		}
		else if (SkyLook_Shows(skyStarsAsked, LevelHasStars != 0 || SunLight_SkyBodiesUp(), false))
		{
			backdropWay = "sky, stars";
			RenderStarfield();
		}

		if (SkyLook_Shows(skyCloudsAsked, !LevelHasStars, true))
		{
			backdropWay = (backdropWay[5] == 's') ? "sky, stars and clouds" : "sky, clouds";
	  		RenderSky();
		}
		return;
	}

	// if the player is outside the environment, clear the screen!
	if (!playerPherModule)
	{
		backdropWay = "no sky module seen; outside the level";
		FillTheBackdrop(0);
		return;
	}

	backdropWay = "no sky module seen; inside the level";

	PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *)(Player->ObStrategyBlock->SBdataptr);

	if (!playerStatusPtr->IsAlive || FREEFALL_CHEATMODE)
	{
		// minimise effects of camera glitches
		FillTheBackdrop(0);
		return;
	}
}

// DrawNoiseOverlay: the static over the whole screen (the night vision's at t 64), from a random place on its picture, on the screen
// list.
void DrawNoiseOverlay(int t)
{
	// t == 64 for image intensifier
	float u = (float)(FastRandom()&255);
	float v = (float)(FastRandom()&255);
	uint32_t c = 255;
	uint32_t size = 256;//*CameraZoomScale;

	if (!orthoList->AddItem(4, StaticImageNumber, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = u/256.0f;
	orthoVertex[orthoVBOffset].v = (v+size)/256.0f;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = u/256.0f;
	orthoVertex[orthoVBOffset].v = v/256.0f;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = (u+size)/256.0f;
	orthoVertex[orthoVBOffset].v = (v+size)/256.0f;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = (u+size)/256.0f;
	orthoVertex[orthoVBOffset].v = v/256.0f;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// DrawScanlinesOverlay: the zoom's scan lines over the screen, finer and stronger as level grows, and the static as well at level 1.
void DrawScanlinesOverlay(float level)
{
	float u = 0.0f;//FastRandom()&255;
	float v = 128.0f;//FastRandom()&255;
	uint32_t c = 255;

	int t = static_cast<int>(4.0f+level*64.0f);

	float size = 128.0f*(1.0f-level*0.8f);//*CameraZoomScale;

	if (!orthoList->AddItem(4, PredatorNumbersImageNumber, TRANSLUCENCY_NORMAL, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = (v+size)/256.0f;
	orthoVertex[orthoVBOffset].v = 1.0f;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = (v-size)/256.0f;
	orthoVertex[orthoVBOffset].v = 1.0f;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = (v+size)/256.0f;
	orthoVertex[orthoVBOffset].v = 1.0f;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = 1.0f;;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = RGBA_MAKE(c,c,c,t);
	orthoVertex[orthoVBOffset].u = (v-size)/256.0f;
	orthoVertex[orthoVBOffset].v = 1.0f;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);

	if (level == 1.0f)
	{
		DrawNoiseOverlay(128);
	}
}

// D3D_SkyPolygon_Output: writes one polygon of the sky's clouds into the main list, its picture places in 16.16, in the clouds'
// colour; draws the lists first when there is no room.
void D3D_SkyPolygon_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX *renderVerticesPtr)
{
	if (!mainList->Check(RenderPolygon.NumberOfVertices)) {
		FlushLists();
	}

	// We assume bit 15 (TxLocal) HAS been
	// properly cleared this time...
	texID_t textureID = (inputPolyPtr->PolyColour & ClrTxDefn);

	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	// divide by 65536.0f to convert from fixed point
	float RecipW = (1.0f / (float) texWidth)  / 65536.0f;
	float RecipH = (1.0f / (float) texHeight) / 65536.0f;

	if (!mainList->AddItem(RenderPolygon.NumberOfVertices, textureID, RenderPolygon.TranslucencyMode, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	NoteCornersForNormalLines(renderVerticesPtr, RenderPolygon.NumberOfVertices, RenderPolygon.TranslucencyMode);

	for (uint32_t i = 0; i < RenderPolygon.NumberOfVertices; i++)
	{
		RENDERVERTEX *vertices = &renderVerticesPtr[i];

		mainVertex[vb].x = (float)vertices->X;
		mainVertex[vb].y = (float)-vertices->Y;
		mainVertex[vb].z = (float)vertices->Z;

		mainVertex[vb].color = RGBA_MAKE(vertices->R,vertices->G,vertices->B,vertices->A);
		mainVertex[vb].specular = RGBA_MAKE(0,0,0,/*255*/0);

		// The middle of the texel the corner names, as 1999 had it: see texel_centre.h (#148). The sky's corners are in 16.16, so half a
		// texel is 32768 of them, and RecipW above already has the 65536 in it.
		mainVertex[vb].u = TexelCentre(vertices->U, 65536.0f, RecipW);
		mainVertex[vb].v = TexelCentre(vertices->V, 65536.0f, RecipH);
		vb++;
	}

	mainList->CreateIndices(mainIndex, RenderPolygon.NumberOfVertices);
}

// THE SKY'S DOME AS ONE MESH (added 2026-12-06 for the AvP port): one layer of the level's sky on a frame lit per pixel (kshape.cpp, THE SKY
// AS A DOME), numCorners corners shared by the pieces that meet at them, and numIndices numbers in triangles, three a triangle, each one a
// corner's place in corners. Drawn as D3D_SkyPolygon_Output draws one piece: the sky's picture, see-through as RenderSky asks, the corners'
// picture places in 16.16. The shared corners are what keep it small: a quarter of the corners the same pieces take as pieces of 4.
// Everything is checked before the list is asked for room, since the room is asked for all the mesh's numbers at once: a mesh that can't be
// drawn whole (no picture, numbers that don't make whole triangles, a triangle naming a corner the mesh hasn't got) is left out whole. The
// sky is see-through, and the normal lines are only drawn on solid polygons (NoteCornersForNormalLines), so none of it is noted for them
void D3D_SkyMesh_Output(POLYHEADER *inputPolyPtr, RENDERVERTEX const *corners, uint32_t numCorners, uint16_t const *triangles, uint32_t numIndices)
{
	if (numCorners == 0 || numIndices == 0 || numIndices % 3 != 0)
	{
		return;
	}

	for (uint32_t i = 0; i < numIndices; i++)
	{
		if (triangles[i] >= numCorners)
		{
			return;
		}
	}

	// We assume bit 15 (TxLocal) HAS been properly cleared, as D3D_SkyPolygon_Output does
	texID_t textureID = (inputPolyPtr->PolyColour & ClrTxDefn);

	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	// a picture that isn't there is 0 x 0, and nothing is divided by 0
	if (texWidth == 0 || texHeight == 0)
	{
		return;
	}

	if (!mainList->Check(numCorners, numIndices)) {
		FlushLists();
	}

	// divide by 65536.0f to convert from fixed point
	float RecipW = (1.0f / (float) texWidth)  / 65536.0f;
	float RecipH = (1.0f / (float) texHeight) / 65536.0f;

	if (!mainList->AddItem(numCorners, numIndices, textureID, RenderPolygon.TranslucencyMode, FILTERING_BILINEAR_ON, TEXTURE_WRAP))
	{
		return;
	}

	for (uint32_t i = 0; i < numCorners; i++)
	{
		RENDERVERTEX const *vertices = &corners[i];

		mainVertex[vb].x = (float)vertices->X;
		mainVertex[vb].y = (float)-vertices->Y;
		mainVertex[vb].z = (float)vertices->Z;

		mainVertex[vb].color = RGBA_MAKE(vertices->R,vertices->G,vertices->B,vertices->A);
		mainVertex[vb].specular = RGBA_MAKE(0,0,0,0);

		// the middle of the texel the corner names, as D3D_SkyPolygon_Output has it (texel_centre.h)
		mainVertex[vb].u = TexelCentre(vertices->U, 65536.0f, RecipW);
		mainVertex[vb].v = TexelCentre(vertices->V, 65536.0f, RecipH);
		vb++;
	}

	for (uint32_t i = 0; i < numIndices; i += 3)
	{
		mainList->AddTriangle(mainIndex, triangles[i], triangles[i + 1], triangles[i + 2], numCorners);
	}
}

// draws water etc
void D3D_DrawMoltenMetalMesh_Unclipped()
{
	VECTORCH *point = MeshVertex;
	VECTORCH *pointWS = MeshWorldVertex;

	if (!mainList->Check(kNumMeshVerts, kNumMeshIndices)) {
		FlushLists();
	}

	if (!mainList->AddItem(kNumMeshVerts, kNumMeshIndices, currentWaterTexture, TRANSLUCENCY_NORMAL)) {
		return;
	}

	for (uint32_t i = 0; i < kNumMeshVerts; i++)
	{
		mainVertex[vb].x = (float)point->vx;
		mainVertex[vb].y = (float)-point->vy;
		mainVertex[vb].z = (float)point->vz;

		mainVertex[vb].color = MeshVertexColour[i];
		mainVertex[vb].specular = 0;

		mainVertex[vb].u = pointWS->vx*WaterUScale+(1.0f/256.0f);
		mainVertex[vb].v = pointWS->vy*WaterVScale+(1.0f/256.0f);

		vb++;
		point++;
		pointWS++;
	}

	for (uint32_t x = 0; x < 15; x++)
	{
		for (uint32_t y = 0; y < 15; y++)
		{
			mainList->AddTriangle(mainIndex, 0+x+(16*y),1+x+(16*y),16+x+(16*y), kNumMeshVerts);
			mainList->AddTriangle(mainIndex, 1+x+(16*y),17+x+(16*y),16+x+(16*y), kNumMeshVerts);
		}
	}
}

// ThisFramesRenderingIsOpen: whether the frame could start (frameIsOpen).
bool ThisFramesRenderingIsOpen()
{
	return frameIsOpen;
}

// ThisFramesRenderingHasBegun: the frame's start: every per-frame mark back to its start, then the card's scene begun and the lists
// opened; when the card refuses the scene, the frame stays closed.
void ThisFramesRenderingHasBegun()
{
	surfacePicturesAreFromThisFrame = false;
	surfacePicturesHoldEarlyWalls = false;   // KeepTheWallsOfAnEarlyDrawing: no list of this frame has been drawn yet
	editorLaterViewThisFrame = false;   // (added 2026-12-08 for the AvP port, for the level editor's ground inset: R_EditorLaterViewBox)
	earlyListsNotKeptThisFrame = 0;   // nor left out of the pictures
	cornersNotKeptThisFrame = 0;
	backdropClearedThisFrame = false;   // FillTheBackdrop: this frame's first backdrop fills the whole window
	levelViewDrawnThisFrame = false;   // D3D_DrawBackdrop sets it when a view of the level is drawn
	surfaceNormalsWereWrittenThisFrame = false;

	// A frame always starts outside the stretch of see-through polygons without depth, even if the last one ended inside it (#177)
	seeThroughWithoutDepth = false;

	// and with no marks kept from an earlier one (R_SetEditorTintLook): a frame that never reached its last drawing would leave them in the wrong places
	editorKeptMarks.Forget();

	// calls a function to perform d3d_device->Begin();
	if (R_BeginScene())
	{
#ifdef USE_D3D9
		FrameTiming_StartFrame(d3d.lpD3DDevice);
#else
		FrameTiming_StartFrame(0);   // no Direct3D 9 device: the timing asks no card
#endif   // USE_D3D9
		frameIsOpen = true;
		LockExecuteBuffer(); // lock vertex buffer
	}
}

// lastMem: read only by the free-memory report under #if 0 (not built).
size_t lastMem = 0;

// ThisFramesRenderingHasFinished: the frame's end: the on-screen keyboard, the lists drawn for the last time (with the shadow pass),
// the scene ended and shown. A frame that never opened still empties what was collected, so nothing grows.
void ThisFramesRenderingHasFinished()
{
	Osk_Draw();

	if (!frameIsOpen)
	{
		// Nothing can be drawn, but these two lists of what was collected this frame still have to be emptied, or they'd grow for as long as this lasts.
		DrawParticles();
		DrawCoronas();

		// The render lists need the same. Their buffers are closed, so no corners go in, but a command uses no buffer, so commands do. With nothing to draw them, each list would
		// keep them and grow, frame after frame.
		particleList->Reset();
		mainList->Reset();
		orthoList->Reset();
		coronaList->Reset();
		decalList->Reset();
		weaponList->Reset();
		gunListFacesTheSun = false;

		// The same for the shadow pass, which would otherwise never run to forget them. The next frame that opens would cast shadows from this one's polygons too, and
		// what it keeps points at shapes, which are gone if the level ends while frames can't start.
		ToyForgetCasters();
	}
	else
	{
		frameIsOpen = false;

		ShadowStatus_Draw();
		DrawTheSunsLabel();   // -rendersunlabel: what star and air is on the screen, top left
		DrawTheStatusLineOfHudsonsPlay();   // status=on: Hudson's play's one line, top left (2026-11-20)

		ToyShadows_NoteFrameLights(toyFrame + 1);  // the pass below is that frame

		UnlockExecuteBufferAndPrepareForUse();
		toyFinalFlush = true;
		ExecuteBuffer();
		toyFinalFlush = false;
		FrameTiming_Mark(kStageAfter);

		{
			ProcessorStageClock clock(kProcessorEndScene);
			R_EndScene();
		}

		FrameTiming_EndFrame();
#ifdef USE_D3D9
		ShadowCapture_EndFrame(d3d.lpD3DDevice, toyFrame);
		Mark_EndFrame(d3d.lpD3DDevice);
#endif   // USE_D3D9

		if (HudsonRunIsOn)
		{
			Hudson_TakePictureIfDue();
		}
	}

	// Whether or not it could be drawn, this frame is over, and its beams with it
	LampBeams_Forget();

	// The game goes on whether or not this frame could be drawn, so what's below happens either way
	Tex_CheckMemoryUsage();

#ifdef _XBOX
#if 0 // output how much memory is free
	#define MB	(1024*1024)
	MEMORYSTATUS stat;
	char buf[100];

	// Get the memory status.
	GlobalMemoryStatus( &stat );

	if ((stat.dwAvailPhys / MB) < 13)
	{
//		OutputDebugString("break here plz\n");
	}

	if (stat.dwAvailPhys != lastMem)
	{
		sprintf(buf, "%4d  free bytes of physical memory.\n", stat.dwAvailPhys);
		OutputDebugString( buf );

		sprintf(buf, "%4d  free MB of physical memory.\n", stat.dwAvailPhys / MB );
		OutputDebugString( buf );

		lastMem = stat.dwAvailPhys;
	}
#endif
#endif

 	/* KJL 11:46:56 01/16/97 - kill off any lights which are fated to be removed */
	LightBlockDeallocation();
}

// A screen of text and menu pictures drawn into another swap chain, between the game's own frames (R-DRAW-CHAIN-1, renderer.h). Added
// 2026-11-14 for the AvP port.
//
// WHO CALLS IT: never the game. AVP_OpenInteng, the map editor, does: its panels are drawn with the game's own text and menu drawing
// (Font_DrawText and the rest), as the editor's rule says (R-INT-6), on a swap chain of their own over the editor's
// window, beside the window the game draws its view into. Those drawing calls only add to the screen list (orthoList), which the game
// draws at the end of its own frame, along with everything else in that frame. This draws that list alone, into the other chain.
//
// THE RULES:
// - Only between the game's frames: with a frame open, or anything already on the screen list, it draws nothing and gives back false,
//   so it never takes or wipes the game's own quads.
// - width and height are 1 to 16384, the most the editor's window keeper makes a chain, or it draws nothing.
// - Everything it changes is put back before it gives back, on every path, whether the drawing started or not: the render target, the
//   depth buffer (the chain is the editor's whole window, larger than the view's, and Direct3D 9 draws into nothing larger than the depth
//   buffer bound), the viewport, ScreenDescriptorBlock and matOrtho. The surfaces it asked the device for are let go of after.
// - The screen's places are in pixels of width by height, always: while fill runs, WPos2DC and HPos2DC count pixels of the chain
//   (drawingToChain), as they do while the game is in a level. (Until 2026-11-14 this said the editor was always in a level as the
//   game counts it, MENUSSTATE_STARTGAME. It never is, so they counted the menus' 640 by 480 grid, and the panels came out stretched.)
// It gives back true when the chain was presented. A lost device makes it false, and the editor's keeper sees that on its next frame.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// R_DrawScreenToChain: draws the screen list alone into another swap chain of the level editor, by the rules above.
bool R_DrawScreenToChain(IDirect3DSwapChain9 *chain, uint32_t width, uint32_t height, uint32_t background, void (*fill)(void *context), void *context)
{
	uint32_t const mostSide = 16384;

	// The renderer's own start makes the screen list and the effects (d3d_render.cpp's list setup, d3_func.cpp), so before it, or after its
	// end, there's nothing to draw with
	if (!chain || !fill || !d3d.lpD3DDevice || !d3d.orthoVB || !d3d.orthoIB || !d3d.effectSystem || !orthoList || frameIsOpen
		|| orthoList->GetSize() != 0 || width < 1 || width > mostSide || height < 1 || height > mostSide)
	{
		return false;
	}

	// What's put back. From here on there's one way out, at the end, past the putting back.
	IDirect3DSurface9 *gameTarget = 0;
	IDirect3DSurface9 *gameDepth = 0;
	IDirect3DSurface9 *chainBuffer = 0;
	D3DVIEWPORT9 gameViewport;
	SCREENDESCRIPTORBLOCK const gameScreen = ScreenDescriptorBlock;
	D3DXMATRIX const gameOrtho = d3d.matOrtho;
	bool presented = false;

	bool const saved = SUCCEEDED(d3d.lpD3DDevice->GetViewport(&gameViewport)) && SUCCEEDED(d3d.lpD3DDevice->GetRenderTarget(0, &gameTarget));

	// The depth buffer may be none at all: then there's nothing to put back, and nothing larger to worry about
	if (saved && FAILED(d3d.lpD3DDevice->GetDepthStencilSurface(&gameDepth)))
	{
		gameDepth = 0;
	}

	if (saved && SUCCEEDED(chain->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &chainBuffer)) && SUCCEEDED(d3d.lpD3DDevice->SetRenderTarget(0, chainBuffer))
		&& SUCCEEDED(d3d.lpD3DDevice->SetDepthStencilSurface(0)))
	{
		D3DVIEWPORT9 const screen = { 0, 0, width, height, 0.0f, 1.0f };

		// The whole screen block at the chain's size, as R_ChangeResolution sets it (d3_func.cpp), since the text and menu calls may read
		// any of it. At the most, 16384 by 16384, the size fits in an int.
		ScreenDescriptorBlock.SDB_Width = (int)width;
		ScreenDescriptorBlock.SDB_Height = (int)height;
		ScreenDescriptorBlock.SDB_Size = (int)(width * height);
		ScreenDescriptorBlock.SDB_CentreX = (int)(width / 2);
		ScreenDescriptorBlock.SDB_CentreY = (int)(height / 2);
		ScreenDescriptorBlock.SDB_ProjX = (int)(width / 2);
		ScreenDescriptorBlock.SDB_ProjY = (int)(height / 2);
		ScreenDescriptorBlock.SDB_ClipLeft = 0;
		ScreenDescriptorBlock.SDB_ClipRight = (int)width;
		ScreenDescriptorBlock.SDB_ClipUp = 0;
		ScreenDescriptorBlock.SDB_ClipDown = (int)height;

		if (SUCCEEDED(d3d.lpD3DDevice->SetViewport(&screen)) && SUCCEEDED(d3d.lpD3DDevice->BeginScene()))
		{
			d3d.lpD3DDevice->Clear(0, NULL, D3DCLEAR_TARGET, background, 1.0f, 0);

			// The screen list's buffers, as the game's frame locks them (LockExecuteBuffer), only for as long as fill() adds to them
			bool const vertices = d3d.orthoVB->Lock((void **)&orthoVertex);
			bool const indices = vertices && d3d.orthoIB->Lock(&orthoIndex);

			if (vertices && indices)
			{
				orthoList->Reset();
				orthoVBOffset = 0;
				drawingToChain = true;
				fill(context);
				drawingToChain = false;
			}

			if (vertices)
			{
				d3d.orthoVB->Unlock();
			}

			if (indices)
			{
				d3d.orthoIB->Unlock();
			}

			if (vertices && indices && orthoList->GetSize())
			{
				d3d.effectSystem->SetActive(d3d.orthoEffect);
				d3d.effectSystem->SetVertexShaderConstant(d3d.orthoEffect, 0, CONST_MATRIX, &d3d.matOrtho);
				orthoList->Draw();
			}

			// The list is the game's again, empty, as its next frame expects
			orthoList->Reset();
			orthoVBOffset = 0;

			d3d.lpD3DDevice->EndScene();

			presented = SUCCEEDED(chain->Present(NULL, NULL, NULL, NULL, 0));
		}
	}

	// Putting back, on every path
	ScreenDescriptorBlock = gameScreen;
	d3d.matOrtho = gameOrtho;

	if (gameTarget)
	{
		d3d.lpD3DDevice->SetRenderTarget(0, gameTarget);
		d3d.lpD3DDevice->SetDepthStencilSurface(gameDepth);
		d3d.lpD3DDevice->SetViewport(&gameViewport);
		gameTarget->Release();
	}

	if (gameDepth)
	{
		gameDepth->Release();
	}

	if (chainBuffer)
	{
		chainBuffer->Release();
	}

	return presented;
}
#endif   // USE_D3D9

// D3D_DrawSliderBar: a menu slider's bar, from the menu's pictures, as bright as alpha.
extern void D3D_DrawSliderBar(int x, int y, int alpha)
{
	VertexTag quadVertices[4];
	uint32_t sliderHeight = 11;
	uint32_t colour = alpha >> 8;

	if (colour > 255) {
		colour = 255;
	}

	colour = (colour << 24) + 0xffffff;

	quadVertices[0].Y = y;
	quadVertices[1].Y = y;
	quadVertices[2].Y = y + sliderHeight;
	quadVertices[3].Y = y + sliderHeight;

	{
		int topLeftU = 1;
		int topLeftV = 68;

		quadVertices[0].U = topLeftU;
		quadVertices[0].V = topLeftV;
		quadVertices[1].U = topLeftU + 2;
		quadVertices[1].V = topLeftV;
		quadVertices[2].U = topLeftU + 2;
		quadVertices[2].V = topLeftV + sliderHeight;
		quadVertices[3].U = topLeftU;
		quadVertices[3].V = topLeftV + sliderHeight;

		quadVertices[0].X = x;
		quadVertices[3].X = x;
		quadVertices[1].X = x + 2;
		quadVertices[2].X = x + 2;

		D3D_HUDQuad_Output
		(
			HUDFontsImageNumber,
			quadVertices,
			colour,
			FILTERING_BILINEAR_OFF
		);
	}
	{
		int topLeftU = 7;
		int topLeftV = 68;

		quadVertices[0].U = topLeftU;
		quadVertices[0].V = topLeftV;
		quadVertices[1].U = topLeftU + 2;
		quadVertices[1].V = topLeftV;
		quadVertices[2].U = topLeftU + 2;
		quadVertices[2].V = topLeftV + sliderHeight;
		quadVertices[3].U = topLeftU;
		quadVertices[3].V = topLeftV + sliderHeight;

		quadVertices[0].X = x+213+2;
		quadVertices[3].X = x+213+2;
		quadVertices[1].X = x+2 +213+2;
		quadVertices[2].X = x+2 +213+2;

		D3D_HUDQuad_Output
		(
			HUDFontsImageNumber,
			quadVertices,
			colour,
			FILTERING_BILINEAR_OFF
		);
	}
	quadVertices[2].Y = y + 2;
	quadVertices[3].Y = y + 2;

	{
		int topLeftU = 5;
		int topLeftV = 77;

		quadVertices[0].U = topLeftU;
		quadVertices[0].V = topLeftV;
		quadVertices[1].U = topLeftU;
		quadVertices[1].V = topLeftV;
		quadVertices[2].U = topLeftU;
		quadVertices[2].V = topLeftV + 2;
		quadVertices[3].U = topLeftU;
		quadVertices[3].V = topLeftV + 2;

		quadVertices[0].X = x + 2;
		quadVertices[3].X = x + 2;
		quadVertices[1].X = x + 215;
		quadVertices[2].X = x + 215;

		D3D_HUDQuad_Output
		(
			HUDFontsImageNumber,
			quadVertices,
			colour,
			FILTERING_BILINEAR_OFF
		);
	}
	quadVertices[0].Y = y + 9;
	quadVertices[1].Y = y + 9;
	quadVertices[2].Y = y + 11;
	quadVertices[3].Y = y + 11;

	{
		int topLeftU = 5;
		int topLeftV = 77;

		quadVertices[0].U = topLeftU;
		quadVertices[0].V = topLeftV;
		quadVertices[1].U = topLeftU;
		quadVertices[1].V = topLeftV;
		quadVertices[2].U = topLeftU;
		quadVertices[2].V = topLeftV + 2;
		quadVertices[3].U = topLeftU;
		quadVertices[3].V = topLeftV + 2;

		quadVertices[0].X = x + 2;
		quadVertices[3].X = x + 2;
		quadVertices[1].X = x + 215;
		quadVertices[2].X = x + 215;

		D3D_HUDQuad_Output
		(
			HUDFontsImageNumber,
			quadVertices,
			colour,
			FILTERING_BILINEAR_OFF
		);
	}
}

// D3D_DrawSlider: the knob that slides along it.
extern void D3D_DrawSlider(int x, int y, int alpha)
{
	// the little thingy that slides through the rectangle
	VertexTag quadVertices[4];
	uint32_t sliderHeight = 5;
	uint32_t colour = alpha >> 8;

	if (colour > 255) {
		colour = 255;
	}

	colour = (colour << 24) + 0xffffff;

	quadVertices[0].Y = y;
	quadVertices[1].Y = y;
	quadVertices[2].Y = y + sliderHeight;
	quadVertices[3].Y = y + sliderHeight;

	{
		int topLeftU = 11;
		int topLeftV = 74;

		quadVertices[0].U = topLeftU;
		quadVertices[0].V = topLeftV;
		quadVertices[1].U = topLeftU + 9;
		quadVertices[1].V = topLeftV;
		quadVertices[2].U = topLeftU + 9;
		quadVertices[2].V = topLeftV + sliderHeight;
		quadVertices[3].U = topLeftU;
		quadVertices[3].V = topLeftV + sliderHeight;

		quadVertices[0].X = x;
		quadVertices[3].X = x;
		quadVertices[1].X = x + 9;
		quadVertices[2].X = x + 9;

		D3D_HUDQuad_Output
		(
			HUDFontsImageNumber,
			quadVertices,
			colour,
			FILTERING_BILINEAR_ON
		);
	}
}

// D3D_DrawColourBar: the brightness menu's bands of colour from black to each scale, across the screen; draws the lists first, so the
// screen list stays small.
extern void D3D_DrawColourBar(int yTop, int yBottom, int rScale, int gScale, int bScale)
{
	float yTop1    = HPos2DC(yTop);
	float yBottom1 = HPos2DC(yBottom);

	// this function draws a lot of triangles so we'll force a buffer flush so we can keen
	// the size of the ortho buffer small
	FlushLists();

	for (uint32_t i = 0; i < 255;)
	{
		if (!orthoList->AddItem(4, NO_TEXTURE, TRANSLUCENCY_OFF, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {
			return;
		}

		unsigned int colour = 0;
		unsigned int c = 0;

		c = GammaValues[i];

		// set alpha to 255 otherwise d3d alpha test stops pixels being rendered
		colour = RGBA_MAKE(MUL_FIXED(c,rScale), MUL_FIXED(c,gScale), MUL_FIXED(c,bScale),255);

		float x = WPos2DC((Global_VDB_Ptr->VDB_ClipRight*i)/255);

		uint32_t offs = orthoVBOffset;

		// top left
		orthoVertex[offs+1].x = x;
		orthoVertex[offs+1].y = yTop1;
		orthoVertex[offs+1].z = 1.0f;
		orthoVertex[offs+1].colour = colour;
		orthoVertex[offs+1].u = 0.0f;
		orthoVertex[offs+1].v = 0.0f;

		// bottom left
		orthoVertex[offs].x = x;
		orthoVertex[offs].y = yBottom1;
		orthoVertex[offs].z = 1.0f;
		orthoVertex[offs].colour = colour;
		orthoVertex[offs].u = 0.0f;
		orthoVertex[offs].v = 0.0f;

		i++;
		c = GammaValues[i];
		colour = RGBA_MAKE(MUL_FIXED(c,rScale),MUL_FIXED(c,gScale),MUL_FIXED(c,bScale),255);

		x = WPos2DC((Global_VDB_Ptr->VDB_ClipRight*i)/255);

		// bottom right
		orthoVertex[offs+2].x = x;
		orthoVertex[offs+2].y = yBottom1;
		orthoVertex[offs+2].z = 1.0f;
		orthoVertex[offs+2].colour = colour;
		orthoVertex[offs+2].u = 0.0f;
		orthoVertex[offs+2].v = 0.0f;

		// top right
		orthoVertex[offs+3].x = x;
		orthoVertex[offs+3].y = yTop1;
		orthoVertex[offs+3].z = 1.0f;
		orthoVertex[offs+3].colour = colour;
		orthoVertex[offs+3].u = 0.0f;
		orthoVertex[offs+3].v = 0.0f;

		orthoVBOffset += 4;

		orthoList->CreateOrthoIndices(orthoIndex);
	}
}


// D3D_FadeDownScreen: the whole screen covered in one colour, more as brightness falls (0 is fully covered, ONE_FIXED not at all).
extern void D3D_FadeDownScreen(int brightness, int colour)
{
	int t = 255 - (brightness>>8);
	if (t < 0)
	{
		t = 0;
	}

	if (!orthoList->AddItem(4, NO_TEXTURE, TRANSLUCENCY_NORMAL, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = (t<<24)+colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = (t<<24)+colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = (t<<24)+colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = 1.0f;;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = (t<<24)+colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// D3D_PlayerOnFireOverlay: flames over the screen while the player burns, from a random place on the burning picture, in
// FMVParticleColour.
extern void D3D_PlayerOnFireOverlay(void)
{
	int t = 128;
	int colour = (FMVParticleColour&0xffffff)+(t<<24);

	float u = (FastRandom()&255)/256.0f;
	float v = (FastRandom()&255)/256.0f;

	if (!orthoList->AddItem(4, BurningImageNumber, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = u;
	orthoVertex[orthoVBOffset].v = v+1.0f;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = u;
	orthoVertex[orthoVBOffset].v = v;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = u+1.0f;
	orthoVertex[orthoVBOffset].v = v+1.0f;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = 1.0f;;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = u+1.0f;
	orthoVertex[orthoVBOffset].v = v;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// D3D_ScreenInversionOverlay: the Alien's view: two turning layers of the special effects' picture over the screen, one darkening by its
// colour and one adding it; neither is drawn when both do not fit.
extern void D3D_ScreenInversionOverlay()
{
	// alien overlay
	int theta[2];
	int colour = 0xffffffff;

	// It's two rectangles that only look right together, so if both won't fit, neither is drawn
	if (!orthoList->Check(8, 12))
	{
		orthoList->NoteLeftOutBecauseFull();
		return;
	}

	theta[0] = (CloakingPhase/8)&4095;
	theta[1] = (800-CloakingPhase/8)&4095;

	if (!orthoList->AddItem(4, SpecialFXImageNumber, TRANSLUCENCY_DARKENINGCOLOUR, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	for (uint32_t i = 0; i < 2; i++)
	{
		float sin = (GetSin(theta[i]))/65536.0f/16.0f;
		float cos = (GetCos(theta[i]))/65536.0f/16.0f;
		{
			// bottom left
			orthoVertex[orthoVBOffset].x = -1.0f;
			orthoVertex[orthoVBOffset].y = 1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = 0.375f + (cos*(-1) - sin*(+1));
			orthoVertex[orthoVBOffset].v = 0.375f + (sin*(-1) + cos*(+1));
			orthoVBOffset++;

			// top left
			orthoVertex[orthoVBOffset].x = -1.0f;
			orthoVertex[orthoVBOffset].y = -1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = 0.375f + (cos*(-1) - sin*(-1));
			orthoVertex[orthoVBOffset].v = 0.375f + (sin*(-1) + cos*(-1));
			orthoVBOffset++;

			// bottom right
			orthoVertex[orthoVBOffset].x = 1.0f;
			orthoVertex[orthoVBOffset].y = 1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = 0.375f + (cos*(+1) - sin*(+1));
			orthoVertex[orthoVBOffset].v = 0.375f + (sin*(+1) + cos*(+1));
			orthoVBOffset++;

			// top right
			orthoVertex[orthoVBOffset].x = 1.0f;;
			orthoVertex[orthoVBOffset].y = -1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = 0.375f + (cos*(+1) - sin*(-1));
			orthoVertex[orthoVBOffset].v = 0.375f + (sin*(+1) + cos*(-1));
			orthoVBOffset++;

			orthoList->CreateOrthoIndices(orthoIndex);
		}

		// only do this when finishing first loop, otherwise we reserve space for 4 verts we never add
		if (i == 0)
		{
			if (!orthoList->AddItem(4, SpecialFXImageNumber, TRANSLUCENCY_COLOUR, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
				return;
			}
		}
	}
}

// D3D_PredatorScreenInversionOverlay: the whole screen darkened by its own colour, for the Predator's view.
extern void D3D_PredatorScreenInversionOverlay()
{
	uint32_t colour = 0xffffffff;

	if (!orthoList->AddItem(4, NO_TEXTURE, TRANSLUCENCY_DARKENINGCOLOUR, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	// bottom left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top left
	orthoVertex[orthoVBOffset].x = -1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// bottom right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = 1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	// top right
	orthoVertex[orthoVBOffset].x = 1.0f;
	orthoVertex[orthoVBOffset].y = -1.0f;
	orthoVertex[orthoVBOffset].z = 1.0f;
	orthoVertex[orthoVBOffset].colour = colour;
	orthoVertex[orthoVBOffset].u = 0.0f;
	orthoVertex[orthoVBOffset].v = 0.0f;
	orthoVBOffset++;

	orthoList->CreateOrthoIndices(orthoIndex);
}

// D3D_PlayerDamagedOverlay: the hurt flash: two turning layers of the special effects' picture over the screen, one in
// inverted colours and one glowing, as strong as intensity; neither when both do not fit.
extern void D3D_PlayerDamagedOverlay(int intensity)
{
	int theta[2];
	int colour, baseColour;

	// It's two rectangles that only look right together, so if both won't fit, neither is drawn
	if (!orthoList->Check(8, 12))
	{
		orthoList->NoteLeftOutBecauseFull();
		return;
	}

	theta[0] = (CloakingPhase/8)&4095;
	theta[1] = (800-CloakingPhase/8)&4095;

	switch (AvP.PlayerType)
	{
		default:
			LOCALASSERT(0);
			/* if no debug then fall through to marine */
		case I_Marine:
			baseColour = 0xff0000;
			break;

		case I_Alien:
			baseColour = 0xffff00;
			break;

		case I_Predator:
			baseColour = 0x00ff00;
			break;
	}

	colour = 0xffffff - baseColour + (intensity<<24);

	if (!orthoList->AddItem(4, SpecialFXImageNumber, TRANSLUCENCY_INVCOLOUR, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
		return;
	}

	for (uint32_t i = 0; i < 2; i++)
	{
		float sin = (GetSin(theta[i]))/65536.0f/16.0f;
		float cos = (GetCos(theta[i]))/65536.0f/16.0f;
		{
			// bottom left
			orthoVertex[orthoVBOffset].x = -1.0f;
			orthoVertex[orthoVBOffset].y = 1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = (float)(0.875f + (cos*(-1) - sin*(+1)));
			orthoVertex[orthoVBOffset].v = (float)(0.375f + (sin*(-1) + cos*(+1)));
			orthoVBOffset++;

			// top left
			orthoVertex[orthoVBOffset].x = -1.0f;
			orthoVertex[orthoVBOffset].y = -1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = (float)(0.875f + (cos*(-1) - sin*(-1)));
			orthoVertex[orthoVBOffset].v = (float)(0.375f + (sin*(-1) + cos*(-1)));
			orthoVBOffset++;

			// bottom right
			orthoVertex[orthoVBOffset].x = 1.0f;
			orthoVertex[orthoVBOffset].y = 1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = (float)(0.875f + (cos*(+1) - sin*(+1)));
			orthoVertex[orthoVBOffset].v = (float)(0.375f + (sin*(+1) + cos*(+1)));
			orthoVBOffset++;

			// top right
			orthoVertex[orthoVBOffset].x = 1.0f;
			orthoVertex[orthoVBOffset].y = -1.0f;
			orthoVertex[orthoVBOffset].z = 1.0f;
			orthoVertex[orthoVBOffset].colour = colour;
			orthoVertex[orthoVBOffset].u = (float)(0.875f + (cos*(+1) - sin*(-1)));
			orthoVertex[orthoVBOffset].v = (float)(0.375f + (sin*(+1) + cos*(-1)));
			orthoVBOffset++;

			orthoList->CreateOrthoIndices(orthoIndex);
		}

		colour = baseColour +(intensity<<24);

		// only do this when finishing first loop, otherwise we reserve space for 4 verts we never add
		if (i == 0)
		{
			if (!orthoList->AddItem(4, SpecialFXImageNumber, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {
				return;
			}
		}
	}
}

// D3D_DrawCable - draws predator grappling hook
void D3D_DrawCable(VECTORCH *centrePtr, MATRIXCH *orientationPtr)
{
	// TODO - not disabling zwrites. probably need to do this but double check (be handy if we didn't have to)

	currentWaterTexture = NO_TEXTURE;

	MeshXScale = 4096 / 16;
	MeshZScale = 4096 / 16;

	for (int field = 0; field < 3; field++)
	{
		int i = 0;
		for (int x = (0 + field*15); x < (16 + field*15); x++)
		{
			for (int z = 0; z < 16; z++)
			{
				VECTORCH *point = &MeshVertex[i];

				int innerRadius = 20;
				VECTORCH radius;
				int theta = ((4096*z) / 15) & 4095;
				int rOffset = GetSin((x*64 + theta/32 - CloakingPhase) & 4095);
				rOffset = MUL_FIXED(rOffset, rOffset) / 512;

				radius.vx = MUL_FIXED(innerRadius + rOffset/8, GetSin(theta));
				radius.vy = MUL_FIXED(innerRadius + rOffset/8, GetCos(theta));
				radius.vz = 0;

				RotateVector(&radius, orientationPtr);

				point->vx = centrePtr[x].vx + radius.vx;
				point->vy = centrePtr[x].vy + radius.vy;
				point->vz = centrePtr[x].vz + radius.vz;

				MeshVertexColour[i] = RGBA_MAKE(0, rOffset, 255, 128);

				TranslatePointIntoViewspace(point);

				i++;
			}
		}

		D3D_DrawMoltenMetalMesh_Unclipped();
	}
}

// r2rect::AlphaFill: fills the rectangle in a colour, as see-through as translucency (D3D_Rectangle); nothing when it has no height.
void r2rect :: AlphaFill
(
	unsigned char R,
	unsigned char G,
	unsigned char B,
	unsigned char translucency
) const
{
	GLOBALASSERT
	(
		bValidPhys()
	);

	if (y1 <= y0)
	{
		return;
	}

	D3D_Rectangle(x0, y0, x1, y1, R, G, B, translucency);
}

// D3D_RenderHUDNumber_Centred: a number of three digits in the HUD's digital font, centred on x (the ammo's green and red numbers).
extern void D3D_RenderHUDNumber_Centred(uint32_t number, uint32_t x, uint32_t y, uint32_t colour)
{
	// green and red ammo numbers
	VertexTag quadVertices[4];
	int noOfDigits = 3;
	int h = MUL_FIXED(HUDScaleFactor, HUD_DIGITAL_NUMBERS_HEIGHT);
	int w = MUL_FIXED(HUDScaleFactor, HUD_DIGITAL_NUMBERS_WIDTH);

	quadVertices[0].Y = y;
	quadVertices[1].Y = y;
	quadVertices[2].Y = y + h;
	quadVertices[3].Y = y + h;

	x += (3*w)/2;

	do
	{
		int digit = number%10;
		number/=10;
		{
			int topLeftU;
			int topLeftV;
			if (digit < 8)
			{
				topLeftU = 1+(digit)*16;
				topLeftV = 1;
			}
			else
			{
				topLeftU = 1+(digit-8)*16;
				topLeftV = 1+24;
			}
			if (AvP.PlayerType == I_Marine) topLeftV+=80;

			quadVertices[0].U = topLeftU;
			quadVertices[0].V = topLeftV;
			quadVertices[1].U = topLeftU + HUD_DIGITAL_NUMBERS_WIDTH;
			quadVertices[1].V = topLeftV;
			quadVertices[2].U = topLeftU + HUD_DIGITAL_NUMBERS_WIDTH;
			quadVertices[2].V = topLeftV + HUD_DIGITAL_NUMBERS_HEIGHT;
			quadVertices[3].U = topLeftU;
			quadVertices[3].V = topLeftV + HUD_DIGITAL_NUMBERS_HEIGHT;

			x -= 1+w;
			quadVertices[0].X = x;
			quadVertices[3].X = x;
			quadVertices[1].X = x + w;
			quadVertices[2].X = x + w;

			D3D_HUDQuad_Output(HUDFontsImageNumber, quadVertices, colour, FILTERING_BILINEAR_OFF);
		}
	}
	while (--noOfDigits);
}

// D3D_RenderHUDString: a line of text in the HUD's font from (x, y), letter by letter, by the widths of AAFontWidths; nothing for no text.
extern void D3D_RenderHUDString(char *stringPtr, int x, int y, int colour)
{
	// mission briefing text?
	if (stringPtr == NULL) {
		return;
	}

	VertexTag quadVertices[4];

	quadVertices[0].Y = y - 1;
	quadVertices[1].Y = y - 1;
	quadVertices[2].Y = y + HUD_FONT_HEIGHT + 1;
	quadVertices[3].Y = y + HUD_FONT_HEIGHT + 1;

	while (*stringPtr)
	{
		char c = *stringPtr++;
		{
			int topLeftU = 1+((c-32)&15)*16;
			int topLeftV = 1+((c-32)>>4)*16;

			quadVertices[0].U = topLeftU - 1;
			quadVertices[0].V = topLeftV - 1;
			quadVertices[1].U = topLeftU + HUD_FONT_WIDTH + 1;
			quadVertices[1].V = topLeftV - 1;
			quadVertices[2].U = topLeftU + HUD_FONT_WIDTH  + 1;
			quadVertices[2].V = topLeftV + HUD_FONT_HEIGHT + 1;
			quadVertices[3].U = topLeftU - 1;
			quadVertices[3].V = topLeftV + HUD_FONT_HEIGHT + 1;

			quadVertices[0].X = x - 1;
			quadVertices[3].X = x - 1;
			quadVertices[1].X = x + HUD_FONT_WIDTH + 1;
			quadVertices[2].X = x + HUD_FONT_WIDTH + 1;

			D3D_HUDQuad_Output(AAFontImageNumber, quadVertices, colour, FILTERING_BILINEAR_OFF);
		}
		x += AAFontWidths[(unsigned char)c];
	}
}

// D3D_RenderHUDString_Clipped: the same for a line that starts above the screen's top (y at most 0): each letter cut at the top.
extern void D3D_RenderHUDString_Clipped(char *stringPtr, int x, int y, int colour)
{
	if (stringPtr == NULL) {
		return;
	}

	VertexTag quadVertices[4];

	LOCALASSERT(y<=0);

	quadVertices[2].Y = y + HUD_FONT_HEIGHT + 1;
	quadVertices[3].Y = y + HUD_FONT_HEIGHT + 1;

	quadVertices[0].Y = 0;
	quadVertices[1].Y = 0;

	while (*stringPtr)
	{
		char c = *stringPtr++;
		{
			int topLeftU = 1+((c-32)&15)*16;
			int topLeftV = 1+((c-32)>>4)*16;

			// top left
			quadVertices[0].U = topLeftU - 1;
			quadVertices[0].V = topLeftV - y;

			// top right
			quadVertices[1].U = topLeftU + HUD_FONT_WIDTH + 1;
			quadVertices[1].V = topLeftV - y;

			// bottom right
			quadVertices[2].U = topLeftU + HUD_FONT_WIDTH + 1;
			quadVertices[2].V = topLeftV + HUD_FONT_HEIGHT + 1;

			// bottom left
			quadVertices[3].U = topLeftU - 1;
			quadVertices[3].V = topLeftV + HUD_FONT_HEIGHT + 1;

			quadVertices[0].X = x - 1;
			quadVertices[3].X = x - 1;
			quadVertices[1].X = x + HUD_FONT_WIDTH + 1;
			quadVertices[2].X = x + HUD_FONT_WIDTH + 1;

			D3D_HUDQuad_Output(AAFontImageNumber, quadVertices, colour, FILTERING_BILINEAR_OFF);
		}
		x += AAFontWidths[(unsigned char)c];
	}
}

// D3D_RenderHUDString_Centred: a line of text centred on centreX (the marine HUD's white numbers).
void D3D_RenderHUDString_Centred(char *stringPtr, uint32_t centreX, uint32_t y, uint32_t colour)
{
	// white text only of marine HUD ammo, health numbers etc
	if (stringPtr == NULL) {
		return;
	}

	int length = 0;
	char *ptr = stringPtr;

	while (*ptr)
	{
		length += AAFontWidths[(uint8_t)*ptr++];
	}

	length = MUL_FIXED(HUDScaleFactor, length);

	int x = centreX-length/2;

	VertexTag quadVertices[4];

	quadVertices[0].Y = y - MUL_FIXED(HUDScaleFactor, 1);
	quadVertices[1].Y = y - MUL_FIXED(HUDScaleFactor, 1);
	quadVertices[2].Y = y + MUL_FIXED(HUDScaleFactor, HUD_FONT_HEIGHT + 1);
	quadVertices[3].Y = y + MUL_FIXED(HUDScaleFactor, HUD_FONT_HEIGHT + 1);

	while (*stringPtr)
	{
		char c = *stringPtr++;
		{
			int topLeftU = 1+((c-32)&15)*16;
			int topLeftV = 1+((c-32)>>4)*16;

			// top left
			quadVertices[0].U = topLeftU - 1;
			quadVertices[0].V = topLeftV;// - 1;

			// top right
			quadVertices[1].U = topLeftU + HUD_FONT_WIDTH + 1;
			quadVertices[1].V = topLeftV;// - 1;

			// bottom right
			quadVertices[2].U = topLeftU + HUD_FONT_WIDTH + 1;
			quadVertices[2].V = topLeftV + HUD_FONT_HEIGHT + 1;

			// bottom left
			quadVertices[3].U = topLeftU - 1;
			quadVertices[3].V = topLeftV + HUD_FONT_HEIGHT + 1;

			quadVertices[0].X = x - MUL_FIXED(HUDScaleFactor, 1);
			quadVertices[3].X = x - MUL_FIXED(HUDScaleFactor, 1);
			quadVertices[1].X = x + MUL_FIXED(HUDScaleFactor, HUD_FONT_WIDTH + 1);
			quadVertices[2].X = x + MUL_FIXED(HUDScaleFactor, HUD_FONT_WIDTH + 1);

			D3D_HUDQuad_Output(AAFontImageNumber, quadVertices, colour, FILTERING_BILINEAR_ON);
		}
		x += MUL_FIXED(HUDScaleFactor, AAFontWidths[(unsigned char)c]);
	}
}

// RenderString: D3D_RenderHUDString by another name.
extern void RenderString(char *stringPtr, int x, int y, int colour)
{
	D3D_RenderHUDString(stringPtr, x, y, colour);
}

// RenderStringCentred: a line of text centred on centreX, by the widths of its letters.
extern void RenderStringCentred(char *stringPtr, int centreX, int y, int colour)
{
	int length = 0;
	char *ptr = stringPtr;

	while (*ptr)
	{
		length += AAFontWidths[(uint8_t)*ptr++];
	}

	D3D_RenderHUDString(stringPtr, centreX-length/2, y, colour);
}

// RenderStringVertically: a line of text written upwards from bottomY, centred on centreX.
extern void RenderStringVertically(char *stringPtr, int centreX, int bottomY, int colour)
{
	VertexTag quadVertices[4];
	int y = bottomY;

	quadVertices[0].X = centreX - (HUD_FONT_HEIGHT/2) - 1;
	quadVertices[1].X = quadVertices[0].X;
	quadVertices[2].X = quadVertices[0].X+2+HUD_FONT_HEIGHT*1;
	quadVertices[3].X = quadVertices[2].X;

	int width = (centreX - (HUD_FONT_HEIGHT/2) - 1) + 2+HUD_FONT_HEIGHT*1;

	while (*stringPtr)
	{
		char c = *stringPtr++;
		{
			int topLeftU = 1+((c-32)&15)*16;
			int topLeftV = 1+((c-32)>>4)*16;

			// top left
			quadVertices[0].U = topLeftU - 1;
			quadVertices[0].V = topLeftV - 1;

			// top right
			quadVertices[1].U = topLeftU + HUD_FONT_WIDTH;
			quadVertices[1].V = topLeftV - 1;

			// bottom right
			quadVertices[2].U = topLeftU + HUD_FONT_WIDTH;
			quadVertices[2].V = topLeftV + HUD_FONT_HEIGHT + 1;

			// bottom left
			quadVertices[3].U = topLeftU - 1;
			quadVertices[3].V = topLeftV + HUD_FONT_HEIGHT + 1;

			quadVertices[0].Y = y;
			quadVertices[1].Y = y - HUD_FONT_WIDTH*1 -1;
			quadVertices[2].Y = y - HUD_FONT_WIDTH*1 -1;
			quadVertices[3].Y = y;

			int height = y - (y - HUD_FONT_WIDTH*1 -1);

			D3D_HUDQuad_Output(AAFontImageNumber, quadVertices, colour, FILTERING_BILINEAR_OFF);

		}
		y -= AAFontWidths[(unsigned char)c];
	}
}


// ---- toy-shadows ------------------------------------------------------------------------------------------------
// Stencil shadow volumes between lights and the level. The polygons of every module drawn this frame go in one list. Then, for
// each of the frame's chosen lights, each polygon in that light's reach gets a closed prism running away from the light to
// the end of its range. The stencil counts which pixels are inside a prism, and those pixels are darkened.
// Each prism is closed, so z-fail counts come out right with no edge data, and neighbours' shared sides cancel out.

// What the shadows show. J steps through these while playing, so they can be compared live. view_switches.h says how this goes with LIGHTING and SHADOWS.
enum ToyShadowsView
{
	kToyViewOff,
	kToyViewFinal,      // the real thing
	kToyViewEdges,      // each light's volumes as lines, in that light's colour
	kToyViewPolygons,   // each light's shadowed pixels filled in that light's colour, blended so overlaps show
	kViewRedVolumes,    // every light's shadowed pixels filled in red, and every volume drawn over them as red lines
	kToyViewMask,       // just what final multiplies the picture by: white is untouched, black is the full depth of shadow
	kViewNormals,       // which way each pixel faces, from the surface pictures
	kToyViewCount
};

// kToyViewNames: each shadow view's name on the screen and in the log.
static char const * const kToyViewNames[kToyViewCount] = { "OFF", "FINAL", "EDGES", "POLYGONS", "RED VOLUMES", "MASK", "NORMALS" };

// The colour each place on the list of lights is drawn in, in the views that show one light's shadows from another's.
static DWORD const kToyLightColours[] =
{
	0xFF0000, 0x00FF00, 0x0060FF, 0xFFFF00, 0xFF00FF, 0x00FFFF, 0xFF8000, 0xFFFFFF,
	0xFF0080, 0x80FF00, 0x00FF80, 0x8080FF, 0xFF6060, 0x60FF60, 0x6060FF, 0xFFFF80,
	0xFF80FF, 0x80FFFF, 0xC04000, 0x808080, 0x800040, 0x408000, 0x008040, 0x404080,
	0xA00000, 0x00A000, 0x0000C0, 0xA0A000, 0xA000A0, 0x00A0A0, 0xFFC080, 0xC080FF,
};

// If either of these fails, the build stops here, so a limit can't be raised past what depends on it.
static_assert(sizeof(kToyLightColours) / sizeof(kToyLightColours[0]) == kToyMostLights, "every place on the list of lights needs a colour");
static_assert(kToyMostLights <= kShadowVolumeMostLights, "the store of kept prisms needs room for every light on the list");

extern void NewOnScreenMessage(char *messagePtr);   // puts a line of text on the screen for a moment

// ToyShadowsMode: which shadow view is shown, FINAL (the real picture) as built.
int ToyShadowsMode = kToyViewFinal;
int LightingNow = kLightingGouraud;   // ViewSettings_Load sets these two from the settings file, before the first frame
// Whether anything casts a shadow. With this at 0, no polygons are collected for casting and no prisms are built or drawn, kept ones included. The mask stays at nothing
// blocked, so each light reaches everything in its range. The surface pictures, the chosen lights and the dimming of the world all go on as they do with it at 1.
int ShadowVolumesOn = 0;
int ShadowAmbientOn = 0;       // SHADOWAMBIENT, -shadowambient: whether the map's lights with no corona can cast shadows. See light_choice.h
LightChoiceSamples lightChoiceSamples;  // what's on screen, for choosing the lights that show the most
int ShadowLightsByNearest = 0;  // -shadownearest: chooses lights by distance, as the game used to, so the two can be compared on one build
int ToyShadowsMaxLights = kToyMostSteadyLights;  // -shadowlights=N, 1 to 20: how many steady lights
int ToyShadowsMaxBrief = kToyMostBriefLights;    // -shadowbrief=N, 0 to 12: how many brief lights on top of those, such as muzzle flashes and explosions
int ShadowsPretendNoFloatBlend = 0;              // -shadownofloatblend: what the game does on a card that can't add to a float picture, on any card, so it can be tried
int ToyShadowsDarkness = 85;  // -shadowdark=N, 0 to 99: how much of a pixel goes when no light reaches it. What's left is the glow
int ToyShadowsFlareReach = 100; // -shadowflarereach=N, 50 to 400: how far a flare's light goes, in percent of the game's 10 metres
int ToyShadowsFlareCap = 150;  // -shadowflare=N, 10 to 800: the brightest a flare's light gets, in percent. See ToyShadows_ChooseLights
int ToyShadowsLightsByPixel = 0;   // set each frame, for the next one: chosen live lights leave the game's lighting, and are added per pixel here
int ToyShadowsWorld = 70;     // -shadowworld=N, 10 to 100: how bright the whole world is, in percent, so that lit places stand out
int ToyShadowsSoft = 12;      // -shadowsoft=N, 0 to 32: how wide the soft edge of a shadow is, in pixels, up close. 0 is hard
int ToyShadowsModelGap = 60;  // -shadowmodelgap=N, 8 to 200: the furthest behind a model's polygon its shadow starts
int ShadowsDepthGap = 0;      // -shadowdepthgap: a shadow also starts further behind its polygon as depth gets coarser. Only on prisms made each frame in the view's numbers: not kept prisms, and not the walls -staticscene walks. The tag says PART if some can be those
float ShadowSurfaceBias = -0.000001f;   // -shadowbiassteps=N: how much nearer the surface pictures draw, in the depth buffer's own numbers
int ShadowBiasSteps = 0;      // what -shadowbiassteps asked for, for the tag, or 0
int ShadowsEvenGap = 0;       // -shadowevengap: a shadow starts the same distance behind every part of its polygon. See shadow_gap.h
// Whether every prism is worked out every frame, as if nothing could be kept. This is the default for now, because shadows flickered with
// kept prisms and not without them. -keptprismson turns them back on for testing. It doesn't change the aim, which is that a still light keeps its
// volumes: this goes back once a fix is proven and seen in the game.
int KeptPrismsOff = 1;
int ToyShadowsTest = 0;       // -shadowtest: a small box round each light, so everything in its range must go dark
int ToyShadowsPositions = 4;   // -shadowpositions=N, 1, 4 or 8: how many places a light is treated as shining from. 1 is a point of light, with no penumbra
int ToyShadowsNearLights = 2;  // -shadownearlights=N, 0 to 12: how many lights besides flares get those positions, nearest first
int ToyShadowsLampSize = 300;  // -shadowlampsize=N, 0 to 2000: how wide a lamp or other light is, in the game's units. The levels don't say
int ToyShadowsFlareSize = 200; // -shadowflaresize=N, 0 to 2000: how wide a flare's light is
int ToyShadowsCasters = 7;    // -shadowcasters=N, 0 to 7: what may cast and take shadows. Add up 1 for the level, 2 for objects and 4 for models, so that one run can compare what each costs
int ToyShadowsInMirror = 0;   // set by kzsort.cpp while a body part is drawn a second time, as its reflection in a mirror

// ToyVec: a point or a way, three floating-point numbers.
struct ToyVec
{
	float x, y, z;
};

// A polygon's flat surface, which is all the prism builder asks of it: which way it faces, and which side of it a place is on. Working that
// out takes a square root, and there can be thousands of polygons, several lights and several positions for each light. So no light ever
// works it out. A level's polygon keeps its surface in its shape, made once at load, and that's in the world's numbers. Anything else works it
// out from its corners once a frame, when it's collected, and that's in the numbers of the light list. Every light reads the answer.
// It's never the normal the level file stores for a polygon. A prism's inside and outside are decided by the order of the corners, and on
// 1,688 stock polygons that normal points the other way from that order, mostly on models.
struct ToyFlatSurface
{
	float nx, ny, nz;   // an arrow straight through the surface, 1 long. All zero means the polygon has no area, and casts nothing
	float distance;     // how far the surface is from the middle of its numbers, along that arrow. See ToyDistanceFrom
	float halfSize;     // half the longer of its first two sides, which says how big the polygon is. Only a model's is kept
	bool inWorld;       // true if these are the world's numbers, and false if they're the light list's
	bool keepsStartGap; // true if its shadow starts at the ordinary distance even with its front turned from the light. See ToyAddPrism
};

// How far a place is from a flat surface, and the sign says which side it's on. The place has to be in the surface's own numbers.
static inline float ToyDistanceFrom(const ToyFlatSurface &surface, const float *place)
{
	return surface.nx * place[0] + surface.ny * place[1] + surface.nz * place[2] - surface.distance;
}

// Is a place on the back of a polygon? distance is what ToyDistanceFrom gave for it. A polygon's arrow points out of its back, and
// surface_normals.cpp says why. The mirror cheat turns the picture over once more, so the corners on the list stop being a mirror image of the
// shape, and an arrow worked out from them points out of the front instead. Stored arrows aren't used under that cheat (ToyStoredPlanes).
static inline bool IsBehindPolygon(float distance)
{
	return MIRROR_CHEATMODE ? distance < 0.0f : distance > 0.0f;
}

// kToyMostPolyPoints: the most corners a caster may have.
static const int   kToyMostPolyPoints  = 16;
// kToyMaxCasters: the most polygons on the caster list in a frame.
static const int   kToyMaxCasters      = 60000;
// kToyMaxCasterPoints: the most of their corners.
static const int   kToyMaxCasterPoints = 240000;
// kToyMaxVerts: the most corners of one light's prisms.
static const int   kToyMaxVerts        = 1200000;
static const float kToyStartGap        = 8.0f;      // start just behind the polygon, or surfaces shadow themselves in speckles
static const float kToyWidestGap       = 200.0f;    // the most that gap can stretch to, at a very low angle
// How far past a polygon its shadow starts when the polygon's front is turned from the light. It can be this small because nothing on that
// polygon is lit by that light, so there's nothing there to shadow. It can't be less: the game cuts a corner down to whole numbers, which can
// move it by up to 1.73, and the start still has to be past the surface after that.
static const float kUnlitStartGap      = 2.0f;

// How many of the depth buffer's steps a shadow's start stands behind its polygon, with -shadowdepthgap. The depth buffer holds one over the distance, so
// it gets coarser with the square of how far away something is: one step is 0.09 units at 10 metres, 3.4 at 60 and 9.3 at 100. Past about 40 metres, 8
// units is only a few steps, and a surface and the start of its own shadow can come out at the same depth, and swap as the camera moves. 4 steps stays
// under about half a pixel on screen at 100 metres, so it shouldn't change how anything looks.
static const float kDepthStepsBehind   = 4.0f;

// The size of one step of a 24-bit depth buffer, at this far from the camera.
static float DepthStepAt(float z)
{
	return z * z / (-d3d.matProjection._43 * 16777216.0f);
}
static const float kToyMostReach       = 400000.0f; // how far a corner can be thrown, also well inside the far plane
static const float kToyFlareTouching   = 40.0f;     // a flare this close to a polygon's flat surface is lying on it
static const float kToyCloakedShadow   = 0.25f;     // how strong a cloaked Predator's shadow is, against an ordinary one
static const float kToySoftStaysWideTo = 6000.0f;   // how far away a shadow's soft edge stays at its full width, before it narrows
static const float kToyFullDarkness    = 0.44f;     // a pixel every chosen light fails to reach loses this much of its brightness

// toyCasterPoints: the casters' corners, each caster's from toyCasterStart for toyCasterCount, and its flat surface in
// toyCasterSurface.
static ToyVec toyCasterPoints[kToyMaxCasterPoints];
static int toyCasterStart[kToyMaxCasters];   // where each caster's corners start
static int toyCasterCount[kToyMaxCasters];   // how many it has
static ToyFlatSurface toyCasterSurface[kToyMaxCasters];   // its flat surface
static float toyCameraInWorld[3];   // where the camera is, in the world's numbers
static const float kCameraOnTheList[3] = { 0.0f, 0.0f, 0.0f };   // and in the light list's numbers it's always here
// For a capture: which light's prisms are being built now, or -1, and what each light has cost this frame, added up over its passes.
static int captureLightBeingBuilt = -1;
static int captureCornersSent[kToyMostLights];   // the corners each light sent to the card
static int captureCornersKept[kToyMostLights];   // and those it took from the store
static int keptGroupsMadeThisFrame = 0;   // how many kept groups were made this frame

int ShadowFlickerOn = 0;    // -shadowflicker: see shadow_debug.cpp
int DevMode = 0;            // -dev: the developer tools. Without it the tag doesn't show, and J, F7, F8 and the shoot tool's keys do nothing
int ShadowStatusOn = 0;     // the tag on the top right of the screen: off until F7 shows it, or -dev -statuson starts with it on

static int keptCornersThisPass = 0;          // how many corners of kept prisms the pass being drawn uses
static bool prismsForPictures = false;   // true if this frame draws the surface pictures, and false if it takes the flat shadows
static bool casterDrawnOneSided[kToyMaxCasters];  // only on a report frame: true for a polygon the game draws and hides the back of. See CheckNoPolygonSeenFromBehind

// All the polygons of one still shape, whose prisms can be kept between frames. They sit together on the caster list.
struct KeptGroup
{
	const void *shape;      // only handed back to kshape.cpp, which knows what it is
	unsigned int listNumber;
	int place[3];           // where the shape is, in the world
	int firstCaster;
	int casters;
	bool whole;             // false if some of its polygons didn't fit on the caster list this frame, so its prisms can't be made
	bool walked;            // true if none of its polygons are on the caster list, because the game drew it from the fixed buffer. Its prisms come from the shape
	int numPolygons;        // only a walked group: how many its shape has
	float ball[4];          // only a walked group: a ball round it, in the world's numbers
};

// kMostKeptGroups: the most groups in a frame.
static const int kMostKeptGroups = 4096;
static KeptGroup keptGroups[kMostKeptGroups];   // this frame's groups
static int numKeptGroups = 0;   // how many
static int walkedGroups[kMostKeptGroups];   // which of keptGroups are walked
static int numWalkedGroups = 0;   // how many of those are walked
static KeptCorner worldPrisms[kToyMaxVerts];   // this frame's prisms for a walked group that isn't kept, in the world's numbers, for one light
static bool prismsAsKeptCorners = false;   // true while prisms are being made for the card with their corners to be cut: see ToyAddPrism
static int numWorldCorners = 0;   // how many corners worldPrisms holds
static int worldCornersSinceReport = 0;    // how many of those there have been, added up, for the log
static int casterGroup[kToyMaxCasters];     // which of keptGroups a polygon is in, or -1
static int casterPolygon[kToyMaxCasters];   // its place in its shape
static const void *casterShape[kToyMaxCasters];   // its shape, only for -shadowshoot, and only ever compared
static CasterSource casterSource[kToyMaxCasters];   // only filled in on a report frame, for a polygon that's drawn
static int toyCasterKind[kToyMaxCasters];  // one of ToyCasterKind, which says what this polygon may do
static void const *toyCasterOwner[kToyMaxCasters];  // what the polygon belongs to, or nothing for the level. Only compared, never read through
static int toyCasterModule[kToyMaxCasters];  // for a cast-only polygon, which of toyUnseenModules it belongs to
static int toyNumCasters = 0;   // how many casters are on the list
static int toyNumCasterPoints = 0;   // how many of their corners
static int toyCastersLeftOut = 0;   // how many did not fit

// What each kind of polygon cost this frame, for the log
static int toyPolygonsOfKind[kToyCasterKinds];
static int toyVertsOfKind[kToyCasterKinds];   // and their corners
static void const *toyLastModel = 0;  // only ever compared, never read through, so it can't go stale in a harmful way
static int toyThisModelPolygons = 0;   // the polygons of the model being counted
static int toyNumModels = 0;   // how many models this frame
static int toyLargestModel = 0;   // the most polygons one had

// kToyVertsPerDraw: the most corners one draw of the prisms sends; toyChunk holds them.
static const int kToyVertsPerDraw = 60000 * 3;
static D3DLVERTEX toyChunk[kToyVertsPerDraw];   // one draw's corners

// toyVerts: one light's prisms' corners, toyNumVerts of them.
static ToyVec toyVerts[kToyMaxVerts];
static bool prismCornersInWorld = false;   // true while prisms are being made from corners in the world's numbers, which have no distance from the camera
static float toyVertEnds[kToyMaxVerts];   // each of those corners' KeptCorner end. Only a prism made for the card reads it
static int toyNumVerts = 0;   // how many
static int toyPrismsLeftOut = 0;   // prisms that did not fit
static double toyStretchTotal = 0.0;   // how far corners were thrown past their polygon, for the log
static int toyStretchCorners = 0;   // how many corners that total is over

int ToyShadows_ChosenLights(float *lights, const void **owners);   // kshape.cpp: this frame's lights and what carries each
const char *ToyShadows_RoomName();   // kshape.cpp: the player's room, for the log
void ToyShadows_WorldAxes(float *axes);   // kshape.cpp: the world's three ways in the light list's numbers
void ToyShadows_ViewMatrix(float *matrix);   // kshape.cpp: the view the lights were chosen with
int ToyShadows_CornersInWorld(const void *shapePointer, int polygonNumber, const int *place, float *corners, int mostCorners);   // a polygon's corners in the world's numbers (below)
int ToyShadows_PolygonInWorld(const void *shapePointer, int polygonNumber, const int *place, float *corners, int mostCorners, float *plane, bool *twoSided);   // the same with its plane (below)
void ToyShadows_CameraPlace(float *place);   // kshape.cpp: where the camera was
int ToyShadows_CollectOutOfView(const float *lights, int numLights, const float *axes, int *polygonsLeftOut);   // kshape.cpp: the walls out of view that can cast
void ToyShadows_NextCollectingFrame();   // kshape.cpp: a new collecting frame

// Walls out of view arrive a module at a time, each with a ball round it. There can be thousands of their polygons and up to 26
// stencil passes a frame, so a pass asks the ball once, and if that module's shadow can't show, it skips every polygon in it.
static const int kToyMostUnseenModules = 4096;
static ShadowReachBall toyUnseenModules[kToyMostUnseenModules];   // this frame's modules out of view
static int toyNumUnseenModules = 0;   // how many

// Starts a new module of walls out of view. The cast-only polygons added after this belong to it. ball is in the same numbers as the
// polygons. Gives back false if there's no room for another module, and then its polygons should be left out.
bool ToyShadows_StartUnseenModule(const ShadowReachBall &ball)
{
	if (toyNumUnseenModules == kToyMostUnseenModules)
	{
		return false;
	}

	toyUnseenModules[toyNumUnseenModules++] = ball;
	return true;
}

// Where a shadow can show this frame: see shadow_reach.cpp.
static ShadowReachView shadowReachView;

// A box round each thing drawn this frame, in the same numbers as the polygons. The first holds the camera, which is at 0 0 0, so that whatever's
// right in front of it counts as drawn. Past the limit, the last box simply grows, which can only let in too many. A model is many parts with one
// owner, and they share a box, so that this stays a list of rooms and objects.
static const int kMostDrawnBoxes = 256;
static ShadowReachBox drawnBoxes[kMostDrawnBoxes];   // this frame's boxes
static int numDrawnBoxes = 0;   // how many
static void const *drawnBoxOwner = 0;   // what the last box belongs to

// How far a box stands out from what's in it. A few things are drawn without being on the list: a sprite, or a spear stuck in a wall. They sit
// among things that are on it, so this is enough to take them in.
static const float kDrawnBoxMargin = 500.0f;

// StartDrawnBoxes: the list of boxes with only the camera's.
static void StartDrawnBoxes()
{
	numDrawnBoxes = 1;
	drawnBoxOwner = 0;

	for (int axis = 0; axis < 3; axis++)
	{
		drawnBoxes[0].smallest[axis] = 0.0f;
		drawnBoxes[0].largest[axis] = 0.0f;
	}
}

// The polygons added after this belong to a new thing on the list of what's drawn. owner is what it belongs to, or nothing for a piece of the level.
void ShadowReach_StartDrawnThing(const void *owner)
{
	if (numDrawnBoxes == 0)
	{
		StartDrawnBoxes();
	}

	if ((owner && owner == drawnBoxOwner) || numDrawnBoxes == kMostDrawnBoxes)
	{
		return;
	}

	ShadowReachBox &box = drawnBoxes[numDrawnBoxes++];

	drawnBoxOwner = owner;

	// inside out, so that the first corner sets it
	for (int axis = 0; axis < 3; axis++)
	{
		box.smallest[axis] = 1.0e30f;
		box.largest[axis] = -1.0e30f;
	}
}

// MakeShadowReachView: each box widened by kDrawnBoxMargin, then the frame's reach view made from them and the camera.
static void MakeShadowReachView()
{
	if (numDrawnBoxes == 0)
	{
		StartDrawnBoxes();
	}

	for (int i = 0; i < numDrawnBoxes; i++)
	{
		for (int axis = 0; axis < 3; axis++)
		{
			drawnBoxes[i].smallest[axis] -= kDrawnBoxMargin;
			drawnBoxes[i].largest[axis] += kDrawnBoxMargin;
		}
	}

	ShadowReach_StartView(&shadowReachView);
	ShadowReach_AddCameraView(&shadowReachView, d3d.matProjection._11, d3d.matProjection._22);
}

// What the shadow reach test did this frame, for the log.
static int polygonsReachKept = 0;
static int polygonsReachLeftOut = 0;   // and left out

// What leaving out polygons beyond a light's range saved this frame, added up over every pass. Prisms taken from the store aren't counted, because
// they were never built: with kept prisms off, as they are by default, these cover the whole frame.
static int prismsOutOfRange = 0;
static int vertsOutOfRange = 0;   // and their corners

// -shadowreport: the full report, with a count of pixels from the card and a reading of its pictures on every report frame. Each of those makes the
// game wait for the card, so a report frame then takes many times as long, and it shows as a hitch every few seconds. It's off unless asked for.
int ShadowsFullReport = 0;

// pts holds count points, at least three. Gives back twice the area of the polygon. Its way round comes from all its triangles, because its first three
// corners can be almost in a line, and then their triangle can point anywhere: see polygon_facing.h, which is the same sum for shapes.
static float ToyWorkOutSurface(const ToyVec *pts, int count, ToyFlatSurface &surface)
{
	float const ax = pts[1].x - pts[0].x, ay = pts[1].y - pts[0].y, az = pts[1].z - pts[0].z;
	float const bx = pts[2].x - pts[0].x, by = pts[2].y - pts[0].y, bz = pts[2].z - pts[0].z;
	float nx = 0.0f, ny = 0.0f, nz = 0.0f;

	for (int i = 1; i < count - 1; i++)
	{
		float const ux = pts[i].x - pts[0].x, uy = pts[i].y - pts[0].y, uz = pts[i].z - pts[0].z;
		float const vx = pts[i + 1].x - pts[0].x, vy = pts[i + 1].y - pts[0].y, vz = pts[i + 1].z - pts[0].z;

		nx += uy * vz - uz * vy;
		ny += uz * vx - ux * vz;
		nz += ux * vy - uy * vx;
	}

	float const length = sqrtf(nx * nx + ny * ny + nz * nz);

	float const sideA = ax * ax + ay * ay + az * az;
	float const sideB = bx * bx + by * by + bz * bz;
	surface.halfSize = sqrtf(sideA > sideB ? sideA : sideB) * 0.5f;
	surface.inWorld = false;
	surface.keepsStartGap = false;

	if (length < 0.001f)
	{
		surface.nx = 0.0f;
		surface.ny = 0.0f;
		surface.nz = 0.0f;
		surface.distance = 0.0f;
		return length;
	}

	surface.nx = nx / length;
	surface.ny = ny / length;
	surface.nz = nz / length;
	surface.distance = surface.nx * pts[0].x + surface.ny * pts[0].y + surface.nz * pts[0].z;

	return length;
}

// pts holds count points, x y z, in the same space mainVertex uses (view space with y turned over)
// kind is one of ToyCasterKind. owner is what the polygon belongs to, or nothing for the level.
void ToyShadows_AddCaster(const float *pts, int count, int kind, const void *owner, const CasterFacts &facts)
{
	if (count < 3 || count > kToyMostPolyPoints || kind < 0 || kind >= kToyCasterKinds)
	{
		return;
	}

	// this comes ahead of the limits: something left off the list is still on screen, and a shadow can still land on it
	if (kind != kToyCasterCastOnly && numDrawnBoxes > 0)
	{
		ShadowReachBox &box = drawnBoxes[numDrawnBoxes - 1];

		for (int i = 0; i < count * 3; i++)
		{
			int const axis = i % 3;

			if (pts[i] < box.smallest[axis])
			{
				box.smallest[axis] = pts[i];
			}

			if (pts[i] > box.largest[axis])
			{
				box.largest[axis] = pts[i];
			}
		}
	}

	if (toyNumCasters == kToyMaxCasters || toyNumCasterPoints + count > kToyMaxCasterPoints)
	{
		toyCastersLeftOut++;

		if (facts.keptGroup >= 0)
		{
			keptGroups[facts.keptGroup].whole = false;
		}

		return;
	}

	// What's only there to cast isn't on screen. This comes after the limit above, so that the time this takes has a limit too.
	if (kind != kToyCasterCastOnly)
	{
		LightChoice_AddPolygon(&lightChoiceSamples, pts, count, d3d.matProjection._11, d3d.matProjection._22);
	}

	int const firstPoint = toyNumCasterPoints;

	casterGroup[toyNumCasters] = facts.keptGroup;
	casterPolygon[toyNumCasters] = facts.polygonNumber;
	casterShape[toyNumCasters] = facts.shape;

	if (facts.drawn && facts.source)
	{
		casterSource[toyNumCasters] = *facts.source;
	}

	if (facts.keptGroup >= 0)
	{
		keptGroups[facts.keptGroup].casters++;
	}

	toyCasterStart[toyNumCasters] = toyNumCasterPoints;
	toyCasterCount[toyNumCasters] = count;
	toyCasterKind[toyNumCasters] = kind;
	toyCasterOwner[toyNumCasters] = owner;
	toyCasterModule[toyNumCasters] = toyNumUnseenModules - 1;
	toyPolygonsOfKind[kind]++;

	for (int i = 0; i < count; i++)
	{
		toyCasterPoints[toyNumCasterPoints].x = pts[i * 3 + 0];
		toyCasterPoints[toyNumCasterPoints].y = pts[i * 3 + 1];
		toyCasterPoints[toyNumCasterPoints].z = pts[i * 3 + 2];
		toyNumCasterPoints++;
	}

	ToyFlatSurface &surface = toyCasterSurface[toyNumCasters];

	// a model needs its polygons' sizes, which aren't stored
	if (facts.storedPlane && kind != kToyCasterModel)
	{
		surface.nx = facts.storedPlane[0];
		surface.ny = facts.storedPlane[1];
		surface.nz = facts.storedPlane[2];
		surface.distance = facts.storedPlane[3];
		surface.halfSize = 0.0f;
		surface.inWorld = true;
	}
	else
	{
		ToyWorkOutSurface(&toyCasterPoints[firstPoint], count, surface);
	}

	// A polygon with two sides can be seen on either, so its shadow can't count on the side away from the light being unlit. A cloaked
	// Predator isn't in the surface pictures at all, so it has no surface for the small gap to be about.
	surface.keepsStartGap = facts.twoSided || kind == kToyCasterCloaked;

	casterDrawnOneSided[toyNumCasters] = facts.drawn && !facts.twoSided && (kind == kToyCasterLevel || kind == kToyCasterObject);

	toyNumCasters++;
}

// Starts a group of polygons whose prisms can be kept, and gives back its number, or -1 if there's no room for another. place is x y z.
int ShadowGroup_Start(const void *shape, unsigned int listNumber, const int *place)
{
	if (numKeptGroups == kMostKeptGroups)
	{
		return -1;
	}

	KeptGroup &group = keptGroups[numKeptGroups];

	group.shape = shape;
	group.listNumber = listNumber;
	memcpy(group.place, place, sizeof(group.place));
	group.firstCaster = toyNumCasters;
	group.casters = 0;
	group.whole = true;
	group.walked = false;

	return numKeptGroups++;
}

// A module the game drew from the fixed buffer this frame. It went through no pipeline, so it has no corners on the list, and this is all that's known about
// it. ballInWorld is four numbers. The ball also stands in for its corners in the box round what's drawn: a box that's too big only costs a little time.
void ShadowGroup_StartWalked(const void *shape, unsigned int listNumber, const int *place, int numPolygons, const float *ballInWorld, const ShadowReachBall &ballOnTheList)
{
	ShadowReach_StartDrawnThing(0);

	if (numDrawnBoxes > 0)
	{
		ShadowReachBox &box = drawnBoxes[numDrawnBoxes - 1];
		float const middle[3] = { ballOnTheList.x, ballOnTheList.y, ballOnTheList.z };

		for (int axis = 0; axis < 3; axis++)
		{
			float const lowest = middle[axis] - ballOnTheList.radius, highest = middle[axis] + ballOnTheList.radius;

			box.smallest[axis] = (lowest < box.smallest[axis]) ? lowest : box.smallest[axis];
			box.largest[axis] = (highest > box.largest[axis]) ? highest : box.largest[axis];
		}
	}

	int const number = ShadowGroup_Start(shape, listNumber, place);

	if (number >= 0)
	{
		keptGroups[number].walked = true;
		keptGroups[number].numPolygons = numPolygons;
		memcpy(keptGroups[number].ball, ballInWorld, sizeof(keptGroups[number].ball));
		walkedGroups[numWalkedGroups++] = number;
	}
}

// Is the frame being collected now one that ToyShadows_Draw will report on? It counts a frame when it draws, and that comes after collecting.
bool ShadowReportIsDue()
{
	return ((toyFrame + 1) % kFramesBetweenReports) == 0;
}

// The proof that a stored plane and the polygon's corners agree, on a report frame. The corners on the list are a mirror image of the shape,
// and the stored arrow was made to allow for that, so turning it to match the camera has to give the same arrow the corners give. Only the
// sign matters, so that's what's counted. A polygon can disagree without anything being wrong: the game rounds its corners to whole numbers,
// and a thin enough sliver can come out flipped or with no area at all, which is why the largest area is on the line.
static void ToyCheckStoredPlanes(const float *axes)
{
	int compared = 0, opposite = 0, oneHasNoArea = 0;
	float largest = 0.0f;

	for (int caster = 0; caster < toyNumCasters; caster++)
	{
		ToyFlatSurface const &stored = toyCasterSurface[caster];

		if (!stored.inWorld)
		{
			continue;
		}

		ToyFlatSurface corners;
		float const area = ToyWorkOutSurface(&toyCasterPoints[toyCasterStart[caster]], toyCasterCount[caster], corners) * 0.5f;

		float const x = stored.nx * axes[0] + stored.ny * axes[3] + stored.nz * axes[6];
		float const y = stored.nx * axes[1] + stored.ny * axes[4] + stored.nz * axes[7];
		float const z = stored.nx * axes[2] + stored.ny * axes[5] + stored.nz * axes[8];

		bool const storedHasArea = stored.nx != 0.0f || stored.ny != 0.0f || stored.nz != 0.0f;
		bool const cornersHaveArea = corners.nx != 0.0f || corners.ny != 0.0f || corners.nz != 0.0f;

		compared++;

		if (storedHasArea != cornersHaveArea)
		{
			oneHasNoArea++;
		}
		else if (storedHasArea && x * corners.nx + y * corners.ny + z * corners.nz <= 0.0f)
		{
			opposite++;
		}
		else
		{
			continue;
		}

		if (area > largest)
		{
			largest = area;
		}
	}

	char line[200] = { 0 };
	_snprintf(line, sizeof(line) - 1, "toy-shadows: frame %d: %d stored planes checked against their corners, %d point the other way, %d have no area on one side only, largest of those %.0f",
		toyFrame, compared, opposite, oneHasNoArea, largest);
	LogString(line);
}

// The proof behind the rule in ToyAddPrism that lets a shadow leave the camera out. That rule says nobody can see the back of a one-sided
// polygon, so its back never needs lighting, because the game hides it. So on a report frame this counts the polygons the game is drawing
// with the camera behind them. It should find next to none, and of two kinds. A polygon almost edge-on can land either side, because the
// game works in whole numbers, and "furthest" stays under a few units if that's all they are. And on 34 of the 715,116 one-sided polygons in
// the stock levels the normal stored in the file disagrees with the corner order. Those can be big, and the rule still can't take one's own
// surface into its shadow, because either way its shadow starts past the surface.
static void CheckNoPolygonSeenFromBehind()
{
	int checked[2] = { 0, 0 }, behind[2] = { 0, 0 };   // the first of each pair is for planes worked out, the second for stored planes
	float furthest = 0.0f, largest = 0.0f;
	int furthestCaster = -1;

	for (int caster = 0; caster < toyNumCasters; caster++)
	{
		if (!casterDrawnOneSided[caster])
		{
			continue;
		}

		ToyFlatSurface const &surface = toyCasterSurface[caster];
		int const which = surface.inWorld ? 1 : 0;
		float const cameraSide = ToyDistanceFrom(surface, surface.inWorld ? toyCameraInWorld : kCameraOnTheList);

		checked[which]++;

		if (!IsBehindPolygon(cameraSide))
		{
			continue;
		}

		behind[which]++;

		ToyFlatSurface corners;
		float const area = ToyWorkOutSurface(&toyCasterPoints[toyCasterStart[caster]], toyCasterCount[caster], corners) * 0.5f;

		if (area > largest)
		{
			largest = area;
		}

		if (fabsf(cameraSide) > furthest)
		{
			furthest = fabsf(cameraSide);
			furthestCaster = caster;
		}
	}

	char line[200] = { 0 };
	_snprintf(line, sizeof(line) - 1, "shadows: frame %d: camera behind a drawn polygon: %d of %d stored planes, %d of %d worked out, furthest %.1f, largest area %.0f",
		toyFrame, behind[1], checked[1], behind[0], checked[0], furthest, largest);
	LogString(line);

	if (furthestCaster >= 0)
	{
		CasterSource const &source = casterSource[furthestCaster];

		_snprintf(line, sizeof(line) - 1, "shadows: frame %d: furthest was polygon %d of shape %d at %d %d %d, behaviour %d, %s",
			toyFrame, casterPolygon[furthestCaster], source.shapeNumber, source.place[0], source.place[1], source.place[2], source.behaviour, source.why ? source.why : "");
		LogString(line);
	}
}

// Adds one body part to the log's count of how big each model is. All the parts of one model arrive together, so a new owner
// means a new model. model is only used to tell one owner from the next.
void ToyShadows_NoteModelPart(const void *model, int polygons)
{
	if (model != toyLastModel)
	{
		toyLastModel = model;
		toyThisModelPolygons = 0;
		toyNumModels++;
	}

	toyThisModelPolygons += polygons;

	if (toyThisModelPolygons > toyLargestModel)
	{
		toyLargestModel = toyThisModelPolygons;
	}
}

// A real light isn't a point, and that's what makes the edge of a shadow soft: a spot near the edge can see part of the light.
// So a light is drawn from several positions around its true place, each taking its part of the light. A spot blocked from all
// of them is full shadow. One blocked from some is the soft edge, the penumbra. Its width comes out right without being worked out:
// narrow where a shadow touches what casts it, wider further away, and wider for a bigger light.
//
// These are the corners of a cube, and the first four are every other corner, so 4 and 8 positions both balance around the true
// place, and neither lies flat: a flat ring would shrink to a line when seen from the side. They're directions in the world, so
// the shadows stay still while the camera turns.
static const float kToyPositions[8][3] =
{
	{  0.577f,  0.577f,  0.577f }, {  0.577f, -0.577f, -0.577f }, { -0.577f,  0.577f, -0.577f }, { -0.577f, -0.577f,  0.577f },
	{ -0.577f, -0.577f, -0.577f }, { -0.577f,  0.577f,  0.577f }, {  0.577f, -0.577f,  0.577f }, {  0.577f,  0.577f, -0.577f },
};

// What one light did on a report frame, so that the log shows what reached the screen and not only what the stencil marked. Marked
// isn't the same as darkened: a prism runs on past the light's range, and a pixel out there is marked and loses nothing.
struct ToyLightReport
{
	bool drawn;            // it got as far as its passes. A light whose whole range is off screen doesn't
	int polygonsInReach;   // added up over all its passes, like the prisms
	int prismsBuilt;       // only those worked out this frame. Kept ones don't come through here, so these two stay low once a light's prisms are kept
	int keptCorners;       // the corners drawn from the kept prisms instead
	float nearestCaster;   // how close any corner of a polygon that cast came to the light
	float maskRise;        // for a lamp, how much the mask's average went up. For a flare, the average of its own mask
	unsigned int stayedMarked;   // for a lamp, marked pixels no polygon painted, added up over its passes
};

// the light being counted, on a report frame. The rest of the time it's empty, and nothing is counted
static ToyLightReport *toyNoteLight = 0;

// ToyTri: one triangle of a prism onto toyVerts. Its callers make room first (ToyAddPrism counts what a prism needs; the light's box
// starts from an empty list).
static inline void ToyTri(const ToyVec &a, const ToyVec &b, const ToyVec &c)
{
	toyVerts[toyNumVerts++] = a;
	toyVerts[toyNumVerts++] = b;
	toyVerts[toyNumVerts++] = c;
}

// Says what ends the last three corners from ToyTri have: see KeptCorner.
static inline void NoteCornerEnds(float a, float b, float c)
{
	toyVertEnds[toyNumVerts - 3] = a;
	toyVertEnds[toyNumVerts - 2] = b;
	toyVertEnds[toyNumVerts - 1] = c;
}

// Is every point of this polygon out of the light's range? light holds x y z range.
static bool PolygonIsOutOfRange(const ToyVec *pts, int count, const float *light)
{
	float smallest[3] = { pts[0].x, pts[0].y, pts[0].z };
	float largest[3] = { pts[0].x, pts[0].y, pts[0].z };

	for (int i = 1; i < count; i++)
	{
		float const point[3] = { pts[i].x, pts[i].y, pts[i].z };

		for (int axis = 0; axis < 3; axis++)
		{
			smallest[axis] = (point[axis] < smallest[axis]) ? point[axis] : smallest[axis];
			largest[axis] = (point[axis] > largest[axis]) ? point[axis] : largest[axis];
		}
	}

	float distanceSquared = 0.0f;

	for (int axis = 0; axis < 3; axis++)
	{
		float const outside = (light[axis] < smallest[axis]) ? smallest[axis] - light[axis] : (light[axis] > largest[axis]) ? light[axis] - largest[axis] : 0.0f;

		distanceSquared += outside * outside;
	}

	return distanceSquared >= light[3] * light[3];
}

// surface is the polygon's flat surface. light holds x y z range, and pts and centre's first three numbers have to be in the same numbers as it.
// centre is where the light really is: the two differ while the prisms
// are built from one of the light's positions. model says this polygon is part of a model, such as an alien
static void ToyAddPrism(const ToyVec *pts, int count, const ToyFlatSurface &surface, const float *light, const float *centre, bool model)
{
	int const needed = ((count - 2) * 2 + count * 2) * 3;
	if (toyNumVerts + needed > kToyMaxVerts)
	{
		toyPrismsLeftOut++;
		return;
	}

	float const nx = surface.nx, ny = surface.ny, nz = surface.nz;

	// These places are held against the surface, and they have to be in its own numbers. That's the only difference between the two kinds.
	float const *lightPlace = surface.inWorld ? light + kToyLightWorld : light;
	float const *centrePlace = surface.inWorld ? centre + kToyLightWorld : centre;

	float const lx = light[0] - pts[0].x, ly = light[1] - pts[0].y, lz = light[2] - pts[0].z;
	float const facing = ToyDistanceFrom(surface, lightPlace);
	float const lightDistance = sqrtf(lx * lx + ly * ly + lz * lz);

	if ((nx == 0.0f && ny == 0.0f && nz == 0.0f) || lightDistance < 1.0f || facing == 0.0f)
	{
		return;
	}

	// A position can land behind a surface the light is really in front of: a flare lying on the floor, or a lamp just under a
	// ceiling. That surface would then block the position from the whole room, and part of the light would go, in the shape of
	// the floor. So a polygon whose flat surface lies between the light and the position doesn't cast for that position.
	float const centreFacing = ToyDistanceFrom(surface, centrePlace);

	if ((centreFacing < 0.0f) != (facing < 0.0f))
	{
		return;
	}

	// the polygon's flat surface is out of the light's reach
	float const planeDistance = fabsf(facing);
	if (planeDistance >= light[3])
	{
		return;
	}

	// A long flat surface can pass that test with the polygon itself nowhere near. A shadow only runs away from a light, so a polygon wholly beyond
	// the light's range can't block anything the light reaches, and it would only be more work for the card. A box round the polygon can't be
	// further away than the polygon is, so if the box is out of range, the polygon is too. This is measured from the light's true place, even
	// for a position: everything between a position and a lit spot is inside the range of the true place. It's only with the pictures that a spot
	// past the range loses nothing. The flat shadows on older cards have no fading, so they stay as they were.
	if (prismsForPictures && PolygonIsOutOfRange(pts, count, centre))
	{
		prismsOutOfRange++;
		vertsOutOfRange += needed;
		return;
	}

	if (toyNoteLight)
	{
		toyNoteLight->polygonsInReach++;
	}

	// A flare comes to rest touching a surface, so it can end up a hair behind it, and then the floor it's lying on would block
	// it from the whole room. So a polygon that close doesn't cast for that flare, or for any other live light, measured from where
	// the light really is. A light's eighth number is its kind: 0 is baked into the walls, and 1 and 2 are live, in the game's lighting or added per pixel.
	if (light[7] != 0.0f && fabsf(centreFacing) < kToyFlareTouching)
	{
		return;
	}

	// The far end is the polygon scaled up from the light, so it stays parallel to the polygon, one light range away from the
	// light. Moving each corner out to the range instead fails on a big wall: its corners can all lie beyond the range while
	// its middle is right by the light, and the prism comes out paper thin.
	float const scale = light[3] / planeDistance;

	// Rooms are shells seen from inside, so light from the next room hits the back of a wall. Polygons cast from both sides.
	// A polygon facing the other way is read backwards, so that every prism is built the same way round.
	bool const backwards = facing < 0.0f;

	// A model is many small polygons, about 110 units along an edge, so starting just behind each one lets every rib and buckle
	// cast a hard little shadow on the next, and the model speckles. So its shadow starts further back, and only something well
	// clear of the surface, like an arm across a chest, shadows it. Half the polygon's own size is the limit: a facehugger's
	// polygons are about 48, and with a fixed gap all of its shadow would start below the floor it sits on.
	float startGap = kToyStartGap;
	if (model)
	{
		startGap = ((float)ToyShadowsModelGap < surface.halfSize) ? (float)ToyShadowsModelGap : surface.halfSize;
		if (startGap < kToyStartGap)
		{
			startGap = kToyStartGap;
		}
	}
	else if (prismsForPictures && !surface.keepsStartGap && IsBehindPolygon(facing))
	{
		// The light is behind this polygon, and the game hides a polygon's back, so the only side anyone sees is the one the light can't
		// reach. With the pictures, lightShapes.fxh already gives that side nothing from this light, so it doesn't have to be inside its own
		// shadow to stay dark. All that's left is what's beyond it, like the floor at the foot of a wall, so the shadow starts as close as it can.
		startGap = kUnlitStartGap;
	}

	// the lower the light hits the surface, the further the start has to move to get behind it by the same amount
	float const angle = fabsf(facing) / lightDistance;
	float gap = startGap / (angle > 0.01f ? angle : 0.01f);
	if (gap > kToyWidestGap)
	{
		gap = kToyWidestGap;
	}

	// The flat shadows have no pictures to say which way a pixel faces, and the game adds a live light to every point in range, walls or no
	// walls, even a point turned away from it. So on those frames a surface we see from the side the light can't reach has to be in that
	// light's shadow, even with nothing else in the way, as when the light is behind it. Its prism starts just in front of it, towards the
	// light, and takes the surface in. These are the only prisms that depend on where the camera is, so a frame with the pictures can keep
	// its prisms however the camera moves.
	bool takeSurfaceIn = false;

	if (!prismsForPictures && !model)
	{
		// A model doesn't need this. lightShapes.fxh gives a surface turned away from a lamp or a flare nothing to lose, and
		// on a model all it would do is leave a thin dark strip along every edge of the lit part.
		float const cameraSide = ToyDistanceFrom(surface, surface.inWorld ? toyCameraInWorld : kCameraOnTheList);
		takeSurfaceIn = (cameraSide < 0.0f) != (facing < 0.0f);
	}

	if (takeSurfaceIn)
	{
		gap = -kToyStartGap;
	}

	ToyVec nearPts[kToyMostPolyPoints], farPts[kToyMostPolyPoints];
	float nearEnds[kToyMostPolyPoints], farEnds[kToyMostPolyPoints];

	// A kept corner's length changes a little from frame to frame with the cut, so its far end stands further clear of its near end.
	float const farEndClear = prismsAsKeptCorners ? 4.0f : 1.0f;

	for (int i = 0; i < count; i++)
	{
		ToyVec const &point = pts[backwards ? count - 1 - i : i];

		float dx = point.x - light[0];
		float dy = point.y - light[1];
		float dz = point.z - light[2];
		float const length = sqrtf(dx * dx + dy * dy + dz * dz);

		if (length < 1.0f)
		{
			return;
		}

		if (toyNoteLight && (toyNoteLight->nearestCaster == 0.0f || length < toyNoteLight->nearestCaster))
		{
			toyNoteLight->nearestCaster = length;
		}

		dx /= length;
		dy /= length;
		dz /= length;

		float start = gap;

		if (takeSurfaceIn)
		{
			// a light almost touching the polygon: the start stays on the light's far side of the corner
			if (length < kToyStartGap * 2.0f)
			{
				start = length * -0.5f;
			}
		}
		else if (ShadowsEvenGap)
		{
			start = ShadowGap_ForCorner(startGap, length, planeDistance, kShadowGapWidest);
		}

		// Far away, depth is too coarse to tell a surface from the start of its own shadow. This only ever moves a start further back, and only where
		// the steps are coarser than what's already there, so a shadow close to the camera stays exactly as it is.
		if (ShadowsDepthGap && !takeSurfaceIn && !prismCornersInWorld)
		{
			float const clearOfTheSteps = ShadowGap_ForCorner(kDepthStepsBehind * DepthStepAt(point.z), length, planeDistance, kShadowGapWidest);

			start = (clearOfTheSteps > start) ? clearOfTheSteps : start;
		}

		float reach = length * scale;
		if (reach > kToyMostReach)
		{
			reach = kToyMostReach;
		}
		if (reach < length + start + farEndClear)
		{
			reach = length + start + farEndClear;   // the far end must stay behind the near end, or the prism turns inside out
		}

		toyStretchTotal += reach - length;
		toyStretchCorners++;

		nearPts[i].x = point.x + dx * start;
		nearPts[i].y = point.y + dy * start;
		nearPts[i].z = point.z + dz * start;
		farPts[i].x  = light[0] + dx * reach;
		farPts[i].y  = light[1] + dy * reach;
		farPts[i].z  = light[2] + dz * reach;

		nearEnds[i] = start;
		farEnds[i] = -(kKeptCornerFarMark + reach);

		// a corner the shader will finish stays as the wall's own corner: see KeptCorner
		if (prismsAsKeptCorners)
		{
			nearPts[i] = point;
			farPts[i] = point;
		}
	}

	for (int i = 1; i < count - 1; i++)
	{
		ToyTri(nearPts[0], nearPts[i], nearPts[i + 1]);
		NoteCornerEnds(nearEnds[0], nearEnds[i], nearEnds[i + 1]);
		ToyTri(farPts[0], farPts[i + 1], farPts[i]);
		NoteCornerEnds(farEnds[0], farEnds[i + 1], farEnds[i]);
	}

	for (int i = 0; i < count; i++)
	{
		int const next = (i + 1) % count;
		ToyTri(nearPts[i], farPts[next], nearPts[next]);
		NoteCornerEnds(nearEnds[i], farEnds[next], nearEnds[next]);
		ToyTri(nearPts[i], farPts[i], farPts[next]);
		NoteCornerEnds(nearEnds[i], farEnds[i], farEnds[next]);
	}

	if (toyNoteLight)
	{
		toyNoteLight->prismsBuilt++;
	}
}

// the game's own vertex shader and declaration, so a prism lands exactly where the world's polygons do
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToySetVolumeProgram: the game's own shader, projection and declaration, with no pixel shader (see above).
static void ToySetVolumeProgram(LPDIRECT3DDEVICE9 device)
{
	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
	d3d.mainDecl->Set();
	device->SetPixelShader(NULL);
}
#endif   // USE_D3D9

// For Hudson's vision: what this frame's shadow pass did.
static HudsonVisionShadows visionShadows = { false, 0, 0, 0 };

// the prisms in toyVerts, then whatever this light has kept on the card, under the same stencil and depth settings
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyDrawVolumes: draws the prisms in toyVerts, kToyVertsPerDraw corners at a time, then this light's prisms kept on the card (see
// above); gives back the card's first failure, or S_OK.
static HRESULT ToyDrawVolumes(D3DCOLOR colour)
{
	HRESULT result = S_OK;

	// break=prisms: a run breaks the shadows on purpose, to see that Hudson's finding really fires
	if (HudsonBreaksPrisms)
	{
		return result;
	}

	visionShadows.corners += toyNumVerts;

	FrameTiming_Mark(kStageShading);
	FrameTiming_CountPrismCorners(toyNumVerts, 0);

	for (int start = 0; start < toyNumVerts; start += kToyVertsPerDraw)
	{
		int const verts = (toyNumVerts - start < kToyVertsPerDraw) ? toyNumVerts - start : kToyVertsPerDraw;

		for (int i = 0; i < verts; i++)
		{
			toyChunk[i].x = toyVerts[start + i].x;
			toyChunk[i].y = toyVerts[start + i].y;
			toyChunk[i].z = toyVerts[start + i].z;
			toyChunk[i].color = colour;
			toyChunk[i].specular = 0;
			toyChunk[i].u = 0.0f;
			toyChunk[i].v = 0.0f;
		}

		HRESULT const drawn = d3d.lpD3DDevice->DrawPrimitiveUP(D3DPT_TRIANGLELIST, verts / 3, toyChunk, sizeof(D3DLVERTEX));
		if (FAILED(drawn))
		{
			result = drawn;
		}
	}

	FrameTiming_Mark(kStagePrismsSent);

	if (ShadowVolumes_NumRuns() > 0 || numWorldCorners > 0)
	{
		HRESULT const kept = ShadowVolumesCard_Draw(d3d.lpD3DDevice, colour, worldPrisms, numWorldCorners);
		if (FAILED(kept))
		{
			result = kept;
		}

		ToySetVolumeProgram(d3d.lpD3DDevice);
		FrameTiming_CountPrismCorners(numWorldCorners, keptCornersThisPass);
		visionShadows.corners += numWorldCorners + keptCornersThisPass;
		FrameTiming_Mark(kStagePrismsKept);
	}

	return result;
}
#endif   // USE_D3D9

static int toyQueriesUnanswered = 0;   // a count that never came reads as 0, so the log has to say how many didn't

// What one frame did. The hr values stay S_OK unless a call failed.
struct ToyFrameReport
{
	int frame;
	int casters;
	int lights;
	int verts;
	HRESULT block, clear, back, front, quad;
	unsigned int pixels;
	float milliseconds;        // the time spent here on this one frame, which also waits for the card to answer its counts
	float frameMilliseconds;   // how long a frame took on average since the last report, which is the number to compare
	int passes;                // how many times a light marked its shadows. Each one is its own prisms, stencil and mask
	float screensOfTotal;      // how many screens' worth of pixels the lights asked of the light total
};

void ShadowLights_SayCounts(int frame, int passes, float screensOfTotal, float milliseconds, float frameMilliseconds);   // kshape.cpp: the counts of the lights, for the log
void ShadowLights_NoteFrame(int frame, int passes, float milliseconds);   // kshape.cpp: the frame's records, for the log

// ToyLogFrame: the shadow pass's report line for one frame, then the lights' counts (ShadowLights_SayCounts).
static void ToyLogFrame(const ToyFrameReport &report)
{
	char line[400];
	_snprintf(line, sizeof(line) - 1,
		"toy-shadows: frame %d, view %s: %d polygons (%d left out), %d lights, %d verts (%d prisms left out), state block %08x, clear %08x, back %08x, front %08x, quad %08x, %u pixels in shadow, %.1f ms here, %.1f ms a frame, %d early flushes, soft %d, %d counts unanswered",
		report.frame, kToyViewNames[ToyShadowsMode], report.casters, toyCastersLeftOut, report.lights, report.verts, toyPrismsLeftOut,
		(unsigned int)report.block, (unsigned int)report.clear, (unsigned int)report.back, (unsigned int)report.front,
		(unsigned int)report.quad, report.pixels, report.milliseconds, report.frameMilliseconds, toyEarlyFlushes, ToyShadowsSoft, toyQueriesUnanswered);
	toyEarlyFlushes = 0;
	line[sizeof(line) - 1] = 0;
	LogString(line);

	// THE WALLS OF A LIST DRAWN EARLY (added 2026-12-06 for the AvP port): said only when such a list was drawn since the last report. Its
	// label says on which frames the corners can truly be above 0 (see earlyListsOfPictureFrames); 320 bytes hold it whatever the numbers
	if (earlyListsOfPictureFrames > 0)
	{
		char early[320];

		snprintf(early, sizeof(early), "toy-shadows: frame %d: %d lists drawn early on frames whose surface pictures may be drawn; %llu of their "
		         "corners never reached the pictures (must be 0, except on a frame whose pictures were switched on after it began)",
		         report.frame, earlyListsOfPictureFrames, cornersDrawnEarlyWithoutPictures);
		LogString(early);
	}

	earlyListsOfPictureFrames = 0;
	cornersDrawnEarlyWithoutPictures = 0;

	// What each kind cost. Verts are the real price, and they're added up over every light: a polygon outside all the lights
	// costs none, however many polygons it belongs with.
	_snprintf(line, sizeof(line) - 1,
		"toy-shadows: frame %d, polygons: %d level, %d objects, %d models, %d cloaked, %d out of view; verts: %d level, %d objects, %d models, %d cloaked, %d out of view; %d models drawn, the largest %d polygons",
		report.frame, toyPolygonsOfKind[kToyCasterLevel], toyPolygonsOfKind[kToyCasterObject], toyPolygonsOfKind[kToyCasterModel],
		toyPolygonsOfKind[kToyCasterCloaked], toyPolygonsOfKind[kToyCasterCastOnly],
		toyVertsOfKind[kToyCasterLevel], toyVertsOfKind[kToyCasterObject], toyVertsOfKind[kToyCasterModel],
		toyVertsOfKind[kToyCasterCloaked], toyVertsOfKind[kToyCasterCastOnly], toyNumModels, toyLargestModel);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	// Modules in a light's range, and what the reach test did with them. The polygons it left out are only counted, never built.
	_snprintf(line, sizeof(line) - 1,
		"shadow volumes: frame %d, out of view: %d polygons kept and %d left out by the reach test, %d verts; %d things drawn; beyond the range: %d prisms and %d verts left out of %d verts built",
		report.frame, polygonsReachKept, polygonsReachLeftOut, toyVertsOfKind[kToyCasterCastOnly], numDrawnBoxes, prismsOutOfRange, vertsOutOfRange, report.verts);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	ShadowLights_SayCounts(report.frame, report.passes, report.screensOfTotal, report.milliseconds, report.frameMilliseconds);
}

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToySetVolumeState: the card set for drawing prisms: the volume program, no picture, the corners' own colour, no lighting or fog.
static void ToySetVolumeState(LPDIRECT3DDEVICE9 device)
{
	ToySetVolumeProgram(device);

	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);

	device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
	device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	device->SetRenderState(D3DRS_STENCILREF, 0);
	device->SetRenderState(D3DRS_STENCILMASK, 0xFFFFFFFF);
	device->SetRenderState(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
	device->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
}

// The card answers when it gets there, which for the first question of a frame means finishing everything drawn so far. So
// this waits by the clock, half a second at most, and says whether the answer came.
static bool ToyWaitForCard(IDirect3DQuery9 *query, void *answer, DWORD bytes)
{
	HRESULT result = S_FALSE;

	LARGE_INTEGER started, now, ticksPerSecond;
	QueryPerformanceCounter(&started);
	QueryPerformanceFrequency(&ticksPerSecond);

	do
	{
		result = query->GetData(answer, bytes, D3DGETDATA_FLUSH);
		QueryPerformanceCounter(&now);
	} while (result == S_FALSE && now.QuadPart - started.QuadPart < ticksPerSecond.QuadPart / 2);

	return result == S_OK;
}

// A count that never came is noted, not taken for a 0.
static unsigned int ToyAskCard(IDirect3DQuery9 *countQuery)
{
	DWORD counted = 0;

	if (!ToyWaitForCard(countQuery, &counted, sizeof(counted)))
	{
		toyQueriesUnanswered++;
		return 0;
	}

	return counted;
}

// One flat colour over the whole screen. The blend and stencil settings decide what that does. depth: where the quad is in the depth
// buffer's own numbers, 0 the nearest and 1 the farthest; it only counts when the caller has the depth test on (ToyDimWorld)
static HRESULT ToyDrawScreenQuad(LPDIRECT3DDEVICE9 device, DWORD colour, float depth = 0.0f)
{
	struct ToyScreenVertex
	{
		float x, y, z, rhw;
		DWORD colour;
	};

	float const w = (float)ScreenDescriptorBlock.SDB_Width;
	float const h = (float)ScreenDescriptorBlock.SDB_Height;

	ToyScreenVertex const quad[4] =
	{
		{ 0.0f, 0.0f, depth, 1.0f, colour },
		{ w,    0.0f, depth, 1.0f, colour },
		{ 0.0f, h,    depth, 1.0f, colour },
		{ w,    h,    depth, 1.0f, colour },
	};

	device->SetVertexShader(NULL);
	device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);

	return device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(ToyScreenVertex));
}

// Everything drawn so far, turned down together. Particles, the weapon and the HUD come after this, so they keep their brightness.
// THE SKY KEEPS ITS BRIGHTNESS (added 2026-12-14 for the AvP port; our fix, so the game's sky is as bright as the level editor's, which
// draws no shadow pass: measured, AvPx's sky was 0.70 of its own Gouraud sky, the same view). The world is turned down so that the places a
// light reaches stand out, and the sky is no such place: it is light itself. Every part of the sky is drawn with no depth (D3D_DrawBackdrop:
// the globe of stars round a ship, the 1999 stars and clouds), so its pixels still hold the depth the frame was cleared to, the farthest
// there is (1.0). The quad is put at that farthest depth and kept only where what is already there is nearer: over the level, never the sky
static void ToyDimWorld(LPDIRECT3DDEVICE9 device)
{
	int const level = ToyShadowsWorld * 255 / 100;

	ToySetVolumeState(device);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_GREATER);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
	ToyDrawScreenQuad(device, D3DCOLOR_ARGB(255, level, level, level), 1.0f);
}

// ToyDarkenStencilledPixels: darkens by shade every pixel whose stencil is not 0 (in shadow), with a quad over the screen, and adds the
// card's count of them to pixels.
static HRESULT ToyDarkenStencilledPixels(LPDIRECT3DDEVICE9 device, DWORD shade, IDirect3DQuery9 *countQuery, unsigned int *pixels)
{
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
	device->SetRenderState(D3DRS_STENCILREF, 0);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

	if (countQuery)
	{
		countQuery->Issue(D3DISSUE_BEGIN);
	}

	HRESULT const result = ToyDrawScreenQuad(device, shade);

	if (countQuery)
	{
		countQuery->Issue(D3DISSUE_END);
		*pixels += ToyAskCard(countQuery);
	}

	return result;
}

// Draws the volumes without touching the stencil or the picture, and counts the fragments that pass this depth test.
static unsigned int ToyCountFragments(LPDIRECT3DDEVICE9 device, IDirect3DQuery9 *countQuery, DWORD cull, DWORD depthTest)
{
	device->SetRenderState(D3DRS_CULLMODE, cull);
	device->SetRenderState(D3DRS_ZFUNC, depthTest);

	countQuery->Issue(D3DISSUE_BEGIN);
	ToyDrawVolumes(0);
	countQuery->Issue(D3DISSUE_END);

	return ToyAskCard(countQuery);
}
#endif   // USE_D3D9

// ToyMeasurements: what the report frame's counts found (see each number).
struct ToyMeasurements
{
	unsigned int backBehind, frontBehind;     // fragments behind what the scene drew: these are what z-fail counts
	unsigned int backInFront, frontInFront;   // fragments in front of it
	unsigned int stencilControl;              // pixels marked with no depth test at all: 0 here means the stencil path is broken
	unsigned int zPass;                       // the same shadow, counted from the camera's side instead
};

// Leaves the picture alone: the depth buffer isn't written, colour writes are off, and the two stencil counts are read with a
// fully see-through quad. The real pass clears the stencil again afterwards.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyMeasure: draws the prisms with no stencil, colour or depth written, and counts how many of their fragments pass each depth test.
static void ToyMeasure(LPDIRECT3DDEVICE9 device, IDirect3DQuery9 *countQuery, ToyMeasurements *measured)
{
	DWORD const seeThrough = 0;

	ToySetVolumeState(device);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);

	measured->backBehind   = ToyCountFragments(device, countQuery, D3DCULL_CW,  D3DCMP_GREATER);
	measured->frontBehind  = ToyCountFragments(device, countQuery, D3DCULL_CCW, D3DCMP_GREATER);
	measured->backInFront  = ToyCountFragments(device, countQuery, D3DCULL_CW,  D3DCMP_LESSEQUAL);
	measured->frontInFront = ToyCountFragments(device, countQuery, D3DCULL_CCW, D3DCMP_LESSEQUAL);

	// every fragment of the volumes marks the stencil, whatever the depth buffer holds
	device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
	ToySetVolumeState(device);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
	device->SetRenderState(D3DRS_STENCILREF, 1);
	ToyDrawVolumes(0);
	ToyDarkenStencilledPixels(device, seeThrough, countQuery, &measured->stencilControl);

	// z-pass: front faces in front of the scene add one, back faces in front of it take one away
	device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
	ToySetVolumeState(device);
	device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
	device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
	ToyDrawVolumes(0);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
	ToyDrawVolumes(0);
	ToyDarkenStencilledPixels(device, seeThrough, countQuery, &measured->zPass);
}
#endif   // USE_D3D9

// A closed box round the light. Every direction out of the light hits it, so everything in range is in its shadow, whatever
// the room looks like.
static void ToyAddTestBox(const float *light, const float *centre)
{
	float const size = 100.0f;
	ToyVec corners[8];

	for (int i = 0; i < 8; i++)
	{
		corners[i].x = light[0] + ((i & 1) ? size : -size);
		corners[i].y = light[1] + ((i & 2) ? size : -size);
		corners[i].z = light[2] + ((i & 4) ? size : -size);
	}

	static const int kFaces[6][4] = { { 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 } };

	for (int face = 0; face < 6; face++)
	{
		ToyVec const points[4] = { corners[kFaces[face][0]], corners[kFaces[face][1]], corners[kFaces[face][2]], corners[kFaces[face][3]] };
		ToyFlatSurface surface;
		ToyWorkOutSurface(points, 4, surface);
		ToyAddPrism(points, 4, surface, light, centre, false);
	}
}

// Lines in the light's colour, seen through everything.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyDrawWires: the prisms as lines in a colour, seen through everything (the EDGES view in each light's colour, RED
// VOLUMES in red).
static void ToyDrawWires(LPDIRECT3DDEVICE9 device, D3DCOLOR colour)
{
	ToySetVolumeState(device);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
	ToyDrawVolumes(colour);
	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
}

// A small solid box where each light is, in that light's colour, seen through walls.
static void ToyDrawLightMarkers(LPDIRECT3DDEVICE9 device, const float *lights, int numLights)
{
	// the last light's prisms aren't part of these boxes
	ShadowVolumes_StartRuns();
	numWorldCorners = 0;

	float const size = 80.0f;
	static const int kFaces[6][4] = { { 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 } };

	ToySetVolumeState(device);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	for (int light = 0; light < numLights; light++)
	{
		float const *position = &lights[light * kToyLightFloats];
		ToyVec corners[8];

		if (LightOnListIsDark(position))
		{
			continue;
		}

		for (int i = 0; i < 8; i++)
		{
			corners[i].x = position[0] + ((i & 1) ? size : -size);
			corners[i].y = position[1] + ((i & 2) ? size : -size);
			corners[i].z = position[2] + ((i & 4) ? size : -size);
		}

		toyNumVerts = 0;
		for (int face = 0; face < 6; face++)
		{
			ToyTri(corners[kFaces[face][0]], corners[kFaces[face][1]], corners[kFaces[face][2]]);
			ToyTri(corners[kFaces[face][0]], corners[kFaces[face][2]], corners[kFaces[face][3]]);
		}

		ToyDrawVolumes(0xFF000000 | kToyLightColours[light]);
	}
}

// ToySetFloatState: sets a render state that takes a floating-point number, by its bits.
static void ToySetFloatState(LPDIRECT3DDEVICE9 device, D3DRENDERSTATETYPE state, float value)
{
	DWORD asBits;
	memcpy(&asBits, &value, sizeof(asBits));
	device->SetRenderState(state, asBits);
}
#endif   // USE_D3D9

// The level editor's selection (R_SetEditorSelectedBlock, renderer.h): the object it has selected, drawn again in green. kshape.cpp's AddShape marks
// every list item it adds for that object; this draws those items once more over the level. Over the solid modes the green is see-through (half),
// so the object's own texture and light show through it; in the game's wireframe mode (the editor's Polyline) the object's lines are green, and
// opaque. Added 2026-11-15 for the AvP port (R-DRAW-CHAIN-1 D5).
// More than one object can be selected (inteng's Shift+click): up to kEditorMostSelected of them, in EditorSelectedBlocks.
#define kEditorMostSelected 1024
// EditorSelectedBlocks: the objects the editor selected, EditorSelectedCount of them.
DISPLAYBLOCK *EditorSelectedBlocks[kEditorMostSelected];
unsigned int EditorSelectedColours[kEditorMostSelected];   // ARGB of each: the selected objects' green, or a colour the editor gave (R_SetEditorTintedBlocks)
int EditorSelectedCount = 0;   // how many

// The level editor's highlighted polygons (R_SetEditorHighlightedPolygons, renderer.h): a few polygons of a few blocks, each drawn again over the level in one colour (the editor's
// Texture Map selection). Kept as, per block, its item numbers in order; kshape.cpp's ShapePipeline marks exactly those items as it adds them, the same way the selected object
// is marked, so the green pass draws them. Always empty in the game: the game never calls the setter.
static std::vector<std::pair<const DISPLAYBLOCK *, std::vector<int>>> editorHighlighted;
unsigned int EditorHighlightColour = 0xFFFFFF00u;   // their colour, ARGB
int EditorHighlightedCount = 0;   // how many polygons in all

// R_SetEditorHighlightedPolygons: the editor's highlighted polygons: count pairs of a block and an item number (at most 100,000),
// kept per block, sorted and each once, in the colour argb.
void R_SetEditorHighlightedPolygons(const struct displayblock *const *blocks, const int *items, int count, unsigned int argb)
{
	editorHighlighted.clear();
	EditorHighlightedCount = 0;
	EditorHighlightColour = argb;

	for (int i = 0; blocks && items && i < count && i < 100000; i++)
	{
		if (!blocks[i] || items[i] < 0)
		{
			continue;
		}

		std::vector<int> *mine = 0;

		for (auto &entry : editorHighlighted)
		{
			if (entry.first == (const DISPLAYBLOCK *)blocks[i])
			{
				mine = &entry.second;
				break;
			}
		}

		if (!mine)
		{
			editorHighlighted.push_back(std::make_pair((const DISPLAYBLOCK *)blocks[i], std::vector<int>()));
			mine = &editorHighlighted.back().second;
		}

		mine->push_back(items[i]);
		EditorHighlightedCount++;
	}

	for (auto &entry : editorHighlighted)
	{
		std::sort(entry.second.begin(), entry.second.end());
		entry.second.erase(std::unique(entry.second.begin(), entry.second.end()), entry.second.end());
	}
}

// The highlighted items of one block, in order, for ShapePipeline: false when it has none
bool EditorHighlightedItemsOf(const DISPLAYBLOCK *block, const int **items, int *count)
{
	for (const auto &entry : editorHighlighted)
	{
		if (entry.first == block)
		{
			*items = entry.second.data();
			*count = (int)entry.second.size();
			return !entry.second.empty();
		}
	}

	return false;
}

// The level editor's objects outside every module (R_SetEditorDrawObjectsOutsideModules, renderer.h): KRenderItems draws an object with the module that holds it, so a file with no module draws none; with this on they are drawn
// after the modules. Off in the game: the game never calls the setter.
static bool editorDrawObjectsOutsideModules = false;

// R_SetEditorDrawObjectsOutsideModules: the editor asks for the objects outside every module (see above).
void R_SetEditorDrawObjectsOutsideModules(bool on)
{
	editorDrawObjectsOutsideModules = on;
}

// EditorDrawsObjectsOutsideModules: whether it asked.
bool EditorDrawsObjectsOutsideModules()
{
	return editorDrawObjectsOutsideModules;
}

// The level editor's hidden objects (R_SetEditorHiddenBlocks, renderer.h): blocks AddShape does not draw at all, and with everyPlacedObject every block that has a strategy of its own and is not a
// module (the objects the level file places). Always none in the game: the game never calls the setter, so nothing here runs.
static std::vector<const DISPLAYBLOCK *> editorHiddenBlocks;
static bool editorHideEveryPlacedObject = false;   // every placed object hidden
static bool editorMixed = false;   // R_SetEditorMixed: the tint pass draws solid even when the game draws lines

// R_SetEditorMixed: the editor's mixed look on or off.
void R_SetEditorMixed(bool on)
{
	editorMixed = on;
}
static bool editorHideEveryModule = false;   // every module hidden
int EditorHiddenCount = 0;   // 0 in the game

// R_SetEditorHiddenBlocks: the blocks the editor hides (at most 100,000), and whether every placed object or every module is hidden too.
void R_SetEditorHiddenBlocks(const struct displayblock *const *blocks, int count, bool everyPlacedObject, bool everyModule)
{
	editorHiddenBlocks.clear();
	editorHideEveryPlacedObject = everyPlacedObject;
	editorHideEveryModule = everyModule;

	for (int i = 0; blocks && i < count && i < 100000; i++)
	{
		if (blocks[i])
		{
			editorHiddenBlocks.push_back((const DISPLAYBLOCK *)blocks[i]);
		}
	}

	std::sort(editorHiddenBlocks.begin(), editorHiddenBlocks.end());
	EditorHiddenCount = (int)editorHiddenBlocks.size() + (everyPlacedObject ? 1 : 0) + (everyModule ? 1 : 0);
}

// True while the view drawn is a later one (the level editor's ground inset: R_EditorClearBox) and every room is hidden in it (R_SetEditorHiddenBlocks):
// what it shows is the sky alone (D3D_DrawBackdrop). Never in the game, which draws no later view
static bool EditorLaterViewIsAllSky()
{
	return editorLaterViewThisFrame && editorHideEveryModule;
}

// EditorBlockIsHidden: whether AddShape leaves this block out: it is on the list, or every placed object or every module is hidden and it
// is one.
bool EditorBlockIsHidden(const DISPLAYBLOCK *block)
{
	if (!block)
	{
		return false;
	}

	if (editorHideEveryPlacedObject && block->ObStrategyBlock && !block->ObMyModule)
	{
		return true;
	}

	if (editorHideEveryModule && block->ObMyModule)
	{
		return true;
	}

	return std::binary_search(editorHiddenBlocks.begin(), editorHiddenBlocks.end(), block);
}

// EditorBlockIsTinted: whether a block is one of the selected (tinted) ones.
bool EditorBlockIsTinted(const DISPLAYBLOCK *block)
{
	for (int i = 0; block && i < EditorSelectedCount; i++)
	{
		if (EditorSelectedBlocks[i] == block)
		{
			return true;
		}
	}

	// a hidden module is not drawn from the fixed buffer either
	if (EditorHiddenCount && EditorBlockIsHidden(block))
	{
		return true;
	}

	// a block with highlighted polygons is drawn the old way too, so those items can be marked
	for (const auto &entry : editorHighlighted)
	{
		if (block && entry.first == block)
		{
			return true;
		}
	}

	return false;
}

// R_EditorSelectedItemsDrawn: how many of the selected objects' items the tint pass drew (RenderList.cpp counts them).
int R_EditorSelectedItemsDrawn()
{
	extern int RenderListTintedDrawn;
	return RenderListTintedDrawn;
}

// R_SetEditorTintedBlocks: the blocks the editor tints, each in its colour (green when no colours are given); at most
// kEditorMostSelected, and an empty place is passed over.
void R_SetEditorTintedBlocks(const struct displayblock *const *blocks, const unsigned int *colours, int count)
{
	EditorSelectedCount = 0;

	for (int i = 0; blocks && i < count && i < kEditorMostSelected; i++)
	{
		if (blocks[i])
		{
			EditorSelectedColours[EditorSelectedCount] = colours ? colours[i] : 0xFF00FF00u;
			EditorSelectedBlocks[EditorSelectedCount++] = (DISPLAYBLOCK *)blocks[i];
		}
	}
}

// The level editor's No Textures (R_SetEditorFillUntextured, renderer.h): the main draw lit every polygon, filled the untextured ones and drew the rest as lines; here those lines are drawn
// again in one plain colour, unlit (inteng's textured polygons become lines with flag 2, their colour as it is), compared with the level's depth (a filled polygon hides a line behind it)
// and not written into it, the way the green pass draws. A state block puts the card back.
static void DrawTheTexturedAsPlainLines()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (!device || FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	extern unsigned int EditorFillUntexturedLineColour;

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);

	device->SetPixelShader(NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetRenderState(D3DRS_TEXTUREFACTOR, EditorFillUntexturedLineColour);
	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, -0.00001f);

	mainList->DrawOpaqueAgain(d3d.mainDecl, false, false, false, false, true);

	asItWas->Apply();
	asItWas->Release();
#else   // not Direct3D 9 (OpenGL; added 2026-12-19 for the AvP port): the same pass through the renderer's own seam, as the Filled polyline outlines are drawn (DrawOutlinesOverTheSolids): lines, not mixed,
	// depth tested and not written, a hair nearer than the polygon, in the tint shader (tint.psh) with the colour alone and no light; only the items that have a picture of their own
	extern unsigned int EditorFillUntexturedLineColour;

	if (d3d.tintEffect == kNullEffectID)
	{
		return;
	}

	R_BeginEditorTintPass(true, -0.00001f);
	d3d.effectSystem->SetActive(d3d.tintEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.tintEffect, 0, CONST_MATRIX, &d3d.matProjection);
	R_StraightSetTint(0xFF000000u | (EditorFillUntexturedLineColour & 0x00FFFFFFu));
	R_StraightTintLit(false);   // the colour alone: the line is plain and unlit
	mainList->DrawOpaqueAgain(d3d.mainDecl, false, false, false, false, true);
	R_EndEditorTintPass();
#endif   // USE_D3D9
}

// DrawTheSelectedInGreen: the selected objects' items drawn again over the level, each in its tint (see the comment above
// EditorSelectedBlocks); a state block puts the card back (Direct3D 9 only, for now).
static void DrawTheSelectedInGreen()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (!device || FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	bool const lines = WireFrameMode != 0 && !editorMixed;

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);

	device->SetPixelShader(NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetRenderState(D3DRS_TEXTUREFACTOR, lines ? 0xFF00FF00u : 0x8000FF00u);
	device->SetRenderState(D3DRS_FILLMODE, lines ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, lines ? FALSE : TRUE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, -0.00002f);

	extern int RenderListTintedDrawn;
	extern bool RenderListTintLines;

	RenderListTintedDrawn = 0;
	RenderListTintLines = lines;
	mainList->DrawOpaqueAgain(d3d.mainDecl, false, false, false, true);

	asItWas->Apply();
	asItWas->Release();
#else   // not Direct3D 9 (OpenGL): the same pass through the renderer's own seam (renderer.h R_BeginEditorTintPass) and the tint shader (tint.psh: the tint, times the corner's colour for a filled untextured polygon)
	if (d3d.tintEffect == kNullEffectID)
	{
		return;   // a folder with no tint shader: nothing is drawn, as the log said at the start
	}

	bool const lines = WireFrameMode != 0 && !editorMixed;

	R_BeginEditorTintPass(lines);
	d3d.effectSystem->SetActive(d3d.tintEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.tintEffect, 0, CONST_MATRIX, &d3d.matProjection);

	extern int RenderListTintedDrawn;
	extern bool RenderListTintLines;

	RenderListTintedDrawn = 0;
	RenderListTintLines = lines;
	mainList->DrawOpaqueAgain(d3d.mainDecl, false, false, false, true);
	R_EndEditorTintPass();
#endif   // USE_D3D9
}

// THE LEVEL EDITOR'S MARKS UNDER AvPx's LIGHTING, drawn (R_SetEditorTintLook, editor_kept_marks.h). In the frame's last drawing, after its lights and its sun: every
// marked polygon the frame kept. Look 2 first draws each solid one again as the unlit view draws it (its own texture, the full-bright corners kept with it, through
// the game's own shaders, as the list draws a solid polygon), which covers the lights and the sun on a marked block. Then, for both looks, the marks go over it as the
// tint pass draws them: each in its colour, half see-through. Both are compared with the depth already there, a hair nearer so a polygon wins against itself, and
// write none. A state block puts the card back, so the game's record of its settings stays true. Then the keeper empties for the next frame.
// Both renderers draw it (OpenGL since 2026-12-20: before, its body was empty and the marks of a lit look were dropped on Linux).
// DEBT: in look 2 a marked see-through polygon gets its mark but isn't drawn again (drawn twice it would show twice as much), so any light on it stays.
static void DrawTheKeptMarks()
{
#ifdef USE_D3D9   // Direct3D 9's own body; OpenGL has its own, at the #else below
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (editorKeptMarks.Empty() || !device || FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		editorKeptMarks.Forget();
		return;
	}

	std::vector<D3DLVERTEX> const &corners = editorKeptMarks.Corners();
	std::vector<EditorKeptMarkRun> const &runs = editorKeptMarks.Runs();
	uint32_t const mostTriangles = R_MostTrianglesInOneDraw() ? R_MostTrianglesInOneDraw() : 1;

	// one run's triangles, in as few draws as the card allows
	auto drawTheRun = [&](const EditorKeptMarkRun &run) {
		for (uint32_t done = 0; done + 3 <= run.count;)
		{
			uint32_t const left = (run.count - done) / 3;
			uint32_t const triangles = left < mostTriangles ? left : mostTriangles;

			device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, triangles, &corners[run.first + done], sizeof(D3DLVERTEX));
			done += triangles * 3;
		}
	};

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
	d3d.mainDecl->Set();

	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	if (editorTintLook == 2)
	{
		// a solid polygon as the list draws it: no blending (ChangeTranslucencyMode's TRANSLUCENCY_OFF), and the alpha test d3_func.cpp sets at the start, its
		// number given the same way, so a texel with no alpha is left out as it was
		float const alphaRef = 0.5f;
		DWORD alphaRefAsGiven;

		memcpy(&alphaRefAsGiven, &alphaRef, sizeof(alphaRefAsGiven));
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
		device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
		device->SetRenderState(D3DRS_ALPHAREF, alphaRefAsGiven);
		ToySetFloatState(device, D3DRS_DEPTHBIAS, -0.00001f);

		for (const EditorKeptMarkRun &run : runs)
		{
			if (run.look.translucency != TRANSLUCENCY_OFF)
			{
				continue;
			}

			DWORD const addressing = (run.look.addressing == TEXTURE_WRAP) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP;
			DWORD const filter = (run.look.filtering == FILTERING_BILINEAR_ON) ? D3DTEXF_LINEAR : D3DTEXF_POINT;

			device->SetTexture(0, Tex_GetTexture(run.look.texture));
			device->SetSamplerState(0, D3DSAMP_ADDRESSU, addressing);
			device->SetSamplerState(0, D3DSAMP_ADDRESSV, addressing);
			device->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
			device->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
			drawTheRun(run);
		}
	}

	// the marks, as DrawTheSelectedInGreen draws a solid's: the colour alone, half see-through (RenderList.cpp's tint pass gives a solid's mark alpha 0x80)
	device->SetPixelShader(NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, -0.00002f);

	extern int RenderListTintedDrawn;

	for (const EditorKeptMarkRun &run : runs)
	{
		device->SetRenderState(D3DRS_TEXTUREFACTOR, (run.look.markColour & 0x00FFFFFFu) | 0x80000000u);
		drawTheRun(run);
		RenderListTintedDrawn++;   // the editor's report counts the marks drawn here too (R_EditorSelectedItemsDrawn)
	}

	asItWas->Apply();
	asItWas->Release();
	editorKeptMarks.Forget();
#else   // not Direct3D 9 (OpenGL): the same two draws through the renderer's own seam, step for step as the Direct3D body above has them
	// The marks are kept on OpenGL as on Direct3D 9 (D3D_ZBufferedGouraudTexturedPolygon_Output and D3D_ZBufferedGouraudPolygon_Output are one file for both), and the tint pass leaves a kept
	// item out (RenderList::DrawOpaqueAgain, onlyTinted), so with nothing here the editor's marks were dropped altogether under a lit look: no green on a block with a strategy.
	if (editorKeptMarks.Empty() || d3d.tintEffect == kNullEffectID)
	{
		editorKeptMarks.Forget();   // (a folder with no tint shader draws no marks, as the log said at the start)
		return;
	}

	std::vector<D3DLVERTEX> const &corners = editorKeptMarks.Corners();
	std::vector<EditorKeptMarkRun> const &runs = editorKeptMarks.Runs();

	// one run's triangles, cut so that no list is over the OpenGL renderer's cap (render_list_cap.h: a list over it is refused whole): 12,483 triangles of 28-byte corners
	auto drawTheRun = [&](const EditorKeptMarkRun &run) {
		size_t const most = RenderList_MostTriangles(sizeof(D3DLVERTEX));

		for (uint32_t done = 0; done + 3 <= run.count;)
		{
			size_t const left = (run.count - done) / 3;
			size_t const triangles = left < most ? left : most;

			R_DrawListFromMemory(*d3d.mainDecl, &corners[run.first + done], (uint32_t)(triangles * 3), sizeof(D3DLVERTEX));
			done += (uint32_t)(triangles * 3);
		}
	};

	// What this body leans on, said once (the Direct3D 9 body above sets each of these itself): the card is as the frame's last drawing left it, with the depth test on and its function LESSEQUAL, both
	// sides drawn and the polygons filled. RenderSeam_PutBackTheCard puts back the depth test, the cull, the scissor and the masks but not the depth function or the polygon mode, and no pass before
	// this one leaves those changed (the tint pass's End puts the record's fill back). A pass added before this one must put them back too.
	extern RENDERSTATES CurrentRenderStates;   // the record of the card's settings (render_gl_states.cpp keeps it)

	if (editorTintLook == 2)
	{
		// Look 2: each solid kept polygon first again as the unlit view draws it (its own texture and the full-bright corners kept with it, through the game's own shaders; the alpha test is the
		// game's, on from the start), a hair nearer than the polygon it covers (-0.00001), nothing written to the depth: this covers the lights and the sun on a marked block
		R_BeginEditorFlatPass(-0.00001f);   // notes the record of mixing and depth writes, and sets the offset; R_EndEditorFlatPass puts both back
		d3d.effectSystem->SetActive(d3d.mainEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
		ChangeZWriteEnable(ZWRITE_DISABLED);
		ChangeTranslucencyMode(TRANSLUCENCY_OFF);

		// The filtering goes through the record's own function: R_StraightSetFiltering is empty on OpenGL (the sampler is set from the record at every draw), so each run's point or bilinear is kept in the
		// record for its draw, and the record's value from the entry is put back after the loop
		const enum FILTERING_MODE_ID filteringOnEntry = CurrentRenderStates.FilteringMode[0];

		for (const EditorKeptMarkRun &run : runs)
		{
			if (run.look.translucency != TRANSLUCENCY_OFF)
			{
				continue;   // (DEBT, as Direct3D's: a marked see-through polygon gets its mark and is not drawn again)
			}

			R_StraightSetPicture(0, (texID_t)run.look.texture, (enum TEXTURE_ADDRESS_MODE)run.look.addressing);
			ChangeFilteringMode(0, (enum FILTERING_MODE_ID)run.look.filtering);
			drawTheRun(run);
		}

		ChangeFilteringMode(0, filteringOnEntry);
		ChangeTextureAddressMode(0, TEXTURE_WRAP);   // the Direct3D 9 body's state block puts the stage's wrap back; the runs' own wraps were set past it
		R_ForgetTexture(0);   // a picture was set past the record: the next R_SetTexture on the stage gives its own again
		R_EndEditorFlatPass();
	}

	// The marks, as the green pass draws a solid's: the colour alone (the tint shader's flag off: the tint, not the tint times the corner), half see-through (alpha 0x80), tested against the depth a
	// hair nearer (-0.00002, the pass's own) and written to none; R_BeginEditorTintPass sets that and R_EndEditorTintPass puts the card and the record back
	R_BeginEditorTintPass(false, -0.00002f);
	d3d.effectSystem->SetActive(d3d.tintEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.tintEffect, 0, CONST_MATRIX, &d3d.matProjection);
	R_StraightTintLit(false);

	extern int RenderListTintedDrawn;

	for (const EditorKeptMarkRun &run : runs)
	{
		R_StraightSetTint((run.look.markColour & 0x00FFFFFFu) | 0x80000000u);
		drawTheRun(run);
		RenderListTintedDrawn++;   // the editor's report counts the marks drawn here too (R_EditorSelectedItemsDrawn)
	}

	R_EndEditorTintPass();   // the active effect stays the tint shader: whatever draws next sets its own (the see-through list, the rain, the water and the editor's later passes do)
	editorKeptMarks.Forget();
#endif   // USE_D3D9
}

// ---- THE LEVEL EDITOR'S THREE ORTHOGRAPHIC VIEWS (renderer.h) ----
// Every polygon edge of the blocks in play, in world places, kept in one vertex buffer (the game's own walk through a shape's polygons, as the click-picking
// uses it), rebuilt when the set of blocks or where they are changes. Each view draws that buffer with its own matrix, which turns a world place straight
// into a place on inteng's 640 by 480 screen and then into the card's; a view is cut to its quarter by the scissor. Lines are drawn through the main
// vertex shader as the ribbon is, with a plain colour (the texture factor), no depth, nothing else changed on the card (a state block puts it back).
// the game's own walk through a shape's polygons (avpx/engine/world/dynamics.h, avpx/engine/world/plat_shp.h), as the editor's click-picking uses it
struct ColPolyTag
{
	int NumberOfVertices;
	VECTORCH PolyPoint[4];
	VECTORCH PolyNormal;
	DISPLAYBLOCK *ParentObject;
};
extern int SetupPolygonAccess(DISPLAYBLOCK *objectPtr);   // avpx/engine/world/plat_shp.cpp: starts reading an object's polygons, gives how many
extern void AccessNextPolygon(void);   // the next one
extern void GetPolygonVertices(struct ColPolyTag *polyPtr);   // its corners

// editorOrtho: the editor's flat views' settings (R_SetEditorOrtho).
static EditorOrtho editorOrtho;
// editorOrthoLines: the editor's own lines for them, at most 4096.
static std::vector<EditorOrthoLine> editorOrthoLines;

// R_SetEditorOrthoLines: the editor's lines for its flat views, the first 4096 when it gives more.
void R_SetEditorOrthoLines(const EditorOrthoLine *lines, int count)
{
	editorOrthoLines.clear();

	if (lines && count > 0)
	{
		editorOrthoLines.assign(lines, lines + (count < 4096 ? count : 4096));
	}
}

// The flat views' lines of the level, made once and kept until what is in play changes.
namespace
{
	// OrthoRange: one object's lines among orthoVerts.
	struct OrthoRange { const DISPLAYBLOCK *block; unsigned first; unsigned count; };

	// orthoVerts: every module's lines, then every object's.
	std::vector<D3DLVERTEX> orthoVerts;
	std::vector<OrthoRange> orthoObjects;   // each object's lines, for the selected ones in green
	unsigned orthoModuleVerts = 0;          // the first verts are every module's, the rest every object's
	IDirect3DVertexBuffer9 *orthoBuffer = 0;   // the card's copy
	unsigned orthoBufferSize = 0;   // how many corners it holds
	unsigned long long orthoSignature = 0;   // what was in play when they were made
	bool orthoHasBounds = false;   // whether the level has a box yet
	int orthoMins[3], orthoMaxs[3];   // that box
	unsigned const kOrthoMostVerts = 3000000;   // the most corners kept

	// OrthoSignatureNow: one number for what is in play: each block's address, shape and place; it changes when any of them does.
	unsigned long long OrthoSignatureNow()
	{
		unsigned long long sum = (unsigned long long)NumActiveBlocks * 1000003ull;

		for (int i = 0; i < NumActiveBlocks; i++)
		{
			DISPLAYBLOCK const *const b = ActiveBlockList[i];

			if (b)
			{
				sum = sum * 31ull + (unsigned long long)(size_t)b + (unsigned long long)(unsigned)b->ObShape * 7ull + (unsigned long long)(unsigned)b->ObWorld.vx * 13ull
					+ (unsigned long long)(unsigned)b->ObWorld.vy * 17ull + (unsigned long long)(unsigned)b->ObWorld.vz * 19ull;
			}
		}

		return sum;
	}

	// OrthoAddBlock: one block's polygons as lines into orthoVerts, while there is room, and its corners into the level's box.
	void OrthoAddBlock(DISPLAYBLOCK *block, bool module)
	{
		unsigned const first = (unsigned)orthoVerts.size();
		int const polygons = SetupPolygonAccess(block);

		for (int p = 0; p < polygons && orthoVerts.size() + 8 < kOrthoMostVerts; p++)
		{
			ColPolyTag poly;

			AccessNextPolygon();
			memset(&poly, 0, sizeof(poly));
			GetPolygonVertices(&poly);

			if (poly.NumberOfVertices < 2 || poly.NumberOfVertices > 4)
			{
				continue;
			}

			VECTORCH world[4];

			for (int v = 0; v < poly.NumberOfVertices; v++)
			{
				world[v] = poly.PolyPoint[v];

				if (!block->ObMyModule)
				{
					MATRIXCH matrix = block->ObMat;
					RotateVector(&world[v], &matrix);
				}

				world[v].vx += block->ObWorld.vx;
				world[v].vy += block->ObWorld.vy;
				world[v].vz += block->ObWorld.vz;
			}

			for (int e = 0; e < poly.NumberOfVertices; e++)
			{
				VECTORCH const &a = world[e];
				VECTORCH const &b = world[(e + 1) % poly.NumberOfVertices];

				for (int end = 0; end < 2; end++)
				{
					VECTORCH const &w = end ? b : a;
					D3DLVERTEX vertex;

					memset(&vertex, 0, sizeof(vertex));
					vertex.x = (float)w.vx;
					vertex.y = (float)w.vy;
					vertex.z = (float)w.vz;
					vertex.color = 0xFFFFFFFF;
					orthoVerts.push_back(vertex);

					int const at[3] = { w.vx, w.vy, w.vz };

					for (int axis = 0; axis < 3; axis++)
					{
						if (!orthoHasBounds)
						{
							orthoMins[0] = orthoMaxs[0] = at[0];
							orthoMins[1] = orthoMaxs[1] = at[1];
							orthoMins[2] = orthoMaxs[2] = at[2];
							orthoHasBounds = true;
						}

						orthoMins[axis] = at[axis] < orthoMins[axis] ? at[axis] : orthoMins[axis];
						orthoMaxs[axis] = at[axis] > orthoMaxs[axis] ? at[axis] : orthoMaxs[axis];
					}
				}
			}
		}

		if (!module)
		{
			OrthoRange const range = { block, first, (unsigned)orthoVerts.size() - first };
			orthoObjects.push_back(range);
		}
	}

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
	// OrthoRebuild: every module's lines, then every object's (not the player, a model or a hidden one), made again.
	void OrthoRebuild()
	{
		orthoVerts.clear();
		orthoObjects.clear();
		orthoHasBounds = false;

		for (int pass = 0; pass < 2; pass++)
		{
			for (int i = 0; i < NumActiveBlocks; i++)
			{
				DISPLAYBLOCK *const block = ActiveBlockList[i];

				if (!block || block == Player || block->HModelControlBlock || !block->ObShapeData || (block->ObFlags & ObFlag_NotVis)
					|| (!block->ObShape && block->SfxPtr) || ((block->ObMyModule != 0) != (pass == 0)))
				{
					continue;
				}

				OrthoAddBlock(block, pass == 0);
			}

			if (pass == 0)
			{
				orthoModuleVerts = (unsigned)orthoVerts.size();
			}
		}

		if (orthoBuffer)
		{
			orthoBuffer->Release();
			orthoBuffer = 0;
			orthoBufferSize = 0;
		}

		if (!orthoVerts.empty() && SUCCEEDED(d3d.lpD3DDevice->CreateVertexBuffer((UINT)(orthoVerts.size() * sizeof(D3DLVERTEX)), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &orthoBuffer, NULL)))
		{
			void *data = 0;

			if (SUCCEEDED(orthoBuffer->Lock(0, 0, &data, 0)))
			{
				memcpy(data, &orthoVerts[0], orthoVerts.size() * sizeof(D3DLVERTEX));
				orthoBuffer->Unlock();
				orthoBufferSize = (unsigned)orthoVerts.size();
			}
			else
			{
				orthoBuffer->Release();
				orthoBuffer = 0;
			}
		}
	}

	// The matrix of one view: a world place to the card's clip space, through inteng's 640 by 480 screen. (D3DX's row vectors: x' = x * m11 + ... + m41.)
	void OrthoMatrix(int view, D3DXMATRIX *out)
	{
		EditorOrthoView const &v = editorOrtho.views[view];
		double const sx = v.scaleX ? 1.0 / v.scaleX : 0.0;
		double const sy = v.scaleY ? 1.0 / v.scaleY : 0.0;
		double across[4] = { 0, 0, 0, 0 };   // the screen's x as a sum of x, y, z and a constant
		double down[4] = { 0, 0, 0, 0 };

		if (view == 0)
		{
			across[0] = sx;  across[3] = v.originX - v.worldX * sx;
			down[1] = sy;    down[3] = v.originY - v.worldY * sy;
		}
		else if (view == 1)
		{
			across[2] = -sx; across[3] = v.originX + v.worldZ * sx;
			down[1] = sy;    down[3] = v.originY - v.worldY * sy;
		}
		else
		{
			across[0] = sx;  across[3] = v.originX - v.worldX * sx;
			down[2] = -sy;   down[3] = v.originY + v.worldZ * sy;
		}

		ZeroMemory(out, sizeof(*out));

		for (int axis = 0; axis < 3; axis++)
		{
			out->m[axis][0] = (float)(across[axis] * 2.0 / 640.0);
			out->m[axis][1] = (float)(-down[axis] * 2.0 / 480.0);
		}

		out->m[3][0] = (float)(across[3] * 2.0 / 640.0 - 1.0);
		out->m[3][1] = (float)(1.0 - down[3] * 2.0 / 480.0);
		out->m[3][2] = 0.5f;
		out->m[3][3] = 1.0f;
	}

	// The matrix that takes a place on the 640 by 480 screen as it is
	void OrthoScreenMatrix(D3DXMATRIX *out)
	{
		ZeroMemory(out, sizeof(*out));
		out->m[0][0] = (float)(2.0 / 640.0);
		out->m[1][1] = (float)(-2.0 / 480.0);
		out->m[3][0] = -1.0f;
		out->m[3][1] = 1.0f;
		out->m[3][2] = 0.5f;
		out->m[3][3] = 1.0f;
	}

	// OrthoFlat: the colour the lines are drawn in (the card's texture factor).
	void OrthoFlat(DWORD colour)
	{
		d3d.lpD3DDevice->SetRenderState(D3DRS_TEXTUREFACTOR, colour);
	}
#endif   // USE_D3D9
}

// R_SetEditorMainViewport: the box of the window the editor's world is drawn into, with the projection's shape made
// the box's; a box left of or above the window, or smaller than 16 by 12, is taken as off, and off gives the game's own projection back.
void R_SetEditorMainViewport(bool on, int x, int y, int width, int height)
{
	bool const was = editorMainBoxOn;

	// A box starting left of or above the window is refused too, as off (Modified 2026-12-11 for the AvP port): the per-pixel lights turn a view's
	// pixels into rays across its box by dividing by the box's width plus twice its left, and its height plus twice its top (pixel_lights.cpp
	// SetScreenConstant), which a negative x or y could make 0
	if (on && x >= 0 && y >= 0 && width >= 16 && height >= 12)
	{
		editorMainBoxOn = true;
		editorMainBox[0] = x;
		editorMainBox[1] = y;
		editorMainBox[2] = width;
		editorMainBox[3] = height;

		// the projection's aspect is the box's own: its across scale is its down scale over the box's width to height
		d3d.matProjection._11 = d3d.matProjection._22 / ((float)width / (float)height);
	}
	else
	{
		editorMainBoxOn = false;

		if (was)
		{
			SetTransforms();   // the game's own projection again, from its field of view and the whole window
		}
	}
}

// R_EditorFlushWorld: the editor draws what waits in the lists now.
void R_EditorFlushWorld()
{
	FlushLists();
}

// THE LIVE PLOT'S VIEWS (2026-11-21: the modules update on the map as they are built, and the little picture shows progress as volumes are placed on
// it). The editor draws its main view and flushes it WITH its lines, then clears the inset's box of colour and depth, then draws the inset, which the
// frame's last drawing finishes with the inset's own lines. renderer.h says each call; none of the game's own files names them (tests/editor_views_test.cpp).

// Draws everything waiting now, as R_EditorFlushWorld, and gives this drawing the lines of the slot asked for. A slot outside 0..1 draws no lines.
void R_EditorFlushWorldWithLines(int slot)
{
	if (slot < 0 || slot >= kEditorLineSlots)
	{
		slot = -1;
	}

	editorLinesThisFlush = slot;
	FlushLists();
	editorLinesThisFlush = -1;
}

// Which slot the frame's last drawing draws: -1 none, 0 (R_SetEditorWorldLines' own, as at the start) or 1. Anything else is refused and changes nothing.
void R_SetEditorFinalLinesSlot(int slot)
{
	if (slot >= -1 && slot < kEditorLineSlots)
	{
		editorFinalLinesSlot = slot;
	}
}

// Clears a box of the window NOW, colour AND depth, so a view drawn after the main view isn't hidden by the main view's walls. Only in an open frame, and only the part
// of the box inside the window's viewport (between drawings it is the whole window). The edges are worked out in 64 bits, so a box far off the window can't wrap round.
void R_EditorClearBox(int x, int y, int width, int height, unsigned int colour)
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (!frameIsOpen || !device || width <= 0 || height <= 0)
	{
		return;
	}

	editorLaterViewThisFrame = true;   // (added 2026-12-08 for the AvP port, for the level editor's ground inset: the view drawn next is a later one, R_EditorLaterViewBox)

	D3DVIEWPORT9 whole;

	if (FAILED(device->GetViewport(&whole)))
	{
		return;
	}

	long long const left = x > (long long)whole.X ? (long long)x : (long long)whole.X;
	long long const top = y > (long long)whole.Y ? (long long)y : (long long)whole.Y;
	long long const right = (long long)x + width < (long long)whole.X + whole.Width ? (long long)x + width : (long long)whole.X + whole.Width;
	long long const bottom = (long long)y + height < (long long)whole.Y + whole.Height ? (long long)y + height : (long long)whole.Y + whole.Height;

	if (right <= left || bottom <= top)
	{
		return;
	}

	D3DRECT const box = { (LONG)left, (LONG)top, (LONG)right, (LONG)bottom };

	device->Clear(1, &box, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, colour, 1.0f, 0);

	// Added 2026-12-08 for the AvP port (the level editor's ground inset): the surface pictures emptied too, whole, when this frame's already hold the walls of the
	// main view's early drawing (KeepTheWallsOfAnEarlyDrawing): all zeros in the normal and colour pictures is "no surface here", and the depth picture's empty value is
	// far (surface_pictures.cpp). Otherwise the view drawn here after the main one would find the main view's walls in its box, and its sun pass would light them
	// there, in place of its own sky (EmptyThePictures, below, after the depth picture's surface)
	if (surfacePicturesHoldEarlyWalls)
	{
		EmptyThePictures(device, whole);
	}
#else
	// the same on a card whose clears the renderer makes (R_StraightClearBox cuts the box to the window): colour and depth, and the view drawn next is a later one
	if (!frameIsOpen || width <= 0 || height <= 0)
	{
		return;
	}

	editorLaterViewThisFrame = true;
	R_StraightClearBox(x, y, width, height, colour, true);
#endif   // USE_D3D9
}

// R_SetEditorOrtho: the editor's flat views on or off, and their settings.
void R_SetEditorOrtho(const EditorOrtho *settings)
{
	editorOrthoOn = settings && settings->on;

	if (settings)
	{
		editorOrtho = *settings;
	}
}

// R_EditorOrthoBounds: the level's box as the flat views found it; false when there is none yet.
bool R_EditorOrthoBounds(int mins[3], int maxs[3])
{
	if (!orthoHasBounds)
	{
		return false;
	}

	for (int axis = 0; axis < 3; axis++)
	{
		mins[axis] = orthoMins[axis];
		maxs[axis] = orthoMaxs[axis];
	}

	return true;
}

// DrawEditorOrthoViews: the editor's flat views of the level, its lines made again when what is in play changed; a state block puts the card back (Direct3D 9 only, for now).
static void DrawEditorOrthoViews()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (!device || editorOrtho.boxWidth < 64 || editorOrtho.boxHeight < 48 || FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	unsigned long long const signature = OrthoSignatureNow();

	if (editorOrtho.showLevel && (signature != orthoSignature || (!orthoBuffer && orthoVerts.empty() && !orthoHasBounds)))
	{
		orthoSignature = signature;
		OrthoRebuild();
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.mainDecl->Set();

	device->SetPixelShader(NULL);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);

	D3DVIEWPORT9 viewport;

	viewport.X = (DWORD)editorOrtho.boxLeft;
	viewport.Y = (DWORD)editorOrtho.boxTop;
	viewport.Width = (DWORD)editorOrtho.boxWidth;
	viewport.Height = (DWORD)editorOrtho.boxHeight;
	viewport.MinZ = 0.0f;
	viewport.MaxZ = 1.0f;
	device->SetViewport(&viewport);

	// the three quarters of the 640 by 480 screen: top left, top right, bottom left
	int const quarterLeft[3] = { 0, 320, 0 };
	int const quarterTop[3] = { 0, 0, 240 };
	D3DXMATRIX screenMatrix;

	OrthoScreenMatrix(&screenMatrix);

	for (int view = 0; view < 3; view++)
	{
		RECT scissor;

		scissor.left = editorOrtho.boxLeft + quarterLeft[view] * editorOrtho.boxWidth / 640;
		scissor.top = editorOrtho.boxTop + quarterTop[view] * editorOrtho.boxHeight / 480;
		scissor.right = editorOrtho.boxLeft + (quarterLeft[view] + 320) * editorOrtho.boxWidth / 640;
		scissor.bottom = editorOrtho.boxTop + (quarterTop[view] + 240) * editorOrtho.boxHeight / 480;
		device->SetScissorRect(&scissor);

		// the ground: black, over the level, drawn as two triangles in screen places
		D3DLVERTEX ground[6];
		float const left = (float)quarterLeft[view], top = (float)quarterTop[view], right = left + 320.0f, bottom = top + 240.0f;
		float const corners[6][2] = { { left, top }, { right, top }, { left, bottom }, { right, top }, { right, bottom }, { left, bottom } };

		memset(ground, 0, sizeof(ground));

		for (int i = 0; i < 6; i++)
		{
			ground[i].x = corners[i][0];
			ground[i].y = corners[i][1];
			ground[i].z = 0.0f;
		}

		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &screenMatrix);
		OrthoFlat(0xFF000000);
		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, ground, sizeof(D3DLVERTEX));

		// the level's lines: modules grey, objects blue, the selected objects green
		D3DXMATRIX matrix;

		OrthoMatrix(view, &matrix);
		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &matrix);

		// the lines the editor gave (the track), each in its colour, in the same places as the level
		for (size_t l = 0; l < editorOrthoLines.size(); l++)
		{
			EditorOrthoLine const &line = editorOrthoLines[l];
			D3DLVERTEX ends[2];

			memset(ends, 0, sizeof(ends));
			ends[0].x = (float)line.x0; ends[0].y = (float)line.y0; ends[0].z = (float)line.z0;
			ends[1].x = (float)line.x1; ends[1].y = (float)line.y1; ends[1].z = (float)line.z1;
			OrthoFlat(line.colour);
			device->DrawPrimitiveUP(D3DPT_LINELIST, 1, ends, sizeof(D3DLVERTEX));
		}

		if (editorOrtho.showLevel && orthoBuffer && orthoBufferSize)
		{
			device->SetStreamSource(0, orthoBuffer, 0, sizeof(D3DLVERTEX));

			if (orthoModuleVerts >= 2)
			{
				OrthoFlat(0xFF808080);
				device->DrawPrimitive(D3DPT_LINELIST, 0, orthoModuleVerts / 2);
			}

			if (orthoBufferSize > orthoModuleVerts + 1)
			{
				OrthoFlat(0xFF4090FF);
				device->DrawPrimitive(D3DPT_LINELIST, orthoModuleVerts, (orthoBufferSize - orthoModuleVerts) / 2);
			}

			OrthoFlat(0xFF00FF00);

			for (size_t r = 0; r < orthoObjects.size(); r++)
			{
				for (int s = 0; s < EditorSelectedCount; s++)
				{
					if (EditorSelectedBlocks[s] == orthoObjects[r].block && orthoObjects[r].count >= 2)
					{
						device->DrawPrimitive(D3DPT_LINELIST, orthoObjects[r].first, orthoObjects[r].count / 2);
					}
				}
			}
		}

		// The marker at the 3D cursor. inteng blits a 9 by 9 picture from its marker sheet, (px - 4, py - 4) to (px + 5, py + 5) (FUN_00553ab0, run 18, menu-reads-18.txt:330-451);
		// the sheet's picture isn't available, so a hollow square of that size stands in, in yellow (ours)
		if (editorOrtho.crossShown[view])
		{
			float const left9 = (float)editorOrtho.crossX[view] - 4.0f, top9 = (float)editorOrtho.crossY[view] - 4.0f, right9 = left9 + 9.0f, bottom9 = top9 + 9.0f;
			D3DLVERTEX marker[8];

			memset(marker, 0, sizeof(marker));
			marker[0].x = left9;  marker[0].y = top9;    marker[1].x = right9; marker[1].y = top9;
			marker[2].x = right9; marker[2].y = top9;    marker[3].x = right9; marker[3].y = bottom9;
			marker[4].x = right9; marker[4].y = bottom9; marker[5].x = left9;  marker[5].y = bottom9;
			marker[6].x = left9;  marker[6].y = bottom9; marker[7].x = left9;  marker[7].y = top9;
			d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &screenMatrix);
			OrthoFlat(0xFFFFFF00);
			device->DrawPrimitiveUP(D3DPT_LINELIST, 4, marker, sizeof(D3DLVERTEX));
		}

	}

	asItWas->Apply();
	asItWas->Release();
#else   // any other renderer (added 2026-12-19 for the AvP port; the level editor's Point Editing and Track Editing views): the same three views, drawn flat in screen places through the card layer's
	// own calls. Each quarter is cut out by the scissor and painted black, then the editor's lines (the track) are drawn through the view's matrix, then the cursor's marker, as above. The level's own
	// lines in the views (editorOrtho.showLevel) are Direct3D 9's alone: the editor never asks for them (level_view.cpp LevelView_ThreeViews: inteng's 3-view screen shows only the track)
	if (editorOrtho.boxWidth < 64 || editorOrtho.boxHeight < 48 || !d3d.effectSystem || !d3d.mainDecl)
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.mainDecl->Set();
	R_SetTexture(0, NO_TEXTURE);   // the white picture: each corner's own colour comes through, as the texture factor does in Direct3D 9's
	R_BeginEditorOrthoPass(editorOrtho.boxLeft, editorOrtho.boxTop, editorOrtho.boxWidth, editorOrtho.boxHeight);

	// the three quarters of the 640 by 480 screen: top left, top right, bottom left
	int const quarterLeft[3] = { 0, 320, 0 };
	int const quarterTop[3] = { 0, 0, 240 };

	// the matrix that takes a place on the 640 by 480 screen as it is (row vectors: x' = x * m11 + ... + m41, as the card layer's other matrices)
	R_MATRIX screenMatrix;

	memset(&screenMatrix, 0, sizeof(screenMatrix));
	screenMatrix.m[0][0] = 2.0f / 640.0f;
	screenMatrix.m[1][1] = -2.0f / 480.0f;
	screenMatrix.m[3][0] = -1.0f;
	screenMatrix.m[3][1] = 1.0f;
	screenMatrix.m[3][2] = 0.5f;
	screenMatrix.m[3][3] = 1.0f;

	// the lines the editor gave (the track), each in its colour, in the world's own places
	std::vector<D3DLVERTEX> trackEnds(editorOrthoLines.size() * 2);

	for (size_t l = 0; l < editorOrthoLines.size(); l++)
	{
		EditorOrthoLine const &line = editorOrthoLines[l];

		memset(&trackEnds[l * 2], 0, 2 * sizeof(D3DLVERTEX));
		trackEnds[l * 2].x = (float)line.x0; trackEnds[l * 2].y = (float)line.y0; trackEnds[l * 2].z = (float)line.z0; trackEnds[l * 2].color = line.colour;
		trackEnds[l * 2 + 1].x = (float)line.x1; trackEnds[l * 2 + 1].y = (float)line.y1; trackEnds[l * 2 + 1].z = (float)line.z1; trackEnds[l * 2 + 1].color = line.colour;
	}

	for (int view = 0; view < 3; view++)
	{
		// this quarter of the box, in the window's pixels
		int const scissorLeft = editorOrtho.boxLeft + quarterLeft[view] * editorOrtho.boxWidth / 640;
		int const scissorTop = editorOrtho.boxTop + quarterTop[view] * editorOrtho.boxHeight / 480;
		int const scissorRight = editorOrtho.boxLeft + (quarterLeft[view] + 320) * editorOrtho.boxWidth / 640;
		int const scissorBottom = editorOrtho.boxTop + (quarterTop[view] + 240) * editorOrtho.boxHeight / 480;

		R_EditorOrthoScissor(scissorLeft, scissorTop, scissorRight - scissorLeft, scissorBottom - scissorTop);

		// the ground: black, over the level, as two triangles in screen places
		float const left = (float)quarterLeft[view], top = (float)quarterTop[view], right = left + 320.0f, bottom = top + 240.0f;
		float const corners[6][2] = { { left, top }, { right, top }, { left, bottom }, { right, top }, { right, bottom }, { left, bottom } };
		D3DLVERTEX ground[6];

		memset(ground, 0, sizeof(ground));

		for (int i = 0; i < 6; i++)
		{
			ground[i].x = corners[i][0];
			ground[i].y = corners[i][1];
			ground[i].z = 0.0f;
			ground[i].color = 0xFF000000u;
		}

		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &screenMatrix);
		R_DrawListFromMemory(*d3d.mainDecl, ground, 6, sizeof(D3DLVERTEX));

		// this view's matrix: a world place to the clip space through inteng's 640 by 480 screen (the same sums as Direct3D 9's OrthoMatrix, above)
		EditorOrthoView const &v = editorOrtho.views[view];
		double const sx = v.scaleX ? 1.0 / v.scaleX : 0.0;
		double const sy = v.scaleY ? 1.0 / v.scaleY : 0.0;
		double across[4] = { 0, 0, 0, 0 };   // the screen's x as a sum of x, y, z and a constant
		double down[4] = { 0, 0, 0, 0 };

		if (view == 0)
		{
			across[0] = sx;  across[3] = v.originX - v.worldX * sx;
			down[1] = sy;    down[3] = v.originY - v.worldY * sy;
		}
		else if (view == 1)
		{
			across[2] = -sx; across[3] = v.originX + v.worldZ * sx;
			down[1] = sy;    down[3] = v.originY - v.worldY * sy;
		}
		else
		{
			across[0] = sx;  across[3] = v.originX - v.worldX * sx;
			down[2] = -sy;   down[3] = v.originY + v.worldZ * sy;
		}

		R_MATRIX matrix;

		memset(&matrix, 0, sizeof(matrix));

		for (int axis = 0; axis < 3; axis++)
		{
			matrix.m[axis][0] = (float)(across[axis] * 2.0 / 640.0);
			matrix.m[axis][1] = (float)(-down[axis] * 2.0 / 480.0);
		}

		matrix.m[3][0] = (float)(across[3] * 2.0 / 640.0 - 1.0);
		matrix.m[3][1] = (float)(1.0 - down[3] * 2.0 / 480.0);
		matrix.m[3][2] = 0.5f;
		matrix.m[3][3] = 1.0f;

		if (!trackEnds.empty())
		{
			d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &matrix);
			// cut by bytes (render_list_cap.h): a track with more corners than one list takes was refused whole, and the track vanished from the views
			size_t const mostCorners = RenderList_MostLineCorners(sizeof(D3DLVERTEX));

			for (size_t from = 0; from < trackEnds.size(); from += mostCorners)
			{
				size_t const left = trackEnds.size() - from;

				R_DrawLinesFromMemory(*d3d.mainDecl, &trackEnds[from], (uint32_t)(left < mostCorners ? left : mostCorners), sizeof(D3DLVERTEX));
			}
		}

		// The marker at the 3D cursor: a hollow yellow square of inteng's 9 by 9 picture's size, (px - 4, py - 4) to (px + 5, py + 5) (ours, as above)
		if (editorOrtho.crossShown[view])
		{
			float const left9 = (float)editorOrtho.crossX[view] - 4.0f, top9 = (float)editorOrtho.crossY[view] - 4.0f, right9 = left9 + 9.0f, bottom9 = top9 + 9.0f;
			float const ends[8][2] = { { left9, top9 }, { right9, top9 }, { right9, top9 }, { right9, bottom9 }, { right9, bottom9 }, { left9, bottom9 }, { left9, bottom9 }, { left9, top9 } };
			D3DLVERTEX marker[8];

			memset(marker, 0, sizeof(marker));

			for (int i = 0; i < 8; i++)
			{
				marker[i].x = ends[i][0];
				marker[i].y = ends[i][1];
				marker[i].color = 0xFFFFFF00u;
			}

			d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &screenMatrix);
			R_DrawLinesFromMemory(*d3d.mainDecl, marker, 8, sizeof(D3DLVERTEX));
		}
	}

	R_EndEditorOrthoPass();
#endif   // USE_D3D9
}

// The level editor's Filled polyline (DrawFilledOutlines): each solid polygon's outline, drawn over it in DrawFilledOutlinesColour. Added
// 2026-11-14 for the AvP port. With the game's WireFrameMode on as well, the polygons themselves are lines too, and these
// lie on exactly the same edges, so every line shows in the outlines' one colour: the editor's unlit wireframe.
// - It draws the list's solid polygons a second time, through the same sums, as the surface pictures do (RenderList::DrawOpaqueAgain),
//   so each line lands exactly on its own polygon's edge. The card draws them as lines (its wireframe fill), in one colour with no
//   texture and no light: no pixel shader, and the colour straight from the card's texture factor, as Hudson's ribbon takes its own
//   colour (DrawHudsonPlayRibbon).
// - A line is pulled a little nearer than its polygon, as the normal lines are, so the two don't fight over the same depth. A nearer
//   wall still hides it, and it writes no depth of its own.
// - See-through polygons get no outline: DrawOpaqueAgain draws only the solid ones. On a frame without shadows, the list draws its
//   solid and see-through polygons together, so an outline can show over glass that doesn't write depth. It's the editor's view only,
//   so that's left as it is.
// - Everything it changes on the card is put back at the end (a state block, as Hudson's ribbon does), so the game's own record of the
//   card's settings stays true.
static void DrawOutlinesOverTheSolids()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (!device || FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);

	device->SetPixelShader(NULL);

	// The colour alone, or (DrawFilledOutlinesLit) the colour times each corner's light: the list's corners carry the light the game
	// worked out for them as their colour (the main shader hands it on as COLOR0), so multiplying by it puts the colour in the level's
	// own light, with no texture either way
	if (DrawFilledOutlinesLit)
	{
		device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
		device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
		device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	}
	else
	{
		device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
	}

	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetRenderState(D3DRS_TEXTUREFACTOR, 0xFF000000u | ((DWORD)DrawFilledOutlinesColour & 0x00FFFFFFu));

	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, DrawFilledOutlinesDepthBias);

	mainList->DrawOpaqueAgain(d3d.mainDecl, false, false, false);

	asItWas->Apply();
	asItWas->Release();
#else   // not Direct3D 9 (OpenGL): the same pass through the renderer's own seam (R_BeginEditorTintPass: lines, not mixed, depth tested and not written, the outlines' own bias) and the
	// tint shader (tint.psh: the colour alone, or, with DrawFilledOutlinesLit, the colour times each corner's light), which the tint pass shares; a folder without it draws no outlines
	if (d3d.tintEffect == kNullEffectID)
	{
		return;
	}

	R_BeginEditorTintPass(true, DrawFilledOutlinesDepthBias);
	d3d.effectSystem->SetActive(d3d.tintEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.tintEffect, 0, CONST_MATRIX, &d3d.matProjection);
	R_StraightSetTint(0xFF000000u | ((uint32_t)DrawFilledOutlinesColour & 0x00FFFFFFu));
	R_StraightTintLit(DrawFilledOutlinesLit != 0);   // the flag alone: an outline is lines, never filled
	mainList->DrawOpaqueAgain(d3d.mainDecl, false, false, false);
	R_EndEditorTintPass();
#endif   // USE_D3D9
}

// ToyPutScreenCorner: one corner of a quad over the screen, at a place and a place on the picture.
static inline void ToyPutScreenCorner(D3DLVERTEX &vertex, float x, float y, float u, float v)
{
	vertex.x = x;
	vertex.y = y;
	vertex.z = 0.0f;
	vertex.color = 0;
	vertex.specular = 0;
	vertex.u = u;
	vertex.v = v;
}

// Soft edges need two pictures the size of the screen: the mask, which says how much of each pixel to keep, and how far away
// each pixel is. They live on the graphics card, so they're lost whenever the device resets: Alt-Tab, or a new screen size.
static IDirect3DTexture9 *toyMaskTexture = 0;
static IDirect3DTexture9 *toyDepthTexture = 0;   // and the distance
static IDirect3DSurface9 *toyMaskSurface = 0;   // the mask, as a target
static IDirect3DSurface9 *toyDepthSurface = 0;   // the distance, as a target
static bool toyTargetsFailed = false;   // the card refused them
#ifndef USE_D3D9
// Any other renderer's surface pictures (added 2026-12-15 for the AvP port): one target of three pictures, 0 how far away each pixel is, 1 which way
// it faces, 2 its colour (render_gl_targets.h GLTarget_CreateSurfacePictures). 0: none.
static GLTargetId toySurfacePicturesGL = 0;
#endif

// ANY RENDERER BUT DIRECT3D 9 (added 2026-12-15 for the AvP port): the surface pictures' targets are render_gl_surface_pictures.cpp's. toyDepthTexture is the distance picture's handle (what the
// shoulder lamp and the look under the water read it by), toyDistanceGL its target (the shadow pass draws into it alone), toySurfacePicturesGL the target of the three pictures at once: 0 for
// none, else GLTarget_Colour(it, 0) is the distance, 1 the normals and 2 the colour. They are made when a frame needs the pictures, and made again when the screen's size changes.
#ifndef USE_D3D9
static GLTargetId toyDistanceGL = 0;   // (toySurfacePicturesGL is declared just above)

// ToyMakeTargetsGL: the surface pictures on OpenGL's card, made or made again; false, with none, when they cannot be.
static bool ToyMakeTargetsGL()
{
	if (!GLSurfacePictures_MakeTargets())
	{
		toyDistanceGL = 0;
		toySurfacePicturesGL = 0;
		toyDepthTexture = 0;
		return false;
	}

	toyDistanceGL = GLSurfacePictures_DistanceTarget();
	toySurfacePicturesGL = GLSurfacePictures_Target();
	toyDepthTexture = GLSurfacePictures_DistanceHandle();
	return true;
}
#endif   // !USE_D3D9

// Added 2026-12-08 for the AvP port (the level editor's ground inset; R_EditorClearBox): the surface pictures emptied, whole: all zeros in the normal
// and colour pictures ("no surface here") and far in the depth picture (surface_pictures.cpp). Setting a render target resets the viewport, so it is put back as it was
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// EmptyThePictures: see above.
static void EmptyThePictures(LPDIRECT3DDEVICE9 device, const D3DVIEWPORT9 &whole)
{
	IDirect3DSurface9 *screen = 0, *normalPicture = 0, *colourPicture = 0;

	if (!toyDepthSurface || !SurfacePictures_Normal() || !SurfacePictures_Colour() || FAILED(device->GetRenderTarget(0, &screen)))
	{
		return;
	}

	// THE WHOLE PICTURES, not only the view's box: the later view's shaders read them at places worked out with that view's own screen numbers
	// (pixel_lights.cpp SetScreenConstant, R_EditorLaterViewBox), which aren't the window's, so a read can land anywhere on them; and nothing
	// reads the main view's walls after its early drawing (the frame's one sun pass is the later view's)
	if (SUCCEEDED(SurfacePictures_Normal()->GetSurfaceLevel(0, &normalPicture)) && SUCCEEDED(SurfacePictures_Colour()->GetSurfaceLevel(0, &colourPicture)))
	{
		device->SetRenderTarget(0, toyDepthSurface);
		device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);
		device->SetRenderTarget(0, normalPicture);
		device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
		device->SetRenderTarget(0, colourPicture);
		device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
	}

	if (normalPicture)
	{
		normalPicture->Release();
	}

	if (colourPicture)
	{
		colourPicture->Release();
	}

	device->SetRenderTarget(0, screen);
	device->SetViewport(&whole);
	screen->Release();
}
#endif   // USE_D3D9

// The look under AvPx's water (underwater_view.h; added 2026-12-05 for the AvP port), given the depth picture when it is this frame's, as the
// shoulder lamp reads it
static void DrawUnderwater(bool gunDrawn)
{
	Underwater_Draw(surfacePicturesAreFromThisFrame ? toyDepthTexture : NULL, gunDrawn);
}

#ifndef USE_D3D9   // every other renderer (added 2026-12-15 for the AvP port)
// What the light passes of the shadow pass read from here (render_screen_passes.h; render_gl_shadows.cpp's ShadowMarks_* calls draw them).
// The surface pictures' target (toySurfacePicturesGL above): 0 while none can be made, and then the light passes stay off. Asking makes the targets when they are not there (the shadow pass
// alone asks for them before any lamp or sun has: SurfacePicturesMayBeDrawnThisFrame), and that does not ask back.
int ToyShadows_SurfacePicturesGL()
{
	return ToyMakeTargetsGL() ? toySurfacePicturesGL : 0;
}

// ToyShadows_SurfacePicturesAreFromThisFrame: whether this frame drew the surface pictures.
bool ToyShadows_SurfacePicturesAreFromThisFrame()
{
	return surfacePicturesAreFromThisFrame;
}

// the soft edge's two numbers, exactly as ToyAddLight gives them to Direct3D 9's PixelLights_AddLight
void ToyShadows_SoftEdge(float *width, float *staysWideTo)
{
	*width = (float)ToyShadowsSoft;
	*staysWideTo = kToySoftStaysWideTo;
}

// The wet glint where the painted lamp lands, through the renderer's whole-screen passes (render_screen_passes.h, light_passes.cpp), with the
// card kept and put back around it, as DrawLampGlint does below with its state block. The same numbers as there.
static void DrawLampGlintThroughTheSeam(float strength, float wide, const float *aim, const float *spot)
{
	float const *const from = ShoulderLamp_PlaceFromEyes();

	// the lamp's place beside his eyes has "up" the game's way round, which is down in the space of the light list
	float const numbers[4 * 4] =
	{
		strength, 0.0f, 0.0f, wide,
		aim[0], aim[1], 0.0f, 0.0f,
		spot[0], spot[1], spot[2], spot[3],
		from[0], -from[1], from[2], 0.0f,
	};

	// the pictures are the screen's size, as Direct3D's light total is (pixel_lights.cpp)
	LightPassPictures pictures = {};

	pictures.depth = RenderSeam_TargetPicture(toySurfacePicturesGL, 0);
	pictures.normals = RenderSeam_TargetPicture(toySurfacePicturesGL, 1);
	pictures.colours = RenderSeam_TargetPicture(toySurfacePicturesGL, 2);
	pictures.width = (unsigned int)ScreenDescriptorBlock.SDB_Width;
	pictures.height = (unsigned int)ScreenDescriptorBlock.SDB_Height;

	if (RenderSeam_KeepTheCard())
	{
		LightPasses_AddLampGlint(RenderSeam_ScreenPasses(), pictures, numbers);
		RenderSeam_PutBackTheCard();
	}
}

// The painted spot and cone through the seam (renderer.h), as DrawShoulderLamp draws them with Direct3D 9 below, line for line: the surface pictures
// when they are this frame's (toySurfacePicturesGL, read through render_screen_passes.h), the real light's two looks, and the wet glint. With no
// pictures, the lamp is never a real light, adds no wall's own colour and has no glint, and the spot lights everything, as on a Direct3D card that
// can't draw the pictures. avpx/shaders/glsl/shoulderLamp.psh.glsl is the same shader as avpx/shaders/hlsl/shoulderLamp.psh.
static void DrawShoulderLampThroughTheSeam()
{
	bool const isARealLight = ToyShadows_ShoulderLampIsChosen() && surfacePicturesAreFromThisFrame;
	bool const blendedOver = isARealLight && ShoulderLamp_Look() == kShoulderLampLookBoth;
	bool const fullOver = isARealLight && ShoulderLamp_Look() == kShoulderLampLookBothFull;
	bool const paintedToo = blendedOver || fullOver;

	if (isARealLight)
	{
		ShoulderLamp_NoteARealLightFrame();

		if (!paintedToo)
		{
			return;
		}
	}

	if (d3d.shoulderLampEffect == kNullEffectID || !d3d.orthoDecl)
	{
		return;
	}

	// The whole screen, the same corners as below
	ORTHOVERTEX const corners[4] =
	{
		{ -1.0f,  1.0f, 1.0f, 0xFFFFFFFF, 0.0f, 1.0f },
		{ -1.0f, -1.0f, 1.0f, 0xFFFFFFFF, 0.0f, 0.0f },
		{  1.0f,  1.0f, 1.0f, 0xFFFFFFFF, 1.0f, 1.0f },
		{  1.0f, -1.0f, 1.0f, 0xFFFFFFFF, 1.0f, 0.0f }
	};

	float const flicker = ShoulderLamp_Flicker(RenderSeam_FlickerSeconds());   // the wall clock, unless -renderfixedtime (render_seam.h)
	float const strength = flicker * (CurrentVisionMode == VISION_MODE_IMAGEINTENSIFIER ? 0.4f : 1.0f);
	float const wide = (float)ScreenDescriptorBlock.SDB_Width / (float)ScreenDescriptorBlock.SDB_Height;

	// the pictures it reads, when they are this frame's: the colour picture says where a surface is, and how far away each pixel is lets the
	// walls' own colour be added
	void *const colour = surfacePicturesAreFromThisFrame ? RenderSeam_TargetPicture(toySurfacePicturesGL, 2) : 0;
	void *const distance = surfacePicturesAreFromThisFrame ? RenderSeam_TargetPicture(toySurfacePicturesGL, 0) : 0;
	bool const onWalls = (!isARealLight || fullOver) && colour && distance;
	bool const onSurfacesOnly = colour != 0;

	// A network game keeps these as built, asked before any of them is sent, as below
	if (AvP.Network != I_No_Network && ShoulderLamp_PutSpotBack())
	{
		LogString("lamp: this is a network game, so its size and strength are back as they were built");
	}

	float const aim[4] =
	{
		ShoulderLamp_LandsAcross() * d3d.matProjection._11 * 0.5f, ShoulderLamp_LandsDown() * d3d.matProjection._22 * 0.5f,
		(float)ShoulderLamp_ShoulderAcross() * wide, (float)ShoulderLamp_ShoulderDown()
	};

	float beam[4];
	ShoulderLamp_PaintedBeam(aim[0], aim[1], wide, beam);

	float middle[4];
	ShoulderLamp_PaintedMiddle(aim[0], aim[1], wide, middle);
	middle[2] = onSurfacesOnly ? 0.0f : 1.0f;   // with no picture to say where a surface is, the spot lights everything

	// How big the spot is: the cone's own size, at this field of view (the projection's _22), and its edges from the cone (Modified 2026-12-21 for the AvP port)
	float spot[4];
	float edges[4];
	ShoulderLamp_SpotNumbers(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), spot);
	ShoulderLamp_SpotEdges(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), edges);
	float spill[4];
	ShoulderLamp_SpillNumbers(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), spill);

	// The game's numbers for the GLSL file's uniforms: their places in the order of their names, which that file lists
	enum { kBeam = 0, kEdges = 1, kLamp = 2, kMiddle = 3, kSpill = 4, kSpot = 5, kSwing = 6 };

	d3d.orthoDecl->Set();
	d3d.effectSystem->SetActive(d3d.shoulderLampEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.shoulderLampEffect, 0, CONST_MATRIX, &d3d.matOrtho);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kSwing, CONST_VECTOR4, aim);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kBeam, CONST_VECTOR4, beam);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kMiddle, CONST_VECTOR4, middle);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kSpot, CONST_VECTOR4, spot);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kEdges, CONST_VECTOR4, edges);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kSpill, CONST_VECTOR4, spill);
	ChangeZWriteEnable(ZWRITE_DISABLED);

	// The pictures on stages 3 and 4, read exactly, as below: the colour picture whenever it's this frame's, the distance only when the walls' own
	// colour is added. An empty stage reads as black, and black adds nothing.
	RenderBackend &passes = RenderSeam_ScreenPasses();

	passes.ScreenPicture(3, onSurfacesOnly ? colour : 0);
	passes.ScreenPicture(4, onWalls ? distance : 0);

	// Brightened twice (once, and less, over the real light), then added, as below
	float const brighten[4] = { blendedOver ? strength * kShoulderLampOverARealLight : strength, 0.0f, 0.0f, wide };

	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kLamp, CONST_VECTOR4, brighten);
	ChangeTranslucencyMode(TRANSLUCENCY_BRIGHTEN);
	R_DrawStripFromMemory(*d3d.orthoDecl, corners, 2, sizeof(ORTHOVERTEX));

	if (!blendedOver)
	{
		R_DrawStripFromMemory(*d3d.orthoDecl, corners, 2, sizeof(ORTHOVERTEX));
	}

	float const add[4] = { strength, 1.0f, onWalls ? 1.0f : 0.0f, wide };

	d3d.effectSystem->SetPixelShaderConstant(d3d.shoulderLampEffect, kLamp, CONST_VECTOR4, add);
	ChangeTranslucencyMode(TRANSLUCENCY_GLOWING);
	R_DrawStripFromMemory(*d3d.orthoDecl, corners, 2, sizeof(ORTHOVERTEX));

	// The stages it borrowed, given back empty
	R_StraightTakePictureOff(3);
	R_StraightTakePictureOff(4);

	// The wet glint needs to know which way each pixel faces, which only the pictures can say
	if (onWalls && RenderSeam_TargetPicture(toySurfacePicturesGL, 1))
	{
		DrawLampGlintThroughTheSeam(strength, wide, aim, spot);
	}

	ChangeZWriteEnable(ZWRITE_ENABLED);
}
#endif   // !USE_D3D9

// THE SHOULDER LAMP'S LIGHT ON THE GLASS ITSELF (added 2026-12-21 for the AvP port; a player's report: "Shoulderlamp lighting up a glass makes it invisible", and what was expected: the light
// shows on the glass and goes on through it). The lamp lights the walls, painted (DrawShoulderLamp) or as a real light (the light passes), and the see-through polygons are drawn after
// both, over the lit wall, so a pane under the lamp was not lit, and in a dark room not seen at all. Here, after the see-through polygons, each is drawn again with lightLampGlass.psh,
// which adds the spot's light on it by the pane's own colour, as much as the pane is solid and at least kGlassLeast of it, ADDED on top: the wall behind stays lit as it was, and the
// pane shows lit where the spot falls on it. It never writes depth, and it is tested against the depth there, so a wall in front of a pane hides the pane's light too. The spot is
// the painted lamp's own: the same place, size and strength (shoulderLamp.psh), so it lands where the lamp lights the walls, for the real light too.
// THE SPILL ON GLASS (added 2026-12-21 for the AvP port: the lamp's light around the spot, on glass too, and stronger): around the spot a pane also
// catches the faint spill, wider than the spot, fading out (lightLampGlass.psh says how far). On walls the spill is LAMPSPILL, 0 as built. On glass it is on as built, at
// kGlassSpill of the spot's strength, and when LAMPSPILL is turned up, glass takes kGlassSpillOverWalls times the walls' spill, whichever is more, never above the spot itself.
static float const kGlassSpill = 0.35f;
static float const kGlassSpillOverWalls = 2.0f;   // how much more of the walls' spill glass takes

// DrawTheLampOnTheGlass: the shoulder lamp's spot and spill on the glass of the main list, drawn again by lightLampGlass.psh (see
// above; Direct3D 9 only).
static void DrawTheLampOnTheGlass()
{
#ifdef USE_D3D9   // Direct3D 9's own; the OpenGL renderer draws the lamp through the seam and has no glass pass yet
	if (d3d.lightLampGlassEffect == kNullEffectID || !mainList->GetSize())
	{
		return;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	float const flicker = ShoulderLamp_Flicker(RenderSeam_FlickerSeconds());
	float const wide = (float)ScreenDescriptorBlock.SDB_Width / (float)ScreenDescriptorBlock.SDB_Height;

	// The same numbers DrawShoulderLamp sends shoulderLamp.psh: the strength now (less through the image intensifier), where the spot's middle is, how big and how strong
	float const lamp[4] = { flicker * (CurrentVisionMode == VISION_MODE_IMAGEINTENSIFIER ? 0.4f : 1.0f), 0.0f, 0.0f, wide };
	float const screen[4] = { 1.0f / (float)ScreenDescriptorBlock.SDB_Width, 1.0f / (float)ScreenDescriptorBlock.SDB_Height, 0.0f, 0.0f };
	float const wallsSpill = (float)ShoulderLamp_Spill() * kGlassSpillOverWalls;
	float const glassSpill = wallsSpill > kGlassSpill ? (wallsSpill < 1.0f ? wallsSpill : 1.0f) : kGlassSpill;
	float const spill[4] = { glassSpill, 0.0f, 0.0f, 0.0f };
	float middle[4];
	float spot[4];
	float edges[4];

	ShoulderLamp_PaintedMiddle(ShoulderLamp_LandsAcross() * d3d.matProjection._11 * 0.5f, ShoulderLamp_LandsDown() * d3d.matProjection._22 * 0.5f, wide, middle);
	ShoulderLamp_SpotNumbers(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), spot);
	ShoulderLamp_SpotEdges(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), edges);

	d3d.effectSystem->SetActive(d3d.lightLampGlassEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.lightLampGlassEffect, 0, CONST_MATRIX, &d3d.matProjection);
	device->SetPixelShaderConstantF(0, lamp, 1);
	device->SetPixelShaderConstantF(1, screen, 1);
	device->SetPixelShaderConstantF(2, spot, 1);
	device->SetPixelShaderConstantF(3, spill, 1);
	device->SetPixelShaderConstantF(4, middle, 1);
	device->SetPixelShaderConstantF(5, edges, 1);

	ChangeZWriteEnable(ZWRITE_DISABLED);
	ChangeTranslucencyMode(TRANSLUCENCY_GLOWING);
	mainList->DrawSeeThroughAgain();
	ChangeZWriteEnable(ZWRITE_ENABLED);

	// the main effect back, for whatever is drawn next with it
	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
#endif   // USE_D3D9
}

// The spot and the cone of the marine's shoulder lamp: see shoulder_lamp.h. When the lamp is a real light this frame, that's all drawn elsewhere, and there's nothing to do here, unless
// LAMPLOOK asks for the painted spot over it. Everything about how this looks is in avpx/shaders/hlsl/shoulderLamp.psh.
static void DrawShoulderLamp()
{
#ifdef USE_D3D9   // Direct3D 9's own; any other renderer draws it through the seam (DrawShoulderLampThroughTheSeam)
	bool const isARealLight = ToyShadows_ShoulderLampIsChosen() && surfacePicturesAreFromThisFrame;

	// LAMPLOOK 1 and 3 (shoulder_lamp.h; added 2026-11-11 for the AvP port): over the real light, the painted lamp too. 1 blends
	// it below so the light isn't doubled; 3 draws it at full, walls and glint included, as it was drawn on its own on 2026-11-05.
	bool const blendedOver = isARealLight && ShoulderLamp_Look() == kShoulderLampLookBoth;
	bool const fullOver = isARealLight && ShoulderLamp_Look() == kShoulderLampLookBothFull;
	bool const paintedToo = blendedOver || fullOver;

	if (isARealLight)
	{
		ShoulderLamp_NoteARealLightFrame();

		if (!paintedToo)
		{
			return;
		}
	}

	if (d3d.shoulderLampEffect == kNullEffectID)
	{
		return;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	// The whole screen. The last two numbers are how far across and down each corner is, which is what the shader works from.
	// They are half a pixel on each way, as the softened mask's are (ToyApplySoftenedMask): Direct3D 9 puts a pixel's middle on its whole number, so
	// without it pixel i read the surface pictures at i / width, the edge between two texels, and with POINT reads it took one or the
	// other, rows and columns of the wall's colour a texel out under the spot. Now each pixel reads its own texel, where OpenGL reads it
	// (measured 2026-12-15, Colony room 1 at 1920x1080 against OpenGL: 0.30 mean, 1.26% of pixels off by more than 8, then 0.02 and 0.01%).
	float const left = 0.5f / (float)ScreenDescriptorBlock.SDB_Width, top = 0.5f / (float)ScreenDescriptorBlock.SDB_Height;
	ORTHOVERTEX const corners[4] =
	{
		{ -1.0f,  1.0f, 1.0f, 0xFFFFFFFF, left,        1.0f + top },
		{ -1.0f, -1.0f, 1.0f, 0xFFFFFFFF, left,        top },
		{  1.0f,  1.0f, 1.0f, 0xFFFFFFFF, 1.0f + left, 1.0f + top },
		{  1.0f, -1.0f, 1.0f, 0xFFFFFFFF, 1.0f + left, top }
	};

	float const flicker = ShoulderLamp_Flicker(RenderSeam_FlickerSeconds());   // the wall clock, unless -renderfixedtime (render_seam.h)

	// The image intensifier already makes everything bright, so a lamp through it needs less
	float const strength = flicker * (CurrentVisionMode == VISION_MODE_IMAGEINTENSIFIER ? 0.4f : 1.0f);
	float const wide = (float)ScreenDescriptorBlock.SDB_Width / (float)ScreenDescriptorBlock.SDB_Height;

	d3d.orthoDecl->Set();
	d3d.effectSystem->SetActive(d3d.shoulderLampEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.shoulderLampEffect, 0, CONST_MATRIX, &d3d.matOrtho);
	ChangeZWriteEnable(ZWRITE_DISABLED);

	// Only when they're from this frame: a picture left from an earlier one would show the lamp on walls that aren't there any more
	bool const onWalls = (!isARealLight || fullOver) && surfacePicturesAreFromThisFrame && SurfacePictures_Colour() && toyDepthTexture;

	// WHERE THE SPOT MAY LIGHT (AvP #403; added 2026-12-08 for the AvP port): only where this frame's colour picture shows a surface, by its alpha, so
	// never the sky, nor the sun, the planets and the stars drawn in it, which the spot brightened up to 4 times. Over the real light too, where the
	// picture is read for that alone. With no pictures from this frame there's nothing to say what's a surface, and the spot lights everything, as it
	// always did.
	bool const onSurfacesOnly = surfacePicturesAreFromThisFrame && SurfacePictures_Colour();

	// A network game keeps these as built. KeepDeveloperToolsOutOfNetworkGames sees to that, but ToyShadows_Draw leaves before it on a card with no stencil, so it's asked again here, where the numbers are used.
	// It comes before any of them is sent, the shoulder's place included. (Modified 2026-11-14 for the AvP port: it was after the aim, which
	// held nothing a command could change until R-LAMP-1.)
	if (AvP.Network != I_No_Network && ShoulderLamp_PutSpotBack())
	{
		LogString("lamp: this is a network game, so its size and strength are back as they were built");
	}

	// Where the lamp is aimed, as a place on the screen: half of what the projection makes of it, because the screen goes from 0 to 1, and not from -1 to 1. Then where
	// the cone starts (LAMPSHOULDER, R-LAMP-1), measured across in screen heights the way the shader measures every place, so it costs the full shader nothing.
	float const aim[4] =
	{
		ShoulderLamp_LandsAcross() * d3d.matProjection._11 * 0.5f, ShoulderLamp_LandsDown() * d3d.matProjection._22 * 0.5f,
		(float)ShoulderLamp_ShoulderAcross() * wide, (float)ShoulderLamp_ShoulderDown()
	};

	device->SetPixelShaderConstantF(1, aim, 1);

	// The cone's line from the shoulder to the aim, and one over its length squared, which the shader has no room left to work out (shoulder_lamp.h)
	float beam[4];

	ShoulderLamp_PaintedBeam(aim[0], aim[1], wide, beam);
	device->SetPixelShaderConstantF(3, beam, 1);

	// Where the spot's middle is, from the same aim, where the line ends, and where it may light (onSurfacesOnly): the shader's Middle
	float middle[4];

	ShoulderLamp_PaintedMiddle(aim[0], aim[1], wide, middle);
	middle[2] = onSurfacesOnly ? 0.0f : 1.0f;
	device->SetPixelShaderConstantF(4, middle, 1);

	// How big and how strong the spot is. It's the cone's own size at this field of view (the projection's _22), LAMPSPOTSIZE and LAMPINTENSITY, and its edges from the
	// cone, ready for the shader (Edges, c5). (Modified 2026-12-21 for the AvP port: the size was LAMPSPOTSIZE alone, whatever the cone.)
	float spot[4];
	float edges[4];

	ShoulderLamp_SpotNumbers(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), spot);
	device->SetPixelShaderConstantF(2, spot, 1);
	ShoulderLamp_SpotEdges(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), edges);
	device->SetPixelShaderConstantF(5, edges, 1);

	// The faint spill round the spot, as the real light gives it (Spill, c6; ShoulderLamp_SpillNumbers). Added 2026-12-21 for the AvP port, with the spill on as built
	float spill[4];

	ShoulderLamp_SpillNumbers(d3d.matProjection._22 * ShoulderLamp_LandsNearness(), spill);
	device->SetPixelShaderConstantF(6, spill, 1);

	// The pictures it reads, on stages the game's own drawing doesn't use, so that what it remembers about its textures stays true: the colour picture
	// whenever it's this frame's (onSurfacesOnly), for every drawing below, and how far away each pixel is only when the walls' own colour is added
	// (onWalls). An empty stage reads as black, and black adds nothing. (Modified 2026-12-08 for the AvP port: both were given only to the adding,
	// and only with onWalls.)
	IDirect3DTexture9 *const pictures[2] = { onSurfacesOnly ? SurfacePictures_Colour() : NULL, onWalls ? toyDepthTexture : NULL };

	for (DWORD i = 0; i < 2; i++)
	{
		device->SetTexture(3 + i, pictures[i]);
		device->SetSamplerState(3 + i, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		device->SetSamplerState(3 + i, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		device->SetSamplerState(3 + i, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(3 + i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(3 + i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	// Each drawing of this can at most double a pixel, and these rooms are dark enough that twice nothing much is still nothing much, so it brightens twice.
	// Over the real light (LAMPLOOK 1) it brightens once, at kShoulderLampOverARealLight of that, so the spot's flicker and its hot middle show on what
	// the real light lit, at most a quarter brighter there, where twice on their own they'd make it up to four times as bright (TRANSLUCENCY_BRIGHTEN
	// keeps what's there and adds that times the spot). The adding below then puts in no wall's own colour, as the real light lights the walls already
	// (onWalls is false for a real light), so it's only the spot's faint glow and the cone's haze, which light nothing. (Modified 2026-11-11
	// for the AvP port.)
	float const brighten[4] = { blendedOver ? strength * kShoulderLampOverARealLight : strength, 0.0f, 0.0f, wide };

	device->SetPixelShaderConstantF(0, brighten, 1);
	ChangeTranslucencyMode(TRANSLUCENCY_BRIGHTEN);
	device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(ORTHOVERTEX));

	if (!blendedOver)
	{
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(ORTHOVERTEX));
	}

	// This one adds, rather than multiplies, so it shows on black. Its third number is how much of each wall's own colour it adds: none over the real
	// light, which lights the walls itself (onWalls is false for a real light, but at LAMPLOOK 3). (Modified 2026-12-08 for the AvP port: it was 0, and
	// the colour picture was left out instead, which the spot needs now for where the surfaces are.)
	float const add[4] = { strength, 1.0f, onWalls ? 1.0f : 0.0f, wide };

	device->SetPixelShaderConstantF(0, add, 1);
	ChangeTranslucencyMode(TRANSLUCENCY_GLOWING);
	device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(ORTHOVERTEX));

	// The stages it borrowed, given back empty
	device->SetTexture(3, NULL);
	device->SetTexture(4, NULL);

	if (onWalls)
	{
		// The wet glint needs to know which way each pixel faces, which only the pictures can say
		if (SurfacePictures_Normal())
		{
			DrawLampGlint(strength, wide, aim, spot);
		}
	}

	ChangeZWriteEnable(ZWRITE_ENABLED);
#else
	DrawShoulderLampThroughTheSeam();
#endif   // USE_D3D9
}

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyRelease: lets a thing on the card go and forgets it; nothing for none.
template <class T> static void ToyRelease(T *&thing)
{
	if (thing)
	{
		thing->Release();
		thing = 0;
	}
}

// Called just before the device resets, which Direct3D won't do while these exist. They're made again when next needed.
// A copy of all the card's settings, to put back after the shadow pass. It's only made once, because making one every frame means asking for memory and
// copying everything into it. It holds on to whatever was set when it last took its copy, so it has to go before the device can be reset.
static IDirect3DStateBlock9 *savedCardSettings = 0;
#endif   // USE_D3D9

// The picture other marines' lamp beams are added up in, before it goes onto the screen once: see DrawLampBeams. Made when first needed, at the
// screen's size.
static IDirect3DTexture9 *lampBeamTexture = 0;
static IDirect3DTexture9 *editorDrawnTexture = 0;     // what the level editor's view has drawn (DrawTheSkyBehindTheEditor)
static IDirect3DSurface9 *editorDrawnSurface = 0;   // its target
static IDirect3DSurface9 *lampBeamSurface = 0;   // the beams' picture's target
static bool lampBeamPictureFailed = false;   // the card refused that picture

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ReleaseShadowPictures: lets the mask, the distance, the beams' and the editor's pictures go, with the surface pictures', the per-pixel
// lights' and the sun's, so they can be made again (and may be tried again).
static void ReleaseShadowPictures()
{
	ToyRelease(toyMaskSurface);
	ToyRelease(toyDepthSurface);
	ToyRelease(toyMaskTexture);
	ToyRelease(toyDepthTexture);
	ToyRelease(lampBeamSurface);
	ToyRelease(lampBeamTexture);
	ToyRelease(editorDrawnSurface);
	ToyRelease(editorDrawnTexture);
	SurfacePictures_Release();
	PixelLights_Release();
	SunLight_Release();
	toyTargetsFailed = false;
	lampBeamPictureFailed = false;
}

// ToyShadows_ReleaseTargets: lets go of everything the shadow pass keeps on the card (its saved settings, its pictures, the shoot tool's),
// before the card is reset.
void ToyShadows_ReleaseTargets()
{
	ToyRelease(savedCardSettings);
	ReleaseShadowPictures();
	ShadowShoot_ReleaseCardThings();
}
#endif   // USE_D3D9

// THE BACKDROP IS PAINTED, NOT CLEARED (2026-12-08). The backdrop, what shows where nothing is drawn, takes the sky's colour, which changes
// with the sky: through a running day, and in steps as an eclipse dims it. Clearing the window to that colour every frame
// (IDirect3DDevice9::Clear) grew the game's memory, below the game's own code. Measured on an NVIDIA RTX 4070 Laptop GPU, driver
// 32.0.16.1074 (the eclipse's leak runs, 2026-12-08): the sky's own colour, held for many frames and then stepping, climbed 0.72 to 0.78 MB
// a minute under a moving eclipse and 0.28 under a day's drifting sky; one colour always, two in turn every frame, or a new colour every
// frame grew nothing. What the driver does is not known, and this doesn't depend on it: the clear is to black, the one colour always, and
// the colour is painted over it as one flat rectangle with no picture, drawn as anything else is, its colour only numbers sent with its
// corners.
// box: that rectangle on the screen, or NULL for all the clear would have filled (the viewport). It writes the colour's red, green, blue
// and alpha, as the clear did, and nothing else: no depth, no blend, no fog. The card's settings are put back as they were, since the game
// keeps its own copy of them and wouldn't know. False, with nothing done, when the colour is black (the clear alone is that), there is
// nothing to fill, or the settings can't be kept (said once): the caller then clears in the colour, as before. A draw the card refuses
// clears in the colour here, also said once, so a log with neither line shows the paint ran
static bool backdropPaintToldNo = false;
static bool backdropDrawToldNo = false;   // a refused draw was said

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// PaintTheBackdrop: paints colour over the box (or the whole view) as a quad the card draws; false when there is nothing to fill or the
// settings cannot be kept, so the caller clears instead (see above).
static bool PaintTheBackdrop(LPDIRECT3DDEVICE9 device, int colour, const D3DRECT *box)
{
	D3DVIEWPORT9 view = {};

	if (!device || colour == 0 || FAILED(device->GetViewport(&view)))
	{
		return false;
	}

	float const left = box ? (float)box->x1 : (float)view.X;
	float const top = box ? (float)box->y1 : (float)view.Y;
	float const right = box ? (float)box->x2 : (float)view.X + (float)view.Width;
	float const bottom = box ? (float)box->y2 : (float)view.Y + (float)view.Height;

	if (!(right > left && bottom > top))
	{
		return false;
	}

	if (FAILED(savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings)))
	{
		if (!backdropPaintToldNo)
		{
			LogString("sky: the card's settings couldn't be kept to paint the backdrop, so it is cleared in its colour instead (said once)");
			backdropPaintToldNo = true;
		}

		return false;
	}

	// black first: the one colour the clear is ever asked for here (with a box, that part of the screen only)
	device->Clear(box ? 1 : 0, box, D3DCLEAR_TARGET, 0, 1.0f, 0);

	// a pixel's middle is on its whole number (Direct3D 9), so the edges are half a pixel before: the rectangle covers those pixels exactly
	struct BackdropCorner
	{
		float x, y, z, rhw;
		DWORD colour;
	};

	BackdropCorner const corners[4] =
	{
		{ left - 0.5f, top - 0.5f, 0.0f, 1.0f, (DWORD)colour },
		{ right - 0.5f, top - 0.5f, 0.0f, 1.0f, (DWORD)colour },
		{ left - 0.5f, bottom - 0.5f, 0.0f, 1.0f, (DWORD)colour },
		{ right - 0.5f, bottom - 0.5f, 0.0f, 1.0f, (DWORD)colour },
	};

	// the corners' colour as it is, alpha too, onto every pixel of the rectangle: no shader, no picture, nothing tested, mixed or fogged
	device->SetVertexShader(NULL);
	device->SetPixelShader(NULL);
	device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_DITHERENABLE, FALSE);
	device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);

	HRESULT const drawn = device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(BackdropCorner));

	savedCardSettings->Apply();

	// a card that wouldn't draw it gets the colour cleared, as before, so the backdrop is still right (said once)
	if (FAILED(drawn))
	{
		device->Clear(box ? 1 : 0, box, D3DCLEAR_TARGET, (D3DCOLOR)colour, 1.0f, 0);

		if (!backdropDrawToldNo)
		{
			LogString("sky: the card wouldn't draw the backdrop's rectangle, so it is cleared in its colour instead (said once)");
			backdropDrawToldNo = true;
		}
	}

	return true;
}

// THE SUN FOR THE WATER (added 2026-12-05 for the AvP port; AvPxWater_DrawOnCard, THE SUN ON THE WATER): the sun's numbers and its two pictures
// for this frame (SunLight_ForThisFrame). Asking can make the sun's pictures first, when the sun or the level has changed, and that draws with
// settings of its own and puts back only where the card draws to. The game keeps its own copy of the settings it has made and would not know,
// so everything is put back here as it was, as the sun's own pass does (DrawTheSun). false: no sun for the water this frame
static bool SunForTheWater(LPDIRECT3DDEVICE9 device, float *numbers, IDirect3DTexture9 **shadowPicture, IDirect3DTexture9 **skyPicture)
{
	if (!SunLight_IsOn() || FAILED(savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings)))
	{
		return false;
	}

	bool const got = SunLight_ForThisFrame(device, numbers, shadowPicture, skyPicture);

	savedCardSettings->Apply();
	return got;
}
#endif   // USE_D3D9

// THE SUN ON THE GUN (added 2026-12-06 for the AvP port; a first look: the gun and the hands were not lit by the sun). The sun's pass
// over the screen lights only what is in the surface pictures, and the gun and the hands are drawn after it, on a depth of their own, in
// none of them. So on a frame the sun lights the gun they are drawn with lightGun.vsh and lightGunSun.psh, which add the sun's light the
// way the sun's own pass adds it to a wall (avpx/shaders/hlsl/lightGunSun.psh says how). That frame is one the sun is drawn (SunIsDrawnThisFrame), in
// normal vision (the other visions light the gun their own way), with the two shaders there; a folder or a card without them draws the gun
// as it always was. Its numbers go in the sun's pass's own registers, c1 to c10 (avpx/shaders/hlsl/sunPass.fxh; SunLight_ForThisFrame), and its two
// pictures on samplers 4 and 5, read point by point to their edges, as the water reads them (THE SUN ON THE WATER); everything is put back
// after the gun
int const kGunSunConstants = 1;
int const kGunSunSamplers[2] = { 4, 5 };   // the stages of the sun's two pictures
static DWORD gunSunSamplerWas[2][5] = { { 0 } };   // their settings before, to put back
static bool gunSunPicturesOn = false;   // the pictures are on the card now
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
static D3DSAMPLERSTATETYPE const kGunSunSamplerStates[5] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };   // the five settings changed
static DWORD const kGunSunSamplerReading[5] = { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP };   // point by point, held at the edges
#endif   // USE_D3D9

// GunSunIsLitThisFrame: the sun's pass runs this frame, the view is the normal one, and lightGunSun.psh was made.
static bool GunSunIsLitThisFrame()
{
	return SunIsDrawnThisFrame() && CurrentVisionMode == VISION_MODE_NORMAL && d3d.lightGunSunEffect != kNullEffectID;
}

// For kshape.cpp's GunSunFacing: the way to the sun in the world, one unit long, when the sun lights the gun this frame; false, and nothing
// written, when it doesn't
bool GunSun_WayInTheWorld(float *way)
{
	if (!way || !GunSunIsLitThisFrame())
	{
		return false;
	}

	SunLight_WayNow(way);
	return true;
}

// Puts the sun's numbers and pictures on the card for lightGunSun.psh. With no pictures this frame (SunForTheWater), its colour is 0, so the
// shader adds nothing and reads no picture, and the gun is drawn as it always was. A black hole's colour is 0 too: it lights nothing
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// GunSun_PutOnTheCard: see above.
static void GunSun_PutOnTheCard(LPDIRECT3DDEVICE9 device)
{
	float numbers[kSunNumbers] = { 0.0f };
	IDirect3DTexture9 *shadows = 0, *sky = 0;

	gunSunPicturesOn = SunForTheWater(device, numbers, &shadows, &sky) && shadows && sky;

	if (!gunSunPicturesOn)
	{
		for (int i = 0; i < kSunNumbers; i++)
		{
			numbers[i] = 0.0f;
		}
	}

	device->SetPixelShaderConstantF(kGunSunConstants, numbers, kSunNumbers / 4);

	if (!gunSunPicturesOn)
	{
		return;
	}

	IDirect3DTexture9 *const pictures[2] = { shadows, sky };

	for (int k = 0; k < 2; k++)
	{
		device->SetTexture(kGunSunSamplers[k], pictures[k]);

		for (int n = 0; n < 5; n++)
		{
			device->GetSamplerState(kGunSunSamplers[k], kGunSunSamplerStates[n], &gunSunSamplerWas[k][n]);
			device->SetSamplerState(kGunSunSamplers[k], kGunSunSamplerStates[n], kGunSunSamplerReading[n]);
		}
	}
}

// Takes the pictures off again, and puts the two samplers back as they were
static void GunSun_TakeOffTheCard(LPDIRECT3DDEVICE9 device)
{
	if (!gunSunPicturesOn)
	{
		return;
	}

	for (int k = 0; k < 2; k++)
	{
		device->SetTexture(kGunSunSamplers[k], NULL);

		for (int n = 0; n < 5; n++)
		{
			device->SetSamplerState(kGunSunSamplers[k], kGunSunSamplerStates[n], gunSunSamplerWas[k][n]);
		}
	}

	gunSunPicturesOn = false;
}
#else   // any other renderer (added 2026-12-15 for the AvP port): the same, through the renderer's whole-screen passes' calls (render_seam.h),
	// which set a pixel shader's registers and read a picture on a stage point by point and held at its edges, as the two samplers are set above
static void GunSun_PutOnTheCardThroughTheSeam()
{
	float numbers[kSunNumbers] = { 0.0f };
	IDirect3DTexture9 *shadows = 0, *sky = 0;

	// making the sun's pictures, when the sun or the level has changed, puts back every setting it changes (render_gl_sun_pictures.cpp)
	gunSunPicturesOn = SunLight_IsOn() && SunLight_ForThisFrame(0, numbers, &shadows, &sky) && shadows && sky;

	if (!gunSunPicturesOn)
	{
		for (int i = 0; i < kSunNumbers; i++)
		{
			numbers[i] = 0.0f;
		}
	}

	RenderBackend &passes = RenderSeam_ScreenPasses();

	passes.ScreenConstants(kGunSunConstants, numbers, kSunNumbers / 4);

	if (!gunSunPicturesOn)
	{
		return;
	}

	passes.ScreenPicture(kGunSunSamplers[0], SunPictures_ForThePasses(kSunPictureShadow));
	passes.ScreenPicture(kGunSunSamplers[1], SunPictures_ForThePasses(kSunPictureSky));
}

// Takes the two pictures off their stages again: the game's own pictures there are read again
static void GunSun_TakeOffTheCardThroughTheSeam()
{
	if (!gunSunPicturesOn)
	{
		return;
	}

	for (int k = 0; k < 2; k++)
	{
		R_StraightTakePictureOff((uint32_t)kGunSunSamplers[k]);
	}

	gunSunPicturesOn = false;
}
#endif   // USE_D3D9

// Other marines' lamp beams: see lamp_volume.h. Each is a faint shape, its light at its corners. The walls hide it where they're nearer, and it
// writes no depth, so things behind it still show. A frame with no lamp shown leaves here at once, so it's drawn exactly as before. Every setting
// of the card it changes is put back afterwards.
//
// WHERE BEAMS CROSS. Added straight onto the screen, two beams crossing would add up to twice as bright, and they must not. The
// screen itself has nowhere to count how much has been added already, so the beams are added up in a picture of their own first. That picture
// stops at its brightest, which stands for kLampVolumeMostTogether, and then it's added onto the screen once. If the card can't make the
// picture, the beams go straight onto the screen as before, crossing beams add up, and the log says so once.
int LampBeams_Count();
int LampBeams_Make(int which, LampVolumeVertex *vertices, unsigned short *indices, int *first);   // kshape.cpp: one beam's shape for drawing
int LampBeams_WallsKept();   // kshape.cpp: the walls kept for the beams
int LampBeams_WallsLeftOut();   // kshape.cpp: and those left out

// Makes the beams' picture the size of the screen, if it isn't already. It shares the game's depth buffer, so that walls hide beams in it the same
// way, and a card needs that to be at least as big, with neither of them anti-aliased. False if any of that isn't so.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// LampBeams_MakePicture: see above.
static bool LampBeams_MakePicture(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *screen)
{
	D3DSURFACE_DESC screenSize, pictureSize, depthSize;

	if (FAILED(screen->GetDesc(&screenSize)))
	{
		return false;
	}

	// The screen has changed size since it was made
	if (lampBeamSurface && (FAILED(lampBeamSurface->GetDesc(&pictureSize)) || pictureSize.Width != screenSize.Width || pictureSize.Height != screenSize.Height))
	{
		ToyRelease(lampBeamSurface);
		ToyRelease(lampBeamTexture);
	}

	if (lampBeamSurface)
	{
		return true;
	}

	if (lampBeamPictureFailed)
	{
		return false;
	}

	IDirect3DSurface9 *depth = 0;
	bool const depthFits = SUCCEEDED(device->GetDepthStencilSurface(&depth)) && SUCCEEDED(depth->GetDesc(&depthSize))
		&& depthSize.Width >= screenSize.Width && depthSize.Height >= screenSize.Height
		&& depthSize.MultiSampleType == D3DMULTISAMPLE_NONE && screenSize.MultiSampleType == D3DMULTISAMPLE_NONE;

	ToyRelease(depth);

	// Made into these first, and only kept once both are there, so a failure never leaves half a picture behind
	IDirect3DTexture9 *texture = 0;
	IDirect3DSurface9 *surface = 0;

	if (depthFits && SUCCEEDED(device->CreateTexture(screenSize.Width, screenSize.Height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &texture, NULL)))
	{
		if (SUCCEEDED(texture->GetSurfaceLevel(0, &surface)))
		{
			lampBeamTexture = texture;
			lampBeamSurface = surface;
			return true;
		}

		texture->Release();
	}

	lampBeamPictureFailed = true;
	LogString("lamp beams: the card couldn't make the picture they're added up in, so they go straight onto the screen, and where two cross they add up");
	return false;
}

// The beams' picture, added onto the whole screen once, pixel for pixel, in the lamp's colour at the most the beams may add together
static void LampBeams_AddPictureToScreen(LPDIRECT3DDEVICE9 device, int red, int green, int blue)
{
	struct PictureCorner
	{
		float x, y, z, rhw;
		float u, v;
	};

	D3DSURFACE_DESC size;

	if (FAILED(lampBeamSurface->GetDesc(&size)))
	{
		return;
	}

	// Half a pixel back, which is how Direct3D 9 lines a picture's pixels up with the screen's
	float const w = (float)size.Width - 0.5f, h = (float)size.Height - 0.5f;

	PictureCorner const quad[4] =
	{
		{ -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
		{ w,     -0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
		{ -0.5f, h,     0.0f, 1.0f, 0.0f, 1.0f },
		{ w,     h,     0.0f, 1.0f, 1.0f, 1.0f },
	};

	int const most[3] = { (int)(red * kLampVolumeMostTogether + 0.5f), (int)(green * kLampVolumeMostTogether + 0.5f), (int)(blue * kLampVolumeMostTogether + 0.5f) };

	device->SetVertexShader(NULL);
	device->SetPixelShader(NULL);
	device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
	device->SetTexture(0, lampBeamTexture);
	device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	device->SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(255, most[0], most[1], most[2]));
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);

	device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(PictureCorner));
}
#endif   // USE_D3D9

// DrawLampBeams: the other marines' lamps' beams: each beam's shape drawn into the beams' picture, which is then added onto the screen
// once (straight onto the screen when the card cannot make the picture; see above).
static void DrawLampBeams()
{
#ifdef USE_D3D9   // Direct3D 9's own drawing; any other renderer's is RenderEffects_DrawLampBeams (render_effects.cpp), in the #else below
	if (LampBeams_Count() == 0)
	{
		return;
	}

	ProcessorStageClock clock(kProcessorLampBeams);

	FrameTiming_CountLampBeams(LampBeams_Count(), LampBeams_WallsKept(), LampBeams_WallsLeftOut());

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	// A run with no screen (-renderheadless) has no card whose settings could be kept, so no beam is drawn, as for a card that refuses.
	// Added 2026-12-15 for the AvP port.
	if (Headless)
	{
		return;
	}

	if (FAILED(savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings)))
	{
		return;
	}

	// The screen, to go back to after the beams' picture. The card's saved settings don't hold which picture is being drawn on.
	IDirect3DSurface9 *screen = 0;
	D3DVIEWPORT9 view;

	if (FAILED(device->GetRenderTarget(0, &screen)))
	{
		return;
	}

	if (FAILED(device->GetViewport(&view)))
	{
		ToyRelease(screen);
		return;
	}

	bool usingThePicture = false;

	// The same drawing the shadows' shapes use, with its colour from the corners and no texture, but added onto the picture
	ToySetVolumeProgram(device);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	// The lamp's own colour, as the player's shoulder lamp has it: see shoulder_lamp.h
	int const red = kShoulderLampRed * 255 / 65536, green = kShoulderLampGreen * 255 / 65536, blue = kShoulderLampBlue * 255 / 65536;

	for (int beam = 0; beam < LampBeams_Count(); beam++)
	{
		LampVolumeVertex shape[kLampVolumeVertices];
		unsigned short indices[kLampVolumeTriangles * 3];
		int first = 0;
		int const triangles = LampBeams_Make(beam, shape, indices, &first);

		if (triangles <= 0 || first < 0 || first + triangles > kLampVolumeTriangles)
		{
			continue;
		}

		// The first beam that has something to draw starts the picture, empty, with the screen's own view of it. Going over to a picture sets the
		// view to the whole of it, which is why it's cleared before the view is put back.
		if (!usingThePicture && LampBeams_MakePicture(device, screen) && SUCCEEDED(device->SetRenderTarget(0, lampBeamSurface)))
		{
			device->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_ARGB(0, 0, 0, 0), 1.0f, 0);
			device->SetViewport(&view);
			usingThePicture = true;
		}

		D3DLVERTEX corners[kLampVolumeVertices];

		for (int i = 0; i < kLampVolumeVertices; i++)
		{
			// How much light is added comes in as the corner's alpha, from 0 to 255. In the picture it's white, and a share of the most all the
			// beams may add together, so that the picture's brightest is that most. Straight onto the screen it's the lamp's colour, and a share of all of it.
			float const share = usingThePicture ? shape[i].strength / kLampVolumeMostTogether : shape[i].strength;
			int const alpha = (int)(share * 255.0f + 0.5f);

			corners[i].x = shape[i].place[0];
			corners[i].y = shape[i].place[1];
			corners[i].z = shape[i].place[2];
			corners[i].color = usingThePicture ? D3DCOLOR_ARGB(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha, 255, 255, 255)
				: D3DCOLOR_ARGB(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha, red, green, blue);
			corners[i].specular = 0;
			corners[i].u = 0.0f;
			corners[i].v = 0.0f;
		}

		device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, kLampVolumeVertices, triangles, indices + first * 3, D3DFMT_INDEX16, corners, sizeof(D3DLVERTEX));
	}

	if (usingThePicture)
	{
		device->SetRenderTarget(0, screen);
		device->SetViewport(&view);
		LampBeams_AddPictureToScreen(device, red, green, blue);
	}

	ToyRelease(screen);
	savedCardSettings->Apply();
#else
	RenderEffects_DrawLampBeams();   // added 2026-12-15 for the AvP port
#endif   // USE_D3D9
}

// The mask is added to many times, in small amounts, so eight bits would round them away. A float picture is better, but only if
// the card can blend on one. Failing that, it's the old picture: it still works, with slightly rougher soft edges.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyBestMaskFormat: the mask's picture format: a float one the card can blend on when there is one, else 8 bits a colour (see
// above).
static D3DFORMAT ToyBestMaskFormat(LPDIRECT3DDEVICE9 device)
{
	static D3DFORMAT const wanted[2] = { D3DFMT_R16F, D3DFMT_A16B16G16R16F };

	D3DFORMAT chosen = D3DFMT_A8R8G8B8;
	IDirect3D9 *direct3D = 0;
	D3DDEVICE_CREATION_PARAMETERS created;
	D3DDISPLAYMODE mode;

	if (SUCCEEDED(device->GetDirect3D(&direct3D)))
	{
		if (SUCCEEDED(device->GetCreationParameters(&created)) && SUCCEEDED(device->GetDisplayMode(0, &mode)))
		{
			for (int i = 1; i >= 0; i--)
			{
				if (!ShadowsPretendNoFloatBlend && direct3D->CheckDeviceFormat(created.AdapterOrdinal, created.DeviceType, mode.Format,
					D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING, D3DRTYPE_TEXTURE, wanted[i]) == D3D_OK)
				{
					chosen = wanted[i];
				}
			}
		}

		direct3D->Release();
	}

	LogString(chosen == D3DFMT_R16F ? "toy-shadows: the mask is one 16-bit float"
		: chosen == D3DFMT_A16B16G16R16F ? "toy-shadows: the mask is four 16-bit floats"
		: "toy-shadows: the card can't blend on a float picture, so the mask stays 8 bits");

	return chosen;
}

// ToyMakeTargets: makes the mask and the distance pictures the size of the screen when they are not there yet; false when the card
// refuses (and it is not asked again).
static bool ToyMakeTargets(LPDIRECT3DDEVICE9 device)
{
	if (toyMaskSurface && toyDepthSurface)
	{
		return true;
	}

	if (toyTargetsFailed)
	{
		return false;
	}

	IDirect3DSurface9 *screen = 0;
	D3DSURFACE_DESC size;

	if (FAILED(device->GetRenderTarget(0, &screen)))
	{
		toyTargetsFailed = true;
		return false;
	}

	HRESULT const measured = screen->GetDesc(&size);
	screen->Release();

	if (FAILED(measured)
		|| FAILED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, ToyBestMaskFormat(device), D3DPOOL_DEFAULT, &toyMaskTexture, NULL))
		|| FAILED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &toyDepthTexture, NULL))
		|| FAILED(toyMaskTexture->GetSurfaceLevel(0, &toyMaskSurface))
		|| FAILED(toyDepthTexture->GetSurfaceLevel(0, &toyDepthSurface)))
	{
		// Only the pictures: this can happen partway through the shadow pass, which still has to put the card's settings back when it ends.
		ReleaseShadowPictures();
		toyTargetsFailed = true;
		LogString("toy-shadows: couldn't make the pictures for soft edges, so shadow edges stay hard");
		return false;
	}

	return true;
}

// Draws the surface pictures, which also write down how far away each pixel is. They're the same surfaces the game has just drawn, so they go
// a hair nearer, or rounding would leave specks of them behind the game's own. The hair is a fixed number of the depth buffer's steps, about 17, and
// doesn't grow with a surface's slant. In the world it does grow: it's 1.6 units at 10 metres, 56 at 60 and 156 at 100. Depth isn't written here, so of
// two polygons that both pass, the last drawn wins, and a wider margin lets the wrong one win along the line where two surfaces meet. So far away,
// the pictures can hold the wrong polygon's normal near a crease. -shadowbiassteps tries a smaller hair. Says false if nothing was drawn.
// addToWhatIsThere keeps the walls a list drawn early put there this frame (KeepTheWallsOfAnEarlyDrawing) and draws over them.
static bool ToyDrawPictures(LPDIRECT3DDEVICE9 device, const float *worldAxes, bool useStatic, bool backwards = false, bool addToWhatIsThere = false)
{
	ToySetVolumeState(device);

	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, ShadowSurfaceBias);

	bool const drawn = SurfacePictures_Draw(device, toyDepthSurface, worldAxes, Lighting_UsesMaps(LightingNow), useStatic, MainDrawUsesHeights(), backwards,
	                                       addToWhatIsThere);

	ToySetFloatState(device, D3DRS_DEPTHBIAS, 0.0f);

	return drawn;
}
#endif   // USE_D3D9

// -staticsurface: the walls in the surface pictures come from the fixed buffer. -staticcompare: the same, and a report frame also draws the pictures
// the old way and compares every pixel, which makes that frame wait for the card, so it's only for checking. Off is the old route. It stays
// off by default until the comparison has been seen to come out clean in the game.
int StaticSurfaceOn = 0;
int StaticSurfaceCompare = 0;   // -staticcompare: both routes on a report frame, compared pixel by pixel
int StaticCompareDropsHalf = 0;   // -staticcomparedrop, with -dev. A comparison that has never found anything hasn't shown it can, so this breaks the new route on purpose, only on the frames being compared. Holes are the right answer then
extern int StaticSceneOn;   // avpx/renderer/direct3d9/static_scene.cpp: -staticscene

// Can the walls come from the fixed buffer on this frame, as far as the shadows go? Only in the real picture, with lights added per pixel, because the other
// views draw things the buffer doesn't hold. A frame that's being compared needs the old route, to have something to compare with.
bool StaticScene_ViewAllows()
{
	return ToyShadowsLightsByPixel && ToyShadowsMode == kToyViewFinal && !(StaticSurfaceCompare && ShadowReportIsDue()) && LightingNow != kLightingRelief;
}

// kMostFrameRanges: the most parts of the fixed buffer one frame draws; frameRanges holds them.
static const int kMostFrameRanges = 16384;
static StaticRange frameRanges[kMostFrameRanges];   // this frame's parts
static int numFrameRanges = 0;   // how many

// Works out which parts of the fixed buffer this frame draws, and whether it can use them. Every module the frame drew has to be in the list, or its
// polygons would vanish from the pictures. So if there's any doubt, the answer is no, and the old route draws everything.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ChooseStaticRoute: see above.
static bool ChooseStaticRoute()
{
	numFrameRanges = 0;

	// these three move corners or flip the view in ways the buffer doesn't know about
	if ((!StaticSurfaceOn && !StaticSurfaceCompare && !StaticScene_TookAny()) || !StaticLevel_Ready() || !SurfaceStatic_Ready()
		|| MIRROR_CHEATMODE || TRIPTASTIC_CHEATMODE || UNDERWATER_CHEATMODE || LightingNow == kLightingRelief)
	{
		return false;
	}

	int numModules = 0;
	int const *modules = SurfaceNormals_ModulesDrawn(&numModules);

	if (numModules > kMostModulesInAFrame)
	{
		return false;
	}

	for (int i = 0; i < numModules; i++)
	{
		int count = 0;
		StaticRange const *ranges = StaticLevel_RangesOf(modules[i], &count);

		if (count > kMostFrameRanges - numFrameRanges)
		{
			return false;
		}

		for (int range = 0; range < count; range++)
		{
			frameRanges[numFrameRanges++] = ranges[range];
		}
	}

	// a card can have a limit on how many triangles one draw can hold
	static uint32_t mostTriangles = 0;

	if (!mostTriangles)
	{
		D3DCAPS9 caps;
		mostTriangles = SUCCEEDED(d3d.lpD3DDevice->GetDeviceCaps(&caps)) ? caps.MaxPrimitiveCount : 65535;
	}

	numFrameRanges = StaticFrame_SortAndJoin(frameRanges, numFrameRanges, mostTriangles);
	SurfaceStatic_SetFrame(frameRanges, numFrameRanges);
	return true;
}

// A picture read back into memory. It's given back when this goes.
class PictureInMemory
{
public:
	// Holds no picture yet.
	PictureInMemory() : copy(0), bits(0), pitch(0)
	{
		memset(&description, 0, sizeof(description));
	}

	~PictureInMemory()   // lets the copy go, unlocked first
	{
		if (bits)
		{
			copy->UnlockRect();
		}

		if (copy)
		{
			copy->Release();
		}
	}

	bool Read(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *picture)   // copies the picture into memory and locks it to read; false when the card refuses
	{
		D3DLOCKED_RECT locked;

		if (FAILED(picture->GetDesc(&description))
			|| FAILED(device->CreateOffscreenPlainSurface(description.Width, description.Height, description.Format, D3DPOOL_SYSTEMMEM, &copy, NULL))
			|| FAILED(device->GetRenderTargetData(picture, copy))
			|| FAILED(copy->LockRect(&locked, NULL, D3DLOCK_READONLY)))
		{
			return false;
		}

		bits = (uint8_t const *)locked.pBits;
		pitch = (uint32_t)locked.Pitch;
		return true;
	}

	IDirect3DSurface9 *copy;
	uint8_t const *bits;
	uint32_t pitch;
	D3DSURFACE_DESC description;
};

// One route's pictures, read back. The two picture textures come from surface_pictures.cpp.
struct RoutePictures
{
	PictureInMemory distance, normal, colour;

	bool Read(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *distancePicture)   // reads the three pictures; false unless all three were read
	{
		IDirect3DSurface9 *normalPicture = 0;
		IDirect3DSurface9 *colourPicture = 0;
		bool worked = false;

		if (SUCCEEDED(SurfacePictures_Normal()->GetSurfaceLevel(0, &normalPicture)) && SUCCEEDED(SurfacePictures_Colour()->GetSurfaceLevel(0, &colourPicture)))
		{
			worked = distance.Read(device, distancePicture) && normal.Read(device, normalPicture) && colour.Read(device, colourPicture);
		}

		if (normalPicture)
		{
			normalPicture->Release();
		}

		if (colourPicture)
		{
			colourPicture->Release();
		}

		return worked;
	}

	SurfacePicturesInMemory InMemory() const   // the three as the comparison reads them
	{
		SurfacePicturesInMemory pictures = { distance.bits, normal.bits, colour.bits, distance.pitch, normal.pitch, colour.pitch };
		return pictures;
	}
};
#endif   // USE_D3D9

// See hudson_vision.h. Reads what's drawn now, and doesn't draw anything or change what the card is doing.
bool SurfacePictures_LookAtThisFrame(HudsonVisionCounts *counts, HudsonVisionView *view)
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	RoutePictures pictures;

	if (!toyDepthSurface || !SurfacePictures_Normal() || !SurfacePictures_Colour() || !pictures.Read(d3d.lpD3DDevice, toyDepthSurface))
	{
		return false;
	}

	view->width = (int)pictures.colour.description.Width;
	view->height = (int)pictures.colour.description.Height;
	view->projection11 = d3d.matProjection._11;
	view->projection22 = d3d.matProjection._22;
	ToyShadows_ViewMatrix(view->view);
	view->shadows = visionShadows;

	HudsonVision_Count(pictures.InMemory(), pictures.colour.description.Width, pictures.colour.description.Height, pictures.normal.description.Format == D3DFMT_A2R10G10B10, counts);

	// Only if there's something to compare. Reading the screen stops the game for a moment too. A screen of another shape of pixel can't be read this way, and then there's just nothing to say.
	view->screenPixels = 0;

	IDirect3DSurface9 *screen = 0;

	if (counts->samples > 0 && SUCCEEDED(d3d.lpD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)))
	{
		PictureInMemory finished;

		if (finished.Read(d3d.lpD3DDevice, screen) && (finished.description.Format == D3DFMT_X8R8G8B8 || finished.description.Format == D3DFMT_A8R8G8B8))
		{
			for (int i = 0; i < counts->samples; i++)
			{
				if (HudsonVision_ScreenAt(finished.bits, finished.pitch, (int)finished.description.Width, (int)finished.description.Height, counts->sampleX[i], counts->sampleY[i], &view->screen[view->screenPixels]))
				{
					view->screenPixels++;
				}
			}
		}

		screen->Release();
	}

	return true;
#else
	return false;
#endif   // USE_D3D9
}

// Two empty pictures match perfectly, so a line of zeros only means something if there was a surface to compare. An error goes in the log, so that this can't be read as a pass.
static void SayIfNothingWasCompared(const char *which, int frame, const PictureDifferences &differences)
{
	if (differences.pixelsWithSurface > 0)
	{
		return;
	}

	char line[160] = { 0 };

	_snprintf(line, sizeof(line) - 1, "%s: frame %d: the old route drew nothing, so its zeros prove nothing", which, frame);
	LogErrorString(line);
}

// Says whereabouts two pictures differ, so that someone can go and look. Colours are written the way a web page writes them.
static void SayWhereTheyDiffer(const char *which, int frame, const char *how, const WhereTheyDiffer &where)
{
	if (!where.pixels)
	{
		return;
	}

	char line[300] = { 0 };

	_snprintf(line, sizeof(line) - 1, "%s: frame %d: %d pixels differ %s, %d of them solid, between %d %d and %d %d. The first is at %d %d, where colour %06X became %06X and distance %.2f became %.2f",
		which, frame, where.pixels, how, where.solidPixels, where.left, where.top, where.right, where.bottom, where.firstX, where.firstY,
		(unsigned int)where.firstColourBefore, (unsigned int)where.firstColourAfter, where.firstDistanceBefore, where.firstDistanceAfter);
	LogString(line);
}

// The routes differ on this frame. Is that the new route drawing something else, or two polygons tying, with each route keeping a different one? Drawing the
// old route again with every polygon in the opposite order tells them apart: see TIES in static_frame.cpp.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// SayWhetherTheRoutesDifferOnTies: see above.
static void SayWhetherTheRoutesDifferOnTies(LPDIRECT3DDEVICE9 device, const float *worldAxes, int frame, const RoutePictures &oldRoute, const RoutePictures &newRoute)
{
	RoutePictures backwards;
	bool const drawn = ToyDrawPictures(device, worldAxes, false, true) && backwards.Read(device, toyDepthSurface);

	device->SetRenderTarget(0, toyDepthSurface);
	device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);

	char line[200] = { 0 };

	if (!drawn)
	{
		_snprintf(line, sizeof(line) - 1, "static compare: frame %d: couldn't read the backwards pictures, so nothing's known about ties", frame);
		LogString(line);
		return;
	}

	TiesBetweenPolygons ties;

	StaticFrame_SplitByTies(oldRoute.InMemory(), newRoute.InMemory(), backwards.InMemory(), oldRoute.colour.description.Width, oldRoute.colour.description.Height,
		oldRoute.normal.description.Format == D3DFMT_A2R10G10B10, &ties);

	_snprintf(line, sizeof(line) - 1, "static compare: frame %d: %d pixels hold a tie, because the old route's own pictures change when it draws backwards. On a tie %d differ, and off one %d",
		frame, ties.pixelsThatTie, ties.onATie.pixels, ties.notOnATie.pixels);
	LogString(line);

	SayWhereTheyDiffer("static compare", frame, "on a tie", ties.onATie);
	SayWhereTheyDiffer("static compare", frame, "off a tie", ties.notOnATie);
}

// Draws the pictures both ways and compares them. Whatever's left in the pictures after this, the caller draws them again.
static void CompareSurfaceRoutes(LPDIRECT3DDEVICE9 device, const float *worldAxes, int frame)
{
	RoutePictures oldRoute, newRoute;

	device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);
	bool const oldDrawn = ToyDrawPictures(device, worldAxes, false) && oldRoute.Read(device, toyDepthSurface);

	device->SetRenderTarget(0, toyDepthSurface);
	device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);
	bool const newDrawn = ToyDrawPictures(device, worldAxes, true) && newRoute.Read(device, toyDepthSurface);

	device->SetRenderTarget(0, toyDepthSurface);
	device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);

	char line[300] = { 0 };

	if (!oldDrawn || !newDrawn)
	{
		_snprintf(line, sizeof(line) - 1, "static compare: frame %d: couldn't read the pictures back, so nothing was compared", frame);
		LogString(line);
		return;
	}

	PictureDifferences differences;
	StaticFrame_Compare(oldRoute.InMemory(), newRoute.InMemory(), oldRoute.colour.description.Width, oldRoute.colour.description.Height,
		oldRoute.normal.description.Format == D3DFMT_A2R10G10B10, &differences);

	_snprintf(line, sizeof(line) - 1,
		"static compare: frame %d, %d pixels, %d with a surface, %d ranges: %d holes in the new route, %d only in the new route, %d colours changed, %d normals changed, %d distances changed, largest change %.2f, largest colour step %d",
		frame, differences.pixelsCompared, differences.pixelsWithSurface, numFrameRanges, differences.holesInNew, differences.extraInNew, differences.colourChanged,
		differences.normalChanged, differences.distanceChanged, differences.largestDistanceChange, differences.largestColourStep);
	LogString(line);
	SayIfNothingWasCompared("static compare", frame, differences);

	if (differences.holesInNew || differences.extraInNew || differences.colourChanged || differences.normalChanged || differences.distanceChanged)
	{
		SayWhetherTheRoutesDifferOnTies(device, worldAxes, frame, oldRoute, newRoute);
	}
}

// Draws just the walls that are in the fixed buffer, both ways, each with a depth buffer of its own, and compares them. It has to run on a frame that went the
// old way, so that the game's own polygons are there to compare with, so it says that its frame is no good for timing.
static void CompareSceneRoutes(LPDIRECT3DDEVICE9 device, int frame)
{
	D3DSURFACE_DESC size;
	IDirect3DSurface9 *gameDepth = 0;
	IDirect3DSurface9 *ownDepth = 0;
	char line[300] = { 0 };

	if (FAILED(toyDepthSurface->GetDesc(&size)) || FAILED(device->GetDepthStencilSurface(&gameDepth))
		|| FAILED(device->CreateDepthStencilSurface(size.Width, size.Height, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &ownDepth, NULL)))
	{
		if (gameDepth)
		{
			gameDepth->Release();
		}

		LogString("static scene compare: couldn't make a depth buffer, so nothing was compared");
		return;
	}

	RoutePictures oldRoute, newRoute;

	device->SetDepthStencilSurface(ownDepth);
	ToySetVolumeState(device);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);

	bool const oldDrawn = SurfacePictures_DrawWalls(device, toyDepthSurface, false) && oldRoute.Read(device, toyDepthSurface);
	bool const newDrawn = SurfacePictures_DrawWalls(device, toyDepthSurface, true) && newRoute.Read(device, toyDepthSurface);

	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetDepthStencilSurface(gameDepth);
	gameDepth->Release();
	ownDepth->Release();

	device->SetRenderTarget(0, toyDepthSurface);
	device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);

	if (!oldDrawn || !newDrawn)
	{
		_snprintf(line, sizeof(line) - 1, "static scene compare: frame %d: couldn't read the pictures back, so nothing was compared", frame);
		LogString(line);
		return;
	}

	PictureDifferences differences;
	StaticFrame_Compare(oldRoute.InMemory(), newRoute.InMemory(), oldRoute.colour.description.Width, oldRoute.colour.description.Height,
		oldRoute.normal.description.Format == D3DFMT_A2R10G10B10, &differences);

	_snprintf(line, sizeof(line) - 1,
		"static scene compare: frame %d (drawn the old way, so its timings don't count), %d pixels, %d with a surface: %d holes in the new route, %d only in the new route, %d colours changed, %d distances changed, the largest by %.2f, the largest colour step %d",
		frame, differences.pixelsCompared, differences.pixelsWithSurface, differences.holesInNew, differences.extraInNew, differences.colourChanged, differences.distanceChanged, differences.largestDistanceChange, differences.largestColourStep);
	LogString(line);
	SayIfNothingWasCompared("static scene compare", frame, differences);

	WhereTheyDiffer where;

	StaticFrame_WhereTheyDiffer(oldRoute.InMemory(), newRoute.InMemory(), oldRoute.colour.description.Width, oldRoute.colour.description.Height,
		oldRoute.normal.description.Format == D3DFMT_A2R10G10B10, &where);
	SayWhereTheyDiffer("static scene compare", frame, "here", where);
}

// There are two ways to show a shadow. If this card can do everything below, the surface pictures are drawn and every light reads them. Chosen live lights then
// leave the game's lighting to be added per pixel, unless LIGHTING is on Gouraud, which keeps them there and only shades them through the mask. If the card
// can't, the game keeps all its lights, and each light darkens the pixels it can't reach by a flat share. This one test decides which way a card can go.
static bool ToyPicturesCanRun(LPDIRECT3DDEVICE9 device)
{
	return d3d.shadowBlurEffect != kNullEffectID && PixelLights_Ready(device) && ToyMakeTargets(device);
}

// The wet glint where the painted lamp lands. It reads pictures on stages the game's own drawing uses, so everything is put back exactly as it was, because the game caches its render states.
static void DrawLampGlint(float strength, float wide, const float *aim, const float *spot)
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	float const *const from = ShoulderLamp_PlaceFromEyes();

	// The lamp's place beside his eyes has "up" the game's way round, which is down in the space of the light list
	float const numbers[4 * 4] =
	{
		strength, 0.0f, 0.0f, wide,
		aim[0], aim[1], 0.0f, 0.0f,
		spot[0], spot[1], spot[2], spot[3],   // .w: the spot's half-distance, so the glint falls away as its spot does (R-LAMP-1, modified 2026-11-14)
		from[0], -from[1], from[2], 0.0f,
	};

	if (SUCCEEDED(savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings)))
	{
		PixelLights_AddLampGlint(device, toyDepthTexture, numbers);
		savedCardSettings->Apply();
	}
}

// THE WALLS OF A LIST DRAWN EARLY (added 2026-12-06 for the AvP port). The surface pictures are drawn from what the main list holds
// (SurfacePictures_Draw), in the frame's last drawing. A list drawn before the end of the frame, because it was full (FlushLists), takes its
// walls with it, so they never reach the pictures: the sun's pass and the black hole's read a pixel with nothing in the pictures as the sky
// (lightSun.psh, lightHole.psh) and drew the sky over those walls, and no light or shadow added per pixel reached them. The level editor's
// Strategy view, which can draw the whole level, did that on every frame. A run of the game built from avpx_main on 2026-12-06, the black
// hole's control run on genshd1, drew no list early (its shadow pass reports: 0 early flushes up to frame 1,200), but a game frame whose
// list fills up while its pictures are due is drawn early the same way, and keeps its walls the same way.
// So such a list puts its walls into the pictures before it goes (KeepTheWallsOfAnEarlyDrawing, below), and the frame's later drawings add
// to them. This says whether the frame's pictures may be drawn at its end: by the shadow pass in the views that darken (ToyShadows_Draw),
// or for the lamp or the sun (DrawSurfacePicturesForTheLamp), on a card that can, with the polygons' normals written this frame.
// THE LAMP'S PART (modified 2026-12-08 for the AvP port): in a game frame the world's lists go out (AvpShowViews) before the HUD asks for
// the lamp (MaintainHUD), so "was it asked for?" is still no when a list is drawn early, and with the lamp on in the classic look those
// walls were never lit. "Could it be drawn?" is known by then: the lamp's switch, which within a frame only its key changes, read while
// the game is updated before the world is drawn, and whether the player could have one when last asked. Two frames are left over:
// - the player stops being a marine who's alive: this says yes and the frame's own answer is no, so the walls are kept for a lamp that
//   isn't drawn, which costs that one frame a drawing and changes nothing on the screen;
// - in the classic look, the lamp's key turns the lamp on: this says yes, as the frame's own answer does, but the frame's first list was
//   opened (LockExecuteBuffer) before the key was read, with the lamp still off, so it has no normals, and if it's drawn early its walls
//   can't be kept, and the shadow pass's report counts them. The lists opened after it have them, so only that list's walls miss the
//   lamp, on that one frame.
static bool SurfacePicturesMayBeDrawnThisFrame(LPDIRECT3DDEVICE9 device)
{
	bool const shadowPassDrawsThem = ToyShadowsMode == kToyViewFinal || ToyShadowsMode == kToyViewMask || ToyShadowsMode == kViewNormals;
	bool const lampOrSunDrawsThem = ShoulderLamp_CouldBeDrawn() || SunIsDrawnThisFrame();

	return (shadowPassDrawsThem || lampOrSunDrawsThem) && surfaceNormalsWereWrittenThisFrame && device && ToyPicturesCanRun(device);
}
#else   // any other renderer: the same question, answered with its own pictures
// The shadow pass's views take the pictures only where the renderer's shadows do (ShadowMarks_PicturesCanRun, shadow_marks.h), and the lamp and the sun when they are on this frame
static bool SurfacePicturesMayBeDrawnThisFrame(LPDIRECT3DDEVICE9)
{
	bool const shadowPassDrawsThem = (ToyShadowsMode == kToyViewFinal || ToyShadowsMode == kToyViewMask || ToyShadowsMode == kViewNormals) && ShadowMarks_PicturesCanRun();
	bool const lampOrSunDrawsThem = ShoulderLamp_CouldBeDrawn() || SunIsDrawnThisFrame();

	return (shadowPassDrawsThem || lampOrSunDrawsThem) && surfaceNormalsWereWrittenThisFrame && ToyMakeTargetsGL();
}
#endif   // USE_D3D9

// Puts the walls of a list drawn early into the surface pictures: its solid polygons, drawn the way the frame's last drawing draws them
// (ToyDrawPictures), once they are in the depth buffer, so that at each pixel only the nearest is kept. The frame's first such list clears
// the pictures, and every later drawing of the frame, its last too, adds to them (surfacePicturesHoldEarlyWalls). A list whose walls can't
// be put there is counted in the report's corners that never reached the pictures. The game caches its render states, so everything is
// put back exactly as it was.
static void KeepTheWallsOfAnEarlyDrawing()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DSurface9 *screen = 0;
	D3DVIEWPORT9 viewport;
	bool kept = false;

	if (SUCCEEDED(device->GetViewport(&viewport)) && SUCCEEDED(device->GetRenderTarget(0, &screen)))
	{
		HRESULT const saved = savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings);

		if (SUCCEEDED(saved))
		{
			float worldAxes[9];

			ToyShadows_WorldAxes(worldAxes);
			device->SetRenderTarget(0, toyDepthSurface);
			device->SetViewport(&viewport);

			// the frame's first: the distance picture starts at its empty value, far, as the frame's last drawing starts it
			if (!surfacePicturesHoldEarlyWalls)
			{
				device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);
			}

			kept = ToyDrawPictures(device, worldAxes, false, false, surfacePicturesHoldEarlyWalls);

			device->SetRenderTarget(0, screen);
			device->SetViewport(&viewport);
			savedCardSettings->Apply();
		}

		screen->Release();
	}

	if (kept)
	{
		surfacePicturesHoldEarlyWalls = true;
	}
	else
	{
		cornersDrawnEarlyWithoutPictures += mainList->GetVertexCount();
	}
#else   // any other renderer: the same, with the pictures' own targets (render_gl_surface_pictures.h). SurfacePictures_Draw gives the card's settings back as it found them.
	bool kept = false;

	if (ToyMakeTargetsGL())
	{
		float worldAxes[9];

		ToyShadows_WorldAxes(worldAxes);

		// the frame's first: the distance picture starts at its empty value, far, as the frame's last drawing starts it
		if (!surfacePicturesHoldEarlyWalls)
		{
			GLSurfacePictures_ClearDistance();
		}

		kept = SurfacePictures_Draw(NULL, reinterpret_cast<IDirect3DSurface9 *>(toyDepthTexture), worldAxes, Lighting_UsesMaps(LightingNow), false, MainDrawUsesHeights(), false, surfacePicturesHoldEarlyWalls);
	}

	if (kept)
	{
		surfacePicturesHoldEarlyWalls = true;
	}
	else
	{
		cornersDrawnEarlyWithoutPictures += mainList->GetVertexCount();
	}
#endif   // USE_D3D9
}

#ifndef USE_D3D9   // any other renderer (added 2026-12-15 for the AvP port)
// The frame's surface pictures with any other renderer: the distance picture cleared (unless a list drawn early this frame has put its walls there already: KeepTheWallsOfAnEarlyDrawing), then the
// solid polygons drawn again into the three pictures. True when they are drawn, and then they are this frame's (surfacePicturesAreFromThisFrame). The shadow pass draws them this way, as Direct3D 9's
// pass does (ToyDrawPictures), and the lamp and the sun do when no pass has.
static bool ToyDrawSurfacePicturesGL(const float *worldAxes)
{
	if (!ToyMakeTargetsGL())
	{
		return false;
	}

	if (!surfacePicturesHoldEarlyWalls)
	{
		GLSurfacePictures_ClearDistance();
	}

	if (!SurfacePictures_Draw(NULL, reinterpret_cast<IDirect3DSurface9 *>(toyDepthTexture), worldAxes, Lighting_UsesMaps(LightingNow), false, MainDrawUsesHeights(), false, surfacePicturesHoldEarlyWalls))
	{
		return false;
	}

	surfacePicturesAreFromThisFrame = true;
	FrameTiming_Mark(kStageSurfacePictures);
	return true;
}
#endif   // !USE_D3D9

// The shoulder lamp lights each wall's own colour, and reads that from the surface pictures. With lights added per pixel they're already there. In Gouraud nothing else draws them, so while the lamp is on this does: the solid polygons once more, into the
// pictures, off the screen. Nothing on the screen changes, and with the lamp off, or for a player who can't have one, this does nothing at all.
// THE SUN needs them too (added 2026-12-05 for the AvP port): a frame lit per pixel only draws them when one of its lights is added per
// pixel, and the sun is no light on that list. Without this the sun went out on every frame that had no such light and no lamp.
static void DrawSurfacePicturesForTheLamp()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	if (surfacePicturesAreFromThisFrame || !surfaceNormalsWereWrittenThisFrame || !(ShoulderLamp_IsAskedForThisFrame() || SunIsDrawnThisFrame()))
	{
		return;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DSurface9 *screen = 0;
	D3DVIEWPORT9 viewport;

	if (!ToyPicturesCanRun(device) || FAILED(device->GetViewport(&viewport)) || FAILED(device->GetRenderTarget(0, &screen)))
	{
		return;
	}

	// The game caches its render states, so everything is put back exactly as it was
	HRESULT const saved = savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings);

	if (SUCCEEDED(saved))
	{
		float worldAxes[9];

		ToyShadows_WorldAxes(worldAxes);
		device->SetRenderTarget(0, toyDepthSurface);
		device->SetViewport(&viewport);
		// a list drawn early this frame has put its walls there already: they are kept, and this adds the rest (KeepTheWallsOfAnEarlyDrawing)
		if (!surfacePicturesHoldEarlyWalls)
		{
			device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);
		}

		surfacePicturesAreFromThisFrame = ToyDrawPictures(device, worldAxes, false, false, surfacePicturesHoldEarlyWalls);

		device->SetRenderTarget(0, screen);
		device->SetViewport(&viewport);
		savedCardSettings->Apply();
	}

	screen->Release();
#else   // any other renderer: the same, with the pictures' own targets (render_gl_surface_pictures.h)
	if (surfacePicturesAreFromThisFrame || !surfaceNormalsWereWrittenThisFrame || !(ShoulderLamp_IsAskedForThisFrame() || SunIsDrawnThisFrame()) || !ToyMakeTargetsGL())
	{
		return;
	}

	float worldAxes[9];

	ToyShadows_WorldAxes(worldAxes);
	ToyDrawSurfacePicturesGL(worldAxes);
#endif   // USE_D3D9
}

// The stencil now marks the pixels this light can't reach. On each of those, this adds the light's share of all the light there to the mask. So
// the mask ends up holding how much of each pixel's light is blocked. A spot in one lamp's shadow keeps the light of the others, and only a
// spot blocked from all its lamps goes right down to the glow.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyShadeLevel: see above.
static HRESULT ToyShadeLevel(LPDIRECT3DDEVICE9 device, const float *light, float strength, IDirect3DQuery9 *countQuery, unsigned int *pixels)
{
	if (countQuery)
	{
		countQuery->Issue(D3DISSUE_BEGIN);
	}

	HRESULT const result = PixelLights_AddShareToMask(device, light, strength, toyDepthTexture);

	if (countQuery)
	{
		countQuery->Issue(D3DISSUE_END);
		*pixels += ToyAskCard(countQuery);
	}

	if (ShadowShootFrame)
	{
		ShadowShoot_AfterShading(device, toyMaskSurface);
	}

	return result;
}

// Puts the mask on the screen through the softening shader, multiplying what's there. Or, for the mask view, instead of what's there.
static void ToyApplySoftenedMask(LPDIRECT3DDEVICE9 device, bool showMaskAlone)
{
	D3DSURFACE_DESC size;
	toyMaskSurface->GetDesc(&size);

	float const pixelAcross = 1.0f / (float)size.Width;
	float const pixelDown   = 1.0f / (float)size.Height;

	ToySetVolumeState(device);

	d3d.effectSystem->SetActive(d3d.shadowBlurEffect);
	d3d.mainDecl->Set();

	float const constants[8] =
	{
		pixelAcross, pixelDown, (float)ToyShadowsSoft, kToySoftStaysWideTo,
		(float)ToyShadowsDarkness / 100.0f, 0.0f, 0.0f, 0.0f,
	};
	device->SetPixelShaderConstantF(0, constants, 2);

	device->SetTexture(0, toyMaskTexture);
	device->SetTexture(1, toyDepthTexture);

	for (int sampler = 0; sampler < 2; sampler++)
	{
		device->SetSamplerState(sampler, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		device->SetSamplerState(sampler, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		device->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, !showMaskAlone);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);

	// half a pixel on each way, or every pixel would read the corner of its place in the mask rather than the middle
	float const left = pixelAcross * 0.5f, top = pixelDown * 0.5f;

	ToyPutScreenCorner(toyChunk[0], -1.0f,  1.0f, left,        top);
	ToyPutScreenCorner(toyChunk[1],  1.0f,  1.0f, 1.0f + left, top);
	ToyPutScreenCorner(toyChunk[2], -1.0f, -1.0f, left,        1.0f + top);
	ToyPutScreenCorner(toyChunk[3],  1.0f, -1.0f, 1.0f + left, 1.0f + top);

	device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, toyChunk, sizeof(D3DLVERTEX));

	device->SetTexture(0, NULL);
	device->SetTexture(1, NULL);
}
#endif   // USE_D3D9

// While this isn't kShootRouteNone, WorkOutPrismsInWorld tells the shoot tool about each polygon's prism, and how that prism gets to the card.
static ShootRoute shootCrossingRoute = kShootRouteNone;

// Works out a group's prisms for a light, in the world's numbers. They're left just past the end of toyVerts, at the place toyNumVerts still says, and
// cornersMade says how many. false means they aren't all there, so they can't be used.
static bool WorkOutPrismsInWorld(const KeptGroup &group, const float *light, const float *centre, int *cornersMade)
{
	struct InWorldForNow
	{
		InWorldForNow() { prismCornersInWorld = true; }
		~InWorldForNow() { prismCornersInWorld = false; }
	} inWorldForNow;

	// The light's first three numbers are its place in the light list's numbers, which change whenever the camera does. So this gives the sums in
	// ToyAddPrism a copy with the world's numbers there instead. The surfaces are all in the world's numbers already, because a group only
	// has shapes that keep their planes.
	float lightInWorld[kToyLightFloats];
	memcpy(lightInWorld, light, sizeof(lightInWorld));
	memcpy(lightInWorld, light + kToyLightWorld, 3 * sizeof(float));

	float centreInWorld[kToyLightFloats];
	memcpy(centreInWorld, centre, sizeof(centreInWorld));
	memcpy(centreInWorld, centre + kToyLightWorld, 3 * sizeof(float));

	int const vertsBefore = toyNumVerts;
	int const leftOutBefore = toyPrismsLeftOut;
	bool cornersAgree = true;

	prismsAsKeptCorners = ShadowVolumesCard_CornersAreCut();

	if (group.walked)
	{
		for (int polygon = 0; polygon < group.numPolygons; polygon++)
		{
			ToyVec corners[kToyMostPolyPoints];
			float plane[4];
			bool twoSided = false;
			int const count = ToyShadows_PolygonInWorld(group.shape, polygon, group.place, &corners[0].x, kToyMostPolyPoints, plane, &twoSided);

			if (count >= 3 && !(ShadowShootOn && ShadowShoot_IsStopped(group.shape, polygon)))
			{
				ToyFlatSurface surface;

				surface.nx = plane[0];
				surface.ny = plane[1];
				surface.nz = plane[2];
				surface.distance = plane[3];
				surface.halfSize = 0.0f;
				surface.inWorld = true;
				surface.keepsStartGap = twoSided;

				int const vertsBeforePolygon = toyNumVerts;

				ToyAddPrism(corners, count, surface, lightInWorld, centreInWorld, false);

				if (shootCrossingRoute != kShootRouteNone && toyNumVerts > vertsBeforePolygon)
				{
					ShadowShoot_CrossInWorld(&toyVerts[vertsBeforePolygon].x, &toyVertEnds[vertsBeforePolygon], toyNumVerts - vertsBeforePolygon, count, group.shape, polygon, shootCrossingRoute, prismsAsKeptCorners);
				}
			}
		}
	}
	else
	{
		for (int caster = group.firstCaster; caster < group.firstCaster + group.casters; caster++)
		{
			ToyVec corners[kToyMostPolyPoints];
			int const count = ToyShadows_CornersInWorld(group.shape, casterPolygon[caster], group.place, &corners[0].x, kToyMostPolyPoints);

			if (count != toyCasterCount[caster])
			{
				cornersAgree = false;
				break;
			}

			int const vertsBeforePolygon = toyNumVerts;

			ToyAddPrism(corners, count, toyCasterSurface[caster], lightInWorld, centreInWorld, false);

			if (shootCrossingRoute != kShootRouteNone && toyNumVerts > vertsBeforePolygon)
			{
				ShadowShoot_CrossInWorld(&toyVerts[vertsBeforePolygon].x, &toyVertEnds[vertsBeforePolygon], toyNumVerts - vertsBeforePolygon, count, group.shape, casterPolygon[caster], shootCrossingRoute, prismsAsKeptCorners);
			}
		}
	}

	prismsAsKeptCorners = false;

	*cornersMade = toyNumVerts - vertsBefore;
	toyNumVerts = vertsBefore;

	return cornersAgree && toyPrismsLeftOut == leftOutBefore;
}

// Works out a group's prisms for a light, and puts them on the card. false means they aren't kept, and nothing has changed.
static bool MakeKeptPrisms(const KeptGroup &group, const ShadowVolumeKey &key, const float *light, const float *centre, ShadowVolumeRun *run)
{
	int const vertsBefore = toyNumVerts;
	int corners = 0;

	if (!WorkOutPrismsInWorld(group, light, centre, &corners))
	{
		return false;
	}

	int const place = ShadowVolumes_PlaceFor(corners);

	if (place < 0 || (corners > 0 && !ShadowVolumesCard_Write(place, &toyVerts[vertsBefore].x, &toyVertEnds[vertsBefore], corners)))
	{
		return false;
	}

	ShadowVolumes_Keep(key, corners);
	FrameTiming_CountKeptGroupsMade();
	keptGroupsMadeThisFrame++;
	run->first = place;
	run->corners = corners;

	return true;
}

// A kept group's prisms are on the card, and can't be read back. So on a shot's frame they're worked out again, the same way, for the shoot tool to look at. Nothing here is drawn, and nothing is kept.
static void ShootCrossKeptPrisms(const KeptGroup &group, const float *light, const float *centre, int cornersOnCard)
{
	// this isn't work the frame did, so it stays out of the frame's numbers
	ToyLightReport *const noteLight = toyNoteLight;
	int const leftOut = toyPrismsLeftOut, outOfRange = prismsOutOfRange, vertsOut = vertsOutOfRange, stretchCorners = toyStretchCorners;
	double const stretchTotal = toyStretchTotal;
	int corners = 0;

	toyNoteLight = 0;
	shootCrossingRoute = kShootRouteKept;

	bool const whole = WorkOutPrismsInWorld(group, light, centre, &corners);

	shootCrossingRoute = kShootRouteNone;
	toyNoteLight = noteLight;
	toyPrismsLeftOut = leftOut;
	prismsOutOfRange = outOfRange;
	vertsOutOfRange = vertsOut;
	toyStretchCorners = stretchCorners;
	toyStretchTotal = stretchTotal;

	ShadowShoot_NoteKeptGroup(cornersOnCard, corners, whole);
}

// Puts a group's kept prisms for this light on the list to draw, making them first if they're new and the light is staying still.
// false means this group goes the ordinary way this time.
static bool UseKeptPrisms(const KeptGroup &group, const float *light, const float *centre, int *corners)
{
	ShadowVolumeKey key;
	memcpy(key.castFrom, light + kToyLightWorld, sizeof(key.castFrom));
	memcpy(key.lightPlace, centre + kToyLightWorld, sizeof(key.lightPlace));
	key.range = light[3];
	key.lightKind = light[7];
	key.listNumber = group.listNumber;
	memcpy(key.place, group.place, sizeof(key.place));

	ShadowVolumeRun run;

	if (!ShadowVolumes_Find(key, &run))
	{
		float const numbers[kShadowVolumeNumbersEach] = { centre[kToyLightWorld + 0], centre[kToyLightWorld + 1], centre[kToyLightWorld + 2], centre[3], centre[7] };

		if (!group.whole || !ShadowVolumes_LightIsStill(numbers) || !MakeKeptPrisms(group, key, light, centre, &run))
		{
			return false;
		}
	}

	*corners = run.corners;

	if (toyNoteLight)
	{
		toyNoteLight->keptCorners += run.corners;
	}

	bool const added = ShadowVolumes_AddRun(run);

	if (added && ShadowShootFrame)
	{
		ShootCrossKeptPrisms(group, light, centre, run.corners);
	}

	return added;
}

// A walked group's prisms for this light, for this frame only: a light that's moving, or a store that's full or switched off. The ordinary route can't take
// them, because that list is in the view's numbers and these have no corners there, so they go in a list of their own, in the world's numbers.
static void AddWorldPrisms(const KeptGroup &group, const float *light, const float *centre)
{
	int const vertsBefore = toyNumVerts;
	int corners = 0;
	size_t const crossingsBefore = ShadowShootFrame ? ShadowShoot_CrossingMark() : 0;

	shootCrossingRoute = ShadowShootFrame ? kShootRouteWalked : kShootRouteNone;

	bool const worked = WorkOutPrismsInWorld(group, light, centre, &corners);

	shootCrossingRoute = kShootRouteNone;

	if (!worked || corners > kToyMaxVerts - numWorldCorners)
	{
		// these aren't going to be drawn, so the shoot tool mustn't count them
		if (ShadowShootFrame)
		{
			ShadowShoot_ForgetCrossings(crossingsBefore);
		}

		toyPrismsLeftOut++;
		return;
	}

	for (int i = 0; i < corners; i++)
	{
		KeptCorner &out = worldPrisms[numWorldCorners + i];

		out.x = toyVerts[vertsBefore + i].x;
		out.y = toyVerts[vertsBefore + i].y;
		out.z = toyVerts[vertsBefore + i].z;
		out.end = toyVertEnds[vertsBefore + i];
	}

	numWorldCorners += corners;
	worldCornersSinceReport += corners;
	toyVertsOfKind[kToyCasterLevel] += corners;
}

// Could anything in this group block this light? The same test as PolygonIsOutOfRange, with the group's ball in place of a polygon, from the light's true place.
static bool GroupIsInRange(const KeptGroup &group, const float *centre)
{
	float const dx = group.ball[0] - centre[kToyLightWorld + 0];
	float const dy = group.ball[1] - centre[kToyLightWorld + 1];
	float const dz = group.ball[2] - centre[kToyLightWorld + 2];
	float const reach = group.ball[3] + centre[3];

	return dx * dx + dy * dy + dz * dz < reach * reach;
}

// Fills toyVerts with this light's prisms. A cloaked model casts only a faint shadow, and a stencil only knows yes or no, so its
// prisms go through a pass of their own: cloakedOnly picks those, and leaving it false picks all the others.
// owner is what carries this light, or nothing. Anything carrying a light sits around it, so it would block that light in every
// direction, and the light would go dark everywhere. So it casts no shadow from its own light, and still casts from all the others.
// centre is where the light really is, and light is where these prisms are cast from, which can be one of its positions.
static void ToyBuildPrisms(const float *light, const float *centre, const void *owner, ToyFrameReport *report, bool cloakedOnly)
{
	toyNumVerts = 0;
	int moduleAsked = -1;
	bool moduleCanShow = false;

	// Kept prisms were made without the camera, so they're only right on a frame that doesn't use it. A cloaked model is never kept.
	bool const keeping = prismsForPictures && !cloakedOnly && !KeptPrismsOff && ShadowVolumesCard_Ready();
	int groupGoingTheOrdinaryWay = -1;
	int keptCorners = 0;

	ShadowVolumes_StartRuns();
	ShadowVolumesCard_SetLight(light);
	numWorldCorners = 0;

	if (ShadowShootFrame)
	{
		ShadowShoot_StartPass(captureLightBeingBuilt, light, centre, cloakedOnly);
	}

	for (int caster = 0; caster < toyNumCasters; caster++)
	{
		int const kind = toyCasterKind[caster];

		if ((kind == kToyCasterCloaked) != cloakedOnly || (owner && toyCasterOwner[caster] == owner))
		{
			continue;
		}

		if (ShadowShootOn && ShadowShoot_IsStopped(casterShape[caster], casterPolygon[caster]))
		{
			continue;
		}

		// a module's polygons sit together in the list, so its ball only has to be asked when the module changes
		if (kind == kToyCasterCastOnly)
		{
			if (toyCasterModule[caster] != moduleAsked)
			{
				moduleAsked = toyCasterModule[caster];
				moduleCanShow = ShadowReach_CanReach(shadowReachView, drawnBoxes, numDrawnBoxes, toyUnseenModules[moduleAsked], light);
			}

			if (!moduleCanShow)
			{
				continue;
			}
		}

		int const groupNumber = casterGroup[caster];

		// A group holding a stopped polygon can't use its kept prisms, because they still have that polygon in them. They stay on the card for when it's undone.
		if (keeping && groupNumber >= 0 && groupNumber != groupGoingTheOrdinaryWay && !(ShadowShootOn && ShadowShoot_ShapeHasStops(keptGroups[groupNumber].shape)))
		{
			KeptGroup const &group = keptGroups[groupNumber];
			int corners = 0;

			if (UseKeptPrisms(group, light, centre, &corners))
			{
				keptCorners += corners;
				toyVertsOfKind[kind] += corners;
				caster = group.firstCaster + group.casters - 1;   // its last polygon, and the loop then steps past it
				continue;
			}

			groupGoingTheOrdinaryWay = groupNumber;
		}

		int const vertsBefore = toyNumVerts;
		ToyAddPrism(&toyCasterPoints[toyCasterStart[caster]], toyCasterCount[caster], toyCasterSurface[caster], light, centre, kind == kToyCasterModel);
		toyVertsOfKind[kind] += toyNumVerts - vertsBefore;

		if (ShadowShootFrame && toyNumVerts > vertsBefore)
		{
			ShadowShoot_CrossOnList(&toyVerts[vertsBefore].x, toyNumVerts - vertsBefore, toyCasterCount[caster], casterShape[caster], casterPolygon[caster]);
		}
	}

	// walls drawn from the fixed buffer, which have nothing on the list above. A wall isn't a cloaked Predator, and it has no owner to step over.
	for (int walked = 0; walked < numWalkedGroups && !cloakedOnly; walked++)
	{
		KeptGroup const &group = keptGroups[walkedGroups[walked]];
		int corners = 0;

		if (!GroupIsInRange(group, centre))
		{
			continue;
		}

		if (keeping && !(ShadowShootOn && ShadowShoot_ShapeHasStops(group.shape)) && UseKeptPrisms(group, light, centre, &corners))
		{
			keptCorners += corners;
			toyVertsOfKind[kToyCasterLevel] += corners;
			continue;
		}

		AddWorldPrisms(group, light, centre);
	}

	if (ToyShadowsTest && !cloakedOnly)
	{
		ToyAddTestBox(light, centre);
	}
	report->verts += toyNumVerts + keptCorners + numWorldCorners;

	if (captureLightBeingBuilt >= 0)
	{
		captureCornersSent[captureLightBeingBuilt] += toyNumVerts + numWorldCorners;
		captureCornersKept[captureLightBeingBuilt] += keptCorners;
	}
	keptCornersThisPass = keptCorners;
}

// Tells the store which lights there are this frame, and tells the card where the camera is.
static void StartKeptPrisms(const float *lights, int numLights)
{
	float numbers[kToyMostLights * kShadowVolumeNumbersEach];
	int const count = (numLights < kToyMostLights) ? numLights : kToyMostLights;

	for (int i = 0; i < count; i++)
	{
		float const *light = &lights[i * kToyLightFloats];
		float *out = &numbers[i * kShadowVolumeNumbersEach];

		out[0] = light[kToyLightWorld + 0];
		out[1] = light[kToyLightWorld + 1];
		out[2] = light[kToyLightWorld + 2];
		out[3] = light[3];
		out[4] = light[7];
	}

	ShadowVolumes_StartFrame(numbers, count);

	float view[12];
	ToyShadows_ViewMatrix(view);
	ShadowVolumesCard_SetView(view);
}

// ReportKeptPrisms: the report frame's lines on the walls from the fixed buffer and on the kept prisms (found, made, refused, emptied, held).
static void ReportKeptPrisms()
{
	// These walls are on no caster list, so no other line would show they were there.
	if (numWalkedGroups > 0)
	{
		char walls[200] = { 0 };

		_snprintf(walls, sizeof(walls) - 1, "shadows: frame %d: walls from the fixed buffer: %d this frame, and %d corners worked out for one frame only since the last report",
			toyFrame, numWalkedGroups, worldCornersSinceReport);
		LogString(walls);
	}

	worldCornersSinceReport = 0;

	// without this, a run with the switch on would log all zeros, which reads like a store that's broken
	if (KeptPrismsOff)
	{
		LogString("shadows: kept prisms are off, so nothing is kept (-keptprismson turns them on)");
		return;
	}

	ShadowVolumeCounts counts;
	ShadowVolumes_TakeCounts(&counts);

	char line[200] = { 0 };
	_snprintf(line, sizeof(line) - 1, "shadows: frame %d: kept prisms: %d found, %d made, %d refused, emptied %d times, %d corners in %d entries, %s",
		toyFrame, counts.found, counts.kept, counts.refused, counts.emptied, counts.cornersInUse, counts.entriesInUse, ShadowVolumesCard_CornerWords());
	LogString(line);
}

// Clears the stencil and marks the pixels the light behind the prisms in toyVerts can't reach.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyMarkShadow: see above.
static void ToyMarkShadow(LPDIRECT3DDEVICE9 device, ToyFrameReport *report)
{
	FrameTiming_Mark(kStageShading);

	HRESULT const cleared = device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
	if (FAILED(cleared))
	{
		report->clear = cleared;
	}

	FrameTiming_Mark(kStageClearing);

	ToySetVolumeState(device);

	// A prism's inside faces add one where they're hidden, and its outside faces take one away. If the card can do both from
	// a single draw, that saves drawing every prism twice.
	static DWORD toyStencilCaps = 0;
	if (!toyStencilCaps)
	{
		D3DCAPS9 caps;
		device->GetDeviceCaps(&caps);
		toyStencilCaps = caps.StencilCaps | 0x80000000;
	}

	if (toyStencilCaps & D3DSTENCILCAPS_TWOSIDED)
	{
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, TRUE);
		device->SetRenderState(D3DRS_CCW_STENCILFUNC, D3DCMP_ALWAYS);
		device->SetRenderState(D3DRS_CCW_STENCILFAIL, D3DSTENCILOP_KEEP);
		device->SetRenderState(D3DRS_CCW_STENCILPASS, D3DSTENCILOP_KEEP);
		device->SetRenderState(D3DRS_CCW_STENCILZFAIL, D3DSTENCILOP_INCR);
		device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_DECR);

		HRESULT const both = ToyDrawVolumes(0);
		if (FAILED(both))
		{
			report->back = both;
		}

		device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);

		if (ShadowShootFrame)
		{
			ShadowShoot_AfterMarking(device);
		}

		return;
	}

	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_INCR);
	HRESULT const back = ToyDrawVolumes(0);
	if (FAILED(back))
	{
		report->back = back;
	}

	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
	device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_DECR);
	HRESULT const front = ToyDrawVolumes(0);
	if (FAILED(front))
	{
		report->front = front;
	}

	if (ShadowShootFrame)
	{
		ShadowShoot_AfterMarking(device);
	}
}

// Works out the part of the screen a light can reach: the box round its range, seen from the camera. It's a little bigger than
// it needs to be, never smaller, because the corners of a box stick out past a sphere. Says false if the light can't reach the
// screen at all. A light gives nothing past its range, so limiting its work to this part changes nothing in the picture.
static bool ToyLightRectangle(LPDIRECT3DDEVICE9 device, const float *light, RECT *rectangle)
{
	float const x = light[0], y = light[1], z = light[2], range = light[3];
	LightReachBox box;

	if (!LightReach_Box(x, y, z, range, zNear, d3d.matProjection._11, d3d.matProjection._22, &box))
	{
		return false;
	}

	D3DVIEWPORT9 viewport;
	device->GetViewport(&viewport);

	rectangle->left   = viewport.X + (LONG)floor((box.left + 1.0f) * 0.5f * viewport.Width);
	rectangle->right  = viewport.X + (LONG)ceil((box.right + 1.0f) * 0.5f * viewport.Width);
	rectangle->top    = viewport.Y + (LONG)floor((1.0f - box.top) * 0.5f * viewport.Height);
	rectangle->bottom = viewport.Y + (LONG)ceil((1.0f - box.bottom) * 0.5f * viewport.Height);

	return true;
}

// Turns the stencil's marks for this flare into a picture: white where it's blocked. The flare's shader softens that as it
// reads it, which a stencil can't do: a stencil is only ever yes or no. amount is how much each mark counts for, and addToMask
// puts it on top of what this flare has already painted, as a cloaked shadow or a further position of the flare does.
static void ToyPaintFlareMask(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *screen, const D3DVIEWPORT9 *viewport, const RECT *reach, bool addToMask, float amount, IDirect3DQuery9 *countQuery, unsigned int *pixels)
{
	device->SetRenderTarget(0, toyMaskSurface);
	device->SetViewport(viewport);

	// the whole mask is cleared, not just this flare's part, or the last flare's marks would still be there
	if (!addToMask)
	{
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
	}

	// changing the picture being drawn on can reset this
	device->SetScissorRect(reach);

	// rounded up, so that all the positions together reach all the way: a spot blocked from every one gets none of the flare
	DWORD const grey = (DWORD)ceilf(amount * 255.0f);

	device->SetPixelShader(NULL);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, addToMask ? TRUE : FALSE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
	device->SetRenderState(D3DRS_STENCILREF, 0);
	device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);

	if (countQuery)
	{
		countQuery->Issue(D3DISSUE_BEGIN);
	}

	ToyDrawScreenQuad(device, D3DCOLOR_ARGB(255, grey, grey, grey));

	if (countQuery)
	{
		countQuery->Issue(D3DISSUE_END);
		*pixels += ToyAskCard(countQuery);
	}

	device->SetRenderTarget(0, screen);
	device->SetViewport(viewport);
	device->SetScissorRect(reach);

	if (ShadowShootFrame)
	{
		ShadowShoot_AfterShading(device, toyMaskSurface);
	}
}

// Adds one light to the picture: a flare, or any other live light chosen this frame. The mask takes out the part that's blocked, softly, so it
// lights nothing it can't see. Each light does this for itself, so where one is blocked another can still light the same place.
static void ToyAddLight(LPDIRECT3DDEVICE9 device, const float *light)
{
	if (ShadowShootFrame)
	{
		ShadowShoot_BeforeAddingLight(device, captureLightBeingBuilt);
	}

	PixelLights_AddLight(device, light, toyMaskTexture, toyDepthTexture, (float)ToyShadowsSoft, kToySoftStaysWideTo);

	if (ShadowShootFrame)
	{
		ShadowShoot_AfterAddingLight(device, captureLightBeingBuilt);
	}
}
#endif   // USE_D3D9

// Is this a flare being added per pixel? Only those have a ninth number of 0. The kind can't say: 2 covers every light added per
// pixel, such as a muzzle flash too.
static bool ToyLightIsFlare(const float *light)
{
	return light[8] == 0.0f;
}

// How many positions this light is drawn from: every flare, and the lamps PickLampsForPositions picked. A light with no size is a point, so
// one position is all it can have.
static int ToyPositionsForLight(const float *light)
{
	bool const flare = ToyLightIsFlare(light);
	int const size = flare ? ToyShadowsFlareSize : ToyShadowsLampSize;

	if (size <= 0 || ToyShadowsPositions < 4 || (!flare && light[kLightManyPositions] == 0.0f))
	{
		return 1;
	}

	return (ToyShadowsPositions < 8) ? 4 : 8;
}

// Fills moved with a copy of the light at one of its positions. axes holds the world's three directions, in the light list's space.
static void ToyLightAtPosition(const float *light, int position, const float *axes, float *moved)
{
	float const radius = (float)(ToyLightIsFlare(light) ? ToyShadowsFlareSize : ToyShadowsLampSize) * 0.5f;
	float const *place = kToyPositions[position];

	memcpy(moved, light, kToyLightFloats * sizeof(float));

	for (int i = 0; i < 3; i++)
	{
		moved[i] = light[i] + radius * (place[0] * axes[0 + i] + place[1] * axes[3 + i] + place[2] * axes[6 + i]);
		moved[kToyLightWorld + i] = light[kToyLightWorld + i] + radius * place[i];
	}
}

// Could this module's shadow show, from any light on the list? A position moves a shadow, so each one a light is drawn from gets asked about,
// as well as the light's true place, which a cloaked Predator's shadow and any single-position pass are cast from.
bool ModuleShadowCanShow(const ShadowReachBall &ball, const float *lights, int numLights, const float *axes)
{
	for (int i = 0; i < numLights; i++)
	{
		float const *light = &lights[i * kToyLightFloats];

		if (LightOnListIsDark(light))
		{
			continue;
		}

		if (ShadowReach_CanReach(shadowReachView, drawnBoxes, numDrawnBoxes, ball, light))
		{
			return true;
		}

		int const positions = ToyPositionsForLight(light);

		for (int position = 0; positions > 1 && position < positions; position++)
		{
			float moved[kToyLightFloats];
			ToyLightAtPosition(light, position, axes, moved);

			if (ShadowReach_CanReach(shadowReachView, drawnBoxes, numDrawnBoxes, ball, moved))
			{
				return true;
			}
		}
	}

	return false;
}

// One lamp, from all its positions. Each adds its part of the lamp's share to the mask, through the same stencil and shader as a
// single position. Where the lamp's light falls on a pixel doesn't change: only how much of it gets blocked.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ToyShadeFromEveryPosition: see above.
static HRESULT ToyShadeFromEveryPosition(LPDIRECT3DDEVICE9 device, const float *light, const void *owner, int positions, const float *axes, bool haveCloaked, ToyFrameReport *report, IDirect3DQuery9 *countQuery, unsigned int *pixels)
{
	float const part = 1.0f / (float)positions;
	HRESULT result = S_OK;

	for (int position = 0; position < positions; position++)
	{
		float moved[kToyLightFloats];
		ToyLightAtPosition(light, position, axes, moved);

		ToyBuildPrisms(moved, light, owner, report, false);
		ToyMarkShadow(device, report);

		HRESULT const darkened = ToyShadeLevel(device, light, part, countQuery, pixels);
		if (FAILED(darkened))
		{
			result = darkened;
		}
	}

	// a cloaked Predator's shadow is faint, from something that can barely be seen, so one position is plenty
	if (haveCloaked)
	{
		unsigned int notCounted = 0;

		ToyBuildPrisms(light, light, owner, report, true);
		ToyMarkShadow(device, report);
		ToyShadeLevel(device, light, kToyCloakedShadow, 0, &notCounted);
	}

	return result;
}

// One flare's mask, from all its positions. The first clears the picture, and the rest add to it. The flare's colour, strength and
// cap don't come into this: they stay with the flare's true place, so a flare out in the open looks the same as a single point.
static void ToyPaintFlareFromEveryPosition(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *screen, const D3DVIEWPORT9 *viewport, const RECT *reach, const float *light, const void *owner, int positions, const float *axes, bool haveCloaked, ToyFrameReport *report, IDirect3DQuery9 *countQuery, unsigned int *pixels)
{
	float const part = 1.0f / (float)positions;

	for (int position = 0; position < positions; position++)
	{
		float moved[kToyLightFloats];
		ToyLightAtPosition(light, position, axes, moved);

		ToyBuildPrisms(moved, light, owner, report, false);
		ToyMarkShadow(device, report);
		ToyPaintFlareMask(device, screen, viewport, reach, position != 0, part, countQuery, pixels);
	}

	// a cloaked Predator's shadow is faint, from something that can barely be seen, so one position is plenty
	if (haveCloaked)
	{
		unsigned int notCounted = 0;

		ToyBuildPrisms(light, light, owner, report, true);
		ToyMarkShadow(device, report);
		ToyPaintFlareMask(device, screen, viewport, reach, true, kToyCloakedShadow, 0, &notCounted);
	}
}
#endif   // USE_D3D9

// What's in a picture on the card, read back on report frames only, because it makes the processor wait for the card. Every fourth
// pixel each way is plenty for an average.
struct ToyPictureReading
{
	bool read;
	float average;
	float largest;
	float partOver;   // how much of the picture is over the amount that was asked about, 0 to 1
};

// A 16-bit float as the card stores it: a sign, 5 bits of size and 10 of detail.
static float ToyHalfFloat(unsigned short half)
{
	int const size = (half >> 10) & 31;
	int const detail = half & 1023;
	float const value = (size == 0) ? ldexpf((float)detail, -24)
		: (size == 31) ? 65536.0f
		: ldexpf(1.0f + (float)detail / 1024.0f, size - 15);

	return (half & 0x8000) ? -value : value;
}

// Failing to read is no harm: read stays false, and the log says so. A picture with several samples to a pixel can't be read this way.
// Says whether the readers below know how big this kind of picture's pixels are. They walk along a row by that size, so a kind they don't know could take them past
// the end of the copy. The screen can be one: the game falls back to a display format of three bytes a pixel if the four-byte ones fail (DisplayFormats, in d3_func.cpp).
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// CanReadPicture: see above.
static bool CanReadPicture(D3DFORMAT format)
{
	return format == D3DFMT_R32F || format == D3DFMT_R16F || format == D3DFMT_A16B16G16R16F || format == D3DFMT_A8R8G8B8 || format == D3DFMT_X8R8G8B8;
}

// ToyReadPicture: reads a picture back from the card for the report: its average, its largest, and how much of it is over the amount
// asked about; reading->read stays false when it cannot be read (see above).
static void ToyReadPicture(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *picture, float over, ToyPictureReading *reading)
{
	D3DSURFACE_DESC size;
	IDirect3DSurface9 *copy = 0;
	D3DLOCKED_RECT locked;

	reading->read = false;
	reading->average = 0.0f;
	reading->largest = 0.0f;
	reading->partOver = 0.0f;

	if (FAILED(picture->GetDesc(&size))
		|| !CanReadPicture(size.Format)
		|| FAILED(device->CreateOffscreenPlainSurface(size.Width, size.Height, size.Format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
	{
		return;
	}

	if (SUCCEEDED(device->GetRenderTargetData(picture, copy)) && SUCCEEDED(copy->LockRect(&locked, NULL, D3DLOCK_READONLY)))
	{
		double total = 0.0;
		int samples = 0, overCount = 0;

		for (UINT y = 0; y < size.Height; y += 4)
		{
			unsigned char const *row = (unsigned char const *)locked.pBits + y * locked.Pitch;

			for (UINT x = 0; x < size.Width; x += 4)
			{
				float value;

				if (size.Format == D3DFMT_R16F)
				{
					value = ToyHalfFloat(*(unsigned short const *)(row + x * 2));
				}
				else if (size.Format == D3DFMT_A16B16G16R16F)
				{
					value = ToyHalfFloat(*(unsigned short const *)(row + x * 8));
				}
				else
				{
					// blue, green, red, and one spare. For the screen this is a simple average of the colours, 0 to 255
					unsigned char const *pixel = row + x * 4;
					value = ((float)pixel[0] + (float)pixel[1] + (float)pixel[2]) / 3.0f;
					if (size.Format == D3DFMT_A8R8G8B8 && picture == toyMaskSurface)
					{
						value = (float)pixel[2] / 255.0f;
					}
				}

				total += value;
				samples++;
				overCount += (value > over) ? 1 : 0;
				reading->largest = (value > reading->largest) ? value : reading->largest;
			}
		}

		copy->UnlockRect();

		if (samples)
		{
			reading->read = true;
			reading->average = (float)(total / samples);
			reading->partOver = (float)overCount / (float)samples;
		}
	}

	copy->Release();
}

// Reads a picture back, and gives every second pixel each way as a number. It makes the game wait for the card, so it's only with -shadowflicker.
static bool ReadSamples(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *picture, std::vector<float> &samples)
{
	D3DSURFACE_DESC size;
	IDirect3DSurface9 *copy = 0;
	D3DLOCKED_RECT locked;
	bool read = false;

	if (FAILED(picture->GetDesc(&size))
		|| !CanReadPicture(size.Format)
		|| FAILED(device->CreateOffscreenPlainSurface(size.Width, size.Height, size.Format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
	{
		return false;
	}

	if (SUCCEEDED(device->GetRenderTargetData(picture, copy)) && SUCCEEDED(copy->LockRect(&locked, NULL, D3DLOCK_READONLY)))
	{
		samples.clear();

		for (UINT y = 0; y < size.Height; y += 2)
		{
			unsigned char const *row = (unsigned char const *)locked.pBits + y * locked.Pitch;

			for (UINT x = 0; x < size.Width; x += 2)
			{
				if (size.Format == D3DFMT_R32F)
				{
					samples.push_back(*(float const *)(row + x * 4));
				}
				else if (size.Format == D3DFMT_R16F)
				{
					samples.push_back(ToyHalfFloat(*(unsigned short const *)(row + x * 2)));
				}
				else if (size.Format == D3DFMT_A16B16G16R16F)
				{
					samples.push_back(ToyHalfFloat(*(unsigned short const *)(row + x * 8)));
				}
				else
				{
					// blue, green, red and a spare. A mask in this format keeps its number in red, from 0 to 1, and the screen is an average, from 0 to 255
					unsigned char const *pixel = row + x * 4;
					samples.push_back((picture == toyMaskSurface) ? (float)pixel[2] / 255.0f : ((float)pixel[0] + (float)pixel[1] + (float)pixel[2]) / 3.0f);
				}
			}
		}

		copy->UnlockRect();
		read = true;
	}

	copy->Release();
	return read;
}

// One picture for the flicker number.
static void ReadPictureSamples(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *picture, FlickerPicture which)
{
	static std::vector<float> samples;

	if (ReadSamples(device, picture, samples))
	{
		Flicker_AddPicture(which, samples);
	}
}
#endif   // USE_D3D9

// A small number for what carries a light, for a capture's numbers. The real thing is a place in memory, and that's no use to anyone reading them. 0 means nothing does.
static int OwnerNumber(const void *owner)
{
	static void const *seen[64];

	if (!owner)
	{
		return 0;
	}

	for (int i = 0; i < 64; i++)
	{
		if (seen[i] == owner)
		{
			return i + 1;
		}

		if (!seen[i])
		{
			seen[i] = owner;
			return i + 1;
		}
	}

	return 65;
}

// One frame's lines for a capture's numbers.txt.
static void NoteCaptureNumbers(int frame, const float *lights, const void *const *owners, int numLights, const unsigned int *pixels)
{
	float view[12];
	ToyShadows_ViewMatrix(view);

	char line[500];
	std::string numbers;

	_snprintf(line, sizeof(line) - 1,
		"frame %d, view %s: camera at %.1f %.1f %.1f; right %.4f %.4f %.4f, up %.4f %.4f %.4f, forward %.4f %.4f %.4f; %d polygons on the list, %d walls from the fixed buffer, %d kept groups made, %d prisms beyond range left out\n",
		frame, kToyViewNames[ToyShadowsMode], toyCameraInWorld[0], toyCameraInWorld[1], toyCameraInWorld[2],
		view[0], view[1], view[2], view[4], view[5], view[6], view[8], view[9], view[10],
		toyNumCasters, numWalkedGroups, keptGroupsMadeThisFrame, prismsOutOfRange);
	line[sizeof(line) - 1] = 0;
	numbers += line;

	for (int i = 0; i < numLights && i < kToyMostLights; i++)
	{
		float const *light = &lights[i * kToyLightFloats];

		if (LightOnListIsDark(light))
		{
			continue;
		}

		_snprintf(line, sizeof(line) - 1,
			"  light %d: kind %.0f, at %.1f %.1f %.1f, range %.0f, strength %.3f, owner %d, %d positions, corners sent %d, corners kept %d, pixels marked %u\n",
			i, light[7], light[kToyLightWorld + 0], light[kToyLightWorld + 1], light[kToyLightWorld + 2], light[3], (light[4] + light[5] + light[6]) / 3.0f,
			OwnerNumber(owners[i]), ToyPositionsForLight(light), captureCornersSent[i], captureCornersKept[i], pixels[i]);
		line[sizeof(line) - 1] = 0;
		numbers += line;
	}

	ShadowCapture_AddNumbers(numbers);
}

// Only the real picture obeys the switch. The other views are there to show what the shadow code is doing, so they go on showing it.
bool ToyShadows_VolumesInThisView()
{
	return ShadowVolumesOn || ToyShadowsMode != kToyViewFinal;
}

// With the shadow volumes off nothing goes on the caster list, but the frame's lights still need to know that the world was drawn. On a frame with none of it, they
// stay in the game's own lighting, the same as they do with the volumes on.
static bool worldDrawnWithoutCasters = false;

// ToyShadows_NoteWorldDrawn: see above.
void ToyShadows_NoteWorldDrawn()
{
	worldDrawnWithoutCasters = true;
}

// ToyWorldWasDrawn: whether the world was drawn this frame: there are casters, walked groups, or the note above.
static bool ToyWorldWasDrawn()
{
	return toyNumCasters > 0 || numWalkedGroups > 0 || worldDrawnWithoutCasters;
}

// ToyForgetCasters: the frame's casters, groups, counts and marks forgotten, and a new collecting frame started, for the next frame.
static void ToyForgetCasters()
{
	FrameTiming_SetPolygonsCollected(toyNumCasters);
	captureLightBeingBuilt = -1;
	keptGroupsMadeThisFrame = 0;
	memset(captureCornersSent, 0, sizeof(captureCornersSent));
	memset(captureCornersKept, 0, sizeof(captureCornersKept));

	ToyShadows_NextCollectingFrame();
	toyNumUnseenModules = 0;
	toyNumCasters = 0;
	toyNumCasterPoints = 0;
	numKeptGroups = 0;
	numWalkedGroups = 0;
	worldDrawnWithoutCasters = false;
	toyCastersLeftOut = 0;
	toyLastModel = 0;
	toyThisModelPolygons = 0;
	toyNumModels = 0;
	toyLargestModel = 0;
	for (int kind = 0; kind < kToyCasterKinds; kind++)
	{
		toyPolygonsOfKind[kind] = 0;
		toyVertsOfKind[kind] = 0;
	}
	toyPrismsLeftOut = 0;
	toyNumVerts = 0;
	toyStretchTotal = 0.0;
	toyStretchCorners = 0;
	earlyFlushThisFrame = false;
	SurfaceNormals_ForgetModulesDrawn();
	polygonsReachKept = 0;
	polygonsReachLeftOut = 0;
	prismsOutOfRange = 0;
	vertsOutOfRange = 0;
	numDrawnBoxes = 0;
}

// Whether the depth buffer the game was given has stencil bits, which is where a light's shadow marks go. The game asks for only two
// kinds that have them (DepthFormats, d3_func.cpp). On a card that offers neither, the pass would work from marks that were never
// made, and what it drew would be up to the driver, most likely a dark world.
// With any other renderer, the renderer is asked (shadow_marks.h): a stencil of 8 bits, and the shaders its marks need. The renderer that
// draws nothing says no. (Modified 2026-12-15 for the AvP port: this was no for every other renderer.)
static bool ToyDepthBufferHasStencil()
{
#ifdef USE_D3D9
	D3DFORMAT const format = d3d.d3dpp.AutoDepthStencilFormat;

	return format == D3DFMT_D24S8 || format == D3DFMT_D24FS8;
#else
	return ShadowMarks_CanRun();
#endif   // USE_D3D9
}

// Whether lights can be added per pixel. They go through the shadow pass, so that needs stencil bits as well as the pictures. Asking makes the pictures if they
// aren't there yet, so anything that has no use for them shouldn't ask.
static bool PerPixelLightsCanRun()
{
#ifdef USE_D3D9
	return ToyDepthBufferHasStencil() && ToyPicturesCanRun(d3d.lpD3DDevice);
#else   // any other renderer: the same two things, asked of it (the picture the shadow pass marks in has stencil bits; its surface pictures and light total can be made)
	return ToyDepthBufferHasStencil() && ShadowMarks_PicturesCanRun();
#endif   // USE_D3D9
}

// What's really being drawn, whatever was asked for
int LightingReallyDrawn()
{
	if (LightingNow == kLightingGouraud || !PerPixelLightsCanRun())
	{
		return kLightingGouraud;
	}

	return Lighting_Drawn(LightingNow, SurfacePictures_ReliefCanRun(), true, d3d.reliefMainEffect != kNullEffectID);
}

// One line of the tag, with its right edge at rightX. The same sums as D3D_RenderHUDString_Centred, which is the game's own text, at another size.
static void DrawStatusLine(const char *text, int rightX, int y, int scale)
{
	int x = rightX;

	for (char const *p = text; *p; p++)
	{
		x -= MUL_FIXED(scale, AAFontWidths[(unsigned char)*p]);
	}

	VertexTag quadVertices[4];

	quadVertices[0].Y = y - MUL_FIXED(scale, 1);
	quadVertices[1].Y = y - MUL_FIXED(scale, 1);
	quadVertices[2].Y = y + MUL_FIXED(scale, HUD_FONT_HEIGHT + 1);
	quadVertices[3].Y = y + MUL_FIXED(scale, HUD_FONT_HEIGHT + 1);

	for (char const *p = text; *p; p++)
	{
		unsigned char const c = (unsigned char)*p;
		int const topLeftU = 1 + ((c - 32) & 15) * 16;
		int const topLeftV = 1 + ((c - 32) >> 4) * 16;

		quadVertices[0].U = topLeftU - 1;
		quadVertices[0].V = topLeftV;
		quadVertices[1].U = topLeftU + HUD_FONT_WIDTH + 1;
		quadVertices[1].V = topLeftV;
		quadVertices[2].U = topLeftU + HUD_FONT_WIDTH + 1;
		quadVertices[2].V = topLeftV + HUD_FONT_HEIGHT + 1;
		quadVertices[3].U = topLeftU - 1;
		quadVertices[3].V = topLeftV + HUD_FONT_HEIGHT + 1;

		quadVertices[0].X = x - MUL_FIXED(scale, 1);
		quadVertices[3].X = x - MUL_FIXED(scale, 1);
		quadVertices[1].X = x + MUL_FIXED(scale, HUD_FONT_WIDTH + 1);
		quadVertices[2].X = x + MUL_FIXED(scale, HUD_FONT_WIDTH + 1);

		D3D_HUDQuad_Output(AAFontImageNumber, quadVertices, 0xFFFFFFFF, FILTERING_BILINEAR_ON);

		x += MUL_FIXED(scale, AAFontWidths[c]);
	}
}

// The tag's sizes. Half the HUD's own size is still easy to read in a video, and hides less.
// Modified 2026-11-09 for the AvP port: the sizes and the most lines are worked out here, once, so ShadowStatus_Bottom below
// reaches as far as the tag itself does, and the relay's line in play (online_screens_page.cpp) can sit under it.
enum { kShadowStatusMostLines = 15 };

// ShadowStatusSizes: the tag's scale, its line's height and its margin, in pixels.
struct ShadowStatusSizes
{
	int scale, lineHeight, margin;
};

// ShadowStatus_Sizes: those, from the HUD's scale (half of it, at least ONE_FIXED).
static ShadowStatusSizes ShadowStatus_Sizes()
{
	ShadowStatusSizes sizes;
	sizes.scale = (HUDScaleFactor / 2 > ONE_FIXED) ? HUDScaleFactor / 2 : ONE_FIXED;
	sizes.lineHeight = MUL_FIXED(sizes.scale, HUD_FONT_HEIGHT + 3);
	sizes.margin = MUL_FIXED(sizes.scale, 6);
	return sizes;
}

// ShadowStatus_Bottom: how far down the screen the tag reaches at most, so the relay's line can sit under it; 0 when the tag is not
// shown (no -dev, or off).
int ShadowStatus_Bottom()
{
	if (!DevMode || !ShadowStatusOn)
	{
		return 0;
	}

	// the dark backing's bottom edge (ShadowStatus_Draw) when the tag has every line it can have, so it's the same whatever it says now
	ShadowStatusSizes const sizes = ShadowStatus_Sizes();
	return sizes.margin / 2 + sizes.lineHeight * kShadowStatusMostLines + sizes.margin;
}

// The tag on the top right of the screen, which says how this build is running, so that a moment in a video can be matched to the log. It's only
// a few more polygons on the list the display already uses, so it can't hold anything up. It's only there while a level is being shown.
// It's off until it's asked for, with F7 in play or -dev -statuson at the start, because it covers the top right of the game, where the relay's
// line in play is.
static void ShadowStatus_Draw()
{
	const char *ToyShadows_RoomName();
	bool ToyShadows_TakeViewRan();

	bool const viewRan = ToyShadows_TakeViewRan();

	if (!DevMode || !ShadowStatusOn || !viewRan)
	{
		return;
	}

	enum { kMostLines = kShadowStatusMostLines, kLineLength = 48 };
	char lines[kMostLines][kLineLength];
	int numLines = 0;

	if (ToyShadows_VolumesInThisView())
	{
		_snprintf(lines[numLines++], kLineLength - 1, "KEPT PRISMS %s%s", KeptPrismsOff ? "OFF" : ShadowVolumesCard_Ready() ? "ON" : "ON, NO STORE", ShadowVolumesCard_TagWords());
	}

	_snprintf(lines[numLines++], kLineLength - 1, "LIGHTING %s, SHADOWS %s", Lighting_WordsOnScreen(LightingReallyDrawn(), mainDrawUsedHeights), ShadowVolumesOn ? "ON" : "OFF");
	_snprintf(lines[numLines++], kLineLength - 1, "RELIEF DEPTH %.3f%s%s", ReliefDepthNow, ReliefHeightFlipped ? ", HEIGHT FLIP" : "", ReliefTiltFlipped ? ", TILT FLIP" : "");
	_snprintf(lines[numLines++], kLineLength - 1, "STATIC %s", StaticSceneOn ? (StaticScene_TookAny() ? "SCENE" : "SCENE WAITING") : (StaticSurfaceOn || StaticSurfaceCompare) ? "SURFACE" : "OFF");
	// This line is always there, so that switching SHADOWEVENGAP shows, whichever way it went.
	_snprintf(lines[numLines++], kLineLength - 1, "EVEN GAP %s, %sBIAS %d", ShadowsEvenGap ? "ON" : "OFF", ShadowsDepthGap ? ((StaticSceneOn || !KeptPrismsOff) ? "DEPTH GAP PART, " : "DEPTH GAP, ") : "", ShadowBiasSteps ? ShadowBiasSteps : 17);

	// So that a picture of the screen says what these were
	_snprintf(lines[numLines++], kLineLength - 1, "PIXEL GLOW %.2f, CURVE %.2f, LEVEL %.2f", PixelLook_Now(kPixelLookGlow), PixelLook_Now(kPixelLookCurve), PixelLook_Now(kPixelLookLevel));

	_snprintf(lines[numLines++], kLineLength - 1, "%s", NormalLinesOn ? kNormalLinesName : kToyViewNames[ToyShadowsMode]);
	_snprintf(lines[numLines++], kLineLength - 1, "COMMIT %s", AVP_BUILD_COMMIT);
	_snprintf(lines[numLines++], kLineLength - 1, "FRAME %d", toyFrame + 1);
	_snprintf(lines[numLines++], kLineLength - 1, "ROOM %s", ToyShadows_RoomName());

	// So that nobody has to remember them. These are the keys the player has now, because they can be changed on the rendering page. For some keys the name is written in the same place each time, so the first is kept while the second is asked for.
	{
		extern char *GetDescriptionOfKey(unsigned char key);

		char lightingKey[kLineLength] = { 0 };

		strncpy(lightingKey, GetDescriptionOfKey(static_cast<unsigned char>(ViewSettings_KeyOnLine(kViewKeyRendering))), sizeof(lightingKey) - 1);

		_snprintf(lines[numLines++], kLineLength - 1, "KEYS: %s VIEW, F7 TAG, F8 CAPTURE", GetDescriptionOfKey(static_cast<unsigned char>(ViewSettings_KeyOnLine(kViewKeyDevViews))));
		_snprintf(lines[numLines++], kLineLength - 1, "KEYS: %s LIGHTING, %s SHADOWS", lightingKey, GetDescriptionOfKey(static_cast<unsigned char>(ViewSettings_KeyOnLine(kViewKeyShadows))));
	}

	if (ShadowShootOn)
	{
		_snprintf(lines[numLines++], kLineLength - 1, ShadowShoot_NumStopped() ? "F9 SHOOT, F10 STOP, F5 UNDO: %d STOPPED" : "F9 SHOOT, F10 STOP, F5 UNDO", ShadowShoot_NumStopped());
	}


	if (ShadowFlickerOn)
	{
		_snprintf(lines[numLines++], kLineLength - 1, "COUNTING FLICKER");
	}

	if (ShadowCapture_IsOn())
	{
		_snprintf(lines[numLines++], kLineLength - 1, "CAPTURING");
	}

	int characters = 0;

	for (int i = 0; i < numLines; i++)
	{
		lines[i][kLineLength - 1] = 0;

		// a room's name comes from the level file, and only these have a place in the font
		for (char *p = lines[i]; *p; p++, characters++)
		{
			if ((unsigned char)*p < 32 || (unsigned char)*p > 126)
			{
				*p = '?';
			}
		}
	}

	ShadowStatusSizes const sizes = ShadowStatus_Sizes();
	int const scale = sizes.scale;
	int const lineHeight = sizes.lineHeight;
	int const margin = sizes.margin;
	int const rightX = ScreenDescriptorBlock.SDB_Width - margin;

	int widest = 0;

	for (int i = 0; i < numLines; i++)
	{
		int width = 0;

		for (char const *p = lines[i]; *p; p++)
		{
			width += MUL_FIXED(scale, AAFontWidths[(unsigned char)*p]);
		}

		widest = (width > widest) ? width : widest;
	}

	// Room for the backing and every letter, or none of it. It leaves half the list free as well, because the tag is only for looking at, and coronas
	// are added to this list after it.
	if (!orthoList->Check(2048 + 4 + characters * 4) || widest + margin * 2 > (int)ScreenDescriptorBlock.SDB_Width)
	{
		return;
	}

	// a dark backing, so that the white letters can be read over anything
	DrawQuad(rightX - widest - margin, margin / 2, widest + margin * 2 - margin / 2, lineHeight * numLines + margin, NO_TEXTURE, RCOLOR_ARGB(150, 0, 0, 0), TRANSLUCENCY_NORMAL);

	for (int i = 0; i < numLines; i++)
	{
		DrawStatusLine(lines[i], rightX, margin + i * lineHeight, scale);
	}
}

// Hudson's play's one line (status=on; added 2026-11-20, so a play that is stuck says why): its step and what it is
// doing, top left, white on a dark backing, in the tag's font. Nothing when it's off or it isn't playing (HudsonPlay_StatusLine gives "")
static void DrawTheStatusLineOfHudsonsPlay()
{
	char const *const said = HudsonPlay_StatusLine();

	if (!said || !*said)
	{
		return;
	}

	char line[200];
	int characters = 0;

	_snprintf(line, sizeof(line) - 1, "%s", said);
	line[sizeof(line) - 1] = 0;

	for (char *p = line; *p; p++, characters++)
	{
		if ((unsigned char)*p < 32 || (unsigned char)*p > 126)
		{
			*p = '?';
		}
	}

	ShadowStatusSizes const sizes = ShadowStatus_Sizes();
	int width = 0;

	for (char const *p = line; *p; p++)
	{
		width += MUL_FIXED(sizes.scale, AAFontWidths[(unsigned char)*p]);
	}

	if (!orthoList->Check(2048 + 4 + characters * 4) || width + sizes.margin * 2 > (int)ScreenDescriptorBlock.SDB_Width)
	{
		return;
	}

	// DrawStatusLine puts a line's right end at rightX, so the left end lands at the margin
	DrawQuad(sizes.margin / 2, sizes.margin / 2, width + sizes.margin, sizes.lineHeight + sizes.margin, NO_TEXTURE, RCOLOR_ARGB(150, 0, 0, 0), TRANSLUCENCY_NORMAL);
	DrawStatusLine(line, sizes.margin + width, sizes.margin, sizes.scale);
}

// THE SUN'S LABEL (asked for 2026-12-06: "big (18 px letters) on a blackbox on top left what we're looking at ... like the frame
// counter"): the star and the air on the screen now (SunLight_Label), in white letters 18 pixels tall on a black box at the top left,
// so that a film says which sun it shows. Nothing unless -dev -rendersunlabel asked for it. With Hudson's play's line on as well, the
// label goes under it.
// Added 2026-12-08 for the AvP port (for the level editor, which never shows the label: renderer.h R_SunLabelFramesDrawn): the frames the label was drawn in
static int sunLabelFramesDrawn = 0;

// DrawTheSunsLabel: the sun's label (SunLight_Label) on the screen, when it has one, counted in sunLabelFramesDrawn.
static void DrawTheSunsLabel()
{
	char const *const said = SunLight_Label();

	if (!said || !*said)
	{
		return;
	}

	sunLabelFramesDrawn = (sunLabelFramesDrawn < 1000000000) ? sunLabelFramesDrawn + 1 : sunLabelFramesDrawn;

	char text[240];
	int characters = 0;

	_snprintf(text, sizeof(text) - 1, "%s", said);
	text[sizeof(text) - 1] = 0;

	// the label is one line or two: a second line starts after a line break
	char *const second = strchr(text, '\n');

	if (second)
	{
		*second = 0;
	}

	char *const lines[2] = { text, second ? second + 1 : 0 };
	int const count = second ? 2 : 1;

	// only these have a place in the font
	for (int which = 0; which < count; which++)
	{
		for (char *p = lines[which]; *p; p++, characters++)
		{
			if ((unsigned char)*p < 32 || (unsigned char)*p > 126)
			{
				*p = '?';
			}
		}
	}

	// The font keeps each letter in a box HUD_FONT_HEIGHT pixels tall, but a capital letter fills only 9 of them (measured on a
	// picture, 2026-12-06): this many times that makes a capital 18 pixels tall
	int const scale = ONE_FIXED * 18 / 9;
	int const lineHeight = MUL_FIXED(scale, HUD_FONT_HEIGHT + 3);
	int const margin = MUL_FIXED(scale, 6);
	int widths[2] = { 0, 0 };

	for (int which = 0; which < count; which++)
	{
		for (char const *p = lines[which]; *p; p++)
		{
			widths[which] += MUL_FIXED(scale, AAFontWidths[(unsigned char)*p]);
		}
	}

	// the box is as wide as the longer line
	int const width = (widths[0] > widths[1]) ? widths[0] : widths[1];

	// room for the box and every letter, or none of it
	if (!orthoList->Check(2048 + 4 + characters * 4) || width + margin * 2 > (int)ScreenDescriptorBlock.SDB_Width)
	{
		return;
	}

	// under Hudson's play's line if that is on the screen too
	char const *const playsLine = HudsonPlay_StatusLine();
	ShadowStatusSizes const plays = ShadowStatus_Sizes();
	int const top = (playsLine && *playsLine) ? plays.margin / 2 + plays.lineHeight + plays.margin : 0;

	// DrawStatusLine puts a line's right end at rightX, so the left end lands at the margin
	DrawQuad(margin / 2, top + margin / 2, width + margin, lineHeight * count + margin, NO_TEXTURE, RCOLOR_ARGB(255, 0, 0, 0), TRANSLUCENCY_NORMAL);

	for (int which = 0; which < count; which++)
	{
		DrawStatusLine(lines[which], margin + widths[which], top + margin + lineHeight * which, scale);
	}
}

// Puts the shoot tool's words on the screen, if it has any.
static void ShootSayWords(const char *words)
{
	static char shootWords[64];

	if (words)
	{
		_snprintf(shootWords, sizeof(shootWords) - 1, "%s", words);
		shootWords[sizeof(shootWords) - 1] = 0;
		NewOnScreenMessage(shootWords);
	}
}

// Shows the polygon last shot in green and each stopped polygon in red, so that anyone can see it's the one they meant. The colour stays on what's nearest, and the outline shows through
// anything, so a polygon with something in front of it can still be found. Its corners are where it was when it was shot, so on something moving, it stays behind.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ShootDrawTints: see above.
static void ShootDrawTints(LPDIRECT3DDEVICE9 device)
{
	float view[12];
	float corners[kShootMostCorners * 3];
	int count = 0;
	bool stopped = false;

	ToyShadows_ViewMatrix(view);

	for (int number = 0; ShadowShoot_TintNumber(number, corners, &count, &stopped); number++)
	{
		if (count < 3 || count > kShootMostCorners)
		{
			continue;
		}

		D3DCOLOR const fill = stopped ? 0x70FF0000 : 0x7000FF00;
		D3DCOLOR const outline = stopped ? 0xFFFF0000 : 0xFF00FF00;
		ToyVec onList[kShootMostCorners];

		for (int i = 0; i < count; i++)
		{
			Shoot_WorldToList(view, &corners[i * 3], &onList[i].x);
		}

		int verts = 0;

		for (int i = 1; i + 1 < count; i++)
		{
			int const order[3] = { 0, i, i + 1 };

			for (int corner = 0; corner < 3; corner++)
			{
				D3DLVERTEX &out = toyChunk[verts++];

				out.x = onList[order[corner]].x;
				out.y = onList[order[corner]].y;
				out.z = onList[order[corner]].z;
				out.color = fill;
				out.specular = 0;
				out.u = 0.0f;
				out.v = 0.0f;
			}
		}

		ToySetVolumeState(device);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

		// a little nearer than the wall it's on, or the two would fight over the same depth
		ToySetFloatState(device, D3DRS_DEPTHBIAS, -0.00001f);
		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, verts / 3, toyChunk, sizeof(D3DLVERTEX));
		ToySetFloatState(device, D3DRS_DEPTHBIAS, 0.0f);

		for (int i = 0; i <= count; i++)
		{
			D3DLVERTEX &out = toyChunk[i];
			ToyVec const &corner = onList[i % count];

			out.x = corner.x;
			out.y = corner.y;
			out.z = corner.z;
			out.color = outline;
			out.specular = 0;
			out.u = 0.0f;
			out.v = 0.0f;
		}

		device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->DrawPrimitiveUP(D3DPT_LINESTRIP, count, toyChunk, sizeof(D3DLVERTEX));
	}
}
#endif   // USE_D3D9

// Are chosen live lights added per pixel in the view being shown? In FINAL, LIGHTING decides. MASK and NORMALS are for looking inside the pass, so for the lights they
// take no notice of it, though their surfaces only have their maps when it asks for them. Every other view leaves all the lights to the game.
static bool ViewAddsLightsPerPixel()
{
	return (ToyShadowsMode == kToyViewFinal && LightingNow != kLightingGouraud) || ToyShadowsMode == kToyViewMask || ToyShadowsMode == kViewNormals;
}

// Can a key that anyone may press do anything right now? Only in a level being played, and not while typing. A menu reads what's typed into it from a queue of its own, and it leaves the game's controls
// switched on, so without the test for menus, a profile called HUDSON would press H and turn the shadows off.
extern int InGameMenusAreRunning(void);

// PlayerKeysCanAct: see above.
static bool PlayerKeysCanAct()
{
	return AvP.MainLoopRunning && !InGameMenusAreRunning() && IOFOCUS_AcceptControls();
}

// And a developer's key? Only with -dev as well, and only where nobody else can be in the game: single player, or a skirmish alone. A skirmish counts as a network game but opens no
// network; a game with any other person in it keeps every one of these off, because they show what walls hide (net_alone.h has the rule).
static bool DevKeysCanAct()
{
	return DevMode && Net_NobodyElseCanBeHere() && PlayerKeysCanAct();
}

// Adds what the fixed buffer gave the surface pass on this frame: the same ranges SurfaceStatic_Draw drew. Every number that says where to look is checked against the lists, even though they were made together.
static void AddTheFixedBufferToNormalLines(NormalLinesList &list, const float *view, const float *axes)
{
	size_t vertexCount = 0, indexCount = 0;
	const StaticVertex *const vertices = StaticLevel_KeptVertices(&vertexCount);
	const uint32_t *const indices = StaticLevel_KeptIndices(&indexCount);
	int rangeCount = 0;
	const StaticRange *const ranges = SurfaceStatic_FrameRanges(&rangeCount);

	if (!vertices || !indices || !ranges)
	{
		return;
	}

	// which frame each corner was last done in, so a corner two triangles share gets one line
	static std::vector<uint32_t> doneInFrame;
	static uint32_t thisFrame = 0;

	if (doneInFrame.size() != vertexCount)
	{
		doneInFrame.assign(vertexCount, 0);
		thisFrame = 0;
	}

	thisFrame++;

	for (int r = 0; r < rangeCount; r++)
	{
		StaticRange const &range = ranges[r];

		for (uint32_t triangle = 0; triangle < range.triangles; triangle++)
		{
			uint64_t const first = (uint64_t)range.firstIndex + (uint64_t)triangle * 3;

			if (first + 3 > indexCount)
			{
				break;
			}

			float corners[9], normals[9];
			size_t at[3];
			bool drawn[3];
			bool allThere = true;

			for (int i = 0; i < 3; i++)
			{
				uint64_t const place = (uint64_t)range.baseVertex + indices[first + i];

				if (place >= vertexCount)
				{
					allThere = false;
					break;
				}

				StaticVertex const &vertex = vertices[place];

				at[i] = (size_t)place;
				drawn[i] = doneInFrame[at[i]] == thisFrame;
				corners[i * 3 + 0] = vertex.x;
				corners[i * 3 + 1] = vertex.y;
				corners[i * 3 + 2] = vertex.z;
				normals[i * 3 + 0] = vertex.nx;
				normals[i * 3 + 1] = vertex.ny;
				normals[i * 3 + 2] = vertex.nz;
			}

			if (!allThere)
			{
				continue;
			}

			NormalLines_AddBufferTriangle(list, view, axes, corners, normals, range.twoSided, drawn);

			for (int i = 0; i < 3; i++)
			{
				if (drawn[i])
				{
					doneInFrame[at[i]] = thisFrame;
				}
			}
		}
	}
}

// The level editor's lines in the 3D view (R_SetEditorWorldLines): slot 0 of R_SetEditorWorldLinesSlot, so the editor's lines draw as they always have
// (2026-11-21: one list a view, for the live plot)
void R_SetEditorWorldLines(const EditorWorldLine *lines, int count)
{
	R_SetEditorWorldLinesSlot(0, lines, count);
}

// The level editor's lines for one view (renderer.h): the same sums and the same card settings as DrawAlienWays, which this is made from, for lines the editor gave in the
// level's places. A slot outside 0..1 is refused: it names no list.
void R_SetEditorWorldLinesSlot(int slot, const EditorWorldLine *lines, int count)
{
	if (slot < 0 || slot >= kEditorLineSlots)
	{
		return;
	}

	EditorLineSlot &kept = editorLineSlots[slot];

	// up to kEditorWorldLinesMost (renderer.h; it was 4096): the waypoint display draws every AI module's boxes and links at once (2026-11-19)
	size_t const wanted = (lines && count > 0) ? (size_t)(count < kEditorWorldLinesMost ? count : kEditorWorldLinesMost) : 0;

	// the editor gives its lines every frame: the same lines as the last time keep the card's copy (DrawEditorWorldLines)
	if (wanted == kept.lines.size() && (wanted == 0 || memcmp(kept.lines.data(), lines, wanted * sizeof(EditorWorldLine)) == 0))
	{
		return;
	}

	kept.lines.clear();

	if (wanted > 0)
	{
		kept.lines.assign(lines, lines + wanted);
	}
	else
	{
		LetGoOfEditorLinesBuffer(kept);   // nothing to draw: the card's copy (up to 32 MB) is let go
	}

	kept.changed = true;
}

// The occlusion queries of the editor's triangle groups (R_SetEditorWorldTriangles): the answers of the frame before are collected at the start of the next draw, then each group gets a query of its own
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
static std::vector<std::pair<int, IDirect3DQuery9 *>> editorGroupQueries;   // each group's query, by its number
#endif   // USE_D3D9
static std::map<int, int> editorGroupPixels;   // each group's pixels the frame before

#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// CollectEditorGroupQueries: takes the answers of the frame before into editorGroupPixels, and lets the queries go.
static void CollectEditorGroupQueries()
{
	for (std::pair<int, IDirect3DQuery9 *> &one : editorGroupQueries)
	{
		DWORD pixels = 0;

		if (one.second->GetData(&pixels, sizeof(pixels), D3DGETDATA_FLUSH) == S_OK)
		{
			editorGroupPixels[one.first] = (int)pixels;
		}

		one.second->Release();
	}

	editorGroupQueries.clear();
}

// The queries are default-pool objects that stay outstanding between frames: they are let go before the device is Reset or lost (ReleaseVolatileResources, d3_func.cpp), and what they said with them
void ReleaseEditorGroupQueries()
{
	for (std::pair<int, IDirect3DQuery9 *> &one : editorGroupQueries)
	{
		one.second->Release();
	}

	editorGroupQueries.clear();
	editorGroupPixels.clear();
}
#endif   // USE_D3D9

// R_EditorTriangleGroupPixels: how many pixels a group of the editor's triangles drew the frame before; -1 for a group not counted.
int R_EditorTriangleGroupPixels(int group)
{
	const auto found = editorGroupPixels.find(group);

	return found == editorGroupPixels.end() ? -1 : found->second;
}

// R_SetEditorWorldTriangles: the editor's filled triangles for slot 0, the first 65,536 when it gives more; none clears them.
void R_SetEditorWorldTriangles(const EditorWorldTriangle *triangles, int count)
{
	editorWorldTriangles.clear();

	if (!triangles || count <= 0)
	{
		// nothing to draw: the queries and what they said are let go
#ifdef USE_D3D9
		for (std::pair<int, IDirect3DQuery9 *> &one : editorGroupQueries)
		{
			one.second->Release();
		}

		editorGroupQueries.clear();
#endif   // USE_D3D9
		editorGroupPixels.clear();
	}

	if (triangles && count > 0)
	{
		// up to 65536 (it was 4096): a full level's editor objects (Invasion has 500 with 100 triangles each) all draw; the draw below is already chunked at kMostTrianglesInOneDraw
		editorWorldTriangles.assign(triangles, triangles + (count < 65536 ? count : 65536));
	}
}

// R_SunLabelFramesDrawn: how many frames the sun's label was drawn in.
int R_SunLabelFramesDrawn()
{
	return sunLabelFramesDrawn;
}

// Added 2026-12-08 for the AvP port (the level editor's ground inset; renderer.h): the box of the view drawn after the main one, while it is drawn
bool R_EditorLaterViewBox(int box[4])
{
	if (!editorLaterViewThisFrame || !editorMainBoxOn || editorMainBox[2] <= 0 || editorMainBox[3] <= 0)
	{
		return false;
	}

	for (int i = 0; i < 4; i++)
	{
		box[i] = editorMainBox[i];
	}

	return true;
}

// Added 2026-12-08 for the AvP port (the level editor's ground inset; renderer.h): the triangles of slot 0 (R_SetEditorWorldTriangles) or slot 1 (a view drawn after the
// main one). Any other slot is refused and changes nothing
void R_SetEditorWorldTrianglesSlot(int slot, const EditorWorldTriangle *triangles, int count)
{
	if (slot == 0)
	{
		R_SetEditorWorldTriangles(triangles, count);
	}
	else if (slot == 1)
	{
		editorWorldTrianglesLater.clear();

		if (triangles && count > 0)
		{
			editorWorldTrianglesLater.assign(triangles, triangles + (count < 65536 ? count : 65536));
		}
	}
}

// THE EDITOR'S PICTURES (R_SetEditorPicture; added 2026-12-14 for the AvP port): each kept as given, and on the card while it is drawn. The card's copy is let go
// with the card's other things on a reset or at the end (ReleaseEditorPictures) and made again from the kept copy when next drawn
struct EditorPicture
{
	std::vector<unsigned int> argb;
	int width = 0;
	int height = 0;
	unsigned int version = 0;   // counted up each time the numbers change: a renderer that keeps its own copy on the card makes it again when this moves
	IDirect3DTexture9 *onCard = nullptr;
};

static EditorPicture editorPictures[kEditorMostPictures];   // the editor's pictures, by number

// R_SetEditorPicture: keeps picture number as given (width by height, each side at most kEditorPictureMostSide), or none; false for a
// number that is not one. The same picture again sends nothing; a new one lets the card's copy go, to be made again.
bool R_SetEditorPicture(int number, const unsigned int *argb, int width, int height)
{
	if (number < 0 || number >= kEditorMostPictures)
	{
		return false;
	}

	bool const none = !argb || width <= 0 || height <= 0;

	if (!none && (width > kEditorPictureMostSide || height > kEditorPictureMostSide))
	{
		return false;
	}

	EditorPicture &picture = editorPictures[number];
	size_t const count = none ? 0 : (size_t)width * (size_t)height;

	// the same picture as the one kept: nothing to send again
	if (!none && picture.width == width && picture.height == height && memcmp(picture.argb.data(), argb, count * sizeof(unsigned int)) == 0)
	{
		return true;
	}

#ifdef USE_D3D9
	if (picture.onCard)
	{
		picture.onCard->Release();
		picture.onCard = nullptr;
	}
#endif   // USE_D3D9

	picture.argb.assign(argb, argb + count);
	picture.width = none ? 0 : width;
	picture.height = none ? 0 : height;
	picture.version++;
	return true;
}

// Before the card is reset, and at the end (ReleaseVolatileResources, d3_func.cpp): the card's copies go; the kept ones stay, to be sent again
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// ReleaseEditorPictures: see above.
void ReleaseEditorPictures()
{
	for (EditorPicture &picture : editorPictures)
	{
		if (picture.onCard)
		{
			picture.onCard->Release();
			picture.onCard = nullptr;
		}
	}
}

// The picture with this number on the card, sent there first if it isn't; null for none (no such picture, or the card refused it: the triangles are then drawn in
// their own colour)
static IDirect3DTexture9 *EditorPictureOnCard(LPDIRECT3DDEVICE9 device, int number)
{
	if (number < 0 || number >= kEditorMostPictures)
	{
		return nullptr;
	}

	EditorPicture &picture = editorPictures[number];

	if (picture.onCard || picture.width <= 0 || picture.height <= 0)
	{
		return picture.onCard;
	}

	D3DLOCKED_RECT rows;

	if (FAILED(device->CreateTexture(picture.width, picture.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &picture.onCard, NULL)))
	{
		picture.onCard = nullptr;
		return nullptr;
	}

	if (FAILED(picture.onCard->LockRect(0, &rows, NULL, 0)))
	{
		picture.onCard->Release();
		picture.onCard = nullptr;
		return nullptr;
	}

	for (int y = 0; y < picture.height; y++)
	{
		memcpy((unsigned char *)rows.pBits + (size_t)y * rows.Pitch, &picture.argb[(size_t)y * picture.width], (size_t)picture.width * sizeof(unsigned int));
	}

	picture.onCard->UnlockRect(0);
	return picture.onCard;
}
#endif   // USE_D3D9

// The level editor's filled triangles (R_SetEditorWorldTriangles): the same sums and the same card settings as DrawEditorWorldLines, with a triangle list in place of the line list
static void DrawEditorWorldTriangles()
{
	DrawEditorTrianglesOf(editorWorldTriangles, true);
}

#ifndef USE_D3D9
// what a group's query said (R_EditorGroupPixelsCollect), kept where R_EditorTriangleGroupPixels reads it
static void AnswerAnEditorGroup(int group, int pixels)
{
	editorGroupPixels[group] = pixels;
}
#endif

// (added 2026-12-08 for the AvP port, for the level editor's ground inset: the same for either slot's list; only slot 0's triangles are counted in occlusion groups, R_EditorTriangleGroupPixels)
static void DrawEditorTrianglesOf(const std::vector<EditorWorldTriangle> &triangles, bool countGroups)
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	static std::vector<D3DLVERTEX> vertices;
	vertices.clear();

	if (countGroups)
	{
		CollectEditorGroupQueries();
	}

	for (size_t i = 0; i < triangles.size(); i++)
	{
		EditorWorldTriangle const &triangle = triangles[i];
		int const at[3][3] = { { triangle.x0, triangle.y0, triangle.z0 }, { triangle.x1, triangle.y1, triangle.z1 }, { triangle.x2, triangle.y2, triangle.z2 } };
		float const onPicture[3][2] = { { triangle.u0, triangle.v0 }, { triangle.u1, triangle.v1 }, { triangle.u2, triangle.v2 } };

		for (int corner = 0; corner < 3; corner++)
		{
			float const x = (float)at[corner][0], y = (float)at[corner][1], z = (float)at[corner][2];
			D3DLVERTEX made;

			// the camera's view by the game's ViewMatrix, then up turned over, as the game's own polygons are
			made.x = ViewMatrix[0] * x + ViewMatrix[1] * y + ViewMatrix[2] * z + ViewMatrix[3];
			made.y = -(ViewMatrix[4] * x + ViewMatrix[5] * y + ViewMatrix[6] * z + ViewMatrix[7]);
			made.z = ViewMatrix[8] * x + ViewMatrix[9] * y + ViewMatrix[10] * z + ViewMatrix[11];
			made.color = triangle.group == kEditorSeeThroughGroup ? triangle.colour : (triangle.colour | 0xFF000000u);   // a see-through one keeps its alpha
			made.specular = RGBA_MAKE(0, 0, 0, 0);
			made.u = (triangle.picture >= 0) ? onPicture[corner][0] : 0.0f;
			made.v = (triangle.picture >= 0) ? onPicture[corner][1] : 0.0f;
			vertices.push_back(made);
		}
	}

	if (vertices.empty())
	{
		return;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
	d3d.mainDecl->Set();

	device->SetPixelShader(NULL);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);       // used by a see-through run only (kEditorSeeThroughGroup)
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	// compared with the level's depth, so a wall hides a triangle behind it, and not written into it
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, ShadowSurfaceBias);

	static const size_t kMostTrianglesInOneDraw = 16000;

	// runs of triangles: the ones of one group (0 or more) together, in a query of their own; the ones with no group in as few draws as possible
	size_t const total = vertices.size() / 3;

	for (size_t first = 0; first < total; )
	{
		int const group = triangles[first].group;
		size_t last = first + 1;

		// and one picture (EditorWorldTriangle picture): a run is drawn with one picture on the card, or none
		while (last < total && triangles[last].group == group && triangles[last].picture == triangles[first].picture)
		{
			last++;
		}

		IDirect3DQuery9 *query = 0;

		// a run with a picture: each pixel the picture's colour times the triangle's, the picture read smoothly and repeated past its edges, as the game's sky
		// draws a ship's (sun_light.cpp DrawTheShips). With none, or one the card refused, the triangle's own colour, as before
		IDirect3DTexture9 *const picture = EditorPictureOnCard(device, triangles[first].picture);

		device->SetTexture(0, picture);

		if (picture)
		{
			device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
			device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
			device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
			device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
			device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
			device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		}
		else
		{
			device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
			device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
		}

		// a solid model's own run writes its depth (renderer.h kEditorSolidGroup); the others are drawn without
		device->SetRenderState(D3DRS_ZWRITEENABLE, group == kEditorSolidGroup ? TRUE : FALSE);
		// a see-through model's run is blended by its own alpha (kEditorSeeThroughGroup); every other run is drawn opaque
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, group == kEditorSeeThroughGroup ? TRUE : FALSE);

		if (countGroups && group >= 0 && SUCCEEDED(device->CreateQuery(D3DQUERYTYPE_OCCLUSION, &query)))
		{
			query->Issue(D3DISSUE_BEGIN);
		}

		for (size_t triangle = first; triangle < last; triangle += kMostTrianglesInOneDraw)
		{
			size_t const left = last - triangle;

			device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(left < kMostTrianglesInOneDraw ? left : kMostTrianglesInOneDraw), &vertices[triangle * 3], sizeof(D3DLVERTEX));
		}

		if (query)
		{
			query->Issue(D3DISSUE_END);
			editorGroupQueries.push_back(std::make_pair(group, query));
		}

		first = last;
	}

	asItWas->Apply();
	asItWas->Release();
#else   // not Direct3D 9 (OpenGL): the triangles through the renderer's seam; a run with a picture has it laid on stage 0 (R_SetEditorPictureOnStage), the colour of each pixel the picture's times the corner's, as Direct3D 9's draw of it
	static std::vector<D3DLVERTEX> vertices;
	vertices.clear();

	if (countGroups)
	{
		R_EditorGroupPixelsCollect(AnswerAnEditorGroup);   // the answers of the frame before
	}

	for (size_t i = 0; i < triangles.size(); i++)
	{
		EditorWorldTriangle const &triangle = triangles[i];
		int const at[3][3] = { { triangle.x0, triangle.y0, triangle.z0 }, { triangle.x1, triangle.y1, triangle.z1 }, { triangle.x2, triangle.y2, triangle.z2 } };
		float const onPicture[3][2] = { { triangle.u0, triangle.v0 }, { triangle.u1, triangle.v1 }, { triangle.u2, triangle.v2 } };

		for (int corner = 0; corner < 3; corner++)
		{
			float const x = (float)at[corner][0], y = (float)at[corner][1], z = (float)at[corner][2];
			D3DLVERTEX made = {};

			// the camera's view by the game's ViewMatrix, then up turned over, as the game's own polygons are (the same sums as Direct3D 9's draw above)
			made.x = ViewMatrix[0] * x + ViewMatrix[1] * y + ViewMatrix[2] * z + ViewMatrix[3];
			made.y = -(ViewMatrix[4] * x + ViewMatrix[5] * y + ViewMatrix[6] * z + ViewMatrix[7]);
			made.z = ViewMatrix[8] * x + ViewMatrix[9] * y + ViewMatrix[10] * z + ViewMatrix[11];
			made.color = triangle.group == kEditorSeeThroughGroup ? triangle.colour : (triangle.colour | 0xFF000000u);   // a see-through one keeps its alpha
			made.u = (triangle.picture >= 0) ? onPicture[corner][0] : 0.0f;
			made.v = (triangle.picture >= 0) ? onPicture[corner][1] : 0.0f;
			vertices.push_back(made);
		}
	}

	if (vertices.empty())
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
	d3d.mainDecl->Set();
	R_SetTexture(0, NO_TEXTURE);   // the white picture: the main pixel shader's colour is then the corner's own, as Direct3D 9's stage set to the diffuse colour has it
	R_BeginEditorFlatPass(ShadowSurfaceBias);

	// the most triangles in one list the renderer takes: by BYTES (render_list_cap.h), not the 16,000 made for Direct3D 9
	size_t const kMostTrianglesInOneDraw = RenderList_MostTriangles(sizeof(D3DLVERTEX));
	size_t const total = vertices.size() / 3;

	// whether an editor picture is on stage 0 now: the stage reads it until it is taken off (R_SetEditorPictureOnStage), and the white picture's own R_SetTexture is left out when the record says it is set
	bool pictureHeld = false;

	for (size_t first = 0; first < total; )
	{
		int const group = triangles[first].group;
		size_t last = first + 1;

		while (last < total && triangles[last].group == group && triangles[last].picture == triangles[first].picture)
		{
			last++;
		}

		{
			// a run's picture, or none (the white picture: the triangle's own colour); a picture the card won't make is drawn in the triangle's own colour as well
			bool onStage = false;
			int const wantedPicture = triangles[first].picture;

			if (wantedPicture >= 0 && wantedPicture < kEditorMostPictures && editorPictures[wantedPicture].width > 0)
			{
				EditorPicture const &held = editorPictures[wantedPicture];

				onStage = R_SetEditorPictureOnStage(wantedPicture, held.version, held.argb.data(), held.width, held.height);
			}

			if (onStage)
			{
				pictureHeld = true;
			}
			else
			{
				if (pictureHeld)
				{
					R_StraightTakePictureOff(0);   // the stage's record is emptied with it, so the white picture is set again below
					pictureHeld = false;
				}

				R_SetTexture(0, NO_TEXTURE);
			}

			// a solid model's own run writes its depth; a see-through model's run is blended by its own alpha; every other run is drawn opaque and writes none (as above)
			ChangeZWriteEnable(group == kEditorSolidGroup ? ZWRITE_ENABLED : ZWRITE_DISABLED);
			ChangeTranslucencyMode(group == kEditorSeeThroughGroup ? TRANSLUCENCY_NORMAL : TRANSLUCENCY_OFF);

			bool const counted = countGroups && group >= 0;   // a group of 0 or more is drawn inside a query of its own (only slot 0's, as Direct3D 9's)

			if (counted)
			{
				R_EditorGroupPixelsBegin(group);
			}

			for (size_t triangle = first; triangle < last; triangle += kMostTrianglesInOneDraw)
			{
				size_t const left = last - triangle;

				R_DrawListFromMemory(*d3d.mainDecl, &vertices[triangle * 3], (uint32_t)((left < kMostTrianglesInOneDraw ? left : kMostTrianglesInOneDraw) * 3), sizeof(D3DLVERTEX));
			}

			if (counted)
			{
				R_EditorGroupPixelsEnd();
			}
		}

		first = last;
	}

	// the last run's picture off the stage, or the lines and every other draw of the frame after it would read it (the Sky Map's lines came out darker than Direct3D 9's with a ship in the frame)
	if (pictureHeld)
	{
		R_StraightTakePictureOff(0);
		R_SetTexture(0, NO_TEXTURE);
	}

	R_EndEditorFlatPass();
#endif   // USE_D3D9
}

// THE LINES ON THE CARD (2026-11-19, for the waypoint display: every AI module's boxes and links at once, genshd1 v2d about 235,000 lines). Until then every end of every line was
// turned into the view on the CPU every frame, then thickened by AlienWaysView_Thicken into five copies (2.5 million ends at 250,000 lines) and sent with DrawPrimitiveUP. Now:
// - the lines are put on the card ONCE, in the level's own places, in a vertex buffer of their own, and again only when R_SetEditorWorldLines is given different lines (or the device changed);
// - the view (the game's ViewMatrix, up turned over, as the game's own polygons are: alien_ways_view.cpp IntoView) and the projection are one matrix, the main shader's WorldViewProj, so the
//   card turns every end itself;
// - THE SAME THICKNESS: AlienWaysView_Thicken moves each copy's ends right, left, up and down by kAlienWaysViewAside times the end's depth (its view z). That is a sum the matrix can hold: the
//   view's x (or y) plus aside times the view's z. So each of the four copies is the same buffer drawn again with that shift between the view and the projection;
// - a line wholly behind the camera costs no CPU at all: the card turns its two ends and clips it away, as it does a line that crosses the near plane;
// - the draws are as long as the card allows (D3DCAPS9 MaxPrimitiveCount), five of them for the whole set on a card that takes a million.
// The depth test, the depth bias and every other card setting are as they were, and put back afterwards. Nothing here runs in the game (the game never sets lines).
// (2026-11-21: the card's copy is a slot's own, EditorLineSlot, so the main view's lines and the inset's are kept apart)
static void LetGoOfEditorLinesBuffer(EditorLineSlot &slot)
{
#ifdef USE_D3D9
	if (slot.buffer)
	{
		slot.buffer->Release();
		slot.buffer = 0;
	}
#endif   // USE_D3D9

	slot.room = 0;
	slot.device = 0;
}

// A slot's lines into its buffer on the card: made bigger only when they no longer fit. False when the card can't take them
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// PutEditorLinesOnTheCard: see above.
static bool PutEditorLinesOnTheCard(EditorLineSlot &slot, LPDIRECT3DDEVICE9 device)
{
	size_t const count = slot.lines.size();

	if (slot.buffer && (slot.device != device || slot.room < count))
	{
		LetGoOfEditorLinesBuffer(slot);
	}

	if (!slot.buffer)
	{
		if (FAILED(device->CreateVertexBuffer((UINT)(count * 2 * sizeof(D3DLVERTEX)), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &slot.buffer, NULL)))
		{
			slot.buffer = 0;
			return false;
		}

		slot.room = count;
		slot.device = device;
	}

	D3DLVERTEX *vertices = 0;

	if (FAILED(slot.buffer->Lock(0, (UINT)(count * 2 * sizeof(D3DLVERTEX)), (void **)&vertices, 0)) || !vertices)
	{
		return false;
	}

	for (size_t i = 0; i < count; i++)
	{
		EditorWorldLine const &line = slot.lines[i];
		int const at[2][3] = { { line.x0, line.y0, line.z0 }, { line.x1, line.y1, line.z1 } };

		for (int end = 0; end < 2; end++)
		{
			D3DLVERTEX &made = vertices[i * 2 + end];

			made.x = (float)at[end][0];
			made.y = (float)at[end][1];
			made.z = (float)at[end][2];
			made.color = line.colour;
			made.specular = RGBA_MAKE(0, 0, 0, 0);
			made.u = 0.0f;
			made.v = 0.0f;
		}
	}

	slot.buffer->Unlock();
	slot.changed = false;
	return true;
}
#endif   // USE_D3D9

// DrawEditorWorldLines: a slot's lines of the level editor, put on the card when they changed and drawn through the level's own sums,
// so a wall hides them; everything changed on the card is put back (Direct3D 9 only, for now).
static void DrawEditorWorldLines(EditorLineSlot &slot)
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	size_t const count = slot.lines.size();

	if (count == 0 || !device)
	{
		return;
	}

	if ((slot.changed || !slot.buffer || slot.device != device) && !PutEditorLinesOnTheCard(slot, device))
	{
		return;
	}

	IDirect3DStateBlock9 *asItWas = 0;

	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.mainDecl->Set();

	device->SetPixelShader(NULL);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	// compared with the level's depth, so a wall hides a line behind it, and not written into it
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, ShadowSurfaceBias);

	device->SetStreamSource(0, slot.buffer, 0, sizeof(D3DLVERTEX));

	// the view as a matrix for a row (x y z 1) times it, as the game's own sums give it on the CPU: view x = ViewMatrix[0..3], view y = -(ViewMatrix[4..7]), view z = ViewMatrix[8..11]
	R_MATRIX view;

	view._11 = ViewMatrix[0];  view._12 = -ViewMatrix[4];  view._13 = ViewMatrix[8];   view._14 = 0.0f;
	view._21 = ViewMatrix[1];  view._22 = -ViewMatrix[5];  view._23 = ViewMatrix[9];   view._24 = 0.0f;
	view._31 = ViewMatrix[2];  view._32 = -ViewMatrix[6];  view._33 = ViewMatrix[10];  view._34 = 0.0f;
	view._41 = ViewMatrix[3];  view._42 = -ViewMatrix[7];  view._43 = ViewMatrix[11];  view._44 = 1.0f;

	// the lines, then the four moved copies (AlienWaysView_Thicken's right, left, up and down, in its order)
	static const float kMoves[5][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.0f, -1.0f } };

	static size_t mostInOneDraw = 0;

	if (mostInOneDraw == 0)
	{
		D3DCAPS9 caps;

		mostInOneDraw = SUCCEEDED(device->GetDeviceCaps(&caps)) && caps.MaxPrimitiveCount > 0 ? (size_t)caps.MaxPrimitiveCount : 65535;
	}

	for (int m = 0; m < 5; m++)
	{
		// the view's x and y plus aside times its z: a row times this is the moved end
		R_MATRIX shift;

		D3DXMatrixIdentity(&shift);
		shift._31 = kMoves[m][0] * kAlienWaysViewAside;
		shift._32 = kMoves[m][1] * kAlienWaysViewAside;

		R_MATRIX const viewProjection = view * shift * d3d.matProjection;

		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &viewProjection);

		for (size_t first = 0; first < count; first += mostInOneDraw)
		{
			size_t const left = count - first;

			device->DrawPrimitive(D3DPT_LINELIST, (UINT)(first * 2), (UINT)(left < mostInOneDraw ? left : mostInOneDraw));
		}
	}

	asItWas->Apply();
	asItWas->Release();
#else   // not Direct3D 9 (OpenGL): the same lines through the renderer's seam. The ends are put in the level's own places once (and again when the editor gives other lines), the card turns each by the
	// same one matrix, and the lines are drawn five times, the thickening's four moved copies after them, as Direct3D 9's draw does. A line primitive has no polygon offset, so the depth bias is
	// put into the matrix: a clip z pulled by bias times its w is a depth pulled by bias.
	size_t const count = slot.lines.size();

	if (count == 0)
	{
		return;
	}

	static std::vector<D3DLVERTEX> slotVertices[kEditorLineSlots];
	static size_t slotCounts[kEditorLineSlots] = {};
	size_t const slotNumber = (size_t)(&slot - editorLineSlots);
	std::vector<D3DLVERTEX> &vertices = slotVertices[slotNumber];

	if (slot.changed || slotCounts[slotNumber] != count)
	{
		vertices.assign(count * 2, D3DLVERTEX());

		for (size_t i = 0; i < count; i++)
		{
			EditorWorldLine const &line = slot.lines[i];
			int const at[2][3] = { { line.x0, line.y0, line.z0 }, { line.x1, line.y1, line.z1 } };

			for (int end = 0; end < 2; end++)
			{
				D3DLVERTEX &made = vertices[i * 2 + end];

				made.x = (float)at[end][0];
				made.y = (float)at[end][1];
				made.z = (float)at[end][2];
				made.color = line.colour;
				made.specular = RGBA_MAKE(0, 0, 0, 0);
				made.u = 0.0f;
				made.v = 0.0f;
			}
		}

		slotCounts[slotNumber] = count;
		slot.changed = false;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.mainDecl->Set();
	R_SetTexture(0, NO_TEXTURE);   // the white picture: the corner's own colour comes through, as Direct3D 9's stage set to the diffuse colour has it
	R_BeginEditorFlatPass(0.0f);   // notes the mixing and the depth writes, and puts them back at the end
	ChangeTranslucencyMode(TRANSLUCENCY_OFF);
	ChangeZWriteEnable(ZWRITE_DISABLED);   // compared with the level's depth, so a wall hides a line behind it, and not written into it

	// the view as a matrix for a row (x y z 1) times it, as the game's own sums give it on the CPU: view x = ViewMatrix[0..3], view y = -(ViewMatrix[4..7]), view z = ViewMatrix[8..11]
	R_MATRIX view(ViewMatrix[0], -ViewMatrix[4], ViewMatrix[8], 0.0f,
		ViewMatrix[1], -ViewMatrix[5], ViewMatrix[9], 0.0f,
		ViewMatrix[2], -ViewMatrix[6], ViewMatrix[10], 0.0f,
		ViewMatrix[3], -ViewMatrix[7], ViewMatrix[11], 1.0f);

	// the lines, then the four moved copies (AlienWaysView_Thicken's right, left, up and down, in its order)
	static const float kMoves[5][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.0f, -1.0f } };
	// 16,000 lines of 2 corners of 28 bytes (D3DLVERTEX) are 896,000 bytes, under the 1 MB a list may hold; the cut is the smaller of that and what the cap allows (render_list_cap.h)
	size_t const kMostLinesInOneDraw = RenderList_MostLineCorners(sizeof(D3DLVERTEX)) / 2 < 16000 ? RenderList_MostLineCorners(sizeof(D3DLVERTEX)) / 2 : 16000;

	for (int m = 0; m < 5; m++)
	{
		// the view's x and y plus aside times its z: a row times this is the moved end
		R_MATRIX shift(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, kMoves[m][0] * kAlienWaysViewAside, kMoves[m][1] * kAlienWaysViewAside, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
		R_MATRIX viewProjection = view * shift * d3d.matProjection;

		for (int row = 0; row < 4; row++)
		{
			viewProjection.m[row][2] += ShadowSurfaceBias * viewProjection.m[row][3];   // the depth bias, in the clip z
		}

		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &viewProjection);

		for (size_t first = 0; first < count; first += kMostLinesInOneDraw)
		{
			size_t const left = count - first;

			R_DrawLinesFromMemory(*d3d.mainDecl, &vertices[first * 2], (uint32_t)((left < kMostLinesInOneDraw ? left : kMostLinesInOneDraw) * 2), sizeof(D3DLVERTEX));
		}
	}

	R_EndEditorFlatPass();
#endif   // USE_D3D9
}

// The ALIEN WAYS view: the way each alien is following, as coloured lines through the level (alien_ways_view.h), when the developer asks
// for it (-dev -alienwaysview). AlienWays_WaysToShow gives the ways, on this, the game's thread, good until the next
// frame of the game. The lines go through the same sums as the level's own polygons, by this frame's ViewMatrix, so a wall hides a way behind
// it. Everything this changes on the card is put back afterwards, as DrawNormalLines does. Never in a network game: it would show where the
// aliens are going, through the walls.
static void DrawAlienWays()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	if (!AlienWaysViewSwitchedOn || !Net_NobodyElseCanBeHere())
	{
		return;
	}

	static const size_t kMostShown = 64;
	AlienWaysShown shown[kMostShown];
	size_t const count = AlienWays_WaysToShow(shown, kMostShown);

	static std::vector<AlienWaysViewEnd> ends;
	ends.clear();

	for (size_t i = 0; i < count && i < kMostShown; i++)
	{
		// A kept way (its alien isn't following it now) is drawn dimmed (modified 2026-11-11 for the AvP port, #109)
		if (shown[i].kept)
		{
			AlienWaysView_AddKeptWay(ViewMatrix, shown[i].points, shown[i].count, &ends);
		}
		else
		{
			AlienWaysView_AddWay(ViewMatrix, shown[i].points, shown[i].count, shown[i].heading, &ends);
		}
	}

	if (ends.empty())
	{
		return;
	}

	// Every line about three pixels wide, so the ways are easier to see (modified 2026-11-11 for the AvP port, #109;
	// alien_ways_view.h)
	AlienWaysView_Thicken(&ends, kAlienWaysViewAside);

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	// The same settings as DrawNormalLines: plain coloured lines, no texture, tested against the level's depth but not written into it
	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
	d3d.mainDecl->Set();

	device->SetPixelShader(NULL);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	// Compared with the level's depth, so a wall hides a way behind it, and not written into it
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, ShadowSurfaceBias);

	static const size_t kMostLinesInOneDraw = 16000;
	static std::vector<D3DLVERTEX> vertices;
	vertices.resize(ends.size());

	for (size_t i = 0; i < ends.size(); i++)
	{
		vertices[i].x = ends[i].x;
		vertices[i].y = ends[i].y;
		vertices[i].z = ends[i].z;
		vertices[i].color = ends[i].colour;
		vertices[i].specular = RGBA_MAKE(0, 0, 0, 0);
		vertices[i].u = 0.0f;
		vertices[i].v = 0.0f;
	}

	for (size_t line = 0; line < ends.size() / 2; line += kMostLinesInOneDraw)
	{
		size_t const left = ends.size() / 2 - line;

		device->DrawPrimitiveUP(D3DPT_LINELIST, (UINT)(left < kMostLinesInOneDraw ? left : kMostLinesInOneDraw), &vertices[line * 2], sizeof(D3DLVERTEX));
	}

	asItWas->Apply();
	asItWas->Release();
#endif   // USE_D3D9
}

// The NORMAL LINES view: see normal_lines.h. The lines go through the same sums as the level's own polygons, so the depth buffer can compare them with it, and that's what makes a wall hide them. Everything this changes
// on the card is put back afterwards, because it's in the middle of the frame. Its pixel shader wants a texture and there's none, so it goes without. A network game gets none of this:
// these views can show what's behind a wall.
static void DrawNormalLines()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	if (!NormalLinesOn || ToyShadowsMode != kToyViewFinal || !Net_NobodyElseCanBeHere())
	{
		return;
	}

	// LIGHTING or SHADOWS can have turned the view on part way through this frame, and then it started with the list of normals closed. The copy would still hold an older frame's numbers, in the
	// places this frame's polygons have now, and every line would be comparing one polygon with another's normal. The next frame is right.
	if (!surfaceNormalsWereWrittenThisFrame)
	{
		return;
	}

	uint32_t verticesInCopy = 0;
	const float *const normals = SurfaceNormals_TheCopy(&verticesInCopy);

	if (!normals)
	{
		return;
	}

	float view[12], axes[9];
	ToyShadows_ViewMatrix(view);
	ToyShadows_WorldAxes(axes);

	static NormalLinesList list;
	static NormalLinesShapes shapes;
	NormalLines_Clear(list);
	NormalLines_ForgetShapes(shapes);

	bool const bufferDrew = surfacePicturesAreFromThisFrame && SurfacePictures_LastDrawWasFromBuffer();

	for (size_t i = 0; i < normalLinesPolygons.size(); i++)
	{
		NormalLinesPolygon const &polygon = normalLinesPolygons[i];

		if (polygon.firstVertex <= verticesInCopy && polygon.corners <= verticesInCopy - polygon.firstVertex)
		{
			int const pastNinetyBefore = list.pastNinety, badlyBefore = list.found[kNormalLeansBadly], leaningBefore = list.found[kNormalLeans];

			NormalLines_AddListPolygon(list, &normalLinesCorners[polygon.firstCorner * 3], normals + polygon.firstVertex * 4, (int)polygon.corners, axes, bufferDrew);
			NormalLines_NoteShape(shapes, polygon.shapeNumber, polygon.behaviour, polygon.hasPolygonList, list.pastNinety - pastNinetyBefore, list.found[kNormalLeansBadly] - badlyBefore, list.found[kNormalLeans] - leaningBefore);
		}
	}

	if (bufferDrew)
	{
		AddTheFixedBufferToNormalLines(list, view, axes);
	}

	// The first frame of the view always says its counts, so that a person can read off the numbers for where they're standing. A gap in the frames means the view was turned off and on again.
	static int lastFrameDrawn = -2;
	static bool saidItStoppedShort = false;
	bool const firstFrameOfTheView = toyFrame > lastFrameDrawn + 1 || toyFrame < lastFrameDrawn;
	bool const stoppedShort = NormalLines_StoppedShort(list, normalLinesNotNoted);

	lastFrameDrawn = toyFrame;

	if (firstFrameOfTheView || toyFrame % kFramesBetweenReports == 0 || (stoppedShort && !saidItStoppedShort))
	{
		char line[600];
		NormalLines_Describe(list, toyFrame, surfacePicturesAreFromThisFrame, bufferDrew, earlyFlushThisFrame, normalLinesNotNoted, line, sizeof(line));
		line[sizeof(line) - 1] = 0;
		LogString(line);

		static const int kShapesInTheLog = 6;
		char shapesLine[1000];
		NormalLines_PutWorstFirst(shapes);
		NormalLines_DescribeShapes(shapes, GetLoadedShapeName, kShapesInTheLog, shapesLine, sizeof(shapesLine));
		shapesLine[sizeof(shapesLine) - 1] = 0;
		LogString(shapesLine);

		saidItStoppedShort = saidItStoppedShort || stoppedShort;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)))
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.mainEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
	d3d.mainDecl->Set();

	device->SetPixelShader(NULL);
	device->SetTexture(0, NULL);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	// This is what makes a wall hide them. Turning it off would paint them over the wall. They start on a surface, so they go a hair nearer, or the surface would hide their first few pixels and a whole outline.
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	ToySetFloatState(device, D3DRS_DEPTHBIAS, ShadowSurfaceBias);

	// a card only takes so many at once, and this is well under what any of them takes
	static const size_t kMostLinesInOneDraw = 16000;
	static std::vector<D3DLVERTEX> vertices;

	for (int kind = 0; kind < kNormalLineKinds; kind++)
	{
		std::vector<NormalLineEnd> const &ends = list.ends[kind];

		vertices.resize(ends.size());

		for (size_t i = 0; i < ends.size(); i++)
		{
			vertices[i].x = ends[i].x;
			vertices[i].y = ends[i].y;
			vertices[i].z = ends[i].z;
			vertices[i].color = RGBA_MAKE(ends[i].red, ends[i].green, ends[i].blue, 255);
			vertices[i].specular = RGBA_MAKE(0, 0, 0, 0);
			vertices[i].u = 0.0f;
			vertices[i].v = 0.0f;
		}

		for (size_t line = 0; line < ends.size() / 2; line += kMostLinesInOneDraw)
		{
			size_t const left = ends.size() / 2 - line;

			device->DrawPrimitiveUP(D3DPT_LINELIST, (UINT)(left < kMostLinesInOneDraw ? left : kMostLinesInOneDraw), &vertices[line * 2], sizeof(D3DLVERTEX));
		}
	}

	asItWas->Apply();
	asItWas->Release();
#endif   // USE_D3D9
}

// The developer tools show what walls hide. EDGES and RED VOLUMES draw the shadow of someone behind a wall straight through it, and the shoot tool and the reports say much the same in
// words. In a network game that's cheating, so none of it runs there, whatever the command line said, and the log says why once. This is asked every frame, because a game only becomes a
// network game after it has started, and a view that was put aside can come back.
// Everything the command line can change about how shadows and lights are drawn, with what it was when the game was built: this is read before WinMain reads the command line.
extern int StaticSceneNoLiveLights;
extern int KeptSnap;   // -keptsnap: 0 leaves a kept prism's corners exact, 1 or 2 snaps them (shadow_volumes_card.cpp)

// shadowTuning: each number the command line can change, with what it was as built (see above).
static const ShadowTuningNumber shadowTuning[] =
{
	{ &ShadowsEvenGap, ShadowsEvenGap },
	{ &StaticSurfaceOn, StaticSurfaceOn },
	{ &StaticSceneOn, StaticSceneOn },
	{ &StaticSceneNoLiveLights, StaticSceneNoLiveLights },
	{ &StaticSurfaceCompare, StaticSurfaceCompare },
	{ &KeptPrismsOff, KeptPrismsOff },
	{ &ShadowsDepthGap, ShadowsDepthGap },
	{ &ShadowBiasSteps, ShadowBiasSteps },
	{ &KeptSnap, KeptSnap },
	{ &ToyShadowsDarkness, ToyShadowsDarkness },
	{ &ToyShadowsSoft, ToyShadowsSoft },
	{ &ToyShadowsPositions, ToyShadowsPositions },
	{ &ToyShadowsNearLights, ToyShadowsNearLights },
	{ &ToyShadowsLampSize, ToyShadowsLampSize },
	{ &ToyShadowsFlareSize, ToyShadowsFlareSize },
	{ &ToyShadowsModelGap, ToyShadowsModelGap },
	{ &ToyShadowsFlareReach, ToyShadowsFlareReach },
	{ &ToyShadowsFlareCap, ToyShadowsFlareCap },
	{ &ToyShadowsWorld, ToyShadowsWorld },
	{ &ToyShadowsTest, ToyShadowsTest },
	{ &ShadowLightsByNearest, ShadowLightsByNearest },
	{ &ToyShadowsMaxLights, ToyShadowsMaxLights },
	{ &ToyShadowsMaxBrief, ToyShadowsMaxBrief },
	{ &ShadowsPretendNoFloatBlend, ShadowsPretendNoFloatBlend },
	{ &ToyShadowsCasters, ToyShadowsCasters }
};

// shadowSurfaceBiasAsBuilt: the surface pictures' depth bias as built, put back the same way.
static float const shadowSurfaceBiasAsBuilt = ShadowSurfaceBias;

// KeepDeveloperToolsOutOfNetworkGames: in a game with anyone else in it, every developer's view and tool off, the lamp's and the
// pixels' looks and every number in shadowTuning back as built, each said once in the log (see above).
static void KeepDeveloperToolsOutOfNetworkGames()
{
	if (Net_NobodyElseCanBeHere())
	{
		return;
	}

	bool const tuningWasChanged = ShadowTuning_PutBack(shadowTuning, (int)(sizeof(shadowTuning) / sizeof(shadowTuning[0])));

	if (NormalLinesOn)
	{
		NormalLinesOn = 0;
		LogString("normal lines: this is a network game, so they're off");
	}

	if (SnowPassesViewOn == 5 || SnowPassesViewOn == 7 || SnowPassesViewOn == 8)
	{
		AvPxSnowAlphaTest_On() = SnowAlphaTestAtStart;   // the view key's WATER/SNOW ALPHA TEST place undone (WATER MOTION and WATER MOTION CHEVRONS are the same test view): the test as the run started it
		AvPxSnowAlphaTest_Seconds() = SnowAlphaSecondsAtStart;
	}

	if (SnowPassesViewOn == 7 || SnowPassesViewOn == 8 || SnowPassesViewOn == 9)
	{
		AvPxCardView_Mode() = CardViewAtStart;   // the view key's WATER MOTION place, the chevrons' or the on-picture one after it, undone: the card's view as the run started it
	}

	KeepTheSnowColourViewOutOfNetworkGames();   // after the place's own restore, which puts back what the launch said

	if (SnowPassesViewOn == 2)
	{
		AvPxSnowCover_Cut() = SnowCoverAtStart;   // the view key's WATER/SNOW CUT place undone: the cover as the run started
	}

	if (SnowPassesViewOn || AvPxSnowTint_On())
	{
		SnowPassesViewOn = 0;
		AvPxSnowTint_On() = false;
		LogString("snow tint: this is a network game, so it's off");
	}

	// The aliens' ways aren't drawn in a network game (DrawAlienWays asks too), even with -alienwaysview. The switch stays, as it's set once at
	// start. The log says so once, and only when the view was asked for (modified 2026-11-11, #109).
	static bool saidAlienWaysArentDrawn = false;

	if (AlienWaysViewSwitchedOn && !saidAlienWaysArentDrawn)
	{
		saidAlienWaysArentDrawn = true;
		LogString("alien ways view: this is a network game, so the aliens' ways aren't drawn");
	}

	// A bigger or brighter lamp than the others have would be cheating. How quickly it follows the view isn't: LAMPFOLLOW only moves the lamp.
	if (ShoulderLamp_PutSpotBack())
	{
		LogString("lamp: this is a network game, so its size and strength are back as they were built");
	}

	// And so would a brighter room than the others have
	if (PixelLook_PutBack())
	{
		LogString("pixel look: this is a network game, so PIXELGLOW, PIXELCURVE and PIXELLEVEL are back as they were built");
	}

	ShadowSurfaceBias = shadowSurfaceBiasAsBuilt;

	bool const viewShowsTooMuch = ToyShadowsMode != kToyViewOff && ToyShadowsMode != kToyViewFinal;

	if (!viewShowsTooMuch && !ShadowShootOn && !ShadowFlickerOn && !ShadowsFullReport && !StaticCompareDropsHalf && !tuningWasChanged)
	{
		return;
	}

	if (viewShowsTooMuch)
	{
		ToyShadowsMode = kToyViewFinal;
	}

	ShadowShootOn = 0;
	ShadowFlickerOn = 0;
	ShadowsFullReport = 0;
	StaticCompareDropsHalf = 0;

	static bool toldThem = false;

	if (!toldThem)
	{
		toldThem = true;
		LogString("shadows: this is a network game, so the developer views, the shoot tool, the flicker count and the full report are off, and what the command line changed about how shadows and lights are drawn is back as it was built");
	}
}

// What the commands and keys have asked for, until the end of this frame's shadows. See view_switches.h.
static int shadowsAsked = kAskedNothing;
static int lightingAsked = kAskedNothing;   // LIGHTING
static int shadowAmbientAsked = kAskedNothing;   // SHADOWAMBIENT
static int shadowEvenGapAsked = kAskedNothing;   // SHADOWEVENGAP

// Whether LIGHTING and SHADOWS were both off when last looked at, for J and for seeing when that changes
static bool switchesWereAllOff = false;
static int viewToComeBackTo = kToyViewFinal;   // the view to go back to when the switches come on again

// At the game's start, before any frame: the two switches and the view that goes with them, together, so they can't disagree.
void ViewSwitches_SetAtStart(int lighting, int volumes)
{
	LightingNow = lighting;
	ShadowVolumesOn = volumes;
	switchesWereAllOff = lighting == kLightingGouraud && !volumes;
	ToyShadowsMode = switchesWereAllOff ? kToyViewOff : kToyViewFinal;
}

// SaySwitch: words on the screen for a moment and in the log.
static void SaySwitch(const char *words)
{
	static char message[100];
	_snprintf(message, sizeof(message) - 1, "%s", words);
	message[sizeof(message) - 1] = 0;

	// The main menus can change these too, and there's no HUD there to show a message: nothing has been set up for one until a level starts.
	if (AvP.MainLoopRunning)
	{
		NewOnScreenMessage(message);
	}

	LogString(message);
}

// A reason is worth hearing once. After that, a press only needs to say what it did.
static void SayReasonOnce(bool *said, const char *words)
{
	if (!*said)
	{
		*said = true;
		SaySwitch(words);
	}
}

// ShadowsCommand: the console's SHADOWS: 0, 1 or nothing to switch; asked for, and made at the end of the frame's shadows.
void ShadowsCommand(char *words)
{
	if (!SwitchWords_ShadowsAsk(words, &shadowsAsked))
	{
		SaySwitch("SHADOWS TAKES 0 OR 1, OR NOTHING TO SWITCH IT");
	}
}

// LightingCommand: the console's LIGHTING: 1 Gouraud, 2 per pixel, 3 normals, 4 relief, or nothing for the next; asked for, and made at
// the end of the frame's shadows.
void LightingCommand(char *words)
{
	if (!SwitchWords_LightingAsk(words, &lightingAsked))
	{
		SaySwitch("LIGHTING TAKES 1 GOURAUD, 2 PERPIXEL, 3 NORMALS OR 4 RELIEF, OR NOTHING FOR THE NEXT");
	}
}

// Anyone can use this, like LIGHTING: it only changes how quickly this player's own lamp moves. On its own it says what it is now. It's only for this run of the game.
void LampFollowCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (words)
	{
		SwitchWords_Trim(words, &start, &length);
	}

	double seconds = ShoulderLamp_FollowSeconds();

	if (length > 0 && !ShoulderLamp_FollowSecondsFromWords(start, (unsigned int)length, &seconds))
	{
		SaySwitch("LAMPFOLLOW TAKES SECONDS FROM 0 TO 5, LIKE 0.5. 0 STICKS THE LAMP TO THE VIEW");
		return;
	}

	ShoulderLamp_SetFollowSeconds(seconds);

	char said[60] = { 0 };

	if (seconds > 0.0)
	{
		_snprintf(said, sizeof(said) - 1, "LAMP CATCHES UP IN %.2f SECONDS", seconds);
	}
	else
	{
		_snprintf(said, sizeof(said) - 1, "LAMP IS STUCK TO THE VIEW");
	}

	SaySwitch(said);
}

// In a network game a number is refused, and says why. On its own, either command can still say what it is.
static bool LampStaysAsBuiltHere(const char *why, size_t length)
{
	if (AvP.Network == I_No_Network || length == 0)
	{
		return false;
	}

	SaySwitch(why);
	return true;
}

// LAMPSPOTSIZE and LAMPINTENSITY: how big and how strong this player's lamp is, for this run of the game. On its own, each says what it is now.
void LampSpotSizeCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (words)
	{
		SwitchWords_Trim(words, &start, &length);
	}

	if (LampStaysAsBuiltHere("LAMPSPOTSIZE IS OFF IN A NETWORK GAME: A BIGGER LAMP WOULD BE CHEATING", length))
	{
		return;
	}

	double size = ShoulderLamp_SpotSize();

	if (length > 0 && !ShoulderLamp_SpotSizeFromWords(start, (unsigned int)length, &size))
	{
		SaySwitch("LAMPSPOTSIZE TAKES A NUMBER FROM 0.25 TO 2, LIKE 1");
		return;
	}

	ShoulderLamp_SetSpotSize(size);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP SPOT SIZE IS %.2f", size);
	SaySwitch(said);
}

// LAMPLOOK (shoulder_lamp.h): how the player's own lamp looks when it could be a real light, for this run of the game, playing alone. On its own it
// says what it is now. Added 2026-11-11 for the AvP port.
void LampLookCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (words)
	{
		SwitchWords_Trim(words, &start, &length);
	}

	if (LampStaysAsBuiltHere("LAMPLOOK IS OFF IN A NETWORK GAME: THE LAMP STAYS AS BUILT", length))
	{
		return;
	}

	int look = ShoulderLamp_Look();

	if (length > 0 && !ShoulderLamp_LookFromWords(start, (unsigned int)length, &look))
	{
		SaySwitch("LAMPLOOK TAKES 0 TO 3: 0 THE REAL LIGHT, 1 THE REAL LIGHT AND THE PAINTED SPOT, 2 PAINTED ONLY, 3 THE REAL LIGHT AND THE PAINTED LAMP AT FULL");
		return;
	}

	ShoulderLamp_SetLook(look);
	SaySwitch(look == kShoulderLampLookBoth ? "LAMP LOOK IS 1: THE REAL LIGHT AND THE PAINTED SPOT, AS BUILT" :
		(look == kShoulderLampLookPainted ? "LAMP LOOK IS 2: PAINTED ONLY" :
		(look == kShoulderLampLookBothFull ? "LAMP LOOK IS 3: THE REAL LIGHT AND THE PAINTED LAMP AT FULL" : "LAMP LOOK IS 0: THE REAL LIGHT ONLY")));
}

// LampIntensityCommand: the console's LAMPINTENSITY: how strong the lamp's spot is, 0.25 to 2. With no words it says what it is now; a number out of its range is refused, and says
// the range; in a game with anyone else in it, it stays as built.
void LampIntensityCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (words)
	{
		SwitchWords_Trim(words, &start, &length);
	}

	if (LampStaysAsBuiltHere("LAMPINTENSITY IS OFF IN A NETWORK GAME: A BRIGHTER LAMP WOULD BE CHEATING", length))
	{
		return;
	}

	double intensity = ShoulderLamp_Intensity();

	if (length > 0 && !ShoulderLamp_IntensityFromWords(start, (unsigned int)length, &intensity))
	{
		SaySwitch("LAMPINTENSITY TAKES A NUMBER FROM 0.25 TO 2, LIKE 1");
		return;
	}

	ShoulderLamp_SetIntensity(intensity);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP INTENSITY IS %.2f", intensity);
	SaySwitch(said);
}

// THE LAMP'S LOOK, R-LAMP-1 (shoulder_lamp.h): LAMPSTRENGTH, LAMPHALFDISTANCE, LAMPCONE, LAMPSPILL, LAMPSHOULDER and LAMPSPOTHALFDISTANCE, for this run of the
// game, playing alone. On its own, each says what it is now. Added 2026-11-14 for the AvP port.

// What every one of them does first: the words, trimmed, and in a network game a number is refused and says why. Gives back false when that's all there is to do.
// name is one of the commands' own names, written in the code, never anything typed.
static bool LampLookWords(char *words, const char *name, char const **start, size_t *length)
{
	*start = "";
	*length = 0;

	if (words)
	{
		SwitchWords_Trim(words, start, length);
	}

	char why[80] = { 0 };

	_snprintf(why, sizeof(why) - 1, "%s IS OFF IN A NETWORK GAME: THE LAMP STAYS AS BUILT", name);
	return !LampStaysAsBuiltHere(why, *length);
}

// LampStrengthCommand: the console's LAMPSTRENGTH: the lamp's strength, 0.1 to 4. With no words it says what it is now; a number out of its range is refused, and says
// the range; in a game with anyone else in it, it stays as built.
void LampStrengthCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPSTRENGTH", &start, &length))
	{
		return;
	}

	double strength = ShoulderLamp_Strength();

	if (length > 0 && !ShoulderLamp_StrengthFromWords(start, (unsigned int)length, &strength))
	{
		SaySwitch("LAMPSTRENGTH TAKES A NUMBER FROM 0.1 TO 4, LIKE 2.2");
		return;
	}

	ShoulderLamp_SetStrength(strength);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP STRENGTH IS %.2f", ShoulderLamp_Strength());
	SaySwitch(said);
}

// LampHalfDistanceCommand: the console's LAMPHALFDISTANCE: the lamp's half-distance, 1000 to 20000 mm. With no words it says what it is now; a number out of its range is refused, and says
// the range; in a game with anyone else in it, it stays as built.
void LampHalfDistanceCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPHALFDISTANCE", &start, &length))
	{
		return;
	}

	double millimetres = ShoulderLamp_HalfDistance();

	if (length > 0 && !ShoulderLamp_HalfDistanceFromWords(start, (unsigned int)length, &millimetres))
	{
		SaySwitch("LAMPHALFDISTANCE TAKES MILLIMETRES FROM 1000 TO 20000, LIKE 5000");
		return;
	}

	ShoulderLamp_SetHalfDistance(millimetres);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP HALF-DISTANCE IS %.0f MM", ShoulderLamp_HalfDistance());
	SaySwitch(said);
}

// LAMPRANGE (shoulder_lamp.h): how far the lamp reaches, for this run of the game, playing alone; a network game keeps it as built. On its own it says what it is now.
// Added 2026-12-21 for the AvP port.
void LampRangeCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPRANGE", &start, &length))
	{
		return;
	}

	double millimetres = ShoulderLamp_Range();

	if (length > 0 && !ShoulderLamp_RangeFromWords(start, (unsigned int)length, &millimetres))
	{
		SaySwitch("LAMPRANGE TAKES MILLIMETRES FROM 5000 TO 40000, LIKE 20000");
		return;
	}

	ShoulderLamp_SetRange(millimetres);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP RANGE IS %.0f MM", ShoulderLamp_Range());
	SaySwitch(said);
}

// LAMPAUTOBYRANGE (shoulder_lamp.h): one knob for the lamp, in metres, for this run of the game, playing alone; a network game keeps it off. On its own it says
// what it is now, and what it set. Added 2026-12-21 for the AvP port.
void LampAutoByRangeCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPAUTOBYRANGE", &start, &length))
	{
		return;
	}

	double metres = ShoulderLamp_AutoByRange();

	if (length > 0 && !ShoulderLamp_AutoByRangeFromWords(start, (unsigned int)length, &metres))
	{
		SaySwitch("LAMPAUTOBYRANGE TAKES METRES FROM 5 TO 40, LIKE 20, OR 0 FOR OFF");
		return;
	}

	ShoulderLamp_SetAutoByRange(metres);

	char said[160] = { 0 };

	if (ShoulderLamp_AutoByRange() == 0.0)
	{
		_snprintf(said, sizeof(said) - 1, "LAMP AUTO BY RANGE IS OFF");
	}
	else
	{
		_snprintf(said, sizeof(said) - 1, "LAMP AUTO BY RANGE IS %.0f M: RANGE %.0f, CONE %.3f %.3f, STRENGTH %.2f, INTENSITY %.2f, HALF-DISTANCE %.0f, SPILL %.3f", ShoulderLamp_AutoByRange(),
			ShoulderLamp_Range(), ShoulderLamp_ConeInside(), ShoulderLamp_ConeOutside(), ShoulderLamp_Strength(), ShoulderLamp_Intensity(), ShoulderLamp_HalfDistance(), ShoulderLamp_Spill());
	}

	SaySwitch(said);
}

// LampConeCommand: the console's LAMPCONE: the cone's inside and outside. With no words it says what it is now; a number out of its range is refused, and says
// the range; in a game with anyone else in it, it stays as built.
void LampConeCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPCONE", &start, &length))
	{
		return;
	}

	double inside = ShoulderLamp_ConeInside();
	double outside = ShoulderLamp_ConeOutside();

	if (length > 0 && !ShoulderLamp_ConeFromWords(start, (unsigned int)length, &inside, &outside))
	{
		SaySwitch("LAMPCONE TAKES INSIDE THEN OUTSIDE: INSIDE FROM 0.80 TO 0.995, OUTSIDE FROM 0.70 TO 0.99 AND 0.01 OR MORE BELOW INSIDE, LIKE 0.98 0.94");
		return;
	}

	ShoulderLamp_SetCone(inside, outside);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP CONE IS %.3f %.3f", ShoulderLamp_ConeInside(), ShoulderLamp_ConeOutside());
	SaySwitch(said);
}

// LampSpillCommand: the console's LAMPSPILL: the lamp's spill on the walls, 0 to 0.5. With no words it says what it is now; a number out of its range is refused, and says
// the range; in a game with anyone else in it, it stays as built.
void LampSpillCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPSPILL", &start, &length))
	{
		return;
	}

	double spill = ShoulderLamp_Spill();

	if (length > 0 && !ShoulderLamp_SpillFromWords(start, (unsigned int)length, &spill))
	{
		SaySwitch("LAMPSPILL TAKES A NUMBER FROM 0 TO 0.5, LIKE 0.12. 0 IS NO SPILL");
		return;
	}

	ShoulderLamp_SetSpill(spill);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP SPILL IS %.2f", ShoulderLamp_Spill());
	SaySwitch(said);
}

// LampShoulderCommand: the console's LAMPSHOULDER: where the painted cone starts, across and down. With no words it says what it is now; a number out of its range is refused, and says
// the range; in a game with anyone else in it, it stays as built.
void LampShoulderCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPSHOULDER", &start, &length))
	{
		return;
	}

	double across = ShoulderLamp_ShoulderAcross();
	double down = ShoulderLamp_ShoulderDown();

	if (length > 0 && !ShoulderLamp_ShoulderFromWords(start, (unsigned int)length, &across, &down))
	{
		SaySwitch("LAMPSHOULDER TAKES ACROSS THEN DOWN, EACH FROM -0.5 TO 1.5, LIKE 1 -0.1");
		return;
	}

	ShoulderLamp_SetShoulder(across, down);

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP SHOULDER IS %.2f %.2f", ShoulderLamp_ShoulderAcross(), ShoulderLamp_ShoulderDown());
	SaySwitch(said);
}

// LampSpotHalfDistanceCommand: the console's LAMPSPOTHALFDISTANCE: how the painted spot falls away, 0 for none or 1000 to 20000 mm. With no words it says what it is now; a number out of its range is refused, and says
// the range; in a game with anyone else in it, it stays as built.
void LampSpotHalfDistanceCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	if (!LampLookWords(words, "LAMPSPOTHALFDISTANCE", &start, &length))
	{
		return;
	}

	double millimetres = ShoulderLamp_SpotHalfDistance();

	if (length > 0 && !ShoulderLamp_SpotHalfDistanceFromWords(start, (unsigned int)length, &millimetres))
	{
		SaySwitch("LAMPSPOTHALFDISTANCE TAKES 0 FOR NO FALL, OR MILLIMETRES FROM 1000 TO 20000, LIKE 7000");
		return;
	}

	ShoulderLamp_SetSpotHalfDistance(millimetres);

	if (ShoulderLamp_SpotHalfDistance() == 0.0)
	{
		SaySwitch("LAMP SPOT HALF-DISTANCE IS 0: ITS LIGHT DOESN'T FALL AWAY");
		return;
	}

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "LAMP SPOT HALF-DISTANCE IS %.0f MM", ShoulderLamp_SpotHalfDistance());
	SaySwitch(said);
}

// ShadowAmbientCommand: the console's SHADOWAMBIENT: on, off or nothing to switch; asked for, and made at the end of the frame's shadows.
void ShadowAmbientCommand(char *words)
{
	if (!SwitchWords_ShadowAmbientAsk(words, &shadowAmbientAsked))
	{
		SaySwitch("SHADOWAMBIENT TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
	}
}

// WATERWIRE (added 2026-12-05 for the AvP port): AvPx's water as its triangles' lines (THE WATER'S WIRE IN THE GAME, above). ON or 1, OFF or 0, or nothing
// to switch it; any other words are refused and change nothing. For everyone: it only changes how this machine draws the water
void WaterWireCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (length == 0)
	{
		waterWireAll = !waterWireAll;
	}
	else if (SwitchWords_Are(start, length, "ON") || SwitchWords_Are(start, length, "1"))
	{
		waterWireAll = true;
	}
	else if (SwitchWords_Are(start, length, "OFF") || SwitchWords_Are(start, length, "0"))
	{
		waterWireAll = false;
	}
	else
	{
		SaySwitch("WATERWIRE TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	SaySwitch(waterWireAll ? "WATERWIRE ON: AVPX WATER DRAWN AS ITS TRIANGLES' LINES" : "WATERWIRE OFF: AVPX WATER DRAWN WHOLE");
}

// WATERWIND (added 2026-12-05 for the AvP port): the wind on AvPx's water on every surface with none of its own (THE WIND ON THE WATER, FOR NOW, above): the way it
// blows toward, 0 to 359 degrees (from +z toward +x), its strength, 0 to 100, and its sea's size, 0 to 1000 (left out, 0), like 90 50 or 90 50 200;
// OFF, or a strength of 0, for none on any surface, its own too; nothing to hear what it is. Any other words are refused and change nothing (Tao 3: typed words are hostile). For everyone: it only changes how this machine draws the water
void WaterWindCommand(char *words)
{
	char const *start = "";
	size_t length = 0;
	int direction = seaWindDirection, strength = seaWindStrength, size = seaWindSize;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (SwitchWords_Are(start, length, "OFF"))
	{
		strength = 0;
	}
	else if (length > 0 && !AvPxWaterCard::WindFromWords(start, length, &direction, &strength, &size))
	{
		SaySwitch("WATERWIND TAKES A DIRECTION FROM 0 TO 359, A STRENGTH FROM 0 TO 100 AND A SEA'S SIZE FROM 0 TO 1000, LIKE 90 50 200, OR OFF");
		return;
	}

	if (length > 0)
	{
		WaterWind_Set(direction, strength, size);
	}

	char said[80] = { 0 };

	if (seaWindStrength > 0)
	{
		_snprintf(said, sizeof(said) - 1, "WATERWIND: TOWARD %d DEGREES AT %d, SEA'S SIZE %d", seaWindDirection, seaWindStrength, seaWindSize);
	}
	else
	{
		_snprintf(said, sizeof(said) - 1, "WATERWIND OFF: STOCK'S TWO WAVES");
	}

	SaySwitch(said);
}

// IS THERE A SUN THIS FRAME? Only when one is up and the frame is the finished view lit per pixel. Never in Gouraud: that is the classic
// look, and it keeps no depth effects (the surface pictures can be there in Gouraud too, drawn for the shoulder lamp, so that they are
// there is not the test). A STAR SYSTEM'S OTHER BODIES (star_system.h; a proof, added 2026-12-08 for the AvP port) are drawn with the
// sun's pass, after the sun, so with a system on it is run on a night with no sun's light too, and then draws only them. The water's
// sun (SunForTheWater) still needs the sun's own numbers, which a night doesn't give, so by night the water is drawn as before.
// ONLY ON A FRAME THAT DREW A VIEW OF THE LEVEL (added 2026-12-14 for the AvP port; reported that day, after playing a level with a star
// system: "for some reason the load screen is not black anymore"): a frame with no view still opens the surface pictures, and with nothing
// drawn in them every pixel is as far as the sky, so the pass painted the whole press-any-key screen in the sky's colour
static bool SunIsDrawnThisFrame()
{
	return levelViewDrawnThisFrame && (SunLight_LightsNow() || SunLight_SkyBodiesUp()) && ToyShadowsMode == kToyViewFinal &&
		LightingNow != kLightingGouraud;
}

// THE SUN'S PASS (sun_light.h; added 2026-12-05 for the AvP port): after every other light, on a frame lit per pixel, from the frame's
// surface pictures (DrawSurfacePicturesForTheLamp draws them for it if no light did). It reads pictures on
// stages the game's own drawing uses, so everything is put back exactly as it was, because the game caches its render states.
static void DrawTheSun()
{
#ifdef USE_D3D9   // drawn with Direct3D 9 only, for now: with any other renderer this is not drawn yet
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (!SunIsDrawnThisFrame() || !device || !surfacePicturesAreFromThisFrame || !toyDepthTexture || !SurfacePictures_Normal() || !SurfacePictures_Colour())
	{
		return;
	}

	// the show of suns says each arc's name on the screen as it begins
	static const char *showSaid = 0;

	if (SunLight_ShowName() != showSaid)
	{
		showSaid = SunLight_ShowName();

		if (showSaid)
		{
			SaySwitch(showSaid);
		}
	}

	if (SUCCEEDED(savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings)))
	{
		SunLight_Draw(device, toyDepthTexture);
		savedCardSettings->Apply();
	}
#else   // any other renderer (added 2026-12-15 for the AvP port): the sun's light and shadow on the walls and the sky through the renderer's
	// whole-screen passes (sun_light.cpp SunLight_DrawThroughTheSeam, in SunLight_Draw's order; light_passes.cpp), with the card kept and put
	// back around it, as DrawLampGlintThroughTheSeam does. What that doesn't draw yet with this renderer, it says.
	if (!SunIsDrawnThisFrame() || !surfacePicturesAreFromThisFrame || !RenderSeam_TargetPicture(toySurfacePicturesGL, 1) ||
		!RenderSeam_TargetPicture(toySurfacePicturesGL, 2))
	{
		return;
	}

	// the show of suns says each arc's name on the screen as it begins, as above
	static const char *showSaid = 0;

	if (SunLight_ShowName() != showSaid)
	{
		showSaid = SunLight_ShowName();

		if (showSaid)
		{
			SaySwitch(showSaid);
		}
	}

	// the pictures are the screen's size, as Direct3D's light total is (pixel_lights.cpp)
	LightPassPictures pictures = {};

	pictures.depth = RenderSeam_TargetPicture(toySurfacePicturesGL, 0);
	pictures.normals = RenderSeam_TargetPicture(toySurfacePicturesGL, 1);
	pictures.colours = RenderSeam_TargetPicture(toySurfacePicturesGL, 2);
	pictures.width = (unsigned int)ScreenDescriptorBlock.SDB_Width;
	pictures.height = (unsigned int)ScreenDescriptorBlock.SDB_Height;

	if (RenderSeam_KeepTheCard())
	{
		SunLight_DrawThroughTheSeam(RenderSeam_ScreenPasses(), pictures);
		RenderSeam_PutBackTheCard();

		// said once a run, so a log shows the pass ran at all: a log without it, with a sun or a star system up and the lighting per pixel, is a
		// pass that never ran
		static bool saidDrawn = false;

		if (!saidDrawn)
		{
			LogString("sun: the sun's pass and the sky are drawn through the renderer's whole-screen passes (said once)");
			saidDrawn = true;
		}
	}
#endif   // USE_D3D9
}

// THE SUN AND THE BODIES BEHIND THE LEVEL EDITOR'S VIEWS (added 2026-12-14 for the AvP port; a fix, reported that day with a star system's level:
// from its front window "no suns or planets in sight ... only background sphere with nebula and star field"). The editor draws its screens with the
// classic lighting, where the sun's pass never runs (SunIsDrawnThisFrame), so the system's sun and bodies were missing from them. Here the same
// pass runs on those frames, reading a picture of what is drawn in place of the surface pictures: black with alpha 1 wherever the level wrote
// depth, 0 on the sky. Black takes no light from the sun, so the walls stay as the editor draws them, and only the sky gets the sun, the bodies
// and the sky's colour. Never in the game, which sets no editorSkyBehind (R_SetEditorSkyBehind)
static bool TheEditorsSkyIsDue()
{
	return editorSkyBehind && levelViewDrawnThisFrame && !editorLaterViewThisFrame && SunLight_SkyBodiesUp() && !SunIsDrawnThisFrame();
}

// DrawTheSkyBehindTheEditor: the sun's pass for the level editor's classic-lit views, when it is due (see above), reading what was
// drawn in place of the surface pictures.
static void DrawTheSkyBehindTheEditor()
{
#ifdef USE_D3D9   // Direct3D 9 here; any other renderer below, through the renderer's whole-screen passes
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (!TheEditorsSkyIsDue() || !device || !PixelLights_Ready(device) || !ToyMakeTargets(device))
	{
		return;
	}

	IDirect3DSurface9 *screen = 0;
	D3DVIEWPORT9 viewport;

	if (FAILED(device->GetViewport(&viewport)) || FAILED(device->GetRenderTarget(0, &screen)))
	{
		return;
	}

	if (!editorDrawnSurface)
	{
		D3DSURFACE_DESC size;

		if (FAILED(screen->GetDesc(&size))
		    || FAILED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &editorDrawnTexture, NULL))
		    || FAILED(editorDrawnTexture->GetSurfaceLevel(0, &editorDrawnSurface)))
		{
			ToyRelease(editorDrawnSurface);
			ToyRelease(editorDrawnTexture);
			screen->Release();
			return;
		}
	}

	if (SUCCEEDED(savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings)))
	{
		// how far each pixel is, for the sky's haze: 0 everywhere, so no air's haze is put on the walls
		device->SetRenderTarget(0, toyDepthSurface);
		device->SetViewport(&viewport);
		device->Clear(0, NULL, D3DCLEAR_TARGET, 0x00000000, 1.0f, 0);

		device->SetRenderTarget(0, editorDrawnSurface);
		device->SetViewport(&viewport);
		device->Clear(0, NULL, D3DCLEAR_TARGET, 0x00000000, 1.0f, 0);

		// one rectangle at the far end of the depth, kept only where something was drawn nearer (the far end is what the frame's clearing left)
		struct Corner
		{
			float x, y, z, rhw;
			D3DCOLOR colour;
		};
		float const left = (float)viewport.X - 0.5f, top = (float)viewport.Y - 0.5f;
		float const right = left + (float)viewport.Width, bottom = top + (float)viewport.Height;
		Corner const corners[4] = { { left, top, 1.0f, 1.0f, 0xFF000000 }, { right, top, 1.0f, 1.0f, 0xFF000000 },
		                            { left, bottom, 1.0f, 1.0f, 0xFF000000 }, { right, bottom, 1.0f, 1.0f, 0xFF000000 } };

		device->SetVertexShader(NULL);
		device->SetPixelShader(NULL);
		device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
		device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
		device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
		device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
		device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_ZFUNC, D3DCMP_GREATER);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Corner));

		device->SetRenderTarget(0, screen);
		device->SetViewport(&viewport);
		savedCardSettings->Apply();

		if (SUCCEEDED(savedCardSettings->Capture()))
		{
			PixelLights_SkyOnly(editorDrawnTexture);
			SunLight_Draw(device, toyDepthTexture);
			PixelLights_SkyOnly(0);
			savedCardSettings->Apply();
		}
	}

	screen->Release();
#else   // any other renderer (added 2026-12-20 for the AvP port): the same pass through the renderer's whole-screen passes (sun_light.cpp
	// SunLight_DrawThroughTheSeam), with the card kept and put back around it, as DrawTheSunLight does above. The two pictures are the ones
	// Direct3D's side makes here, made by the renderer (render_screen_passes.h RenderSeam_EditorDrawnPictures): the picture of what is drawn
	// is read as the colours and as the normals, as PixelLights_SkyOnly has the sun's side read it, and the distance is 0 everywhere.
	if (!TheEditorsSkyIsDue())
	{
		return;
	}

	unsigned int const width = (unsigned int)ScreenDescriptorBlock.SDB_Width;
	unsigned int const height = (unsigned int)ScreenDescriptorBlock.SDB_Height;
	void *distance = 0;
	void *const drawn = RenderSeam_EditorDrawnPictures(width, height, &distance);

	if (!drawn || !distance)
	{
		return;   // the renderer's log says why, once
	}

	LightPassPictures pictures = {};

	pictures.depth = distance;
	pictures.normals = drawn;
	pictures.colours = drawn;
	pictures.width = width;
	pictures.height = height;

	if (RenderSeam_KeepTheCard())
	{
		SunLight_DrawThroughTheSeam(RenderSeam_ScreenPasses(), pictures);
		RenderSeam_PutBackTheCard();

		// said once a run, as the sun's pass says it: a log without it, with a star system up in an editor's view, is a pass that never ran
		static bool saidDrawn = false;

		if (!saidDrawn)
		{
			LogString("editor's sky: the sun and the bodies are drawn behind the level editor's views through the renderer's whole-screen passes (said once)");
			saidDrawn = true;
		}
	}
#endif   // USE_D3D9
}

// SUN with a place, and SUNTIME, put the sun somewhere, and a running day or show of suns (SUNDAY, SUNSHOW) would move it away again at
// the next frame. So they stop it first: SunLight_RunDay with 0 seconds ends both, and leaves the star and the air as the day or show
// had them at that moment. That can be the show's next arc, put on by the stop itself, so a caller reads the sun (SunLight_Now) after
// the stop, never before it. Gives back the words that say so, for the end of the answer, or "" when nothing was running (added
// 2026-12-06 for the AvP port)
static char const *SunStopsTheRunningDay()
{
	if (!SunLight_DayIsRunning())
	{
		return "";
	}

	// the show runs on a day of its own, so a show is a running day too (SunLight_ShowRuns: from the moment it is set going, before its
	// first arc has a name)
	bool const show = SunLight_ShowRuns();

	// short, so the longest answer with it still fits SaySwitch's line of 99 letters (SUNTIME at night: 88)
	SunLight_RunDay(0.0f, 32, 0);
	return show ? " (SUNSHOW STOPPED)" : " (SUNDAY STOPPED)";
}

// SUN (added 2026-12-05 for the AvP port): the sun as typed; a level carries its own in AVPXSUNS. Where it stands, 0 to 359 degrees (the
// water wind's compass), how high, 1 to 90 degrees, and how strong, 0 to 300 percent, then its colour if wanted, like 135 50 100 or
// 135 50 100 150 180 255; ON for a human's sun as it was last; OFF for none; nothing to hear what it is. Any other words are refused and
// change nothing (Tao 3: typed words are hostile). For everyone: it only changes how this machine draws the level.
// A place typed while a day or the show of suns runs (SUNDAY, SUNSHOW) stops it first, so the sun stands where it was put and the words
// say so; a running day would move it away at once (changed 2026-12-06 for the AvP port). ON and OFF leave a running day running
void SunCommand(char *words)
{
	char const *start = "";
	size_t length = 0;
	SunSums::Sun sun = SunLight_Now();
	char const *stopped = "";

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (SwitchWords_Are(start, length, "OFF"))
	{
		sun.strength = 0;
	}
	else if (SwitchWords_Are(start, length, "ON"))
	{
		sun.strength = sun.strength ? sun.strength : SunSums::HumanSun().strength;
	}
	else if (length > 0 && !SunSums::SunFromWords(start, length, &sun))
	{
		SaySwitch("SUN TAKES WHERE IT STANDS 0-359, HOW HIGH 1-90, STRENGTH 0-300, THEN R G B IF WANTED; OR ON, OR OFF");
		return;
	}
	else if (length > 0)
	{
		// the stop can put on the show's next star (its colour, air and pulsar), so the sun is read again after it and the words are put on
		// it again. They were read once above, so they are read the same way now, and reading them changes nothing but sun
		stopped = SunStopsTheRunningDay();
		sun = SunLight_Now();
		(void)SunSums::SunFromWords(start, length, &sun);
	}

	SunLight_Set(sun);

	char said[160] = { 0 };

	if (sun.strength > 0)
	{
		_snprintf(said, sizeof(said) - 1, "SUN: AT %d DEGREES, %d HIGH, STRENGTH %d, COLOUR %d %d %d%s", sun.direction, sun.height, sun.strength, sun.red, sun.green, sun.blue, stopped);
	}
	else
	{
		_snprintf(said, sizeof(said) - 1, "SUN OFF%s", stopped);
	}

	SaySwitch(said);
}

// SUNTIME (added 2026-12-05 for the AvP port): the sun set the way a person thinks of it, by the time of day and where on the planet the
// level is: the hour (or hour:minutes) and the latitude (an S after it for south), like 15 32 or 7:30 32S, on a planet that stands
// upright to its sun (sun_light.h, THE SUN BY THE CLOCK). The sun keeps its strength and colour, and gets a human's sun's strength if it
// had none. A time when the sun is under the horizon is night: the sun goes off, and the words say how far under it is. Any other words
// are refused and change nothing. For everyone: it only changes how this machine draws the level.
// A time typed while a day or the show of suns runs stops it first, so the sun stays at that time and the words say so (changed
// 2026-12-06 for the AvP port: the running day moved it away at once)
void SunTimeCommand(char *words)
{
	char const *start = "";
	size_t length = 0;
	int minutes = 0, latitude = 0, direction = 0, height = 0;
	char said[160] = { 0 };

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (!SunSums::ClockFromWords(start, length, &minutes, &latitude))
	{
		SaySwitch("SUNTIME TAKES THE HOUR (OR HOUR:MINUTES) AND THE LATITUDE 0-90 (S AFTER IT FOR SOUTH), LIKE 15 32 OR 7:30 32S");
		return;
	}

	SunSums::SunByTheClock(minutes, latitude, &direction, &height);

	char const *const stopped = SunStopsTheRunningDay();
	SunSums::Sun sun = SunLight_Now();

	if (height < SunSums::kLowestHeight)
	{
		sun.strength = 0;
		SunLight_Set(sun);
		_snprintf(said, sizeof(said) - 1, "SUNTIME %d:%02d: NIGHT, THE SUN IS %d DEGREES UNDER THE HORIZON. SUN OFF%s", minutes / 60, minutes % 60, -height, stopped);
		SaySwitch(said);
		return;
	}

	sun.direction = direction;
	sun.height = (height > SunSums::kHighestHeight) ? SunSums::kHighestHeight : height;
	sun.strength = sun.strength ? sun.strength : SunSums::HumanSun().strength;
	SunLight_Set(sun);

	_snprintf(said, sizeof(said) - 1, "SUNTIME %d:%02d AT LATITUDE %d%s: THE SUN AT %d DEGREES, %d HIGH%s", minutes / 60, minutes % 60,
		latitude < 0 ? -latitude : latitude, latitude < 0 ? "S" : "N", sun.direction, sun.height, stopped);
	SaySwitch(said);
}

// AIR (added 2026-12-05 for the AvP port): the air of the world, which colours its sky, its sun and its sunset: AIR EARTH, AIR DUST,
// AIR ICE or AIR METHANE; a shielded world's, each named for what its shield carries: AIR SODIUM, POTASSIUM, BARIUM, LITHIUM, PLANETARY
// SHIELD (since 2026-12-14; its old name PULSAR still picks it: sun_light.h, THE PLANETARY SHIELD'S NAMES) or COPPER, and since
// 2026-12-06 STRONTIUM, CAESIUM, INDIUM or CALCIUM, and from later that day the compounds, like AIR CE-YAG or AIR
// C60-FULLERENE (sun_light.h, THE LATTICE); or a world that breathes another gas: AIR HELIUM, NEON or ARGON (sun_light.h, THE AIR OF A
// WORLD). A name is taken whole, hyphens and digits too, in capitals or not. Any other word is refused and changes nothing, and the
// answer names them all, in five lines, as an answer keeps 99 letters and the screen shows the lines one under another. For everyone:
// it only changes how this machine draws the level
void AirCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		char const *const name = SunSums::AirOf(which).name;
		char const *const oldName = SunSums::AirOldName(which);
		bool const byName = strlen(name) == length && _strnicmp(name, start, length) == 0;
		bool const byOldName = strlen(oldName) == length && _strnicmp(oldName, start, length) == 0;

		if (byName || byOldName)
		{
			char said[60] = { 0 };

			SunLight_SetAir(which);
			_snprintf(said, sizeof(said) - 1, "AIR: %s", name);
			SaySwitch(said);
			return;
		}
	}

	SaySwitch("AIR TAKES EARTH, DUST, ICE, METHANE, HELIUM, NEON OR ARGON; OR A SHIELD, BY ITS CARGO:");
	SaySwitch("SODIUM, POTASSIUM, BARIUM, LITHIUM, PLANETARY SHIELD, COPPER, STRONTIUM, CAESIUM,");
	SaySwitch("INDIUM, CALCIUM, CE-YAG, SRAL-EU, RUBY, CDSE-QDOT, HAN-PURPLE, CHLOROPHYLL,");
	SaySwitch("C60-FULLERENE, TIO2-ZNO, LN-MOF, ZNS-PHOSPHOR, CSI-HFO2, INGAN-ITO, O-AIRGLOW,");
	SaySwitch("N2-AURORA, H-ALPHA, C2-SWAN, ALO-TRAIL, S2-FLAME, BORATE OR K-ALUM-CR");
}

// PULSAR (added 2026-12-05 for the AvP port): the sun is a pulsar that turns this many times a minute, 1 to 120, and its light flashes
// once a turn: PULSAR 20. It also gives the world the planetary shield for its air (AIR PLANETARY SHIELD), and a sun if there was none.
// PULSAR OFF stops the flashing and leaves the air as it is. Any other words are refused and change nothing. For everyone: it only
// changes how this machine draws the level
void PulsarCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (length == 3 && _strnicmp(start, "OFF", 3) == 0)
	{
		SunLight_SetPulsar(0);
		SaySwitch("PULSAR OFF: THE STAR NO LONGER FLASHES");
		return;
	}

	// one whole number, 1 to 120, and nothing else: 0 for anything else (sun_light.h, THE PULSAR'S WORDS; since 2026-12-06 for the AvP
	// port, when 100 to 120 were refused here)
	int const turns = SunSums::PulsarTurnsFromWords(start, length);

	if (turns < 1 || turns > SunSums::kMostPulsarTurns)
	{
		SaySwitch("PULSAR TAKES HOW MANY TIMES A MINUTE THE STAR TURNS, 1 TO 120, LIKE 20; OR OFF");
		return;
	}

	if (!SunLight_IsOn())
	{
		SunLight_Set(SunSums::HumanSun());
	}

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		if (strcmp(SunSums::AirOf(which).name, SunSums::kShieldAir) == 0)
		{
			SunLight_SetAir(which);
		}
	}

	SunLight_SetPulsar(turns);

	char said[80] = { 0 };

	_snprintf(said, sizeof(said) - 1, "PULSAR: THE STAR TURNS %d TIMES A MINUTE, UNDER ITS BLUE SHIELD", turns);
	SaySwitch(said);
}

// BLACKHOLE (added 2026-12-06 for the AvP port): the star is a black hole with its ring of gas (sun_light.h, A BLACK HOLE FOR A SUN),
// whatever colour it was given, and a sun if there was none; it stops a pulsar's flashing. BLACKHOLE OFF makes it a star again. Any
// other words are refused and change nothing. For everyone: it only changes how this machine draws the level
void BlackHoleCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (length == 3 && _strnicmp(start, "OFF", 3) == 0)
	{
		SunLight_SetHole(false);
		SaySwitch("BLACKHOLE OFF: THE STAR IS A STAR AGAIN");
		return;
	}

	if (length > 0)
	{
		SaySwitch("BLACKHOLE TAKES NO NUMBER: BLACKHOLE, OR BLACKHOLE OFF");
		return;
	}

	if (!SunLight_IsOn())
	{
		SunLight_Set(SunSums::HumanSun());
	}

	SunLight_SetHole(true);
	SaySwitch("BLACKHOLE: THE STAR IS A BLACK HOLE WITH ITS RING OF GAS");
}

// LATTICE (added 2026-12-06 for the AvP port): how thick a shielded world's lattice is, in hundredths, 0 to 300 (sun_light.h, HOW THICK
// A LATTICE IS): LATTICE 100 puts the world 3.16 times closer to its star, LATTICE 200 ten times. LATTICE OFF: none asked for, so the
// lattice is as thick as its cargo can bear (a compound's, sun_light.h, WHAT A CARGO DOES BESIDES ITS COLOUR), or with no cargo as
// thick as its star needs, 200 for a star that is only a point in a bare sky (the hot ones, a pulsar) and 100 for the rest
// (sun_light.cpp, ThicknessNow). LATTICE MIRROR: the mirror kind, a white overcast with no disc; LATTICE MIRROR OFF ends it.
// Only a lattice's air shows any of it (AIR SODIUM and the other shielded worlds), so the answers to a thickness and to MIRROR say so:
// under any other air the screen doesn't change. Any other words are refused and change nothing (view_switches.h,
// SwitchWords_LatticeAsk). For everyone: it only changes how this machine draws the level
void LatticeCommand(char *words)
{
	int number = 0;
	int const asked = SwitchWords_LatticeAsk(words ? words : "", &number);

	if (asked == kLatticeMirror)
	{
		SunLight_SetLatticeMirror(number == 1);
		SaySwitch((number == 1) ? "LATTICE MIRROR: A WHITE OVERCAST WITH NO DISC, UNDER A SHIELDED AIR"
			: "LATTICE MIRROR OFF: THE STAR'S DISC SHOWS AGAIN");
		return;
	}

	if (asked != kLatticeThickness)
	{
		SaySwitch("LATTICE TAKES HOW THICK IT IS IN HUNDREDTHS, 0 TO 300, LIKE 100; OR OFF; OR MIRROR, OR MIRROR OFF");
		return;
	}

	if (number < 0)
	{
		SunLight_SetLattice(-1);
		SaySwitch("LATTICE OFF: AS ITS CARGO BEARS, OR 200 FOR A POINT STAR, 100 FOR THE REST");
		return;
	}

	// how many times closer, in tenths and written with whole numbers only, as the star's label writes it, so the machine's own way of
	// writing a decimal does not come into it
	int const closerTenths = (int)(SunSums::CloserUnderThickness((float)number / 100.0f) * 10.0f + 0.5f);
	char said[80] = { 0 };

	SunLight_SetLattice(number);
	_snprintf(said, sizeof(said) - 1, "LATTICE %d: THE WORLD %d.%d TIMES CLOSER TO ITS STAR, UNDER A SHIELDED AIR", number,
		closerTenths / 10, closerTenths % 10);
	SaySwitch(said);
}

// DOTS (added 2026-12-06 for the AvP port): how big the CDSE-QDOT lattice's dots are, 0 to 100 (sun_light.h, DOTS THAT TUNE A SKY):
// DOTS 0 gives the smallest dots and a blue sky, about 480 nanometres, DOTS 100 the largest and a red one, about 640. DOTS OFF: none
// asked for, so the lattice keeps its own colours. Only the CDSE-QDOT lattice's air shows any of it. Any other words are refused and
// change nothing (view_switches.h, SwitchWords_DotsAsk). For everyone: it only changes how this machine draws the level
void DotsCommand(char *words)
{
	int number = 0;

	if (!SwitchWords_DotsAsk(words ? words : "", &number))
	{
		SaySwitch("DOTS TAKES HOW BIG THE DOTS ARE, 0 (BLUE) TO 100 (RED), LIKE 50; OR OFF");
		return;
	}

	SunLight_SetDots(number);

	if (number < 0)
	{
		SaySwitch("DOTS OFF: THE CDSE-QDOT LATTICE KEEPS ITS OWN COLOURS");
		return;
	}

	char said[80] = { 0 };

	_snprintf(said, sizeof(said) - 1, "DOTS %d: ABOUT %d NANOMETRES; ONLY A CDSE-QDOT LATTICE SHOWS THEM", number,
		(int)(SunSums::DotsWavelength(number) + 0.5f));
	SaySwitch(said);
}

// SUNSHOW (added 2026-12-06 for the AvP port): the show of suns. SUNSHOW 24 shows one arc from dawn to dusk under each kind of star and
// then each air, 14 seconds an arc (what a 24 second day gives), over and over, and names each on the screen. The number is the
// seconds a whole day would last, 10 to 600. SUNSHOW OFF stops it where it is. Any other words are refused and change nothing. For
// everyone: it only changes how this machine draws the level
void SunShowCommand(char *words)
{
	char const *start = "";
	size_t length = 0;
	int seconds = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (length == 3 && _strnicmp(start, "OFF", 3) == 0)
	{
		SunLight_RunShow(0.0f);
		SaySwitch("SUNSHOW OFF: THE SUN STAYS AS IT IS");
		return;
	}

	// one whole number of one to three digits and nothing else
	for (size_t at = 0; at < length; at++)
	{
		if (length > 3 || start[at] < '0' || start[at] > '9')
		{
			seconds = 0;
			break;
		}

		seconds = seconds * 10 + (start[at] - '0');
	}

	if (seconds < 10 || seconds > 600)
	{
		SaySwitch("SUNSHOW TAKES THE SECONDS A WHOLE DAY WOULD LAST, 10 TO 600, LIKE 24; OR OFF");
		return;
	}

	SunLight_RunShow((float)seconds);
	SaySwitch("SUNSHOW: EVERY STAR, THEN EVERY AIR, DAWN TO DUSK");
}

// SUNDAY (added 2026-12-05 for the AvP port): a day that runs by itself. SUNDAY 60 takes the sun round a whole day in 60 seconds, from
// 5 in the morning, at latitude 32; SUNDAY 60 10 does it at latitude 10; SUNDAY OFF stops the sun where it is. The seconds are 10 to
// 86400 and the latitude 0 to 90. A sun that was off comes up as a human's sun. Sunrise, sunset, dusk and night follow by themselves
// (sun_light.h, SUNSET INTO NIGHT). Any other words are refused and change nothing. For everyone: it only changes how this machine
// draws the level
void SunDayCommand(char *words)
{
	char const *start = "";
	size_t length = 0;
	long numbers[2] = { 0, 32 };
	int found = 0;
	size_t at = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (length == 3 && (start[0] == 'O' || start[0] == 'o') && (start[1] == 'F' || start[1] == 'f') && (start[2] == 'F' || start[2] == 'f'))
	{
		SunLight_RunDay(0.0f, 32, 0);
		SaySwitch("SUNDAY OFF: THE SUN STAYS WHERE IT IS");
		return;
	}

	// one or two whole numbers of at most five digits, with spaces between them and nothing else
	while (at < length && found < 2)
	{
		int digits = 0;
		long number = 0;

		while (at < length && start[at] >= '0' && start[at] <= '9' && digits < 6)
		{
			number = number * 10 + (start[at] - '0');
			digits++;
			at++;
		}

		if (!digits || digits > 5 || (at < length && start[at] != ' '))
		{
			found = 0;
			break;
		}

		numbers[found++] = number;

		while (at < length && start[at] == ' ')
		{
			at++;
		}
	}

	if (!found || at != length || numbers[0] < 10 || numbers[0] > 86400 || numbers[1] > 90)
	{
		SaySwitch("SUNDAY TAKES THE SECONDS A DAY LASTS, 10 TO 86400, THEN THE LATITUDE 0-90 IF WANTED, LIKE 60 OR 60 32; OR OFF");
		return;
	}

	if (!SunLight_IsOn())
	{
		SunLight_Set(SunSums::HumanSun());
	}

	SunLight_RunDay((float)numbers[0], (int)numbers[1], 5 * 60);

	char said[100] = { 0 };

	_snprintf(said, sizeof(said) - 1, "SUNDAY: A DAY EVERY %ld SECONDS AT LATITUDE %ld, FROM 5 IN THE MORNING", numbers[0], numbers[1]);
	SaySwitch(said);
}

// SKY (added 2026-12-05 for the AvP port): the colour behind the sky, as red, green and blue from 0 to 255, like 135 190 235; LEVEL for
// what the level has (black, or while a sun is up the sky that sun gives: its colour and its height decide). Any other words are refused
// and change nothing
void SkyCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (SwitchWords_Are(start, length, "LEVEL"))
	{
		skyColourAsked[0] = -1;
	}
	else if (length > 0 && !SunSums::ColourFromWords(start, length, skyColourAsked))
	{
		SaySwitch("SKY TAKES A COLOUR AS RED GREEN BLUE, 0-255 EACH, LIKE 135 190 235, OR LEVEL");
		return;
	}

	char said[80] = { 0 };

	if (skyColourAsked[0] >= 0)
	{
		_snprintf(said, sizeof(said) - 1, "SKY: COLOUR %d %d %d", skyColourAsked[0], skyColourAsked[1], skyColourAsked[2]);
	}
	else
	{
		_snprintf(said, sizeof(said) - 1, "SKY: AS THE LEVEL HAS IT, OR WHAT THE SUN MAKES OF IT");
	}

	SaySwitch(said);
}

// SKYCLOUDS and SKYSTARS (added 2026-12-05 for the AvP port): each part of the sky ON or OFF, or LEVEL for what the level has
static void SkyPartCommand(char *words, int *asked, char const *name)
{
	char const *start = "";
	size_t length = 0;
	char said[80] = { 0 };

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (SwitchWords_Are(start, length, "ON") || SwitchWords_Are(start, length, "1"))
	{
		*asked = 1;
	}
	else if (SwitchWords_Are(start, length, "OFF") || SwitchWords_Are(start, length, "0"))
	{
		*asked = 0;
	}
	else if (SwitchWords_Are(start, length, "LEVEL"))
	{
		*asked = -1;
	}
	else if (length > 0)
	{
		_snprintf(said, sizeof(said) - 1, "%s TAKES ON, OFF OR LEVEL", name);
		SaySwitch(said);
		return;
	}

	_snprintf(said, sizeof(said) - 1, "%s: %s", name, *asked < 0 ? "AS THE LEVEL HAS IT" : *asked ? "ON" : "OFF");
	SaySwitch(said);
}

// SkyCloudsCommand: the console's SKYCLOUDS: on, off, or as the level has it.
void SkyCloudsCommand(char *words)
{
	SkyPartCommand(words, &skyCloudsAsked, "SKYCLOUDS");
}

// SkyStarsCommand: the console's SKYSTARS, the same for the stars.
void SkyStarsCommand(char *words)
{
	SkyPartCommand(words, &skyStarsAsked, "SKYSTARS");
}

// The launch word -renderwaterwind=<direction>,<strength>,<size>, like -renderwaterwind=90,50,200 (winmain.cpp; added 2026-12-05 for the AvP port):
// the wind from the start with its sea's size too, for a run's pictures of a bigger sea. value is what follows the '=', length letters of it, up to
// the word's end. It takes exactly three numbers with one comma between each two, in WATERWIND's ranges (avpx_water_card.h WindFromLaunchWord);
// anything else is refused, said in the log, and leaves the wind as it was (Tao 3: a launch word is hostile)
void WaterWind_SetFromLaunch(char const *value, size_t length)
{
	int direction = 0, strength = 0, size = 0;

	if (AvPxWaterCard::WindFromLaunchWord(value, length, &direction, &strength, &size))
	{
		WaterWind_Set(direction, strength, size);
	}
	else
	{
		LogString("AvPx water: -renderwaterwind= takes a direction from 0 to 359, a strength from 0 to 100 and a sea's size from 0 to 1000, like "
		          "-renderwaterwind=90,50,200, so the wind is left as it was");
	}
}

// The menu asks the same way the commands do. See view_settings.cpp.
void ViewSwitches_AskLighting(int choice)
{
	lightingAsked = choice;
}

// ViewSwitches_AskShadows: asks for the shadows on or off, made at the end of the frame's shadows.
void ViewSwitches_AskShadows(int on)
{
	shadowsAsked = on;
}

// ReliefHeightFlipped: RELIEFFLIP: the depth map's black and white swapped.
bool ReliefHeightFlipped = false;
// ReliefTiltFlipped: TILTFLIP: bumps and dents swapped in the normal map.
bool ReliefTiltFlipped = false;
// ReliefDepthNow: RELIEFDEPTH: how deep the depth map's deepest part is, as a part of a picture's width.
float ReliefDepthNow = kReliefDepthAtStart;

// In a network game a flip would show a player nothing they shouldn't see, but these are developers' tools, and the same rule keeps them all simple. See view_switches.h.
static bool ReliefToolsCanAct(char const *name)
{
	if (DevMode && Net_NobodyElseCanBeHere())
	{
		return true;
	}

	Con_PrintError(std::string(name) + " NEEDS -DEV, AND ISN'T THERE IN A NETWORK GAME");
	return false;
}

// ReliefFlipCommand: the console's RELIEFFLIP, with -dev and nobody else in the game: swaps the depth map's black and white.
void ReliefFlipCommand()
{
	if (ReliefToolsCanAct("RELIEFFLIP"))
	{
		ReliefHeightFlipped = !ReliefHeightFlipped;
		SaySwitch(ReliefHeightFlipped ? "RELIEF: BLACK IS THE POLYGON, WHITE IS DEEP" : "RELIEF: WHITE IS THE POLYGON, BLACK IS DEEP");
	}
}

// TiltFlipCommand: the console's TILTFLIP, the same rule: swaps the normal map's bumps and dents.
void TiltFlipCommand()
{
	if (ReliefToolsCanAct("TILTFLIP"))
	{
		ReliefTiltFlipped = !ReliefTiltFlipped;
		SaySwitch(ReliefTiltFlipped ? "NORMAL MAPS: TILT FLIPPED, BUMPS ARE DENTS" : "NORMAL MAPS: TILT AS IT IS IN THE FILE");
	}
}

// SHADOWEVENGAP: see shadow_gap.h. The same words as SHADOWAMBIENT, and a developers' word like these others. Prisms made for one frame use the new way from the next frame, and that's all of them by
// default. With -keptprismson, the store is emptied, or the prisms in it would stay the old way until it filled up.
void ShadowEvenGapCommand(char *words)
{
	if (!ReliefToolsCanAct("SHADOWEVENGAP"))
	{
		return;
	}

	// It only notes what it was asked for, as the other switches do: see view_switches.h. A frame's prisms are read while it's drawn, so the store can't be emptied at just any moment.
	if (!SwitchWords_ShadowAmbientAsk(words, &shadowEvenGapAsked))
	{
		SaySwitch("SHADOWEVENGAP TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
	}
}

// ReliefDepthCommand: the console's RELIEFDEPTH, the same rule: with a number in its range sets the depth, with none says it.
void ReliefDepthCommand(char *words)
{
	if (ReliefToolsCanAct("RELIEFDEPTH"))
	{
		// With no number, it just says what the depth is now.
		if (words && *words)
		{
			ReliefDepthNow = ReliefDepth_Clamped((float)atof(words));
		}

		static char message[40];
		_snprintf(message, sizeof(message) - 1, "RELIEF DEPTH %.3f", ReliefDepthNow);
		message[sizeof(message) - 1] = 0;
		SaySwitch(message);
	}
}

// PIXELGLOW, PIXELCURVE and PIXELLEVEL: how a lamp's light looks per pixel, for this run of the game. See pixel_look.h. On its own, each says what it is now.
static void PixelLookCommand(PixelLookNumber which, char const *name, char const *refused, char *words)
{
	if (!ReliefToolsCanAct(name))
	{
		return;
	}

	char const *start = "";
	size_t length = 0;

	if (words)
	{
		SwitchWords_Trim(words, &start, &length);
	}

	if (length > 0 && !PixelLook_FromWords(which, start, (unsigned int)length))
	{
		SaySwitch(refused);
		return;
	}

	char said[60] = { 0 };

	_snprintf(said, sizeof(said) - 1, "%s IS %.2f", name, PixelLook_Now(which));
	SaySwitch(said);
}

// PixelGlowCommand: the console's PIXELGLOW, 0 to 1 (PixelLookCommand says how).
void PixelGlowCommand(char *words)
{
	PixelLookCommand(kPixelLookGlow, "PIXELGLOW", "PIXELGLOW TAKES A NUMBER FROM 0 TO 1, LIKE 0.25", words);
}

// PixelCurveCommand: the console's PIXELCURVE, 0.25 to 4.
void PixelCurveCommand(char *words)
{
	PixelLookCommand(kPixelLookCurve, "PIXELCURVE", "PIXELCURVE TAKES A NUMBER FROM 0.25 TO 4, LIKE 1", words);
}

// PixelLevelCommand: the console's PIXELLEVEL, 0 to 2.
void PixelLevelCommand(char *words)
{
	PixelLookCommand(kPixelLookLevel, "PIXELLEVEL", "PIXELLEVEL TAKES A NUMBER FROM 0 TO 2, LIKE 1", words);
}

extern int DrawFullBright;   // kshape.cpp: every corner at full light

// Does the main draw go through the heights? Only in the real picture with Relief map chosen, and not when something moves corners or flips the view in a way the lists of normals and
// tangents don't know about. Then it draws the way it always has. The fixed buffer has already said no in this mode: see StaticScene_ViewAllows and ChooseStaticRoute.
static bool MainDrawUsesHeights()
{
	mainDrawUsedHeights = LightingNow == kLightingRelief && ToyShadowsMode == kToyViewFinal && d3d.reliefMainEffect != kNullEffectID && SurfacePictures_ReliefCanRun()
		&& CurrentVisionMode == VISION_MODE_NORMAL && !MirroringActive && !DrawFullBright && !WireFrameMode
		&& !MIRROR_CHEATMODE && !TRIPTASTIC_CHEATMODE && !UNDERWATER_CHEATMODE && !DISCOINFERNO_CHEATMODE && !MOTIONBLUR_CHEATMODE;

	return mainDrawUsedHeights;
}

// ViewSwitches_MainDrawWentThroughHeights: whether the last main draw went through the height pictures, for the tag.
bool ViewSwitches_MainDrawWentThroughHeights()
{
	return mainDrawUsedHeights;
}

// The solid polygons, by the shader that marches through their height pictures. The normals and tangents are attached for this one draw, and taken off again straight after, so every other
// draw sees the game's list of corners as it always has.
static void DrawSolidsWithHeights()
{
#ifdef USE_D3D9
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	d3d.effectSystem->SetActive(d3d.reliefMainEffect);

	// These go straight into the shaders' registers, for the same reason as the surface pictures: see SurfacePictures_Draw. A matrix is read down its columns there.
	D3DXMATRIX projectionDown;
	D3DXMatrixTranspose(&projectionDown, &d3d.matProjection);
	device->SetVertexShaderConstantF(0, (const float *)&projectionDown, 4);

	float worldAxes[9];
	ToyShadows_WorldAxes(worldAxes);
	SurfacePictures_SetReliefConstants(device, worldAxes, true);

	ChangeFilteringMode(2, FILTERING_BILINEAR_ON);
	device->SetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

	SurfaceNormals_UseList();
	SurfaceNormals_UseTangents();

	mainList->Draw(RenderList::kSolid, d3d.surfaceReliefDecl);

	SurfaceNormals_StopUsingTangents();
	SurfaceNormals_StopUsingList();

	device->SetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
#else   // any other renderer: the same, the shaders' numbers set in its registers (render_gl_passes.h) and the depth map read smoothly (the walk reads it many times)
	d3d.effectSystem->SetActive(d3d.reliefMainEffect);

	// A matrix is read down its columns there, and set by registers for the same reason as the surface pictures': see SurfacePictures_Draw
	R_MATRIX projectionDown;
	R_MatrixTranspose(&projectionDown, &d3d.matProjection);
	RenderGL_SetVertexRegisters(0, reinterpret_cast<const float *>(&projectionDown), 4);

	float worldAxes[9];
	ToyShadows_WorldAxes(worldAxes);
	SurfacePictures_SetReliefConstants(NULL, worldAxes, true);

	R_StraightSetFiltering(2, FILTERING_BILINEAR_ON);
	RenderGL_SetStageReadsSmallerCopies(2, true);   // as Direct3D 9 sets the depth map's MIPFILTER above

	SurfaceNormals_UseList();
	SurfaceNormals_UseTangents();

	mainList->Draw(RenderList::kSolid, d3d.surfaceReliefDecl);

	SurfaceNormals_StopUsingTangents();
	SurfaceNormals_StopUsingList();
	RenderGL_SetStageReadsSmallerCopies(2, false);
#endif   // USE_D3D9
}

// ViewSwitches_SomethingAsked: whether SHADOWS or LIGHTING was asked for and not yet made.
bool ViewSwitches_SomethingAsked()
{
	return shadowsAsked != kAskedNothing || lightingAsked != kAskedNothing;
}

// Asking makes the pictures if they aren't there yet, so only a change of mind asks, and a player who stays on Gouraud never does.
void ViewSwitches_WhatsThere(bool *mapsThere, bool *perPixelThere, bool *marchThere)
{
	*perPixelThere = PerPixelLightsCanRun();
	*mapsThere = SurfacePictures_ReliefCouldRun();
	*marchThere = d3d.reliefMainEffect != kNullEffectID;
}

// What the menu shows: what's really being drawn. In the main menus no level has loaded any maps yet, so what counts is whether they could be drawn. Gouraud never asks, so a
// player who stays there never has the pictures made for them.
int ViewSwitches_DrawnForTheMenu()
{
	if (LightingNow == kLightingGouraud)
	{
		return kLightingGouraud;
	}

	bool mapsThere = false;
	bool perPixelThere = false;
	bool marchThere = false;

	ViewSwitches_WhatsThere(&mapsThere, &perPixelThere, &marchThere);

	return Lighting_Drawn(LightingNow, mapsThere, perPixelThere, marchThere);
}

// ViewSwitches_ShadowsCanBeOn: whether the depth buffer has stencil bits, without which there are no shadows.
bool ViewSwitches_ShadowsCanBeOn()
{
	return ToyDepthBufferHasStencil();
}

// THE VIEW KEYS WALK THEIR ROUNDS (view_switches.h THE VIEW KEYS' ROUNDS has the places, the two rounds' orders and what each place holds). The round's numbers
// for the shadow pass's views are that pass's own, held here:
static_assert(kToyViewOff == 0 && kToyViewFinal == 1 && kToyViewEdges == 2 && kToyViewPolygons == 3 && kViewRedVolumes == 4 && kToyViewMask == 5 && kViewNormals == 6 && kToyViewCount == 7,
	"view_switches.h ViewPlace_View and ViewPlace_Of name the shadow pass's views by these numbers");

// With Shift held a view key walks its round the other way. Either Shift; the game goes on reading it as it does
static bool ViewKeyGoesBack()
{
	extern unsigned char KeyboardInput[];

	return KeyboardInput[KEY_LEFTSHIFT] != 0 || KeyboardInput[KEY_RIGHTSHIFT] != 0;
}

static int View_PlaceNow()
{
	return ViewPlace_Of(ToyShadowsMode, NormalLinesOn != 0, SnowPassesViewOn);
}

// From the place the view is on to another: what the first holds and the second does not is put back as the view found it, then what the second holds and the
// first did not is set up, keeping what it finds. The same for every move, on or back, by either key, so no way round the places can leave a switch behind
static void View_GoToPlace(int to)
{
	unsigned const had = ViewPlace_Holds(View_PlaceNow()), has = ViewPlace_Holds(to);
	unsigned const leaves = had & ~has, takes = has & ~had;

	if (leaves & kViewHoldsCardView)
	{
		AvPxCardView_Mode() = CardViewAtStart;   // the card's view as the view found it
	}

	if (leaves & kViewHoldsColourTest)
	{
		AvPxSnowAlphaTest_On() = SnowAlphaTestAtStart;   // the colour test as the run started it (it is read at the next frame's snow, never in the middle of one: the key is taken before the frame's drawing)
		AvPxSnowAlphaTest_Seconds() = SnowAlphaSecondsAtStart;
	}

	if (leaves & kViewHoldsTint)
	{
		AvPxSnowTint_On() = false;
	}

	if (leaves & kViewHoldsCut)
	{
		AvPxSnowCover_Cut() = SnowCoverAtStart;
	}

	if (takes & kViewHoldsTint)
	{
		AvPxSnowTint_On() = true;
	}

	if (takes & kViewHoldsColourTest)
	{
		SnowAlphaTestAtStart = AvPxSnowAlphaTest_On();
		SnowAlphaSecondsAtStart = AvPxSnowAlphaTest_Seconds();
		AvPxSnowAlphaTest_On() = true;
		AvPxSnowAlphaTest_Seconds() = 0;   // on until the view moves on: the launch timer (-rendersnowalphatest=N) is for the launch, and would switch it off again at once
	}

	if (takes & kViewHoldsCardView)
	{
		CardViewAtStart = AvPxCardView_Mode();   // kept once, on coming to the card's view from a place without it: not again between its two places
	}

	if (has & kViewHoldsCardView)
	{
		AvPxCardView_Mode() = to == kViewPlaceWaterChevrons ? kAvPxCardViewChevrons : (to == kViewPlaceWaterOnPicture ? kAvPxCardViewOnPicture : kAvPxCardViewMotion);
	}

	if (takes & kViewHoldsCut)
	{
		SnowCoverAtStart = AvPxSnowCover_Cut();
		AvPxSnowCover_Cut() = true;
	}

	SnowPassesViewOn = ViewPlace_SnowNumber(to);
	NormalLinesOn = (has & kViewHoldsLines) ? 1 : 0;
	ToyShadowsMode = ViewPlace_View(to);
}

// The place's name on the screen and in the log, and for the snow's and the water's places a line saying what is seen
static void View_SayThePlace()
{
	static char message[40];
	int const place = View_PlaceNow();

	_snprintf(message, sizeof(message) - 1, "VIEW: %s", NormalLinesOn ? kNormalLinesName : kToyViewNames[ToyShadowsMode]);

	if (place == kViewPlaceSnowPasses)
	{
		_snprintf(message, sizeof(message) - 1, "VIEW: WATER/SNOW PASSES");
		LogString("snow tint: on (the view key): the ground's snow blue (on a steep floor orange, in a footprint yellow), the cornices red, the side snow green, "
			"the flood cyan");
	}
	else if (place == kViewPlaceSnowAlphaTest)
	{
		_snprintf(message, sizeof(message) - 1, "VIEW: WATER/SNOW ALPHA TEST");
		LogString("snow alpha test: on (the view key): the level red by its distance, every snow pass blue with its own alpha (magenta where it is see-through), nothing after the snow (fog, flakes, drips, particles, gun, HUD); leaving the place puts it back as the run started");
	}
	else if (place == kViewPlaceWaterMotion)
	{
		_snprintf(message, sizeof(message) - 1, "VIEW: WATER MOTION");
		LogString("water motion: on (the view key): the colour test view with the water as its motion map: still water grey, running water a hue for the way it runs seen from above (red toward +x, a quarter turn on toward +z) and a brightness for its speed; leaving the water's places puts the card's view back");
	}
	else if (place == kViewPlaceWaterChevrons)
	{
		_snprintf(message, sizeof(message) - 1, "VIEW: WATER MOTION CHEVRONS");
		LogString("water motion chevrons: on (the view key): the water's motion map with a chevron in each cell whose water runs, pointing the way it runs, larger the faster; leaving the water's places puts the card's view back");
	}
	else if (place == kViewPlaceWaterOnPicture)
	{
		_snprintf(message, sizeof(message) - 1, "VIEW: WATER MOTION ON THE PICTURE");
		LogString("water motion on the picture: on (the view key): the real picture, with the water's motion colours and chevrons laid over the water alone, where and as high as it is really drawn; leaving the water's places puts the card's view back");
	}
	else if (place == kViewPlaceSnowCut)
	{
		_snprintf(message, sizeof(message) - 1, "VIEW: WATER/SNOW CUT");
		LogString("snow cover: the cut (the view key), to compare with the map at the same spot; leaving the place puts it back as the run started");
	}

	message[sizeof(message) - 1] = 0;
	NewOnScreenMessage(message);
	LogString(message);

	// the test view puts its frame back over the HUD, the message with it: on its places the message's band is left alone for a few seconds (snow_tint.h)
	if (ViewPlace_Holds(place) & kViewHoldsColourTest)
	{
		AvPxSnowAlphaTest_LeaveTheMessage();
	}
}

// THE SHADOWS KEY'S OWN ROUND, FOR THE DEVELOPER ALONE (view_switches.h). EDGES, POLYGONS, RED VOLUMES and MASK show what walls hide, so they are reached only
// where the developer's keys act: with -dev, in a game nobody else can be in. There the key walks SHADOWS ON, SHADOWS OFF, EDGES, POLYGONS, RED VOLUMES, MASK and
// round, or back with Shift. False where it does not act (and on a card with no stencil, which has no shadows to walk): the key is then the switch alone, as it
// always was for everyone. The switch itself is still changed where every other change of it is, after the frame's shadows (shadowsAsked)
static bool ShadowKey_StepsItsRound()
{
	if (!DevKeysCanAct() || !ViewSwitches_ShadowsCanBeOn())
	{
		return false;
	}

	int const to = ShadowRound_Step(ShadowRound_Of(ShadowVolumesOn != 0, View_PlaceNow()), ViewKeyGoesBack());
	int const viewPlace = ShadowRound_ViewPlace(to);

	if (viewPlace >= 0)
	{
		View_GoToPlace(viewPlace);
		View_SayThePlace();
		return true;
	}

	// to the switch: off any shadow view first, then the switch where it differs. The view goes to the real picture; or straight to OFF when everything is off
	// ALREADY and stays so (SHADOWS OFF, the shadows off as they are, the lighting on Gouraud): OFF is that state's own picture, and with no switch changing
	// nothing after this would take it there. When the shadows are still on, the real picture: the switch's own follow-up then takes the view to OFF and notes the
	// real picture as the one to come back to, which going to OFF here first would skip
	if (ViewPlace_IsAShadowView(View_PlaceNow()))
	{
		bool const everythingOff = to == kShadowRoundOff && ShadowVolumesOn == 0 && LightingReallyDrawn() == kLightingGouraud;

		View_GoToPlace(everythingOff ? kViewPlaceOff : kViewPlaceFinal);
	}

	if ((to == kShadowRoundOn) != (ShadowVolumesOn != 0))
	{
		shadowsAsked = kAskedNext;
	}
	else
	{
		SaySwitch(ShadowVolumesOn ? "SHADOWS: ON" : "SHADOWS: OFF");
	}

	return true;
}

// THE SNOW'S BALLS, THE HEIGHT FOG AND THE SIDE SNOW'S WALL PATTERN, FROM THE CONSOLE. Each is the one switch its launch word sets (-rendersnowballs=, -renderfog=height,
// -rendersnowwallpattern=). They change what is seen (a fog hides, no fog shows further), so they are under the developer's keys' own guard: -dev, and a game
// nobody else can be in. Typed, so not the keys' own test for typing
static bool DevCommandCanAct(char const *name)
{
	if (DevMode && Net_NobodyElseCanBeHere())
	{
		return true;
	}

	Con_PrintError(std::string(name) + " NEEDS -DEV, AND A GAME NOBODY ELSE IS IN");
	return false;
}

void SnowBallsCommand(char *words)
{
	int asked = kAskedNothing;

	if (!DevCommandCanAct("SNOWBALLS"))
	{
		return;
	}

	if (!SwitchWords_ShadowAmbientAsk(words, &asked))
	{
		SaySwitch("SNOWBALLS TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	AvPxSnowBallsDrawn() = Shadows_AfterAsking(AvPxSnowBallsDrawn() ? 1 : 0, asked) != 0;
	SaySwitch(AvPxSnowBallsDrawn() ? "SNOWBALLS: ON" : "SNOWBALLS: OFF");
}

void HeightFogCommand(char *words)
{
	int asked = kAskedNothing;

	if (!DevCommandCanAct("HEIGHTFOG"))
	{
		return;
	}

	if (!SwitchWords_ShadowAmbientAsk(words, &asked))
	{
		SaySwitch("HEIGHTFOG TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	HeightFog_On() = Shadows_AfterAsking(HeightFog_On() ? 1 : 0, asked) != 0;
	SaySwitch(HeightFog_On() ? "HEIGHTFOG: ON" : "HEIGHTFOG: OFF");
}

// WATERPROBE (2026-12-23): "the water does not go there" has a reason in the table the water's two sheets were made from at the level's start, and a level the
// hidden runner cannot load can only be asked in the player's own game. Typed where the water stops, it writes that place to the log: its cell, its grounds, where
// each one's water passes to, the four cells beside it as fully (a wall, a shut door's face, a third floor), and the cells round it. It changes nothing. Under the
// developer's own guard as the three above: what lies behind a wall is in it.
// And THE WATER AS IT STANDS NOW (avpx_data.h AvPxSnowCard_TellWaterFlow): how much each sheet holds, what every way in passes against a weir of its head,
// and the water and flux of the cells where the eye is
void WaterProbeCommand(char *)
{
	if (!DevCommandCanAct("WATERPROBE"))
	{
		return;
	}

	bool const told = AvPxBuildUp_TellUnderCoverAtPlayer();
	bool const measured = AvPxSnowCard_TellWaterFlow(Global_VDB_Ptr != nullptr, Global_VDB_Ptr ? (double)Global_VDB_Ptr->VDB_World.vx : 0.0, Global_VDB_Ptr ? (double)Global_VDB_Ptr->VDB_World.vz : 0.0);

	SaySwitch((told || measured) ? "WATERPROBE: WRITTEN TO THE LOG" : "WATERPROBE: NOTHING TO TELL HERE (THE LOG SAYS WHY)");
}

void WallPatternCommand(char *words)
{
	int asked = kAskedNothing;

	if (!DevCommandCanAct("WALLPATTERN"))
	{
		return;
	}

	if (!SwitchWords_WallPatternAsk(words, &asked))
	{
		SaySwitch("WALLPATTERN TAKES WORLD OR OLD, OR NOTHING TO SWITCH IT");
		return;
	}

	AvPxSnowWallPattern_World() = Shadows_AfterAsking(AvPxSnowWallPattern_World() ? 1 : 0, asked) != 0;
	SaySwitch(AvPxSnowWallPattern_World() ? "WALLPATTERN: WORLD" : "WALLPATTERN: OLD");
}

// Where LIGHTING and SHADOWS change. It runs after this frame's shadows, so everything the next frame reads, from its lights onwards, agrees.
static void ViewSwitches_ApplyAsked()
{
	// L and H, or whichever keys the player has chosen on the rendering page. These are for everyone, with or without -dev and in a network game too, like the page itself and the LIGHTING and SHADOWS
	// commands. Not while typing, or an L in the console or a chat message would change the lighting. A control with the same key wins, so a player's own controls can't be taken by accident: see view_settings.cpp.
	if (PlayerKeysCanAct())
	{
		if (ViewSettings_KeyPressed(kViewKeyRendering))
		{
			lightingAsked = kAskedNext;
		}

		if (ViewSettings_KeyPressed(kViewKeyShadows))
		{
			// for the developer alone the key walks its own round, the shadow views after its switch; for everyone else it is the switch, as it always was
			if (!ShadowKey_StepsItsRound())
			{
				shadowsAsked = kAskedNext;
			}
		}
	}

	bool const hasStencil = ToyDepthBufferHasStencil();

	// ToyShadows_Draw has already put the view at OFF for good on a card like this. Holding these off as well means nothing here can ever bring it back.
	if (!hasStencil)
	{
		ShadowVolumesOn = 0;
		LightingNow = kLightingGouraud;
	}

	static char const kNoStencil[] = "THE DEPTH BUFFER HAS NO STENCIL BITS, SO THERE ARE NO SHADOWS AND ONLY GOURAUD LIGHTING";

	if (shadowsAsked != kAskedNothing)
	{
		static bool saidNoStencil = false;

		if (hasStencil)
		{
			ShadowVolumesOn = Shadows_AfterAsking(ShadowVolumesOn, shadowsAsked);
		}

		SaySwitch(ShadowVolumesOn ? "SHADOWS: ON" : "SHADOWS: OFF");

		if (!hasStencil)
		{
			SayReasonOnce(&saidNoStencil, kNoStencil);
		}

		shadowsAsked = kAskedNothing;
	}

	if (shadowAmbientAsked != kAskedNothing)
	{
		ShadowAmbientOn = Shadows_AfterAsking(ShadowAmbientOn, shadowAmbientAsked);
		SaySwitch(ShadowAmbientOn ? "SHADOWAMBIENT: ON" : "SHADOWAMBIENT: OFF");
		shadowAmbientAsked = kAskedNothing;
	}

	if (shadowEvenGapAsked != kAskedNothing)
	{
		ShadowsEvenGap = Shadows_AfterAsking(ShadowsEvenGap, shadowEvenGapAsked);
		ShadowVolumes_Empty();
		SaySwitch(ShadowsEvenGap ? "SHADOWEVENGAP: ON" : "SHADOWEVENGAP: OFF");
		shadowEvenGapAsked = kAskedNothing;
	}

	if (lightingAsked != kAskedNothing)
	{
		static bool saidNoStencil = false, saidNoPerPixel = false, saidNoMaps = false, saidReliefIsNormals = false;

		bool const perPixelThere = PerPixelLightsCanRun();
		bool const mapsThere = SurfacePictures_ReliefCouldRun();
		bool const reliefShaderIsThere = d3d.reliefMainEffect != kNullEffectID;

		LightingNow = Lighting_AfterAsking(LightingNow, lightingAsked, mapsThere, perPixelThere, reliefShaderIsThere);

		int const drawn = Lighting_Drawn(LightingNow, mapsThere, perPixelThere, reliefShaderIsThere);

		static char message[40];
		_snprintf(message, sizeof(message) - 1, "LIGHTING: %s", Lighting_WordsOnScreen(drawn, reliefShaderIsThere));
		message[sizeof(message) - 1] = 0;
		SaySwitch(message);

		if (!hasStencil)
		{
			SayReasonOnce(&saidNoStencil, kNoStencil);
		}
		else if (!perPixelThere)
		{
			SayReasonOnce(&saidNoPerPixel, "THIS CARD CANNOT DRAW LIGHTS PER PIXEL, SO ONLY GOURAUD IS THERE");
		}
		else if (!mapsThere)
		{
			SayReasonOnce(&saidNoMaps, textureRelief.IsOn() ? "THIS CARD CANNOT DRAW MAPS, SO NORMALS AND RELIEF ARE SKIPPED" : "THERE ARE NO MAPS, BECAUSE OF -RELIEFOFF, SO NORMALS AND RELIEF ARE SKIPPED");
		}
		else if (!reliefShaderIsThere)
		{
			SayReasonOnce(&saidReliefIsNormals, "THE RELIEF MAP SHADER COULD NOT BE MADE, SO RELIEF MAP IS SKIPPED");
		}

		lightingAsked = kAskedNothing;
	}

	bool const allOff = !ShadowVolumesOn && LightingReallyDrawn() == kLightingGouraud;

	ToyShadowsMode = View_AfterSwitches(ToyShadowsMode, kToyViewOff, switchesWereAllOff, allOff, &viewToComeBackTo);
	switchesWereAllOff = allOff;

	// The next frame's lights are chosen before its polygons are known, from this. Going to Gouraud, they have to stay in the game's own lighting from that very frame.
	// Coming back, this leaves it alone: the next frame still lights them the game's way and shades them through the mask, and the frame after that adds them per pixel.
	if (!ViewAddsLightsPerPixel())
	{
		ToyShadowsLightsByPixel = 0;
	}
}

// A frame with no light on the list has nothing for the shadow pass to do, but its world still gets turned down like any other frame's. Without this, the whole screen would jump brighter each time
// the last light left the list, and back when one came. The game caches its render states, so nothing is changed here unless it can be put back: that one frame then stays bright.
#ifdef USE_D3D9   // Direct3D 9's own: no other renderer has this yet
// DimWorldWithNoLights: see above.
static void DimWorldWithNoLights()
{
	LPDIRECT3DDEVICE9 device = d3d.lpD3DDevice;

	// A run with no screen (-renderheadless) has no card whose settings could be kept, so nothing is dimmed, as for a card that refuses.
	// Added 2026-12-15 for the AvP port.
	if (Headless)
	{
		return;
	}

	if (FAILED(savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings)))
	{
		return;
	}

	ToyDimWorld(device);
	savedCardSettings->Apply();
}
#endif   // USE_D3D9

#ifndef USE_D3D9
static void ToyShadows_DrawWithoutDirect3D();   // the pass with any other renderer: below ToyShadows_Draw
#endif

// ToyShadows_Draw: the shadow pass, at the frame's last drawing, after the world. It reads the developer's keys (J, F7, F8, the shoot
// tool's), chooses this frame's lights, and for each light marks with its prisms the pixels it cannot reach and takes that light from
// them, softened at the edges; then the views that show the pass at work, the tag, and the report on its frames. With no stencil bits
// the pass is off (Direct3D 9; ToyShadows_DrawWithoutDirect3D with any other renderer).
static void ToyShadows_Draw()
{
#ifdef USE_D3D9   // Direct3D 9's own pass; with any other renderer, ToyShadows_DrawWithoutDirect3D below
	// With no stencil bits, shadows turn off and the game runs as it always has. This comes before the J key, so nothing can turn
	// them back on, and with ToyShadowsMode at 0 nothing collects polygons or chooses lights.
	if (!ToyDepthBufferHasStencil())
	{
		if (ToyShadowsMode)
		{
			LogString("toy-shadows: the depth buffer has no stencil bits, so shadows stay off");
			ToyShadowsMode = 0;
		}

		ToyShadowsLightsByPixel = 0;
		ToyForgetCasters();
		return;
	}

	// J, which no default control set uses, or whichever key the player has chosen on the rendering page. G was this key until it became the marine's shoulder lamp. Not while typing, or a J in the console or a chat message would change the view.
	if (DevKeysCanAct() && ViewSettings_KeyPressed(kViewKeyDevViews))
	{
		// ITS ROUND (view_switches.h ViewRound_DevStep): OFF, FINAL, NORMALS, NORMAL LINES, WATER/SNOW PASSES, WATER/SNOW ALPHA TEST, WATER MOTION, WATER MOTION
		// CHEVRONS and WATER MOTION ON THE PICTURE (those three only when the card's build-up is water), WATER/SNOW CUT, and round to OFF; with Shift held, the same round the other way. Each place's own
		// set-up and put-back are View_GoToPlace's, the same whichever way the view came to it
		View_GoToPlace(ViewRound_DevStep(View_PlaceNow(), ViewKeyGoesBack(), switchesWereAllOff, AvPxCardWater_On()));
		View_SayThePlace();
	}

	KeepDeveloperToolsOutOfNetworkGames();

	// F8 saves the next frames as images, and F7 shows or hides the tag on the screen, which starts hidden, and says which in the log, so a
	// film can be matched to it. Neither is used by the game. Not while typing, like J.
	if (DevKeysCanAct())
	{
		if (DebouncedKeyboardInput[KEY_F8])
		{
			ShadowCapture_Start(toyFrame + 1);
		}

		if (DebouncedKeyboardInput[KEY_F7])
		{
			ShadowStatusOn = !ShadowStatusOn;
			LogString(ShadowStatusOn ? "tag: shown on the top right (F7)" : "tag: hidden (F7)");
		}

		// F9 shoots, F10 stops the polygon last shot from casting, and F5 undoes the newest stop. See shadow_shoot.cpp. The game leaves these three keys alone.
		if (ShadowShootOn)
		{
			const char *words = 0;

			if (DebouncedKeyboardInput[KEY_F9])
			{
				ShadowShoot_AskForShot();
			}

			if (DebouncedKeyboardInput[KEY_F10])
			{
				words = ShadowShoot_StopCasting(!KeptPrismsOff);
			}

			if (DebouncedKeyboardInput[KEY_F5])
			{
				words = ShadowShoot_UndoStop();
			}

			ShootSayWords(words);
		}
	}

	// The J key above can change the view after the polygons were collected. That's safe both ways: going to a view with volumes, this frame's prisms come out empty, and
	// going to one without, the polygons on the list are just forgotten at the end.
	bool const volumesThisFrame = ToyShadows_VolumesInThisView();

	// Chosen live lights are ours while the view adds them per pixel. With no polygons this frame the pass isn't running, so they go back to
	// the game. This takes effect from the next frame, because this frame's lights were chosen before its polygons were known.
	bool const lightsOurs = ViewAddsLightsPerPixel()
		&& ToyWorldWasDrawn() && ToyPicturesCanRun(d3d.lpD3DDevice);

	bool const logThisFrame = (++toyFrame % kFramesBetweenReports) == 0;

	FrameTiming_SetFrameNumber(toyFrame);

	ToyFrameReport report = { toyFrame, toyNumCasters, 0, 0, S_OK, S_OK, S_OK, S_OK, S_OK, 0, 0.0f, 0.0f };

	LARGE_INTEGER started, finished, ticksPerSecond;
	QueryPerformanceCounter(&started);
	QueryPerformanceFrequency(&ticksPerSecond);

	if (logThisFrame)
	{
		static LARGE_INTEGER lastReport = { 0 };

		if (lastReport.QuadPart)
		{
			report.frameMilliseconds = (float)((double)(started.QuadPart - lastReport.QuadPart) * 1000.0 / (double)ticksPerSecond.QuadPart / 300.0);
		}

		lastReport = started;
	}

	// chosen before this frame's lighting ran: see ToyShadows_ChooseLights
	float lights[kToyMostLights * kToyLightFloats];
	void const *lightOwners[kToyMostLights];
	report.lights = ToyWorldWasDrawn() ? ToyShadows_ChosenLights(lights, lightOwners) : 0;
	EchoSense_NoteFrameLights(lights, report.lights);   // the echo mode's waves, all together for each light's pass (echo_sense.h)

	visionShadows.volumesOn = volumesThisFrame;
	visionShadows.lights = report.lights;
	visionShadows.casters = report.casters;
	visionShadows.corners = 0;


	if (!report.lights)
	{
		if (ToyWorldWasDrawn() && ToyShadowsMode == kToyViewFinal)
		{
			DimWorldWithNoLights();
		}

		if (ShadowShootOn)
		{
			ShootSayWords(ShadowShoot_DropAskedShot(toyFrame, ToyWorldWasDrawn() ? "this frame has no lights chosen" : "nothing on this frame casts a shadow"));
		}

		if (logThisFrame)
		{
			ToyLogFrame(report);
		}
		ToyShadowsLightsByPixel = lightsOurs;
		ToyForgetCasters();
		return;
	}

	float worldAxes[9];
	ToyShadows_WorldAxes(worldAxes);

	// This stays on with the volumes off. It only tells the store which lights this frame has, so that when they're turned on again, the store knows what really stood still.
	StartKeptPrisms(lights, report.lights);

	// These go after everything that was drawn, so if the lists fill up, it's these that miss out. By now everything drawn is known, which is
	// what the view needs.
	if (volumesThisFrame)
	{
		MakeShadowReachView();
		polygonsReachKept = ToyShadows_CollectOutOfView(lights, report.lights, worldAxes, &polygonsReachLeftOut);
	}

	LPDIRECT3DDEVICE9 device = d3d.lpD3DDevice;

	// The game caches its render states, so everything is put back exactly as it was, whatever happens here. A run with no screen
	// (-renderheadless) has no card whose settings could be kept: it gets the refusal a card would give, without asking the stand-in device,
	// so the pass stops below as it does for a card that refuses, after this frame's lights were chosen as on any run. (Added 2026-12-15
	// for the AvP port.)
	if (Headless)
	{
		report.block = D3DERR_INVALIDCALL;
	}
	else
	{
		ProcessorStageClock stateClock(kProcessorStateBlock);
		report.block = savedCardSettings ? savedCardSettings->Capture() : device->CreateStateBlock(D3DSBT_ALL, &savedCardSettings);
	}
	if (FAILED(report.block))
	{
		if (ShadowShootOn)
		{
			ShootSayWords(ShadowShoot_DropAskedShot(toyFrame, "the card's settings couldn't be saved on this frame"));
		}

		if (logThisFrame)
		{
			ToyLogFrame(report);
		}

		// The pass can't run this frame, so next frame's lights have to stay in the game's lighting, or nothing would draw them.
		ToyShadowsLightsByPixel = 0;
		ToyForgetCasters();
		return;
	}

	int litLights = 0;

	for (int light = 0; light < report.lights; light++)
	{
		if (!LightOnListIsDark(&lights[light * kToyLightFloats]))
		{
			litLights++;
		}
	}

	// Without the pictures, each light takes a flat share, so that a pixel none of them reach ends up at the full darkness.
	float const keepPerLight = powf(1.0f - kToyFullDarkness, 1.0f / (float)(litLights ? litLights : 1));
	ToyShadows_CameraPlace(toyCameraInWorld);

	// A ray through the prisms has nothing to find with no prisms, so the press is dropped, and the log says why.
	if (ShadowShootOn && !volumesThisFrame)
	{
		ShootSayWords(ShadowShoot_DropAskedShot(toyFrame, "the shadow volumes are off"));
	}

	if (ShadowShootOn)
	{
		extern int KeptSnap;
		float view[12];
		int crosshairX = -1, crosshairY = -1;

		ToyShadows_ViewMatrix(view);
		ShadowShoot_CrosshairPixel(&crosshairX, &crosshairY);

		ShootFrameFacts const facts =
		{
			toyFrame, AVP_BUILD_COMMIT, ToyShadows_RoomName(), view, toyCameraInWorld,
			d3d.matProjection._11, d3d.matProjection._22, d3d.matProjection._33, d3d.matProjection._43,
			crosshairX, crosshairY, KeptSnap == 2, ShadowVolumesCard_CornersAreCut(), ToyShadowsTest != 0
		};

		ShadowShoot_StartFrame(device, facts);
	}

	DWORD const flatShare = (DWORD)((1.0f - keepPerLight) * 255.0f) << 24;

	// with the full report, ask the card how many pixels the stencil let through
	bool const fullReport = logThisFrame && ShadowsFullReport != 0;
	IDirect3DQuery9 *countQuery = 0;
	bool const capturingFrame = ShadowCapture_IsOn();

	if ((fullReport || capturingFrame) && FAILED(device->CreateQuery(D3DQUERYTYPE_OCCLUSION, &countQuery)))
	{
		countQuery = 0;
	}

	ToyMeasurements measured = { 0, 0, 0, 0, 0, 0 };
	unsigned int pixelsByLight[kToyMostLights] = { 0 };
	bool const counting = countQuery != 0;
	bool measuredThisFrame = false;
	float const *measuredLight = lights;
	ToyVec sampleNear = { 0.0f, 0.0f, 0.0f };
	ToyVec sampleFar = { 0.0f, 0.0f, 0.0f };

	// The darkening below goes into the mask, not onto the screen. Without the pictures, it falls back to a flat share. From here on, having
	// screen means the pictures are drawn.
	IDirect3DSurface9 *screen = 0;
	D3DVIEWPORT9 viewport;

	bool const darkening = ToyShadowsMode == kToyViewFinal || ToyShadowsMode == kToyViewMask || ToyShadowsMode == kViewNormals;
	bool const haveCloaked = toyPolygonsOfKind[kToyCasterCloaked] > 0;

	if (darkening && ToyPicturesCanRun(device)
		&& SUCCEEDED(device->GetRenderTarget(0, &screen)) && SUCCEEDED(device->GetViewport(&viewport)))
	{
		device->SetRenderTarget(0, toyDepthSurface);
		device->SetViewport(&viewport);
		// a list drawn early this frame has put its walls there already: they are kept, and this adds the rest (KeepTheWallsOfAnEarlyDrawing)
		if (!surfacePicturesHoldEarlyWalls)
		{
			device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);
		}

		bool const useStatic = ChooseStaticRoute();

		if (logThisFrame && StaticSurfaceCompare)
		{
			if (!useStatic)
			{
				LogString("static compare: the fixed buffer can't draw this frame, so nothing was compared");
			}
			else if (earlyFlushThisFrame)
			{
				LogString("static compare: this frame's lists flushed early, so the old route only holds the last of them, and nothing was compared");
			}
			else
			{
				if (StaticCompareDropsHalf)
				{
					LogString("static compare: half the ranges are left out of the new route on purpose, so the lines below should show holes");
					SurfaceStatic_SetFrame(frameRanges, numFrameRanges / 2);
				}

				CompareSurfaceRoutes(device, worldAxes, toyFrame);

				if (StaticSceneOn)
				{
					CompareSceneRoutes(device, toyFrame);
				}

				// every range again, for the frame's real pictures
				SurfaceStatic_SetFrame(frameRanges, numFrameRanges);
			}
		}

		if (ToyDrawPictures(device, worldAxes, useStatic, false, surfacePicturesHoldEarlyWalls))
		{
			surfacePicturesAreFromThisFrame = true;
			FrameTiming_Mark(kStageSurfacePictures);

			// Which part of the screen each light can reach, in the screen's own numbers
			RECT lightReach[kToyMostLights];
			bool lightReachesScreen[kToyMostLights];

			device->SetViewport(&viewport);

			for (int light = 0; light < report.lights; light++)
			{
				lightReachesScreen[light] = ToyLightRectangle(device, &lights[light * kToyLightFloats], &lightReach[light]);
			}

			report.screensOfTotal = PixelLights_DrawTotal(device, lights, report.lights, lightReach, lightReachesScreen, toyDepthTexture);
			FrameTiming_Mark(kStageLightTotal);

			// the mask starts at nothing blocked
			device->SetRenderTarget(0, toyMaskSurface);
			device->SetViewport(&viewport);
			device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
		}
		else
		{
			// the pictures hold last frame's surfaces, so this frame takes the flat shadows
			device->SetRenderTarget(0, screen);
			device->SetViewport(&viewport);
			screen->Release();
			screen = 0;
		}
	}
	else if (screen)
	{
		screen->Release();
		screen = 0;
	}

	// On a report frame, what each light did, and what reached the screen. A mask under this size of number has no effect worth
	// counting as a shadow. All of this only reads: nothing here changes what's drawn.
	float const kToyMaskCounts = 0.02f;
	bool const noting = fullReport && screen != 0;

	// Every prism this frame is built after this line. The edges view draws no pictures, but it's there to show what a frame with them would use.
	prismsForPictures = screen != 0 || ((ToyShadowsMode == kToyViewEdges || ToyShadowsMode == kViewRedVolumes) && ToyPicturesCanRun(device));

	if (logThisFrame && !volumesThisFrame)
	{
		LogString("shadows: the shadow volumes are off, so nothing was collected for casting, no prism was built or drawn, and no light on this frame is blocked by anything");
	}

	// these only read what's already on the processor's side, so they don't wait for anything
	if (logThisFrame && volumesThisFrame && screen != 0)
	{
		ToyCheckStoredPlanes(worldAxes);
		CheckNoPolygonSeenFromBehind();
		ReportKeptPrisms();
	}

	ToyLightReport lightReports[kToyMostLights];
	ToyPictureReading maskReading = { false, 0.0f, 0.0f, 0.0f };
	ToyPictureReading screenBefore = maskReading, screenDarkened = maskReading, screenAtEnd = maskReading;
	int lastLampNoted = -1;
	float maskSoFar = 0.0f;

	memset(lightReports, 0, sizeof(lightReports));

	// With the volumes off no light marks anything, so this is the loop they leave out. The mask stays as it was cleared above: nothing blocked.
	int const lightsThatMark = volumesThisFrame ? report.lights : 0;

	for (int light = 0; light < lightsThatMark; light++)
	{
		float const *thisLight = &lights[light * kToyLightFloats];

		captureLightBeingBuilt = light;

		// lights added per pixel come after the world has been darkened
		if (thisLight[7] == 2.0f || LightOnListIsDark(thisLight))
		{
			continue;
		}

		// a light that can't reach the screen has nothing to do. The edges view still shows it.
		if (ToyShadowsMode != kToyViewEdges && ToyShadowsMode != kViewRedVolumes)
		{
			RECT reach;
			if (!ToyLightRectangle(device, thisLight, &reach))
			{
				continue;
			}

			device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
			device->SetScissorRect(&reach);
		}

		// the mask before this light is the mask after the one before it
		if (noting)
		{
			ToyReadPicture(device, toyMaskSurface, kToyMaskCounts, &maskReading);

			if (lastLampNoted >= 0)
			{
				lightReports[lastLampNoted].maskRise = maskReading.average - maskSoFar;
			}

			maskSoFar = maskReading.average;
			lastLampNoted = light;
			lightReports[light].drawn = true;
			toyNoteLight = &lightReports[light];
		}

		// a light drawn from several positions, which only the mask can add up
		int const positions = screen ? ToyPositionsForLight(thisLight) : 1;
		if (positions > 1)
		{
			HRESULT const darkened = ToyShadeFromEveryPosition(device, thisLight, lightOwners[light], positions, worldAxes, haveCloaked, &report, countQuery, &pixelsByLight[light]);
			if (FAILED(darkened))
			{
				report.quad = darkened;
			}
			report.pixels += pixelsByLight[light];
			continue;
		}

		ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, false);

		if (ToyShadowsMode == kToyViewEdges)
		{
			ToyDrawWires(device, 0xFF000000 | kToyLightColours[light]);
			continue;
		}

		if (fullReport && countQuery && !measuredThisFrame && ToyShadowsMode == kToyViewPolygons)
		{
			measuredLight = thisLight;

			// the first thing each prism writes is a near corner, then the far corner that goes with it
			if (toyNumVerts >= 6)
			{
				sampleNear = toyVerts[0];
				sampleFar = toyVerts[3];
			}

			ToyMeasure(device, countQuery, &measured);
			measuredThisFrame = true;
		}

		ToyMarkShadow(device, &report);

		HRESULT darkened;
		if (ToyShadowsMode == kToyViewPolygons)
		{
			darkened = ToyDarkenStencilledPixels(device, 0x60000000 | kToyLightColours[light], countQuery, &pixelsByLight[light]);
		}
		else if (ToyShadowsMode == kViewRedVolumes)
		{
			darkened = ToyDarkenStencilledPixels(device, 0xA0FF0000, countQuery, &pixelsByLight[light]);
			ToyDrawWires(device, 0xFFFF0000);
		}
		else if (screen)
		{
			darkened = ToyShadeLevel(device, thisLight, 1.0f, countQuery, &pixelsByLight[light]);

			if (haveCloaked)
			{
				unsigned int notCounted = 0;

				ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, true);
				ToyMarkShadow(device, &report);
				ToyShadeLevel(device, thisLight, kToyCloakedShadow, 0, &notCounted);
			}
		}
		else
		{
			darkened = ToyDarkenStencilledPixels(device, flatShare, countQuery, &pixelsByLight[light]);
		}

		if (FAILED(darkened))
		{
			report.quad = darkened;
		}
		report.pixels += pixelsByLight[light];
	}

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);

	toyNoteLight = 0;

	if (noting)
	{
		ToyReadPicture(device, toyMaskSurface, kToyMaskCounts, &maskReading);

		if (lastLampNoted >= 0)
		{
			lightReports[lastLampNoted].maskRise = maskReading.average - maskSoFar;
		}
	}

	if (ToyShadowsMode == kToyViewEdges || ToyShadowsMode == kToyViewPolygons)
	{
		ToyDrawLightMarkers(device, lights, report.lights);
	}
	else if (ToyShadowsMode != kViewRedVolumes)
	{
		if (screen)
		{
			device->SetRenderTarget(0, screen);
			device->SetViewport(&viewport);

			if (noting)
			{
				ToyReadPicture(device, screen, 255.0f, &screenBefore);
			}

			FrameTiming_Mark(kStageShading);

			if (capturingFrame)
			{
				ShadowCapture_TakeMask(device, toyMaskSurface);
			}

			if (ShadowFlickerOn)
			{
				static std::vector<float> distances;

				if (!ReadSamples(device, toyDepthSurface, distances))
				{
					// Last frame's distances could be wrong for this frame, so there are none. The pictures still count, but not by distance. The bands would
					// read 0 beside totals that aren't, so the log says why, once.
					static bool toldAboutDistances = false;

					if (!toldAboutDistances)
					{
						LogString("flicker: the distance picture couldn't be read, so the frames it failed on aren't counted by distance");
						toldAboutDistances = true;
					}

					distances.clear();
				}

				Flicker_SetDistances(distances);

				ReadPictureSamples(device, toyMaskSurface, kFlickerMask);
			}

			// With the volumes off the mask holds nothing, so shadowBlur.psh would give 1 for every pixel, and the screen multiplied by 1 is the screen. Leaving it out changes
			// nothing but the time it takes.
			if (volumesThisFrame)
			{
				ToyApplySoftenedMask(device, ToyShadowsMode == kToyViewMask);
			}

			FrameTiming_Mark(kStageSoftening);

			if (noting)
			{
				ToyReadPicture(device, screen, 255.0f, &screenDarkened);
			}
		}

		if (ToyShadowsMode == kToyViewFinal)
		{
			ToyDimWorld(device);
			FrameTiming_Mark(kStageDimming);
		}

		for (int light = 0; light < report.lights; light++)
		{
			float const *thisLight = &lights[light * kToyLightFloats];

			captureLightBeingBuilt = light;

			// Without the pictures there's no adding a light. That's only ever one frame: the first after they're lost, before the lights go back to the game.
			RECT reach;
			if (screen && thisLight[7] == 2.0f && !LightOnListIsDark(thisLight) && ToyLightRectangle(device, thisLight, &reach))
			{
				device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
				device->SetScissorRect(&reach);

				if (noting)
				{
					lightReports[light].drawn = true;
					toyNoteLight = &lightReports[light];
				}

				// With the volumes off nothing has touched the mask since it was cleared, so nothing blocks this light anywhere.
				if (!volumesThisFrame)
				{
					ToyAddLight(device, thisLight);
					device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
					continue;
				}

				int const positions = ToyPositionsForLight(thisLight);
				if (positions > 1)
				{
					ToyPaintFlareFromEveryPosition(device, screen, &viewport, &reach, thisLight, lightOwners[light], positions, worldAxes, haveCloaked, &report, countQuery, &pixelsByLight[light]);

					if (noting)
					{
						ToyPictureReading flareMask;
						ToyReadPicture(device, toyMaskSurface, kToyMaskCounts, &flareMask);
						lightReports[light].maskRise = flareMask.average;
					}

					ToyAddLight(device, thisLight);
					report.pixels += pixelsByLight[light];
					device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
					continue;
				}

				ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, false);
				ToyMarkShadow(device, &report);
				ToyPaintFlareMask(device, screen, &viewport, &reach, false, 1.0f, countQuery, &pixelsByLight[light]);

				if (haveCloaked)
				{
					unsigned int notCounted = 0;

					ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, true);
					ToyMarkShadow(device, &report);
					ToyPaintFlareMask(device, screen, &viewport, &reach, true, kToyCloakedShadow, 0, &notCounted);
				}

				if (noting)
				{
					ToyPictureReading flareMask;
					ToyReadPicture(device, toyMaskSurface, kToyMaskCounts, &flareMask);
					lightReports[light].maskRise = flareMask.average;
				}

				ToyAddLight(device, thisLight);
				report.pixels += pixelsByLight[light];

				device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
			}
		}

		toyNoteLight = 0;
		FrameTiming_Mark(kStageAddingLights);

		if (screen)
		{
			if (ToyShadowsMode == kViewNormals)
			{
				SurfacePictures_ShowNormals(device);
			}

			if (noting)
			{
				ToyReadPicture(device, screen, 255.0f, &screenAtEnd);
			}

			if (ShadowFlickerOn)
			{
				ReadPictureSamples(device, screen, kFlickerScreen);
			}

			screen->Release();
		}
	}

	if (countQuery)
	{
		countQuery->Release();
	}

	if (capturingFrame)
	{
		NoteCaptureNumbers(toyFrame, lights, lightOwners, report.lights, pixelsByLight);

		if (ShadowShootOn)
		{
			ShadowCapture_AddNumbers("-shadowshoot is on, so these pictures can have its green and red tints on them\n");
		}

		if (!volumesThisFrame)
		{
			ShadowCapture_AddNumbers("the shadow volumes are off, so no light on this frame is blocked by anything\n");
		}
	}

	if (ShadowFlickerOn)
	{
		Flicker_EndFrame(toyFrame, toyCameraInWorld, worldAxes);
	}

	if (ShadowShootOn)
	{
		ShadowShoot_EndFrame(device, lights, report.lights, screen != 0, toyMaskSurface, toyDepthSurface, toyDepthTexture);
		ShootDrawTints(device);
		ShootSayWords(ShadowShoot_EndOfEveryFrame());
	}

	{
		ProcessorStageClock stateClock(kProcessorStateBlock);
		savedCardSettings->Apply();
	}

	// the number that says what the positions are costing: each pass is its own prisms, stencil and mask
	int passes = 0;
	for (int i = 0; i < report.lights; i++)
	{
		if (volumesThisFrame && !LightOnListIsDark(&lights[i * kToyLightFloats]))
		{
			passes += darkening ? ToyPositionsForLight(&lights[i * kToyLightFloats]) : 1;
		}
	}

	QueryPerformanceCounter(&finished);
	report.passes = passes;
	report.milliseconds = (float)((double)(finished.QuadPart - started.QuadPart) * 1000.0 / (double)ticksPerSecond.QuadPart);
	ShadowLights_NoteFrame(report.frame, passes, report.milliseconds);

	if (logThisFrame)
	{
		ToyLogFrame(report);

		char line[480];

		_snprintf(line, sizeof(line) - 1, "toy-shadows: %d passes for %d lit lights; %d positions, on flares and the nearest %d others; lamp size %d, flare size %d",
			passes, litLights, ToyShadowsPositions, ToyShadowsNearLights, ToyShadowsLampSize, ToyShadowsFlareSize);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		if (noting)
		{
			// Each light's own numbers, all from this one frame. Pixels are added up over its passes, and they count every surface
			// the light can't reach, including surfaces turned away from it, and everything past its range. The share and the keep
			// are what the marked pixels really lost, on average: the mask's rise spread back over the pixels that caused it.
			float const screenPixels = (float)viewport.Width * (float)viewport.Height;
			float const darkest = (float)ToyShadowsDarkness / 100.0f;

			for (int i = 0; i < report.lights; i++)
			{
				float const *thisLight = &lights[i * kToyLightFloats];

				if (LightOnListIsDark(thisLight))
				{
					continue;
				}

				ToyLightReport const *did = &lightReports[i];
				int const passesHere = volumesThisFrame ? ToyPositionsForLight(thisLight) : 0;
				float const kind = thisLight[7];
				float const distance = sqrtf(thisLight[0] * thisLight[0] + thisLight[1] * thisLight[1] + thisLight[2] * thisLight[2]);
				float const weight = (thisLight[4] + thisLight[5] + thisLight[6]) / 3.0f;
				float const perPass = passesHere ? (float)pixelsByLight[i] / (float)passesHere : 0.0f;
				float const share = (kind != 2.0f && pixelsByLight[i]) ? did->maskRise * screenPixels * (float)passesHere / (float)pixelsByLight[i] : 0.0f;

				if (kind == 2.0f)
				{
					_snprintf(line, sizeof(line) - 1,
						"toy-shadows: frame %d, light %d, added per pixel: %.0f away at %.0f %.0f %.0f, range %.0f, strength %.2f, %s, %d passes marked %u pixels (%.1f%% of the screen a pass), %d polygons in reach, %d prisms, %d kept corners, nearest caster %.0f, its mask averages %.3f",
						report.frame, i, distance, thisLight[0], thisLight[1], thisLight[2], thisLight[3], weight, did->drawn ? "drawn" : "off screen",
						passesHere, pixelsByLight[i], 100.0f * perPass / screenPixels, did->polygonsInReach, did->prismsBuilt, did->keptCorners, did->nearestCaster, did->maskRise);
				}
				else
				{
					_snprintf(line, sizeof(line) - 1,
						"toy-shadows: frame %d, light %d, kind %.0f: %.0f away at %.0f %.0f %.0f, range %.0f, weight %.2f, %s, %d passes painted %u pixels (%.1f%% of the screen a pass), %u stayed marked, %d polygons in reach, %d prisms, %d kept corners, nearest caster %.0f, mask rose %.4f, so a painted pixel lost a share of %.3f and keeps %.3f",
						report.frame, i, kind, distance, thisLight[0], thisLight[1], thisLight[2], thisLight[3], weight, did->drawn ? "drawn" : volumesThisFrame ? "off screen" : "not needed",
						passesHere, pixelsByLight[i], 100.0f * perPass / screenPixels, did->stayedMarked, did->polygonsInReach, did->prismsBuilt, did->keptCorners, did->nearestCaster, did->maskRise, share, 1.0f - darkest * share);
				}

				line[sizeof(line) - 1] = 0;
				LogString(line);
			}

			// The mask is before softening. The screen is an average of its colours, 0 to 255: before darkening, after it, and at the
			// end of the pass with the world dimmed and the flares added. -1 means it couldn't be read.
			_snprintf(line, sizeof(line) - 1,
				"toy-shadows: frame %d, end result: mask %s, average %.3f, largest %.3f, over %.2f on %.1f%% of the screen, so the screen keeps %.3f on average; screen %.1f before, %.1f darkened, %.1f at the end",
				report.frame, maskReading.read ? "read" : "NOT READ", maskReading.average, maskReading.largest, kToyMaskCounts, 100.0f * maskReading.partOver,
				1.0f - darkest * (maskReading.average < 1.0f ? maskReading.average : 1.0f),
				screenBefore.read ? screenBefore.average : -1.0f, screenDarkened.read ? screenDarkened.average : -1.0f, screenAtEnd.read ? screenAtEnd.average : -1.0f);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}

		if (measuredThisFrame)
		{
			float const distance = sqrtf(measuredLight[0] * measuredLight[0] + measuredLight[1] * measuredLight[1] + measuredLight[2] * measuredLight[2]);

			_snprintf(line, sizeof(line) - 1,
				"toy-shadows: first light, distance %.0f, range %.0f: behind the scene back %u front %u, in front of it back %u front %u, stencil control %u, z-pass %u, unanswered %d",
				distance, measuredLight[3], measured.backBehind, measured.frontBehind, measured.backInFront, measured.frontInFront,
				measured.stencilControl, measured.zPass, toyQueriesUnanswered);
			line[sizeof(line) - 1] = 0;
			LogString(line);

			_snprintf(line, sizeof(line) - 1,
				"toy-shadows: first light at %.0f %.0f %.0f, a prism from %.0f %.0f %.0f to %.0f %.0f %.0f, corners thrown %.0f on average",
				measuredLight[0], measuredLight[1], measuredLight[2], sampleNear.x, sampleNear.y, sampleNear.z, sampleFar.x, sampleFar.y, sampleFar.z,
				toyStretchCorners ? toyStretchTotal / toyStretchCorners : 0.0);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}

		if (counting)
		{
			// (only the full report counts pixels)
			std::string pixelsLine = "toy-shadows: pixels in shadow by light:";

			for (int i = 0; i < report.lights; i++)
			{
				char number[16];
				_snprintf(number, sizeof(number) - 1, " %u", pixelsByLight[i]);
				number[sizeof(number) - 1] = 0;
				pixelsLine += number;
			}

			LogString(pixelsLine);
		}
		else if (fullReport)
		{
			LogString("toy-shadows: the card gave no occlusion query, so every pixel count on this frame means nothing");
		}
	}

	ToyShadowsLightsByPixel = lightsOurs;
	ToyForgetCasters();
#else
	ToyShadows_DrawWithoutDirect3D();
#endif   // USE_D3D9
}

// THE SHADOW PASS WITH ANY OTHER RENDERER (added 2026-12-15 for the AvP port). The body of ToyShadows_Draw above is Direct3D 9's own. With any
// other renderer the pass runs here instead, and asks for its drawing through shadow_marks.h (render_gl_shadows.cpp draws it with OpenGL). It is
// the same pass, taking the way Direct3D 9's takes on a card that can't make the surface pictures (ToyPicturesCanRun):
// - the same lights, chosen the same way, and the same prisms, built by the same code on the processor (ToyBuildPrisms);
// - each light marks its prisms in the stencil and darkens the pixels it can't reach by a flat share, so a pixel no light reaches loses
//   kToyFullDarkness of its brightness;
// - then the whole level is turned down (ToyDimWorld), and every light stays in the game's own lighting.
// The pictures' way, with the lights added per pixel, has its places below (ShadowMarks_PicturesCanRun, ShadowMarks_LightTotal and
// ShadowMarks_AddLight, in shadow_marks.h): OpenGL draws them once its surface pictures are made (render_gl_shadows.cpp), and until then says
// no to the first, so no light leaves the game's own lighting and the other two are never reached. The softened mask is not drawn yet.
// LEFT OUT FOR NOW, each Direct3D 9's own until it is written for the others, and said in the log where a run would meet it:
// - the J key's views that show the prisms themselves (EDGES, POLYGONS, RED VOLUMES): nothing is drawn in them here;
// - prisms kept on the card between frames (ShadowVolumesCard_Ready says no with any other renderer, so every prism is built each frame, as
//   on a card that can't keep them), and walls from the fixed buffer, whose prisms only the card's store draws;
// - the F keys' tools (pictures of frames, the shot through the prisms), the counts of pixels in shadow and the full report.
#ifndef USE_D3D9
static_assert(sizeof(ToyVec) == 3 * sizeof(float), "shadow_marks.h reads the prisms' corners as three numbers each, one after another");

// The colour ToyDimWorld multiplies the level by: ToyShadowsWorld percent of full brightness, packed as Direct3D packs a colour
static uint32_t ToyDimColour()
{
	uint32_t const level = (uint32_t)(ToyShadowsWorld * 255 / 100) & 0xFF;

	return 0xFF000000u | (level << 16) | (level << 8) | level;
}

// ONE LIGHT FROM ALL ITS POSITIONS, as Direct3D 9's ToyShadeFromEveryPosition and ToyPaintFlareFromEveryPosition draw it (added 2026-12-15 for the AvP port). A lamp the game chose to draw from several places
// (ToyPositionsForLight: its size is not nothing, and PickLampsForPositions picked it) and every flare is treated as a spread of points, so its shadow has a soft edge: each position marks the prisms
// it throws and adds its 1/positions part to the mask, and where a spot is blocked from some of them it keeps the rest. The light's own place still says how much light falls where, so only how much
// of it is blocked changes. A cloaked Predator's shadow is faint, from something barely seen, so it is cast from the one true place.
static void ToyShadeFromEveryPositionGL(const float *light, const void *owner, int positions, const float *axes, bool haveCloaked, ToyFrameReport *report, const LightReachBox &reach, int *cornersOnlyTheCardDraws)
{
	float const part = 1.0f / (float)positions;

	for (int position = 0; position < positions; position++)
	{
		float moved[kToyLightFloats];
		ToyLightAtPosition(light, position, axes, moved);

		ToyBuildPrisms(moved, light, owner, report, false);
		*cornersOnlyTheCardDraws += numWorldCorners + keptCornersThisPass;

		int const corners = HudsonBreaksPrisms ? 0 : toyNumVerts;

		ShadowMarks_Mark(&toyVerts[0].x, corners, reach);
		visionShadows.corners += corners;
		FrameTiming_CountPrismCorners(corners, 0);
		ShadowMarks_MaskAddShare(light, part, reach);
	}

	if (haveCloaked)
	{
		ToyBuildPrisms(light, light, owner, report, true);
		ShadowMarks_Mark(&toyVerts[0].x, HudsonBreaksPrisms ? 0 : toyNumVerts, reach);
		ShadowMarks_MaskAddShare(light, kToyCloakedShadow, reach);
	}
}

// One flare's own mask from all its positions: the first position empties the mask and paints its part, the rest add to it. The flare's colour, strength and cap stay with its true place.
static void ToyPaintFlareFromEveryPositionGL(const float *light, const void *owner, int positions, const float *axes, bool haveCloaked, ToyFrameReport *report, const LightReachBox &reach)
{
	float const part = 1.0f / (float)positions;

	for (int position = 0; position < positions; position++)
	{
		float moved[kToyLightFloats];
		ToyLightAtPosition(light, position, axes, moved);

		ToyBuildPrisms(moved, light, owner, report, false);

		int const corners = HudsonBreaksPrisms ? 0 : toyNumVerts;

		ShadowMarks_Mark(&toyVerts[0].x, corners, reach);
		visionShadows.corners += corners;
		FrameTiming_CountPrismCorners(corners, 0);
		ShadowMarks_MaskPaintFlare(position != 0, part, reach);
	}

	if (haveCloaked)
	{
		ToyBuildPrisms(light, light, owner, report, true);
		ShadowMarks_Mark(&toyVerts[0].x, HudsonBreaksPrisms ? 0 : toyNumVerts, reach);
		ShadowMarks_MaskPaintFlare(true, kToyCloakedShadow, reach);
	}
}

// ToyShadows_DrawWithoutDirect3D: the same pass with any other renderer, through the renderer's own shadow marks; in a run with no
// screen, nothing: the casters are forgotten and every light stays in the game's own lighting.
static void ToyShadows_DrawWithoutDirect3D()
{
	// A run with no screen draws nothing, as Direct3D 9's pass draws nothing on one: the polygons collected for casting are forgotten, and every
	// light stays in the game's own lighting
	if (Headless)
	{
		ToyShadowsLightsByPixel = 0;
		ToyForgetCasters();
		return;
	}

	// With no stencil, or a shader the marks need held, shadows turn off, as Direct3D 9's pass turns them off with no stencil bits
	if (!ToyDepthBufferHasStencil())
	{
		if (ToyShadowsMode)
		{
			LogString("toy-shadows: this renderer can't mark shadows (the line before says why), so shadows stay off");
			ToyShadowsMode = 0;
		}

		ToyShadowsLightsByPixel = 0;
		ToyForgetCasters();
		return;
	}

	bool const volumesThisFrame = ToyShadows_VolumesInThisView();

	// Chosen live lights are ours, from the next frame on, while the view adds them per pixel and the renderer can: as Direct3D 9's pass decides it
	bool const picturesOn = ViewAddsLightsPerPixel() && ToyWorldWasDrawn() && ShadowMarks_PicturesCanRun();

	bool const logThisFrame = (++toyFrame % kFramesBetweenReports) == 0;

	FrameTiming_SetFrameNumber(toyFrame);

	ToyFrameReport report = { toyFrame, toyNumCasters, 0, 0, S_OK, S_OK, S_OK, S_OK, S_OK, 0, 0.0f, 0.0f };
	int64_t const started = Platform_Ticks();
	double const ticksPerSecond = (double)Platform_TicksPerSecond();

	if (logThisFrame)
	{
		static int64_t lastReport = 0;

		if (lastReport)
		{
			report.frameMilliseconds = (float)((double)(started - lastReport) * 1000.0 / ticksPerSecond / (double)kFramesBetweenReports);
		}

		lastReport = started;
	}

	// chosen before this frame's lighting ran: see ToyShadows_ChooseLights
	float lights[kToyMostLights * kToyLightFloats];
	void const *lightOwners[kToyMostLights];
	report.lights = ToyWorldWasDrawn() ? ToyShadows_ChosenLights(lights, lightOwners) : 0;
	EchoSense_NoteFrameLights(lights, report.lights);

	visionShadows.volumesOn = volumesThisFrame;
	visionShadows.lights = report.lights;
	visionShadows.casters = report.casters;
	visionShadows.corners = 0;

	// a frame with no light on the list still has its world turned down, as DimWorldWithNoLights does it
	if (report.lights == 0)
	{
		if (ToyWorldWasDrawn() && ToyShadowsMode == kToyViewFinal && ShadowMarks_Begin())
		{
			ShadowMarks_DimWorld(ToyDimColour());
			ShadowMarks_End();
		}

		if (logThisFrame)
		{
			ToyLogFrame(report);
		}

		ToyShadowsLightsByPixel = picturesOn;
		ToyForgetCasters();
		return;
	}

	float worldAxes[9];
	ToyShadows_WorldAxes(worldAxes);
	StartKeptPrisms(lights, report.lights);

	if (volumesThisFrame)
	{
		MakeShadowReachView();
		polygonsReachKept = ToyShadows_CollectOutOfView(lights, report.lights, worldAxes, &polygonsReachLeftOut);
	}

	// The game caches its render states, so the card's settings are kept and put back. If they can't be, nothing is drawn on this frame.
	if (!ShadowMarks_Begin())
	{
		if (logThisFrame)
		{
			ToyLogFrame(report);
		}

		ToyShadowsLightsByPixel = 0;
		ToyForgetCasters();
		return;
	}

	int litLights = 0;

	for (int light = 0; light < report.lights; light++)
	{
		if (!LightOnListIsDark(&lights[light * kToyLightFloats]))
		{
			litLights++;
		}
	}

	// each light takes a flat share, so that a pixel none of them reach ends up at the full darkness
	float const keepPerLight = powf(1.0f - kToyFullDarkness, 1.0f / (float)(litLights ? litLights : 1));
	uint32_t const flatShare = (uint32_t)((1.0f - keepPerLight) * 255.0f) << 24;
	ToyShadows_CameraPlace(toyCameraInWorld);

	// The pictures' way (see above): first all the lights added up at each pixel, before any light reads that total, as
	// PixelLights_DrawTotal adds them. Which part of the screen each light can reach is worked out here for that, and kept for adding each light.
	bool picturesThisFrame = ShadowMarks_PicturesCanRun();
	LightReachBox lightReach[kToyMostLights];
	bool lightReachesScreen[kToyMostLights];

	// THIS FRAME'S SURFACE PICTURES, drawn here as Direct3D 9's pass draws them, in the views that darken: every light added per pixel reads them. A frame whose pictures can't be drawn takes the
	// flat shadows, as there.
	if (picturesThisFrame)
	{
		bool const darkening = ToyShadowsMode == kToyViewFinal || ToyShadowsMode == kToyViewMask || ToyShadowsMode == kViewNormals;

		picturesThisFrame = darkening && ToyDrawSurfacePicturesGL(worldAxes);
	}

	if (picturesThisFrame)
	{
		for (int light = 0; light < report.lights; light++)
		{
			float const *thisLight = &lights[light * kToyLightFloats];

			lightReachesScreen[light] = LightReach_Box(thisLight[0], thisLight[1], thisLight[2], thisLight[3], zNear, d3d.matProjection._11,
			                                           d3d.matProjection._22, &lightReach[light]);
		}

		report.screensOfTotal = ShadowMarks_LightTotal(lights, report.lights, lightReach, lightReachesScreen);
		FrameTiming_Mark(kStageLightTotal);   // the card's marks, at Direct3D 9's pass's places (added 2026-12-15 for the AvP port)
	}

	// THE MASK, as Direct3D 9's pass clears toyMaskSurface here: with the pictures drawn, each light's shadow is added to a mask (one number for each pixel: how much of its light is blocked), which is softened and
	// multiplied into the screen at the end. A renderer that can't make one takes the flat shadows, as a frame without pictures does.
	bool const maskRoute = picturesThisFrame && ShadowMarks_MaskBegin();
	bool const haveCloaked = toyPolygonsOfKind[kToyCasterCloaked] > 0;

	// every prism this frame is built after this line, for the pictures when the mask is there (see ToyBuildPrisms)
	prismsForPictures = maskRoute;

	bool const viewDrawnHere = ToyShadowsMode != kToyViewEdges && ToyShadowsMode != kToyViewPolygons && ToyShadowsMode != kViewRedVolumes;
	int const lightsThatMark = (volumesThisFrame && viewDrawnHere) ? report.lights : 0;
	int passes = 0;
	int cornersOnlyTheCardDraws = 0;

	for (int light = 0; light < lightsThatMark; light++)
	{
		float const *thisLight = &lights[light * kToyLightFloats];

		captureLightBeingBuilt = light;

		// lights added per pixel are the pictures' way's; a dark light blocks nothing
		if (thisLight[7] == 2.0f || LightOnListIsDark(thisLight))
		{
			continue;
		}

		// a light that can't reach the screen has nothing to do, and one that can only marks and darkens the part it reaches (ToyLightRectangle)
		LightReachBox reach;

		if (!LightReach_Box(thisLight[0], thisLight[1], thisLight[2], thisLight[3], zNear, d3d.matProjection._11, d3d.matProjection._22, &reach))
		{
			continue;
		}

		// a light drawn from several positions, which only the mask can add up (the flat route has one place for every light, as Direct3D 9's has)
		int const positions = maskRoute ? ToyPositionsForLight(thisLight) : 1;

		if (positions > 1)
		{
			ToyShadeFromEveryPositionGL(thisLight, lightOwners[light], positions, worldAxes, haveCloaked, &report, reach, &cornersOnlyTheCardDraws);
			passes += positions;
			continue;
		}

		ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, false);
		cornersOnlyTheCardDraws += numWorldCorners + keptCornersThisPass;

		// break=prisms: a run breaks the shadows on purpose, to see that Hudson's finding really fires. The stencil is still cleared.
		int const corners = HudsonBreaksPrisms ? 0 : toyNumVerts;

		ShadowMarks_Mark(&toyVerts[0].x, corners, reach);
		visionShadows.corners += corners;
		FrameTiming_CountPrismCorners(corners, 0);

		if (maskRoute)
		{
			ShadowMarks_MaskAddShare(thisLight, 1.0f, reach);

			// a cloaked Predator's shadow counts for less: its prisms, marked again, add a quarter
			if (haveCloaked)
			{
				ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, true);
				ShadowMarks_Mark(&toyVerts[0].x, HudsonBreaksPrisms ? 0 : toyNumVerts, reach);
				ShadowMarks_MaskAddShare(thisLight, kToyCloakedShadow, reach);
			}
		}
		else
		{
			ShadowMarks_DarkenMarked(flatShare, reach);
		}

		passes++;
	}

	// the mask multiplied into the screen (softened), and the screen is what is drawn on again. With the volumes off nothing marked the mask, so shadowBlur would give 1 everywhere: it is left out.
	if (maskRoute)
	{
		FrameTiming_Mark(kStageShading);
		ShadowMarks_MaskDrawInto(false);

		if (volumesThisFrame && viewDrawnHere)
		{
			ShadowMarks_MaskApply(ToyShadowsMode == kToyViewMask, (float)ToyShadowsDarkness / 100.0f);
		}

		FrameTiming_Mark(kStageSoftening);
	}

	if (ToyShadowsMode == kToyViewFinal)
	{
		ShadowMarks_DimWorld(ToyDimColour());
		FrameTiming_Mark(kStageDimming);
	}

	// The pictures' way (see above): each light added per pixel comes after the world has been darkened, as ToyAddLight adds it. Its shadows'
	// mask is not drawn yet with any other renderer, so it lights everything in its reach.
	for (int light = 0; picturesThisFrame && light < report.lights; light++)
	{
		float const *thisLight = &lights[light * kToyLightFloats];

		captureLightBeingBuilt = light;

		if (thisLight[7] == 2.0f && !LightOnListIsDark(thisLight) && lightReachesScreen[light])
		{
			// the light's own mask: its prisms marked in the mask's stencil, and white where they are. With the volumes off nothing blocks it anywhere (the mask stays as it was emptied).
			if (maskRoute && volumesThisFrame && viewDrawnHere)
			{
				captureLightBeingBuilt = light;
				ShadowMarks_MaskDrawInto(true);

				int const positions = ToyPositionsForLight(thisLight);

				if (positions > 1)
				{
					ToyPaintFlareFromEveryPositionGL(thisLight, lightOwners[light], positions, worldAxes, haveCloaked, &report, lightReach[light]);
				}
				else
				{
					ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, false);

					int const corners = HudsonBreaksPrisms ? 0 : toyNumVerts;

					ShadowMarks_Mark(&toyVerts[0].x, corners, lightReach[light]);
					visionShadows.corners += corners;
					FrameTiming_CountPrismCorners(corners, 0);
					ShadowMarks_MaskPaintFlare(false, 1.0f, lightReach[light]);

					if (haveCloaked)
					{
						ToyBuildPrisms(thisLight, thisLight, lightOwners[light], &report, true);
						ShadowMarks_Mark(&toyVerts[0].x, HudsonBreaksPrisms ? 0 : toyNumVerts, lightReach[light]);
						ShadowMarks_MaskPaintFlare(true, kToyCloakedShadow, lightReach[light]);
					}
				}

				ShadowMarks_MaskDrawInto(false);
			}

			ShadowMarks_AddLight(thisLight, lightReach[light]);
		}
	}

	FrameTiming_Mark(kStageAddingLights);
	ShadowMarks_End();

	report.passes = passes;
	report.milliseconds = (float)((double)(Platform_Ticks() - started) * 1000.0 / ticksPerSecond);
	ShadowLights_NoteFrame(report.frame, passes, report.milliseconds);

	if (logThisFrame)
	{
		ToyLogFrame(report);

		char line[300];

		if (cornersOnlyTheCardDraws > 0)
		{
			snprintf(line, sizeof(line), "toy-shadows: frame %d: %d corners of prisms not drawn: they come from the card's store, which only Direct3D 9 draws",
			         toyFrame, cornersOnlyTheCardDraws);
			LogString(line);
		}

		if (!viewDrawnHere)
		{
			snprintf(line, sizeof(line), "toy-shadows: the %s view is drawn with Direct3D 9 only, so nothing is marked or darkened here", kToyViewNames[ToyShadowsMode]);
			LogString(line);
		}
	}

	ToyShadowsLightsByPixel = picturesOn;
	ToyForgetCasters();
}
#endif   // !USE_D3D9
