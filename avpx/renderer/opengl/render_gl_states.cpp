// render_gl_states.cpp: the game's render states (renderStates.h) answered with OpenGL. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The game asks the card for four settings: how a polygon mixes with what is already drawn (ChangeTranslucencyMode), whether it writes
// its depth (ChangeZWriteEnable), whether polygons are drawn as lines or filled (CheckWireFrameMode), and whether a stage's picture is smooth or
// blocky between its pixels (ChangeFilteringMode). avpx/renderer/direct3d9/d3_func.cpp answers them with Direct3D 9. This file answers them with OpenGL, the same
// way: the same record (CurrentRenderStates), the same early return when the record already says so, and the same two factors for every kind of
// mixing.
//
// WHAT GOES TO THE CARD AT ONCE, AND WHAT WAITS FOR THE DRAW. Mixing, depth writes and lines are one setting each for the whole card, in OpenGL as
// in Direct3D, so they are set here at once. A picture's filtering is not: OpenGL keeps it in a sampler, and the renderer (render_gl.cpp) sets each
// stage's sampler from this record at every draw. So ChangeFilteringMode only keeps the record.
//
// ONE DIFFERENCE FROM d3_func.cpp. Direct3D's file keeps a second record, of the mixing it last sent the card, and skips a send the card already
// has. Here the mixing is sent whenever the game's record changes: the seam's renderer (render_gl.cpp) sets the card's mixing too, and puts it back
// from CurrentRenderStates, so a second record here could fall out of step with the card. Two calls more, sometimes, and never a wrong setting.
//
// THE START. The renderer sets the card and this record to Direct3D's starting settings together when it starts (render_gl.cpp), so the early
// returns below start in step with the card. With no OpenGL context (before the window is made, or after it is closed) only the record changes.
//
// OPENGL 1.0 NAMES ONLY. glEnable, glDisable, glBlendFunc, glDepthMask and glPolygonMode are in every OpenGL, and still in 3.3 core (glPolygonMode
// there for both sides of a polygon at once, which is all it is asked for here). Every system's OpenGL library exports them by name (libGL on
// Linux, opengl32.dll on Windows), so nothing has to be looked up first.

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include <stdint.h>
#include <string>
#include <vector>

#include "3dc.h"
#include "renderStates.h"
#include "user_profile.h"   // TRIPTASTIC_CHEATMODE, MOTIONBLUR_CHEATMODE: the cheat modes that blend even solid polygons
#include "logstring.h"
#include "platform_gl.h"
#include "render_gl_surface.h"   // RenderGL_SetHalfPixelFor

// The record of the card's settings that the whole game reads (d3_func.cpp has Direct3D 9's)
RENDERSTATES CurrentRenderStates;

namespace
{
	// How many stages the record has a filtering for (8)
	uint32_t const kStagesInTheRecord = sizeof(CurrentRenderStates.FilteringMode) / sizeof(CurrentRenderStates.FilteringMode[0]);

	// A way of mixing: on or off, and its two factors. The colour drawn is what's drawn times the first, plus what is there times the second.
	struct Mixing
	{
		bool on;
		GLenum source;
		GLenum destination;
	};

	// The factors of each kind, the same as d3_func.cpp's ChangeTranslucencyMode, in OpenGL's names. False for a kind that changes nothing on the
	// card (TRANSLUCENCY_NOT_SET and anything else), as there.
	bool MixingFor(enum TRANSLUCENCY_TYPE kind, bool solidsBlend, Mixing *mixing)
	{
		switch (kind)
		{
			case TRANSLUCENCY_OFF:
			{
				// Solid polygons are not mixed, unless a cheat mode blends them (the picture's alpha the other way round)
				Mixing const solid = { false, GL_ONE, GL_ZERO };
				Mixing const cheat = { true, GL_ONE_MINUS_SRC_ALPHA, GL_SRC_ALPHA };
				*mixing = solidsBlend ? cheat : solid;
				return true;
			}
			case TRANSLUCENCY_NORMAL:
			{
				Mixing const normal = { true, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA };
				*mixing = normal;
				return true;
			}
			case TRANSLUCENCY_COLOUR:
			{
				Mixing const colour = { true, GL_ZERO, GL_SRC_COLOR };
				*mixing = colour;
				return true;
			}
			case TRANSLUCENCY_INVCOLOUR:
			{
				Mixing const inverseColour = { true, GL_ZERO, GL_ONE_MINUS_SRC_COLOR };
				*mixing = inverseColour;
				return true;
			}
			case TRANSLUCENCY_GLOWING:
			{
				Mixing const glowing = { true, GL_SRC_ALPHA, GL_ONE };
				*mixing = glowing;
				return true;
			}
			case TRANSLUCENCY_BRIGHTEN:
			{
				// what is there times one and a bit: the picture's own colour times what's drawn, added to it, so black stays black
				Mixing const brighten = { true, GL_DST_COLOR, GL_ONE };
				*mixing = brighten;
				return true;
			}
			case TRANSLUCENCY_DARKENINGCOLOUR:
			{
				Mixing const darkening = { true, GL_ONE_MINUS_DST_COLOR, GL_ZERO };
				*mixing = darkening;
				return true;
			}
			default:
			{
				return false;
			}
		}
	}
}

