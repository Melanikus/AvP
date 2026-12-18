// The test of the texture manager's slots around a lost device (avpx/renderer/shared/TextureManager.cpp). Written 2026-11-23 by Melanikus (Frost) for the AvP port.
//
// WHAT IT TESTS
//
// When Direct3D loses its device (another program takes the screen, the window is resized, the computer sleeps), every texture that lives only on the card
// (TextureUsage_Dynamic, D3DPOOL_DEFAULT) has to be released before the device can be reset, and made again after (d3_func.cpp ReleaseVolatileResources and
// CreateVolatileResources: Tex_ReleaseDynamicTextures, then Tex_ReloadDynamicTextures). Its owner keeps its number, its texID_t, all the while. The texture
// manager hands each slot of its list to one texture at a time, and gives a slot again once it is free. These are the rules that keep a number from ever
// meaning someone else's texture (the class of bug Dietrich found in CloudyImageNumber, and Drake's first hole in the editor's live picker panes' safety case):
//   (A) a texture its owner released is never made again by the reset: its slot is free, and stays free
//   (B) one texture the reset can't make again doesn't stop the others being made again
//   (C) a slot whose texture is released only for the reset is still its owner's: a texture made in between is never given it
//   (D) the owner releasing a texture that is waiting for the reset frees its slot then, so the reset doesn't make it again
// And a PICTURE DRAWN INTO ON THE CARD (TextureUsage_RenderTarget, for the level editor's live picker panes; added 2026-11-23):
//   (E) it is released for the reset as a Dynamic one is (a reset with one still held fails), and made again after, with its own usage
//   (F) it is never locked: Tex_Lock refuses it without asking the card (one on the card alone can't be locked)
// And EVERY TEXTURE WITH ITS OWN NUMBER (added 2026-12-01 by Melanikus (Drake), Bishop's FMV index card):
//   (G) Tex_GetNamesAndIDs gives each valid texture with its own slot, also after an empty slot before it, and lists no empty slot: the video screens take
//       their picture's number from it (FmvCutscenes.cpp ScanImagesForFMVs)
// And A NUMBER THAT ISN'T ON THE LIST (added 2026-12-03: a 1-pixel picture the card wouldn't lock kept its default number, which can be past the list's end):
//   (H) Tex_Lock, Tex_Unlock, Tex_LockCopy and Tex_UnlockCopy refuse it, without asking the card, rather than reading past the list's end;
//       Tex_GetDimensions, Tex_GetTextureDetails, Tex_GetName and Tex_GetTexture give the manager's own stand-in entry (not valid, no
//       texture, no name, 0 x 0); and Tex_Release refuses it in words on the console, rather than throwing
// And A PICTURE OPENED BY A WHOLE PATH (added 2026-12-14, the level editor's own copy of our clouds):
//   (I) Tex_CreateFromRIMAt refuses a file that isn't a picture in words that say the name it was given, never the path (a whole path holds the
//       player's own folder names); Tex_CreateFromRIM, the control, says the path, so the check can see one
// The card is stood in: the test's own R_CreateTexture and R_ReleaseTexture make and free stand-in textures, count what was made, and can be told to fail one.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with the manager's own TextureManager.cpp (and the RimLoader and FileStream it reads pictures with). The program gives back a
// non-zero result if anything failed.
//
// RED FIRST: on avpx_main 3703b4da, (A), (B), (C) and (D) all fail. On 90e45543 with TextureUsage_RenderTarget only named (its red), (E) and (F) fail.
// (G) fails with Tex_GetNamesAndIDs numbering each texture by its place among the valid ones, as the video screens did (the FMV index card's red).
// (H) stops the program at its first row on avpx_main d1afeff2: the standard library's bounds check catches the read past the list's end. Its rows
// for the four that hand back what's in the slot, and for Tex_Release, stop it at Tex_GetDimensions on 0ab63983 (the locks' fix).
// (I) is a new function's, so before it there is nothing to call; its red is planet_picture_test's: the game's clouds were given to Tex_CreateFromRIM by
// their whole path.

#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "TextureManager.h"
#include "FastFile.h"
#include "texture_relief.h"

