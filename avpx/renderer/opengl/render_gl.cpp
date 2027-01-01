// render_gl.cpp: the renderer that draws with OpenGL 3.3 core, for avp_gl. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The game draws the same way whatever renderer it has (renderer.h): it fills buffers of corners and of index numbers, says how a
// corner is laid out (VertexDeclaration), picks a pair of shaders by name (an "effect", ShaderManager.h), sets their numbers (the matrix first), and
// asks for triangles. avpx/renderer/direct3d9/d3_func.cpp answers all that with Direct3D 9. This file answers it with OpenGL 3.3 core, into the window platform_gl.h
// names (X11 and GLX on Linux). There is none of OpenGL's old fixed pipeline here: every corner is in an OpenGL buffer, every layout is a vertex
// array object, and every triangle goes through a GLSL shader.
//
// WHAT IS NOT HERE. The render states (how a polygon mixes with what is there, the depth writes, the filtering's record, the wire frame) are in their
// own file; the pictures are render_gl_textures.cpp's and gl_picture.cpp's; the screen's size and the video modes are render_gl_screen.cpp's. This file
// reads the first two: the filtering from CurrentRenderStates and each stage's picture and wrap from render_gl_textures.h, when it draws.
//
// THE SHADERS ARE FILES. The Direct3D 9 renderer compiles shaders/<name> (HLSL). This one compiles shaders/glsl/<name>.glsl: the same file's name
// with .glsl on the end, so vertex.vsh is shaders/glsl/vertex.vsh.glsl. A shader with no such file is HELD: the renderer says it can't make it,
// the effect that needs it is kNullEffectID, and the game goes without it, as on a card that refuses one. What a GLSL file must say, so that any of
// them works with this loader, is under THE RULES FOR A GLSL FILE below. Only the plain shaders of the stock game have files for now (2026-12-15):
// the shadows, the extra shaders, the planets, the water and the fire effects are held.
//
// WHAT COMES IN IS CHECKED (Tao 3). The card reads the corners itself, so a draw that names a corner past a buffer's end would be a read past
// it. Each buffer's bytes are kept here as well as on the card, and every index number of a draw is checked against them before the draw; a
// draw with one that isn't inside is refused whole, and counted (RenderGL_RefusedDraws). A shader file is read only up to a size, and must be
// text. A shader that doesn't compile or link is written to the log with its own text, and the draws that need it are refused: never a crash.
//
// THE GAPS, said here so they aren't forgotten. Stage 1 and above are bound for the shaders that read them (tallText's cloud), but nothing
// draws into a picture yet (the light passes are held).
//
// THE HALF PIXEL (added 2026-12-15, found by measuring, see FromDirect3D below). Direct3D 9 puts a pixel's centre at its corner and OpenGL at its
// middle, so the same place on the screen lands half a pixel off, right and down, between the two. It showed as a crosshair that was gone at 640 x 480
// (the HUD draws it 12 pixels wide from 13 of its picture's, and OpenGL's sample points step over the one row and column it is made of), and as the HUD's
// edges and the stars' dots a few units off. Every vertex shader ends with FromDirect3D, which moves each corner by HalfPixel to put it where Direct3D's
// pixel would be: 1 over the surface's width, and minus 1 over its height (OpenGL's rows go up). RenderGL_SetHalfPixelFor says which surface is drawn on.

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // windows.h (which 3dc.h brings in) would make min and max macros, and std::min below would not compile (added 2026-12-15 for the AvP port)
#endif
#endif
#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"      // d3d: the renderer's record (the field of view, the effects)
#include "render_list_cap.h"    // kRenderListMostBytes: the most bytes one list may hold (the callers cut by it)
#include "render_start.h"       // what every renderer makes at its start
#include "renderStates.h"       // RENDERSTATES: the record of the card's settings
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "ShaderManager.h"      // kNullEffectID
#include "TextureManager.h"
#include "vdb.h"                // ScreenDescriptorBlock: the screen's size, which the game reads
#include "ConfigFile.h"
#include "screen_size.h"   // the settings' screen size, held to what a screen can be (added 2026-12-24 for the AvP port)
#include "plain_write.h"         // PlainRead_Open: a shader file is read only when it is a plain file inside the shaders folder, with one name
#include "console.h"
#include "logstring.h"
#include "frame_timing.h"
#include "render_seam.h"         // RenderSeam_ScreenBeforeItsShown: the picture at a frame, taken before the frame is shown
#include "platform_gl.h"
#include "render_gl_strips.h"    // THE STRIPS' STREAM: where each strip drawn from memory goes in its store
#include "render_gl_textures.h"  // each stage's picture and wrap
#include "render_gl_passes.h"    // the registers and the stages a pass sets itself
#include "render_screen_passes.h" // the light total, given back at the end
#include "render_gl_surface.h"   // RenderGL_SetHalfPixelFor
#include "render_gl_surface_pictures.h"   // the list of normals the surface pictures read: made at the start, given back at the end
#include "render_gl_binds.h"     // RenderGL_ForgetTheBinds: what this file remembers it has bound
#include "render_tripwire.h"     // Headless
#include "sun_light.h"           // SunLight_Release: the sun's pictures, given back at the end

#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <new>
#include <string>
#include <vector>

extern RENDERSTATES CurrentRenderStates;   // the record of the card's settings (its own file keeps it)

// THE WINDOW IS SHOWN. The renderer that draws nothing (render_null.cpp, in both Linux programs) sets Headless to true for every run, because
// it has no screen, and the Linux window (platform_window_x11_game.cpp) keeps itself hidden while Headless is true. A program with this renderer
// has a screen, so Headless is set back to false here, before the game starts; the word -renderheadless still sets it to true, as on Windows,
// and then the window stays hidden while it is drawn into. C++ gives every variable that starts as a plain constant (render_null.cpp's
// "bool Headless = true") its value before it runs any code like this line, so this always comes after it, and before main.
static bool const theWindowIsShown = (Headless = false, true);

// ---- THE OPENGL FUNCTIONS ----
// Every OpenGL function this file calls is looked up by its name once, when the renderer starts (LoadTheFunctions), through the window's
// PlatformGL_ProcAddress, and kept here: gl.Clear is glClear. Each line is the function's type in glcorearb.h, then its name less "gl".

#define AVP_GL_FUNCTIONS(X) \
	X(PFNGLGETSTRINGPROC, GetString) \
	X(PFNGLGETINTEGERVPROC, GetIntegerv) \
	X(PFNGLGETERRORPROC, GetError) \
	X(PFNGLVIEWPORTPROC, Viewport) \
	X(PFNGLCLEARCOLORPROC, ClearColor) \
	X(PFNGLCLEARDEPTHPROC, ClearDepth) \
	X(PFNGLCLEARPROC, Clear) \
	X(PFNGLENABLEPROC, Enable) \
	X(PFNGLDISABLEPROC, Disable) \
	X(PFNGLDEPTHFUNCPROC, DepthFunc) \
	X(PFNGLDEPTHMASKPROC, DepthMask) \
	X(PFNGLBLENDFUNCPROC, BlendFunc) \
	X(PFNGLPOLYGONMODEPROC, PolygonMode) \
	X(PFNGLBINDTEXTUREPROC, BindTexture) \
	X(PFNGLACTIVETEXTUREPROC, ActiveTexture) \
	X(PFNGLDRAWARRAYSPROC, DrawArrays) \
	X(PFNGLDRAWELEMENTSBASEVERTEXPROC, DrawElementsBaseVertex) \
	X(PFNGLGENBUFFERSPROC, GenBuffers) \
	X(PFNGLDELETEBUFFERSPROC, DeleteBuffers) \
	X(PFNGLBINDBUFFERPROC, BindBuffer) \
	X(PFNGLBUFFERDATAPROC, BufferData) \
	X(PFNGLBUFFERSUBDATAPROC, BufferSubData) \
	X(PFNGLMAPBUFFERRANGEPROC, MapBufferRange) \
	X(PFNGLUNMAPBUFFERPROC, UnmapBuffer) \
	X(PFNGLFENCESYNCPROC, FenceSync) \
	X(PFNGLCLIENTWAITSYNCPROC, ClientWaitSync) \
	X(PFNGLDELETESYNCPROC, DeleteSync) \
	X(PFNGLFINISHPROC, Finish) \
	X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) \
	X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) \
	X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) \
	X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) \
	X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) \
	X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, DisableVertexAttribArray) \
	X(PFNGLVERTEXATTRIB4FPROC, VertexAttrib4f) \
	X(PFNGLCREATESHADERPROC, CreateShader) \
	X(PFNGLSHADERSOURCEPROC, ShaderSource) \
	X(PFNGLCOMPILESHADERPROC, CompileShader) \
	X(PFNGLGETSHADERIVPROC, GetShaderiv) \
	X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) \
	X(PFNGLDELETESHADERPROC, DeleteShader) \
	X(PFNGLCREATEPROGRAMPROC, CreateProgram) \
	X(PFNGLATTACHSHADERPROC, AttachShader) \
	X(PFNGLBINDATTRIBLOCATIONPROC, BindAttribLocation) \
	X(PFNGLBINDFRAGDATALOCATIONPROC, BindFragDataLocation) \
	X(PFNGLLINKPROGRAMPROC, LinkProgram) \
	X(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
	X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog) \
	X(PFNGLDELETEPROGRAMPROC, DeleteProgram) \
	X(PFNGLUSEPROGRAMPROC, UseProgram) \
	X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) \
	X(PFNGLUNIFORM1IPROC, Uniform1i) \
	X(PFNGLUNIFORM1FVPROC, Uniform1fv) \
	X(PFNGLUNIFORM2FVPROC, Uniform2fv) \
	X(PFNGLUNIFORM3FVPROC, Uniform3fv) \
	X(PFNGLUNIFORM4FVPROC, Uniform4fv) \
	X(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv) \
	X(PFNGLGENSAMPLERSPROC, GenSamplers) \
	X(PFNGLDELETESAMPLERSPROC, DeleteSamplers) \
	X(PFNGLBINDSAMPLERPROC, BindSampler) \
	X(PFNGLSAMPLERPARAMETERIPROC, SamplerParameteri)

// What the renderer keeps for itself: the OpenGL functions it calls, what it last bound, and the card's step bits
namespace
{
	// The OpenGL functions the renderer calls, one place each, found by name
	struct GLFunctions
	{
#define AVP_GL_MEMBER(type, name) type name;
		AVP_GL_FUNCTIONS(AVP_GL_MEMBER)
#undef AVP_GL_MEMBER
	};

	// The functions, filled in by LoadTheFunctions
	GLFunctions gl;
	// Whether every function was found
	bool functionsFound = false;

	// GL_SUBPIXEL_BITS of the card, asked for once when a draw first needs it (RenderGL_SetHalfPixelFor), 0 until then. It is a fixed number of the card; it was asked for
	// at every call, at the start of each frame and at each change of surface (41 times a frame in a lit scene), and a card that makes the game wait for the answer
	// (NVIDIA's own driver on Linux: 17 microseconds each) cost 0.7 ms a frame. A new context asks again (LoadTheFunctions).
	GLint cardStepBits = 0;

	// ---- WHAT IS BOUND NOW (added 2026-12-15 for the AvP port) ----
	// Direct3D 9's runtime ignores a call that sets what is already set (SetTexture with the picture the stage has, SetVertexShader with the shader that is on),
	// so the game makes those calls at every draw and pays nothing. OpenGL does not ignore them: each glUseProgram, glBindVertexArray, glActiveTexture,
	// glBindTexture and glBindSampler goes to the driver and costs, and a draw made five of them for each stage it reads. So this keeps what the draws last
	// bound (the program, the vertex array object, the picture and the sampler of each stage, the stage that is active, the buffer on GL_COPY_WRITE_BUFFER)
	// and makes a bind only when it would change something.
	// What it knows is true only while nothing else binds. Every other file that binds (the card layer, the pictures' targets, the pictures themselves) tells
	// it with ForgetTheBinds (render_gl_binds.h), and so does every place here that lets go of something that may be bound, because OpenGL gives the name of an
	// object that was let go to the next one it makes. After a forget it knows nothing: the next draw binds all it needs, as every draw did before this was.
	// bindRound counts the forgets; a vertex array object's index buffer is remembered with the round it was bound in (indicesBound, in RendererThing).
	const GLuint kNotKnown = 0xFFFFFFFFu;
	// The most stages whose pictures and samplers are remembered
	const uint32_t kBindStages = 16;

	// What the draws last bound on the card: the program, the vertex array object, the copy-write buffer, the active stage, and each stage's picture and sampler (kNotKnown for what is not known)
	struct WhatIsBound
	{
		GLuint program;
		GLuint vertexArray;
		GLuint copyWriteBuffer;
		GLuint unit;   // the stage that is active: 0 is GL_TEXTURE0
		GLuint picture[kBindStages];
		GLuint sampler[kBindStages];

		// Forgets everything: the next draw binds all it needs
		void Forget()
		{
			program = vertexArray = copyWriteBuffer = unit = kNotKnown;

			for (uint32_t stage = 0; stage < kBindStages; stage++)
			{
				picture[stage] = sampler[stage] = kNotKnown;
			}
		}

		// Starts knowing nothing
		WhatIsBound()
		{
			Forget();
		}
	};

	// What is bound now, as far as the renderer knows
	WhatIsBound bound;
	// How many times the memory was wiped; a vertex array object's index buffer is remembered with the round it was bound in
	uint32_t bindRound = 1;

	// Wipes the memory of what is bound, and counts the round (never 0)
	void ForgetTheBinds()
	{
		bound.Forget();
		bindRound++;

		if (bindRound == 0)
		{
			bindRound = 1;
		}
	}

	// Makes a program the one used, only if it is not already
	void BindProgramNow(GLuint program)
	{
		if (bound.program != program)
		{
			gl.UseProgram(program);
			bound.program = program;
		}
	}

	// Makes a vertex array object the one used, only if it is not already
	void BindVertexArrayNow(GLuint vertexArray)
	{
		if (bound.vertexArray != vertexArray)
		{
			gl.BindVertexArray(vertexArray);
			bound.vertexArray = vertexArray;
		}
	}

	// Binds a buffer to the copy-write place, only if it is not already there
	void BindCopyWriteNow(GLuint buffer)
	{
		if (bound.copyWriteBuffer != buffer)
		{
			gl.BindBuffer(GL_COPY_WRITE_BUFFER, buffer);
			bound.copyWriteBuffer = buffer;
		}
	}

	// Makes a stage the active one (0 is GL_TEXTURE0)
	void ActiveUnitNow(GLuint unit)
	{
		if (bound.unit != unit)
		{
			gl.ActiveTexture(GL_TEXTURE0 + unit);
			bound.unit = unit;
		}
	}

	// Puts a picture and a sampler on a stage (stage is less than kBindStages: the loop that calls this runs to kMostStages, which is the same). Only what is
	// different from what is there is bound; the sampler is bound by the stage's number, so it needs no active stage.
	void BindStageNow(uint32_t stage, GLuint picture, GLuint sampler)
	{
		if (bound.picture[stage] != picture)
		{
			ActiveUnitNow(stage);
			gl.BindTexture(GL_TEXTURE_2D, picture);
			bound.picture[stage] = picture;
		}

		if (bound.sampler[stage] != sampler)
		{
			gl.BindSampler(stage, sampler);
			bound.sampler[stage] = sampler;
		}
	}

	// Letting go of an object forgets first: its name may be bound, and OpenGL gives the name to the next object it makes
	void DeleteBuffersForgetting(GLsizei count, const GLuint *names)
	{
		ForgetTheBinds();
		gl.DeleteBuffers(count, names);
	}

	// Lets vertex array objects go, after wiping the memory (a name may be bound and is given out again)
	void DeleteVertexArraysForgetting(GLsizei count, const GLuint *names)
	{
		ForgetTheBinds();
		gl.DeleteVertexArrays(count, names);
	}

	// Lets a program go, after wiping the memory
	void DeleteProgramForgetting(GLuint program)
	{
		ForgetTheBinds();
		gl.DeleteProgram(program);
	}

	// Lets samplers go, after wiping the memory
	void DeleteSamplersForgetting(GLsizei count, const GLuint *names)
	{
		ForgetTheBinds();
		gl.DeleteSamplers(count, names);
	}

	// Finds every function above. False, with the names not found, when one isn't there: the renderer then doesn't start.
	bool LoadTheFunctions()
	{
		std::string missing;

#define AVP_GL_LOAD(type, name) \
		{ \
			void *const address = PlatformGL_ProcAddress("gl" #name); \
			gl.name = reinterpret_cast<type>(address); \
			if (!address) \
			{ \
				missing += " gl" #name; \
			} \
		}
		AVP_GL_FUNCTIONS(AVP_GL_LOAD)
#undef AVP_GL_LOAD

		if (!missing.empty())
		{
			Con_PrintError("This OpenGL doesn't give the renderer these functions, so it can't start:" + missing);
			return false;
		}

		// a new context (or a first one) has nothing bound that this remembers, and its own subpixel bits
		ForgetTheBinds();
		cardStepBits = 0;
		functionsFound = true;
		return true;
	}

	// The OpenGL calls work: the functions are found and the window's context is there
	bool CanCallOpenGL()
	{
		return functionsFound && PlatformGL_IsReady();
	}
}

// ---- THE CARD'S CLOCK (frame_timing.h's CardClock_*; added 2026-12-15 for the AvP port) ----
// frame_timing.cpp times the parts of a frame on the card with marks: jobs in the card's list that note the time when the card reaches them.
// OpenGL's mark is a time query (glQueryCounter with GL_TIMESTAMP, part of OpenGL 3.3): the card writes the time, in nanoseconds, into the query
// when it gets there. A time is read only once OpenGL says it is there (GL_QUERY_RESULT_AVAILABLE), so the game never waits for the card; asking
// can make the driver hand the card what it holds so far, which is not a wait. These functions are looked up apart from the list above, so an
// OpenGL without them loses the card's times, never the renderer.
namespace
{
	// The functions the card's clock needs, found apart from the rest so an OpenGL without them loses the card's times and never the renderer
	struct ClockFunctions
	{
		PFNGLGENQUERIESPROC GenQueries;
		PFNGLDELETEQUERIESPROC DeleteQueries;
		PFNGLQUERYCOUNTERPROC QueryCounter;
		PFNGLGETQUERYOBJECTIVPROC GetQueryObjectiv;
		PFNGLGETQUERYOBJECTUI64VPROC GetQueryObjectui64v;
		PFNGLGETQUERYIVPROC GetQueryiv;   // how many bits the card's time counter has: a driver can name the functions and still have no counter
		PFNGLGETERRORPROC GetError;
	};