void ChangeTranslucencyMode(enum TRANSLUCENCY_TYPE translucencyRequired)
{
	if (CurrentRenderStates.TranslucencyMode == translucencyRequired)
	{
		return;
	}

	CurrentRenderStates.TranslucencyMode = translucencyRequired;

	Mixing mixing;

	if (!MixingFor(translucencyRequired, TRIPTASTIC_CHEATMODE || MOTIONBLUR_CHEATMODE, &mixing) || !PlatformGL_IsReady())
	{
		return;
	}

	if (mixing.on)
	{
		glEnable(GL_BLEND);
	}
	else
	{
		glDisable(GL_BLEND);
	}

	glBlendFunc(mixing.source, mixing.destination);
}

void ChangeZWriteEnable(enum ZWRITE_ENABLE zWriteEnable)
{
	if (CurrentRenderStates.ZWriteEnable == zWriteEnable)
	{
		return;
	}

	if (zWriteEnable == ZWRITE_ENABLED || zWriteEnable == ZWRITE_DISABLED)
	{
		if (PlatformGL_IsReady())
		{
			glDepthMask(zWriteEnable == ZWRITE_ENABLED ? GL_TRUE : GL_FALSE);
		}
	}
	else
	{
		// d3_func.cpp asserts here, in a debug build only; the record takes the number either way, as there
		LogDebugString("Unrecognized ZWriteEnable mode");
	}

	CurrentRenderStates.ZWriteEnable = zWriteEnable;
}

void CheckWireFrameMode(int shouldBeOn)
{
	if (shouldBeOn)
	{
		shouldBeOn = 1;
	}

	if (CurrentRenderStates.WireFrameModeIsOn == (unsigned int)shouldBeOn)
	{
		return;
	}

	CurrentRenderStates.WireFrameModeIsOn = shouldBeOn;

	if (PlatformGL_IsReady())
	{
		glPolygonMode(GL_FRONT_AND_BACK, shouldBeOn ? GL_LINE : GL_FILL);
	}
}

// THE LEVEL EDITOR'S TINT PASS (renderer.h: R_BeginEditorTintPass / R_EndEditorTintPass; added 2026-12-19 for the AvP port). Direct3D 9 sets the pass's states in a state block and puts the whole
// card back after it (d3d_render.cpp, DrawTheSelectedInGreen); OpenGL has no block, so each thing the pass changes is set through the record's own functions (they note the change, so the next
// draw's record is true) and put back through them. What the record doesn't hold, the polygon offset, is switched on and off here. The offset is Direct3D's depth bias of -0.00002: in a 24-bit
// depth buffer one step is 1 / 2^24, so 0.00002 is about 336 steps, and OpenGL's offset is in steps (negative: nearer), so a tinted polygon wins against the polygon it covers.
namespace
{
	enum TRANSLUCENCY_TYPE tintPassTranslucency = TRANSLUCENCY_OFF;
	enum ZWRITE_ENABLE tintPassZWrite = ZWRITE_ENABLED;
	unsigned int tintPassWireFrame = 0;
	bool tintPassOn = false;
}

