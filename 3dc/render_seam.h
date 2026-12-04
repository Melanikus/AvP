// render_seam.h: the seam between the game and what draws it, the first piece of separating the game from its renderer. Written
// 2026-12-03 for the AvP port.
//
// WHAT IT IS. Each frame the game fills its render lists (RenderList.h): for every polygon, which picture, how see-through, how its
// picture is filtered and wrapped, and which corners. Until now RenderList::Draw handed those straight to Direct3D 9. Here a list can go
// through a seam instead: a short list of things any renderer can be asked for (RenderBackend, below). Behind it are a Direct3D 9
// renderer written afresh (render_seam.cpp), and a renderer that draws nothing, for a game with no screen, such as a dedicated server.
// An OpenGL renderer would be a third.
//
// THE OLD ROUTE STAYS, AS THE REFERENCE. RenderList::Draw's own body is not changed. Its first line asks RenderSeam_TakeTheDraw whether
// the seam takes this draw; without the switches below, the answer is always no, and the list is drawn exactly as before.
//
// THE SWITCHES (each needs -dev):
//   -rendernew          the lists go through the seam's Direct3D 9 renderer instead of the old route
//   -rendercompare=N    frame N's lists are drawn both ways, the old route and the seam, each into a picture of its own from the same
//                       starting state, and every pixel is compared (render_compare.cpp). The log says how many differ, by how much and
//                       where, and the pictures are saved, with one showing the difference. Zero is the bar.
//   -rendercompareevery=K  every Kth frame is compared as well. Its pictures are kept only when a pixel differs, so a long run doesn't
//                       fill the disk; the log has a line for every list of every frame compared.
//   -renderfixedtime    every frame counts as 16 ms, whatever the clock says, and the random numbers start from the same number every
//                       run: so two runs of the same level reach the same frame with the same world, for comparing whole screens
//   -renderscreenat=N, -renderscreenevery=K  the finished screen of frame N, or of every Kth frame, is saved just before it's shown,
//                       as render-screen-f<frame>-<old or seam>.png, to compare across two runs (old route against -rendernew)
//   -renderdropcheck    the seam leaves out every other polygon, so the compare must find a difference. A compare that has never found
//                       one hasn't shown that it can (the same reason as static_frame.cpp's -staticcomparedrop).
//
// WHAT TAKES THE OLD ROUTE STILL. The level editor's own drawing modes (Untextured, the No Textures fill, its lines, the wire frame) and
// Relief's heights: the seam doesn't know them yet, so those draws always take the old route.

#ifndef RENDER_SEAM_H
#define RENDER_SEAM_H

#include <stdint.h>
#include "renderer.h"       // texID_t
#include "renderStates.h"   // TRANSLUCENCY_TYPE, FILTERING_MODE_ID, TEXTURE_ADDRESS_MODE
#include <windows.h>        // RECT

class VertexBuffer;
class IndexBuffer;
class VertexDeclaration;
class RenderList;

// What any renderer is asked for, to draw one render list. It never looks at the game: the list's walk (RenderList::DrawThroughSeam,
// render_seam.cpp) reads the list and asks for these, one after another, in the list's order.
class RenderBackend
{
public:
	virtual ~RenderBackend() {}

	// Before a list: the layout of its corners, the corners, and the order they're joined in
	virtual void BeginList(VertexDeclaration &layout, VertexBuffer &corners, IndexBuffer &order) = 0;

	// Forget the depth of everything drawn so far (the list's own command, for what must always be in front, like the gun)
	virtual void ClearDepth() = 0;

	// Whether what's drawn next writes its depth
	virtual void SetDepthWrites(bool on) = 0;

	// The picture on a stage
	virtual void SetPicture(uint32_t stage, texID_t picture) = 0;

	// How what's drawn next mixes with what's there. solidsBlend is the game's own choice for its cheat modes that blend even solid
	// polygons (TRIPTASTIC, MOTIONBLUR): the game says so, and the renderer never looks at the game to find out.
	virtual void SetSeeThrough(enum TRANSLUCENCY_TYPE mode, bool solidsBlend) = 0;

	// How a stage's picture is filtered between its pixels, and what happens past its edge
	virtual void SetFiltering(uint32_t stage, enum FILTERING_MODE_ID filtering) = 0;
	virtual void SetWrapping(uint32_t stage, enum TEXTURE_ADDRESS_MODE wrapping) = 0;

