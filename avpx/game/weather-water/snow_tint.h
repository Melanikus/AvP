// snow_tint.h: THE SNOW'S DEVELOPER TINT, on or off. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// With the tint on, every layer of the snow is drawn in a flat colour of its own instead of its look, so a test (or a person) can tell which
// layer draws what, near and far: the ground's snow blue (on a steep floor orange, in a footprint yellow), the cornices red, the side snow
// green, the flood cyan. Only for developers: -dev -rendersnowtint turns it on from the start (winmain.cpp), and nothing else changes when it is
// off. The renderer (flood_snow_draw.cpp) reads it each frame and hands each layer's pixel shader its colour (c30: x 1 when on, y z w the colour).

#ifndef SNOW_TINT_H
#define SNOW_TINT_H

inline bool &AvPxSnowTint_On()
{
	static bool on = false;
	return on;
}

// THE SNOW'S ALPHA TEST (-dev -rendersnowalphatest; added 2026-12-22, to prove where the snow is see-through): the level is painted flat pure RED just
// before the snow is drawn (its depth kept, so the snow is still hidden where the level is in front of it), every snow pass is drawn flat pure BLUE
// with its OWN alpha and blend unchanged, and nothing drawn after the snow shows (the fog, the flakes, the drips, the particles, the gun, the HUD): the
// frame as it stood right after the snow is put back at the frame's end. So a picture reads blue where the snow is solid, red where there is none,
// and magenta where it is see-through. Off, nothing changes.
inline bool &AvPxSnowAlphaTest_On()
{
	static bool on = false;
	return on;
}

// THE VIEW'S NAME IN THE TEST VIEW (2026-12-23, asked about in these words, relayed: "There is a J mode that doesn't name"). The view key's places say their name
// on the screen with the HUD's message, and the test view puts its kept frame back over the HUD: its two places (SNOW ALPHA TEST, WATER MOTION) showed no name. So
// for a few seconds after the key lands on one of them the put-back LEAVES THE MESSAGE'S CORNER of the screen alone: the HUD's messages are written from the top
// left down. The corner is ours: the left half of the top third (the message is one line under the top; unproven until seen on a screen, so it is wide). A picture
// taken inside those seconds carries the corner as the game drew it (the level, the HUD and the name), not the test's colours; a run that never presses the key
// (every measured run: the launch word) is never changed.
// The parts of a width x height frame that are put back while the corner is left: at most two, each left, top, right, bottom (right and bottom not included). With
// a frame too small to share out (under 8 a side), or a size that is none, one part: the whole frame, or nothing for no size. Returns how many
inline int AvPxSnowAlphaTest_PartsRoundTheMessage(long width, long height, long parts[2][4])
{
	if (width <= 0 || height <= 0)
	{
		return 0;
	}

	if (width < 8 || height < 8)
	{
		parts[0][0] = 0; parts[0][1] = 0; parts[0][2] = width; parts[0][3] = height;
		return 1;
	}

	long const cornerRight = width / 2, cornerBottom = height / 3;

	parts[0][0] = cornerRight; parts[0][1] = 0; parts[0][2] = width; parts[0][3] = height;         // the right half, top to bottom
	parts[1][0] = 0; parts[1][1] = cornerBottom; parts[1][2] = cornerRight; parts[1][3] = height;   // the left half under the corner
	return 2;
}

int const kAvPxSnowAlphaTestNameSeconds = 3;   // ours: a second longer than the HUD keeps a message (huddefs.h ON_SCREEN_MESSAGE_LIFETIME, 2 s)

// -rendersnowalphatest=N: the test for the first N seconds of play only (from the first frame the snow is drawn), then the normal view in the same run,
// so a picture of each can be taken from the same place (asked for in these words, relayed: "show me the picture for 2 seconds and then switch to
// normal view"). 0: on for the whole run (plain -rendersnowalphatest)
inline long &AvPxSnowAlphaTest_Seconds()
{
	static long seconds = 0;
	return seconds;
}

// THE SNOW'S PROBE (-dev -rendersnowprobe=x,z, world mm): the log lists the cut's snow outline near that place once, when its mesh is made
// (flood_snow_draw.cpp TellEdgeDistances), to name what makes a hanging edge there
struct AvPxSnowProbePlace
{
	bool set = false;
	float x = 0.0f, z = 0.0f;
};

inline AvPxSnowProbePlace &AvPxSnowProbe()
{
	static AvPxSnowProbePlace place;
	return place;
}

// "x,z" read: two whole numbers, each maybe with a '-', at most 8 digits, one comma between, nothing after but a space or the end (a launch word is
// outside input, Tao 3). False, and nothing set, for anything else
inline bool AvPxSnowProbe_Read(const char *text, float *x, float *z)
{
	long values[2] = { 0, 0 };
	int at = 0;

	for (int which = 0; which < 2; which++)
	{
		bool const negative = text[at] == '-';
		at += negative ? 1 : 0;
		int digits = 0;
		long value = 0;

		while (text[at] >= '0' && text[at] <= '9' && digits < 8)
		{
			value = value * 10 + (text[at] - '0');
			at++;
			digits++;
		}

		if (digits == 0 || (text[at] >= '0' && text[at] <= '9'))
		{
			return false;
		}

		values[which] = negative ? -value : value;

		if (which == 0)
		{
			if (text[at] != ',')
			{
				return false;
			}

			at++;
		}
	}

	if (text[at] != '\0' && text[at] != ' ' && text[at] != '\t')
	{
		return false;
	}

	*x = (float)values[0];
	*z = (float)values[1];
	return true;
}

#ifdef USE_D3D9
void AvPxSnowAlphaTest_PaintTheLevelRed();    // d3d_render.cpp, just before the snow (flood_snow_draw.cpp)
void AvPxSnowAlphaTest_KeepTheFrame();        // just after the snow
void AvPxSnowAlphaTest_PutTheFrameBack();     // d3_func.cpp R_EndScene, before the scene ends
void AvPxSnowAlphaTest_LeaveTheMessage();     // the view key landed on a place of the test view: the message's corner is left alone for kAvPxSnowAlphaTestNameSeconds
#else
inline void AvPxSnowAlphaTest_PaintTheLevelRed() {}
inline void AvPxSnowAlphaTest_KeepTheFrame() {}
inline void AvPxSnowAlphaTest_PutTheFrameBack() {}
inline void AvPxSnowAlphaTest_LeaveTheMessage() {}
#endif

#endif
