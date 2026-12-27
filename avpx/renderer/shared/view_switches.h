// The two things a player can change while playing: how the world is lit, and whether shadows are drawn. Written 2026-11-05 for the AvP port.
//
// LIGHTING has four choices, and SHADOWS is on or off. Either can be set whatever the other says, so there are eight ways the world can look.
// SHADOWAMBIENT is a third word, and only changes which lights cast those shadows: see light_choice.h. It goes the same way as the other two.
// Both are console commands, so they can go on any key: BIND L LIGHTING. They also have keys of their own, L and H unless the player chooses others on the rendering page: see view_keys.h.
//
// WHEN THEY CHANGE: the drawing code reads these many times a frame, and a command can arrive at any moment. So a command only notes what it was asked for, and the
// change happens in one place, ViewSwitches_ApplyAsked in d3d_render.cpp, after one frame's shadows and before the next frame's lights. No frame sees half of a
// change. Only one thing is noted for each, so a key that's bound twice still changes things once a press. A batch file can easily leave a key bound twice.
//
// EVERYTHING OFF: with Gouraud and no shadows, the view itself goes to OFF, which is exactly how the game has always drawn. Turning either back on returns to the
// view it left, as long as nothing else has moved it. -shadowsoff starts here, and so does a card that can't draw the rest. A new player starts with the lighting per pixel and
// the shadows on: see view_settings_start.h, and view_settings.cpp, which keeps what they choose.
//
// J, FOR DEVELOPERS: J picks what the shadow pass shows. LIGHTING and SHADOWS decide what its FINAL view draws, and the other views are for looking inside the pass, so
// they show what they're named for. With everything off, FINAL and OFF would be the same thing, so J goes straight past FINAL.
//
// This file holds only the decisions, with nothing of the game in it, so that tests/view_switches_test.cpp can run them.
//
// IT ALSO HOLDS the console's other view commands for this run of the game (the weather's, the water's, the sun's and the sky's, the shoulder lamp's,
// the pixel look's and the relief's), each defined in d3d_render.cpp; the readers of the words each command takes, which refuse anything but their own
// words (a line typed or read from a file is outside input); and the developer's two key rounds (THE VIEW KEYS' ROUNDS, below): J and Shift+J walk the
// developer's views, H and Shift+H the shadow views, so the J paragraph above describes the round as it was before the shadow views moved to H.
//
// Modified 2026-11-08 for the AvP port:
//   a new player starts with the lighting per pixel and the shadows on, not with everything off (view_settings_start.h)

#ifndef VIEW_SWITCHES_H
#define VIEW_SWITCHES_H

#include <stddef.h>

// The four ways the world can be lit
enum LightingChoice
{
	kLightingGouraud,   // the game's own lighting, worked out at each polygon's corners and blended across it. Where -shadowsoff starts, and a card that can't draw the others
	kLightingPerPixel,  // lights are added per pixel, on flat surfaces. Where a new player starts, and where -reliefoff starts
	kLightingNormals,   // lights are added per pixel, and each pixel's map tilts which way it faces
	kLightingRelief,    // the same, and a ray marched through each pixel's height makes the surface stand out from its polygon. See Lighting_WordsOnScreen for when it can't
	kLightingChoices
};

extern int LightingNow;      // one of the choices above. It's what was asked for, which a card may not be able to draw: see Lighting_Drawn
extern int ShadowVolumesOn;  // 1 draws shadows, 0 doesn't
extern int ShadowAmbientOn;  // 1 lets the map's lights with no corona cast shadows too, 0 doesn't. See light_choice.h

// What's really being drawn, whatever was asked for. Only for the thread that draws, because asking can make the pictures if they aren't there yet.
int LightingReallyDrawn();

// At the game's start, before any frame: the two switches and the view that goes with them.
void ViewSwitches_SetAtStart(int lighting, int volumes);

// The two commands, for the console to call
void ShadowsCommand(char *words);
// The console's LIGHTING command: notes the choice asked for (the change is made at the end of the frame)
void LightingCommand(char *words);
// The snow's balls, the height fog and the side snow's wall pattern, from the console: for the developer alone (d3d_render.cpp DevCommandCanAct)
void SnowBallsCommand(char *words);
void HeightFogCommand(char *words);
void WallPatternCommand(char *words);
// WATERPROBE: what the card's water knows of the place the player stands on, written to the log (avpx_weather_buildup.h AvPxBuildUp_TellUnderCoverAtPlayer): for the developer alone
void WaterProbeCommand(char *words);
// The console's SHADOWAMBIENT command: notes whether lights with no corona cast shadows too
void ShadowAmbientCommand(char *words);