	// Triangles: their corners' numbers start at startIndex in the list's order, three to a triangle, over the list's cornerCount corners
	virtual void DrawTriangles(uint32_t cornerCount, uint32_t startIndex, uint32_t triangles) = 0;

	// After a list: the card is left exactly as it was before BeginList, which is what the old route's own record of it says
	virtual void EndList() = 0;

	// WHOLE-SCREEN PASSES: one of the game's shader pairs drawn over the whole screen, or the part the scissor leaves, reading pictures
	// the frame made. The per-pixel lights are made of these (pixel_lights.cpp). Unlike a list, a pass leaves the card as each request
	// set it, as the code around these passes expects. A picture here is the renderer's own: a Direct3D 9 texture or surface for that one.
	virtual void ScreenTarget(void *surface) = 0;                      // draw into this picture from now on
	virtual void ScreenClear() = 0;                                    // empty the picture drawn into
	virtual void ScreenShader(effectID_t effect) = 0;                  // the game's shader pair to draw with
	virtual void ScreenConstants(uint32_t first, const float *values, uint32_t count) = 0;   // count registers of 4 numbers each, from first
	virtual void ScreenPicture(uint32_t sampler, void *picture) = 0;   // read exactly, pixel for pixel, held at its edges
	virtual void ScreenStopReading(uint32_t samplers) = 0;             // samplers 0 to samplers - 1 read nothing any more
	virtual void ScreenState(bool onMarksOnly, bool adding) = 0;       // no depth; only the pixels the stencil marked; added on top
	virtual void ScreenScissorOn(bool on) = 0;
	virtual void ScreenScissorPart(const RECT &part) = 0;
	virtual long ScreenRectangle() = 0;                                // the rectangle itself; the card's answer (an HRESULT)
};

// The Direct3D 9 renderer behind the seam, and the one that draws nothing
RenderBackend &RenderSeam_Direct3D9();
RenderBackend &RenderSeam_Nothing();

// The switches above, read once at the start (winmain.cpp)
extern bool RenderSeam_New;          // -rendernew
extern int  RenderSeam_CompareFrame; // -rendercompare=N; 0 when there's no compare
extern int  RenderSeam_CompareEvery; // -rendercompareevery=K; 0 when there's none
extern bool RenderSeam_DropCheck;    // -renderdropcheck
extern bool RenderSeam_FixedTime;    // -renderfixedtime
extern bool RenderSeam_DropSurface;  // -renderdropsurface: the surface pass through the seam leaves out every other polygon (its own check)
extern bool RenderSeam_DropLight;    // -renderdroplight: the lights' total through the seam leaves out every other light (their own check)
extern int  RenderSeam_ScreenAt;     // -renderscreenat=N; 0 when there's none
extern int  RenderSeam_ScreenEvery;  // -renderscreenevery=K; 0 when there's none

// Called first thing in FlipBuffers (d3_func.cpp): saves the finished screen when -renderscreenat or -renderscreenevery asks for this frame
void RenderSeam_ScreenBeforeItsShown();

// THE SIM'S DRAWING, MEASURED (-rendertickdraws=N): while the sim's tick runs (UpdateGame, winmain.cpp), RenderSeam_InTheTick is true,
// and every render list item added then is counted by the list and the address that added it. At frame N the log says the table, each
// place as AvPx.exe+offset, the same form as a crash line, to be named with the build's AvPx.map. That is the drawing the sim does
// itself, which the split has to move out of the tick.
extern bool RenderSeam_InTheTick;
extern int  RenderSeam_TickDrawsAt;   // -rendertickdraws=N; 0 when not counted
extern bool RenderSeam_TickDrawsCheck; // -rendertickdrawscheck: every item is counted, tick or not (the count's own control)
void RenderSeam_NoteATickDraw(const char *list, void *caller);

// THE RANDOM NUMBERS DRAWN OUTSIDE THE TICK (-renderrandomdraws=N): each FastRandom and SeededFastRandom draw made while the tick isn't
// running is counted by the place that drew it, and the table is said at frame N with the list draws, as "random". A draw there moves
// the sim's own random numbers from the drawing side, which a game with no screen would never do.
extern int RenderSeam_RandomDrawsAt;   // -renderrandomdraws=N; 0 when not counted

