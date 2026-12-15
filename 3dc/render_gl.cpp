// render_gl.cpp: the renderer that draws with OpenGL 3.3 core, for avp_gl. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The game draws the same way whatever renderer it has (renderer.h): it fills buffers of corners and of index numbers, says how a
// corner is laid out (VertexDeclaration), picks a pair of shaders by name (an "effect", ShaderManager.h), sets their numbers (the matrix first), and
// asks for triangles. win32/d3_func.cpp answers all that with Direct3D 9. This file answers it with OpenGL 3.3 core, into the window platform_gl.h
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
#include "render_start.h"       // what every renderer makes at its start
#include "renderStates.h"       // RENDERSTATES: the record of the card's settings
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "ShaderManager.h"      // kNullEffectID
#include "TextureManager.h"
#include "vdb.h"                // ScreenDescriptorBlock: the screen's size, which the game reads
#include "ConfigFile.h"
#include "console.h"
#include "logstring.h"
#include "frame_timing.h"
#include "render_seam.h"         // RenderSeam_ScreenBeforeItsShown: the picture at a frame, taken before the frame is shown
#include "platform_gl.h"
#include "render_gl_textures.h"  // each stage's picture and wrap
#include "render_gl_passes.h"    // the registers and the stages a pass sets itself
#include "render_screen_passes.h" // the light total, given back at the end
#include "render_gl_surface.h"   // RenderGL_SetHalfPixelFor
#include "render_gl_surface_pictures.h"   // the list of normals the surface pictures read: made at the start, given back at the end
#include "render_tripwire.h"     // Headless

#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <fstream>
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

namespace
{
	struct GLFunctions
	{
#define AVP_GL_MEMBER(type, name) type name;
		AVP_GL_FUNCTIONS(AVP_GL_MEMBER)
#undef AVP_GL_MEMBER
	};

	GLFunctions gl;
	bool functionsFound = false;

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

		functionsFound = true;
		return true;
	}

	// The OpenGL calls work: the functions are found and the window's context is there
	bool CanCallOpenGL()
	{
		return functionsFound && PlatformGL_IsReady();
	}
}

// ---- WHAT THIS RENDERER MAKES FOR THE GAME ----
// render_null_handles.h names one kind of thing for all of them (RendererThing): a buffer, a layout, or a shader. Each uses its own part.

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

	// A LAYOUT (VertexDeclaration). Its elements, copied, because VertexDeclaration::Create forgets its own copy once this says yes. Its vertex
	// array object is made at its first draw (corners), and points at one buffer at one stride (readsSerial, readsStride) until a draw needs another.
	std::vector<vertexElement> layout;
	GLuint corners = 0;
	uint64_t readsSerial = 0;
	uint32_t readsStride = 0;
	// and the buffers it reads its second and third streams from (R_SetVertexStream), by serial and stride; index 0 is not used
	uint64_t readsExtraSerial[3] = { 0, 0, 0 };
	uint32_t readsExtraStride[3] = { 0, 0, 0 };

	// A SHADER. OpenGL's compiled shader, its file's name, and its numbers in the game's order (THE RULES FOR A GLSL FILE). changes counts every
	// number set, so a program knows when it has to send them again.
	GLuint shader = 0;
	std::string fileName;
	std::vector<Constant> constants;
	uint32_t changes = 0;
};

namespace
{
	uint64_t nextSerial = 1;

	// What the game has set to draw with
	VertexBuffer *setCorners = 0;
	VertexBuffer *setExtraStream[3] = { 0, 0, 0 };   // streams 1 and 2 (R_SetVertexStream); index 0 is not used
	IndexBuffer *setOrder = 0;
	RendererThing *setLayout = 0;
	RendererThing *setVertexShader = 0;
	RendererThing *setPixelShader = 0;

	// Draws refused, counted by why (RenderGL_RefusedDraws gives the sum; the log's last line from this renderer gives each)
	enum Refusal
	{
		kNoShaderPair,     // no pair of shaders set, or one that doesn't link
		kNoBuffers,        // no corners, index numbers or layout set
		kNumberOutside,    // an index number outside its buffer, or a corner outside its own
		kNotOnTheCard,     // the card couldn't make a buffer or a vertex array
		kRefusalKinds
	};