// AvPx's water as its triangles' lines (d3d_render.cpp, THE WATER'S WIRE IN THE GAME; added 2026-12-05 for the AvP port): the console's WATERWIRE, and
// on from the start with the launch word -renderwaterwire (winmain.cpp)
void WaterWireCommand(char *words);
// Turns the water's wire view on or off
void WaterWire_Set(bool on);

// The wind on AvPx's water, the game's own (d3d_render.cpp, THE WIND ON THE WATER, FOR NOW; added 2026-12-05 for the AvP port): it blows on every
// surface whose record carries no wind of its own (a record has carried one since layout 6), and turned off it turns off every surface's, its own
// too. The console's WATERWIND, and from the start the launch word -renderwaterwind (winmain.cpp: toward 90 degrees at strength 50).
// On from the start as it is (toward 90 at 50); off with WATERWIND OFF, or from the start with the launch word -renderwaterwindoff. Its sea's size, 0
// to 1000 (0 from the start: the sea as it was), since 2026-12-05 for the AvP port
void WaterWindCommand(char *words);
// Sets the wind as WATERWIND does: toward direction, 0 to 359 degrees, at strength 0 to 100 (0: no wind), its sea's size 0 to
// AvPxWaterCard::kMostSeaSize. A wind that can't be is taken as none, and the log says so
void WaterWind_Set(int direction, int strength, int size);
// The launch word -renderwaterwind=<direction>,<strength>,<size> (since 2026-12-05 for the AvP port): value is what follows its '=', length letters
void WaterWind_SetFromLaunch(char const *value, size_t length);

// The sun and the sky's look, from the console (avpx/game/weather-water/sun_light.h; added 2026-12-05 for the AvP port): SUN, SUNTIME, SUNDAY, SUNSHOW,
// AIR, PULSAR, BLACKHOLE, LATTICE, DOTS, SKY, SKYCLOUDS and SKYSTARS. A level can carry its own sun as well (the AVPXSUNS record,
// sun_settings.h), but not the sky's colour, clouds or stars. For everyone: they only change how this machine draws the level. See
// d3d_render.cpp.
void SunCommand(char *words);
// The console's SUNTIME command, with the words typed after it (see sun_light.h)
void SunTimeCommand(char *words);
// The console's SUNDAY command, with the words typed after it
void SunDayCommand(char *words);
// The console's SUNSHOW command, with the words typed after it
void SunShowCommand(char *words);
// The console's AIR command, with the words typed after it
void AirCommand(char *words);
// The console's PULSAR command, with the words typed after it
void PulsarCommand(char *words);
// The console's BLACKHOLE command, with the words typed after it
void BlackHoleCommand(char *words);
// The console's LATTICE command, with the words typed after it
void LatticeCommand(char *words);
// The console's DOTS command: the size of the lattice's dots, or OFF
void DotsCommand(char *words);
// The console's SKY command, with the words typed after it
void SkyCommand(char *words);
// The console's SKYCLOUDS command, with the words typed after it
void SkyCloudsCommand(char *words);
// The console's SKYSTARS command, with the words typed after it
void SkyStarsCommand(char *words);

// How long the shoulder lamp takes to catch up with the view, for this run of the game. See shoulder_lamp.h.
void LampFollowCommand(char *words);

// How big and how strong its spot is, for this run of the game, playing alone. A network game keeps them as built. See shoulder_lamp.h.
void LampSpotSizeCommand(char *words);
// The console's LAMPINTENSITY command: how strong the lamp's spot is
void LampIntensityCommand(char *words);

// How the player's own lamp looks when it could be a real light, playing alone: see LAMPLOOK in shoulder_lamp.h. Added 2026-11-11
// for the AvP port.
void LampLookCommand(char *words);

