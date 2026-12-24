// How long each part of a frame takes, on the graphics card and on the processor. Written 2026-11-04 by Melanikus for the AvP port.
// See frame_timing.cpp for how it works. None of this waits for the card, so it's cheap enough to leave on.

#ifndef FRAME_TIMING_H
#define FRAME_TIMING_H

#ifdef USE_D3D9
#include <d3d9.h>
#else
// No Direct3D here: the card's device is named so that the declarations below read, and nothing more (modified 2026-12-15 for the AvP port)
struct IDirect3DDevice9;
typedef struct IDirect3DDevice9 *LPDIRECT3DDEVICE9;
#endif
#include <stdint.h>

// The parts of a frame on the card. Marking one says that everything the card has done since the last mark belongs to it.
enum FrameStage
{
	kStageScene,            // the solid polygons and decals
	kStageSurfacePictures,  // the second draw of the solid polygons, into the pictures
	kStageLightTotal,
	kStagePrismsSent,       // shadow prisms sent to the card this frame
	kStagePrismsKept,       // shadow prisms already on the card
	kStageClearing,         // clearing the stencil, before each pass
	kStageShading,          // putting each light's share into the mask
	kStageSoftening,        // blurring the mask and applying it
	kStageDimming,
	kStageAddingLights,
	kStageWater,            // AvPx's water on the card (AvPxWater_DrawOnCard), alone. Added 2026-12-05 for the AvP port
	kStageAfter,            // glass, particles, the weapon and the display
	// AVPX'S WEATHER ON THE CARD, one stage for each call of d3d_render.cpp's last drawing (added 2026-12-24 for the AvP port; each mark follows its call, so the time of a call is the one
	// before its mark). The two snow alpha test calls that stand between them belong to the stage whose mark follows them: the one that paints the level red to the flood and snow's,
	// the one that keeps the frame to the height fog's
	kStageWeatherStep,      // the card's step of the build-up (AvPxSnowCard_Step): its passes, below, are inside it
	kStageFloodSnow,        // the flood, the snow and the bridge strips (AvPxFloodSnow_DrawOnCard)
	kStageHeightFog,        // the height fog (HeightFog_DrawOnCard)
	kStageRain,             // the rain (AvPxRain_DrawOnCard)
	kStageDrips,            // the drips (AvPxDrips_DrawOnCard)
	kStageCardCheck,        // the corner view that checks the card's snow (AvPxSnowCard_DrawCheck)
	// AND ONE FOR EACH PASS OF THE CARD'S STEP (snow_card_draw.cpp Pass), marked after the pass's draw. A pass the step runs several times a frame (its steps a sixtieth of a second each)
	// adds up under its one stage. The step's own time is the sum of these and what lies between them
	kStagePassPairs,
	kStagePassFlux,
	kStagePassFall,
	kStagePassLips,
	kStagePassShed,
	kStagePassDoors,
	kStagePassRead,
	kStagePassFlow,
	kStagePassWaves,
	kStagePassTrail,
	kStagePassSeed,
	kNumFrameStages
};

// The name of a stage as the log says it, or null for a number that is no stage (so a stage added to the list above with no name here is found by the test that walks both)
char const *FrameTiming_StageName(int stage);

// THE PLACES FOR MARKS A TIMED FRAME HAS: kFrameTimingMostMarks, the first taken by the frame's start. One is always left for the end of the frame: since 2026-12-05 a frame has a second kStageAfter mark,
// before AvPx's water, and two of them could otherwise both take the last place. A mark past the places is refused, and counted (the log's card lines say how many), because its time would go
// under whichever mark came next
int const kFrameTimingMostMarks = 300;

// Whether a mark of this stage may take the next place, when this many are used
inline bool FrameTiming_MarkPlaceFree(int used, FrameStage stage)
{
	return used < kFrameTimingMostMarks && (used < kFrameTimingMostMarks - 1 || stage == kStageAfter);
}

// Starts a frame, after the scene has begun. Most frames this only asks whether any answers have come in.
void FrameTiming_StartFrame(LPDIRECT3DDEVICE9 device);