	const char *const kRefusalWords[kRefusalKinds] = { "no shader pair that links", "no buffers set", "a number outside its buffer", "not made on the card" };
	unsigned long refused[kRefusalKinds] = {};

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

	// OpenGL's copy of a buffer, made the first time a draw needs it, with all of its bytes still to be sent
	bool MakeTheCardsCopy(RendererThing &thing)
	{
		if (thing.buffer)
		{
			return true;
		}

		gl.GenBuffers(1, &thing.buffer);

		if (!thing.buffer)
		{
			return false;
		}

		// GL_COPY_WRITE_BUFFER is a place to bind a buffer that changes nothing else: an index buffer bound to GL_ELEMENT_ARRAY_BUFFER would
		// become part of whichever vertex array object is bound now
		gl.BindBuffer(GL_COPY_WRITE_BUFFER, thing.buffer);
		gl.BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)thing.bytes.size(), NULL, thing.use);
		thing.unsentFrom = 0;
		thing.unsentTo = thing.bytes.size();
		return true;
	}

	// Sends OpenGL what the game has written since it last had it, up to byte upTo: the part a draw is about to read
	void SendWhatIsNew(RendererThing &thing, size_t upTo)
	{
		if (thing.unsentFrom >= thing.unsentTo || thing.unsentFrom >= upTo)
		{
			return;
		}

		size_t const to = std::min(thing.unsentTo, std::min(upTo, thing.bytes.size()));

		gl.BindBuffer(GL_COPY_WRITE_BUFFER, thing.buffer);
		gl.BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)thing.unsentFrom, (GLsizeiptr)(to - thing.unsentFrom), thing.bytes.data() + thing.unsentFrom);
		thing.unsentFrom = to;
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

	void ForgetTheCardsCopy(RendererThing &thing)
	{
		if (thing.buffer && CanCallOpenGL())
		{
			gl.DeleteBuffers(1, &thing.buffer);
		}

		thing.buffer = 0;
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

	bool UnlockTheBytes(RendererThing *thing, bool &isLocked)
	{
		if (!isLocked || !thing)
		{
			return false;
		}

		NoteWritten(*thing, thing->lockedFrom, thing->lockedTo);
		isLocked = false;
		return true;
	}
}

// ---- THE BUFFERS (renderer.h) ----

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

bool R_UnlockVertexBuffer(class VertexBuffer &vertexBuffer)
{
	return UnlockTheBytes(vertexBuffer._vertexBuffer.vertexBuffer, vertexBuffer._isLocked);
}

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

bool R_UnlockIndexBuffer(class IndexBuffer &indexBuffer)
{
	return UnlockTheBytes(indexBuffer._indexBuffer.indexBuffer, indexBuffer._isLocked);
}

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

bool R_SetVertexDeclaration(class VertexDeclaration &declaration)
{
	if (!declaration.declaration)
	{
		return false;
	}

	setLayout = declaration.declaration;
	return true;
}