// The lamp's look, playing alone: its strength, its half-distance, its cone, its spill, where the painted cone starts, and how the painted spot falls away. A network
// game keeps them as built. See THE LAMP'S LOOK in shoulder_lamp.h (R-LAMP-1). Added 2026-11-14 for the AvP port.
void LampStrengthCommand(char *words);
// The console's LAMPHALFDISTANCE command: the lamp's half-distance
void LampHalfDistanceCommand(char *words);
void LampRangeCommand(char *words);   // LAMPRANGE: how far the lamp reaches (added 2026-12-21 for the AvP port)
void LampAutoByRangeCommand(char *words);   // LAMPAUTOBYRANGE: one knob for the lamp, in metres (added 2026-12-21 for the AvP port)
// The console's LAMPCONE command: the lamp's cone
void LampConeCommand(char *words);
// The console's LAMPSPILL command: the lamp's spill
void LampSpillCommand(char *words);
// The console's LAMPSHOULDER command: where the painted cone starts
void LampShoulderCommand(char *words);
// The console's LAMPSPOTHALFDISTANCE command: how the painted spot falls away
void LampSpotHalfDistanceCommand(char *words);

// How a lamp's light looks per pixel, for this run of the game, playing alone with -dev. See pixel_look.h.
void PixelGlowCommand(char *words);
// The console's PIXELCURVE command: the curve of a lamp's light per pixel
void PixelCurveCommand(char *words);
// The console's PIXELLEVEL command: the level of a lamp's light per pixel
void PixelLevelCommand(char *words);

// For developers, to judge a depth map or a normal map on the spot: which way round is it, and how deep should it be? They do nothing without -dev, or in a network game, and the tag shows them.
//   RELIEFFLIP          swaps which of black and white is the polygon's level, in the depth map
//   TILTFLIP            swaps bumps and dents, in the normal map
//   RELIEFDEPTH 0.08    how deep the depth map's deepest part is, as a fraction of a picture's width
void ReliefFlipCommand();
// The console's TILTFLIP command: swaps bumps and dents in the normal map
void TiltFlipCommand();
// The console's SHADOWEVENGAP command, with the words typed after it
void ShadowEvenGapCommand(char *words);
// The console's RELIEFDEPTH command: how deep the depth map's deepest part is
void ReliefDepthCommand(char *words);

// Whether the depth map's black and white are swapped (RELIEFFLIP)
extern bool ReliefHeightFlipped;
// Whether bumps and dents are swapped in the normal map (TILTFLIP)
extern bool ReliefTiltFlipped;
// How deep the depth map's deepest part is now, as a fraction of a picture's width
extern float ReliefDepthNow;

// How deep it starts
float const kReliefDepthAtStart = 0.06f;
float const kReliefDepthMost = 0.2f;     // Past about this the walk's 16 steps are too far apart to land on anything thin.

// A depth somebody typed. Anything that isn't a number between the ends comes back as the nearest end, and a thing that isn't a number at all as no depth. So this is what makes
// the shader's depth safe to use, whatever is typed.
inline float ReliefDepth_Clamped(float asked)
{
	if (!(asked > 0.0f))
	{
		return 0.0f;
	}

	return asked < kReliefDepthMost ? asked : kReliefDepthMost;
}

// What a command can leave noted for the end of the frame. Anything else is the setting asked for: 0 or 1 for SHADOWS, or a LightingChoice.
enum
{
	kAskedNothing = -1,
	kAskedNext = -2     // SHADOWS: the opposite of what it is now. LIGHTING: the next choice along
};

// True for a space, tab or line end
inline bool SwitchWords_IsSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Leaves out any spaces around the words. A line from a batch file can easily end with some.
inline void SwitchWords_Trim(char const *words, char const **start, size_t *length)
{
	while (SwitchWords_IsSpace(*words))
	{
		words++;
	}

	size_t size = 0;

	while (words[size])
	{
		size++;
	}

	while (size > 0 && SwitchWords_IsSpace(words[size - 1]))
	{
		size--;
	}

	*start = words;
	*length = size;
}

// Whether the words are this one, in capitals or not. wanted is in capitals.
inline bool SwitchWords_Are(char const *start, size_t length, char const *wanted)
{
	size_t i = 0;

	for (; i < length; i++)
	{
		char const c = start[i];
		char const capital = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;

		if (!wanted[i] || capital != wanted[i])
		{
			return false;
		}
	}

	return wanted[i] == 0;
}