// On a frame being timed, says that what the card has done since the last mark belongs to this stage. On any other frame it does nothing.
void FrameTiming_Mark(FrameStage stage);

// Ends the card's half of the frame, before the frame is shown.
void FrameTiming_EndFrame();

// Ends the frame for the processor, once the frame has been shown. A frame that took too long goes in the stall list, and every so often the averages
// and that list go to the log.
void FrameTiming_FrameShown();

// Writes the stall list to the log now, so that the last of a level isn't lost when it ends.
void FrameTiming_WriteStalls();

// How slow a frame has to be to go in the stall list. The game keeps 33 ms; a program whose frames are slower by nature asks for more (added
// 2026-12-14 for the AvP port; frame_timing.cpp says why). Never under 33.
void FrameTiming_SetStallMilliseconds(float milliseconds);

// What a stall's entry says about its frame.
void FrameTiming_SetRoom(const char *room);
void FrameTiming_SetPolygonsCollected(int polygons);
void FrameTiming_SetFrameNumber(int frame);   // the number the shadow pass's reports and the tag on the screen use for this frame
int FrameTiming_FrameNumber();                // this frame's number as the log gives it (added 2026-12-05 for the AvP port)
void FrameTiming_CountPlacesChanged(int places);
void FrameTiming_CountKeptGroupsMade();

// Says whether this is the first time this texture has been used. The first use of a texture is when the card gets its copy of it.
bool FrameTiming_TextureIsNew(uint32_t texture);
void FrameTiming_NoteNewTexture(const char *name, uint32_t bytes);

// Notes that this effect is being used. Its first draw is when a driver may finish building it.
void FrameTiming_NoteEffectUsed(uint32_t effect, const char *name);

// Counts how many shadow prism corners a frame draws, of each kind. Only a frame being timed keeps them, to go with its times.
void FrameTiming_CountPrismCorners(int sent, int kept);

// Counts the vertices the game's own lists held when they were drawn.
void FrameTiming_CountMainVertices(int vertices);

// Counts one indexed draw of the game's own lists. The scene and the surface pictures each make their own, and shadow draws aren't counted here.
void FrameTiming_CountDraw();

// A frame with other marines' lamp beams: how many, how many walls were kept for them, and how many there wasn't room for. See kshape.cpp.
void FrameTiming_CountLampBeams(int beams, int wallsKept, int wallsLeftOut);

// Gives back what's held on the graphics card, which has to go whenever the device resets.
void FrameTiming_Release();

// THE CARD'S CLOCK WITHOUT DIRECT3D 9 (added 2026-12-15 for the AvP port). Direct3D 9's own queries are asked in frame_timing.cpp itself. Any other
// renderer answers these four, and frame_timing.cpp asks them at the same marks: OpenGL's renderer with its time queries (render_gl.cpp), and the
// renderer that draws nothing with "no clock" (render_null_headless.cpp). None of them ever waits for the card.
#ifndef USE_D3D9
bool CardClock_Make(int count);                         // makes this many places for a time; false if this card can't give one, and then nothing is timed
void CardClock_Mark(int place);                         // puts a "note the time" job in the card's list, for this place
int CardClock_Read(int place, uint64_t *nanoseconds);   // 1: the time is here, in nanoseconds; 0: not yet, ask again next frame; -1: it never will be
void CardClock_Release();                               // gives the places back, before the card's context goes
#endif