bool R_ReleaseVertexDeclaration(class VertexDeclaration &declaration)
{
	RendererThing *const thing = declaration.declaration;

	if (setLayout == thing)
	{
		setLayout = 0;
	}

	if (thing && thing->corners && CanCallOpenGL())
	{
		gl.DeleteVertexArrays(1, &thing->corners);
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
//   (win32/d3_func.cpp). A pixel with no alpha at all is not drawn. (Our reading of d3_func.cpp: ALPHAREF is given a float's bits, and Direct3D
//   reads its low 8 bits, which are 0, so the test is "more than 0".) The exceptions, each said in its own file: a pass Direct3D draws with
//   its alpha test turned off (the per-pixel light passes: pixel_lights.cpp, SetRectangleState) writes its colour as it is, since its alpha
//   can be 0 (lightOne.psh); and a shader whose alpha is always 1 (surface.psh) needs no test.

namespace
{
	const char *const kShaderFolder = "shaders/glsl/";
	const char *const kShaderEnding = ".glsl";
	const size_t kMostShaderFileBytes = 256 * 1024;   // the stock HLSL files are under 4 KB each
	const size_t kMostLogBytes = 16 * 1024;
	const int kMostIncludes = 4;   // the stock HLSL files take in one at most

	// The vertex shader's inputs, at the place OpenGL is told to put each
	const char *const kInputNames[] = { "Position", "Diffuse", "Specular", "Texture0", "Texture1", "Texture2", "Normal", "Tangent" };
	const GLuint kInputCount = sizeof kInputNames / sizeof kInputNames[0];
	const uint32_t kMostStages = 8;
	const uint32_t kMostVertexRegisters = 256;   // Direct3D 9's vs_3_0
	const uint32_t kMostPixelRegisters = 224;    // Direct3D 9's ps_3_0
	const uint32_t kMostIntRegisters = 16;       // Direct3D 9's vs_3_0 and ps_3_0 alike

	const char *const kVertexHelpers =
		"#version 330 core\n"
		"// Given by the game's loader (render_gl.cpp): a place with Direct3D's depth, 0 to w, with OpenGL's, -w to w, and moved by half a pixel\n"
		"// (HalfPixel, set by the loader for the surface being drawn on: Direct3D 9's pixel has its centre at its corner, OpenGL's at its middle)\n"
		"uniform vec2 HalfPixel;\n"
		"vec4 FromDirect3D(vec4 place)\n"
		"{\n"
		"\treturn vec4(place.x + HalfPixel.x * place.w, place.y + HalfPixel.y * place.w, 2.0 * place.z - place.w, place.w);\n"
		"}\n"
		"#line 1\n";

	const char *const kPixelHelpers =
		"#version 330 core\n"
		"// Given by the game's loader (render_gl.cpp): Direct3D's alpha test as the game sets it, a pixel with no alpha at all is not drawn\n"
		"vec4 AlphaTested(vec4 colour)\n"
		"{\n"
		"\tif (colour.a <= 0.0)\n"
		"\t{\n"
		"\t\tdiscard;\n"
		"\t}\n"
		"\treturn colour;\n"
		"}\n"
		"#line 1\n";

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
			std::string const path = kShaderFolder + glslName;
			std::ifstream file(path.c_str(), std::ifstream::in | std::ifstream::binary);

			if (!file.good())
			{
				why = "there is no file " + path;
				return false;
			}

			std::vector<char> bytes(kMostShaderFileBytes + 1);
			file.read(bytes.data(), (std::streamsize)bytes.size());
			size_t const got = (size_t)file.gcount();

			if (got > kMostShaderFileBytes)
			{
				why = path + " is bigger than a shader can be (" + std::to_string(kMostShaderFileBytes) + " bytes)";
				return false;
			}

			text.assign(bytes.data(), got);
		}

		if (text.find('\0') != std::string::npos)
		{
			why = glslName + " is not text";
			return false;
		}

		return true;
	}

	bool IsWordStart(char c)
	{
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
	}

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
			LogString("The OpenGL renderer has no " + fileName + " (held: its effect is left out): " + why);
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
	float pixelRegisters[kMostPixelRegisters][4] = {};
	uint32_t vertexRegistersVersion = 1;
	uint32_t pixelRegistersVersion = 1;

	// and the int registers a loop reads its count from (16 of each, 4 numbers each), counted in the same versions
	int vertexIntRegisters[kMostIntRegisters][4] = {};
	int pixelIntRegisters[kMostIntRegisters][4] = {};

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
		uint32_t halfPixelSent;            // the half pixel's version when it was last sent
	};

	std::vector<Program> programs;

	// THE HALF PIXEL of the surface being drawn on (see the note at the top): 1 over its width, minus 1 over its height. The version goes up each time the
	// numbers change, so a program sends them to the card only when it is behind. Before any surface is said, 0 and 0 move nothing.
	float halfPixel[2] = { 0.0f, 0.0f };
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
					gl.DeleteProgram(programs[i].program);
				}

				programs.erase(programs.begin() + (std::ptrdiff_t)i);
			}
		}
	}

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

				// each stage's picture: TexN reads stage N
				gl.UseProgram(made.program);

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

				gl.DeleteProgram(made.program);
				made.program = 0;
			}
		}

		programs.push_back(made);
		return programs.back().works ? &programs.back() : 0;
	}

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
	};

	StagePicture stagePictures[kMostStages] = {};

	// The four ways a picture is read: smooth or not, wrapped or clamped at its edges. Direct3D's renderer never uses the smaller copies (it sets
	// no MIPFILTER), so neither does this, except where a pass asks for them (RenderGL_SetStageReadsSmallerCopies: the relief's depth map).
	GLuint samplers[2][2] = { { 0, 0 }, { 0, 0 } };

	// The same, smooth, with the smaller copies blended as the picture has them (Direct3D's MIPFILTER_LINEAR). Only for a picture that has them all down
	// to one texel, as a relief map and the flat picture that stands in for one do: a card reads any other as no picture at all.
	GLuint smallerCopiesSamplers[2][2] = { { 0, 0 }, { 0, 0 } };
	bool stageReadsSmallerCopies[kMostStages] = {};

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
	}

	// Everything a draw needs from the program: the program itself, the numbers set since it last drew, and each stage's picture, read as the record says
	void UseTheProgram(Program &program)
	{
		gl.UseProgram(program.program);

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
				gl.Uniform2fv(program.halfPixelPlace, 1, halfPixel);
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
			int const smooth = (own.on ? own.smooth : CurrentRenderStates.FilteringMode[stage] == FILTERING_BILINEAR_ON) ? 1 : 0;
			int const clamped = (own.on ? own.clamped : RenderGL_StageIsClamped(stage)) ? 1 : 0;

			gl.ActiveTexture(GL_TEXTURE0 + stage);
			gl.BindTexture(GL_TEXTURE_2D, own.on ? own.picture : RenderGL_StagePictureName(stage));
			gl.BindSampler(stage, (!own.on && stageReadsSmallerCopies[stage]) ? smallerCopiesSamplers[smooth][clamped] : samplers[smooth][clamped]);
		}

		// the pictures' own file binds on the stage that is active, and means stage 0
		gl.ActiveTexture(GL_TEXTURE0);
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

		gl.BindVertexArray(layout.corners);

		// the second and third stream, as set now: which buffer, at what stride
		uint64_t extraSerial[3] = { 0, 0, 0 };
		uint32_t extraStride[3] = { 0, 0, 0 };
		bool extrasAreTheSame = true;

		for (uint32_t stream = 1; stream <= 2; stream++)
		{
			if (withExtraStreams && setExtraStream[stream] && setExtraStream[stream]->_vertexBuffer.vertexBuffer)
			{
				extraSerial[stream] = setExtraStream[stream]->_vertexBuffer.vertexBuffer->serial;
				extraStride[stream] = setExtraStream[stream]->_stride;
			}

			extrasAreTheSame = extrasAreTheSame && layout.readsExtraSerial[stream] == extraSerial[stream] && layout.readsExtraStride[stream] == extraStride[stream];
		}

		if (layout.readsSerial == buffer.serial && layout.readsStride == stride && extrasAreTheSame)
		{
			return true;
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

				if (!MakeTheCardsCopy(*source))
				{
					// not pointed: no record of it below, so the next draw tries again
					extraSerial[element.stream] = 0;
					extraStride[element.stream] = 0;
					continue;
				}
			}

			if (input < 0 || !HowToRead(element.type, count, kind, toOne, bytes) || (uint32_t)element.offset + bytes > sourceStride)
			{
				continue;
			}

			gl.BindBuffer(GL_ARRAY_BUFFER, source->buffer);
			gl.EnableVertexAttribArray((GLuint)input);
			gl.VertexAttribPointer((GLuint)input, count, kind, toOne, (GLsizei)sourceStride, reinterpret_cast<const void *>((uintptr_t)element.offset));
		}

		layout.readsSerial = buffer.serial;
		layout.readsStride = stride;

		for (uint32_t stream = 1; stream <= 2; stream++)
		{
			layout.readsExtraSerial[stream] = extraSerial[stream];
			layout.readsExtraStride[stream] = extraStride[stream];
		}
		return true;
	}

	// The smallest and largest side of a screen the start takes from the settings, in pixels: 320 the smallest a Hudson run asks for (size=320x240), 16384 the most a
	// picture side may be here (png_write.h's kPngWriteMostSide)
	const int kSmallestScreenSide = 320;
	const int kLargestScreenSide = 16384;

	// The buffer a strip from memory is sent in (R_DrawStripFromMemory): a new one each time, as OpenGL likes for bytes used once
	RendererThing stripBuffer;
	const uint64_t kMostStripBytes = 1024 * 1024;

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

	void MakeTheTwoPictures()
	{
		MISSING_TEXTURE = MakeOnePixel("missing", 255, 0, 255);
		NO_TEXTURE = MakeOnePixel("white", 255, 255, 255);
	}

	// The card's settings at the start, and the record of them, as Direct3D's start sets both (win32/d3_func.cpp): nothing mixed, pictures smooth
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

		for (uint32_t stage = 0; stage < kMostStages; stage++)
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