// The words after a command's name come from whoever typed them, or from a file, so only these exact ones count, and anything else is refused.
// A number isn't read with the usual functions, because to those "ABC" is 0, which would turn something off.
// Each of these gives back false for words it doesn't know, and then leaves asked as it was.

// SHADOWS: nothing switches it, 0 is off, and 1 is on
inline bool SwitchWords_ShadowsAsk(char const *words, int *asked)
{
	if (!words)
	{
		return false;
	}

	char const *start;
	size_t length;
	SwitchWords_Trim(words, &start, &length);

	if (length == 0)
	{
		*asked = kAskedNext;
	}
	else if (SwitchWords_Are(start, length, "0"))
	{
		*asked = 0;
	}
	else if (SwitchWords_Are(start, length, "1"))
	{
		*asked = 1;
	}
	else
	{
		return false;
	}

	return true;
}

// SHADOWAMBIENT: nothing switches it, and OFF or 0 is off, and ON or 1 is on. Shadows_AfterAsking below works out what that comes to.
inline bool SwitchWords_ShadowAmbientAsk(char const *words, int *asked)
{
	if (!words)
	{
		return false;
	}

	char const *start;
	size_t length;
	SwitchWords_Trim(words, &start, &length);

	if (length == 0)
	{
		*asked = kAskedNext;
	}
	else if (SwitchWords_Are(start, length, "0") || SwitchWords_Are(start, length, "OFF"))
	{
		*asked = 0;
	}
	else if (SwitchWords_Are(start, length, "1") || SwitchWords_Are(start, length, "ON"))
	{
		*asked = 1;
	}
	else
	{
		return false;
	}

	return true;
}

// LIGHTING: nothing goes to the next choice. The numbers are their places in the cycle, counting from 1, and the names work too.
inline bool SwitchWords_LightingAsk(char const *words, int *asked)
{
	if (!words)
	{
		return false;
	}

	char const *start;
	size_t length;
	SwitchWords_Trim(words, &start, &length);

	if (length == 0)
	{
		*asked = kAskedNext;
	}
	else if (SwitchWords_Are(start, length, "1") || SwitchWords_Are(start, length, "GOURAUD"))
	{
		*asked = kLightingGouraud;
	}
	else if (SwitchWords_Are(start, length, "2") || SwitchWords_Are(start, length, "PERPIXEL"))
	{
		*asked = kLightingPerPixel;
	}
	else if (SwitchWords_Are(start, length, "3") || SwitchWords_Are(start, length, "NORMALS"))
	{
		*asked = kLightingNormals;
	}
	else if (SwitchWords_Are(start, length, "4") || SwitchWords_Are(start, length, "RELIEF"))
	{
		*asked = kLightingRelief;
	}
	else
	{
		return false;
	}

	return true;
}

// LATTICE (added 2026-12-06 for the AvP port): how thick a shielded world's lattice is, and whether it is the mirror kind (sun_light.h, HOW
// THICK A LATTICE IS). What the words asked for: refused, a thickness, or the mirror.
enum LatticeAsked
{
	kLatticeRefused,     // words it doesn't know: the number is left as it was
	kLatticeThickness,   // the number is the thickness in hundredths, 0 to kLatticeMostHundredths, or -1 for OFF: none asked for, so as thick as its star needs
	kLatticeMirror       // the number is 1 for MIRROR (a white overcast with no disc) and 0 for MIRROR OFF
};

int const kLatticeMostHundredths = 300;   // sun_light.h's kThickestLattice (3), in hundredths

