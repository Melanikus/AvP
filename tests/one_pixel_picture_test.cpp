// The test of a 1-pixel picture (3dc/one_pixel_picture.cpp) on a card that won't make it. Written 2026-12-03 for the AvP
// port.
//
// WHAT IT TESTS. InitialiseDirect3D makes two 1-pixel pictures (missing, white). It asked the card for each, logged a refusal, and then locked
// the texture anyway: on a card that refused, a null, so the game crashed while it started. A refused picture must never be locked, and its id
// must still be given out, with no texture behind it, so everything that names MISSING_TEXTURE or NO_TEXTURE holds (and releasing it lets go
// of nothing: R_ReleaseTexture skips a null). The control: the card is asked to make it, once.
//
// HOW IT RUNS. tests/build.ps1 compiles it with one_pixel_picture.cpp. The card is render_tripwire_device.h's stand-in, made from the Windows
// SDK's own d3d9.h by tools/gen-tripwire.js: it refuses every call and gives back null, and this test counts each call. On the code before the
// fix, the program dies at the lock (an access violation): the test's RED.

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

#include "render_tripwire_device.h"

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

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