void R_SetShaderTextSource(R_ShaderTextSource source)
{
	shaderTextSource = source;
}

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

bool R_SetVertexShader(r_VertexShader &vertexShader)
{
	if (!vertexShader.shader)
	{
		return false;
	}

	setVertexShader = vertexShader.shader;
	return true;
}

bool R_SetPixelShader(r_PixelShader &pixelShader)
{
	if (!pixelShader.shader)
	{
		return false;
	}

	setPixelShader = pixelShader.shader;
	return true;
}

bool R_UnsetVertexShader()
{
	setVertexShader = 0;
	return true;
}

bool R_UnsetPixelShader()
{
	setPixelShader = 0;
	return true;
}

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

bool R_SetVertexShaderConstant(r_VertexShader &vertexShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	return KeepTheConstant(vertexShader.shader, false, registerIndex, type, constantData);
}

bool R_SetPixelShaderConstant(r_PixelShader &pixelShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	return KeepTheConstant(pixelShader.shader, true, registerIndex, type, constantData);
}

// ---- WHAT A PASS SETS ITSELF (render_gl_passes.h) ----

void RenderGL_SetStageReadsSmallerCopies(uint32_t stage, bool on)
{
	if (stage < kMostStages)
	{
		stageReadsSmallerCopies[stage] = on;
	}
}