void R_BeginEditorTintPass(bool lines, float depthBias)
{
	if (!PlatformGL_IsReady() || tintPassOn)
	{
		return;
	}

	tintPassOn = true;
	tintPassTranslucency = CurrentRenderStates.TranslucencyMode;
	tintPassZWrite = CurrentRenderStates.ZWriteEnable;
	tintPassWireFrame = CurrentRenderStates.WireFrameModeIsOn;

	ChangeTranslucencyMode(lines ? TRANSLUCENCY_OFF : TRANSLUCENCY_NORMAL);   // Direct3D: no mixing for lines, the tint's alpha over what is there for a solid
	ChangeZWriteEnable(ZWRITE_DISABLED);   // tested against the depth, never written to it
	CheckWireFrameMode(lines ? 1 : 0);

	glEnable(GL_POLYGON_OFFSET_FILL);
	glEnable(GL_POLYGON_OFFSET_LINE);
	glPolygonOffset(0.0f, depthBias * 16777216.0f);   // (the range 0 to 1 in the steps of a 24-bit buffer: 2 to the 24th of them; the default bias is the -336 above)
}

void R_EndEditorTintPass()
{
	if (!tintPassOn)
	{
		return;
	}

	tintPassOn = false;

	if (PlatformGL_IsReady())
	{
		glDisable(GL_POLYGON_OFFSET_FILL);
		glDisable(GL_POLYGON_OFFSET_LINE);
		glPolygonOffset(0.0f, 0.0f);
	}

	ChangeTranslucencyMode(tintPassTranslucency);
	ChangeZWriteEnable(tintPassZWrite);
	CheckWireFrameMode((int)tintPassWireFrame);
}

// THE LEVEL EDITOR'S THREE ORTHOGRAPHIC VIEWS (renderer.h: R_BeginEditorOrthoPass / R_EditorOrthoScissor / R_EndEditorOrthoPass; added 2026-12-19 for the AvP port): the views are drawn flat, in screen
// places, each through its own quarter of the box, over the level and under the weapon and the panels. Direct3D 9 keeps its state in a state block; here what the views change is noted at the start and
// put back at the end: the viewport (and its half pixel), the depth test, the culling, the scissor, and the record's mixing and depth writes. The editor's own box (R_StraightBoxViewport) is not
// touched, only the viewport on the card, so the frame's main view comes back through the box as it was.
namespace
{
	bool orthoPassOn = false;
	int orthoWindowWidth = 0;
	int orthoWindowHeight = 0;
	GLint orthoViewportWas[4] = { 0, 0, 0, 0 };
	GLint orthoScissorWas[4] = { 0, 0, 0, 0 };
	bool orthoDepthTestWas = false;
	bool orthoCullWas = false;
	bool orthoScissorTestWas = false;
	enum TRANSLUCENCY_TYPE orthoTranslucencyWas = TRANSLUCENCY_OFF;
	enum ZWRITE_ENABLE orthoZWriteWas = ZWRITE_ENABLED;
}

void R_BeginEditorOrthoPass(int boxLeft, int boxTop, int boxWidth, int boxHeight)
{
	if (!PlatformGL_IsReady() || orthoPassOn || boxLeft < 0 || boxTop < 0 || boxWidth < 1 || boxHeight < 1 || !PlatformGL_Size(&orthoWindowWidth, &orthoWindowHeight) || orthoWindowWidth < 1 || orthoWindowHeight < 1)
	{
		return;
	}

	orthoPassOn = true;
	orthoTranslucencyWas = CurrentRenderStates.TranslucencyMode;
	orthoZWriteWas = CurrentRenderStates.ZWriteEnable;
	orthoDepthTestWas = glIsEnabled(GL_DEPTH_TEST) != GL_FALSE;
	orthoCullWas = glIsEnabled(GL_CULL_FACE) != GL_FALSE;
	orthoScissorTestWas = glIsEnabled(GL_SCISSOR_TEST) != GL_FALSE;
	glGetIntegerv(GL_VIEWPORT, orthoViewportWas);
	glGetIntegerv(GL_SCISSOR_BOX, orthoScissorWas);

	ChangeTranslucencyMode(TRANSLUCENCY_OFF);
	ChangeZWriteEnable(ZWRITE_DISABLED);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_SCISSOR_TEST);
	glViewport(boxLeft, orthoWindowHeight - (boxTop + boxHeight), boxWidth, boxHeight);
	RenderGL_SetHalfPixelFor(boxWidth, boxHeight, orthoWindowWidth, orthoWindowHeight);
}

