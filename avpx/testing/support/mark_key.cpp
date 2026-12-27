// The tester's mark key: a line in the log and a picture of the game's own screen. Written 2026-11-07 for the AvP port.
// mark_files.h says what a mark is for, how its pictures are kept, and why the folder is treated as input.
//
// Modified 2026-11-09 for the AvP port:
//   Mark_ThisPage marks a menu page, with no player (-dev -onlinescreens' pictures). Its number and time start the same way a level's do.
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "user_io.h"
#include "networking.h"
#include "mark_key.h"
#include "mark_files.h"
#include "mark_png.h"          // the mark's words inside its picture (2026-12-22)
#include "build_identity.h"     // the build's version and commit, for those words
#include "mark_png.h"          // the mark's words inside its picture (2026-12-22)
#include "build_identity.h"     // the build's version and commit, for those words
#include "hudson_saymarks.h"   // SAY marks: the mark key makes one too, with -dev -saymarks only (2026-11-21)
#include "logstring.h"
#include "utilities.h"

#include <d3dx9.h>
#include <time.h>

// The game's table of keys pressed this frame and not held from the last, one entry for each key.
extern unsigned char DebouncedKeyboardInput[];
// The game's own way of putting a line of text on the player's screen.
extern void NewOnScreenMessage(char *messagePtr);

// The key a tester presses
static const unsigned char kMarkKey = KEY_F2;

// A moment noted by Mark_ReadKey, waiting for the end of its frame to have its picture taken
static bool momentWaiting = false;
// The moment the mark key has noted and that is waiting for the end of its frame: the level, the player's place, the way the player faces and looks, the player's health and weapon, and the network.
static Mark_Moment moment;
// The room for the name of the level that moment.level points to.
static char momentLevel[64];
// The room for the words about the network connections that moment.network points to.
static char momentNetwork[256];
// When the last mark was made, by the tick clock, so that two marks are not made too close together. 0 before any, and a time of 0 is kept as 1.
static unsigned long lastMarkAt = 0;

// The last number given this run, so two marks never share one, even when a picture couldn't be saved and the folder can't show it
static int lastNumber = 0;

// The words on the screen, kept here because the screen keeps what it's given
static char shownWords[100];

// Puts the words on the player's screen, from a copy kept here because the screen keeps what it is given.
static void Show(const char *words)
{
	_snprintf(shownWords, sizeof(shownWords) - 1, "%s", words);
	shownWords[sizeof(shownWords) - 1] = '\0';
	NewOnScreenMessage(shownWords);
}

// Has the player given the mark key to one of their controls, for the species they're playing? Then it does that, and marks nothing.
static bool KeyIsTaken()
{
	PLAYER_INPUT_CONFIGURATION const *primary = &MarineInputPrimaryConfig;
	PLAYER_INPUT_CONFIGURATION const *secondary = &MarineInputSecondaryConfig;

	if (AvP.PlayerType == I_Alien)
	{
		primary = &AlienInputPrimaryConfig;
		secondary = &AlienInputSecondaryConfig;
	}
	else if (AvP.PlayerType == I_Predator)
	{
		primary = &PredatorInputPrimaryConfig;
		secondary = &PredatorInputSecondaryConfig;
	}

	return Mark_KeyIsIn((const unsigned char *)primary, sizeof(*primary), kMarkKey) || Mark_KeyIsIn((const unsigned char *)secondary, sizeof(*secondary), kMarkKey);
}

// The start of any mark: its number and the time of day, in moment, and nothing else of it yet. False, with the reason on the screen, when
// there can't be a mark now: within a second of the last, or with no number left in the folder.
static bool StartAMoment()
{
	unsigned long const now = GetTickCount();

	if (Mark_TooSoon(now, lastMarkAt))
	{
		Show("One mark a second: that one wasn't saved");
		return false;
	}

	std::string const folder = GetSaveFolderPath() ? GetSaveFolderPath() : "";
	int const fromFolder = Mark_NextNumber(folder);
	int const number = (fromFolder != 0 && fromFolder <= lastNumber) ? lastNumber + 1 : fromFolder;

	if (number == 0 || number > kMarkHighestNumber)
	{
		Show("No more marks can be saved in this folder");
		return false;
	}

	lastMarkAt = now ? now : 1;
	lastNumber = number;

	time_t const clock = time(NULL);
	struct tm local;

	if (localtime_s(&local, &clock) != 0)
	{
		memset(&local, 0, sizeof(local));
	}

	memset(&moment, 0, sizeof(moment));
	moment.number = number;
	moment.hours = local.tm_hour;
	moment.minutes = local.tm_min;
	moment.seconds = local.tm_sec;
	return true;
}

