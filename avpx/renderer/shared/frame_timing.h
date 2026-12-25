// How long each part of a frame takes, on the graphics card and on the processor. Written 2026-11-04 for the AvP port.
// See frame_timing.cpp for how it works. None of this waits for the card, so it's cheap enough to leave on.

#ifndef FRAME_TIMING_H
#define FRAME_TIMING_H

#ifdef USE_D3D9
#include <d3d9.h>
#else
// No Direct3D here: the card's device is named so that the declarations below read, and nothing more (modified 2026-12-15 for the AvP port)
struct IDirect3DDevice9;
// LPDIRECT3DDEVICE9: Direct3D 9's name for a pointer to the device, named here only.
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
	kNumFrameStages
};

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
// FrameTiming_SetPolygonsCollected: the polygons this frame gathered.
void FrameTiming_SetPolygonsCollected(int polygons);
void FrameTiming_SetFrameNumber(int frame);   // the number the shadow pass's reports and the tag on the screen use for this frame
int FrameTiming_FrameNumber();                // this frame's number as the log gives it (added 2026-12-05 for the AvP port)
// FrameTiming_CountPlacesChanged: places changed this frame.
void FrameTiming_CountPlacesChanged(int places);
// FrameTiming_CountKeptGroupsMade: one more group of kept prisms made this frame.
void FrameTiming_CountKeptGroupsMade();

// Says whether this is the first time this texture has been used. The first use of a texture is when the card gets its copy of it.
bool FrameTiming_TextureIsNew(uint32_t texture);
// FrameTiming_NoteNewTexture: a texture used for the first time, with its bytes.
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
	kNumProcessorStages
};

// Counts the time from here to the end of the block as this stage.
class ProcessorStageClock
{
public:
	explicit ProcessorStageClock(ProcessorStage stage);   // starts timing a part of the frame
	// Adds the time since it started to its part.
	~ProcessorStageClock();

private:
	ProcessorStage stage;
	int64_t started;
};

#endif
