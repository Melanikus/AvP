// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   the name of a triggered film is built in a buffer with room for any number the level file can hold
// Modified 2026-11-04 by Melanikus for the AvP port:
//   a level can't overfill the list of video screens or give one a picture of the wrong size, and a video with no sound plays;
//   starting a film on a screen lets go of the last one, even if it had finished
// Modified 2026-11-06 by Melanikus for the AvP port:
//   whatever is called for each frame of a film can stop it, as a key would
//   something can be done for each frame of a film, so that a network game keeps going under it
// Modified 2026-12-01 by Melanikus (Drake) for the AvP port:
//   a video screen's frame is copied into its texture only when every row fits (FMVTexture_CopyFrame), and each screen takes its picture's own texture
//   number (ScanImagesForFMVs), not its place in a list of the valid ones
// Modified 2026-12-01 by Melanikus (Dietrich) for the AvP port:
//   Xiph's libraries (libogg, and the music and film codecs built on it) left AvPx (the owner's ruling for alpha.0): the menu music's old version
//   for them, kept under #if 0, and its include are gone

#include "FmvPlayback.h"
#include "FmvCutscenes.h"
#include "console.h"
#include "logstring.h"
#include "TextureManager.h"
#include "console.h"
#include <vector>
#include <string>
#include "io.h"
#include "input.h"
#include "inline.h"
#include "user_profile.h"
#include <math.h>
#include <assert.h>

#include "BinkPlayback.h"
#include "SmackerPlayback.h"

static const int kMaxFMVs = 4;
SmackerPlayback *fmvList[kMaxFMVs];

FMVTEXTURE FMVTexture[MAX_NO_FMVTEXTURES];
uint32_t NumberOfFMVTextures = 0;

extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;
extern char LevelName[];
extern int NumActiveBlocks;
extern DISPLAYBLOCK *ActiveBlockList[];

extern void UpdateFMVTexture(FMVTEXTURE *ftPtr);
extern void SetupFMVTexture(FMVTEXTURE *ftPtr);
extern void ThisFramesRenderingHasBegun(void);
extern void ThisFramesRenderingHasFinished(void);

int NextFMVFrame();

int FmvColourRed;
int FmvColourGreen;
int FmvColourBlue;
int OpenFMV(const char *filenamePtr);
int GetVolumeOfNearestVideoScreen(void);

int FmvSoundVolume = 65536 / 512;
int MoviesAreActive = 1;
int IntroOutroMoviesAreActive = 1;
int VolumeOfNearestVideoScreen = 0;
int PanningOfNearestVideoScreen = 0;

SmackerPlayback	*menuMusic = NULL;
BinkPlayback	*menuFMV   = NULL;
bool MenuBackgroundFMV = false;

extern void ThisFramesRenderingHasBegun(void);
extern void ThisFramesRenderingHasFinished(void);


void FindLightingValuesFromTriggeredFMV(uint8_t *bufferPtr, FMVTEXTURE *ftPtr)
{
	uint32_t totalRed   = 0;
	uint32_t totalBlue  = 0;
	uint32_t totalGreen = 0;

	FmvColourRed   = totalRed/48*16;
	FmvColourGreen = totalGreen/48*16;
	FmvColourBlue  = totalBlue/48*16;
}