void R_EditorOrthoScissor(int x, int y, int width, int height)
{
	if (!orthoPassOn || width < 1 || height < 1)
	{
		return;
	}

	glScissor(x, orthoWindowHeight - (y + height), width, height);
}

void R_EndEditorOrthoPass()
{
	if (!orthoPassOn)
	{
		return;
	}

	orthoPassOn = false;

	if (PlatformGL_IsReady())
	{
		glScissor(orthoScissorWas[0], orthoScissorWas[1], orthoScissorWas[2], orthoScissorWas[3]);

		if (orthoScissorTestWas)
		{
			glEnable(GL_SCISSOR_TEST);
		}
		else
		{
			glDisable(GL_SCISSOR_TEST);
		}

		if (orthoDepthTestWas)
		{
			glEnable(GL_DEPTH_TEST);
		}
		else
		{
			glDisable(GL_DEPTH_TEST);
		}

		if (orthoCullWas)
		{
			glEnable(GL_CULL_FACE);
		}
		else
		{
			glDisable(GL_CULL_FACE);
		}

		glViewport(orthoViewportWas[0], orthoViewportWas[1], orthoViewportWas[2], orthoViewportWas[3]);
		RenderGL_SetHalfPixelFor(orthoViewportWas[2], orthoViewportWas[3], orthoWindowWidth, orthoWindowHeight);
	}

	ChangeTranslucencyMode(orthoTranslucencyWas);
	ChangeZWriteEnable(orthoZWriteWas);
}

// THE LEVEL EDITOR'S FLAT DRAWS (renderer.h: R_BeginEditorFlatPass / R_EndEditorFlatPass; added 2026-12-19 for the AvP port): the triangles of the light markers and the stability flags, drawn in the frame's
// last drawing. Their caller changes mixing and depth writes run by run through the record's own functions, so what the record said before is noted here and put back after; the depth bias is a
// polygon offset (a step of a 24-bit depth buffer is 1 / 2^24 of the range 0 to 1, as the tint pass has it).
namespace
{
	enum TRANSLUCENCY_TYPE flatPassTranslucency = TRANSLUCENCY_OFF;
	enum ZWRITE_ENABLE flatPassZWrite = ZWRITE_ENABLED;
	bool flatPassOn = false;
}

void R_BeginEditorFlatPass(float depthBias)
{
	if (!PlatformGL_IsReady() || flatPassOn)
	{
		return;
	}

	flatPassOn = true;
	flatPassTranslucency = CurrentRenderStates.TranslucencyMode;
	flatPassZWrite = CurrentRenderStates.ZWriteEnable;

	glEnable(GL_POLYGON_OFFSET_FILL);
	glEnable(GL_POLYGON_OFFSET_LINE);
	glPolygonOffset(0.0f, depthBias * 16777216.0f);
}

void R_EndEditorFlatPass()
{
	if (!flatPassOn)
	{
		return;
	}

	flatPassOn = false;

	if (PlatformGL_IsReady())
	{
		glDisable(GL_POLYGON_OFFSET_FILL);
		glDisable(GL_POLYGON_OFFSET_LINE);
		glPolygonOffset(0.0f, 0.0f);
	}

	ChangeTranslucencyMode(flatPassTranslucency);
	ChangeZWriteEnable(flatPassZWrite);
}

// THE EDITOR'S TRIANGLE GROUPS' OCCLUSION QUERIES (renderer.h: R_EditorGroupPixels*; added 2026-12-19 for the AvP port). The level editor draws the name of a placed object only when the object's icon was
// seen: a group of its triangles is drawn inside a query that counts the pixels that passed the depth test, and the answer comes a frame late (R_EditorTriangleGroupPixels). Direct3D 9 does this in
// d3d_render.cpp. OpenGL's queries are version 1.5, so (as the other files here) the five functions are looked up through the window the first time, and with any missing there is no answer, as there is none
// on a renderer that has no queries: the editor then draws no name, as for an icon that was not seen.
namespace
{
	typedef void (APIENTRY *GenQueriesFunction)(GLsizei count, GLuint *ids);
	typedef void (APIENTRY *DeleteQueriesFunction)(GLsizei count, const GLuint *ids);
	typedef void (APIENTRY *BeginQueryFunction)(GLenum target, GLuint id);
	typedef void (APIENTRY *EndQueryFunction)(GLenum target);
	typedef void (APIENTRY *GetQueryObjectuivFunction)(GLuint id, GLenum what, GLuint *result);