	// The clock's functions, filled in by CardClock_Make
	ClockFunctions clockGL;
	std::vector<GLuint> clockPlaces;   // one query for each place frame_timing.cpp asked for; empty until CardClock_Make
}

// Makes count time queries (the card's marks) once; true when they are made (again) at that count. False, and the log says once, when a function or the counter is missing or count is not above 0.
bool CardClock_Make(int count)
{
	if (!clockPlaces.empty())
	{
		return (int)clockPlaces.size() == count;
	}

	if (count <= 0 || !CanCallOpenGL())
	{
		return false;
	}

	clockGL.GenQueries = reinterpret_cast<PFNGLGENQUERIESPROC>(PlatformGL_ProcAddress("glGenQueries"));
	clockGL.DeleteQueries = reinterpret_cast<PFNGLDELETEQUERIESPROC>(PlatformGL_ProcAddress("glDeleteQueries"));
	clockGL.QueryCounter = reinterpret_cast<PFNGLQUERYCOUNTERPROC>(PlatformGL_ProcAddress("glQueryCounter"));
	clockGL.GetQueryObjectiv = reinterpret_cast<PFNGLGETQUERYOBJECTIVPROC>(PlatformGL_ProcAddress("glGetQueryObjectiv"));
	clockGL.GetQueryObjectui64v = reinterpret_cast<PFNGLGETQUERYOBJECTUI64VPROC>(PlatformGL_ProcAddress("glGetQueryObjectui64v"));
	clockGL.GetQueryiv = reinterpret_cast<PFNGLGETQUERYIVPROC>(PlatformGL_ProcAddress("glGetQueryiv"));
	clockGL.GetError = reinterpret_cast<PFNGLGETERRORPROC>(PlatformGL_ProcAddress("glGetError"));

	static bool said = false;

	if (!clockGL.GenQueries || !clockGL.DeleteQueries || !clockGL.QueryCounter || !clockGL.GetQueryObjectiv || !clockGL.GetQueryObjectui64v || !clockGL.GetQueryiv ||
	    !clockGL.GetError)
	{
		if (!said)
		{
			LogString("card: this OpenGL doesn't give the time queries' functions, so the card's times are not taken");
			said = true;
		}

		return false;
	}

	// Finding the functions by name doesn't prove there is a counter behind them: some libraries give a stand-in for any name asked for. So the
	// counter's bits are asked too, and 0 means no times. A driver that doesn't know the question leaves an error, which is read off here, so a
	// later check of OpenGL's errors (gl_picture.cpp's, after a picture is sent) doesn't take it for its own.
	GLint bits = 0;
	clockGL.GetQueryiv(GL_TIMESTAMP, GL_QUERY_COUNTER_BITS, &bits);

	for (int i = 0; i < 8 && clockGL.GetError() != GL_NO_ERROR; i++)
	{
	}

	if (bits <= 0)
	{
		if (!said)
		{
			LogString("card: this OpenGL's time counter has no bits, so the card's times are not taken");
			said = true;
		}

		return false;
	}

	clockPlaces.assign((size_t)count, 0);
	clockGL.GenQueries((GLsizei)count, clockPlaces.data());
	return true;
}

// Puts a time mark in the card's list: the card writes its time into the place's query when it reaches it
void CardClock_Mark(int place)
{
	if (place >= 0 && place < (int)clockPlaces.size() && CanCallOpenGL())
	{
		clockGL.QueryCounter(clockPlaces[place], GL_TIMESTAMP);
	}
}

// Reads a mark's time in nanoseconds when the card has written it: 1 with the time in *nanoseconds, 0 when it is not there yet, -1 for a place that is not one or no clock
int CardClock_Read(int place, uint64_t *nanoseconds)
{
	if (place < 0 || place >= (int)clockPlaces.size() || !nanoseconds || !CanCallOpenGL())
	{
		return -1;
	}

	GLint there = 0;
	clockGL.GetQueryObjectiv(clockPlaces[place], GL_QUERY_RESULT_AVAILABLE, &there);

	if (!there)
	{
		return 0;
	}

	GLuint64 time = 0;
	clockGL.GetQueryObjectui64v(clockPlaces[place], GL_QUERY_RESULT, &time);
	*nanoseconds = (uint64_t)time;
	return 1;
}

// With no context left the queries went with it: only the list is forgotten
void CardClock_Release()
{
	if (!clockPlaces.empty() && CanCallOpenGL())
	{
		clockGL.DeleteQueries((GLsizei)clockPlaces.size(), clockPlaces.data());
	}

	clockPlaces.clear();
}

// The other files that bind things say so here (render_gl_binds.h): the renderer's memory of what is bound is wiped
void RenderGL_ForgetTheBinds()
{
	ForgetTheBinds();
}

// Notes that the pictures' file bound a picture on stage 0 behind the renderer's back: kept when stage 0 is the active one, else the memory is wiped
void RenderGL_NoteStageZeroPicture(unsigned int name)
{
	if (bound.unit == 0)
	{
		bound.picture[0] = (GLuint)name;
	}
	else
	{
		ForgetTheBinds();
	}
}

// ---- WHAT THIS RENDERER MAKES FOR THE GAME ----
// render_null_handles.h names one kind of thing for all of them (RendererThing): a buffer, a layout, or a shader. Each uses its own part.

// One of a shader's numbers (a uniform) as the game last set it, and the Direct3D register it is read from when it says one
namespace
{
	// One of a shader's numbers (a uniform), as the game last set it. One that says its Direct3D register (THE RULES FOR A GLSL FILE) is read
	// from the registers instead: firstRegister and the rows after it (-1: it has none, and value is its number).
	struct Constant
	{
		std::string name;
		enum SHADER_CONSTANT type;
		float value[16];
		bool isSet;
		int firstRegister;
		uint32_t rows;
		bool intRegister;   // firstRegister is one of the int registers (register(iN)), not the float ones
	};
}

// How many copies on the card a buffer the game fills again has
namespace
{
	// How many copies on the card a buffer the game fills again has (THE COPIES ON THE CARD, below): the card may be this many frames behind
	const uint32_t kCardCopies = 3;
}

// What this renderer makes for the game: a buffer, a layout or a shader, each using its own part
struct RendererThing
{
	// A BUFFER (VertexBuffer, IndexBuffer). Its bytes, as the game wrote them: every draw's numbers are checked against these. OpenGL's copy is
	// made at its first draw (buffer), and the part the game has written since OpenGL last had it is sent at the next draw that reads it
	// (unsentFrom to unsentTo). serial is never the same for two buffers, so a layout can tell which one it reads from, even after OpenGL reuses a name.
	std::vector<uint8_t> bytes;
	GLuint buffer = 0;
	GLenum use = GL_DYNAMIC_DRAW;
	size_t lockedFrom = 0;
	size_t lockedTo = 0;
	size_t unsentFrom = 0;
	size_t unsentTo = 0;
	uint64_t serial = 0;

	// Its copies on the card (THE COPIES ON THE CARD, below): how many, which one the draws read now, the card's buffer's size in bytes (all the
	// copies), the frame a draw last read each copy in (0: never), and whether the copy now has to be written the waited-for way until it moves on.
	uint32_t copies = 1;
	uint32_t copy = 0;
	uint64_t cardBytes = 0;
	uint64_t lastFrame[kCardCopies] = {};
	bool mustWait = false;

	// THE ROUNDS (SendWhatIsNew): a round is the draws between two unlocks. How far this round's draws have read so far, and how far the last
	// round's read, which is how far a round's first draw sends.
	size_t readThisRound = 0;
	size_t readLastRound = 0;

	// A LAYOUT (VertexDeclaration). Its elements, copied, because VertexDeclaration::Create forgets its own copy once this says yes. Its vertex
	// array object is made at its first draw (corners), and points at one buffer at one stride (readsSerial, readsStride) until a draw needs another.
	std::vector<vertexElement> layout;
	GLuint corners = 0;
	uint64_t readsSerial = 0;
	uint32_t readsStride = 0;
	// and the buffers it reads its second and third streams from (R_SetVertexStream), by serial and stride; index 0 is not used
	uint64_t readsExtraSerial[3] = { 0, 0, 0 };
	uint32_t readsExtraStride[3] = { 0, 0, 0 };
	// and which copy of each it points at (THE COPIES ON THE CARD)
	uint32_t readsCopy = 0;
	uint32_t readsExtraCopy[3] = { 0, 0, 0 };
	// and the index buffer it last had bound (a vertex array object keeps the index buffer bound to it), with the round of forgetting (WHAT IS BOUND NOW) that was
	// in when it was bound: a different round means the renderer has forgotten what is bound, and the buffer is bound again. Round 0 is never a round.
	GLuint indicesBound = 0;
	uint32_t indicesBoundRound = 0;

	// A SHADER. OpenGL's compiled shader, its file's name, and its numbers in the game's order (THE RULES FOR A GLSL FILE). changes counts every
	// number set, so a program knows when it has to send them again.
	GLuint shader = 0;
	std::string fileName;
	std::vector<Constant> constants;
	uint32_t changes = 0;
};

// What the renderer keeps about what the game set to draw with, and the draws it refused
namespace
{
	// The number the next buffer is given, so no two buffers share one
	uint64_t nextSerial = 1;

	// What the game has set to draw with
	VertexBuffer *setCorners = 0;
	VertexBuffer *setExtraStream[3] = { 0, 0, 0 };   // streams 1 and 2 (R_SetVertexStream); index 0 is not used
	// The index buffer the game set to draw with
	IndexBuffer *setOrder = 0;
	// The layout the game set to draw with
	RendererThing *setLayout = 0;
	// The vertex shader the game set to draw with
	RendererThing *setVertexShader = 0;
	// The pixel shader the game set to draw with
	RendererThing *setPixelShader = 0;

	// Draws refused, counted by why (RenderGL_RefusedDraws gives the sum; the log's last line from this renderer gives each)
	enum Refusal
	{
		kNoShaderPair,     // no pair of shaders set, or one that doesn't link
		kNoBuffers,        // no corners, index numbers or layout set
		kNumberOutside,    // an index number outside its buffer, or a corner outside its own
		kNotOnTheCard,     // the card couldn't make a buffer or a vertex array
		kOutsideTheCopy,   // a place outside the card's copy of a buffer (THE COPIES ON THE CARD): never, unless this file is wrong
		kRefusalKinds
	};

	// The words for each kind of refusal, in the log's last line from this renderer
	const char *const kRefusalWords[kRefusalKinds] = { "no shader pair that links", "no buffers set", "a number outside its buffer", "not made on the card",
		"a place outside the card's copy" };
	// How many draws were refused, by kind
	unsigned long refused[kRefusalKinds] = {};

	// Makes an empty RendererThing for the game's buffer, layout or shader; NULL when there is no memory
	RendererThing *MakeThing()
	{
		return new (std::nothrow) RendererThing();
	}

	// A buffer's bytes, made to the size asked for, all 0. False when there is no memory for them.
	bool SizeTheBytes(RendererThing &thing, uint32_t size)
	{
		try
		{
			thing.bytes.assign(size, 0);
			return true;
		}
		catch (const std::bad_alloc &)
		{
			return false;
		}
	}

	// ---- THE COPIES ON THE CARD (added 2026-12-15 for the AvP port; kept on its own branch until a measure says it is worth it) ----
	// The game fills its lists' buffers again every frame, while the card may still be drawing the frame before from them. Writing bytes a draw
	// has yet to read makes the driver wait for that draw, or copy the buffer behind the game's back, and some drivers pay for that at every send
	// (Mesa's driver for Direct3D 12 is the one this was written for). So a buffer the game fills again (made dynamic) has kCardCopies copies on
	// the card, one after the other in one OpenGL buffer. Each time the game unlocks it, it moves on to its next copy, which the draws last read
	// kCardCopies unlocks ago. A fence after each frame (FlipBuffers) says when the card has finished that frame, and a copy is taken only when
	// the frame that last read it is finished. Inside its copy a buffer is only written past what the frame's draws have read (SendWhatIsNew),
	// so the driver is told not to wait (GL_MAP_UNSYNCHRONIZED_BIT). When the next copy can't be taken (the game unlocks a buffer more than
	// kCardCopies - 1 times in one frame, when a list fills, or a wait fails), the buffer stays in the copy it has and is written the old way,
	// which OpenGL waits for, until it next moves on. Every place given to the card is checked to lie inside the card's buffer (PlaceOnTheCard).
	uint64_t frameNow = 1;   // the frame being drawn: FlipBuffers counts it on

	// A fence put after a frame's draws, to know when the card has finished the frame
	struct FrameFence
	{
		GLsync fence = 0;
		uint64_t frame = 0;   // the frame it was put after (0: none)
	};

	FrameFence frameFences[kCardCopies];   // the last kCardCopies frames' fences
	// Whether the log has said a place was outside the card's copy
	bool toldOutsideTheCopy = false;
	// Whether the log has said a wait for the card failed
	bool toldWaitFailed = false;
	// Whether the log has said a copy could not be mapped
	bool toldMapFailed = false;
	// Whether the log has said a buffer has no room for its copies
	bool toldOneCopy = false;

	// A wait for the card failed once (WaitForTheCard): from then on, for the rest of the run, no buffer moves to another copy, so every write is
	// the waited-for way, and no fence is made or waited for. Without this, every unlock and every frame could wait 5 seconds again. Added
	// 2026-12-15 for the AvP port.
	bool copiesOff = false;

	// Reads off OpenGL's errors, so the next check of them is about what comes next only: an error left by a call here would otherwise be taken
	// for the next check's own (gl_picture.cpp's, after a picture is sent). OpenGL keeps at most a few; 8 reads is more than enough.
	void ReadOffTheErrors()
	{
		for (int i = 0; i < 8 && gl.GetError() != GL_NO_ERROR; i++)
		{
		}
	}

	// Waits for the card to finish all it was asked before the fence. False when that can't be known: the wait failed, or took more than 5 seconds.
	bool WaitForTheCard(GLsync fence)
	{
		for (int second = 0; second < 5; second++)
		{
			GLenum const answer = gl.ClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000ull);

			if (answer == GL_ALREADY_SIGNALED || answer == GL_CONDITION_SATISFIED)
			{
				return true;
			}

			if (answer != GL_TIMEOUT_EXPIRED)
			{
				break;
			}
		}

		copiesOff = true;

		if (!toldWaitFailed)
		{
			toldWaitFailed = true;
			LogString("The OpenGL renderer couldn't wait for the card to finish a frame, so for the rest of this run its buffers are written the waited-for way and no frame waits for the card (said once)");
		}

		return false;
	}

	// A buffer's copy is free to be written without a wait: no draw of a frame the card may still be drawing reads it
	bool CopyIsFree(RendererThing const &thing, uint32_t copy)
	{
		if (copy >= kCardCopies || copiesOff)
		{
			return false;
		}

		uint64_t const lastRead = thing.lastFrame[copy];

		if (lastRead == 0)
		{
			return true;   // never read
		}

		if (lastRead >= frameNow)
		{
			return false;   // read in this frame, which the card hasn't even been given whole yet
		}

		for (uint32_t i = 0; i < kCardCopies; i++)
		{
			if (frameFences[i].frame == lastRead)
			{
				return frameFences[i].fence && WaitForTheCard(frameFences[i].fence);
			}
		}

		// its frame's fence was waited for before it was let go (FlipBuffers), so that frame is finished
		return true;
	}

	// Where bytes from to from + length of a buffer lie in the card's buffer now, in the copy the draws read: checked to lie inside the buffer's
	// own bytes and inside the card's buffer (Tao 1: the card would read or write past its end). False, said once, when they don't.
	bool PlaceOnTheCard(RendererThing const &thing, uint64_t from, uint64_t length, uint64_t &place)
	{
		uint64_t const one = thing.bytes.size();

		// copy is less than copies (at most kCardCopies) and one is a buffer's size, so the sum can't wrap
		if (thing.copy < thing.copies && thing.copies <= kCardCopies && from <= one && length <= one - from && (uint64_t)thing.copy * one + from + length <= thing.cardBytes)
		{
			place = (uint64_t)thing.copy * one + from;
			return true;
		}

		if (!toldOutsideTheCopy)
		{
			toldOutsideTheCopy = true;
			LogString("The OpenGL renderer refused a draw: bytes " + std::to_string((unsigned long long)from) + " to " + std::to_string((unsigned long long)(from + length)) + " of copy " +
				std::to_string(thing.copy) + " of " + std::to_string(thing.copies) + " of a buffer of " + std::to_string((unsigned long long)one) + " bytes are not inside the card's " +
				std::to_string((unsigned long long)thing.cardBytes) + " (said once)");
		}

		return false;
	}

	// A draw reads the buffer's copy now, in this frame
	void NoteReadNow(RendererThing &thing)
	{
		if (thing.copy < kCardCopies)
		{
			thing.lastFrame[thing.copy] = frameNow;
		}
	}