// The thickness is one whole number of one to three digits and nothing else, so "ABC", "-1", "1E2" or "12 3" is refused, never read as some
// other number. MIRROR OFF takes one or more spaces between its two words. Nothing at all is refused too: there is no thickness to switch to
inline int SwitchWords_LatticeAsk(char const *words, int *number)
{
	if (!words)
	{
		return kLatticeRefused;
	}

	char const *start;
	size_t length;
	SwitchWords_Trim(words, &start, &length);

	if (SwitchWords_Are(start, length, "OFF"))
	{
		*number = -1;
		return kLatticeThickness;
	}

	if (SwitchWords_Are(start, length, "MIRROR"))
	{
		*number = 1;
		return kLatticeMirror;
	}

	// MIRROR, at least one space, then OFF. The words end with no space (they were trimmed), so what follows the spaces is never empty
	if (length > 6 && SwitchWords_Are(start, 6, "MIRROR") && SwitchWords_IsSpace(start[6]))
	{
		size_t at = 6;

		while (at < length && SwitchWords_IsSpace(start[at]))
		{
			at++;
		}

		if (SwitchWords_Are(start + at, length - at, "OFF"))
		{
			*number = 0;
			return kLatticeMirror;
		}

		return kLatticeRefused;
	}

	if (length < 1 || length > 3)
	{
		return kLatticeRefused;
	}

	int hundredths = 0;

	for (size_t at = 0; at < length; at++)
	{
		if (start[at] < '0' || start[at] > '9')
		{
			return kLatticeRefused;
		}

		hundredths = hundredths * 10 + (start[at] - '0');
	}

	if (hundredths > kLatticeMostHundredths)
	{
		return kLatticeRefused;
	}

	*number = hundredths;
	return kLatticeThickness;
}

// DOTS (added 2026-12-06 for the AvP port): how big the CDSE-QDOT lattice's dots are, 0 to kDotsMost, or OFF (sun_light.h, DOTS THAT
// TUNE A SKY). The size is one whole number of one to three digits and nothing else, as LATTICE's thickness is, so "ABC", "-1", "1E2" or
// "12 3" is refused, never read as some other number, and so is nothing at all. Gives back true with the size in number, or -1 for OFF;
// false for words it doesn't know, and then number is left as it was.
int const kDotsMost = 100;   // sun_light.h's SunSums::kLargestDots

// Reads the words of DOTS: OFF gives -1; a whole number of one to three digits up to kDotsMost gives that number. Anything else is refused and number is left as it was.
inline bool SwitchWords_DotsAsk(char const *words, int *number)
{
	if (!words)
	{
		return false;
	}

	char const *start;
	size_t length;
	SwitchWords_Trim(words, &start, &length);

	if (SwitchWords_Are(start, length, "OFF"))
	{
		*number = -1;
		return true;
	}

	if (length < 1 || length > 3)
	{
		return false;
	}

	int dots = 0;

	for (size_t at = 0; at < length; at++)
	{
		if (start[at] < '0' || start[at] > '9')
		{
			return false;
		}

		dots = dots * 10 + (start[at] - '0');
	}

	if (dots > kDotsMost)
	{
		return false;
	}

	*number = dots;
	return true;
}

// WALLPATTERN: nothing switches it, OLD is the face's own pattern (0) and WORLD the world's noise (1). Shadows_AfterAsking works out what that comes to.
inline bool SwitchWords_WallPatternAsk(char const *words, int *asked)
{
	if (!words)
	{
		return false;
	}

	char const *start;
	size_t length;
	SwitchWords_Trim(words, &start, &length);

	if (length == 0)
	{
		*asked = kAskedNext;
	}
	else if (SwitchWords_Are(start, length, "OLD"))
	{
		*asked = 0;
	}
	else if (SwitchWords_Are(start, length, "WORLD"))
	{
		*asked = 1;
	}
	else
	{
		return false;
	}

	return true;
}

// The shadows switch after a command: unchanged for nothing asked, flipped for "next", else 1 or 0 as asked
inline int Shadows_AfterAsking(int now, int asked)
{
	if (asked == kAskedNothing)
	{
		return now;
	}

	if (asked == kAskedNext)
	{
		return now ? 0 : 1;
	}

	return asked ? 1 : 0;
}

// Whether this choice reads the maps
inline bool Lighting_UsesMaps(int choice)
{
	return choice == kLightingNormals || choice == kLightingRelief;
}

// Whether this choice can be drawn right now. The game's own lighting always can. mapsThere says whether the pictures that hold the maps, and what draws them, are all there. marchThere
// says whether the shader that marches through a height picture could be made, which only Relief needs.
inline bool Lighting_IsThere(int choice, bool mapsThere, bool perPixelThere, bool marchThere = true)
{
	return choice == kLightingGouraud
		|| (choice == kLightingPerPixel && perPixelThere)
		|| (choice == kLightingNormals && perPixelThere && mapsThere)
		|| (choice == kLightingRelief && perPixelThere && mapsThere && marchThere);
}