int NextFMVTextureFrame(FMVTEXTURE *ftPtr)
{
	uint32_t width = 0;
	uint32_t height = 0;
	Tex_GetDimensions(ftPtr->textureID, width, height);

	uint8_t *DestBufferPtr = ftPtr->RGBBuffer;

	// Everything below writes width x height into that buffer, and the buffer is only ever this size. ScanImagesForFMVs lets no other
	// picture through, but the number comes from the texture, so this checks what's really about to be written.
	if (width != kFMVTextureSize || height != kFMVTextureSize || !DestBufferPtr) {
		return 0;
	}

	if (MoviesAreActive && ftPtr->fmvHandle != -1)
	{
		int volume = MUL_FIXED(FmvSoundVolume*256, GetVolumeOfNearestVideoScreen());

		volume /= 256;
#if 0 // CHECKME
		char buf[100];
		sprintf(buf, "fmv volume: %d\n", volume);
		OutputDebugString(buf);
#endif

		// divide by 256?


		// panning of 32768 = centre (both speakers)

		// a video with no sound track has no sound stream to set
		if (fmvList[ftPtr->fmvHandle]->_audioStream)
		{
			fmvList[ftPtr->fmvHandle]->_audioStream->SetVolume(volume);
			fmvList[ftPtr->fmvHandle]->_audioStream->SetPan(PanningOfNearestVideoScreen);
		}

		ftPtr->SoundVolume = FmvSoundVolume;

		if (ftPtr->IsTriggeredPlotFMV && (!fmvList[ftPtr->fmvHandle]->IsPlaying()))
		{
			ftPtr->MessageNumber = 0;
			delete fmvList[ftPtr->fmvHandle];
			fmvList[ftPtr->fmvHandle] = NULL;
			ftPtr->fmvHandle = -1;
		}
		else
		{
			if (!fmvList[ftPtr->fmvHandle]->_frameReady) {
				return 0;
			}

			fmvList[ftPtr->fmvHandle]->ConvertFrame(width, height, DestBufferPtr, width * sizeof(uint32_t));
		}

		ftPtr->StaticImageDrawn = false;
	}
	else
	{
		uint32_t i = width * height;
		uint32_t seed = FastRandom();
		int *ptr = (int*)DestBufferPtr;
		do
		{
			seed = ((seed * 1664525) + 1013904223);
			*ptr++ = seed;
		}
		while (--i);
		ftPtr->StaticImageDrawn = true;
	}
	FindLightingValuesFromTriggeredFMV(ftPtr->RGBBuffer, ftPtr);
	return 1;
}

// A VIDEO SCREEN'S FRAME COPIED INTO ITS TEXTURE, only when every row fits (FmvCutscenes.h says what each number is): the frame is the screen's buffer's own
// size, kFMVTextureSize square (SetupFMVTexture); the texture takes 4 bytes a texel, as each row of the frame has; the card made it at least that many texels
// wide and that many rows tall; and a locked row holds a frame's row of 4 x width bytes, compared in 64 bits. A row's place, y x pitch, is a size_t, 32 bits
// in this Win32 game: the pitch is the driver's, from Direct3D's lock of the texture, never a number from a level. (Drake 2026-12-01, Bishop's FMV index card)
bool FMVTexture_CopyFrame(uint8_t const *frame, uint32_t width, uint32_t height, uint8_t *surface, uint32_t pitch, uint32_t bitsPerPixel, uint32_t surfaceWidth,
	uint32_t surfaceHeight)
{
	if (!frame || !surface)
	{
		return false;
	}

	if (width != kFMVTextureSize || height != kFMVTextureSize)
	{
		return false;
	}

	if (bitsPerPixel != 32 || surfaceWidth < width || surfaceHeight < height)
	{
		return false;
	}

	if ((uint64_t)pitch < (uint64_t)width * sizeof(uint32_t))
	{
		return false;
	}

	for (uint32_t y = 0; y < height; y++)
	{
		uint8_t *destPtr = surface + (size_t)y * pitch;

		for (uint32_t x = 0; x < width; x++)
		{
			memcpy(destPtr, frame, sizeof(uint32_t));

			destPtr += sizeof(uint32_t);
			frame   += sizeof(uint32_t);
		}
	}

	return true;
}

// opens the menu background FMV
void StartMenuBackgroundFmv()
{
	MenuBackgroundFMV = false;

	menuFMV = new BinkPlayback();
	if (menuFMV->Open("fmvs/menubackground.bik", true) != FMV_OK)
	{
		delete menuFMV;
		menuFMV = NULL;
		return;
	}

	MenuBackgroundFMV = true;
}