bool RenderGL_SetVertexRegisters(uint32_t first, const float *values, uint32_t count)
{
	return KeepTheRegisters(false, first, values, count);
}

bool RenderGL_SetPixelRegisters(uint32_t first, const float *values, uint32_t count)
{
	return KeepTheRegisters(true, first, values, count);
}

bool RenderGL_SetVertexIntRegisters(uint32_t first, const int *values, uint32_t count)
{
	return KeepTheIntRegisters(false, first, values, count);
}

bool RenderGL_SetPixelIntRegisters(uint32_t first, const int *values, uint32_t count)
{
	return KeepTheIntRegisters(true, first, values, count);
}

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
	return true;
}

void RenderGL_TakeStagePictureOff(uint32_t stage)
{
	if (stage < kMostStages)
	{
		stagePictures[stage].on = false;
	}
}

void RenderGL_TakeEveryStagePictureOff()
{
	for (uint32_t stage = 0; stage < kMostStages; stage++)
	{
		stagePictures[stage].on = false;
	}
}

// ---- THE FRAME AND THE DRAWS (renderer.h) ----

// Says which size of surface is being drawn on, so that FromDirect3D can put each corner where Direct3D 9's pixel would be (the note at the top: HalfPixel).
// The shift is half a pixel less two steps of the card's grid: see the comment inside.
// R_BeginScene says it for the window's own surface at the start of every frame. A picture of another size that something draws into (a framebuffer) has to
// say its own size when it becomes the surface drawn on, and the window's again when the window comes back, or its draws move by the wrong amount. A size under
// 1 in either way changes nothing.
void RenderGL_SetHalfPixelFor(int width, int height)
{
	if (width < 1 || height < 1)
	{
		return;
	}

	// A HAIR LESS THAN HALF A PIXEL, two steps of the card's own grid less (GL_SUBPIXEL_BITS: the card places every corner on a grid of 1 over 2 to that
	// many to a pixel). Moved by exactly half, a rectangle whose edge lay on pixel centres in Direct3D 9 lies exactly on them here too, and then the card
	// may include or leave out the row or column on a bottom or right edge (both cards that were tried included it: the last row of the press-any-key
	// page, 0.51 of 255 off, 612 pixels lit) and could leave out the one on a top or left edge. A hair less puts an edge that was on the centres just
	// on the inside of its pixel at the top and left (that row is drawn, as Direct3D 9 draws it) and just on the outside at the bottom and right (that row
	// is not): Direct3D 9's own rule for a pixel on an edge, by no luck of rounding. It moves a corner by 2 steps of 256 in a pixel, which nothing shows.
	GLint stepBits = 8;

	if (CanCallOpenGL())
	{
		gl.GetIntegerv(GL_SUBPIXEL_BITS, &stepBits);
	}

	if (stepBits < 4 || stepBits > 16)
	{
		stepBits = 8;
	}

	float const shift = 0.5f - 2.0f / (float)(1 << stepBits);   // in pixels
	float const across = 2.0f * shift / (float)width;           // and in the card's -1 to 1 across the surface
	float const down = -2.0f * shift / (float)height;

	if (across != halfPixel[0] || down != halfPixel[1])
	{
		halfPixel[0] = across;
		halfPixel[1] = down;
		halfPixelVersion++;
	}
}

