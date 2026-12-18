// The test of a 1-pixel picture (avpx/renderer/direct3d9/one_pixel_picture.cpp) on a card that won't make it. Written 2026-12-03 for the AvP
// port.
//
// WHAT IT TESTS. InitialiseDirect3D makes two 1-pixel pictures (missing, white). It asked the card for each, logged a refusal, and then locked
// the texture anyway: on a card that refused, a null, so the game crashed while it started. A refused picture must never be locked, and its id
// must still be given out, with no texture behind it, so everything that names MISSING_TEXTURE or NO_TEXTURE holds (and releasing it lets go
// of nothing: R_ReleaseTexture skips a null). The control: the card is asked to make it, once.
//
// AND A CARD THAT MAKES THE PICTURE BUT WON'T LOCK IT (added 2026-12-03). The picture was neither let go of nor given its id: the texture
// leaked, and MISSING_TEXTURE or NO_TEXTURE kept its default number, which names another picture, or a slot past the texture list's end. Now
// the texture is let go of and the id given out with no texture behind it, as for a picture the card won't make. The control: the card is
// asked to lock it, once.
//
// HOW IT RUNS. tests/build.ps1 compiles it with one_pixel_picture.cpp. The cards are render_tripwire_device.h's stand-ins, made from the
// Windows SDK's own d3d9.h by tools/gen-tripwire.js: they refuse every call and give back null, and this test counts each call. The second
// card is the first with one method of its own: CreateTexture gives out the stand-in texture, which refuses to be locked. On the code before
// the fix, the program dies at the first card's lock (an access violation): the test's RED; before the second fix, the second card's rows
// fail.

#include <windows.h>
#include <d3d9.h>
#include <intrin.h>
#include <stdio.h>
#include <string.h>
#include <string>

// The stand-in card counts each call it gets, by its number in TripwireCallNames
static int callsByNumber[512];
static int deviceCalls = 0;

static void Tripwire_Note(int call, void *)
{
	callsByNumber[call]++;
	deviceCalls++;
}

// The stand-in texture counts each call it gets too, by its number in TripwireTextureCallNames
static int textureCallsByNumber[64];

static void Tripwire_NoteTexture(int call, void *)
{
	textureCallsByNumber[call]++;
}

#include "render_tripwire_device.h"

// A card that makes the picture and then won't lock it: its CreateTexture gives out the stand-in texture, whose every call refuses (LockRect
// among them). Everything else it's asked, it refuses as the first card does.
class LockRefusingDevice : public TripwireDevice
{
public:
	TripwireTexture texture;
	int made = 0;

	STDMETHOD(CreateTexture)(UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9 **picture, HANDLE *)
	{
		made++;
		*picture = &texture;
		return D3D_OK;
	}
};

#include "one_pixel_picture.h"
#include "TextureManager.h"

static int checks = 0;
static int checksFailed = 0;

static void Check(bool ok, const char *what)
{
	checks++;

	if (!ok)
	{
		checksFailed++;
	}

	printf("%s: %s\n", ok ? "ok" : "FAILED", what);
	fflush(stdout);
}

// How many times the stand-in was asked for this call
static int Calls(const char *name)
{
	for (int i = 0; i < TRIPWIRE_CALLS; i++)
	{
		if (strcmp(TripwireCallNames[i], name) == 0)
		{
			return callsByNumber[i];
		}
	}

	return -1;
}

// How many times the stand-in texture was asked for this call
static int TextureCalls(const char *name)
{
	for (int i = 0; i < TRIPWIRE_TEXTURE_CALLS; i++)
	{
		if (strcmp(TripwireTextureCallNames[i], name) == 0)
		{
			return textureCallsByNumber[i];
		}
	}

	return -1;
}

// The texture manager and the logs, stood in: what was given an id, and what was said
static int added = 0;
static std::string addedName;
static r_Texture addedTexture = reinterpret_cast<r_Texture>(1);
static int errorsSaid = 0;

texID_t Tex_AddTexture(const std::string &textureName, r_Texture texture, uint32_t, uint32_t, uint32_t, enum TextureUsage)
{
	added++;
	addedName = textureName;
	addedTexture = texture;
	return 42;
}

void Con_PrintError(const std::string &)
{
	errorsSaid++;
}

void LogDxError(HRESULT, int, const char *)
{
}

int main()
{
	TripwireDevice refusing;
	texID_t id = 7;

	Check(Calls("CreateTexture") == 0, "(the stand-in card has been asked nothing yet)");
	MakeOnePixelPicture(&refusing, "missing", D3DCOLOR_XRGB(255, 0, 255), id, "not made", "not locked");

	Check(true, "a card that refuses the picture: the game goes on (it locked the null the card gave back: a crash while it started)");
	Check(Calls("CreateTexture") == 1, "the card was asked to make the picture, once (the control)");
	Check(deviceCalls == 1, "and asked nothing else");
	Check(errorsSaid >= 1, "the console says the card wouldn't make it");
	Check(added == 1 && addedName == "missing" && addedTexture == nullptr && id == 42,
		"the picture still has its id, given out with no texture behind it");

	// A card that makes the picture and then won't lock it
	LockRefusingDevice lockRefusing;
	texID_t second = 7;
	added = 0;
	addedName.clear();
	addedTexture = reinterpret_cast<r_Texture>(1);
	errorsSaid = 0;
	MakeOnePixelPicture(&lockRefusing, "white", D3DCOLOR_XRGB(255, 255, 255), second, "not made", "not locked");

	Check(lockRefusing.made == 1 && TextureCalls("LockRect") == 1, "a card that makes the picture and won't lock it: it was asked to lock it, once (the control)");
	Check(TextureCalls("UnlockRect") == 0, "and the picture isn't unlocked, as it never was locked");
	Check(errorsSaid >= 1, "the console says the card wouldn't lock it");
	Check(TextureCalls("Release") == 1, "the picture the card made is let go of (it was kept, with nothing in it: a texture leaked)");
	Check(added == 1 && addedName == "white" && addedTexture == nullptr && second == 42,
		"and it still has its id, given out with no texture behind it (it had none: the id kept its default, which can name another picture)");

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