	// OpenGL's copy of a buffer, made the first time a draw needs it, with all of its bytes still to be sent. A buffer the game fills again gets
	// kCardCopies copies (THE COPIES ON THE CARD), when their sum is a size OpenGL can be asked for; one it fills once gets one.
	bool MakeTheCardsCopy(RendererThing &thing)
	{
		if (thing.buffer)
		{
			return true;
		}

		uint64_t const one = thing.bytes.size();

		thing.copies = (thing.use == GL_DYNAMIC_DRAW && one > 0 && one <= (uint64_t)PTRDIFF_MAX / kCardCopies) ? kCardCopies : 1;
		thing.copy = 0;
		thing.cardBytes = 0;
		thing.mustWait = false;

		for (uint32_t c = 0; c < kCardCopies; c++)
		{
			thing.lastFrame[c] = 0;
		}

		gl.GenBuffers(1, &thing.buffer);

		if (!thing.buffer)
		{
			return false;
		}

		// GL_COPY_WRITE_BUFFER is a place to bind a buffer that changes nothing else: an index buffer bound to GL_ELEMENT_ARRAY_BUFFER would
		// become part of whichever vertex array object is bound now
		// the copies' buffer is GL_STREAM_DRAW, as in the measure that chose them: bytes written once and drawn a few times
		thing.cardBytes = one * thing.copies;
		BindCopyWriteNow(thing.buffer);
		ReadOffTheErrors();   // so the check below is about this BufferData only
		gl.BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)thing.cardBytes, NULL, thing.copies > 1 ? GL_STREAM_DRAW : thing.use);

		// The card may have no room for the copies (GL_OUT_OF_MEMORY): then the buffer gets one copy, as a buffer the game fills once has, and is
		// written the waited-for way. With no room for one either, it is given back and the draw is refused (kNotOnTheCard, as when no buffer can
		// be made). Added 2026-12-15 for the AvP port: until then a store that wasn't made was drawn from as if it were.
		if (gl.GetError() != GL_NO_ERROR && thing.copies > 1)
		{
			ReadOffTheErrors();
			thing.copies = 1;
			thing.cardBytes = one;
			gl.BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)thing.cardBytes, NULL, thing.use);

			if (!toldOneCopy)
			{
				toldOneCopy = true;
				LogString("The OpenGL renderer had no room on the card for a buffer's " + std::to_string(kCardCopies) + " copies, so it has one, written the waited-for way (said once)");
			}
		}

		if (gl.GetError() != GL_NO_ERROR)
		{
			ReadOffTheErrors();
			DeleteBuffersForgetting(1, &thing.buffer);
			thing.buffer = 0;
			thing.copies = 1;
			thing.cardBytes = 0;
			return false;
		}

		thing.unsentFrom = 0;
		thing.unsentTo = thing.bytes.size();
		return true;
	}

	// Sends OpenGL what the game has written since it last had it, up to byte upTo at least: the part a draw is about to read. It goes into the
	// copy the draws read now (THE COPIES ON THE CARD): straight in, with no wait, when the copy is the buffer's own for this frame, else the
	// waited-for way. False, with nothing sent, when the place isn't inside the card's buffer.
	//
	// THE ROUNDS. The game fills a buffer, unlocks it, then draws from it many times, each draw reading a little further (a list's items one after
	// the other). Sending only what each draw reads made one send a draw: about 2,900 maps a frame in the Colony, most of the time OpenGL's calls
	// took. So a round's first draw sends as far as the last round's draws read, and the round's later draws find their bytes there. A draw that
	// reads further sends the rest. The bytes sent past what the game wrote this round are its older bytes, the same ones a later draw would have
	// sent: the game doesn't write a buffer between its unlock and its next lock, so what a draw finds on the card doesn't change. Added
	// 2026-12-15 for the AvP port.
	bool SendWhatIsNew(RendererThing &thing, size_t upTo)
	{
		thing.readThisRound = std::max(thing.readThisRound, upTo);

		if (thing.unsentFrom >= thing.unsentTo || thing.unsentFrom >= upTo)
		{
			return true;
		}

		size_t from = thing.unsentFrom;
		size_t const ahead = std::max(upTo, thing.readLastRound);
		size_t const to = std::min(thing.unsentTo, std::min(ahead, thing.bytes.size()));
		uint64_t place = 0;

		if (to <= from)
		{
			return true;
		}

		if (!PlaceOnTheCard(thing, from, to - from, place))
		{
			return false;
		}

		BindCopyWriteNow(thing.buffer);

		bool sent = false;

		if (thing.copies > 1 && !thing.mustWait)
		{
			void *const into = gl.MapBufferRange(GL_COPY_WRITE_BUFFER, (GLintptr)place, (GLsizeiptr)(to - from), GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_RANGE_BIT);

			if (into)
			{
				memcpy(into, thing.bytes.data() + from, to - from);

				if (gl.UnmapBuffer(GL_COPY_WRITE_BUFFER) == GL_TRUE)
				{
					sent = true;
				}
				else
				{
					// OpenGL says the card's buffer was spoilt while it was mapped, and its bytes are undefined: all of this copy up to here is sent again,
					// the waited-for way (0 to to lies inside the card's buffer, as from to to did)
					thing.mustWait = true;
					from = 0;
					place -= (uint64_t)thing.unsentFrom;
				}
			}
			else
			{
				// OpenGL couldn't map the copy: it is written the waited-for way below, and so until the buffer next moves on, as after a spoilt
				// copy above. The error the map left is read off (ReadOffTheErrors says why). Added 2026-12-15 for the AvP port.
				thing.mustWait = true;
				ReadOffTheErrors();

				if (!toldMapFailed)
				{
					toldMapFailed = true;
					LogString("The OpenGL renderer couldn't map a buffer's copy on the card, so it was written the waited-for way (said once)");
				}
			}
		}

		if (!sent)
		{
			gl.BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)place, (GLsizeiptr)(to - from), thing.bytes.data() + from);
		}

		thing.unsentFrom = to;
		return true;
	}

	// The game has written bytes from to to: they are added to what OpenGL hasn't had yet
	void NoteWritten(RendererThing &thing, size_t from, size_t to)
	{
		if (thing.unsentFrom >= thing.unsentTo)
		{
			thing.unsentFrom = from;
			thing.unsentTo = to;
		}
		else
		{
			thing.unsentFrom = std::min(thing.unsentFrom, from);
			thing.unsentTo = std::max(thing.unsentTo, to);
		}
	}

	// Lets the card's copy of a buffer go and puts the buffer back to one copy, nothing sent, so it is made again at its next draw
	void ForgetTheCardsCopy(RendererThing &thing)
	{
		if (thing.buffer && CanCallOpenGL())
		{
			DeleteBuffersForgetting(1, &thing.buffer);
		}

		thing.buffer = 0;
		thing.copies = 1;
		thing.copy = 0;
		thing.cardBytes = 0;
		thing.mustWait = false;
	}

	// As Direct3D's Lock: a size of 0 means from the offset to the end. The bytes locked are noted, to be sent when the buffer is unlocked.
	bool LockTheBytes(RendererThing *thing, bool &isLocked, uint32_t offsetToLock, uint32_t sizeToLock, uint8_t **data)
	{
		if (!data || isLocked || !thing || offsetToLock > thing->bytes.size() || sizeToLock > thing->bytes.size() - offsetToLock)
		{
			return false;
		}

		thing->lockedFrom = offsetToLock;
		thing->lockedTo = sizeToLock ? (size_t)offsetToLock + sizeToLock : thing->bytes.size();
		*data = thing->bytes.data() + offsetToLock;
		isLocked = true;
		return true;
	}

	// Closes a lock: starts a new round, and when the buffer has copies on the card moves on to the next one if it is free (all the bytes are then still to be sent), else notes the written bytes to be sent and has the buffer written the waited-for way until it moves on. False when it was not locked.
	bool UnlockTheBytes(RendererThing *thing, bool &isLocked)
	{
		if (!isLocked || !thing)
		{
			return false;
		}

		isLocked = false;

		// THE ROUNDS (SendWhatIsNew): a new round starts. How far the round that ends read is kept for the new one's first send; a round no draw
		// read from keeps the one before's.
		if (thing->readThisRound > 0)
		{
			thing->readLastRound = thing->readThisRound;
		}

		thing->readThisRound = 0;

		// THE COPIES ON THE CARD: the next copy, when it is free. All of the buffer is then still to be sent to it, because that copy holds what the
		// game wrote kCardCopies unlocks ago. When it isn't free, the buffer stays where it is and is written the waited-for way until it moves on.
		if (thing->copies > 1 && thing->buffer)
		{
			uint32_t const next = (thing->copy + 1) % thing->copies;

			if (CanCallOpenGL() && CopyIsFree(*thing, next))
			{
				thing->copy = next;
				thing->mustWait = false;
				thing->unsentFrom = 0;
				thing->unsentTo = thing->bytes.size();
				return true;
			}

			thing->mustWait = true;
		}

		NoteWritten(*thing, thing->lockedFrom, thing->lockedTo);
		return true;
	}
}

// ---- THE BUFFERS (renderer.h) ----

// Makes the renderer's side of a vertex buffer: its bytes (all 0, the size the game asked), kept to check every draw against. False for one made already or of no size, or when there is no memory.
bool R_CreateVertexBuffer(class VertexBuffer &vertexBuffer)
{
	if (vertexBuffer._vertexBuffer.vertexBuffer || vertexBuffer._sizeInBytes == 0)
	{
		return false;
	}

	RendererThing *const thing = MakeThing();

	if (!thing || !SizeTheBytes(*thing, vertexBuffer._sizeInBytes))
	{
		delete thing;
		return false;
	}

	thing->use = vertexBuffer._usage == USAGE_STATIC ? GL_STATIC_DRAW : GL_DYNAMIC_DRAW;
	thing->serial = nextSerial++;
	vertexBuffer._vertexBuffer.vertexBuffer = thing;
	vertexBuffer._isLocked = false;
	return true;
}

// Lets a vertex buffer go: takes it off what is set to draw with, lets its copy on the card go and its bytes
bool R_ReleaseVertexBuffer(class VertexBuffer &vertexBuffer)
{
	if (setCorners == &vertexBuffer)
	{
		setCorners = 0;
	}

	// a list that goes while it is still set as the second or third stream (the normals, the tangents) is taken off, so no draw reads a deleted one
	for (uint32_t stream = 1; stream <= 2; stream++)
	{
		if (setExtraStream[stream] == &vertexBuffer)
		{
			setExtraStream[stream] = 0;
		}
	}

	RendererThing *const thing = vertexBuffer._vertexBuffer.vertexBuffer;

	if (thing)
	{
		ForgetTheCardsCopy(*thing);
	}

	delete thing;
	vertexBuffer._vertexBuffer.vertexBuffer = 0;
	vertexBuffer._isLocked = false;
	return true;
}

// Opens a part of a vertex buffer for writing and gives its place; false for a part outside it or one open already
bool R_LockVertexBuffer(class VertexBuffer &vertexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, void **data, enum R_USAGE)
{
	uint8_t *bytes = 0;

	if (!data || !LockTheBytes(vertexBuffer._vertexBuffer.vertexBuffer, vertexBuffer._isLocked, offsetToLock, sizeToLock, &bytes))
	{
		return false;
	}

	*data = bytes;
	return true;
}

// Closes a vertex buffer opened for writing; its new bytes are sent at the next draw that reads them
bool R_UnlockVertexBuffer(class VertexBuffer &vertexBuffer)
{
	return UnlockTheBytes(vertexBuffer._vertexBuffer.vertexBuffer, vertexBuffer._isLocked);
}

// Makes a vertex buffer the corners the next draws read; false for one that was not made
bool R_SetVertexBuffer(class VertexBuffer &vertexBuffer)
{
	if (!vertexBuffer._vertexBuffer.vertexBuffer)
	{
		return false;
	}

	setCorners = &vertexBuffer;
	return true;
}

// Direct3D 9's SetStreamSource(stream, buffer) for the second and third stream (renderer.h): the surface pictures' normals and tangents. NULL takes the stream off.
bool R_SetVertexStream(uint32_t stream, class VertexBuffer *vertexBuffer)
{
	if (stream < 1 || stream > 2 || (vertexBuffer && !vertexBuffer->_vertexBuffer.vertexBuffer))
	{
		return false;
	}

	setExtraStream[stream] = vertexBuffer;
	return true;
}

// Makes the renderer's side of an index buffer: its bytes (all 0), kept to check every draw against. False for one made already or of no size, or when there is no memory.
bool R_CreateIndexBuffer(class IndexBuffer &indexBuffer)
{
	if (indexBuffer._indexBuffer.indexBuffer || indexBuffer._sizeInBytes == 0)
	{
		return false;
	}

	RendererThing *const thing = MakeThing();

	if (!thing || !SizeTheBytes(*thing, indexBuffer._sizeInBytes))
	{
		delete thing;
		return false;
	}

	thing->use = indexBuffer._usage == USAGE_STATIC ? GL_STATIC_DRAW : GL_DYNAMIC_DRAW;
	thing->serial = nextSerial++;
	indexBuffer._indexBuffer.indexBuffer = thing;
	indexBuffer._isLocked = false;
	return true;
}

// Lets an index buffer go: takes it off what is set to draw with, lets its copy on the card go and its bytes
bool R_ReleaseIndexBuffer(class IndexBuffer &indexBuffer)
{
	if (setOrder == &indexBuffer)
	{
		setOrder = 0;
	}

	RendererThing *const thing = indexBuffer._indexBuffer.indexBuffer;

	if (thing)
	{
		ForgetTheCardsCopy(*thing);
	}

	delete thing;
	indexBuffer._indexBuffer.indexBuffer = 0;
	indexBuffer._isLocked = false;
	return true;
}

// Opens a part of an index buffer for writing (it starts on an index number's 2 bytes) and gives its place; false for a part outside it or one open already
bool R_LockIndexBuffer(class IndexBuffer &indexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, uint16_t **data, enum R_USAGE)
{
	uint8_t *bytes = 0;

	// an index number is 2 bytes, so a lock starts on one
	if (!data || (offsetToLock & 1u) || !LockTheBytes(indexBuffer._indexBuffer.indexBuffer, indexBuffer._isLocked, offsetToLock, sizeToLock, &bytes))
	{
		return false;
	}

	*data = reinterpret_cast<uint16_t *>(bytes);
	return true;
}

// Closes an index buffer opened for writing; its new bytes are sent at the next draw that reads them
bool R_UnlockIndexBuffer(class IndexBuffer &indexBuffer)
{
	return UnlockTheBytes(indexBuffer._indexBuffer.indexBuffer, indexBuffer._isLocked);
}

// Makes an index buffer the order the next draws read; false for one that was not made
bool R_SetIndexBuffer(class IndexBuffer &indexBuffer)
{
	if (!indexBuffer._indexBuffer.indexBuffer)
	{
		return false;
	}

	setOrder = &indexBuffer;
	return true;
}

// ---- THE LAYOUT OF A BUFFER'S CORNERS (VertexDeclaration) ----

// Makes the renderer's side of a layout: a copy of its elements. The vertex array object is made at the first draw. False for a layout with no elements or one made already.
bool R_CreateVertexDeclaration(class VertexDeclaration *vertexDeclaration)
{
	if (!vertexDeclaration || vertexDeclaration->declaration || vertexDeclaration->elements.empty())
	{
		return false;
	}

	RendererThing *const thing = MakeThing();

	if (!thing)
	{
		return false;
	}

	try
	{
		thing->layout = vertexDeclaration->elements;
	}
	catch (const std::bad_alloc &)
	{
		delete thing;
		return false;
	}

	vertexDeclaration->declaration = thing;
	return true;
}

// Makes a layout the one the next draws read; false for one that was not made
bool R_SetVertexDeclaration(class VertexDeclaration &declaration)
{
	if (!declaration.declaration)
	{
		return false;
	}

	setLayout = declaration.declaration;
	return true;
}

// Lets a layout go with its vertex array object (and takes it off what is set to draw with)
bool R_ReleaseVertexDeclaration(class VertexDeclaration &declaration)
{
	RendererThing *const thing = declaration.declaration;

	if (setLayout == thing)
	{
		setLayout = 0;
	}

	if (thing && thing->corners && CanCallOpenGL())
	{
		DeleteVertexArraysForgetting(1, &thing->corners);
	}

	delete thing;
	declaration.declaration = 0;
	return true;
}

// ---- THE RULES FOR A GLSL FILE ----
// What a file in shaders/glsl/ says, so this loader can use it (written for the team 2026-12-15; the HLSL file of the same name is the one it
// translates, and says the same maths):
// - No #version line. The loader puts "#version 330 core" first, then the helpers below, then "#line 1", so an error's line number is the file's.
// - A vertex shader's inputs, by name: Position (vec4; a corner with three numbers gets w = 1), Diffuse and Specular (vec4, red first, 0 to 1:
//   Direct3D's colours are read in their own byte order), Texture0, Texture1, Texture2 (vec2), Normal and Tangent (vec4). The loader ties each to
//   the corner's part with the same use in the game's layout (TheInputs, below).
// - What a vertex shader hands on: vDiffuse, vSpecular (vec4), vTexture0, vTexture1, vTexture2 (vec2), so any vertex file works with any pixel
//   file an effect puts it with. A pair that is only ever drawn together (surface.vsh and surfaceStatic.vsh with surface.psh) may hand on
//   its own as well, said in both files.
// - A pixel shader's colour: out vec4 Color. One that writes several pictures at once (Direct3D's COLOR0, COLOR1, COLOR2) writes
//   out vec4 Color0, Color1, Color2 instead, each into the picture of the same number.
// - Pictures: uniform sampler2D Tex0, Tex1 ... (the HLSL names); TexN reads stage N. N is the HLSL file's register: a picture at
//   register(s3) is Tex3, whatever its HLSL name, which goes in a comment beside it.
// - A file may take in a shared one as its HLSL file does: a line that is only #include "lightShapes.fxh" takes in
//   shaders/glsl/lightShapes.fxh.glsl. One level only, and the uniforms of the file taken in count with the file's own.
// - The game's numbers: uniforms with the HLSL names. The game numbers a shader's constants in the order D3DX lists them, which is the order of
//   their names (tallText.vsh's are 0 CloakingPhase, 1 OrthographicProj, 2 pX: not their order in the file), and samplers count among them, so
//   that is the order here: a file's uniforms sorted by name. A file declares only what it uses, as D3DX lists only those.
// - A number Direct3D's passes set by REGISTER (SetPixelShaderConstantF(25, ...): pixel_lights.cpp) says its register in a comment on its
//   own line: "uniform vec4 LampAim;   // register(c25)", or a row of them, "uniform vec4 WorldAxes[3];   // register(c0)" for c0 to c2.
//   It is then read from the registers, as Direct3D's card does: a vertex shader's from the vertex registers, a pixel shader's from the
//   pixel registers (render_gl_passes.h), whichever shader set them. Its place among the names still works, and sets the same registers.
//   Only a vec4 or a row of vec4 takes a register here. A matrix the game sets by registers (HLSL "float4x4 M : register(c0)") is a row of four
//   instead, "uniform vec4 M[4];   // register(c0)", and "mul(In.Position, M)" is a dot with each of the four, as surfaceStatic.vsh.glsl does.
//   A register comment on any other type is refused, and the shader with it, so a uniform can't silently miss its numbers. A register past
//   Direct3D 9's own (256 for a vertex shader, 224 for a pixel shader) is refused too.
// - A count Direct3D loops by (HLSL "int Count : register(i0)", set with SetVertexShaderConstantI) is "uniform int Count;   // register(i0)".
//   It reads the first of that int register's four numbers, which is the count; Direct3D 9 has 16 of them. A loop on it says the most it may
//   run as well, as the rows it reads hold no more.
// - A matrix is the game's as it is: HLSL's mul(In.Position, M) is "Position * M" in GLSL.
// - Every vertex shader ends with gl_Position = FromDirect3D(<the corner's place>): Direct3D's depth goes 0 to w, OpenGL's -w to w.
// - Every pixel shader ends with Color = AlphaTested(<its colour>): Direct3D's alpha test, which the game turns on at its start
//   (avpx/renderer/direct3d9/d3_func.cpp). A pixel with no alpha at all is not drawn. (Our reading of d3_func.cpp: ALPHAREF is given a float's bits, and Direct3D
//   reads its low 8 bits, which are 0, so the test is "more than 0".) The exceptions, each said in its own file: a pass Direct3D draws with
//   its alpha test turned off (the per-pixel light passes: pixel_lights.cpp, SetRectangleState) writes its colour as it is, since its alpha
//   can be 0 (lightOne.psh); and a shader whose alpha is always 1 (surface.psh) needs no test.

// What the shader loader fixes for itself: where the files are, its limits, the vertex inputs, the stages, the registers and the helpers every shader begins with
namespace
{
	// The folder the GLSL files are in
	const char *const kShaderFolder = "shaders/glsl/";
	// What is put on the end of an HLSL file's name to find its GLSL file
	const char *const kShaderEnding = ".glsl";
	const size_t kMostShaderFileBytes = 256 * 1024;   // the stock HLSL files are under 4 KB each
	// The most bytes of a shader's compile log that go into the game's log
	const size_t kMostLogBytes = 16 * 1024;
	const int kMostIncludes = 8;   // the stock HLSL files take in one at most; the black hole's pass takes in six (raised from 4 on 2026-12-15 for the AvP port)

	// The vertex shader's inputs, at the place OpenGL is told to put each
	const char *const kInputNames[] = { "Position", "Diffuse", "Specular", "Texture0", "Texture1", "Texture2", "Normal", "Tangent" };
	// How many vertex inputs there are
	const GLuint kInputCount = sizeof kInputNames / sizeof kInputNames[0];
	// The stages a draw can read, TexN for N from 0 up. Direct3D 9's pixel shader has 16 (ps_3_0's s0 to s15), and OpenGL 3.3 promises a pixel
	// shader 16 as well. The game's own pictures, and the filter and the edges the game sets for them, are on the first kGameStages only:
	// renderStates.h's FilteringMode and TextureAddressMode hold 8, as render_gl_textures.cpp's own record does. A stage past those reads
	// only a picture a pass set on it itself (RenderGL_SetStagePicture): the sky's second sun and the lens's picture of the bodies are on
	// stage 8. (Raised from 8 on 2026-12-15 for the AvP port.)
	const uint32_t kMostStages = 16;
	// How many stages hold the game's own pictures, with the filter and edges the game sets
	const uint32_t kGameStages = 8;
	static_assert(kBindStages == kMostStages, "WHAT IS BOUND NOW keeps one picture and one sampler for each of the renderer's stages");
	const uint32_t kMostVertexRegisters = 256;   // Direct3D 9's vs_3_0
	const uint32_t kMostPixelRegisters = 224;    // Direct3D 9's ps_3_0
	const uint32_t kMostIntRegisters = 16;       // Direct3D 9's vs_3_0 and ps_3_0 alike