// THE SIM'S STEP AFTER THE TICK (winmain.cpp, right after UpdateGame and the sim's checksum, before anything is drawn): what the sim
// does there with these switches, instead of inside the drawing. Nothing draws a random number between that step and where these used
// to run, so the random numbers come in the same order.
//   -renderroomsinthetick   the rooms in play and the things in them (AllNewModuleHandler, and DoObjectVisibilities through it), which
//                           AvpShowViews decided (view.cpp)
//   -renderwaterinthetick   every water of the level checked for what's in it (CheckForObjectsInWater: fires out, flares float, the
//                           player in water, ripples), every frame, by D3D_WaterInTheTick (d3d_render.cpp), instead of only the water
//                           the drawing shows. A behaviour change, on purpose: a server, which shows nothing, must do the same
//   -renderwaterwrong=F     its control: from frame F the step checks each water 100,000 units too high, so nothing is in it
//   -renderroomswrong=F     its control: from frame F the step decides them, then empties the list of rooms in view and runs the
//                           visibility pass again, so everything goes far, which the compares must find
//   -renderlightsinthetick  where every light of every thing in play is (UpdateObjectLights, view.cpp) set by the sim's step, and
//                           the short-lived lights (a muzzle flash, a fire's glow) freed by the step BEFORE the tick
//                           (LightBlockDeallocation), not at the end of the drawn frame. The sim reads both: the light at the player
//                           sets the marines' aim at him and how soon he's spotted (CurrentLightAtPlayer, player.cpp), and a marine's
//                           lamp follows the light where he stands (bh_marine.cpp). It brings -renderroomsinthetick with it: the lights
//                           follow the things in play, which the rooms decide. The drawing keeps the lights that only show: a burning
//                           thing's glow (made after the tick and freed before the next, so the sim never sees it), the light elements
//                           (no light level reads them) and the alien's teeth. Neither part draws a random number
//   -renderlightswrong=F    its control: from frame F the step puts every light 100,000 units above its thing
extern bool RenderSeam_RoomsInTheTick;
extern int  RenderSeam_RoomsWrongFrom;
extern bool RenderSeam_WaterInTheTick;
extern int  RenderSeam_WaterWrongFrom;
extern bool RenderSeam_LightsInTheTick;
extern int  RenderSeam_LightsWrongFrom;

// -renderextradraws=N: N more random numbers drawn as each frame's drawing starts (winmain.cpp), the check for -renderownrandom: without
// the drawing's own ring they come from the sim's and must change the sim; with it, they must not
extern int  RenderSeam_ExtraDrawingDraws;

// -renderskipdrawing: the frame isn't drawn. After the tick and the sim's steps, only the local player's part of AvpShowViews runs
// (AvpShowViews_TheLocalPlayersPart, view.cpp: the camera, the view's numbers, the list of things in view, the alien bite's zoom, the
// player's weapon and its lights), and MaintainHUD not at all. The split's proof: a game that draws nothing must play the same as one
// that draws, so the sim checksum of such a run against a drawn one names whatever the drawing still does for the sim. The local
// player's part stays because it's the client's own view, which aims his gun; a dedicated server has no local player.
extern bool RenderSeam_SkipDrawing;

// -rendermodelsinthetick: every animated model's update (timer, keyframes, delta sequences, places) once a frame in the sim's step after
// the tick (HModels_UpdateInTheSimStep, hmodel.cpp), not only from the drawing, and a severed part's gore spray with it, never in the
// drawing. A BEHAVIOUR CHANGE where 1999 differed by view: a model in a room out of the camera's view got its timer only, and now gets
// its delta keyframes, places and gore spray too; keyframe sounds come from the step. -rendermodelswrong=F, its control: from frame F
// every model's update runs twice.
extern bool RenderSeam_ModelsInTheTick;
extern int  RenderSeam_ModelsWrongFrom;