// Once a frame: when the mark key has just been pressed and no mark is waiting, notes the moment (level, species, place, facing, view, health, weapon and network) so that its picture can be taken at the end of the frame, and adds a SAY mark to the probe's log when those are on.
void Mark_ReadKey()
{
	if (!DebouncedKeyboardInput[kMarkKey] || momentWaiting || !Player || !Player->ObStrategyBlock || KeyIsTaken())
	{
		return;
	}

	if (!StartAMoment())
	{
		return;
	}

	PLAYER_STATUS const *status = (PLAYER_STATUS const *)Player->ObStrategyBlock->SBdataptr;

	// The level's name: one of the game's own, or a custom one's, which the log has said already
	_snprintf(momentLevel, sizeof(momentLevel) - 1, "%s", (AvP.CurrentEnv >= 0 && AvP.CurrentEnv < I_Num_Environments && Env_List[AvP.CurrentEnv]) ? Env_List[AvP.CurrentEnv]->main : "a level of its own");
	momentLevel[sizeof(momentLevel) - 1] = '\0';

	Net_DescribeConnections(momentNetwork, sizeof(momentNetwork));

	moment.level = momentLevel;
	moment.species = AvP.PlayerType == I_Alien ? "alien" : (AvP.PlayerType == I_Predator ? "predator" : "marine");
	moment.x = Player->ObWorld.vx;
	moment.y = Player->ObWorld.vy;
	moment.z = Player->ObWorld.vz;
	moment.facing = Player->ObEuler.EulerY & 4095;
	// the way the view looks up or down: the game's ViewPanX, 0 to 4095 round a turn, made signed here (positive is down: y grows down). The same number the test runs aim with
	{
		int const pan = status ? (status->ViewPanX & 4095) : 0;
		moment.pitch = pan >= 2048 ? pan - 4096 : pan;
	}
	moment.health = status ? status->Health >> 16 : 0;
	// The slot is checked before it picks from the list, whatever else keeps it in range: -1 means the mark couldn't say
	int const slot = status ? (int)status->SelectedWeaponSlot : -1;
	moment.weapon = (slot >= 0 && slot < MAX_NO_OF_WEAPON_SLOTS) ? (int)status->WeaponSlot[slot].WeaponIDNumber : -1;
	moment.network = momentNetwork[0] ? momentNetwork : NULL;
	momentWaiting = true;

	// SAY marks (-dev -saymarks only; hudson_saymarks.h): the mark key drops a MARK into the probe's log as well
	HudsonSayMarks_Said("F2");
}

// Notes a mark of a menu page, with no player. True when a mark is now waiting for the end of its frame.
bool Mark_ThisPage(const char *page)
{
	if (!page || momentWaiting || !StartAMoment())
	{
		return false;
	}

	moment.page = page;
	momentWaiting = true;
	return true;
}

// The words a mark puts inside its picture, as text chunks: the same line the log gets, already through the log's leaving out of the player (so no user name,
// folder or address), and the same facts as separate keys. words is that line.
static std::vector<std::pair<std::string, std::string> > WordsForThePicture(const std::string &line)
{
	std::vector<std::pair<std::string, std::string> > items;
	std::string build = BuildIdentity_Lines();
	size_t const end = build.find('\n');

	if (end != std::string::npos)
	{
		build.erase(end);
	}

	char at[160];
	_snprintf(at, sizeof(at) - 1, "%d %d %d", moment.x, moment.y, moment.z);
	at[sizeof(at) - 1] = '\0';
	char turn[96];
	_snprintf(turn, sizeof(turn) - 1, "facing %d, pitch %d (4096 round a turn; pitch positive is down)", moment.facing, moment.pitch);
	turn[sizeof(turn) - 1] = '\0';
	char when[32];
	_snprintf(when, sizeof(when) - 1, "%02d:%02d:%02d", moment.hours, moment.minutes, moment.seconds);
	when[sizeof(when) - 1] = '\0';
	char number[16];
	_snprintf(number, sizeof(number) - 1, "%d", moment.number);
	number[sizeof(number) - 1] = '\0';

	items.push_back(std::make_pair(std::string("AvPx mark"), line));
	items.push_back(std::make_pair(std::string("AvPx build"), build));
	items.push_back(std::make_pair(std::string("AvPx mark number"), std::string(number)));
	items.push_back(std::make_pair(std::string("AvPx level"), std::string(moment.level ? moment.level : "")));
	items.push_back(std::make_pair(std::string("AvPx place"), std::string(at)));
	items.push_back(std::make_pair(std::string("AvPx view"), std::string(turn)));
	items.push_back(std::make_pair(std::string("AvPx species"), std::string(moment.species ? moment.species : "")));
	items.push_back(std::make_pair(std::string("AvPx time"), std::string(when)));
	return items;
}