#ifdef _WIN32
#ifndef _MSVC_STL_HARDENING
#error "texture_manager_test needs the standard library's bounds checks: build it with /D_MSVC_STL_HARDENING=1"
#endif
#elif !defined(_GLIBCXX_ASSERTIONS)   // on Linux, gcc's own bounds checks (tests/every_test/every_test.h; modified 2026-12-15 for the AvP port)
#error "texture_manager_test needs the standard library's bounds checks: on Linux, build it with -D_GLIBCXX_ASSERTIONS (tests/build-linux.sh does)"
#endif

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// ---- the game's numbers for its two special textures (d3_func.cpp makes them as the device starts; the test does, below)
texID_t NO_TEXTURE = 0;
texID_t MISSING_TEXTURE = 1;

// ---- THE CARD, stood in: what R_CreateTexture made, and the one name it is told to fail
static int cardMade = 0;                     // stand-in textures made so far
static std::vector<std::string> madeNames;   // the name of each texture made, in order
static std::string failName;                 // a texture of this name can't be made
static std::vector<TextureUsage> madeUsages; // the usage each was made with, in order
static int cardLocks = 0;                    // locks the card was asked for

bool R_CreateTexture(uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usageType, Texture &texture)
{
	texture.texture = NULL;

	if (!failName.empty() && texture.name == failName)
	{
		return false;
	}

	texture.texture = new StandInCardTexture();
	texture.texture->number = ++cardMade;
	texture.bitsPerPixel = (uint8_t)bitsPerPixel;
	texture.width = (uint16_t)width;
	texture.height = (uint16_t)height;
	texture.realWidth = (uint16_t)width;
	texture.realHeight = (uint16_t)height;
	texture.usage = usageType;
	texture.isValid = true;
	madeNames.push_back(texture.name);
	madeUsages.push_back(usageType);
	return true;
}

static int cardReleased = 0;                 // textures the card was asked to let go of

void R_ReleaseTexture(Texture &texture)
{
	cardReleased++;
	delete texture.texture;
	texture.texture = NULL;
}

void R_UnsetTexture(texID_t)
{
}

bool R_LockTexture(Texture &, uint8_t **, uint32_t *, enum TextureLock)
{
	cardLocks++;
	return false;
}

bool R_UnlockTexture(Texture &)
{
	return false;
}

bool R_CreateTextureWithCopies(uint32_t, uint32_t, Texture &)
{
	return false;
}

bool R_CreateDxt5TextureWithCopies(uint32_t, uint32_t, uint32_t, Texture &)
{
	return false;
}

bool R_LockTextureCopy(Texture &, uint32_t, uint8_t **, uint32_t *)
{
	return false;
}

bool R_UnlockTextureCopy(Texture &, uint32_t)
{
	return false;
}

bool R_CreateTextureFromFile(const std::string &, Texture &)
{
	return false;
}

bool R_CreateTallFontTexture(AVPTEXTURE &, enum TextureUsage, Texture &)
{
	return false;
}

bool R_CreateTextureFromAvPTexture(AVPTEXTURE &, enum TextureUsage, Texture &)
{
	return false;
}

// ---- the rest of the game the manager reaches, stood in
static int errorsSaid = 0;                   // lines the console was given as errors
static std::string lastErrorSaid;            // and the last of them

void Con_PrintError(const std::string &words)
{
	errorsSaid++;
	lastErrorSaid = words;
}

void Con_PrintMessage(const std::string &)
{
}

FastFileHandle *FF_Find(const std::string &)
{
	return 0;
}

const std::string &FF_GetFastFileName(int32_t)
{
	static std::string none;
	return none;
}

// FileStream says in the game's log why a file too big to read isn't read (avpx/engine/files/input_file_size.h). Every file this test opens is small,
// so it never says anything there; this stand-in for the game's log writes nowhere.
void LogString(const std::string &)
{
}

namespace Util
{
	void FtoBslash(std::string &text)
	{
		for (size_t i = 0; i < text.size(); i++)
		{
			text[i] = (text[i] == '/') ? '\\' : text[i];
		}
	}
}

// the relief pictures (texture_relief.cpp): the manager tells them a texture went; nothing is held here
TextureRelief::TextureRelief(size_t, size_t, size_t)
{
}

void TextureRelief::ForgetPicture(texID_t)
{
}

TextureRelief textureRelief;

// ---- the test
static bool Valid(texID_t id)
{
	return Tex_GetTextureDetails(id).isValid;
}

