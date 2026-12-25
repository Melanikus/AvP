// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   a run doesn't wait for a key after loading
//   in the mode that plays as single player does, a host waits for a key too, and a level starts for everyone together
// Modified 2026-11-06 for the AvP port:
//   a level load answers other machines all the way through
// Modified 2026-11-07 for the AvP port:
//   in a co-op campaign the loading screen says which level was finished, and who it's waiting for
#include "3dc.h"
#include "module.h"
#include "platform.h"
#include "kshape.h"
#include "progress_bar.h"
#include "networking.h"
#include "hudson.h"
#include "chunk_textures.h"
#include "inline.h"
#include "gamedef.h"
#include "psnd.h"
#include "TextureManager.h"
#include "d3d_render.h"
#include "io.h"
#include "input.h"
#include "language.h"
#include "d3d_hud.h"

extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;   // Defined in vdb.cpp: the size of the screen
extern int FadingGameInAfterLoading;   // Defined in hud.cpp: how far the game still has to fade in after the loading screen

extern void MinimalNetCollectMessages(void);   // Defined in pldnet.cpp: reads the network messages that have come, while the game waits
extern void NetSendMessages(void);   // Defined in pldnet.cpp: sends the network messages waiting to go
extern bool SameAsSinglePlayer(void);   // whether this game plays as single player: no network, or a cooperative campaign

// In pldnet.cpp. Begins is called once when the screen comes up, and MayStartLevel each frame after that.
extern void Coop_WaitOnLoadingScreenBegins(void);
extern bool Coop_MayStartLevel(bool keyHasBeenPressed);   // whether the cooperative level may start: once this player has pressed a key, and everyone else is ready or the wait is long enough
extern bool Coop_LevelCompleteLine(char *line, size_t room);   // "Level complete: Derelict", on the loading screen of the level after it
extern bool Coop_WaitingForLine(char *line, size_t room);   // the line saying who is still to press a key on the co-op loading screen, once this player has pressed one
extern void RenderGrabbedScreen(void);   // declared, never defined, and nothing calls it
extern void ThisFramesRenderingHasBegun(void);   // the frame's start: every per-frame mark back to its start, then the renderer's scene begun and the lists opened
extern void ThisFramesRenderingHasFinished(void);   // the frame's end: the on-screen keyboard, the lists drawn for the last time (with the shadow pass), the scene ended and shown
extern void RenderBriefingText(int centreY, int brightness);   // draws the briefing's five lines, centred across the screen as a block around centreY, at brightness
extern void RenderStringCentred(char *stringPtr, int centreX, int y, int colour);   // a line of text centred on centreX, by the widths of its letters

static uint32_t	CurrentPosition = 0;   // how far the bar has got, in fixed point (ONE_FIXED is full)
static uint32_t BarLeft;   // not used
static uint32_t BarRight;   // not used
static uint32_t BarTop;   // not used
static uint32_t BarBottom;   // not used

static const char* Loading_Image_Name = "Menus/Loading.RIM";   // not used: the demo's loading picture is loaded by its path in Start_Progress_Bar
static const char* Loading_Bar_Empty_Image_Name = "Menus/LoadingBar_Empty.RIM";   // not used: the empty bar is loaded by its path in Start_Progress_Bar
static const char* Loading_Bar_Full_Image_Name = "Menus/LoadingBar_Full.RIM";   // not used: the full bar is loaded by its path in Start_Progress_Bar

RECT LoadingBarEmpty_DestRect;   // where the empty bar is drawn on the screen
RECT LoadingBarEmpty_SrcRect;   // the part of the empty bar's picture drawn
RECT LoadingBarFull_DestRect;   // where the full bar is drawn, as far as the loading has got
RECT LoadingBarFull_SrcRect;   // the part of the full bar's picture drawn

extern void DrawProgressBar(const RECT &srcRect, const RECT &destRect, texID_t textureID);   // the part srcRect of a picture, at destRect on the screen, on the screen list (the loading bar)
extern bool IsDemoVersion();   // whether the game found is one of the demos

texID_t fullTextureID  = NO_TEXTURE;   // the full bar's picture
texID_t emptyTextureID = NO_TEXTURE;   // the empty bar's picture
texID_t dbTextureID    = NO_TEXTURE;   // the demo's loading picture