	// The text every vertex shader starts with: the version, HalfPixel and FromDirect3D (Direct3D's depth 0 to w becomes OpenGL's -w to w, and the half-pixel shift is added)
	const char *const kVertexHelpers =
		"#version 330 core\n"
		"// Given by the game's loader (render_gl.cpp): a place with Direct3D's depth, 0 to w, with OpenGL's, -w to w, and moved by half a pixel\n"
		"// (HalfPixel, set by the loader for the surface being drawn on: Direct3D 9's pixel has its centre at its corner, OpenGL's at its middle. .xy is the shift of a place on the screen as it is,\n"
		"// w of 1, the HUD and the pages; .zw the shift of a place seen in perspective, any other w: RenderGL_SetHalfPixelFor says why the two are told apart)\n"
		"uniform vec4 HalfPixel;\n"
		"vec4 FromDirect3D(vec4 place)\n"
		"{\n"
		"\tvec2 shift = (abs(place.w - 1.0) < 0.0001) ? HalfPixel.xy : HalfPixel.zw;\n"
		"\treturn vec4(place.x + shift.x * place.w, place.y + shift.y * place.w, 2.0 * place.z - place.w, place.w);\n"
		"}\n"
		"#line 1\n";

	// The text every pixel shader starts with: the surface's size and AlphaTested (a pixel with no alpha at all is not drawn)
	const char *const kPixelHelpers =
		"#version 330 core\n"
		"// Given by the game's loader (render_gl.cpp): the size in pixels of the surface being drawn on (SurfaceSize: gl_FragCoord counts rows from the bottom of it, Direct3D's VPOS from the top,\n"
		"// and a pass turns the one into the other with the surface's own height, never one worked out from its constants: in the level editor's box those hold the box's size and its place)\n"
		"uniform vec2 SurfaceSize;\n"
		"// and Direct3D's alpha test as the game sets it, a pixel with no alpha at all is not drawn\n"
		"vec4 AlphaTested(vec4 colour)\n"
		"{\n"
		"\tif (colour.a <= 0.0)\n"
		"\t{\n"
		"\t\tdiscard;\n"
		"\t}\n"
		"\treturn colour;\n"
		"}\n"
		"#line 1\n";

	// The game's own place for shader text: when set, a shader's text is taken from it by name instead of from a file; none reads the plain files
	R_ShaderTextSource shaderTextSource = 0;

	// The place of a layout's element among the inputs, or -1 for one no shader here reads
	int InputFor(VD_USAGE usage, uint8_t usageIndex)
	{
		switch (usage)
		{
			case VDUSAGE_POSITION: return usageIndex == 0 ? 0 : -1;
			case VDUSAGE_COLOR:    return usageIndex <= 1 ? 1 + usageIndex : -1;
			case VDUSAGE_TEXCOORD: return usageIndex <= 2 ? 3 + usageIndex : -1;
			case VDUSAGE_NORMAL:   return usageIndex == 0 ? 6 : -1;
			case VDUSAGE_TANGENT:  return usageIndex == 0 ? 7 : -1;
			default:               return -1;
		}
	}

	// How OpenGL reads an element of a layout: how many numbers, of what kind, whether 0 to 255 means 0 to 1, and its bytes. False for a kind not read here.
	bool HowToRead(VD_TYPE type, GLint &count, GLenum &kind, GLboolean &toOne, uint32_t &bytes)
	{
		toOne = GL_FALSE;

		switch (type)
		{
			case VDTYPE_FLOAT1:    count = 1; kind = GL_FLOAT; bytes = 4; return true;
			case VDTYPE_FLOAT2:    count = 2; kind = GL_FLOAT; bytes = 8; return true;
			case VDTYPE_FLOAT3:    count = 3; kind = GL_FLOAT; bytes = 12; return true;
			case VDTYPE_FLOAT4:    count = 4; kind = GL_FLOAT; bytes = 16; return true;
			// Direct3D's colour: four bytes in memory, blue, green, red, alpha. GL_BGRA as the count reads them in that order, red first for the shader.
			case VDTYPE_COLOR:     count = GL_BGRA; kind = GL_UNSIGNED_BYTE; toOne = GL_TRUE; bytes = 4; return true;
			case VDTYPE_UBYTE4:    count = 4; kind = GL_UNSIGNED_BYTE; bytes = 4; return true;
			case VDTYPE_UBYTE4N:   count = 4; kind = GL_UNSIGNED_BYTE; toOne = GL_TRUE; bytes = 4; return true;
			case VDTYPE_SHORT2:    count = 2; kind = GL_SHORT; bytes = 4; return true;
			case VDTYPE_SHORT4:    count = 4; kind = GL_SHORT; bytes = 8; return true;
			case VDTYPE_SHORT2N:   count = 2; kind = GL_SHORT; toOne = GL_TRUE; bytes = 4; return true;
			case VDTYPE_SHORT4N:   count = 4; kind = GL_SHORT; toOne = GL_TRUE; bytes = 8; return true;
			case VDTYPE_USHORT2N:  count = 2; kind = GL_UNSIGNED_SHORT; toOne = GL_TRUE; bytes = 4; return true;
			case VDTYPE_USHORT4N:  count = 4; kind = GL_UNSIGNED_SHORT; toOne = GL_TRUE; bytes = 8; return true;
			case VDTYPE_FLOAT16_2: count = 2; kind = GL_HALF_FLOAT; bytes = 4; return true;
			case VDTYPE_FLOAT16_4: count = 4; kind = GL_HALF_FLOAT; bytes = 8; return true;
			default:               return false;
		}
	}

	// A shader's file's name is a plain name the game gives (its own words, "vertex.vsh"): letters, digits, '_' and '.', and never "..", so it
	// can't name a file outside the folder
	bool IsAPlainName(const std::string &name)
	{
		if (name.empty() || name.size() > 64 || name.find("..") != std::string::npos)
		{
			return false;
		}

		for (size_t i = 0; i < name.size(); i++)
		{
			char const c = name[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.'))
			{
				return false;
			}
		}

		return true;
	}

	// A shader's text: from the source the game set (renderer.h), or the file. False, with why, when there is none, or it's too big, or not text.
	bool ReadTheText(const std::string &glslName, std::string &text, std::string &why)
	{
		if (shaderTextSource)
		{
			const char *from = 0;
			size_t length = 0;

			if (!shaderTextSource(glslName.c_str(), &from, &length) || !from || length > kMostShaderFileBytes)
			{
				why = "the game's own shader text has none called " + glslName;
				return false;
			}

			text.assign(from, length);
		}
		else
		{
			// The file is opened through plain_write.h's PlainRead_Open, which judges what is open, never the name: a link or a junction in the
			// shaders folder that leads out of it, or a second name (a hard link) of a file somewhere else, is refused (on Linux every link at
			// the name is, and a pipe or a device, without waiting in the open). Its size is asked of the open file, and at most
			// kMostShaderFileBytes are read. (Changed 2026-12-18 for the AvP port, as d3_func.cpp's ReadShaderBytes: a plain ifstream followed
			// a link to any file.)
			std::string const path = kShaderFolder + glslName;
			std::string const folder(kShaderFolder, strlen(kShaderFolder) - 1);   // the folder: kShaderFolder without its /
			std::string refused;
			HANDLE const file = PlainRead_Open(folder, glslName, &refused);

			if (file == INVALID_HANDLE_VALUE)
			{
				why = refused.empty() ? "there is no file " + path : path + " isn't read: " + refused;
				return false;
			}

			// the file is closed however this returns, also when memory runs out in text.assign
			struct ClosedAtTheEnd
			{
				HANDLE handle;
				~ClosedAtTheEnd() { CloseHandle(handle); }
			} const held = { file };

			LARGE_INTEGER size = {};

			if (!GetFileSizeEx(file, &size) || size.QuadPart < 0)
			{
				why = path + " isn't read: its size can't be asked";
				return false;
			}

			if ((unsigned long long)size.QuadPart > kMostShaderFileBytes)
			{
				why = path + " is bigger than a shader can be (" + std::to_string(kMostShaderFileBytes) + " bytes)";
				return false;
			}

			text.assign((size_t)size.QuadPart, '\0');
			DWORD got = 0;

			if (!text.empty() && (!ReadFile(file, &text[0], (DWORD)text.size(), &got, NULL) || got != text.size()))
			{
				why = path + " can't be read whole";
				return false;
			}
		}

		if (text.find('\0') != std::string::npos)
		{
			why = glslName + " is not text";
			return false;
		}

		return true;
	}

	// True for a character a name may begin with: a letter or an underscore
	bool IsWordStart(char c)
	{
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
	}

	// True for a character a name may hold: a letter, an underscore or a digit
	bool IsWordPart(char c)
	{
		return IsWordStart(c) || (c >= '0' && c <= '9');
	}

	// The names of the uniforms a GLSL text declares, sorted by name: the game's numbers for its constants (THE RULES FOR A GLSL FILE). Comments
	// are skipped; "uniform", any precision word, the type, then the name.
	std::vector<std::string> UniformNames(const std::string &text)
	{
		std::vector<std::string> words;
		size_t at = 0;

		while (at < text.size())
		{
			if (text.compare(at, 2, "//") == 0)
			{
				size_t const end = text.find('\n', at);
				at = end == std::string::npos ? text.size() : end;
			}
			else if (text.compare(at, 2, "/*") == 0)
			{
				size_t const end = text.find("*/", at + 2);
				at = end == std::string::npos ? text.size() : end + 2;
			}
			else if (IsWordStart(text[at]))
			{
				size_t const start = at;

				while (at < text.size() && IsWordPart(text[at]))
				{
					at++;
				}

				words.push_back(text.substr(start, at - start));
			}
			else
			{
				// anything else ends a run of words: a uniform's three words are never split by it
				if (text[at] != ' ' && text[at] != '\t' && text[at] != '\r' && text[at] != '\n')
				{
					words.push_back(std::string(1, text[at]));
				}

				at++;
			}
		}

		std::vector<std::string> names;

		for (size_t i = 0; i < words.size(); i++)
		{
			if (words[i] != "uniform")
			{
				continue;
			}

			size_t next = i + 1;

			while (next < words.size() && (words[next] == "lowp" || words[next] == "mediump" || words[next] == "highp"))
			{
				next++;
			}

			// the type, then the name
			if (next + 1 < words.size() && IsWordStart(words[next][0]) && IsWordStart(words[next + 1][0]) &&
				std::find(names.begin(), names.end(), words[next + 1]) == names.end())
			{
				names.push_back(words[next + 1]);
			}
		}

		std::sort(names.begin(), names.end());
		return names;
	}

	// The text with its lines numbered, for the log
	std::string Numbered(const std::string &text)
	{
		std::string out;
		int line = 1;
		size_t at = 0;

		while (at <= text.size() && out.size() < kMostShaderFileBytes * 2)
		{
			size_t end = text.find('\n', at);

			if (end == std::string::npos)
			{
				end = text.size();
			}

			out += std::to_string(line++) + ": " + text.substr(at, end - at) + "\n";
			at = end + 1;
		}

		return out;
	}

	// A line of a text, without the spaces in front of it and behind it (and its \r)
	std::string Trimmed(const std::string &line)
	{
		size_t const first = line.find_first_not_of(" \t\r");

		if (first == std::string::npos)
		{
			return std::string();
		}

		size_t const last = line.find_last_not_of(" \t\r");
		return line.substr(first, last - first + 1);
	}

	// A run of digits from at on, as a number, with at moved past them. False for no digit, or a number past 99999 (no register is near it).
	bool ReadANumber(const std::string &text, size_t &at, uint32_t &number)
	{
		size_t const start = at;
		number = 0;

		while (at < text.size() && text[at] >= '0' && text[at] <= '9' && at - start < 5)
		{
			number = number * 10 + (uint32_t)(text[at] - '0');
			at++;
		}

		return at > start && (at >= text.size() || text[at] < '0' || text[at] > '9');
	}

	// The word (letters, digits, _) that starts at at, after any spaces, with at moved past it; empty when there is none
	std::string NextWord(const std::string &text, size_t &at)
	{
		while (at < text.size() && (text[at] == ' ' || text[at] == '\t'))
		{
			at++;
		}

		size_t const start = at;

		while (at < text.size() && IsWordPart(text[at]))
		{
			at++;
		}

		return text.substr(start, at - start);
	}

	// Each uniform's Direct3D register, from the comment on its line (THE RULES FOR A GLSL FILE): "uniform vec4 <name>;" or
	// "uniform vec4 <name>[<rows>];", then // and register(c<number>) in the comment. That constant is then read from registers <number> on.
	// "uniform int <name>;" with register(i<number>) reads that int register. False, with why, for a register comment on any other type, a
	// number that isn't one, or registers past mostRegisters (kMostIntRegisters for an int): the shader is refused, as a file that says what
	// this loader can't do.
	bool ReadTheRegisters(const std::string &text, uint32_t mostRegisters, std::vector<Constant> &constants, std::string &why)
	{
		size_t at = 0;

		while (at < text.size())
		{
			size_t end = text.find('\n', at);

			if (end == std::string::npos)
			{
				end = text.size();
			}

			std::string const line = text.substr(at, end - at);
			at = end + 1;

			size_t const comment = line.find("//");
			size_t const floatMark = comment == std::string::npos ? std::string::npos : line.find("register(c", comment);
			size_t const intMark = comment == std::string::npos ? std::string::npos : line.find("register(i", comment);
			size_t const mark = floatMark != std::string::npos ? floatMark : intMark;
			bool const isInt = floatMark == std::string::npos;

			if (mark == std::string::npos)
			{
				continue;
			}

			// the code: uniform, any precision word, vec4, the name, any [rows], ;
			std::string const code = line.substr(0, comment);
			size_t place = 0;

			if (NextWord(code, place) != "uniform")
			{
				continue;
			}

			std::string type = NextWord(code, place);

			while (type == "lowp" || type == "mediump" || type == "highp")
			{
				type = NextWord(code, place);
			}

			std::string const name = NextWord(code, place);

			if (name.empty())
			{
				continue;
			}

			if (type != (isInt ? "int" : "vec4"))
			{
				why = name + " is a " + type + " with a register" + (isInt ? "(i" : "(c") + " comment, which only " + (isInt ? "an int" : "a vec4 or a row of vec4") +
					" takes" + (isInt ? "" : " (a matrix is a row of four vec4: THE RULES FOR A GLSL FILE)");
				return false;
			}

			uint32_t rows = 1;
			std::string const rest = Trimmed(code.substr(place));

			if (rest != ";")
			{
				size_t inside = 1;

				if (rest.empty() || rest[0] != '[' || !ReadANumber(rest, inside, rows) || rest.compare(inside, std::string::npos, "];") != 0 || rows == 0)
				{
					continue;   // not a plain declaration: the compiler has said what it thinks of it
				}

				if (isInt)
				{
					why = name + " is a row of ints with a register(i comment: only one int takes an int register";
					return false;
				}
			}

			size_t numberAt = mark + 10;
			uint32_t first = 0;
			uint32_t const most = isInt ? kMostIntRegisters : mostRegisters;

			if (!ReadANumber(line, numberAt, first) || numberAt >= line.size() || line[numberAt] != ')')
			{
				why = name + "'s register(" + (isInt ? "i" : "c") + " is not a number and a )";
				return false;
			}

			if (first >= most || rows > most - first)
			{
				why = name + " is at " + (isInt ? "int " : "") + "registers " + std::to_string(first) + " to " + std::to_string(first + rows - 1) +
					", past Direct3D 9's " + std::to_string(most);
				return false;
			}

			for (size_t i = 0; i < constants.size(); i++)
			{
				if (constants[i].name == name)
				{
					constants[i].firstRegister = (int)first;
					constants[i].rows = rows;
					constants[i].intRegister = isInt;
				}
			}
		}

		return true;
	}

	// Whether a text has a line that starts with #include
	bool TakesInAFile(const std::string &text)
	{
		size_t at = 0;

		while (at < text.size())
		{
			size_t end = text.find('\n', at);

			if (end == std::string::npos)
			{
				end = text.size();
			}

			if (Trimmed(text.substr(at, end - at)).compare(0, 8, "#include") == 0)
			{
				return true;
			}

			at = end + 1;
		}

		return false;
	}

	// The text with each #include "<name>" line replaced by the text of shaders/glsl/<name>.glsl (THE RULES FOR A GLSL FILE), between #line
	// marks, so that an error's line number is still its own file's: OpenGL says "1:12" for line 12 of the first file taken in, "0:40" for
	// line 40 of the file itself. False, with why, for an #include that isn't exactly that, a name that isn't plain, a file that isn't there,
	// a file taken in that takes in another, more than kMostIncludes, or a whole text over twice the size of one file. (Added 2026-12-15 for
	// the AvP port: the light passes share lightShapes.fxh.)
	bool WithTheIncludes(const std::string &glslName, std::string &text, std::string &why)
	{
		std::string out;
		size_t at = 0;
		int line = 1;
		int includes = 0;

		while (at < text.size())
		{
			size_t end = text.find('\n', at);

			if (end == std::string::npos)
			{
				end = text.size();
			}

			std::string const whole = text.substr(at, end - at);
			std::string const trimmed = Trimmed(whole);

			if (trimmed.compare(0, 8, "#include") != 0)
			{
				out += whole;

				if (end < text.size())
				{
					out += "\n";
				}
			}
			else
			{
				size_t const open = trimmed.find('"');
				size_t const close = open == std::string::npos ? std::string::npos : trimmed.find('"', open + 1);
				bool const spaced = open != std::string::npos && open > 8 && trimmed.find_first_not_of(" \t", 8) == open;
				std::string const name = close == std::string::npos ? std::string() : trimmed.substr(open + 1, close - open - 1);

				if (!spaced || close != trimmed.size() - 1 || !IsAPlainName(name))
				{
					why = glslName + " line " + std::to_string(line) + ": an #include must be #include \"<a plain file name>\"";
					return false;
				}

				if (++includes > kMostIncludes)
				{
					why = glslName + " takes in more than " + std::to_string(kMostIncludes) + " files";
					return false;
				}

				std::string taken;
				std::string whyNot;

				if (!ReadTheText(name + kShaderEnding, taken, whyNot))
				{
					why = glslName + " takes in " + name + ", and " + whyNot;
					return false;
				}

				if (TakesInAFile(taken))
				{
					why = name + kShaderEnding + " takes in another file, and a file taken in may not";
					return false;
				}

				out += "#line 1 " + std::to_string(includes) + "\n" + taken + "\n#line " + std::to_string(line + 1) + " 0\n";
			}

			if (out.size() > 2 * kMostShaderFileBytes)
			{
				why = glslName + " with the files it takes in is bigger than " + std::to_string(2 * kMostShaderFileBytes) + " bytes";
				return false;
			}

			at = end + 1;
			line++;
		}

		text = out;
		return true;
	}

	// Whether the card layer has a shader of this name as one of its own, in shaders/glsl/avpx/ (the water, the rain, the waterfall and the look under the water are drawn by the card
	// layer, not as one of the game's effects, so this loader never sees their files; added 2026-12-15 for the AvP port, so that the log does not say they are left out when they are drawn)
	bool TheCardLayerHasIt(const std::string &glslName)
	{
		if (shaderTextSource)
		{
			return false;
		}

		// opened through PlainRead_Open too, and nothing read (changed 2026-12-18 for the AvP port: a plain ifstream followed a link, and on
		// Linux waited in the open of a pipe)
		std::string refused;
		HANDLE const file = PlainRead_Open(std::string(kShaderFolder) + "avpx", glslName, &refused);

		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		CloseHandle(file);
		return true;
	}

	// Makes a shader of one kind (GL_VERTEX_SHADER or GL_FRAGMENT_SHADER) from the game's file name, into thing. False when there is no file for
	// it (it is held) or it doesn't compile: the log says which, with the file's text for the second.
	bool CompileTheShader(GLenum kind, const std::string &fileName, RendererThing &thing)
	{
		if (!CanCallOpenGL())
		{
			return false;
		}

		if (!IsAPlainName(fileName))
		{
			Con_PrintError("A shader's name isn't a plain file name, so it isn't read: " + fileName);
			return false;
		}

		std::string const glslName = fileName + kShaderEnding;
		std::string text;
		std::string why;

		if (!ReadTheText(glslName, text, why))
		{
			if (TheCardLayerHasIt(glslName))
			{
				LogString("The OpenGL renderer makes no game effect from " + fileName + ": the card layer draws it from shaders/glsl/avpx/" + glslName);
			}
			else
			{
				LogString("The OpenGL renderer has no " + fileName + " (held: its effect is left out): " + why);
			}

			return false;
		}

		if (!WithTheIncludes(glslName, text, why))
		{
			Con_PrintError("The shader " + glslName + " can't take in what it asks for, so its effect is left out (the log has why)");
			LogErrorString("The shader " + glslName + " can't take in what it asks for: " + why);
			return false;
		}

		std::string const whole = std::string(kind == GL_VERTEX_SHADER ? kVertexHelpers : kPixelHelpers) + text;
		const GLchar *const parts[1] = { whole.c_str() };
		GLint const lengths[1] = { (GLint)whole.size() };

		GLuint const shader = gl.CreateShader(kind);

		if (!shader)
		{
			Con_PrintError("OpenGL made no shader for " + glslName);
			return false;
		}

		gl.ShaderSource(shader, 1, parts, lengths);
		gl.CompileShader(shader);

		GLint compiled = GL_FALSE;
		gl.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);

		if (compiled != GL_TRUE)
		{
			std::vector<GLchar> message(kMostLogBytes, 0);
			GLsizei length = 0;
			gl.GetShaderInfoLog(shader, (GLsizei)message.size() - 1, &length, message.data());
			gl.DeleteShader(shader);

			Con_PrintError("The shader " + glslName + " didn't compile, so its effect is left out (the log has why)");
			LogErrorString("The shader " + glslName + " didn't compile. OpenGL says:\n" + std::string(message.data()) + "\nIts text:\n" + Numbered(text));
			return false;
		}

		std::vector<std::string> const names = UniformNames(text);

		thing.constants.clear();

		for (size_t i = 0; i < names.size(); i++)
		{
			Constant constant;
			constant.name = names[i];
			constant.type = CONST_FLOAT;
			memset(constant.value, 0, sizeof constant.value);
			constant.isSet = false;
			constant.firstRegister = -1;
			constant.rows = 1;
			constant.intRegister = false;
			thing.constants.push_back(constant);
		}

		if (!ReadTheRegisters(text, kind == GL_VERTEX_SHADER ? kMostVertexRegisters : kMostPixelRegisters, thing.constants, why))
		{
			gl.DeleteShader(shader);
			thing.constants.clear();

			Con_PrintError("The shader " + glslName + " says a register this renderer hasn't got, so its effect is left out (the log has why)");
			LogErrorString("The shader " + glslName + " says a register this renderer hasn't got: " + why);
			return false;
		}

		thing.shader = shader;
		thing.fileName = glslName;
		return true;
	}

