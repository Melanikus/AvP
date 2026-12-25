// render_effects.cpp: Hudson's ribbon and other marines' lamp beams, drawn with the renderer's own calls (renderer.h). Written 2026-12-15 for the
// AvP port. render_effects.h says what they are and why they are here.
//
// HOW EACH IS DRAWN. Both go through the game's main effect, the level's own vertex shader and pixel shader, the same as the level's polygons, so
// each lands exactly where the level is and the depth buffer can compare them. Both are drawn with no picture of their own: the pixel shader
// wants a picture, and NO_TEXTURE, plain white, is the one the game gives for that. A corner's colour is what shows.
//
// WHAT IT NEEDS FROM THE CARD. The depth test is on and passes what is as near or nearer, and polygons are drawn from both sides, as the renderer
// starts the card (render_gl.cpp), and nothing else in the frame changes them. Everything this file does change is put back as it was: how a polygon mixes
// with what is there (ChangeTranslucencyMode) and whether it writes depth (ChangeZWriteEnable), which the game keeps its own record of. The
// buffers, the layout and the shaders are not put back: each drawing after this sets its own, as every list of the game's does.

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"        // d3d: the renderer's record, and D3DLVERTEX
#include "renderStates.h"         // CurrentRenderStates, TRANSLUCENCY_GLOWING
#include "ShaderManager.h"        // kNullEffectID
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "module.h"              // MODULE, which kshape.h's own headers name
#include "kshape.h"               // TranslatePointIntoViewspace
#include "hudson_play.h"
#include "hudson_play_ribbon.h"
#include "lamp_volume.h"
#include "shoulder_lamp.h"
#include "frame_timing.h"
#include "render_tripwire.h"      // Headless
#include "render_effects.h"

#include <stdint.h>
#include <string.h>
#include <vector>

extern RENDERSTATES CurrentRenderStates;   // the game's record of the card's settings (render_gl_states.cpp, or render_null_states.cpp)

// How a beam is asked for, and made, are kshape.cpp's
int LampBeams_Count();
// LampBeams_Make: makes beam number which's shape into the lists given; *first says which triangle to start from, and it gives back how
// many to draw, 0 for none (kshape.cpp).
int LampBeams_Make(int which, LampVolumeVertex *vertices, unsigned short *indices, int *first);
// LampBeams_WallsKept: the walls kept for this frame's beams (kshape.cpp).
int LampBeams_WallsKept();
// LampBeams_WallsLeftOut: the walls left out (kshape.cpp).
int LampBeams_WallsLeftOut();

// What both drawings keep to themselves: the settings put back, the buffers, and the writes into them.
namespace
{
	// The card's two settings these drawings change, kept to be put back. The game's own record of them (CurrentRenderStates) is what is kept,
	// since that is what every other drawing of the frame reads.
	class SettingsPutBack
	{
	public:
		// Keeps the two settings as they are now.
		SettingsPutBack() : mixing(CurrentRenderStates.TranslucencyMode), depthWrites(CurrentRenderStates.ZWriteEnable)
		{
		}

		// Puts the two settings back as they were kept.
		~SettingsPutBack()
		{
			ChangeTranslucencyMode(mixing);
			ChangeZWriteEnable(depthWrites);
		}

	private:
		TRANSLUCENCY_TYPE mixing;
		ZWRITE_ENABLE depthWrites;
	};

	// A buffer of corners and a buffer of index numbers, made the first time one is needed and kept: the card copies of both are made by the renderer, and
	// each is sent only the bytes a drawing reads. They are not released at the end, as nothing here could release them after the renderer has gone
	// (the process ends and the card with it), and each is reached from a pointer, so nothing is lost to a leak check.
	struct Buffers
	{
		VertexBuffer *corners;
		IndexBuffer *order;
		bool failed;
	};

	// Makes the buffers asked for, if they are not made. False if the renderer will not make them (it has no card), said by the caller by not drawing.
	bool MakeBuffers(Buffers &buffers, uint32_t cornersMost, uint32_t numbersMost)
	{
		if (buffers.failed)
		{
			return false;
		}

		if (buffers.corners && buffers.order)
		{
			return true;
		}

		buffers.corners = new VertexBuffer;
		buffers.order = new IndexBuffer;

		if (!buffers.corners->Create(cornersMost, sizeof(D3DLVERTEX), USAGE_DYNAMIC) || !buffers.order->Create(numbersMost, USAGE_DYNAMIC))
		{
			// the renderer has no card to make them on: a headless run, or a card that refuses. Not tried again, and nothing is drawn.
			delete buffers.corners;
			delete buffers.order;
			buffers.corners = 0;
			buffers.order = 0;
			buffers.failed = true;
			return false;
		}

		return true;
	}