// The parts of a frame on the processor. They can overlap: a level drawn inside the drawing counts in both.
enum ProcessorStage
{
	kProcessorShapes,       // turning, lighting and writing out each shape's polygons
	kProcessorLocks,        // opening and closing the lists of vertices
	kProcessorDrawing,      // handing the lists to the card, the shadow pass included
	kProcessorShadowPass,   // the shadow pass alone
	kProcessorPresent,      // waiting to show the frame: for the card to catch up, and for the screen
	kProcessorStateBlock,   // saving and putting back all the card's settings around the shadow pass, which is part of that pass
	kProcessorBeginScene,   // starting a frame. A driver that's holding a frame back to match the screen can wait here and not in present
	kProcessorGame,         // the game itself: animation, movement, what everything does
	kProcessorMessages,     // what Windows has to say, and anything else at the top of the loop
	kProcessorViews,        // working out what's on screen. Shapes are part of this
	kProcessorHud,          // the display, and looking after the music
	kProcessorMenus,        // the menus, which are asked every frame
	kProcessorEndScene,     // finishing a frame
	kProcessorLampBeams,    // the beams of other marines' lamps: working out their shapes, and handing them to the card. Part of the drawing
	kProcessorLog,          // handing lines to the log. It should never be more than a moment: see logString.cpp
	// AVPX'S WEATHER ON THE PROCESSOR (added 2026-12-24 for the AvP port): the build-up's own step, in the game's update, and the six calls of the last drawing, each of which is part of the
	// drawing
	kProcessorBuildUpStep,  // AvPxBuildUp_Step: the water and snow build up, run off and fall, by this frame's time (game.cpp)
	kProcessorCardStep,     // AvPxSnowCard_Step: what the card's step sends and asks of the card, passes and stamps
	kProcessorFloodSnow,    // AvPxFloodSnow_DrawOnCard
	kProcessorHeightFog,    // HeightFog_DrawOnCard
	kProcessorRain,         // AvPxRain_DrawOnCard
	kProcessorDrips,        // AvPxDrips_DrawOnCard
	kProcessorCardCheck,    // AvPxSnowCard_DrawCheck
	// THE PIECES OF THE LEVEL'S MAKING (added 2026-12-24 for the AvP port), each where game.cpp's StartGame calls it, so the first frame's stall can be told piece by piece. They run before the first frame,
	// outside every other clock, and their time is written by the stall list at the frame that follows (the stall's "making" line). What each call does inside (the build-up's fine open mask and
	// taper, the snow's ground, the rain's overlap rule and drops) keeps its own "made in" line in the log
	kProcessorMakeAll,        // the whole of StartGame, the pieces below and everything else it does
	kProcessorMakeAlienWays,  // AlienWays_LevelStart: the map, and the grid it asks for
	kProcessorMakeRoofs,      // AvPxRain_BuildRoofs: the rain's roof maps, the sky and the doors
	kProcessorMakeBuildUp,    // AvPxBuildUp_Make: the weather's map, its floors and its card inputs
	kProcessorMakeSkyVolumes, // AvPxSkyVolumes_Build
	kProcessorMakeSnowCut,    // AvPxSnowCut_Make: the exact cut of the snowed ground
	kProcessorMakeFloodSnow,  // AvPxFloodSnow_MakeOnCard: the flood's and the snow's ground, light and pictures
	kProcessorMakeRain,       // AvPxRain_MakeOnCard: the rain's drops on the card
	kProcessorMakeWater,      // AvPx's water: its edges, its stream and the look under it
	kProcessorAlienWaysFrame, // AlienWays_Frame, each frame: where the grid asked for at the start may be finished
	kNumProcessorStages
};

// The stages from these on are the weather's, and from these on the level's making (they follow each other in the enum above)
int const kFirstWeatherProcessorStage = kProcessorBuildUpStep;
int const kFirstMakingProcessorStage = kProcessorMakeAll;

// The name of a processor stage as the log says it, or null for a number that is no stage
char const *FrameTiming_ProcessorStageName(int stage);

// A frame being timed: the stream's curtains were drawn, in one draw of this many triangles (flood_snow_draw.cpp). Any other frame it does nothing. The weather's card line says how many draws and
// triangles the frame had, since a curtain's time is inside the flood and snow stage and the pictures can hide a curtain that is drawn
void FrameTiming_CountCurtainDraw(int triangles);

// A frame being timed: one more of the card's passes was drawn (snow_card_draw.cpp Pass). Any other frame it does nothing. The log's line says how many a frame had
void FrameTiming_CountWeatherPassDrawn();

// Counts the time from here to the end of the block as this stage.
class ProcessorStageClock
{
public:
	explicit ProcessorStageClock(ProcessorStage stage);
	~ProcessorStageClock();

private:
	ProcessorStage stage;
	int64_t started;
};

#endif
