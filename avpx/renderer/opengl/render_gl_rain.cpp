// render_gl_rain.cpp: AvPx's rain drawn with OpenGL. Written 2026-12-15 for the AvP port.
//
// d3d_render.cpp makes the level's drops (RainWorld_Make) as plain numbers into whatever sink it is given, and at the end of each frame's last drawing asks the renderer to
// draw the raining modules that are on screen (AvPxRain_DrawOnCard). This is OpenGL's side of both: a sink that keeps the drops and sends them to a buffer of our own, and the
// draw, with shaders/glsl/avpx/rain.vsh.glsl and shaders/glsl/rain.psh.glsl. The numbers it draws with are the Direct3D 9 draw's, one for one: the view and the projection, the
// camera and the rain's clock, how far the rain is drawn, and how shut each door is.

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"
#include "render_math.h"
#include "renderStates.h"
#include "logstring.h"
#include "platform_time.h"
#include "avpx_data.h"
#include "avpx_rain_doors.h"
#include "avpx_weather_ask.h"      // whether it is snow (drawn white through here, as it always was) or rain
#include "avpx_weather_buildup.h"  // AvPxCardWater_RainMmPerHour: the rain the card fills with, which the rain's look follows
#include "card_material.h"         // AvPxRain_LookFor, AvPxRain_PassShift, the sky's light and the near streak's width: the Direct3D 9 draw's own numbers
#include "avpx_rain_card.h"
#include "render_gl_card.h"

#include <string.h>
#include <vector>

// The game's record of the view being drawn (view, eye place and the rest)
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;
// How long the last frame took, in the game's time units
extern int NormalFrameTime;
extern float ViewMatrix[12];   // the camera's view of the level for this frame (kshape.cpp)

// What rain keeps for itself: its program, its buffer of drops and the sink that gathers them
namespace
{
	// A corner as rain.vsh.glsl reads it (RainWorldCorner, avpx_rain_card.h)
	RenderGLCard::Input const kInputs[3] = { { "Column", 4, 0 }, { "Drop", 4, 16 }, { "Door", 3, 32 } };

	// The program that moves and draws a drop (rain.vsh.glsl with rain.psh.glsl)
	RenderGLCard::Program program;
	// The level's drops on the card, made once a level
	RenderGLCard::Corners drops;
	bool tried = false;   // the level's drops were made, or tried and refused: not tried again this level

	// The drops, kept in memory while they are written and sent to the card when the maker says it is done
	class DropsToOpenGL : public AvPxRainSink
	{
	public:
		std::vector<RainWorldCorner> corners;

		// Gives the maker room for the drops: bytes must be a whole number of corners and no more than a buffer here may hold. Gives back 0 when it is not.
		RainWorldCorner *Begin(uint32_t bytes)
		{
			if (bytes == 0 || bytes % sizeof(RainWorldCorner) != 0 || bytes > RenderGLCard::kMostBufferBytes)
			{
				return 0;
			}

			corners.assign(bytes / sizeof(RainWorldCorner), RainWorldCorner());
			return corners.data();
		}

		// The maker is done; nothing more to do because the card is given the corners afterwards
		void End()
		{
		}
	};
}

// Lets go of the level's drops and allows them to be made again for the next level
void AvPxRainGL_Forget()
{
	drops.Release();
	tried = false;
}

// Makes the level's drops (pool of them) and sends them to the card, once a level. Does nothing when they are made or tried already, when pool is not above 0, or when OpenGL cannot be called; says in the log what was refused.
void AvPxRainGL_Make(int pool)
{
	if (drops.IsMade() || tried || pool <= 0 || !RenderGLCard::Ready())
	{
		return;
	}

	tried = true;

	int64_t const started = Platform_Ticks();
	DropsToOpenGL sink;

	if (!AvPxRain_MakeThrough(sink) || sink.corners.empty())
	{
		LogString("AvPx rain on OpenGL: no drops were made, so no rain is drawn this level");
		return;
	}

	size_t const bytes = sink.corners.size() * sizeof(RainWorldCorner);

	if (!drops.Make(sink.corners.data(), bytes, (uint32_t)sizeof(RainWorldCorner), kInputs, 3))
	{
		LogString("AvPx rain on OpenGL: OpenGL would not take the rain's buffer, so no rain is drawn this level");
		return;
	}

	int64_t const ended = Platform_Ticks();
	int64_t const perSecond = Platform_TicksPerSecond();

	LogString("AvPx rain on OpenGL: " + std::to_string(sink.corners.size() / 3) + " drops, " + std::to_string(bytes / 1024) + " KB on the card, sent in "
	          + std::to_string(perSecond ? 1000.0 * (double)(ended - started) / (double)perSecond : 0.0) + " ms (the making of them is above)");
}