	// The game's main effect, with the matrix every corner of the world is placed with, and its layout. False if the effect isn't there, as for a shader
	// the renderer holds.
	bool UseTheMainEffect()
	{
		if (d3d.mainEffect == kNullEffectID || !d3d.effectSystem || !d3d.mainDecl)
		{
			return false;
		}

		d3d.effectSystem->SetActive(d3d.mainEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.mainEffect, 0, CONST_MATRIX, &d3d.matProjection);
		d3d.mainDecl->Set();
		R_SetTexture(0, NO_TEXTURE);
		return true;
	}

	// Writes bytes into the front of a buffer the renderer gave, locking only as many as are written
	bool WriteCorners(VertexBuffer &buffer, const D3DLVERTEX *corners, uint32_t count)
	{
		void *data = 0;

		if (!R_LockVertexBuffer(buffer, 0, count * (uint32_t)sizeof(D3DLVERTEX), &data, USAGE_DYNAMIC))
		{
			return false;
		}

		memcpy(data, corners, (size_t)count * sizeof(D3DLVERTEX));
		R_UnlockVertexBuffer(buffer);
		buffer.SetSize(count);
		return true;
	}

	// WriteNumbers: writes count index numbers into the buffer and says that many are in it; false when it can't be opened.
	bool WriteNumbers(IndexBuffer &buffer, const uint16_t *numbers, uint32_t count)
	{
		uint16_t *data = 0;

		if (!R_LockIndexBuffer(buffer, 0, count * (uint32_t)sizeof(uint16_t), &data, USAGE_DYNAMIC))
		{
			return false;
		}

		memcpy(data, numbers, (size_t)count * sizeof(uint16_t));
		R_UnlockIndexBuffer(buffer);
		buffer.SetSize(count);
		return true;
	}

	// ---- THE RIBBON ----

	// ribbonBuffers: the ribbon's two buffers, made the first time.
	Buffers ribbonBuffers = { 0, 0, false };

	// The ribbon is a plain list of triangles, so the index numbers are 0, 1, 2, ... in turn, and the same every frame
	bool RibbonNumbersAreWritten = false;
}

// RenderEffects_DrawHudsonPlayRibbon: see render_effects.h. Draws nothing for a whole number of triangles of 0, or past
// kHudsonPlayRibbonMostCorners.
void RenderEffects_DrawHudsonPlayRibbon()
{
	static std::vector<HudsonPlayRibbonCorner> corners;
	static std::vector<D3DLVERTEX> vertices;
	static std::vector<uint16_t> numbers;

	HudsonPlay_RibbonCorners(corners);

	if (corners.empty())
	{
		return;
	}

	// The most it asks for, kHudsonPlayRibbonMostCorners, is under what 16 bits count, and a whole number of triangles
	size_t const count = corners.size() - corners.size() % 3;

	if (count == 0 || count > kHudsonPlayRibbonMostCorners)
	{
		return;
	}

	// A run with no screen has no card to draw the ribbon on, as for a card that refuses
	if (Headless || !MakeBuffers(ribbonBuffers, (uint32_t)kHudsonPlayRibbonMostCorners, (uint32_t)kHudsonPlayRibbonMostCorners))
	{
		return;
	}

	vertices.resize(count);

	for (size_t i = 0; i < count; i++)
	{
		VECTORCH place;

		place.vx = corners[i].x;
		place.vy = corners[i].y;
		place.vz = corners[i].z;
		TranslatePointIntoViewspace(&place);

		vertices[i].x = (float)place.vx;
		vertices[i].y = (float)-place.vy;
		vertices[i].z = (float)place.vz;
		vertices[i].color = RCOLOR_ARGB(255, corners[i].red, corners[i].green, corners[i].blue);
		vertices[i].specular = RCOLOR_ARGB(0, 0, 0, 0);
		vertices[i].u = 0.0f;
		vertices[i].v = 0.0f;
	}

	if (!RibbonNumbersAreWritten)
	{
		numbers.resize(kHudsonPlayRibbonMostCorners);

		for (size_t i = 0; i < numbers.size(); i++)
		{
			numbers[i] = (uint16_t)i;
		}

		if (!WriteNumbers(*ribbonBuffers.order, &numbers[0], (uint32_t)numbers.size()))
		{
			return;
		}

		RibbonNumbersAreWritten = true;
	}

	if (!WriteCorners(*ribbonBuffers.corners, &vertices[0], (uint32_t)count) || !UseTheMainEffect())
	{
		return;
	}

	SettingsPutBack const putBack;

	// Solid, and writing depth, which is what makes a wall hide it
	ChangeTranslucencyMode(TRANSLUCENCY_OFF);
	ChangeZWriteEnable(ZWRITE_ENABLED);

	ribbonBuffers.corners->Set();
	ribbonBuffers.order->Set();
	R_DrawIndexedPrimitive(0, 0, (uint32_t)count, 0, (uint32_t)(count / 3));
}