// The words of the XMP packet, which Windows' file Properties shows (Title, Tags, Program name): the mark's number, time, level, place and view as the title, the level,
// the species and the build as tags, and the program with its build. Only numbers and the level's and build's own names: nothing of the player (added 2026-12-22).
static void XmpForThePicture(std::string *title, std::vector<std::string> *tags, std::string *tool)
{
	std::string build = BuildIdentity_Lines();
	size_t const end = build.find('\n');

	if (end != std::string::npos)
	{
		build.erase(end);
	}

	char text[300];
	_snprintf(text, sizeof(text) - 1, "MARK %d at %02d:%02d:%02d: %s, (%d,%d,%d), facing %d, pitch %d", moment.number, moment.hours, moment.minutes, moment.seconds,
		moment.level ? moment.level : "", moment.x, moment.y, moment.z, moment.facing, moment.pitch);
	text[sizeof(text) - 1] = '\0';
	*title = text;
	tags->clear();
	tags->push_back(std::string(moment.level ? moment.level : ""));
	tags->push_back(std::string(moment.species ? moment.species : ""));
	tags->push_back(build);
	*tool = "AvPx, " + build;
}

// The frame as it is now, as a PNG in memory, from the game's own picture of it: never the desktop. Gives back NULL if it can't be made.
static ID3DXBuffer *PictureOfThisFrame(LPDIRECT3DDEVICE9 device)
{
	IDirect3DSurface9 *backBuffer = 0;
	IDirect3DSurface9 *copy = 0;
	ID3DXBuffer *picture = 0;
	D3DSURFACE_DESC size;

	if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer))
		&& SUCCEEDED(backBuffer->GetDesc(&size))
		&& SUCCEEDED(device->CreateOffscreenPlainSurface(size.Width, size.Height, size.Format, D3DPOOL_SYSTEMMEM, &copy, NULL))
		&& SUCCEEDED(device->GetRenderTargetData(backBuffer, copy)))
	{
		// Made in memory and written by Mark_WritePicture, so the file is only ever a new one, in a plain folder (mark_files.h)
		if (FAILED(D3DXSaveSurfaceToFileInMemory(&picture, D3DXIFF_PNG, copy, NULL, NULL)))
		{
			picture = 0;
		}
	}

	if (copy)
	{
		copy->Release();
	}

	if (backBuffer)
	{
		backBuffer->Release();
	}

	return picture;
}

// Once the frame is drawn and before it is shown: if a mark is waiting, saves the picture of the screen with the mark's words inside it (text chunks and the XMP packet), keeps only the newest pictures, writes the line in the log with the player left out, and puts "Mark N saved" on the screen.
void Mark_EndFrame(LPDIRECT3DDEVICE9 device)
{
	if (!momentWaiting)
	{
		return;
	}

	momentWaiting = false;

	std::string const folder = GetSaveFolderPath() ? GetSaveFolderPath() : "";
	bool saved = false;

	// The line, and the same line with the player left out as the log leaves it out, for the picture (log_files.h: the same function and the same things to leave out)
	char words[512];
	Mark_DescribeMoment(moment, words, sizeof(words));
	LogFiles_Private privateThings;
	LogFiles_PrivateGather(privateThings, GetSaveFolderPath());
	std::string const lineForThePicture = LogFiles_LeaveOutThePlayer(std::string(words), privateThings);

	if (device && Mark_FolderIsPlain(folder))
	{
		ID3DXBuffer *const picture = PictureOfThisFrame(device);

		if (picture)
		{
			// the words go in right after the picture's header; if they cannot (not a PNG, or too big), the picture is saved as it is, without them
			std::vector<uint8_t> withWords;
			const uint8_t *const bytes = (const uint8_t *)picture->GetBufferPointer();

			if (!moment.page && MarkPng_AddText(bytes, (size_t)picture->GetBufferSize(), WordsForThePicture(lineForThePicture), &withWords))
			{
				// and the XMP packet, so that Windows' Properties shows the mark; if it cannot be added, the picture goes with its text chunks only
				std::string xmpTitle;
				std::vector<std::string> xmpTags;
				std::string xmpTool;
				std::vector<uint8_t> withXmp;
				XmpForThePicture(&xmpTitle, &xmpTags, &xmpTool);
				std::vector<uint8_t> const &toWrite = MarkPng_AddXmp(withWords.data(), withWords.size(), xmpTitle, xmpTags, xmpTool, &withXmp) ? withXmp : withWords;
				saved = Mark_WritePicture(Mark_PictureName(folder, moment.number), toWrite.data(), (unsigned long)toWrite.size());
			}
			else
			{
				saved = Mark_WritePicture(Mark_PictureName(folder, moment.number), picture->GetBufferPointer(), picture->GetBufferSize());
			}

			picture->Release();
		}
	}

	if (saved)
	{
		Mark_KeepTheNewest(folder, moment.number);
	}

	// The line goes through the log, which leaves out the player's names, folders and addresses (log_files.h)
	LogString(std::string(words) + (saved ? "" : " (its picture couldn't be saved)"));

	char shown[64];
	_snprintf(shown, sizeof(shown) - 1, saved ? "Mark %d saved" : "Mark %d saved, without its picture", moment.number);
	shown[sizeof(shown) - 1] = '\0';
	Show(shown);
}