// Each frame's drops: every raining module on screen, from the buffer, moved and drawn by rain.vsh.glsl, seen through, writing no depth
void AvPxRainGL_Draw(const char *onScreen, size_t modules, int pool, double rainTime)
{
	bool any = false;

	for (size_t r = 0; r < modules && !any; r++)
	{
		any = onScreen[r] != 0;
	}

	if (!any || pool <= 0 || !Global_VDB_Ptr || !RenderGLCard::Ready())
	{
		return;
	}

	if (!drops.IsMade() && !tried)
	{
		AvPxRainGL_Make(pool);
	}

	if (!drops.IsMade() || !program.Make("rain", "rain", kInputs, 3) || !program.Use())
	{
		return;
	}

	// The game's view and projection, as the Direct3D 9 draw gives them to its registers
	R_MATRIX down;

	R_MatrixTranspose(&down, &d3d.matProjection);
	program.SetFloat4s("WorldToView", ViewMatrix, 3);
	program.SetFloat4s("ProjectionDown", reinterpret_cast<const float *>(&down), 4);

	float const camera[4] = { (float)Global_VDB_Ptr->VDB_World.vx, (float)Global_VDB_Ptr->VDB_World.vy, (float)Global_VDB_Ptr->VDB_World.vz, (float)rainTime };
	// THE RAIN SEEN FOLLOWS THE RAIN THE CARD FILLS WITH (card_material.h AvPxRain_LookFor), as the Direct3D 9 draw's: how many times over the drops are drawn and how
	// much of a streak is seen. Snow, which OpenGL draws through here for now, once, white and at the old see-through, as it always was
	bool const snow = AvPxWeather_Ask().kind == AvPxWeatherAsk::Snow;
	AvPxRainLook const rainLook = AvPxRain_LookFor(snow ? 0.0 : AvPxRain_LookMmPerHour(AvPxCardWater_RainMmPerHour()));
	float const look[4] = { (float)NormalFrameTime / 65536.0f, (float)kAvPxRainAllDrawn, (float)kAvPxRainNoneDrawn, snow ? kAvPxRainAlpha : rainLook.alpha };

	program.SetFloat4s("Camera", camera, 1);
	program.SetFloat4s("Look", look, 1);

	// how shut each of the level's doors is, every slot written (one with no door reads 1)
	float doors[AvPxRainDoors::kMost][4];

	AvPxRainDoors_Fill(doors, AvPxRainDoors::kMost);
	program.SetFloat4s("Doors", &doors[0][0], AvPxRainDoors::kMost);

	// a white picture on the first unit, as the Direct3D 9 draw's NO_TEXTURE
	RenderGLCard::BindPicture(0, NO_TEXTURE, false, true);

	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
	ChangeZWriteEnable(ZWRITE_DISABLED);

	// once for the rain as it always was; heavier rain draws the same drops again, each time moved further down their own columns, as the Direct3D 9 draw does
	// (d3d_render.cpp AvPxRain_DrawOnCard); a streak near the eye thin, and the rain the colour of the sky the water mirrors. Snow: once, white, the game's width
	int const passes = snow ? 1 : rainLook.passes;

	for (int pass = 0; pass < passes && pass < kAvPxRainMostPasses; pass++)
	{
		float const sky[4] = { kAvPxWaterSkyLight, snow ? 0.0f : AvPxRain_PassShift(pass), snow ? 0.0f : kAvPxRainNearWidth, snow ? 0.0f : 1.0f };

		program.SetFloat4s("Sky", sky, 1);

		for (size_t r = 0; r < modules && (int)r < AvPxRainModuleCount; r++)
		{
			AvPxRainModule const &rain = AvPxRainModules[r];

			if (!onScreen[r] || rain.drops <= 0 || rain.firstDrop < 0 || rain.drops > pool - rain.firstDrop)
			{
				continue;
			}

			drops.DrawTriangles((uint32_t)rain.firstDrop * 3, (uint32_t)rain.drops);
		}
	}

	ChangeZWriteEnable(ZWRITE_ENABLED);
}