// What really gets drawn when this is what was asked for
inline int Lighting_Drawn(int asked, bool mapsThere, bool perPixelThere, bool marchThere = true)
{
	if (Lighting_IsThere(asked, mapsThere, perPixelThere, marchThere))
	{
		return asked;
	}

	// Relief with no march still has its maps, so it's as near as it can get
	if (asked == kLightingRelief && perPixelThere && mapsThere)
	{
		return kLightingNormals;
	}

	return perPixelThere ? kLightingPerPixel : kLightingGouraud;
}

// What LightingNow becomes. If a choice asked for isn't there, it stays as it was.
//
// When a card can't draw per pixel, a press can't change anything anyway, so it also leaves what was asked for alone. That can be true for just a moment around a device
// reset, and this way the lighting a player chose comes back afterwards.
inline int Lighting_AfterAsking(int now, int asked, bool mapsThere, bool perPixelThere, bool marchThere = true)
{
	if (asked == kAskedNothing)
	{
		return now;
	}

	if (asked != kAskedNext)
	{
		return Lighting_IsThere(asked, mapsThere, perPixelThere, marchThere) ? asked : now;
	}

	if (!perPixelThere)
	{
		return now;
	}

	// From what's on the screen, so that a press never lands on what's already there. Gouraud is always there, so this always finds one.
	int choice = Lighting_Drawn(now, mapsThere, perPixelThere, marchThere);

	do
	{
		choice = (choice + 1) % kLightingChoices;
	}
	while (!Lighting_IsThere(choice, mapsThere, perPixelThere, marchThere));

	return choice;
}

// What the command calls each choice
inline char const *Lighting_Word(int choice)
{
	return (choice == kLightingRelief) ? "RELIEF" : (choice == kLightingNormals) ? "NORMALS" : (choice == kLightingPerPixel) ? "PERPIXEL" : "GOURAUD";
}

// What a saved setting calls a choice. Only the exact words count: no numbers, and nothing at all isn't a choice, because this comes from a file anyone can edit. Gives back false,
// and leaves choice alone, for anything else.
inline bool Lighting_FromSavedWord(char const *words, int *choice)
{
	if (!words)
	{
		return false;
	}

	char const *start;
	size_t length;
	SwitchWords_Trim(words, &start, &length);

	for (int candidate = 0; candidate < kLightingChoices; candidate++)
	{
		if (SwitchWords_Are(start, length, Lighting_Word(candidate)))
		{
			*choice = candidate;
			return true;
		}
	}

	return false;
}

// Where the menu's line goes, when the player has moved it from last to pressed. The line goes round and round, one step at a time, so it can only have gone one way. A choice that
// can't be drawn is passed over in that same direction, so the player can always get to everything that is there. Gouraud always is, so this always finds one.
inline int Lighting_MenuStep(int last, int pressed, bool mapsThere, bool perPixelThere, bool marchThere = true)
{
	int const step = ((last + 1) % kLightingChoices == pressed) ? 1 : kLightingChoices - 1;
	int choice = ((pressed % kLightingChoices) + kLightingChoices) % kLightingChoices;

	for (int tried = 0; tried < kLightingChoices; tried++)
	{
		if (Lighting_IsThere(choice, mapsThere, perPixelThere, marchThere))
		{
			return choice;
		}

		choice = (choice + step) % kLightingChoices;
	}

	return kLightingGouraud;
}

// What the screen calls it. Relief can be chosen and still not be marching: its shader may not have been made, or something on this frame stops it, such as a mirror or a vision mode. Then it
// draws what NORMALS draws, and it says so instead of claiming to be something it isn't.
inline char const *Lighting_WordsOnScreen(int choice, bool marching)
{
	return (choice == kLightingRelief && !marching) ? "RELIEF, DRAWN AS NORMALS" : Lighting_Word(choice);
}

// What the view becomes after the switches have changed. It only moves when everything goes off, or stops being off. If J has moved it away from OFF in between, it stays
// where J put it.
inline int View_AfterSwitches(int viewNow, int viewOff, bool wereAllOff, bool areAllOff, int *viewToComeBackTo)
{
	if (areAllOff && !wereAllOff)
	{
		if (viewNow != viewOff)
		{
			*viewToComeBackTo = viewNow;
		}

		return viewOff;
	}

	if (wereAllOff && !areAllOff && viewNow == viewOff)
	{
		return *viewToComeBackTo;
	}

	return viewNow;
}