// -renderparticlesinthetick: the effects' update once a frame in the sim's step after the tick, right after the models
// (Particles_UpdateInTheSimStep, particle.cpp; Decals_Grow, decal.cpp), and only their drawing left in MaintainHUD and the view: the
// particles' move and age, the move the drawing gave the particles it drew, the ripples, the scent trails' fading, the explosions'
// spreading and the decals' growth. The game reads particles: an alien's blood burns, flames and flechettes hurt (ParticleDynamics),
// the gore spray stops while there are 500 blood particles (desync row 13), and a rubber duck rides the ripples. A BEHAVIOUR CHANGE
// where 1999 differed by view: a particle out of the camera's view now falls, splashes and burns too, and their random numbers come
// from the sim's ring (the drawing's own, with -renderownrandom, before). Before this is ever the default, a gameplay call: off-screen
// acid blood and flames now burn and hurt, as they always should have. Left: what only the drawing makes (rain) stays there.
// -renderparticleswrong=F, its control: from frame F no particle ages, so none goes.
extern bool RenderSeam_ParticlesInTheTick;
extern int  RenderSeam_ParticlesWrongFrom;

// -rendergunintick: the marine player's gun worked out in the local player's part of the view (MarineGun_InThePlayersPart,
// weapons.cpp, from AvpShowViews and AvpShowViews_TheLocalPlayersPart, view.cpp), right after his weapon has acted, and only its
// drawing left in the HUD. The gun's model (its timer, the keyframe flags a shotgun or a rifle throws its spent case on, the
// muzzle's place a flame starts from) was worked out only as the HUD drew it, so a game that drew nothing froze it, and a shot
// started from wherever the muzzle last was (desync row 14). And the HUD placed the gun again before drawing it, which fired a
// "late" weapon (the flamethrower) a second time: two shots in a drawn frame, one with nothing drawn (desync row 15). Both now
// happen here, two shots a frame either way, as a drawn game always had (row 15's ruling of 2026-12-03). A drawn game plays as it
// did. Only the marine's gun: the Predator's and the Alien's are still worked out as they are drawn. The models' update must be in
// the sim's step too (it turns -rendermodelsinthetick on), so the drawing only draws the model. -rendergunwrong=F, its control:
// from frame F the gun's model is worked out twice a frame.
extern bool RenderSeam_GunInTheTick;
extern int  RenderSeam_GunWrongFrom;

// -renderplayerrandom: the local player's part of the view (his weapon acting, the lights it made, and with -rendergunintick his gun's
// model and second shot: ThePlayersWeaponActs, view.cpp) draws its random numbers from the sim's rings (FastRandom_SimsTurn,
// fast_random.h), in AvpShowViews and AvpShowViews_TheLocalPlayersPart alike. With -renderownrandom it drew from the drawing's ring,
// which starts again each frame and which the drawing draws from first (in a drawn frame only, a burning thing's glow), so a drawn
// frame and one with nothing drawn gave his shots' flames and his gun's fidgets different numbers (desync row 17).
// -renderplayerrandomwrong=F, its control: from frame F one more number is drawn from the sim's ring there, each frame.
extern bool RenderSeam_PlayerRandom;
extern int  RenderSeam_PlayerRandomWrongFrom;

// -renderfireinthetick: a burning thing's fire made in the sim's step after the tick, after the effects (Fire_UpdateInTheSimStep, sfx.cpp),
// for every burning thing in play, drawn or not, and the drawing makes none: its glow (a light, LFX_OBJECTONFIRE) for every burning
// thing, as the drawing's UpdateRunTimeLights gave it; its flames and smoke (HandleSfxForObject) for every burning thing the drawing
// would draw (not the player himself, not one marked not visible), a model's for each part, as the drawing made them for each part it
// drew. The drawing made them only in a drawn frame and only for what it drew: a part out of the camera's view, or drawn smaller far off,
// made none. The fire particles don't hurt, but they are the game's: the step moves them from the sim's ring, and they take places in
// the effects' list that a flame that hurts needs, so a burning marine drawn and one not drawn played differently (desync row 16). A
// BEHAVIOUR CHANGE where 1999 differed by view: a burning thing out of view burns too. And not by this machine's detail setting: a part
// makes fire by the default setting's threshold on every machine (AlienEnergyViewThreshold 0; desync row 18). The models' and the lights' updates must be in the step
// too (it turns -rendermodelsinthetick and -renderlightsinthetick on). -renderfirewrong=F, its control: from frame F no fire is made.
extern bool RenderSeam_FireInTheTick;
extern int  RenderSeam_FireWrongFrom;

