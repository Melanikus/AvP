// render_null_states.cpp: the game's render states (renderStates.h) for the renderer that draws nothing (avp_headless). Written 2026-12-15 for the
// AvP port.
//
// WHAT IT IS. The game asks the card for how a polygon mixes with what is drawn, for depth writes, for lines or filled polygons, and for each stage's
// filtering and wrapping, and it reads back one of them (WireFrameModeIsOn, RenderList.cpp). With no card, only the record is kept: each call changes
// CurrentRenderStates exactly as avpx/renderer/direct3d9/d3_func.cpp's does, so the game reads back what it would read on Windows. render_gl_states.cpp is the same
// for OpenGL, with the card's calls. Without it the game's reads of the record (the wire frame switch, each stage's filtering) would find nothing. READ FIRST:
// renderStates.h. The stage numbers the game gives are checked here (StageIsInTheRecord) before they index the record.

#include <stdint.h>
#include <string>

#include "3dc.h"
#include "renderStates.h"
#include "logstring.h"

// The record of the card's settings that the whole game reads (d3_func.cpp has Direct3D 9's)
RENDERSTATES CurrentRenderStates;

// The helpers this file keeps to itself: how many stages the record of the card's settings has, and the check that a stage is in it.
namespace
{
	// How many stages the record has a filtering and a wrapping for (8)
	uint32_t const kStagesInTheRecord = sizeof(CurrentRenderStates.FilteringMode) / sizeof(CurrentRenderStates.FilteringMode[0]);

	// d3_func.cpp writes a stage past the record's end without asking; here such a stage changes nothing, and says so
	bool StageIsInTheRecord(uint32_t stage, const char *forWhat)
	{
		if (stage < kStagesInTheRecord)
		{
			return true;
		}

		LogDebugString(std::string(forWhat) + ": there is no stage " + std::to_string(stage) + " in the record of the card's settings");
		return false;
	}
}

// ChangeTranslucencyMode: sets how a polygon mixes with what is drawn. Here: only the game's record of the setting is changed.
void ChangeTranslucencyMode(enum TRANSLUCENCY_TYPE translucencyRequired)
{
	CurrentRenderStates.TranslucencyMode = translucencyRequired;
}

// ChangeZWriteEnable: sets whether drawing writes to the depth buffer. Here: only the game's record is changed (a value that is neither enabled nor disabled changes nothing).
void ChangeZWriteEnable(enum ZWRITE_ENABLE zWriteEnable)
{
	if (zWriteEnable != ZWRITE_ENABLED && zWriteEnable != ZWRITE_DISABLED && CurrentRenderStates.ZWriteEnable != zWriteEnable)
	{
		// d3_func.cpp asserts here, in a debug build only; the record takes the number either way, as there
		LogDebugString("Unrecognized ZWriteEnable mode");
	}

	CurrentRenderStates.ZWriteEnable = zWriteEnable;
}

// CheckWireFrameMode: sets whether polygons are drawn as lines. Here: only the game's record is changed.
void CheckWireFrameMode(int shouldBeOn)
{
	CurrentRenderStates.WireFrameModeIsOn = shouldBeOn ? 1 : 0;
}

// ChangeFilteringMode: sets how a stage smooths a picture. Here: only the game's record is changed; a stage past the record's end changes nothing and is said in the log.
void ChangeFilteringMode(uint32_t samplerIndex, enum FILTERING_MODE_ID filteringRequired)
{
	if (!StageIsInTheRecord(samplerIndex, "ChangeFilteringMode") || CurrentRenderStates.FilteringMode[samplerIndex] == filteringRequired)
	{
		return;
	}

	CurrentRenderStates.FilteringMode[samplerIndex] = filteringRequired;

	if (filteringRequired != FILTERING_BILINEAR_OFF && filteringRequired != FILTERING_BILINEAR_ON)
	{
		LogDebugString("Unrecognized filtering mode\n");
	}
}

// ChangeTextureAddressMode: sets what a stage does past a picture's edge. Here: only the game's record is changed; a stage past the record's end changes nothing and is said in the log.
void ChangeTextureAddressMode(uint32_t samplerIndex, enum TEXTURE_ADDRESS_MODE textureAddressMode)
{
	if (StageIsInTheRecord(samplerIndex, "ChangeTextureAddressMode"))
	{
		CurrentRenderStates.TextureAddressMode[samplerIndex] = textureAddressMode;
	}
}