	// THE REGISTERS (render_gl_passes.h): Direct3D 9's constant registers, 4 numbers each, one set for vertex shaders and one for pixel shaders,
	// as the card keeps them: 0 until set, and read by every shader that has a constant there. A version goes up at every change, so a program
	// sends them again only when it is behind.
	float vertexRegisters[kMostVertexRegisters][4] = {};
	// The pixel shaders' registers
	float pixelRegisters[kMostPixelRegisters][4] = {};
	// The vertex registers' version, up at every change
	uint32_t vertexRegistersVersion = 1;
	// The pixel registers' version, up at every change
	uint32_t pixelRegistersVersion = 1;

	// and the int registers a loop reads its count from (16 of each, 4 numbers each), counted in the same versions
	int vertexIntRegisters[kMostIntRegisters][4] = {};
	// The pixel shaders' int registers
	int pixelIntRegisters[kMostIntRegisters][4] = {};

	// Keeps int registers (count of 4 numbers each, from first on) and counts the change. False for no numbers or a register past the 16.
	bool KeepTheIntRegisters(bool pixel, uint32_t first, const int *values, uint32_t count)
	{
		if (!values || count == 0 || first >= kMostIntRegisters || count > kMostIntRegisters - first)
		{
			return false;
		}

		memcpy(pixel ? pixelIntRegisters[first] : vertexIntRegisters[first], values, (size_t)count * 4 * sizeof(int));
		(pixel ? pixelRegistersVersion : vertexRegistersVersion)++;
		return true;
	}

	// Keeps float registers (count of 4 numbers each, from first on) and counts the change. False for no numbers or a register past the shader kind's own most (256 vertex, 224 pixel).
	bool KeepTheRegisters(bool pixel, uint32_t first, const float *values, uint32_t count)
	{
		uint32_t const most = pixel ? kMostPixelRegisters : kMostVertexRegisters;

		if (!values || count == 0 || first >= most || count > most - first)
		{
			return false;
		}

		memcpy(pixel ? pixelRegisters[first] : vertexRegisters[first], values, (size_t)count * 4 * sizeof(float));
		(pixel ? pixelRegistersVersion : vertexRegistersVersion)++;
		return true;
	}