// -renderroomsofeveryplayer: the rooms in play are every player's, the same on every machine, not this machine's player's alone (desync
// row 20). In 1999 a machine played the rooms its own camera saw (2), and the host also a remote player's while an alien (in co-op, any
// NPC the host runs) was in his sight (1), so two machines whose players stood in different rooms played different rooms: a crate falls, a generator sparks, a burning thing
// burns, a model moves on one and not on the other. With it the sim's step marks every other player's room and the rooms seen from it
// (3), from where this machine has him (his ghost's room), and the game takes a 3 as a 2 (Module_SeenByAPlayer, module.h: a burning
// thing's fire, the models' update, the AI module around a seen room); the drawing still draws the 2s alone. It brings
// -renderroomsinthetick with it. A BEHAVIOUR CHANGE where 1999 differed by machine: what any player sees is in play on every machine,
// and on the host a far alien no longer moves into a room any player sees (1999: only while one of its NPCs was in his sight). LEFT: each
// machine has the other players a network trip late, so while one goes through a doorway two machines differ for a few frames. A near
// thing's light in those rooms can reach a drawn thing in range, as a 1 room's always could; the placed lights stay the camera's (2).
//   -renderroomsofeveryplayerwrong=F  its control: from frame F the step marks this machine's player's rooms alone again, as in 1999
//   -renderanotherplayerin=N          a test: on one PC, room N (the module's number) is another player's, without a network game. It
//                                     brings -renderroomsinthetick, so a run with it and without the switch plays 1999's rooms (RED)
// With the switch or the test on, every 300 frames the log says the rooms (Module_SayTheRooms, module.h).
extern bool RenderSeam_RoomsOfEveryPlayer;
extern int  RenderSeam_RoomsOfEveryPlayerWrongFrom;
extern int  RenderSeam_AnotherPlayerIn;
void RenderSeam_SimStepAfterTheTick();

// THE SIM'S STEP BEFORE THE TICK (winmain.cpp, right before UpdateGame): with -renderlightsinthetick, the last frame's short-lived
// lights are freed there
void RenderSeam_SimStepBeforeTheTick();
void RenderSeam_NoteARandomDraw(const char *ring, void *caller);

// The clock the shoulder lamps flicker by, in seconds (ShoulderLamp_Flicker): the wall clock, as always, or with -renderfixedtime the
// game's frames at 16 ms each, so that two runs flicker alike
double RenderSeam_FlickerSeconds();

// RenderList::Draw's first question. True when the seam has drawn the list itself, and Draw must do nothing more. part is a
// RenderList::Part, and declarationWithHeights is Draw's own.
bool RenderSeam_TakeTheDraw(RenderList &list, int part, VertexDeclaration *declarationWithHeights);

// RenderList::DrawOpaqueAgain's first question, with its own arguments: true when the seam drew the pass. Only the game's own forward
// pass, with -rendernew; the editor's passes (onlyTinted, onlyTextured) and the backwards one (a compare's) take the old route.
bool RenderSeam_TakeTheOpaqueDraw(RenderList &list, VertexDeclaration *declaration, bool withRelief, bool withHeight, bool backwards,
	bool onlyTinted, bool onlyTextured);

// The compare (render_compare.cpp): draws this list both ways into pictures of their own, compares them, and puts the card back as it was
void RenderSeam_CompareTheList(RenderList &list, int part);

// Draws a list by RenderList::Draw's own body, the old route, whatever the switches say (for the compare)
void RenderSeam_DrawTheOldWay(RenderList &list, int part);

// The old route's own record of the card's settings, kept and put back around the compare's drawing (d3_func.cpp). One record is kept at a
// time.
void R_KeepTheStateRecord();
void R_PutBackTheStateRecord();

// The game's own answer: whether its cheat modes now draw even solid polygons blended (TRIPTASTIC, MOTIONBLUR; d3_func.cpp)
bool R_SolidsBlendForTheCheats();

// Whether the seam can draw what the game is drawing now (the level editor's own modes, and Relief's heights, take the old route)
bool RenderSeam_CanDrawNow(VertexDeclaration *declarationWithHeights);

#endif