// called per frame to display a frame of the menu background FMV
extern int PlayMenuBackgroundFmv()
{
	if (!MenuBackgroundFMV) {
		return 0;
	}

	if (menuFMV->_frameReady) {
		menuFMV->ConvertFrame();
	}

	if (menuFMV->_texturesReady) {
		DrawFmvFrame(menuFMV->_frameWidth, menuFMV->_frameHeight, menuFMV->_frameTextureIDs);
	}

	return 1;
}

extern void EndMenuBackgroundFmv()
{
	if (!MenuBackgroundFMV) {
		return;
	}

	menuFMV->Close();
	delete menuFMV;
	menuFMV = 0;

	MenuBackgroundFMV = false;
}

void InitFmvCutscenes()
{
	for (uint32_t i = 0; i < kMaxFMVs; i++)
	{
		// null the pointer
		fmvList[i] = 0;
	}
}

int32_t FindFreeFmvHandle()
{
	for (uint32_t i = 0; i < kMaxFMVs; i++)
	{
		// find a slot with a NULL (free) pointer
		if (!fmvList[i]) {
			return i;
		}
	}
	return -1;
}

int32_t OpenFMV(const char *filenamePtr)
{
	// find a free handle in our fmv list to use
	int32_t fmvHandle = FindFreeFmvHandle();

	if (fmvHandle != -1)
	{
		// found a free slot
		fmvList[fmvHandle] = new SmackerPlayback();
		if (fmvList[fmvHandle]->Open(filenamePtr) != FMV_OK)
		{
			delete fmvList[fmvHandle];
			fmvList[fmvHandle] = NULL;
			return -1;
		}
	}
	else
	{
		Con_PrintError("No more free fmv slots");
		return -1;
	}

	return fmvHandle;
}

bool (*WhileAFilmPlays)(void) = 0;

extern void PlayFMV(const char *filenamePtr)
{
	if (!IntroOutroMoviesAreActive) {
		return;
	}

	BinkPlayback fmv;

	if (fmv.Open(filenamePtr) != FMV_OK) {
		return;
	}

	// A full-screen film is heard at the menus' film volume, as a video screen in a level is (UpdateFMVTexture). Until 2026-12-24 its sound was left at
	// full, so the row moved only the screens in a level. A film with no sound track has no stream to set. The profile's number is raw bytes from a
	// file, so it is held to the row's range (0 to ONE_FIXED/512).
	if (fmv._audioStream)
	{
		int const filmVolume = FmvSoundVolume < 0 ? 0 : (FmvSoundVolume > ONE_FIXED/512 ? ONE_FIXED/512 : FmvSoundVolume);

		fmv._audioStream->SetVolume((uint32_t)filmVolume);
	}

	bool playing = true;
	bool toldToStop = false;

	while (playing)
	{
		CheckForWindowsMessages();

		if (WhileAFilmPlays && !WhileAFilmPlays()) {
			toldToStop = true;
		}

		ThisFramesRenderingHasBegun();

		if (!fmv.IsPlaying()) {
			playing = false;
		}

		if (fmv._frameReady) {
			playing = fmv.ConvertFrame();
		}

		if (fmv._texturesReady) {
			DrawFmvFrame(fmv._frameWidth, fmv._frameHeight, fmv._frameTextureIDs);
		}

		ThisFramesRenderingHasFinished();
		FlipBuffers();

		DirectReadKeyboard();

		// added DebouncedGotAnyKey to ensure previous frames key press for starting level doesn't count
		if ((GotAnyKey && DebouncedGotAnyKey) || toldToStop)
		{
			fmv.Close();
			playing = false;
		}
	}
}

void UpdateAllFMVTextures()
{
	uint32_t i = NumberOfFMVTextures;

	while (i--) {
		UpdateFMVTexture(&FMVTexture[i]);
	}
}