const char *RenderGL_VertexHelpers()
{
	return kVertexHelpers;
}

void RenderGL_HalfPixel(float *twoNumbers)
{
	twoNumbers[0] = halfPixel[0];
	twoNumbers[1] = halfPixel[1];
}

// A frame starts: the picture and its depth cleared, black and as far as can be, over the whole window, as Direct3D's R_BeginScene
bool R_BeginScene()
{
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

void R_ClearZBuffer()
{
	if (CanCallOpenGL())
	{
		ClearWithDepthWritesOn(GL_DEPTH_BUFFER_BIT);
	}
}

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

	// the index buffer is part of the vertex array object bound now
	gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, order->buffer);

	SendWhatIsNew(*corners, (size_t)(((uint64_t)baseVertexIndex + highest + 1) * stride));
	SendWhatIsNew(*order, (size_t)(((uint64_t)startIndex + numbers) * 2));

	// the second and third stream, up to the same corner
	for (uint32_t stream = 1; stream <= 2; stream++)
	{
		if (setExtraStream[stream] && setExtraStream[stream]->_vertexBuffer.vertexBuffer && setExtraStream[stream]->_vertexBuffer.vertexBuffer->buffer)
		{
			SendWhatIsNew(*setExtraStream[stream]->_vertexBuffer.vertexBuffer, (size_t)(((uint64_t)baseVertexIndex + highest + 1) * setExtraStream[stream]->_stride));
		}
	}

	UseTheProgram(*program);

	gl.DrawElementsBaseVertex(GL_TRIANGLES, (GLsizei)numbers, GL_UNSIGNED_SHORT, reinterpret_cast<const void *>((uintptr_t)startIndex * 2), (GLint)baseVertexIndex);
	FrameTiming_CountDraw();
	return true;
}