// THE VIEW KEYS' ROUNDS (2026-12-23: Shift+J goes back a view, the shadow views moved to H, and the snow's balls, the fog and the wall pattern
// are console commands, no longer places of J).
// A developer's view is ONE PLACE at a time, of the places below. Two keys walk them, each its own round, and with Shift held the same round the other way:
//   THE DEV VIEWS' KEY (J): OFF, FINAL, NORMALS, NORMAL LINES, WATER/SNOW PASSES, WATER/SNOW ALPHA TEST, WATER MOTION, WATER MOTION CHEVRONS, WATER MOTION ON THE
//     PICTURE (the real picture with the motion colours and chevrons over the water alone, laid on the real water mesh; 2026-12-23),
//     WATER/SNOW CUT, and
//     round to OFF (the three named for both show the snow's and the water's passes alike: anything that is about both is named
//     for both).
//     FINAL is passed over when LIGHTING and SHADOWS are both off (the top of this file says why), and the three water places when the card's build-up is not water.
//   THE SHADOWS KEY (H), for the developer alone: SHADOWS ON, SHADOWS OFF, EDGES, POLYGONS, RED VOLUMES, MASK, and round to ON. The first two are the key's own
//     switch, which is all it does for everyone else; the other four are places like the dev views' and are reached under the same guard as theirs.
// The order and the passing over are here, pure, so that going back can never disagree with going on: both are one step along one list. What each place sets up
// and puts back is said by what it HOLDS; the game moves from a place to another by putting back what the first holds and the second does not, then setting up
// what the second holds and the first did not (d3d_render.cpp View_GoToPlace). Each key leaves the other's place: one view at a time.
enum ViewPlace
{
	kViewPlaceOff, kViewPlaceFinal, kViewPlaceNormals, kViewPlaceLines, kViewPlaceSnowPasses, kViewPlaceSnowAlphaTest, kViewPlaceWaterMotion, kViewPlaceWaterChevrons,
	kViewPlaceWaterOnPicture, kViewPlaceSnowCut,                                                       // the dev views' key's round, in its order: the first kViewDevPlaces
	kViewPlaceEdges, kViewPlacePolygons, kViewPlaceRedVolumes, kViewPlaceMask,   // the shadow views, on the shadows key
	kViewPlaces
};

int const kViewDevPlaces = kViewPlaceSnowCut + 1;

// What a place holds while the view is on it: the normals' lines; the snow's tint; the colour test view; the card's own view (its motion map, or that with
// chevrons); the cover by the cut
enum
{
	kViewHoldsLines = 1, kViewHoldsTint = 2, kViewHoldsColourTest = 4, kViewHoldsCardView = 8, kViewHoldsCut = 16
};

inline unsigned ViewPlace_Holds(int place)
{
	switch (place)
	{
		case kViewPlaceLines: return kViewHoldsLines;
		case kViewPlaceSnowPasses: return kViewHoldsTint;
		case kViewPlaceSnowAlphaTest: return kViewHoldsColourTest;
		case kViewPlaceWaterMotion: return kViewHoldsColourTest | kViewHoldsCardView;      // the colour test stays on from the place before
		case kViewPlaceWaterChevrons: return kViewHoldsColourTest | kViewHoldsCardView;    // the same two; only the card's view differs
		case kViewPlaceWaterOnPicture: return kViewHoldsCardView;                          // the card's view alone: the colour test is put back, the picture is the real one
		case kViewPlaceSnowCut: return kViewHoldsCut;
		default: return 0;
	}
}

// The shadow pass's view a place is drawn in, by that pass's own numbers (d3d_render.cpp ToyShadowsView: 0 OFF, 1 FINAL, 2 EDGES, 3 POLYGONS, 4 RED VOLUMES,
// 5 MASK, 6 NORMALS; held equal there). Every place that is the real picture with something on it is FINAL
inline int ViewPlace_View(int place)
{
	switch (place)
	{
		case kViewPlaceOff: return 0;
		case kViewPlaceEdges: return 2;
		case kViewPlacePolygons: return 3;
		case kViewPlaceRedVolumes: return 4;
		case kViewPlaceMask: return 5;
		case kViewPlaceNormals: return 6;
		default: return 1;
	}
}