extern void StartTriggerPlotFMV(int number)
{
	uint32_t i = NumberOfFMVTextures;
	// the number comes from the level file, so it can be any int: this holds the 16 characters of the name, up to 11
	// for the number, and the end marker, so the name is never cut short and can never run past the end
	char buffer[32];

	_snprintf(buffer, sizeof(buffer) - 1, "FMVs/message%d.smk", number);
	buffer[sizeof(buffer) - 1] = '\0';

	// WHAT THE LOG SAYS (the owner, 2026-11-30: "Why didn't my blind melon played?", and his log said nothing): every Message that asks for its
	// film gets one line, "Message 277 asked for FMVs/message277.smk: " and whether it plays, on how many screens, or why not
	std::string const asked = std::string("Message ") + std::to_string(number) + " asked for " + buffer + ": ";

	if (CheatMode_Active != CHEATMODE_NONACTIVE) {
		LogString(asked + "not played, as a cheat mode is on");
		return;
	}

	FILE *file = avp_fopen(buffer, "rb");
	if (!file)
	{
		Con_PrintError(asked + "not played, as that file can't be opened");
		return;
	}
	fclose(file);

	// the screens it can play on: the level's pictures that play what it triggers (ScanImagesForFMVs, at most MAX_NO_FMVTEXTURES)
	uint32_t screens = 0, playing = 0;

	for (uint32_t s = 0; s < NumberOfFMVTextures && s < MAX_NO_FMVTEXTURES; s++)
	{
		screens += FMVTexture[s].IsTriggeredPlotFMV ? 1 : 0;
	}

	if (screens == 0)
	{
		LogString(asked + "not played, as this level has no film screen");
		return;
	}

	while (i--)
	{
		if (FMVTexture[i].IsTriggeredPlotFMV)
		{
			// close it if it's open
			// A film that had finished used to stay here, holding its place on the list of films for good
			if (FMVTexture[i].fmvHandle != -1)
			{
				delete fmvList[FMVTexture[i].fmvHandle];
				fmvList[FMVTexture[i].fmvHandle] = 0;
				FMVTexture[i].fmvHandle = -1;
			}

			FMVTexture[i].fmvHandle = OpenFMV(buffer);
			if (FMVTexture[i].fmvHandle == -1) {
				// couldn't open it (no free place for a film: the game has room for kMaxFMVs at once; or the player refused the file, which it
				// logs): the screens after it aren't tried, as before
				break;
			}

			FMVTexture[i].MessageNumber = number;
			playing++;
		}
	}

	if (playing == screens)
	{
		LogString(asked + "playing on " + std::to_string(playing) + (playing == 1 ? " screen" : " screens"));
	}
	else if (playing == 0)
	{
		LogString(asked + "not played, as the film couldn't be started");
	}
	else
	{
		LogString(asked + "playing on " + std::to_string(playing) + " of " + std::to_string(screens) + " screens; it couldn't be started on the rest");
	}
}

extern void StartFMVAtFrame(int number, int frame)
{
	// TODO..
}

// A picture's name from the level file, for a line of the log (Tao 3, hostile input): every letter that isn't printable ASCII (space to ~)
// becomes ?, so no new line or control letter can start a line of its own, and past kFilmLogNameMost letters it is cut short, with "..." to say
// so. Only ever written as words inside a line: never a format, a file's name or a path
static size_t const kFilmLogNameMost = 200;

static std::string FilmLog_Name(std::string const &name)
{
	std::string kept;

	for (size_t i = 0; i < name.size() && i < kFilmLogNameMost; i++)
	{
		unsigned char const c = (unsigned char)name[i];

		kept += (c >= 32 && c <= 126) ? (char)c : '?';
	}

	if (name.size() > kFilmLogNameMost)
	{
		kept += "...";
	}

	return kept;
}