	// Keeps a number the game sets, to be sent at the next draw. Refused for a number the shader hasn't got (Direct3D's renderer asserts on it).
	// A number with a register goes into the registers, as Direct3D's card keeps it: up to as many as the number fills, 4 numbers to each,
	// what it doesn't fill 0.
	bool KeepTheConstant(RendererThing *thing, bool pixel, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
	{
		if (!thing || !constantData || registerIndex >= thing->constants.size())
		{
			return false;
		}

		size_t bytes = 0;

		switch (type)
		{
			case CONST_INT:     bytes = 4; break;
			case CONST_FLOAT:   bytes = 4; break;
			case CONST_VECTOR3: bytes = 12; break;
			case CONST_VECTOR4: bytes = 16; break;
			case CONST_MATRIX:  bytes = 64; break;
			default:            return false;
		}

		Constant &constant = thing->constants[registerIndex];

		// an int register takes an int: its first number, as SetVertexShaderConstantI's loop count
		if (constant.firstRegister >= 0 && constant.intRegister)
		{
			int filled[4] = {};

			if (type != CONST_INT)
			{
				return false;
			}

			memcpy(filled, constantData, sizeof(int));
			return KeepTheIntRegisters(pixel, (uint32_t)constant.firstRegister, filled, 1);
		}

		if (constant.firstRegister >= 0)
		{
			float filled[16] = {};
			memcpy(filled, constantData, bytes);
			return KeepTheRegisters(pixel, (uint32_t)constant.firstRegister, filled, std::min<uint32_t>((uint32_t)((bytes + 15) / 16), constant.rows));
		}

		memset(constant.value, 0, sizeof constant.value);
		memcpy(constant.value, constantData, bytes);
		constant.type = type;
		constant.isSet = true;
		thing->changes++;
		return true;
	}

	// ---- THE PROGRAMS: a vertex shader and a pixel shader linked, made the first time a draw uses the pair ----

	// A program: one vertex shader and one pixel shader linked, with where each of their numbers is in it, what was last sent to it, and which stages it reads
	struct Program
	{
		RendererThing *vertex;
		RendererThing *pixel;
		GLuint program;
		bool works;
		std::vector<GLint> vertexPlaces;   // where each of the vertex shader's numbers is, in the program (-1: not there)
		std::vector<GLint> pixelPlaces;
		uint32_t vertexSent;               // the shader's changes count when its numbers were last sent; a count it can't have at first
		uint32_t pixelSent;
		uint32_t stages;                   // bit N: the program reads stage N's picture (TexN)
		uint32_t vertexRegistersSent;      // the registers' version when they were last sent
		uint32_t pixelRegistersSent;
		GLint halfPixelPlace;              // where HalfPixel is in the program (-1: its vertex shader never calls FromDirect3D)
		GLint surfaceSizePlace;            // where SurfaceSize is in the program (-1: its pixel shader never reads it)
		uint32_t halfPixelSent;            // the half pixel's (and the surface size's) version when it was last sent
	};

	// Every program made, one for each pair of shaders the game used
	std::vector<Program> programs;

	// THE HALF PIXEL of the surface being drawn on (see the note at the top): 1 over its width, minus 1 over its height. The version goes up each time the
	// numbers change, so a program sends them to the card only when it is behind. Before any surface is said, 0 and 0 move nothing.
	float halfPixel[4] = { 0.0f, 0.0f, 0.0f, 0.0f };   // .xy for a place on the screen as it is, .zw for a place in perspective (kVertexHelpers)
	// LINES KEEP THE HAIR (measured: the editor's Waypoint lines came out 1,012 pixels from Direct3D 9's with the hair, 3,391 with exactly half): a line is picked pixel by pixel by the card's own rule
	// for where it leaves a pixel, and the hair sits right with Direct3D 9's. So a draw of lines, or of polygons drawn as lines (the wire views), is given the hair for a place in perspective too
	bool halfPixelLines = false;   // the numbers last sent are the lines' (the hair in all four)
	bool drawingLines = false;     // the draw in hand is GL_LINES (DrawPrimitivesFromMemory)
	float surfaceSize[2] = { 0.0f, 0.0f };   // the same surface's width and height in pixels (SurfaceSize, said in kPixelHelpers), sent with it
	// The half-pixel shift's version, up at every change
	uint32_t halfPixelVersion = 1;

	// Forgets every program a shader is in, when the shader goes: another shader could be made at the same address
	void ForgetProgramsWith(RendererThing *shader)
	{
		for (size_t i = programs.size(); i-- > 0;)
		{
			if (programs[i].vertex == shader || programs[i].pixel == shader)
			{
				if (programs[i].program && CanCallOpenGL())
				{
					DeleteProgramForgetting(programs[i].program);
				}

				programs.erase(programs.begin() + (std::ptrdiff_t)i);
			}
		}
	}

	// The place of each of a shader's numbers in a program, in the order of the shader's own list (-1 for one the program does not have)
	std::vector<GLint> PlacesOf(GLuint program, const RendererThing &shader)
	{
		std::vector<GLint> places;

		for (size_t i = 0; i < shader.constants.size(); i++)
		{
			places.push_back(gl.GetUniformLocation(program, shader.constants[i].name.c_str()));
		}

		return places;
	}

	// The program for the pair the game has set, made if it's new. 0 when no pair is set, or the pair doesn't link (said once, in the log).
	Program *TheProgram()
	{
		if (!setVertexShader || !setPixelShader || !setVertexShader->shader || !setPixelShader->shader)
		{
			return 0;
		}

		for (size_t i = 0; i < programs.size(); i++)
		{
			if (programs[i].vertex == setVertexShader && programs[i].pixel == setPixelShader)
			{
				return programs[i].works ? &programs[i] : 0;
			}
		}

		Program made;
		made.vertex = setVertexShader;
		made.pixel = setPixelShader;
		made.program = gl.CreateProgram();
		made.works = false;
		made.vertexSent = setVertexShader->changes - 1;
		made.pixelSent = setPixelShader->changes - 1;
		made.stages = 0;
		made.vertexRegistersSent = vertexRegistersVersion - 1;
		made.pixelRegistersSent = pixelRegistersVersion - 1;
		made.halfPixelPlace = -1;
		made.surfaceSizePlace = -1;
		made.halfPixelSent = halfPixelVersion - 1;

		if (made.program)
		{
			gl.AttachShader(made.program, setVertexShader->shader);
			gl.AttachShader(made.program, setPixelShader->shader);

			for (GLuint input = 0; input < kInputCount; input++)
			{
				gl.BindAttribLocation(made.program, input, kInputNames[input]);
			}

			gl.BindFragDataLocation(made.program, 0, "Color");
			gl.BindFragDataLocation(made.program, 0, "Color0");   // a shader that writes several pictures at once (THE RULES FOR A GLSL FILE)
			gl.BindFragDataLocation(made.program, 1, "Color1");
			gl.BindFragDataLocation(made.program, 2, "Color2");
			gl.LinkProgram(made.program);

			GLint linked = GL_FALSE;
			gl.GetProgramiv(made.program, GL_LINK_STATUS, &linked);

			if (linked == GL_TRUE)
			{
				made.works = true;
				made.vertexPlaces = PlacesOf(made.program, *setVertexShader);
				made.pixelPlaces = PlacesOf(made.program, *setPixelShader);
				made.halfPixelPlace = gl.GetUniformLocation(made.program, "HalfPixel");
				made.surfaceSizePlace = gl.GetUniformLocation(made.program, "SurfaceSize");

				// each stage's picture: TexN reads stage N
				BindProgramNow(made.program);

				for (uint32_t stage = 0; stage < kMostStages; stage++)
				{
					std::string const name = "Tex" + std::to_string(stage);
					GLint const place = gl.GetUniformLocation(made.program, name.c_str());

					if (place >= 0)
					{
						gl.Uniform1i(place, (GLint)stage);
						made.stages |= 1u << stage;
					}
				}
			}
			else
			{
				std::vector<GLchar> message(kMostLogBytes, 0);
				GLsizei length = 0;
				gl.GetProgramInfoLog(made.program, (GLsizei)message.size() - 1, &length, message.data());

				Con_PrintError("The shaders " + setVertexShader->fileName + " and " + setPixelShader->fileName + " don't link, so what is drawn with them is left out (the log has why)");
				LogErrorString("The shaders " + setVertexShader->fileName + " and " + setPixelShader->fileName + " don't link. OpenGL says:\n" + std::string(message.data()));

				DeleteProgramForgetting(made.program);
				made.program = 0;
			}
		}

		programs.push_back(made);
		return programs.back().works ? &programs.back() : 0;
	}

	// Sends a shader's numbers that the game set and that have no register, to the places they have in the program
	void SendTheConstants(const RendererThing &shader, const std::vector<GLint> &places)
	{
		for (size_t i = 0; i < shader.constants.size() && i < places.size(); i++)
		{
			Constant const &constant = shader.constants[i];

			if (!constant.isSet || places[i] < 0 || constant.firstRegister >= 0)
			{
				continue;
			}

			switch (constant.type)
			{
				case CONST_INT:
				{
					int32_t whole = 0;
					memcpy(&whole, constant.value, 4);
					gl.Uniform1i(places[i], whole);
					break;
				}
				case CONST_FLOAT:   gl.Uniform1fv(places[i], 1, constant.value); break;
				case CONST_VECTOR3: gl.Uniform3fv(places[i], 1, constant.value); break;
				case CONST_VECTOR4: gl.Uniform4fv(places[i], 1, constant.value); break;
				// The game's matrix is by rows (Direct3D's way); GL_TRUE turns it, so "Position * M" in GLSL is HLSL's mul(Position, M)
				case CONST_MATRIX:  gl.UniformMatrix4fv(places[i], 1, GL_TRUE, constant.value); break;
				default:            break;
			}
		}
	}

	// The numbers of a shader's constants that have registers, from the registers (rows of 4: ReadTheRegisters checked they are all there).
	// An int register gives its first number.
	void SendTheRegisters(const RendererThing &shader, const std::vector<GLint> &places, const float (*registers)[4], const int (*intRegisters)[4])
	{
		for (size_t i = 0; i < shader.constants.size() && i < places.size(); i++)
		{
			Constant const &constant = shader.constants[i];

			if (constant.firstRegister >= 0 && places[i] >= 0)
			{
				if (constant.intRegister)
				{
					gl.Uniform1i(places[i], (GLint)intRegisters[constant.firstRegister][0]);
				}
				else
				{
					gl.Uniform4fv(places[i], (GLsizei)constant.rows, registers[constant.firstRegister]);
				}
			}
		}
	}

	// A picture a pass reads on a stage in place of the game's (RenderGL_SetStagePicture), until it is taken off
	struct StagePicture
	{
		bool on;
		GLuint picture;
		bool smooth;
		bool clamped;
		bool heldDown;   // repeated across and held at its top and bottom (RenderGL_SetStagePictureHeldDown); clamped is then false
		bool smallerCopies;   // with heldDown: read through its smaller copies, blended (RenderGL_SetStagePictureHeldDownWithCopies)
	};

	// The picture each stage is read from when a pass has set one on it
	StagePicture stagePictures[kMostStages] = {};

	// kGameStages is the length of the game's own record of each stage's filter and edges: if that record grows or shrinks, this says so
	static_assert(sizeof CurrentRenderStates.FilteringMode / sizeof CurrentRenderStates.FilteringMode[0] == kGameStages, "kGameStages is FilteringMode's length");
	static_assert(sizeof CurrentRenderStates.TextureAddressMode / sizeof CurrentRenderStates.TextureAddressMode[0] == kGameStages, "kGameStages is TextureAddressMode's length");

	// The four ways a picture is read: smooth or not, wrapped or clamped at its edges. Direct3D's renderer never uses the smaller copies (it sets
	// no MIPFILTER), so neither does this, except where a pass asks for them (RenderGL_SetStageReadsSmallerCopies: the relief's depth map).
	GLuint samplers[2][2] = { { 0, 0 }, { 0, 0 } };

	// And a fifth way, for a pass's own picture only: repeated across and held at its top and bottom edges, smooth or not (Direct3D's ADDRESSU WRAP
	// with ADDRESSV CLAMP: a black hole's gas, round its disc and across it, and the sky's bodies and their clouds round their globes; added
	// 2026-12-15 for the AvP port)
	GLuint heldDownSamplers[2] = { 0, 0 };

	// The same held-down way, smooth, read through the picture's smaller copies, blended (Direct3D's MIPFILTER LINEAR): a sky body's picture and its
	// clouds', as pixel_lights.cpp reads them, so a body far off reads the picture's small copy and not a few of its pixels. A game picture made here has
	// its last copy set (GL_TEXTURE_MAX_LEVEL, gl_picture.cpp), so it reads whole with any number of copies. (Added 2026-12-15 for the AvP port.)
	GLuint heldDownSmallerCopiesSampler = 0;

	// The same, smooth, with the smaller copies blended as the picture has them (Direct3D's MIPFILTER_LINEAR). Only for a picture that has them all down
	// to one texel, as a relief map and the flat picture that stands in for one do: a card reads any other as no picture at all.
	GLuint smallerCopiesSamplers[2][2] = { { 0, 0 }, { 0, 0 } };
	// Which stages read their picture through its smaller copies
	bool stageReadsSmallerCopies[kMostStages] = {};

	// Makes every sampler the draws read pictures with: smooth or not and repeated or clamped, held down, and the ones that blend smaller copies
	void MakeTheSamplers()
	{
		for (int smooth = 0; smooth < 2; smooth++)
		{
			for (int clamped = 0; clamped < 2; clamped++)
			{
				GLuint &sampler = samplers[smooth][clamped];
				gl.GenSamplers(1, &sampler);

				GLint const filter = smooth ? GL_LINEAR : GL_NEAREST;
				GLint const edge = clamped ? GL_CLAMP_TO_EDGE : GL_REPEAT;

				gl.SamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, filter);
				gl.SamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, filter);
				gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_S, edge);
				gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_T, edge);
			}

			GLuint &heldDown = heldDownSamplers[smooth];
			gl.GenSamplers(1, &heldDown);
			gl.SamplerParameteri(heldDown, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
			gl.SamplerParameteri(heldDown, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
			gl.SamplerParameteri(heldDown, GL_TEXTURE_WRAP_S, GL_REPEAT);
			gl.SamplerParameteri(heldDown, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		}

		for (int smooth = 0; smooth < 2; smooth++)
		{
			for (int clamped = 0; clamped < 2; clamped++)
			{
				GLuint &sampler = smallerCopiesSamplers[smooth][clamped];
				gl.GenSamplers(1, &sampler);

				GLint const edge = clamped ? GL_CLAMP_TO_EDGE : GL_REPEAT;

				gl.SamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR);
				gl.SamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
				gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_S, edge);
				gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_T, edge);
			}
		}

		gl.GenSamplers(1, &heldDownSmallerCopiesSampler);
		gl.SamplerParameteri(heldDownSmallerCopiesSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		gl.SamplerParameteri(heldDownSmallerCopiesSampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		gl.SamplerParameteri(heldDownSmallerCopiesSampler, GL_TEXTURE_WRAP_S, GL_REPEAT);
		gl.SamplerParameteri(heldDownSmallerCopiesSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}

	// Everything a draw needs from the program: the program itself, the numbers set since it last drew, and each stage's picture, read as the record says
	void UseTheProgram(Program &program)
	{
		BindProgramNow(program.program);

		bool const lines = drawingLines || CurrentRenderStates.WireFrameModeIsOn != 0;

		if (lines != halfPixelLines)
		{
			halfPixelLines = lines;
			halfPixelVersion++;
		}

		if (program.vertexSent != program.vertex->changes)
		{
			SendTheConstants(*program.vertex, program.vertexPlaces);
			program.vertexSent = program.vertex->changes;
		}

		if (program.pixelSent != program.pixel->changes)
		{
			SendTheConstants(*program.pixel, program.pixelPlaces);
			program.pixelSent = program.pixel->changes;
		}

		if (program.vertexRegistersSent != vertexRegistersVersion)
		{
			SendTheRegisters(*program.vertex, program.vertexPlaces, vertexRegisters, vertexIntRegisters);
			program.vertexRegistersSent = vertexRegistersVersion;
		}

		if (program.pixelRegistersSent != pixelRegistersVersion)
		{
			SendTheRegisters(*program.pixel, program.pixelPlaces, pixelRegisters, pixelIntRegisters);
			program.pixelRegistersSent = pixelRegistersVersion;
		}

		if (program.halfPixelSent != halfPixelVersion)
		{
			if (program.halfPixelPlace >= 0)
			{
				float sent[4];

				for (int i = 0; i < 4; i++)
				{
					sent[i] = halfPixelLines ? halfPixel[i & 1] : halfPixel[i];
				}

				gl.Uniform4fv(program.halfPixelPlace, 1, sent);
			}

			if (program.surfaceSizePlace >= 0)
			{
				gl.Uniform2fv(program.surfaceSizePlace, 1, surfaceSize);
			}

			program.halfPixelSent = halfPixelVersion;
		}

		for (uint32_t stage = 0; stage < kMostStages; stage++)
		{
			if (!(program.stages & (1u << stage)))
			{
				continue;
			}

			StagePicture const &own = stagePictures[stage];
			// a stage past the game's own (kGameStages) has no filter the game set: it reads a pass's picture, or none
			int const smooth = (own.on ? own.smooth : stage < kGameStages && CurrentRenderStates.FilteringMode[stage] == FILTERING_BILINEAR_ON) ? 1 : 0;
			int const clamped = (own.on ? own.clamped : RenderGL_StageIsClamped(stage)) ? 1 : 0;

			BindStageNow(stage, own.on ? own.picture : RenderGL_StagePictureName(stage),
				(own.on && own.heldDown) ? (own.smallerCopies ? heldDownSmallerCopiesSampler : heldDownSamplers[smooth]) :
				(!own.on && stageReadsSmallerCopies[stage]) ? smallerCopiesSamplers[smooth][clamped] : samplers[smooth][clamped]);
		}

		// the pictures' own file binds on the stage that is active, and means stage 0
		ActiveUnitNow(0);
	}

	// Points a layout's vertex array object at a buffer's corners, a stride apart, and binds it. False when the buffer can't be made on the card. withExtraStreams: the layout's
	// elements of the second and third stream read the buffers R_SetVertexStream set (a draw from a list does, and checks them: R_DrawIndexedPrimitive); without it they are left off
	// (a strip from the game's memory has no such buffers, and sends none).
	bool PointTheLayout(RendererThing &layout, RendererThing &buffer, uint32_t stride, bool withExtraStreams)
	{
		if (!MakeTheCardsCopy(buffer))
		{
			return false;
		}

		if (!layout.corners)
		{
			gl.GenVertexArrays(1, &layout.corners);

			if (!layout.corners)
			{
				return false;
			}
		}

		BindVertexArrayNow(layout.corners);

		// the second and third stream, as set now: which buffer, at what stride
		uint64_t extraSerial[3] = { 0, 0, 0 };
		uint32_t extraStride[3] = { 0, 0, 0 };
		uint32_t extraCopy[3] = { 0, 0, 0 };
		bool extrasAreTheSame = true;

		for (uint32_t stream = 1; stream <= 2; stream++)
		{
			if (withExtraStreams && setExtraStream[stream] && setExtraStream[stream]->_vertexBuffer.vertexBuffer)
			{
				extraSerial[stream] = setExtraStream[stream]->_vertexBuffer.vertexBuffer->serial;
				extraStride[stream] = setExtraStream[stream]->_stride;
				extraCopy[stream] = setExtraStream[stream]->_vertexBuffer.vertexBuffer->copy;
			}

			extrasAreTheSame = extrasAreTheSame && layout.readsExtraSerial[stream] == extraSerial[stream] && layout.readsExtraStride[stream] == extraStride[stream] &&
				layout.readsExtraCopy[stream] == extraCopy[stream];
		}

		if (layout.readsSerial == buffer.serial && layout.readsStride == stride && layout.readsCopy == buffer.copy && extrasAreTheSame)
		{
			return true;
		}

		// where the buffer's copy starts in the card's buffer now (THE COPIES ON THE CARD), the whole copy checked to lie inside it
		uint64_t firstPlace = 0;

		if (!PlaceOnTheCard(buffer, 0, buffer.bytes.size(), firstPlace))
		{
			return false;
		}

		gl.BindBuffer(GL_ARRAY_BUFFER, buffer.buffer);

		for (GLuint input = 0; input < kInputCount; input++)
		{
			gl.DisableVertexAttribArray(input);
		}

		// The first stream is the buffer the game set; the second and third (the surface pictures' normals and tangents) are the buffers R_SetVertexStream set, and an element of a
		// stream nothing is set for is left off (its input then reads OpenGL's own constant: 0, 0, 0, 1)
		for (size_t i = 0; i < layout.layout.size(); i++)
		{
			vertexElement const &element = layout.layout[i];
			int const input = InputFor(element.usage, element.usageIndex);
			GLint count = 0;
			GLenum kind = 0;
			GLboolean toOne = GL_FALSE;
			uint32_t bytes = 0;
			RendererThing *source = &buffer;
			uint32_t sourceStride = stride;
			uint64_t sourcePlace = firstPlace;

			if (element.stream > 2)
			{
				continue;
			}

			if (element.stream != 0)
			{
				if (!withExtraStreams || !setExtraStream[element.stream] || !setExtraStream[element.stream]->_vertexBuffer.vertexBuffer)
				{
					continue;
				}

				source = setExtraStream[element.stream]->_vertexBuffer.vertexBuffer;
				sourceStride = setExtraStream[element.stream]->_stride;

				if (!MakeTheCardsCopy(*source) || !PlaceOnTheCard(*source, 0, source->bytes.size(), sourcePlace))
				{
					// not pointed: no record of it below, so the next draw tries again
					extraSerial[element.stream] = 0;
					extraStride[element.stream] = 0;
					extraCopy[element.stream] = 0;
					continue;
				}
			}

			if (input < 0 || !HowToRead(element.type, count, kind, toOne, bytes) || (uint32_t)element.offset + bytes > sourceStride)
			{
				continue;
			}

			gl.BindBuffer(GL_ARRAY_BUFFER, source->buffer);
			gl.EnableVertexAttribArray((GLuint)input);
			gl.VertexAttribPointer((GLuint)input, count, kind, toOne, (GLsizei)sourceStride, reinterpret_cast<const void *>((uintptr_t)(sourcePlace + element.offset)));
		}

		layout.readsSerial = buffer.serial;
		layout.readsStride = stride;
		layout.readsCopy = buffer.copy;

		for (uint32_t stream = 1; stream <= 2; stream++)
		{
			layout.readsExtraSerial[stream] = extraSerial[stream];
			layout.readsExtraStride[stream] = extraStride[stream];
			layout.readsExtraCopy[stream] = extraCopy[stream];
		}
		return true;
	}

	// THE STREAMS FROM MEMORY (WriteIntoStream, render_gl_strips.h). What the game draws straight from its own memory (Direct3D's DrawPrimitiveUP)
	// is written into a store on the card made for it, in kCardCopies parts, one a frame in turn. A draw's corners are written after the frame's
	// last ones without a wait (GL_MAP_UNSYNCHRONIZED_BIT, as THE COPIES ON THE CARD are) and drawn from where they lie. A part is written so only
	// once the frame that last used it is finished (CopyIsFree, with the store's lastFrame); else, and when the part fills or a map fails, the rest
	// of the frame's are written with glBufferSubData, which waits. There are two:
	// - THE STRIPS' STREAM (R_DrawStripFromMemory): the tall font's letters, the film's picture, the screen passes' and the shadows' squares.
	//   Before 2026-12-15 each strip had a new store made with glBufferData, of the same size, in the same buffer: on Mesa's driver for Direct3D
	//   12 (the RTX) only the first of a string's tall-font letters was drawn.
	// - THE PRISMS' STREAM (RenderGL_DrawListFromMemory): the shadows' prisms (render_gl_shadows.cpp), some MB a frame with a few lights. Before
	//   2026-12-15 each piece of each light's prisms was locked into one buffer from its start, so from the third piece in a frame every piece
	//   waited for the card (THE COPIES ON THE CARD keeps 3 copies): a thrown flare, a light with shadows of its own, made the game crawl. A frame
	//   that fills its part makes the store twice as big for the frames after it, up to its most, so only that frame waits.
	struct StreamFromMemory
	{
		RendererThing store;
		RenderGLStripStream places;
		uint64_t partBytes;       // a part's bytes now
		uint64_t mostPartBytes;   // the most a part grows to (the strips' stream doesn't grow)
		bool filled;              // a frame filled its part: the store is made again, twice as big, at the next frame's first write

		// A stream starts with its first part's bytes and the most it grows to; nothing is filled yet
		StreamFromMemory(uint64_t part, uint64_t most) : partBytes(part), mostPartBytes(most), filled(false) {}
	};

	// The most bytes of one strip, and a strips' part holds two of the biggest
	const uint64_t kMostStripBytes = 1024 * 1024;
	const uint64_t kMostListBytes = kRenderListMostBytes;   // render_list_cap.h: the editor's callers cut their lists by this number
	StreamFromMemory strips(2 * kMostStripBytes, 2 * kMostStripBytes);   // a frame's strips (a tall-font letter is 4 corners of 32 bytes); the biggest one fits
	StreamFromMemory prisms(4 * kMostListBytes, 32 * kMostListBytes);    // a frame's prisms: 4 MB a part at first (about 350,000 corners), 32 MB at most

	// The two pictures every renderer has (renderer.h), made with the pictures' own calls: "missing", hot pink, for a picture that can't be
	// loaded, and "white", where nothing is textured. Made in the same order as Direct3D's, so every later picture gets the same id too.
	texID_t MakeOnePixel(const char *name, uint8_t red, uint8_t green, uint8_t blue)
	{
		Texture picture;
		uint8_t *bytes = 0;
		uint32_t pitch = 0;

		if (R_CreateTexture(1, 1, 32, TextureUsage_Normal, picture) && R_LockTexture(picture, &bytes, &pitch, TextureLock_Normal))
		{
			// Direct3D's byte order: blue, green, red, alpha
			bytes[0] = blue;
			bytes[1] = green;
			bytes[2] = red;
			bytes[3] = 255;
			R_UnlockTexture(picture);
			return Tex_AddTexture(name, picture.texture, 1, 1, 32, TextureUsage_Normal);
		}

		Con_PrintError(std::string("The OpenGL renderer couldn't make its ") + name + " picture");
		return Tex_AddTexture(name, NULL, 1, 1, 32, TextureUsage_Normal);
	}

	// Makes the two pictures every renderer has: "missing" and "white", in the order Direct3D makes them so every later picture has the same number
	void MakeTheTwoPictures()
	{
		MISSING_TEXTURE = MakeOnePixel("missing", 255, 0, 255);
		NO_TEXTURE = MakeOnePixel("white", 255, 255, 255);
	}

	// The card's settings at the start, and the record of them, as Direct3D's start sets both (avpx/renderer/direct3d9/d3_func.cpp): nothing mixed, pictures smooth
	// and clamped, depth written and tested (a polygon at the same depth is drawn), both sides of a polygon drawn, polygons filled
	void TheStartingSettings()
	{
		gl.Disable(GL_BLEND);
		gl.BlendFunc(GL_ONE, GL_ZERO);
		gl.Enable(GL_DEPTH_TEST);
		gl.DepthFunc(GL_LEQUAL);
		gl.DepthMask(GL_TRUE);
		gl.Disable(GL_CULL_FACE);
		gl.PolygonMode(GL_FRONT_AND_BACK, GL_FILL);

		CurrentRenderStates.TranslucencyMode = TRANSLUCENCY_OFF;

		for (uint32_t stage = 0; stage < kGameStages; stage++)
		{
			CurrentRenderStates.FilteringMode[stage] = FILTERING_BILINEAR_ON;
			CurrentRenderStates.TextureAddressMode[stage] = TEXTURE_CLAMP;
		}

		CurrentRenderStates.ZWriteEnable = ZWRITE_ENABLED;
		CurrentRenderStates.FogIsOn = 0;
		CurrentRenderStates.WireFrameModeIsOn = 0;

		// What a shader reads from an input the layout hasn't got: a colour of white, no glint, and (OpenGL's own) 0, 0, 0, 1 for the rest
		gl.VertexAttrib4f(1, 1.0f, 1.0f, 1.0f, 1.0f);
		gl.VertexAttrib4f(2, 0.0f, 0.0f, 0.0f, 0.0f);
	}

	// Depth is only cleared where it may be written, in OpenGL; Direct3D clears it either way. So writes go on for the clear, then back as the record says.
	void ClearWithDepthWritesOn(GLbitfield what)
	{
		gl.DepthMask(GL_TRUE);
		gl.Clear(what);
		gl.DepthMask(CurrentRenderStates.ZWriteEnable == ZWRITE_ENABLED ? GL_TRUE : GL_FALSE);
	}
}

// How many draws the OpenGL renderer has refused, for a number in them that was outside its buffer or something they needed that wasn't there
unsigned long RenderGL_RefusedDraws()
{
	unsigned long sum = 0;

	for (int kind = 0; kind < kRefusalKinds; kind++)
	{
		sum += refused[kind];
	}

	return sum;
}

// ---- THE SHADERS (renderer.h) ----

// Keeps the game's own place for shader text (see shaderTextSource)
void R_SetShaderTextSource(R_ShaderTextSource source)
{
	shaderTextSource = source;
}

// Makes a vertex shader from its GLSL file (the HLSL file's name with .glsl on the end); false, and the log says why, when the file is missing, not text, too long or does not compile
bool R_CreateVertexShader(const std::string &fileName, r_VertexShader &vertexShader, VertexDeclaration *)
{
	RendererThing *const thing = MakeThing();

	if (!thing)
	{
		return false;
	}

	if (!CompileTheShader(GL_VERTEX_SHADER, fileName, *thing))
	{
		delete thing;
		return false;
	}

	vertexShader.shader = thing;
	return true;
}

// Makes a pixel shader from its GLSL file, as for the vertex shader
bool R_CreatePixelShader(const std::string &fileName, r_PixelShader &pixelShader)
{
	RendererThing *const thing = MakeThing();

	if (!thing)
	{
		return false;
	}

	if (!CompileTheShader(GL_FRAGMENT_SHADER, fileName, *thing))
	{
		delete thing;
		return false;
	}

	pixelShader.shader = thing;
	return true;
}

// Makes a vertex shader the one the next draws use; false for one that was not made
bool R_SetVertexShader(r_VertexShader &vertexShader)
{
	if (!vertexShader.shader)
	{
		return false;
	}

	setVertexShader = vertexShader.shader;
	return true;
}

// Makes a pixel shader the one the next draws use; false for one that was not made
bool R_SetPixelShader(r_PixelShader &pixelShader)
{
	if (!pixelShader.shader)
	{
		return false;
	}

	setPixelShader = pixelShader.shader;
	return true;
}

// Takes the vertex shader off: nothing is set
bool R_UnsetVertexShader()
{
	setVertexShader = 0;
	return true;
}

// Takes the pixel shader off: nothing is set
bool R_UnsetPixelShader()
{
	setPixelShader = 0;
	return true;
}

// Lets a vertex shader go, with every program it was in
void R_ReleaseVertexShader(r_VertexShader &vertexShader)
{
	RendererThing *const thing = vertexShader.shader;

	if (!thing)
	{
		return;
	}

	ForgetProgramsWith(thing);

	if (setVertexShader == thing)
	{
		setVertexShader = 0;
	}

	if (thing->shader && CanCallOpenGL())
	{
		gl.DeleteShader(thing->shader);
	}

	delete thing;
	vertexShader.shader = 0;
}

// Lets a pixel shader go, with every program it was in
void R_ReleasePixelShader(r_PixelShader &pixelShader)
{
	RendererThing *const thing = pixelShader.shader;

	if (!thing)
	{
		return;
	}

	ForgetProgramsWith(thing);

	if (setPixelShader == thing)
	{
		setPixelShader = 0;
	}

	if (thing->shader && CanCallOpenGL())
	{
		gl.DeleteShader(thing->shader);
	}

	delete thing;
	pixelShader.shader = 0;
}

// Keeps a number the game sets for a vertex shader, to be sent at the next draw
bool R_SetVertexShaderConstant(r_VertexShader &vertexShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	return KeepTheConstant(vertexShader.shader, false, registerIndex, type, constantData);
}

// Keeps a number the game sets for a pixel shader, to be sent at the next draw
bool R_SetPixelShaderConstant(r_PixelShader &pixelShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	return KeepTheConstant(pixelShader.shader, true, registerIndex, type, constantData);
}

// ---- WHAT A PASS SETS ITSELF (render_gl_passes.h) ----

// Makes a stage read its picture through its smaller copies (true) or not (false), for the passes that want it
void RenderGL_SetStageReadsSmallerCopies(uint32_t stage, bool on)
{
	if (stage < kMostStages)
	{
		stageReadsSmallerCopies[stage] = on;
	}
}

// Sets vertex registers from first on; false, with nothing changed, for a count that is not one or registers past 256
bool RenderGL_SetVertexRegisters(uint32_t first, const float *values, uint32_t count)
{
	return KeepTheRegisters(false, first, values, count);
}

// Sets pixel registers from first on; false, with nothing changed, for a count that is not one or registers past 224
bool RenderGL_SetPixelRegisters(uint32_t first, const float *values, uint32_t count)
{
	return KeepTheRegisters(true, first, values, count);
}

// Puts a picture on a stage in place of the game's, smooth or not and clamped or repeated, until it is taken off. False for a stage past the 16.
bool RenderGL_SetStagePicture(uint32_t stage, unsigned int picture, bool smooth, bool clamped)
{
	if (stage >= kMostStages)
	{
		return false;
	}

	stagePictures[stage].on = true;
	stagePictures[stage].picture = picture;
	stagePictures[stage].smooth = smooth;
	stagePictures[stage].clamped = clamped;
	stagePictures[stage].heldDown = false;
	stagePictures[stage].smallerCopies = false;
	return true;
}

// The same, repeated across and held at its top and bottom edges (a picture round a globe)
bool RenderGL_SetStagePictureHeldDown(uint32_t stage, unsigned int picture, bool smooth)
{
	if (!RenderGL_SetStagePicture(stage, picture, smooth, false))
	{
		return false;
	}

	stagePictures[stage].heldDown = true;
	return true;
}

// The same, smooth and read through its smaller copies blended
bool RenderGL_SetStagePictureHeldDownWithCopies(uint32_t stage, unsigned int picture)
{
	if (!RenderGL_SetStagePictureHeldDown(stage, picture, true))
	{
		return false;
	}

	stagePictures[stage].smallerCopies = true;
	return true;
}

// Takes the pass's picture off a stage: the game's own picture is read again
void RenderGL_TakeStagePictureOff(uint32_t stage)
{
	if (stage < kMostStages)
	{
		stagePictures[stage].on = false;
	}
}

// Takes the pass's picture off every stage
void RenderGL_TakeEveryStagePictureOff()
{
	for (uint32_t stage = 0; stage < kMostStages; stage++)
	{
		stagePictures[stage].on = false;
	}
}

// ---- THE FRAME AND THE DRAWS (renderer.h) ----

// Says which size of surface is being drawn on, so that FromDirect3D can put each corner where Direct3D 9's pixel would be (the note at the top: HalfPixel).
// On a surface the screen's size the shift is half a pixel less two steps of the card's grid; on any other it is exactly half: see the comments inside.
// R_BeginScene says it for the window's own surface at the start of every frame. A picture of another size that something draws into (a framebuffer) has to
// say its own size when it becomes the surface drawn on, and the window's again when the window comes back, or its draws move by the wrong amount. A size under
// 1 in either way changes nothing.
void RenderGL_SetHalfPixelFor(int width, int height, int surfaceWidth, int surfaceHeight)
{
	if (width < 1 || height < 1)
	{
		return;
	}

	// the whole surface, when the viewport is a part of it (the level editor's box); else the viewport is the surface
	if (surfaceWidth < 1 || surfaceHeight < 1)
	{
		surfaceWidth = width;
		surfaceHeight = height;
	}

	// A HAIR LESS THAN HALF A PIXEL, two steps of the card's own grid less (GL_SUBPIXEL_BITS: the card places every corner on a grid of 1 over 2 to that
	// many to a pixel). Moved by exactly half, a rectangle whose edge lay on pixel centres in Direct3D 9 lies exactly on them here too, and then the card
	// may include or leave out the row or column on a bottom or right edge (both cards that were tried included it: the last row of the press-any-key
	// page, 0.51 of 255 off, 612 pixels lit) and could leave out the one on a top or left edge. A hair less puts an edge that was on the centres just
	// on the inside of its pixel at the top and left (that row is drawn, as Direct3D 9 draws it) and just on the outside at the bottom and right (that row
	// is not): Direct3D 9's own rule for a pixel on an edge, by no luck of rounding. It moves a corner by 2 steps of 256 in a pixel, which nothing shows.
	if (cardStepBits == 0 && CanCallOpenGL())
	{
		GLint asked = 8;

		gl.GetIntegerv(GL_SUBPIXEL_BITS, &asked);
		cardStepBits = (asked < 4 || asked > 16) ? 8 : asked;
	}

	GLint const stepBits = cardStepBits != 0 ? cardStepBits : 8;

	// EXACTLY HALF ON A SURFACE THAT IS NOT THE SCREEN'S SIZE (added 2026-12-15, found by measuring). The hair above is for what is drawn over the
	// screen: rectangles whose edges sit exactly on pixel centres, as the press-any-key page's do. A picture of another size, such as the sky picture
	// (4096 x 4096, sun_light.cpp), holds the level's own polygons seen from the sky, and their edges fall anywhere. There the hair moved a few edges by
	// a whole texel against Direct3D 9: on Colony's start, round the left wall panel, 176 of 268860 texels of it were one off, all on upright edges, and the
	// panel was drawn lighter than Direct3D 9 draws it (12 of 255 in each colour, 63% of its pixels more than 8 off). Moved by exactly half there,
	// the sky picture matched Direct3D 9 texel for texel and the panel pixel for pixel. Exactly half on the screen-sized pictures as well was measured
	// too, and it is wrong there: the top row of the frame and one sloped edge came out darker. So each kind of surface keeps the shift that matched.
	// When the window's size can't be read, the surface is taken as the screen's, as it was before.
	int screenWidth = 0;
	int screenHeight = 0;
	bool const screenSized = !PlatformGL_Size(&screenWidth, &screenHeight) || (width == screenWidth && height == screenHeight);
	float const shift = screenSized ? 0.5f - 2.0f / (float)(1 << stepBits) : 0.5f;   // in pixels
	float const across = 2.0f * shift / (float)width;           // and in the card's -1 to 1 across the surface
	float const down = -2.0f * shift / (float)height;

	// WHAT IS SEEN IN PERSPECTIVE gets exactly half on the screen-sized surface too (added 2026-12-19, measured): the hair above matched the HUD and the pages, whose edges sit on pixel centres, but it moves
	// every texel of a floor seen at a grazing angle, where a texel is many pixels long, by a tenth of a texel or more; in the level editor's Texture Map frame, against Direct3D 9's, 15,948 pixels
	// differed by more than 2 steps with the hair on the world and 12,921 with exactly half on everything. So the world has half, and what is on the screen as it is keeps the hair
	float const acrossWorld = 2.0f * 0.5f / (float)width;
	float const downWorld = -2.0f * 0.5f / (float)height;

	if (across != halfPixel[0] || down != halfPixel[1] || acrossWorld != halfPixel[2] || downWorld != halfPixel[3] || (float)surfaceWidth != surfaceSize[0] || (float)surfaceHeight != surfaceSize[1])
	{
		halfPixel[0] = across;
		halfPixel[1] = down;
		halfPixel[2] = acrossWorld;
		halfPixel[3] = downWorld;
		surfaceSize[0] = (float)surfaceWidth;
		surfaceSize[1] = (float)surfaceHeight;
		halfPixelVersion++;
	}
}

// The text every vertex shader starts with, for the files that make their own programs (render_gl_card.cpp), so there is one copy of it
const char *RenderGL_VertexHelpers()
{
	return kVertexHelpers;
}

// The text every pixel shader starts with, for the same files
const char *RenderGL_PixelHelpers()
{
	return kPixelHelpers;
}

// Gives the four half-pixel numbers for the surface drawn on now
void RenderGL_HalfPixel(float *fourNumbers)
{
	for (int i = 0; i < 4; i++)
	{
		fourNumbers[i] = halfPixel[i];
	}
}

// Gives the width and the height in pixels of the surface drawn on now
void RenderGL_SurfaceSize(float *twoNumbers)
{
	twoNumbers[0] = surfaceSize[0];
	twoNumbers[1] = surfaceSize[1];
}

// A frame starts: the picture and its depth cleared, black and as far as can be, over the whole window, as Direct3D's R_BeginScene
bool R_BeginScene()
{
	ProcessorStageClock clock(kProcessorBeginScene);   // the processor's clock of starting a frame, as Direct3D 9's R_BeginScene has it (added 2026-12-15 for the AvP port)

	if (!CanCallOpenGL())
	{
		return false;
	}

	int width = 0;
	int height = 0;

	if (PlatformGL_Size(&width, &height) && width > 0 && height > 0)
	{
		gl.Viewport(0, 0, width, height);
		RenderGL_SetHalfPixelFor(width, height);
	}

	gl.ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	gl.ClearDepth(1.0);
	ClearWithDepthWritesOn(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// no stage taken over by a pass (render_gl_passes.h) at a frame's start: a picture a pass let go of is never read again by its old name
	RenderGL_TakeEveryStagePictureOff();

	return true;
}

// OpenGL has no scene to close: the frame is shown by FlipBuffers
bool R_EndScene()
{
	return CanCallOpenGL();
}

// Clears the depth of the whole picture drawn into, writing depth for the clear and putting the record's setting back
void R_ClearZBuffer()
{
	if (CanCallOpenGL())
	{
		ClearWithDepthWritesOn(GL_DEPTH_BUFFER_BIT);
	}
}

// Keeps the field of view the game sets
void R_SetFov(uint32_t fov)
{
	d3d.fieldOfView = fov;
}

// The most triangles one draw takes. OpenGL sets no such limit; this is the count the game's other draws fall back on (d3_func.cpp), so the
// game's lists are drawn in the same parts as on a card of Direct3D 9's own time.
uint32_t R_MostTrianglesInOneDraw()
{
	return 65535;
}

// Triangles from the buffers set, as Direct3D's DrawIndexedPrimitive: numPrimitives triangles, their index numbers from startIndex on, each number
// counted from corner baseVertexIndex. minIndex and numVerts are Direct3D's hints of which corners are read; here every number is checked instead.
bool R_DrawIndexedPrimitive(uint32_t baseVertexIndex, uint32_t minIndex, uint32_t numVerts, uint32_t startIndex, uint32_t numPrimitives)
{
	(void)minIndex;
	(void)numVerts;

	if (numPrimitives == 0)
	{
		return false;
	}

	RendererThing *const corners = setCorners ? setCorners->_vertexBuffer.vertexBuffer : 0;
	RendererThing *const order = setOrder ? setOrder->_indexBuffer.indexBuffer : 0;
	uint32_t const stride = setCorners ? setCorners->_stride : 0;
	Program *const program = CanCallOpenGL() ? TheProgram() : 0;

	if (!corners || !order || !setLayout || stride == 0)
	{
		refused[kNoBuffers]++;
		return false;
	}

	if (!program)
	{
		refused[kNoShaderPair]++;
		return false;
	}

	// Every index number the draw reads is inside the index buffer, and names a corner inside the vertex buffer
	uint64_t const numbers = (uint64_t)numPrimitives * 3;
	uint64_t const numbersHeld = order->bytes.size() / 2;
	uint64_t const cornersHeld = corners->bytes.size() / stride;

	if ((uint64_t)startIndex + numbers > numbersHeld)
	{
		refused[kNumberOutside]++;
		return false;
	}

	const uint16_t *const read = reinterpret_cast<const uint16_t *>(order->bytes.data()) + startIndex;
	uint32_t highest = 0;

	for (uint64_t i = 0; i < numbers; i++)
	{
		if (read[i] > highest)
		{
			highest = read[i];
		}
	}

	if ((uint64_t)baseVertexIndex + highest >= cornersHeld)
	{
		refused[kNumberOutside]++;
		return false;
	}

	// The second and third stream, wherever an element of the layout reads one: the buffer holds every corner the draw reads, as the first does (else the card would read past its end)
	for (size_t i = 0; i < setLayout->layout.size(); i++)
	{
		uint32_t const stream = setLayout->layout[i].stream;

		if (stream < 1 || stream > 2 || !setExtraStream[stream] || !setExtraStream[stream]->_vertexBuffer.vertexBuffer)
		{
			continue;
		}

		uint32_t const extraStride = setExtraStream[stream]->_stride;

		if (extraStride == 0 || setExtraStream[stream]->_vertexBuffer.vertexBuffer->bytes.size() / extraStride <= (uint64_t)baseVertexIndex + highest)
		{
			refused[kNumberOutside]++;
			return false;
		}
	}

	if (!PointTheLayout(*setLayout, *corners, stride, true) || !MakeTheCardsCopy(*order))
	{
		refused[kNotOnTheCard]++;
		return false;
	}

	// where the index numbers this draw reads lie in the card's copy of them now (THE COPIES ON THE CARD), checked to lie inside it
	uint64_t orderPlace = 0;

	if (!PlaceOnTheCard(*order, (uint64_t)startIndex * 2, numbers * 2, orderPlace))
	{
		refused[kOutsideTheCopy]++;
		return false;
	}

	// the index buffer is part of the vertex array object bound now, and the object keeps it: it is bound again only when it isn't the one this object last had
	// (or when the renderer has forgotten what it bound since, WHAT IS BOUND NOW)
	if (setLayout->indicesBoundRound != bindRound || setLayout->indicesBound != order->buffer)
	{
		gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, order->buffer);
		setLayout->indicesBound = order->buffer;
		setLayout->indicesBoundRound = bindRound;
	}

	if (!SendWhatIsNew(*corners, (size_t)(((uint64_t)baseVertexIndex + highest + 1) * stride)) || !SendWhatIsNew(*order, (size_t)(((uint64_t)startIndex + numbers) * 2)))
	{
		refused[kOutsideTheCopy]++;
		return false;
	}

	// the second and third stream, up to the same corner
	for (uint32_t stream = 1; stream <= 2; stream++)
	{
		if (setExtraStream[stream] && setExtraStream[stream]->_vertexBuffer.vertexBuffer && setExtraStream[stream]->_vertexBuffer.vertexBuffer->buffer)
		{
			if (!SendWhatIsNew(*setExtraStream[stream]->_vertexBuffer.vertexBuffer, (size_t)(((uint64_t)baseVertexIndex + highest + 1) * setExtraStream[stream]->_stride)))
			{
				refused[kOutsideTheCopy]++;
				return false;
			}
		}
	}

	UseTheProgram(*program);

	gl.DrawElementsBaseVertex(GL_TRIANGLES, (GLsizei)numbers, GL_UNSIGNED_SHORT, reinterpret_cast<const void *>((uintptr_t)orderPlace), (GLint)baseVertexIndex);

	// the copies this frame's draws read (THE COPIES ON THE CARD): none of them is written without a wait until the card has finished this frame
	NoteReadNow(*corners);
	NoteReadNow(*order);

	for (uint32_t stream = 1; stream <= 2; stream++)
	{
		if (setExtraStream[stream] && setExtraStream[stream]->_vertexBuffer.vertexBuffer && setExtraStream[stream]->_vertexBuffer.vertexBuffer->buffer)
		{
			NoteReadNow(*setExtraStream[stream]->_vertexBuffer.vertexBuffer);
		}
	}

	FrameTiming_CountDraw();
	return true;
}

// Writes `bytes` bytes of the game's memory into stream s (THE STREAMS FROM MEMORY, above, and render_gl_strips.h), `stride` bytes a corner, and
// says where they went: place, a whole number of corners from the store's start. False, with the refusal counted, when the store can't be made
// or the bytes can't be put in it.
static bool WriteIntoStream(StreamFromMemory &s, const void *from, uint64_t bytes, uint32_t stride, uint64_t &place)
{
	// a frame filled its part: from the next frame on the store is twice as big. A new one: OpenGL keeps the old one until the card has finished
	// the frames that read it.
	if (s.store.buffer && s.filled && s.places.frame != frameNow && s.partBytes < s.mostPartBytes)
	{
		DeleteBuffersForgetting(1, &s.store.buffer);
		s.store.buffer = 0;
		s.partBytes = std::min(s.partBytes * 2, s.mostPartBytes);
	}

	// the store, made at the first write and checked to be made. When a bigger one can't be made, the one before's size is the most from then on.
	while (!s.store.buffer)
	{
		gl.GenBuffers(1, &s.store.buffer);

		if (!s.store.buffer)
		{
			refused[kNotOnTheCard]++;
			return false;
		}

		ReadOffTheErrors();   // so the check below is about this glBufferData only
		BindCopyWriteNow(s.store.buffer);
		gl.BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)(s.partBytes * kCardCopies), NULL, GL_STREAM_DRAW);

		if (gl.GetError() != GL_NO_ERROR)
		{
			ReadOffTheErrors();
			DeleteBuffersForgetting(1, &s.store.buffer);
			s.store.buffer = 0;

			uint64_t const before = s.store.cardBytes / kCardCopies;   // the size of the store before, 0 for none

			if (before == 0 || before >= s.partBytes)
			{
				refused[kNotOnTheCard]++;
				return false;
			}

			s.partBytes = before;
			s.mostPartBytes = s.partBytes;
			continue;
		}

		s.store.serial = nextSerial++;
		s.store.cardBytes = s.partBytes * kCardCopies;   // its store on the card, which PlaceOnTheCard checks the layout's place against

		for (uint32_t c = 0; c < kCardCopies; c++)
		{
			s.store.lastFrame[c] = 0;
		}

		s.places = RenderGLStripStream();
		s.filled = false;
	}

	// the frame's first write: its part is written without a wait only if the frame that last used it is finished
	uint32_t const part = RenderGLStrips_Part(frameNow, kCardCopies);

	if (s.places.frame != frameNow)
	{
		RenderGLStrips_StartFrame(s.places, frameNow, CopyIsFree(s.store, part));
	}

	// where it goes: inside this frame's part, a whole number of corners from the store's start (render_gl_strips.h). Back at the part's start,
	// the part was full.
	uint64_t const usedBefore = s.places.used;

	if (!RenderGLStrips_Place(s.places, frameNow, kCardCopies, s.partBytes, bytes, stride, place) || place + bytes > s.store.cardBytes)
	{
		refused[kOutsideTheCopy]++;
		return false;
	}

	if (usedBefore > 0 && place < (uint64_t)part * s.partBytes + usedBefore)
	{
		s.filled = true;
	}

	BindCopyWriteNow(s.store.buffer);

	bool sent = false;

	if (!s.places.waits)
	{
		void *const into = gl.MapBufferRange(GL_COPY_WRITE_BUFFER, (GLintptr)place, (GLsizeiptr)bytes, GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_RANGE_BIT);

		if (into)
		{
			memcpy(into, from, (size_t)bytes);
			sent = gl.UnmapBuffer(GL_COPY_WRITE_BUFFER) == GL_TRUE;
		}

		if (!sent)
		{
			// the error the map or the unmap left is read off (ReadOffTheErrors says why), and the rest of the frame's writes wait
			ReadOffTheErrors();
			s.places.waits = true;
		}
	}

	if (!sent)
	{
		gl.BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)place, (GLsizeiptr)bytes, from);
	}

	// the frame this part was last used in, so it is written without a wait again only once the card has finished that frame
	s.store.lastFrame[part] = frameNow;
	return true;
}

