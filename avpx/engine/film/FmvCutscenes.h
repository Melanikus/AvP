// Modified 2026-11-04 for the AvP port:
//   says what size a video screen's picture has to be
// Modified 2026-11-06 for the AvP port:
//   whatever is called for each frame of a film can stop it, as a key would
//   something can be done for each frame of a film
// Modified 2026-12-01 for the AvP port:
//   a video screen's frame is copied into its texture only when every row fits (FMVTexture_CopyFrame)
#ifndef _fmvCutscenes_h_
#define _fmvCutscenes_h_
#define HAVE_STRUCT_TIMESPEC

#include "3dc.h"
#include "module.h"
#include "strategy_def.h"
#include "TextureManager.h"


// One video screen of a level: its texture and size, the film it plays, its volume, whether it plays a film that a Message asks for, the message number, and the buffer its picture is copied into.
typedef struct FMVTEXTURE
{
	texID_t    textureID;
	uint32_t   width;
	uint32_t   height;
	int32_t    fmvHandle;
	int        SoundVolume;
	int        IsTriggeredPlotFMV;
	bool       StaticImageDrawn;
	int        MessageNumber;
	uint8_t    *RGBBuffer;

} FMVTEXTURE;

// variables
extern uint32_t NumberOfFMVTextures;
#define MAX_NO_FMVTEXTURES 10

// How wide and tall a video screen's picture has to be. Its RGBBuffer is made for this size in SetupFMVTexture, and every picture the stock game has is this size.
const uint32_t kFMVTextureSize = 128;

// A VIDEO SCREEN'S FRAME COPIED INTO ITS TEXTURE (2026-12-01). UpdateFMVTexture (d3d_render.cpp) locks the screen's texture
// and calls this. `frame` is the screen's RGBBuffer: width x height texels of 4 bytes each, and SetupFMVTexture makes it kFMVTextureSize square. `surface` is
// the locked texture, its rows `pitch` bytes apart. bitsPerPixel, surfaceWidth and surfaceHeight are what the texture manager says the card made
// (Tex_GetTextureDetails: bitsPerPixel, realWidth, realHeight). True when the frame was copied. False, with nothing written, unless every row fits: the frame
// is kFMVTextureSize square, the texture is 32 bits a texel, the card made it at least that size, and a locked row holds width x 4 bytes.
bool FMVTexture_CopyFrame(uint8_t const *frame, uint32_t width, uint32_t height, uint8_t *surface, uint32_t pitch, uint32_t bitsPerPixel, uint32_t surfaceWidth,
	uint32_t surfaceHeight);

// The video screens of the level: each one's texture, its film and its picture's bytes.
extern FMVTEXTURE FMVTexture[MAX_NO_FMVTEXTURES];

// functions
void PlayMenuMusic(void);
// Plays a Bink film full screen, from its first frame to its end: each pass of its loop looks after the window's messages, the caller's WhileAFilmPlays, the picture, and the keyboard. Any key, or WhileAFilmPlays saying false, stops it.
extern void PlayFMV(const char *filenamePtr);

// Called once for each frame of a film that PlayFMV is showing, unless it's 0. A network game needs its
// connection looked after while a film plays, or the others decide this machine has gone.
// If it says false, the film stops, as if someone had pressed a key.
extern bool (*WhileAFilmPlays)(void);
// Starts the menu's music from the sound of FMVs/IntroSound.smk. If it cannot be opened the menu has none.
void StartMenuMusic();
// Starts the film a Message of the level asks for, FMVs/message<number>.smk, on every video screen that takes triggered films, and says in the log whether it plays, on how many screens, or why not. The number comes from the level file, so it is any int, and the name is made with a size limit.
extern void StartTriggerPlotFMV(int number);
// Updates the texture of every video screen.
void UpdateAllFMVTextures();
// Starts the film behind the menus.
void StartMenuBackgroundFmv();
// Each frame, for one video screen: checks that its picture is the size its buffer was made for, sets the film's volume and pan, ends a triggered film that has finished, and copies the next frame into the buffer when one is ready. 0 when there is nothing new to draw.
int NextFMVTextureFrame(FMVTEXTURE *ftPtr);
// Lets go of the video screens' textures before the card is reset.
void ReleaseAllFMVTexturesForDeviceReset();
// Makes the video screens' textures again after the card has been reset.
void RecreateAllFMVTexturesAfterDeviceReset();
// The renderer's: makes a video screen's texture and the buffer for its picture.
void SetupFMVTexture(FMVTEXTURE *ftPtr);

#endif // #ifndef _FMV_