// A strip of triangles from the game's own memory, with the layout given: triangles + 2 corners, stride bytes apart (Direct3D's
// DrawPrimitiveUP with a strip). The tall font's letters and the film's picture are drawn so.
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

	if (!stripBuffer.buffer)
	{
		gl.GenBuffers(1, &stripBuffer.buffer);
		stripBuffer.serial = nextSerial++;
	}

	// The bytes are all sent now; a new store each time, so a draw still reading the last one isn't waited for
	gl.BindBuffer(GL_COPY_WRITE_BUFFER, stripBuffer.buffer);
	gl.BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)bytes, corners, GL_STREAM_DRAW);

	if (!PointTheLayout(*decl.declaration, stripBuffer, stride, false))
	{
		refused[kNotOnTheCard]++;
		return false;
	}

	// not counted as a draw: Direct3D's DrawPrimitiveUP never was (FrameTiming_CountDraw counts the list draws), so the two counts stay the same
	UseTheProgram(*program);
	gl.DrawArrays(GL_TRIANGLE_STRIP, 0, (GLsizei)(triangles + 2));
	return true;
}

// ---- STARTING, EACH FRAME, STOPPING (renderer.h, platform.h) ----

// The start. The window and its OpenGL 3.3 core context are made already (platform_window_x11_game.cpp): this finds OpenGL's functions, gives the
// game the screen's size, sets the card as Direct3D's start does, and makes what every renderer makes (render_start.cpp), with its two pictures.
#ifdef _WIN32
void ChangeWindowsSize(uint32_t width, uint32_t height);   // win_proj.cpp
#endif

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
	int chosenWidth = Config_GetInt("[VideoMode]", "Width", 800);
	int chosenHeight = Config_GetInt("[VideoMode]", "Height", 600);

	if (chosenWidth < kSmallestScreenSide || chosenWidth > kLargestScreenSide || chosenHeight < kSmallestScreenSide || chosenHeight > kLargestScreenSide)
	{
		LogErrorString("The OpenGL renderer can't use the screen size in the settings, so it uses 800 x 600");
		chosenWidth = 800;
		chosenHeight = 600;
	}

#ifdef _WIN32
	// On Windows the game's window is made before any renderer starts, at the size its window code gave it (a run that keeps its window off the screen makes it
	// as big as the screen). It is sized to the player's choice here, as Direct3D's start sizes it to its back buffer (win32/d3_func.cpp), because OpenGL draws at the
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
	// game starts with (75 degrees, as win32/d3_func.cpp's kDefaultFOV) and the screen's shape. This card has shaders.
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
	PlatformGL_SwapBuffers();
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

	Tex_DeInit();

	if (CanCallOpenGL())
	{
		GLSurfacePictures_End();

		for (size_t i = 0; i < programs.size(); i++)
		{
			if (programs[i].program)
			{
				gl.DeleteProgram(programs[i].program);
			}
		}

		for (int smooth = 0; smooth < 2; smooth++)
		{
			gl.DeleteSamplers(2, samplers[smooth]);
		}

		if (stripBuffer.buffer)
		{
			gl.DeleteBuffers(1, &stripBuffer.buffer);
		}

		RenderSeam_ForgetTheLightTotal();   // the light passes' total (render_gl_screen_passes.cpp)
	}

	programs.clear();
	stripBuffer.buffer = 0;
	samplers[0][0] = samplers[0][1] = samplers[1][0] = samplers[1][1] = 0;
}

// ---- STRAIGHT TO THE CARD (renderer.h's R_Straight* and R_SetPlainPicture) ----
// RenderList::DrawOpaqueAgain draws a list a second time with these, for the light passes and the level editor's tint and lines. Neither runs on
// OpenGL yet (the light passes are held), so these set nothing for now; each gets its body when its pass is drawn here and can be seen. What
// Direct3D 9 sets for each (win32/d3_func.cpp) is said beside it. The picture on a stage (R_StraightSetPicture) is the pictures' own file's,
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

void R_StraightSetTint(uint32_t)   // Direct3D: the texture factor, the colour of the editor's tint pass
{
}

void R_StraightTintFilled(bool)   // Direct3D: filled, the picture times the corners' colour; or lines, the picture alone
{
}

void R_StraightDrawLines(bool)   // Direct3D: polygons as lines, or filled
{
}

// The level editor's plain picture of one colour. None is made yet, so nothing is set and the answer is no, as renderer.h says for a card that
// won't make it.
bool R_SetPlainPicture(uint32_t)
{
	return false;
}