// A strip of triangles from the game's own memory, with the layout given: triangles + 2 corners, stride bytes apart (Direct3D's
// DrawPrimitiveUP with a strip). The tall font's letters, the film's picture and the screen passes' and shadows' squares are drawn so, each
// written into THE STRIPS' STREAM (THE STREAMS FROM MEMORY, above).
bool R_DrawStripFromMemory(VertexDeclaration &decl, const void *corners, uint32_t triangles, uint32_t stride)
{
	uint64_t const bytes = ((uint64_t)triangles + 2) * stride;
	Program *const program = CanCallOpenGL() ? TheProgram() : 0;

	if (!decl.declaration || !corners || triangles == 0 || stride == 0 || bytes > kMostStripBytes)
	{
		refused[kNoBuffers]++;
		return false;
	}

	if (!program)
	{
		refused[kNoShaderPair]++;
		return false;
	}

	uint64_t place = 0;

	if (!WriteIntoStream(strips, corners, bytes, stride, place))
	{
		return false;
	}

	if (!PointTheLayout(*decl.declaration, strips.store, stride, false))
	{
		refused[kNotOnTheCard]++;
		return false;
	}

	// not counted as a draw: Direct3D's DrawPrimitiveUP never was (FrameTiming_CountDraw counts the list draws), so the two counts stay the same
	UseTheProgram(*program);
	gl.DrawArrays(GL_TRIANGLE_STRIP, (GLint)(place / stride), (GLsizei)(triangles + 2));
	return true;
}