// Starts the loading screen: the bar's pictures (or the demo's loading picture), and a first frame with the empty bar and the briefing.
void Start_Progress_Bar()
{
//	AAFontImageNumber = Tex_CreateFromRIM("graphics/Common/aa_font.RIM");
	
	// load other graphics
	if (!IsDemoVersion())
	{
		emptyTextureID = Tex_CreateFromRIM("graphics/Menus/LoadingBar_Empty.RIM");
		fullTextureID = Tex_CreateFromRIM("graphics/Menus/LoadingBar_Full.RIM");
	}
	else 
	{
		// load background image for bar
		dbTextureID = Tex_CreateFromRIM("graphics/Menus/Loading.RIM");
	}

	// draw initial progress bar
	LoadingBarEmpty_SrcRect.left   = 0;
	LoadingBarEmpty_SrcRect.right  = 639;
	LoadingBarEmpty_SrcRect.top    = 0;
	LoadingBarEmpty_SrcRect.bottom = 39;
	LoadingBarEmpty_DestRect.left  = 0;
	LoadingBarEmpty_DestRect.right = ScreenDescriptorBlock.SDB_Width-1;
	LoadingBarEmpty_DestRect.top    = ((ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset)*11)/12;
	LoadingBarEmpty_DestRect.bottom =  (ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset)-1;

	{
		ThisFramesRenderingHasBegun();

		if (!IsDemoVersion())
		{
			DrawProgressBar(LoadingBarEmpty_SrcRect, LoadingBarEmpty_DestRect, emptyTextureID);
			RenderBriefingText(ScreenDescriptorBlock.SDB_Height/2, ONE_FIXED);
		}
		else
		{
			// user is using demo files, therefor no progress bar graphics? draw demo style..

			// background image
			DrawQuad(0, 0, 640, 480, dbTextureID, RCOLOR_XRGB(255, 255, 255), TRANSLUCENCY_OFF);

			// white outline
			DrawQuad(105, 413, 429, 46, NO_TEXTURE, RCOLOR_XRGB(255, 255, 255), TRANSLUCENCY_OFF);

			// blue background
			DrawQuad(106, 414, 427, 44, NO_TEXTURE, RCOLOR_XRGB(0, 0, 248), TRANSLUCENCY_OFF);
		}

		ThisFramesRenderingHasFinished();

		FlipBuffers();
	}

	CurrentPosition = 0;
}

// Moves the loading bar on to pos (of PBAR_LENGTH), drawn again only when it has moved; network machines are kept answering while the level loads.
void Set_Progress_Bar_Position(int pos)
{
	// Other machines think this one has gone if it stops answering, and a level can take a long time to load.
	Net_KeepAnsweringWhileLoading();

	uint32_t NewPosition = DIV_FIXED(pos, PBAR_LENGTH);

	if (NewPosition > CurrentPosition)
	{
		CurrentPosition = NewPosition;
		LoadingBarFull_SrcRect.left   = 0;
		LoadingBarFull_SrcRect.right  = MUL_FIXED(639, NewPosition);
		LoadingBarFull_SrcRect.top    = 0;
		LoadingBarFull_SrcRect.bottom = 39;
		LoadingBarFull_DestRect.left  = 0;
		LoadingBarFull_DestRect.right = MUL_FIXED(ScreenDescriptorBlock.SDB_Width-1, NewPosition);
		LoadingBarFull_DestRect.top    = ((ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset)*11)/12;
		LoadingBarFull_DestRect.bottom =  (ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset)-1;
		
		ThisFramesRenderingHasBegun();

		if (!IsDemoVersion())
		{
			// need to render the empty bar here again. As we're not blitting anymore, 
			// the empty bar will only be rendered for one frame.
			DrawProgressBar(LoadingBarEmpty_SrcRect, LoadingBarEmpty_DestRect, emptyTextureID);

			// also need this here again, or else the text disappears!
			RenderBriefingText(ScreenDescriptorBlock.SDB_Height/2, ONE_FIXED); // no briefing text on demo this this call is in this block

			// now render the green percent loaded overlay
			DrawProgressBar(LoadingBarFull_SrcRect, LoadingBarFull_DestRect, fullTextureID);
		}
		else // if we're using demo assets, draw the demo style progress bar
		{
			// background image
			DrawQuad(0, 0, 640, 480, dbTextureID, RCOLOR_XRGB(255, 255, 255), TRANSLUCENCY_OFF);

			// white outline
			DrawQuad(105, 413, 429, 46, NO_TEXTURE, RCOLOR_XRGB(255, 255, 255), TRANSLUCENCY_OFF);

			// blue background
			DrawQuad(106, 414, 427, 44, NO_TEXTURE, RCOLOR_XRGB(0, 0, 248), TRANSLUCENCY_OFF);

			// red progress bar
			DrawQuad(106, 414, MUL_FIXED(427, NewPosition), 44, NO_TEXTURE, RCOLOR_XRGB(248, 0, 0), TRANSLUCENCY_OFF);
		}

		ThisFramesRenderingHasFinished();
		
		FlipBuffers();
	}
}

// Has the time come to leave the loading screen? In the mode that plays as single player does, everyone waits for a key, the host too, and then for everyone else. Otherwise a key is enough, and a host never waited. A test run counts as having pressed a key.
static bool LoadingScreenIsDone(bool startsTogether, bool *keyHasBeenPressed)
{
	if (DebouncedGotAnyKey || HudsonRunIsOn)
	{
		*keyHasBeenPressed = true;
	}

	if (startsTogether)
	{
		return Coop_MayStartLevel(*keyHasBeenPressed);
	}

	return *keyHasBeenPressed || AvP.Network == I_Host;
}