// The game's own number for one of the snow's and the water's places (d3d_render.cpp SnowPassesViewOn), 0 for a place that is none of them
inline int ViewPlace_SnowNumber(int place)
{
	switch (place)
	{
		case kViewPlaceSnowPasses: return 1;
		case kViewPlaceSnowCut: return 2;
		case kViewPlaceSnowAlphaTest: return 5;
		case kViewPlaceWaterMotion: return 7;
		case kViewPlaceWaterChevrons: return 8;
		case kViewPlaceWaterOnPicture: return 9;
		default: return 0;
	}
}

// The place the view is on, from the three things the game keeps: the shadow pass's view, whether the lines are on, and the snow's number. A snow number counts
// first, then the lines, then the view; anything that is none of them reads as OFF
inline int ViewPlace_Of(int view, bool linesOn, int snowNumber)
{
	for (int place = 0; snowNumber != 0 && place < kViewPlaces; place++)
	{
		if (ViewPlace_SnowNumber(place) == snowNumber)
		{
			return place;
		}
	}

	if (linesOn)
	{
		return kViewPlaceLines;
	}

	switch (view)
	{
		case 1: return kViewPlaceFinal;
		case 2: return kViewPlaceEdges;
		case 3: return kViewPlacePolygons;
		case 4: return kViewPlaceRedVolumes;
		case 5: return kViewPlaceMask;
		case 6: return kViewPlaceNormals;
		default: return kViewPlaceOff;
	}
}

inline bool ViewPlace_IsAShadowView(int place)
{
	return place >= kViewPlaceEdges && place <= kViewPlaceMask;
}

// Whether the dev views' round passes a place over: FINAL with LIGHTING and SHADOWS both off, the water's three places when the card's build-up is not water
inline bool ViewRound_DevPassesOver(int place, bool allOff, bool water)
{
	return (place == kViewPlaceFinal && allOff) || ((place == kViewPlaceWaterMotion || place == kViewPlaceWaterChevrons || place == kViewPlaceWaterOnPicture) && !water);
}

// The place the dev views' key moves to: the next on its round, or with back the one before, passing over what is passed over. From a place that is not on its
// round (a shadow view, a number that is no place) it steps as from OFF
inline int ViewRound_DevStep(int place, bool back, bool allOff, bool water)
{
	int at = (place >= 0 && place < kViewDevPlaces) ? place : kViewPlaceOff;

	for (int tries = 0; tries < kViewDevPlaces; tries++)
	{
		at = (at + (back ? kViewDevPlaces - 1 : 1)) % kViewDevPlaces;

		if (!ViewRound_DevPassesOver(at, allOff, water))
		{
			return at;
		}
	}

	return kViewPlaceOff;
}

// THE SHADOWS KEY'S ROUND for the developer: its own switch's two places, then the four shadow views
enum ShadowRoundPlace
{
	kShadowRoundOn, kShadowRoundOff, kShadowRoundEdges, kShadowRoundPolygons, kShadowRoundRedVolumes, kShadowRoundMask, kShadowRoundPlaces
};

// Where the shadows key stands: on a shadow view when the view is on one, else on its switch as the switch is
inline int ShadowRound_Of(bool shadowsOn, int viewPlace)
{
	return ViewPlace_IsAShadowView(viewPlace) ? kShadowRoundEdges + (viewPlace - kViewPlaceEdges) : (shadowsOn ? kShadowRoundOn : kShadowRoundOff);
}

inline int ShadowRound_Step(int place, bool back)
{
	int const at = (place >= 0 && place < kShadowRoundPlaces) ? place : kShadowRoundOn;

	return (at + (back ? kShadowRoundPlaces - 1 : 1)) % kShadowRoundPlaces;
}

// The view's place for a place of the shadows key's round: one of the four shadow views, or -1 for the switch's own two
inline int ShadowRound_ViewPlace(int place)
{
	return (place >= kShadowRoundEdges && place <= kShadowRoundMask) ? kViewPlaceEdges + (place - kShadowRoundEdges) : -1;
}

#endif
