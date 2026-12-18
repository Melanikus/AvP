// The test of letting go of a vertex declaration (avpx/renderer/shared/VertexDeclaration.cpp) that the card never made. Written 2026-12-03
// for the AvP port.
//
// WHAT IT TESTS. A VertexDeclaration asks the card for its declaration in Create; a card that refuses leaves it null. Its Release (which its
// destructor calls, as the game's end does for every declaration: ReleaseDirect3D's deletes) asked the card to release it whatever it held,
// and R_ReleaseVertexDeclaration (d3_func.cpp) called Release() on it: on a null, a crash at the game's end. Release must ask the card to let go
// only of a declaration it made, and once let go of, forget it, so it's never let go of twice. The control: one the card made is let go of,
// once.
//
// HOW IT RUNS. tests/build.ps1 compiles it with VertexDeclaration.cpp. The card is stood in: the test's own R_ functions make stand-in
// declarations (or refuse), and count every release they're asked for, and how many were for nothing (null). On the code before the fix, the
// card is asked to release a null: the test's RED.

#include "VertexDeclaration.h"

#include <stdio.h>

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

// The card, stood in: it makes a declaration unless told to refuse, and counts what it's asked to release
static bool cardRefuses = false;
static StandInCardDeclaration made[4];
static int madeCount = 0;
static int releases = 0;
static int releasesOfNothing = 0;
static StandInCardDeclaration *lastReleased = nullptr;
static int releasesOfTheSame = 0;

bool R_CreateVertexDeclaration(class VertexDeclaration *vertexDeclaration)
{
	if (cardRefuses || madeCount == 4)
	{
		return false;
	}

	made[madeCount].number = madeCount;
	vertexDeclaration->declaration = &made[madeCount];
	madeCount++;
	return true;
}

bool R_SetVertexDeclaration(class VertexDeclaration &)
{
	return true;
}

bool R_ReleaseVertexDeclaration(class VertexDeclaration &declaration)
{
	releases++;

	if (!declaration.declaration)
	{
		releasesOfNothing++;   // d3_func.cpp's would call Release() on this null: the crash
	}
	else if (declaration.declaration == lastReleased)
	{
		releasesOfTheSame++;   // the card's would let go of one already let go of
	}

	lastReleased = declaration.declaration;
	return true;
}

int main()
{
	// The control: a declaration the card made is let go of once, by its destructor
	{
		VertexDeclaration declaration;
		declaration.Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
		Check(declaration.Create() && declaration.declaration != nullptr, "the card makes a declaration (the control)");
	}

	Check(releases == 1 && releasesOfNothing == 0, "one the card made is let go of when it's destroyed, once");

	// One the card refused: nothing to let go of, by Release or by its destructor
	cardRefuses = true;
	int const before = releases;

	{
		VertexDeclaration declaration;
		declaration.Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
		Check(!declaration.Create() && declaration.declaration == nullptr, "the card refuses one: it stays null");
		declaration.Release();
	}

	Check(releasesOfNothing == 0, "the card is never asked to let go of a declaration it never made (the crash at the game's end)");
	Check(releases == before, "and isn't asked to let go of anything for it");

	// Let go of, then destroyed: let go of once, never twice
	cardRefuses = false;
	int const beforeTwice = releases;

	{
		VertexDeclaration declaration;
		declaration.Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
		Check(declaration.Create(), "the card makes another");
		declaration.Release();
		Check(declaration.declaration == nullptr, "once let go of, the declaration is forgotten");
	}

	Check(releases == beforeTwice + 1 && releasesOfTheSame == 0, "let go of, then destroyed: the card lets go of it once, never twice");

	// THE WATER'S STREAM (added 2026-12-05 for the AvP port): a second list of vertices counts its places from its own start, and four 16-bit whole
	// numbers (SHORT4) take 8 bytes, so what follows them on that list starts 8 in
	{
		VertexDeclaration declaration;
		declaration.Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
		declaration.Add(1, VDTYPE_SHORT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);
		declaration.Add(1, VDTYPE_FLOAT1, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 2);
		Check(declaration.elements.size() == 3 && declaration.elements[1].stream == 1 && declaration.elements[1].offset == 0 &&
		      declaration.elements[2].offset == 8, "four 16-bit numbers on a second list: at its start, 8 bytes long");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