// called during each level load
void ScanImagesForFMVs()
{
	NumberOfFMVTextures = 0;

	// what the log says at the end: each film screen's picture and size (the owner, 2026-11-30: his log said nothing about his film)
	std::vector<std::string> screensSaid;

	// EVERY TEXTURE THERE IS, EACH WITH ITS OWN NUMBER (Tex_GetNamesAndIDs): a screen's texture is its picture's own slot, which every other Tex_ call takes,
	// also when a picture let go of has left an empty slot before it (Bishop's FMV index card, 2026-12-01)
	std::vector<Tex_NamedTexture> fmvTextures;
	Tex_GetNamesAndIDs(fmvTextures);

	for (size_t i = 0; i < fmvTextures.size(); i++)
	{
		std::string const &name = fmvTextures[i].name;
		texID_t const textureID = fmvTextures[i].textureID;

		// find occurrence of "FMVs" in string and store position of occurrence
		std::string::size_type offset1 = name.find("FMVs");
		if (offset1 == std::string::npos)
		{
			// "FMVs" not found in string, continue
			continue;
		}
		else
		{
			// The list of video screens has room for so many. These names come from the level file, and no stock level has more than one.
			// Any more stay as the still pictures they are.
			if (NumberOfFMVTextures >= MAX_NO_FMVTEXTURES)
			{
				Con_PrintError("This level has more video screens than the game has room for, so the rest stay still");
				break;
			}

			// we found an occurrence. Now find offset of fullstop to allow us to remove the .RIM extension
			std::string::size_type offset2 = name.find(".");

			// generate a new string, from occurrence of "FMVs" in string to before the fullstop, then append ".smk" extension
			std::string fileName = name.substr(offset1, offset2-offset1) + ".smk";

			FMVTexture[NumberOfFMVTextures].IsTriggeredPlotFMV = 0;
			
			// do a check here to see if it's a valid video file rather than just any old file with the right name?
			FILE *file = avp_fopen(fileName.c_str(), "rb");
			if (file)
			{
				fclose(file);
				continue;
			}
			else {
				FMVTexture[NumberOfFMVTextures].IsTriggeredPlotFMV = 1;
			}

			uint32_t width  = 0;
			uint32_t height = 0;

			Tex_GetDimensions(textureID, width, height);

			// A picture from a level file can be any size, and only this size fits the video screen's buffer. It stays a still picture.
			if ((width != kFMVTextureSize) || (height != kFMVTextureSize))
			{
				Con_PrintError("The video screen picture " + FilmLog_Name(name) + " is the wrong size, so it stays still");
				continue;
			}

			FMVTexture[NumberOfFMVTextures].textureID = textureID;
			FMVTexture[NumberOfFMVTextures].width     = width;
			FMVTexture[NumberOfFMVTextures].height    = height;
			FMVTexture[NumberOfFMVTextures].fmvHandle = -1; // just to be sure
			FMVTexture[NumberOfFMVTextures].StaticImageDrawn = false;
			SetupFMVTexture(&FMVTexture[NumberOfFMVTextures]);
			NumberOfFMVTextures++;
			screensSaid.push_back(FilmLog_Name(name) + ", " + std::to_string(width) + " x " + std::to_string(height));
		}
	}

	// "film screens: 1 (graphics\FMVs\triggered_plot.RIM, 128 x 128)", or none: at most MAX_NO_FMVTEXTURES of them, each name cut short
	std::string said = "film screens: " + std::to_string(NumberOfFMVTextures);

	if (screensSaid.empty())
	{
		said += " in this level";
	}
	else
	{
		said += " (";

		for (size_t s = 0; s < screensSaid.size(); s++)
		{
			said += (s ? "; " : "") + screensSaid[s];
		}

		said += ")";
	}

	LogString(said);
}

// called when player quits level and returns to main menu
void ReleaseAllFMVTextures()
{
	for (uint32_t i = 0; i < NumberOfFMVTextures; i++)
	{
		FMVTexture[i].MessageNumber = 0;

		if (FMVTexture[i].fmvHandle != -1)
		{
			// close and delete the FMV object
			delete fmvList[FMVTexture[i].fmvHandle];
			fmvList[FMVTexture[i].fmvHandle] = NULL;
			FMVTexture[i].fmvHandle = -1;
		}

		delete[] FMVTexture[i].RGBBuffer;
		FMVTexture[i].RGBBuffer = NULL;

		Tex_Release(FMVTexture[i].textureID);
	}
	NumberOfFMVTextures = 0;
}