// a lost device as d3_func.cpp handles it: every texture that lives only on the card released, then (after the reset) made again; the names made again
// are given back
static void ReleaseForTheReset()
{
	Tex_ReleaseDynamicTextures();
}

static std::vector<std::string> MakeAgainAfterTheReset()
{
	size_t const before = madeNames.size();

	Tex_ReloadDynamicTextures();
	return std::vector<std::string>(madeNames.begin() + before, madeNames.end());
}

static std::string Names(std::vector<std::string> const &names)
{
	std::string all;

	for (std::string const &name : names)
	{
		all += (all.empty() ? "\"" : ", \"") + name + "\"";
	}

	return all.empty() ? "none" : all;
}

int main()
{
	printf("texture_manager_test: the texture manager's slots around a lost device\n");

	// the game's two special textures first, as d3_func.cpp makes them as the device starts
	StandInCardTexture *const missing = new StandInCardTexture();
	StandInCardTexture *const white = new StandInCardTexture();
	MISSING_TEXTURE = Tex_AddTexture("missing", missing, 1, 1, 32, TextureUsage_Normal);
	NO_TEXTURE = Tex_AddTexture("white", white, 1, 1, 32, TextureUsage_Normal);

	// Each check starts on slots of its own, so no other check's failure can make it pass or fail.

	// ---- (C) a slot whose texture is released only for the reset is still its owner's
	texID_t const b = Tex_Create("dynamic_b", 64, 64, 32, TextureUsage_Dynamic);
	texID_t const c = Tex_Create("dynamic_c", 64, 64, 32, TextureUsage_Dynamic);
	ReleaseForTheReset();
	texID_t const e = Tex_Create("normal_e", 32, 32, 32, TextureUsage_Normal);

	Check(e != MISSING_TEXTURE && e != b && e != c, "(C) a texture made while dynamic_b and dynamic_c wait for the reset is given another slot (it got slot " +
		std::to_string((unsigned long long)e) + "; theirs are " + std::to_string((unsigned long long)b) + " and " + std::to_string((unsigned long long)c) + ")");

	std::vector<std::string> const madeC = MakeAgainAfterTheReset();

	Check(Valid(b) && Valid(c) && Valid(e) && Tex_GetName(b) == "dynamic_b" && Tex_GetName(c) == "dynamic_c" && Tex_GetName(e) == "normal_e",
		"(C) after the reset each slot holds its own texture again: dynamic_b, dynamic_c and normal_e (slots " + std::to_string((unsigned long long)b) + ", " +
		std::to_string((unsigned long long)c) + " and " + std::to_string((unsigned long long)e) + " hold \"" + Tex_GetName(b) + "\", \"" + Tex_GetName(c) + "\" and \"" +
		Tex_GetName(e) + "\"; made again: " + Names(madeC) + ")");

	// ---- (B) one the reset can't make again doesn't stop the others
	texID_t const f = Tex_Create("dynamic_f", 64, 64, 32, TextureUsage_Dynamic);
	texID_t const g = Tex_Create("dynamic_g", 64, 64, 32, TextureUsage_Dynamic);
	ReleaseForTheReset();
	failName = "dynamic_f";
	std::vector<std::string> const madeB = MakeAgainAfterTheReset();
	failName.clear();

	Check(f < g && !Valid(f) && Valid(g), "(B) the reset can't make dynamic_f again, and still makes dynamic_g again after it (made again: " + Names(madeB) + ")");

	// ---- (D) the owner releasing one that waits for the reset frees its slot then
	ReleaseForTheReset();
	Tex_Release(g);
	std::vector<std::string> const madeD = MakeAgainAfterTheReset();
	bool madeG = false;

	for (std::string const &name : madeD)
	{
		madeG = madeG || name == "dynamic_g";
	}

	Check(!Valid(g) && !madeG, "(D) dynamic_g, released by its owner while it waited for the reset, is not made again (made again: " + Names(madeD) + ")");

	// ---- (A) released by its owner: never made again by the reset
	texID_t const a = Tex_Create("dynamic_a", 64, 64, 32, TextureUsage_Dynamic);
	Tex_Release(a);
	ReleaseForTheReset();
	std::vector<std::string> const madeA = MakeAgainAfterTheReset();
	bool madeNameless = false;

	for (std::string const &name : madeA)
	{
		madeNameless = madeNameless || name.empty();
	}

	Check(a != MISSING_TEXTURE && !Valid(a) && !madeNameless, "(A) a texture its owner released is not made again by the reset, nor anything in its slot (made again: " +
		Names(madeA) + ")");

	// ---- (E) a picture drawn into on the card: released for the reset, and made again with its own usage
	texID_t const atlas = Tex_Create("editor_atlas", 256, 256, 32, TextureUsage_RenderTarget);
	bool const atlasMade = atlas != MISSING_TEXTURE && Valid(atlas) && Tex_GetTextureDetails(atlas).usage == TextureUsage_RenderTarget;
	ReleaseForTheReset();
	bool const releasedForReset = atlasMade && !Valid(atlas) && Tex_GetTextureDetails(atlas).texture == NULL;
	size_t const usagesBefore = madeUsages.size();
	std::vector<std::string> const madeE = MakeAgainAfterTheReset();
	bool madeAsTarget = false;

	for (size_t i = usagesBefore; i < madeUsages.size(); i++)
	{
		madeAsTarget = madeAsTarget || (madeNames[i] == "editor_atlas" && madeUsages[i] == TextureUsage_RenderTarget);
	}

	Check(atlasMade, "(E) a texture drawn into on the card is made, with its own usage");
	Check(releasedForReset, "(E) and released for the reset, as a Dynamic one is (a reset with one still held fails)");
	Check(Valid(atlas) && madeAsTarget, "(E) and made again after the reset, still one drawn into (made again: " + Names(madeE) + ")");

	// ---- (F) never locked
	uint8_t *pixels = reinterpret_cast<uint8_t *>(1);
	uint32_t pitch = 7;
	int const locksBefore = cardLocks;
	bool const locked = Tex_Lock(atlas, &pixels, &pitch);

	Check(!locked && pixels == NULL && cardLocks == locksBefore, "(F) a texture drawn into on the card is never locked: Tex_Lock refuses it without asking the card");

	// ---- (G) every texture with its own number, after an empty slot before it (a film's or a level's picture let go of)
	texID_t const goes = Tex_Create("let_go", 64, 64, 32, TextureUsage_Normal);
	texID_t const screen = Tex_Create("graphics\\FMVs\\triggered_plot.RIM", 128, 128, 32, TextureUsage_Normal);
	Tex_Release(goes);

	std::vector<Tex_NamedTexture> named;
	Tex_GetNamesAndIDs(named);

	bool eachItsOwn = !named.empty();
	size_t validSlots = 0;
	texID_t screenSaid = MISSING_TEXTURE;

	for (Tex_NamedTexture const &one : named)
	{
		eachItsOwn = eachItsOwn && Valid(one.textureID) && Tex_GetName(one.textureID) == one.name;
		screenSaid = (one.name == "graphics\\FMVs\\triggered_plot.RIM") ? one.textureID : screenSaid;
	}

	for (texID_t slot = 0; slot <= screen; slot++)
	{
		validSlots += Valid(slot) ? 1 : 0;
	}

	Check(goes < screen && !Valid(goes) && Valid(screen), "(G) the picture let go of left an empty slot (" + std::to_string((unsigned long long)goes) +
		") before the screen's picture (slot " + std::to_string((unsigned long long)screen) + ")");
	Check(screenSaid == screen, "(G) Tex_GetNamesAndIDs gives the screen's picture its own slot, " + std::to_string((unsigned long long)screen) + " (it said " +
		std::to_string((unsigned long long)screenSaid) + ")");
	Check(eachItsOwn, "(G) and every texture it lists is there under that number, by that name, so no empty slot is listed");
	Check(named.size() >= validSlots, "(G) and it lists every texture there is (" + std::to_string((unsigned long long)named.size()) + " listed, " +
		std::to_string((unsigned long long)validSlots) + " up to the screen's)");

	// ---- (H) a number that isn't on the list
	texID_t const beyond = 100000;
	uint8_t *beyondData = reinterpret_cast<uint8_t *>(1);
	uint32_t beyondPitch = 7;
	int const locksBeforeBeyond = cardLocks;

	Check(!Tex_Lock(beyond, &beyondData, &beyondPitch) && beyondData == NULL && cardLocks == locksBeforeBeyond,
		"(H) Tex_Lock with a number past the list's end refuses, without asking the card");
	Check(!Tex_Unlock(beyond), "(H) Tex_Unlock refuses it too");
	Check(!Tex_LockCopy(beyond, 0, &beyondData, &beyondPitch), "(H) and Tex_LockCopy");
	Check(!Tex_UnlockCopy(beyond, 0), "(H) and Tex_UnlockCopy");

	// The ones that hand back what's in the slot get the manager's own stand-in entry for a number that isn't on the list: not valid, no
	// texture, no name, 0 x 0
	uint32_t beyondWidth = 7;
	uint32_t beyondHeight = 7;
	Tex_GetDimensions(beyond, beyondWidth, beyondHeight);
	Check(beyondWidth == 0 && beyondHeight == 0, "(H) Tex_GetDimensions gives 0 x 0 for it");
	Check(!Tex_GetTextureDetails(beyond).isValid && Tex_GetTextureDetails(beyond).texture == NULL, "(H) Tex_GetTextureDetails gives an entry that isn't valid, with no texture");
	Check(Tex_GetName(beyond).empty(), "(H) Tex_GetName gives no name");
	Tex_GetName(beyond) = "written into";
	Check(Tex_GetName(beyond).empty(), "(H) and a name written into what it gave is gone the next time (no slot was written)");
	Check(Tex_GetTexture(beyond) == NULL || Tex_GetTexture(beyond) == Tex_GetTexture(MISSING_TEXTURE), "(H) Tex_GetTexture gives the missing picture's texture, or none");

	int const errorsBefore = errorsSaid;
	int const releasedBefore = cardReleased;
	Tex_Release(beyond);
	Check(errorsSaid == errorsBefore + 1, "(H) Tex_Release refuses it in words, on the console, rather than throwing");
	Check(cardReleased == releasedBefore, "(H) and the card is asked to let go of nothing");

	// (I) A PICTURE OPENED BY A WHOLE PATH (Tex_CreateFromRIMAt, added 2026-12-14: the level editor's own copy of our pictures, planet_picture.h THE
	// SECOND FOLDER). A whole path holds the player's own folder names, the Windows user's among them, and players paste the log, so the words a refused
	// one gets say the name it is given, never the path. The file starts "ILBM" and then has no part a .rim can have, so the reader refuses it.
	char *const temp = _tempnam(NULL, "texmgr");
	std::string const folder = std::string(temp ? temp : "texmgrtest") + "-TheUsersOwnName";
	free(temp);
	std::string const notAPicture = folder + "\\clouds.rim";
	_mkdir(folder.c_str());
	FILE *const bad = fopen(notAPicture.c_str(), "wb");

	if (bad)
	{
		fwrite("ILBMZZZZ", 1, 8, bad);
		fclose(bad);
	}

	// the control: by its path alone (Tex_CreateFromRIM), the name is the path, and the words hold the folder, so the check below can see it
	int const errorsBeforePath = errorsSaid;
	Check(Tex_CreateFromRIM(notAPicture) == MISSING_TEXTURE && errorsSaid == errorsBeforePath + 1 && lastErrorSaid.find("TheUsersOwnName") != std::string::npos,
		"(I) the control: refused by Tex_CreateFromRIM, whose words name the file by its path");

	int const errorsBeforeAt = errorsSaid;
	texID_t const refused = Tex_CreateFromRIMAt(notAPicture, "graphics/AvPx/sky/clouds.rim", "graphics/AvPx/sky/clouds.rim (the editor's own copy)");
	Check(refused == MISSING_TEXTURE && errorsSaid == errorsBeforeAt + 1, "(I) by Tex_CreateFromRIMAt, refused in words too");
	Check(lastErrorSaid.find("The picture graphics/AvPx/sky/clouds.rim (the editor's own copy) isn't used, because ") == 0
		&& lastErrorSaid.find("TheUsersOwnName") == std::string::npos && lastErrorSaid.find(folder) == std::string::npos,
		"(I) and its words say the name it was given, never the path (not printed here: a failure's words would hold this test's folder)");

	remove(notAPicture.c_str());
	_rmdir(folder.c_str());

	Tex_DeInit();

	printf(checksFailed ? "texture_manager_test: %d checks FAILED\n" : "texture_manager_test: all checks passed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