// The end of loading: the full bar narrows away while the screen says press any key, with a co-op campaign's lines; it waits for a key (or, in a game that plays as single player, for everyone), keeping the network going, then starts the fade in and lets the pictures go.
void Game_Has_Loaded()
{
	Net_SayLongestGapWhileLoading();

	SoundSys_StopAll();
	SoundSys_Management();

	int32_t f = 65536;
	ResetFrameCounter();

	bool const startsTogether = AvP.Network != I_No_Network && SameAsSinglePlayer();
	bool keyHasBeenPressed = false;

	if (startsTogether)
	{
		Coop_WaitOnLoadingScreenBegins();
	}

	do
	{
		CheckForWindowsMessages();
		ReadUserInput();
		ThisFramesRenderingHasBegun();

		if (f)
		{
			LoadingBarFull_SrcRect.left   = 0;
			LoadingBarFull_SrcRect.right  = 639;
			LoadingBarFull_SrcRect.top    = 0;
			LoadingBarFull_SrcRect.bottom = 39;
			LoadingBarFull_DestRect.left  = MUL_FIXED(ScreenDescriptorBlock.SDB_Width-1,(ONE_FIXED-f)/2);
			LoadingBarFull_DestRect.right = MUL_FIXED(ScreenDescriptorBlock.SDB_Width-1,f)+LoadingBarFull_DestRect.left;

			int h = MUL_FIXED((ScreenDescriptorBlock.SDB_Height)/24,ONE_FIXED-f);
			LoadingBarFull_DestRect.top   = ((ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset) *11)/12+h;
			LoadingBarFull_DestRect.bottom = (ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset)-1-h;
			
			// also need this here again, or else the text disappears!
			RenderBriefingText(ScreenDescriptorBlock.SDB_Height/2, ONE_FIXED);
	
			if (!IsDemoVersion())
			{
				DrawProgressBar(LoadingBarFull_SrcRect, LoadingBarFull_DestRect, fullTextureID);
			}
			else
			{
				// background image
				DrawQuad(0, 0, 640, 480, dbTextureID, RCOLOR_XRGB(255, 255, 255), TRANSLUCENCY_OFF);

				// white outline
				DrawQuad(105, 413, 429, 46, NO_TEXTURE, RCOLOR_XRGB(255, 255, 255), TRANSLUCENCY_OFF);

				// red background (no more blue as bar is now full with red)
				DrawQuad(106, 414, 427, 44, NO_TEXTURE, RCOLOR_XRGB(248, 0, 0), TRANSLUCENCY_OFF);
			}

			f -= NormalFrameTime;
			if (f < 0) {
				f = 0;
			}
		}

		if (!IsDemoVersion()) { // demo doesn't show this
			RenderStringCentred(GetTextString(TEXTSTRING_INGAME_PRESSANYKEYTOCONTINUE), ScreenDescriptorBlock.SDB_Width/2, ((ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset)*23)/24-9, 0xffffffff);
		}

		// A RUN'S PICTURE OF THIS SCREEN (added 2026-12-14 for the AvP port, when a star system's sky colour filled it): Hudson presses its
		// key at once, so this screen lasts one frame in a run. That frame is saved as pictures\press-any-key.png, so a run can show what a
		// player waits on here. Outside a run this does nothing (Hudson_PictureThisFrame)
		if (!keyHasBeenPressed)
		{
			Hudson_PictureThisFrame("press-any-key.png");
		}

		// In a co-op campaign: the level just finished, above the next one's name, and who's still to press a key, above the bar
		if (startsTogether)
		{
			char line[160];

			if (Coop_LevelCompleteLine(line, sizeof(line)))
			{
				RenderStringCentred(line, ScreenDescriptorBlock.SDB_Width/2, ScreenDescriptorBlock.SDB_Height/2 - 100, 0xffffffff);
			}

			if (Coop_WaitingForLine(line, sizeof(line)))
			{
				RenderStringCentred(line, ScreenDescriptorBlock.SDB_Width/2, ((ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset)*11)/12 - 25, 0xffffffff);
			}
		}

		ThisFramesRenderingHasFinished();
		FlipBuffers();
		FrameCounterHandler();

		/* If in a network game then we may as well check the network messages while waiting*/
		if (AvP.Network != I_No_Network)
		{
			MinimalNetCollectMessages();
			// send messages , mainly  needed so that the host will send the game description
			// allowing people to join while the host is loading
			NetSendMessages();
		}
	}

	while (!LoadingScreenIsDone(startsTogether, &keyHasBeenPressed));   // a run has nobody to press a key // TODO - check me

	FadingGameInAfterLoading = ONE_FIXED;

	Tex_Release(emptyTextureID);
	Tex_Release(fullTextureID);
	Tex_Release(dbTextureID);
}