void StartMenuMusic()
{
	menuMusic = new SmackerPlayback;

	if (menuMusic->Open("FMVs/IntroSound.smk") != FMV_OK)
	{
		Con_PrintError("Can't open file IntroSound.smk");
		delete menuMusic;
		menuMusic = NULL;
	}
}

void PlayMenuMusic(void)
{
	// we can just leave this blank as a thread will handle the updates
}

void EndMenuMusic()
{
	if (menuMusic) {
		menuMusic->Close();
		delete menuMusic;
		menuMusic = NULL;
	}
}

extern void InitialiseTriggeredFMVs()
{
	uint32_t i = NumberOfFMVTextures;
	while (i--)
	{
		if (FMVTexture[i].fmvHandle != -1)
		{
			delete fmvList[FMVTexture[i].fmvHandle];
			fmvList[FMVTexture[i].fmvHandle] = NULL;
		}
		FMVTexture[i].MessageNumber = 0;
		FMVTexture[i].fmvHandle = -1;
	}
}

extern void GetFMVInformation(int *messageNumberPtr, int *frameNumberPtr)
{
	int32_t i = NumberOfFMVTextures;

	while (i--)
	{
		if (FMVTexture[i].IsTriggeredPlotFMV)
		{
			if (FMVTexture[i].fmvHandle != -1)
			{
				*messageNumberPtr = FMVTexture[i].MessageNumber;
				*frameNumberPtr = fmvList[FMVTexture[i].fmvHandle]->_currentFrame;
				return;
			}
		}
	}

	*messageNumberPtr = 0;
	*frameNumberPtr = 0;
}

int GetVolumeOfNearestVideoScreen()
{
	int numberOfObjects = NumActiveBlocks;
	int leastDistanceRecorded = 0x7fffffff;
	VolumeOfNearestVideoScreen = 0;
	
	if (!_stricmp(LevelName,"invasion_a"))
	{
		VolumeOfNearestVideoScreen = ONE_FIXED;
		PanningOfNearestVideoScreen = ONE_FIXED/2;
	}

	while (numberOfObjects)
	{
		DISPLAYBLOCK* objectPtr = ActiveBlockList[--numberOfObjects];
		STRATEGYBLOCK* sbPtr = objectPtr->ObStrategyBlock;

		if (sbPtr)
		{
			if (sbPtr->I_SBtype == I_BehaviourVideoScreen)
			{
				int dist;
				VECTORCH disp;

				disp.vx = objectPtr->ObWorld.vx - Global_VDB_Ptr->VDB_World.vx;
				disp.vy = objectPtr->ObWorld.vy - Global_VDB_Ptr->VDB_World.vy;
				disp.vz = objectPtr->ObWorld.vz - Global_VDB_Ptr->VDB_World.vz;

				dist = Approximate3dMagnitude(&disp);
				if (dist < leastDistanceRecorded && dist < ONE_FIXED)
				{
					leastDistanceRecorded = dist;
					VolumeOfNearestVideoScreen = ONE_FIXED + 1024 - dist/2;
					if (VolumeOfNearestVideoScreen > ONE_FIXED) VolumeOfNearestVideoScreen = ONE_FIXED;
					{
						VECTORCH rightEarDirection;

						rightEarDirection.vx = Global_VDB_Ptr->VDB_Mat.mat11;
						rightEarDirection.vy = 0;
						rightEarDirection.vz = Global_VDB_Ptr->VDB_Mat.mat31;
						disp.vy = 0;
						Normalise(&disp);
						Normalise(&rightEarDirection);

						PanningOfNearestVideoScreen = 32768 + DotProduct(&disp,&rightEarDirection)/2;
					}
				}
			}
		}
	}
//	PrintDebuggingText("Volume: %d, Pan %d\n",VolumeOfNearestVideoScreen,PanningOfNearestVideoScreen);
	return VolumeOfNearestVideoScreen;
}