// A list of triangles from the game's own memory, with the layout given: count corners, a whole number of triangles, stride bytes apart
// (Direct3D's DrawPrimitiveUP with a list). The shadows' prisms are drawn so (render_gl_shadows.cpp), each piece written into THE PRISMS'
// STREAM (THE STREAMS FROM MEMORY, above). Added 2026-12-15 for the AvP port.
// The same for primitives of mode with cornersEach corners to each (3 triangles, 2 lines): one draw of the stream's piece
static bool DrawPrimitivesFromMemory(VertexDeclaration &decl, const void *corners, uint32_t count, uint32_t stride, GLenum mode, uint32_t cornersEach)
{
	uint64_t const bytes = (uint64_t)count * stride;
	Program *const program = CanCallOpenGL() ? TheProgram() : 0;

	// a list over the cap is not drawn, and the log says so ONCE: a silent refusal hid a whole run of the editor's triangles (review finding M1, 2026-12-20)
	if (bytes > kMostListBytes)
	{
		static bool saidSoOnce = false;

		if (!saidSoOnce)
		{
			saidSoOnce = true;
			LogString("The OpenGL renderer refused a list of " + std::to_string(bytes) + " bytes: a list may hold " + std::to_string(kMostListBytes) + " (render_list_cap.h), so it was not drawn. Said once; the run's end line counts every refusal.");
		}

		refused[kNoBuffers]++;
		return false;
	}

	if (!decl.declaration || !corners || count == 0 || count % cornersEach != 0 || stride == 0)
	{
		refused[kNoBuffers]++;
		return false;
	}

	if (!program)
	{
		refused[kNoShaderPair]++;
		return false;
	}

	uint64_t place = 0;

	if (!WriteIntoStream(prisms, corners, bytes, stride, place))
	{
		return false;
	}

	if (!PointTheLayout(*decl.declaration, prisms.store, stride, false))
	{
		refused[kNotOnTheCard]++;
		return false;
	}

	// not counted as a draw, as the strips aren't: Direct3D draws its prisms with DrawPrimitiveUP (d3d_render.cpp)
	drawingLines = (mode == GL_LINES);
	UseTheProgram(*program);
	drawingLines = false;
	gl.DrawArrays(mode, (GLint)(place / stride), (GLsizei)count);
	return true;
}

// Draws triangles whose corners are in memory (the shadows' prisms and the editor's flat triangles) through the prisms' stream
bool RenderGL_DrawListFromMemory(VertexDeclaration &decl, const void *corners, uint32_t count, uint32_t stride)
{
	return DrawPrimitivesFromMemory(decl, corners, count, stride, GL_TRIANGLES, 3);
}

// renderer.h's R_DrawLinesFromMemory: a list of lines, two corners each (Direct3D's DrawPrimitiveUP with D3DPT_LINELIST), for the level editor's world lines
bool R_DrawLinesFromMemory(VertexDeclaration &decl, const void *corners, uint32_t count, uint32_t stride)
{
	return DrawPrimitivesFromMemory(decl, corners, count, stride, GL_LINES, 2);
}

// renderer.h's R_DrawListFromMemory: the shadows' list draw, for the level editor's flat triangles as well
bool R_DrawListFromMemory(VertexDeclaration &decl, const void *corners, uint32_t count, uint32_t stride)
{
	return RenderGL_DrawListFromMemory(decl, corners, count, stride);
}

// ---- STARTING, EACH FRAME, STOPPING (renderer.h, platform.h) ----

// The start. The window and its OpenGL 3.3 core context are made already (platform_window_x11_game.cpp): this finds OpenGL's functions, gives the
// game the screen's size, sets the card as Direct3D's start does, and makes what every renderer makes (render_start.cpp), with its two pictures.
#ifdef _WIN32
void ChangeWindowsSize(uint32_t width, uint32_t height);   // win_proj.cpp
#endif

// The start: makes the OpenGL 3.3 core context, finds the functions, takes the screen's size from the window (or the settings, checked), sets the card as Direct3D's start does and makes the two stand-in pictures and what every renderer makes (render_start.cpp). False, and the console says why, when there is no context or a function is missing.
bool InitialiseDirect3D()
{
	Con_PrintMessage("Starting the OpenGL renderer (render_gl.cpp)");

	if (!PlatformGL_MakeContext())
	{
		Con_PrintError(std::string("The OpenGL renderer can't start: there is no OpenGL 3.3 core context. ") + PlatformGL_WhyNot());
		return false;
	}

	Con_PrintMessage(std::string("\t ") + PlatformGL_Describe());

	if (!LoadTheFunctions())
	{
		return false;
	}

	// The size the player chose ([VideoMode] in the config, a file anyone can edit), checked once here: a side under 320 or over 16384 pixels (0, a minus
	// number, or one that isn't a number) isn't a screen this start can use, and 800 x 600 is used instead, as with no setting at all
	int chosenWidth = 0, chosenHeight = 0;

	if (!ScreenSize_FromSettings(Config_GetInt("[VideoMode]", "Width", kScreenWidthByDefault), Config_GetInt("[VideoMode]", "Height", kScreenHeightByDefault), &chosenWidth, &chosenHeight))
	{
		LogErrorString("The OpenGL renderer can't use the screen size in the settings, so it uses 800 x 600");
	}

#ifdef _WIN32
	// On Windows the game's window is made before any renderer starts, at the size its window code gave it (a run that keeps its window off the screen makes it
	// as big as the screen). It is sized to the player's choice here, as Direct3D's start sizes it to its back buffer (avpx/renderer/direct3d9/d3_func.cpp), because OpenGL draws at the
	// window's own size, and so a picture or a film of it is that size too (added 2026-12-15 for the AvP port)
	ChangeWindowsSize((uint32_t)chosenWidth, (uint32_t)chosenHeight);
#endif

	// The size the window has; failing that, the size the player chose
	int width = 0;
	int height = 0;

	if (!PlatformGL_Size(&width, &height) || width <= 0 || height <= 0)
	{
		width = chosenWidth;
		height = chosenHeight;
	}

	ScreenDescriptorBlock.SDB_Width     = width;
	ScreenDescriptorBlock.SDB_Height    = height;
	ScreenDescriptorBlock.SDB_Size      = width * height;
	ScreenDescriptorBlock.SDB_CentreX   = width / 2;
	ScreenDescriptorBlock.SDB_CentreY   = height / 2;

	ScreenDescriptorBlock.SDB_ProjX     = width / 2;
	ScreenDescriptorBlock.SDB_ProjY     = height / 2;

	ScreenDescriptorBlock.SDB_ClipLeft  = 0;
	ScreenDescriptorBlock.SDB_ClipRight = width;
	ScreenDescriptorBlock.SDB_ClipUp    = 0;
	ScreenDescriptorBlock.SDB_ClipDown  = height;

	ScreenDescriptorBlock.SDB_SafeZoneWidthOffset  = 0;
	ScreenDescriptorBlock.SDB_SafeZoneHeightOffset = 0;

	// What Windows' start gives d3d before it makes the matrices (SetTransforms, the first thing the start-up below does): the field of view the
	// game starts with (75 degrees, as avpx/renderer/direct3d9/d3_func.cpp's kDefaultFOV) and the screen's shape. This card has shaders.
	d3d.fieldOfView = 75;
	d3d.aspectRatio = (float)width / (float)height;
	d3d.supportsShaders = true;
	d3d.supportsDynamicTextures = false;

	TheStartingSettings();
	MakeTheSamplers();

	// What every renderer makes at its start, in the order Windows makes it: the vertex declarations, the two pictures, the effects (a held
	// shader makes its effect kNullEffectID, and the game goes without it), the lists' buffers and the render lists
	if (!RenderStart_Make(MakeTheTwoPictures, false))
	{
		return false;
	}

	GLSurfacePictures_Start();   // the list of normals for the surface pictures, made after the main list as Windows' start makes it

	if (d3d.mainEffect == kNullEffectID)
	{
		Con_PrintError("The level's own shaders (shaders/glsl/vertex.vsh.glsl and pixel.psh.glsl) didn't load, so the level isn't drawn: the log says why");
	}

	// The window no longer shows its own colour each frame: this renderer shows its frames (FlipBuffers)
	PlatformGL_RendererSwaps(true);

	Con_PrintMessage("\t Resolution set: " + std::to_string(width) + " x " + std::to_string(height));
	return true;
}

// A frame is finished: it is shown, and its timing goes on
void FlipBuffers()
{
	// The picture asked for at a frame (-renderscreenat, -renderscreenevery), taken at the moment Direct3D's FlipBuffers takes it: the back buffer is the finished frame only until the buffers swap
	RenderSeam_ScreenBeforeItsShown();

	// The processor's clock of showing the frame (kProcessorPresent: waiting for the card to catch up, and for the screen), as Direct3D 9's clock
	// around its Present: here that is the wait for the oldest frame's fence below, and the swap. Added 2026-12-15 for the AvP port: until then
	// neither was in any clock on OpenGL, and their time showed only as the frame's time "in no clock". It ends before the frame is counted as shown,
	// as Direct3D 9's does.
	{
		ProcessorStageClock clock(kProcessorPresent);

		// THE COPIES ON THE CARD: a fence after the frame, so a copy its draws read is written without a wait only once the card has finished it. The
		// oldest fence is waited for before it is let go, so a frame whose fence is gone is always finished (the card is at most kCardCopies frames
		// behind). With no fence to be had, the frame is finished here and now (glFinish), and needs none. Once the copies are off (copiesOff: a wait
		// failed), no buffer moves on again, so nothing needs a frame finished: the fences left are let go without a wait and no new one is made.
		// (Modified 2026-12-15 for the AvP port: a failed wait here was followed by a glFinish, and the next frame waited its 5 seconds again.)
		if (CanCallOpenGL())
		{
			FrameFence &oldest = frameFences[frameNow % kCardCopies];

			if (oldest.fence)
			{
				if (!copiesOff)
				{
					WaitForTheCard(oldest.fence);
				}

				gl.DeleteSync(oldest.fence);
				oldest.fence = 0;
				oldest.frame = 0;
			}

			if (!copiesOff)
			{
				oldest.fence = gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
				oldest.frame = frameNow;

				if (!oldest.fence)
				{
					gl.Finish();
					oldest.frame = 0;
				}
			}
		}

		frameNow++;
		PlatformGL_SwapBuffers();
	}

	FrameTiming_FrameShown();
}

// The end. The pictures' records go, as on Windows, and what this renderer made on the card.
void ReleaseDirect3D()
{
	// the run's one count of what wasn't drawn, for whoever reads its log: 0 is what a run should say
	std::string why;

	for (int kind = 0; kind < kRefusalKinds; kind++)
	{
		why += std::string(kind ? ", " : "") + std::to_string(refused[kind]) + " " + kRefusalWords[kind];
	}

	LogString("The OpenGL renderer refused " + std::to_string(RenderGL_RefusedDraws()) + " draws in this run: " + why);

	RenderGL_ReleasePlainPicture();   // the level editor's plain picture, while the context is still there
	Tex_DeInit();
	FrameTiming_Release();   // the card's clock's places (CardClock_Release), as Direct3D 9's end gives back its queries (added 2026-12-15 for the AvP port)

	if (CanCallOpenGL())
	{
		// the sun's two pictures and its casters' buffer first, while their targets' numbers are still theirs: the next call gives every
		// target back, and a number given back can be another target's later (render_gl_sun_pictures.cpp)
		SunLight_Release();
		GLSurfacePictures_End();

		for (size_t i = 0; i < programs.size(); i++)
		{
			if (programs[i].program)
			{
				DeleteProgramForgetting(programs[i].program);
			}
		}

		for (int smooth = 0; smooth < 2; smooth++)
		{
			DeleteSamplersForgetting(2, samplers[smooth]);
		}

		DeleteSamplersForgetting(2, heldDownSamplers);
		DeleteSamplersForgetting(1, &heldDownSmallerCopiesSampler);
		DeleteSamplersForgetting(4, &smallerCopiesSamplers[0][0]);   // the four that read the smaller copies (they were never let go: four more at every start)

		if (strips.store.buffer)
		{
			DeleteBuffersForgetting(1, &strips.store.buffer);
		}

		if (prisms.store.buffer)
		{
			DeleteBuffersForgetting(1, &prisms.store.buffer);
		}

		for (uint32_t i = 0; i < kCardCopies; i++)
		{
			if (frameFences[i].fence)
			{
				gl.DeleteSync(frameFences[i].fence);
			}
		}

		RenderSeam_ForgetTheLightTotal();   // the light passes' total (render_gl_screen_passes.cpp)
		RenderSeam_ForgetThePassPictures();   // and a black hole's copy of the frame and its gas (the same file)
	}

	programs.clear();
	for (StreamFromMemory *s : { &strips, &prisms })
	{
		s->store.buffer = 0;
		s->store.cardBytes = 0;
		s->places = RenderGLStripStream();
		s->filled = false;
	}

	for (uint32_t i = 0; i < kCardCopies; i++)
	{
		frameFences[i] = FrameFence();
	}
	samplers[0][0] = samplers[0][1] = samplers[1][0] = samplers[1][1] = 0;
	heldDownSamplers[0] = heldDownSamplers[1] = 0;
	heldDownSmallerCopiesSampler = 0;
	smallerCopiesSamplers[0][0] = smallerCopiesSamplers[0][1] = smallerCopiesSamplers[1][0] = smallerCopiesSamplers[1][1] = 0;
}

// ---- STRAIGHT TO THE CARD (renderer.h's R_Straight* and R_SetPlainPicture) ----
// RenderList::DrawOpaqueAgain draws a list a second time with these, for the light passes and the level editor's tint and lines. Neither runs on
// OpenGL yet (the light passes are held), so these set nothing for now; each gets its body when its pass is drawn here and can be seen. What
// Direct3D 9 sets for each (avpx/renderer/direct3d9/d3_func.cpp) is said beside it. The picture on a stage (R_StraightSetPicture) is the pictures' own file's,
// render_gl_textures.cpp.

void R_StraightSetFiltering(uint32_t, enum FILTERING_MODE_ID)   // Direct3D: the stage's filter close up and far away, smooth or not
{
}

// Direct3D: no picture on the stage. Here the stage's record is all a draw binds, so the record is emptied, and the next R_SetTexture on the stage
// gives its picture again. An empty stage reads as black. (Given its body 2026-12-15 for the AvP port: the shoulder lamp empties stages 3 and 4.)
// A picture a pass set on the stage itself (RenderGL_SetStagePicture) is taken off as well, as Direct3D's SetTexture(stage, NULL) takes off any.
void R_StraightTakePictureOff(uint32_t stage)
{
	R_ForgetTexture(stage);
	RenderGL_TakeStagePictureOff(stage);
}

// THE LEVEL EDITOR'S TINT (added 2026-12-19 for the AvP port). Direct3D sets its texture factor (a colour and an alpha, 0xAARRGGBB) and draws the pass with the fixed pipeline; here the pass's
// pixel shader, tint.psh, reads the colour from its register c22 and a flag from c23 (two no other shader of the game reads, under 32 because the editor's bake compiles every pixel shader as ps_2_0; c200 is lightShapes.fxh's ViewOnPicture, which the light passes set once and read with several shaders). Filled, the untextured polygon is the
// tint times the corner's colour; not filled, the tint alone, as the lines have it.
void R_StraightSetTint(uint32_t colour)   // Direct3D: the texture factor, the colour of the editor's tint pass
{
	float const tint[4] = { (float)((colour >> 16) & 255u) / 255.0f, (float)((colour >> 8) & 255u) / 255.0f, (float)(colour & 255u) / 255.0f, (float)((colour >> 24) & 255u) / 255.0f };

	RenderGL_SetPixelRegisters(22, tint, 1);
}

void R_StraightTintLit(bool lit)   // the tint times the corner's colour, or the tint alone: the shader's flag, the fill left as it is
{
	float const flag[4] = { lit ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };

	RenderGL_SetPixelRegisters(23, flag, 1);
}

void R_StraightTintFilled(bool filled)   // Direct3D: filled, the picture times the corners' colour; or lines, the picture alone (and its fill mode: solid, or lines again)
{
	R_StraightTintLit(filled);
	R_StraightDrawLines(!filled);   // as Direct3D's body does: an untextured polygon of a lines pass is filled (No Textures), and back to lines after
}

void R_StraightDrawLines(bool lines)   // Direct3D: polygons as lines, or filled
{
	// Set at once, as Direct3D's fill mode is; the callers put it back themselves (RenderList.cpp), so the game's record of the fill (CurrentRenderStates.WireFrameModeIsOn) stays
	// what it was. Both sides of a polygon at once: the only way OpenGL 3.3 core gives (render_gl_states.cpp says the same).
	if (CanCallOpenGL())
	{
		gl.PolygonMode(GL_FRONT_AND_BACK, lines ? GL_LINE : GL_FILL);
	}
}

// (R_SetPlainPicture, the level editor's plain picture of one colour, is render_gl_textures.cpp's: it is a picture.)