	GenQueriesFunction genQueries = nullptr;
	DeleteQueriesFunction deleteQueries = nullptr;
	BeginQueryFunction beginQuery = nullptr;
	EndQueryFunction endQuery = nullptr;
	GetQueryObjectuivFunction getQueryObjectuiv = nullptr;
	bool queryFunctionsLookedFor = false;
	bool queryFunctionsFound = false;

	// OpenGL's numbers (1.5), written here because this file takes the system's own gl.h, which does not hold them everywhere
	GLenum const kSamplesPassed = 0x8914;
	GLenum const kQueryResult = 0x8866;
	GLenum const kQueryResultAvailable = 0x8867;

	struct GroupQuery
	{
		int group;
		GLuint id;
	};

	std::vector<GroupQuery> groupQueries;   // this frame's, answered at the next Collect
	bool queryOpen = false;

	bool LookForTheQueryFunctions()
	{
		if (!queryFunctionsLookedFor)
		{
			queryFunctionsLookedFor = true;
			genQueries = reinterpret_cast<GenQueriesFunction>(PlatformGL_ProcAddress("glGenQueries"));
			deleteQueries = reinterpret_cast<DeleteQueriesFunction>(PlatformGL_ProcAddress("glDeleteQueries"));
			beginQuery = reinterpret_cast<BeginQueryFunction>(PlatformGL_ProcAddress("glBeginQuery"));
			endQuery = reinterpret_cast<EndQueryFunction>(PlatformGL_ProcAddress("glEndQuery"));
			getQueryObjectuiv = reinterpret_cast<GetQueryObjectuivFunction>(PlatformGL_ProcAddress("glGetQueryObjectuiv"));
			queryFunctionsFound = genQueries && deleteQueries && beginQuery && endQuery && getQueryObjectuiv;
		}

		return queryFunctionsFound && PlatformGL_IsReady();
	}
}

void R_EditorGroupPixelsCollect(void (*answer)(int group, int pixels))
{
	if (!LookForTheQueryFunctions())
	{
		groupQueries.clear();
		return;
	}

	for (GroupQuery const &one : groupQueries)
	{
		GLuint available = 0;

		getQueryObjectuiv(one.id, kQueryResultAvailable, &available);

		if (available)
		{
			GLuint pixels = 0;

			getQueryObjectuiv(one.id, kQueryResult, &pixels);

			if (answer)
			{
				answer(one.group, (int)pixels);
			}
		}

		deleteQueries(1, &one.id);
	}

	groupQueries.clear();
}

void R_EditorGroupPixelsBegin(int group)
{
	if (!LookForTheQueryFunctions() || queryOpen)
	{
		return;
	}

	GLuint id = 0;

	genQueries(1, &id);

	if (id == 0)
	{
		return;
	}

	beginQuery(kSamplesPassed, id);
	queryOpen = true;
	GroupQuery const made = { group, id };
	groupQueries.push_back(made);
}

void R_EditorGroupPixelsEnd()
{
	if (queryOpen && LookForTheQueryFunctions())
	{
		endQuery(kSamplesPassed);
	}

	queryOpen = false;
}

// Only the record: the renderer sets each stage's sampler from it when it draws (see the top of this file)
void ChangeFilteringMode(uint32_t samplerIndex, enum FILTERING_MODE_ID filteringRequired)
{
	// The record has 8 stages. d3_func.cpp writes a stage past them without asking; here such a stage changes nothing, and says so.
	if (samplerIndex >= kStagesInTheRecord)
	{
		LogDebugString("ChangeFilteringMode: there is no stage " + std::to_string(samplerIndex) + " in the record of the card's settings");
		return;
	}

	if (CurrentRenderStates.FilteringMode[samplerIndex] == filteringRequired)
	{
		return;
	}

	CurrentRenderStates.FilteringMode[samplerIndex] = filteringRequired;

	if (filteringRequired != FILTERING_BILINEAR_OFF && filteringRequired != FILTERING_BILINEAR_ON)
	{
		// as d3_func.cpp says it: the record keeps the number, and the renderer reads anything but "on" as blocky
		LogDebugString("Unrecognized filtering mode\n");
	}
}