// ---- THE LAMP BEAMS ----

// The lamp beams' buffers, kept to this file.
namespace
{
	// beamBuffers: the beams' two buffers, made the first time.
	Buffers beamBuffers = { 0, 0, false };
}

// RenderEffects_DrawLampBeams: see render_effects.h.
void RenderEffects_DrawLampBeams()
{
	if (LampBeams_Count() == 0)
	{
		return;
	}

	ProcessorStageClock clock(kProcessorLampBeams);

	FrameTiming_CountLampBeams(LampBeams_Count(), LampBeams_WallsKept(), LampBeams_WallsLeftOut());

	// A run with no screen has no card to draw the beams on, as for a card that refuses
	if (Headless || !MakeBuffers(beamBuffers, kLampVolumeVertices, kLampVolumeTriangles * 3))
	{
		return;
	}

	// The lamp's own colour, as the player's shoulder lamp has it: see shoulder_lamp.h
	int const red = kShoulderLampRed * 255 / 65536, green = kShoulderLampGreen * 255 / 65536, blue = kShoulderLampBlue * 255 / 65536;

	SettingsPutBack const putBack;
	bool effectIsSet = false;

	for (int beam = 0; beam < LampBeams_Count(); beam++)
	{
		LampVolumeVertex shape[kLampVolumeVertices];
		uint16_t numbers[kLampVolumeTriangles * 3];
		int first = 0;
		int const triangles = LampBeams_Make(beam, shape, numbers, &first);

		if (triangles <= 0 || first < 0 || first + triangles > kLampVolumeTriangles)
		{
			continue;
		}

		D3DLVERTEX corners[kLampVolumeVertices];

		for (int i = 0; i < kLampVolumeVertices; i++)
		{
			// How much light is added comes in as the corner's alpha, from 0 to 255, and the colour is the lamp's: with the corners' alpha as the
			// share of the source, and one of what is there, a beam adds its share of the lamp's colour
			int const alpha = (int)(shape[i].strength * 255.0f + 0.5f);

			corners[i].x = shape[i].place[0];
			corners[i].y = shape[i].place[1];
			corners[i].z = shape[i].place[2];
			corners[i].color = RCOLOR_ARGB(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha, red, green, blue);
			corners[i].specular = 0;
			corners[i].u = 0.0f;
			corners[i].v = 0.0f;
		}

		if (!WriteCorners(*beamBuffers.corners, corners, kLampVolumeVertices) || !WriteNumbers(*beamBuffers.order, numbers + first * 3, (uint32_t)triangles * 3))
		{
			continue;
		}

		if (!effectIsSet)
		{
			if (!UseTheMainEffect())
			{
				return;
			}

			// Added onto the picture, in the lamp's colour, and writing no depth: a beam doesn't hide what is behind it
			ChangeTranslucencyMode(TRANSLUCENCY_GLOWING);
			ChangeZWriteEnable(ZWRITE_DISABLED);
			effectIsSet = true;
		}

		beamBuffers.corners->Set();
		beamBuffers.order->Set();
		R_DrawIndexedPrimitive(0, 0, kLampVolumeVertices, 0, (uint32_t)triangles);
	}
}
