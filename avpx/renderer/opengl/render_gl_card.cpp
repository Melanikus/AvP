// render_gl_card.cpp: see render_gl_card.h. Written 2026-12-15 for the AvP port.

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // windows.h (which 3dc.h brings in) would make min and max macros
#endif
#endif
#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "3dc.h"
#include "logstring.h"
#include "platform_gl.h"
#include "render_gl_surface.h"   // RenderGL_VertexHelpers, RenderGL_HalfPixel
#include "render_gl_textures.h"
#include "render_gl_card.h"
#include "render_gl_binds_watch.h"   // the renderer remembers what it has bound: a call of this file that binds says so

#include <stdio.h>
#include <string.h>

#include <map>
#include <new>
#include <string>
#include <vector>

// ---- THE OPENGL FUNCTIONS this file calls, found by name once through the window (PlatformGL_ProcAddress) ----

#define AVP_CARD_FUNCTIONS(X) \
	X(PFNGLDRAWARRAYSPROC, DrawArrays) \
	X(PFNGLDRAWELEMENTSPROC, DrawElements) \
	X(PFNGLGENBUFFERSPROC, GenBuffers) \
	X(PFNGLDELETEBUFFERSPROC, DeleteBuffers) \
	X(PFNGLBINDBUFFERPROC, BindBuffer) \
	X(PFNGLBUFFERDATAPROC, BufferData) \
	X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) \
	X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) \
	X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) \
	X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) \
	X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) \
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
	X(PFNGLUNIFORM1FPROC, Uniform1f) \
	X(PFNGLUNIFORM2FVPROC, Uniform2fv) \
	X(PFNGLUNIFORM1FVPROC, Uniform1fv) \
	X(PFNGLUNIFORM4FVPROC, Uniform4fv) \
	X(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv) \
	X(PFNGLACTIVETEXTUREPROC, ActiveTexture) \
	X(PFNGLBINDTEXTUREPROC, BindTexture) \
	X(PFNGLGENSAMPLERSPROC, GenSamplers) \
	X(PFNGLBINDSAMPLERPROC, BindSampler) \
	X(PFNGLSAMPLERPARAMETERIPROC, SamplerParameteri) \
	X(PFNGLGENTEXTURESPROC, GenTextures) \
	X(PFNGLDELETETEXTURESPROC, DeleteTextures) \
	X(PFNGLTEXIMAGE3DPROC, TexImage3D) \
	X(PFNGLTEXPARAMETERIPROC, TexParameteri) \
	X(PFNGLCOLORMASKPROC, ColorMask) \
	X(PFNGLGETBOOLEANVPROC, GetBooleanv)

// What this file keeps for itself: the OpenGL functions it calls, and the reading of the GLSL files
namespace
{
	// The OpenGL functions this file calls, one place each, found by name through the window
	struct Functions
	{
#define AVP_CARD_MEMBER(type, name) type name;
		AVP_CARD_FUNCTIONS(AVP_CARD_MEMBER)
#undef AVP_CARD_MEMBER
	};

	// The functions, filled in by FindTheFunctions
	Functions gl;
	// Whether the functions were looked for (once a run)
	bool functionsTried = false;
	// Whether every one of them was found
	bool functionsFound = false;

	// The context's functions, by name. False, once and for good, if any is not there: no drawing here then.
	bool FindTheFunctions()
	{
		if (functionsTried)
		{
			return functionsFound;
		}

		functionsTried = true;
		bool all = true;

#define AVP_CARD_FIND(type, name) \
		gl.name = reinterpret_cast<type>(PlatformGL_ProcAddress("gl" #name)); \
		all = all && gl.name != 0;
		AVP_CARD_FUNCTIONS(AVP_CARD_FIND)
#undef AVP_CARD_FIND

		if (all)
		{
			// every call that binds or lets go of what the renderer may have bound (render_gl_binds.h)
			RENDERGL_WATCH_BINDS(gl, BindBuffer)
			RENDERGL_WATCH_BINDS(gl, BindVertexArray)
			RENDERGL_WATCH_BINDS(gl, UseProgram)
			RENDERGL_WATCH_BINDS(gl, ActiveTexture)
			RENDERGL_WATCH_BINDS(gl, BindTexture)
			RENDERGL_WATCH_BINDS(gl, BindSampler)
			RENDERGL_WATCH_BINDS(gl, DeleteBuffers)
			RENDERGL_WATCH_BINDS(gl, DeleteVertexArrays)
			RENDERGL_WATCH_BINDS(gl, DeleteProgram)
			RENDERGL_WATCH_BINDS(gl, DeleteTextures)
		}

		functionsFound = all;

		if (!all)
		{
			LogString("OpenGL card drawing (render_gl_card.cpp): some OpenGL function was not found, so AvPx's rain, waterfalls and water are not drawn");
		}

		return all;
	}

	// The helpers the game's own GLSL files get (render_gl.cpp), so a file of ours reads the same: the vertex shader's are the loader's own text, taken from it (RenderGL_VertexHelpers:
	// the version line, HalfPixel and FromDirect3D, which puts a corner half a pixel where Direct3D 9 would), so there is one copy of it
	const char *const kPixelHelpers =
		"#version 330 core\n"
		"vec4 AlphaTested(vec4 colour)\n"
		"{\n"
		"\tif (colour.a <= 0.0)\n"
		"\t{\n"
		"\t\tdiscard;\n"
		"\t}\n"
		"\treturn colour;\n"
		"}\n"
		"#line 1\n";

	// A plain name from the game's own words, so it cannot name a file outside the folder
	bool IsAPlainName(const char *name)
	{
		if (!name || !name[0] || strlen(name) > 48 || strstr(name, "..") != 0)
		{
			return false;
		}

		for (size_t i = 0; name[i]; i++)
		{
			char const c = name[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.'))
			{
				return false;
			}
		}

		return true;
	}

	// Reads one GLSL file through the game's file calls into text; false, with the reason in why, when it is missing, not text, or bigger than kMostGlslBytes. Defined below, after the pieces it uses.
	bool ReadGlslFile(const std::string &path, std::string &text, std::string &why);

	// Where an included name lives: a name ending .fxh is one of the loader's shared files (the HLSL's .fxh as the loader has it: shaders/glsl/<name>.glsl, which the light passes
	// take in too), any other is ours, in shaders/glsl/avpx/
	std::string IncludePath(const std::string &name)
	{
		size_t const n = name.size();

		if (n > 4 && name.compare(n - 4, 4, ".fxh") == 0)
		{
			return "shaders/glsl/" + name + ".glsl";
		}

		return "shaders/glsl/avpx/" + name;
	}

	// Whether any LINE of the text starts with #include (the word in a comment is not one)
	bool HasAnIncludeLine(const std::string &text)
	{
		size_t at = 0;

		while (at < text.size())
		{
			size_t const end = text.find('\n', at) == std::string::npos ? text.size() : text.find('\n', at);
			size_t const first = text.find_first_not_of(" \t", at);

			if (first != std::string::npos && first < end && text.compare(first, 8, "#include") == 0)
			{
				return true;
			}

			at = end + 1;
		}

		return false;
	}

	// One line of a GLSL file that says #include "name" is replaced by the text of its file (IncludePath), which may not include another (so a file cannot loop). The line
	// numbers of what follows move by what is put in, so an error's line is the included file's own only in a file that has no include.
	bool WithIncludes(const std::string &path, std::string &text, std::string &why)
	{
		if (!ReadGlslFile(path, text, why))
		{
			return false;
		}

		std::string out;
		size_t at = 0;

		while (at < text.size())
		{
			size_t const end = text.find('\n', at) == std::string::npos ? text.size() : text.find('\n', at);
			std::string const line = text.substr(at, end - at);
			size_t const word = line.find("#include \"");

			if (word != std::string::npos && line.find_first_not_of(" \t") == word)
			{
				size_t const nameEnd = line.find('"', word + 10);

				if (nameEnd == std::string::npos)
				{
					why = path + " has an #include line with no closing quote";
					return false;
				}

				std::string const name = line.substr(word + 10, nameEnd - word - 10);
				std::string included;

				if (!IsAPlainName(name.c_str()) || !ReadGlslFile(IncludePath(name), included, why))
				{
					why = why.empty() ? path + " includes a name that is not a plain one: " + name : why;
					return false;
				}

				if (HasAnIncludeLine(included))
				{
					why = IncludePath(name) + " has an #include of its own, which is not taken";
					return false;
				}

				out += included;
				out += "\n";
			}
			else
			{
				out += line;
				out += "\n";
			}

			at = end + 1;
		}

		text = out;
		return text.size() <= RenderGLCard::kMostGlslBytes * 2;
	}

	// A GLSL file's text: read through the game's file call, text only, no bigger than the bound. False, with why, when it is not there or not right.
	bool ReadGlslFile(const std::string &path, std::string &text, std::string &why)
	{
		FILE *const file = avp_fopen(path.c_str(), "rb");

		if (!file)
		{
			why = "there is no file " + path;
			return false;
		}

		text.assign(RenderGLCard::kMostGlslBytes + 1, '\0');
		text.resize(fread(&text[0], 1, text.size(), file));
		fclose(file);

		if (text.size() > RenderGLCard::kMostGlslBytes)
		{
			why = path + " is bigger than " + std::to_string(RenderGLCard::kMostGlslBytes) + " bytes";
			return false;
		}

		for (size_t i = 0; i < text.size(); i++)
		{
			unsigned char const c = (unsigned char)text[i];

			if (c == 0 || (c < 32 && c != '\t' && c != '\n' && c != '\r') || c > 126)
			{
				why = path + " is not plain text";
				return false;
			}
		}

		return true;
	}

	// One shader compiled. 0, with why, when it does not.
	GLuint Compile(GLenum kind, const char *helpers, const std::string &text, const std::string &name, std::string &why)
	{
		GLuint const shader = gl.CreateShader(kind);

		if (!shader)
		{
			why = "OpenGL would not make a shader for " + name;
			return 0;
		}

		const char *const parts[2] = { helpers, text.c_str() };

		gl.ShaderSource(shader, 2, parts, 0);
		gl.CompileShader(shader);

		GLint compiled = 0;

		gl.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);

		if (!compiled)
		{
			char log[4096] = { 0 };
			GLsizei length = 0;

			gl.GetShaderInfoLog(shader, (GLsizei)(sizeof log - 1), &length, log);
			why = name + " did not compile: " + log;
			gl.DeleteShader(shader);
			return 0;
		}

		return shader;
	}
}

// The card layer's own calls, the ones render_gl_card.h lists
namespace RenderGLCard
{
	// True when a window with a context is there and every function was found
	bool Ready()
	{
		return PlatformGL_IsReady() && FindTheFunctions();
	}

	// ---- THE PROGRAM ----

	// The names of the program's numbers that were asked for, each with its place in the program (-1 for none), so each is asked of the card once
	struct Program::Names
	{
		std::map<std::string, int> where;   // each name asked for: its place in the program, -1 for none
	};

	// A program starts as not made and not tried
	Program::Program() : program(0), tried(false), names(0)
	{
	}

	// Lets the list of names go (the card's program is let go by Release, which whoever holds the Program calls)
	Program::~Program()
	{
		delete names;
	}

	// Lets the card's program go and forgets the names, so Make may be tried again
	void Program::Release()
	{
		if (program && Ready())
		{
			gl.DeleteProgram(program);
		}

		program = 0;
		tried = false;

		if (names)
		{
			names->where.clear();
		}
	}

	// Makes the program from the two GLSL files (and what they include): reads and checks them, adds the loader's helpers, compiles, links, and binds the inputs in the order given. Tried once until Release; a file that is missing or wrong, or a program that will not link, is written to the log once and the program stays not made.
	bool Program::Make(const char *vertexName, const char *pixelName, const Input *inputs, int inputCount)
	{
		if (program)
		{
			return true;
		}

		if (tried || !Ready())
		{
			return false;
		}

		tried = true;

		if (!IsAPlainName(vertexName) || !IsAPlainName(pixelName) || inputCount < 1 || inputCount > 8 || !inputs)
		{
			LogString("OpenGL card drawing: a program was asked for with names or inputs that are not right, so it is not made");
			return false;
		}

		std::string vertexText, pixelText, why;
		std::string const vertexPath = std::string("shaders/glsl/avpx/") + vertexName + ".vsh.glsl";
		std::string const pixelPath = std::string("shaders/glsl/") + pixelName + ".psh.glsl";

		if (!WithIncludes(vertexPath, vertexText, why) || !WithIncludes(pixelPath, pixelText, why))
		{
			LogString("OpenGL card drawing: " + why + ", so the effect that needs it is not drawn");
			return false;
		}

		GLuint const vertex = Compile(GL_VERTEX_SHADER, RenderGL_VertexHelpers(), vertexText, vertexPath, why);
		GLuint const pixel = vertex ? Compile(GL_FRAGMENT_SHADER, kPixelHelpers, pixelText, pixelPath, why) : 0;

		if (!vertex || !pixel)
		{
			LogString("OpenGL card drawing: " + why);

			if (vertex)
			{
				gl.DeleteShader(vertex);
			}

			return false;
		}

		GLuint const made = gl.CreateProgram();

		if (!made)
		{
			gl.DeleteShader(vertex);
			gl.DeleteShader(pixel);
			LogString("OpenGL card drawing: OpenGL would not make a program for " + vertexPath);
			return false;
		}

		gl.AttachShader(made, vertex);
		gl.AttachShader(made, pixel);

		for (int i = 0; i < inputCount; i++)
		{
			gl.BindAttribLocation(made, (GLuint)i, inputs[i].name);
		}

		gl.BindFragDataLocation(made, 0, "Color");
		gl.LinkProgram(made);

		GLint linked = 0;

		gl.GetProgramiv(made, GL_LINK_STATUS, &linked);
		gl.DeleteShader(vertex);
		gl.DeleteShader(pixel);

		if (!linked)
		{
			char log[4096] = { 0 };
			GLsizei length = 0;

			gl.GetProgramInfoLog(made, (GLsizei)(sizeof log - 1), &length, log);
			LogString(std::string("OpenGL card drawing: ") + vertexPath + " and " + pixelPath + " did not link: " + log);
			gl.DeleteProgram(made);
			return false;
		}

		program = made;

		if (!names)
		{
			names = new (std::nothrow) Names;
		}

		if (!names)
		{
			Release();
			return false;
		}

		names->where.clear();
		return true;
	}

	// Makes it the program drawn with, sends the half-pixel shift for the surface drawn on now, and puts each picture's place (Tex0 to Tex7) on its unit. False when it is not made.
	bool Program::Use()
	{
		if (!program || !Ready())
		{
			return false;
		}

		gl.UseProgram(program);

		// the shift the loader keeps for the surface drawn on now, as every program of the loader is given it
		int const half = Place("HalfPixel");

		if (half >= 0)
		{
			float shift[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

			RenderGL_HalfPixel(shift);
			gl.Uniform4fv(half, 1, shift);
		}

		// each picture's place: TexN reads unit N (the loader's rule: render_gl.cpp, THE RULES FOR A GLSL FILE). A name the shader does not have is quietly left out
		static const char *const kTexNames[8] = { "Tex0", "Tex1", "Tex2", "Tex3", "Tex4", "Tex5", "Tex6", "Tex7" };

		for (int unit = 0; unit < 8; unit++)
		{
			int const tex = Place(kTexNames[unit]);

			if (tex >= 0)
			{
				gl.Uniform1i(tex, unit);
			}
		}

		return true;
	}

	// The place of a name in the program, asked of the card the first time and kept; -1 for a name the program does not have
	int Program::Place(const char *name)
	{
		if (!program || !names)
		{
			return -1;
		}

		std::map<std::string, int>::const_iterator found = names->where.find(name);

		if (found != names->where.end())
		{
			return found->second;
		}

		int const at = (int)gl.GetUniformLocation(program, name);

		names->where[name] = at;
		return at;
	}

	// Sends one whole number to the name's place; a name the shader does not have is left out
	void Program::SetInt(const char *name, int value)
	{
		int const at = Place(name);

		if (at >= 0)
		{
			gl.Uniform1i(at, value);
		}
	}

	// Sends count (1 to 512) vectors of four floats to the name's place; a name the shader does not have, no numbers or a bad count are left out
	void Program::SetFloat4s(const char *name, const float *values, int count)
	{
		int const at = Place(name);

		if (at >= 0 && values && count > 0 && count <= 512)
		{
			gl.Uniform4fv(at, count, values);
		}
	}

	// ---- THE CORNERS ----

	// Corners start as not made
	Corners::Corners() : buffer(0), array(0), cornerCount(0)
	{
	}

	// Lets the corners go
	Corners::~Corners()
	{
		Release();
	}

	// Lets the buffer and the vertex array object go, so Make may be called again
	void Corners::Release()
	{
		if ((buffer || array) && Ready())
		{
			if (array)
			{
				GLuint const a = array;

				gl.DeleteVertexArrays(1, &a);
			}

			if (buffer)
			{
				GLuint const b = buffer;

				gl.DeleteBuffers(1, &b);
			}
		}

		buffer = 0;
		array = 0;
		cornerCount = 0;
	}

	// Makes the buffer from the bytes in memory and the array that reads them, with one input after another (floats 1 to 4, inside the stride). False for no bytes, too many, a stride or inputs that do not fit, or when OpenGL would not make them; what was made before is let go first.
	bool Corners::Make(const void *bytes, size_t size, uint32_t stride, const Input *inputs, int inputCount)
	{
		Release();

		if (!bytes || size == 0 || size > kMostBufferBytes || stride == 0 || stride > 256 || size % stride != 0 || !inputs || inputCount < 1 || inputCount > 8 || !Ready())
		{
			return false;
		}

		for (int i = 0; i < inputCount; i++)
		{
			if (inputs[i].floats < 1 || inputs[i].floats > 4 || (uint64_t)inputs[i].offset + (uint64_t)inputs[i].floats * 4 > stride)
			{
				return false;
			}
		}

		GLuint madeBuffer = 0;
		GLuint madeArray = 0;

		gl.GenBuffers(1, &madeBuffer);
		gl.GenVertexArrays(1, &madeArray);

		if (!madeBuffer || !madeArray)
		{
			if (madeBuffer)
			{
				gl.DeleteBuffers(1, &madeBuffer);
			}

			if (madeArray)
			{
				gl.DeleteVertexArrays(1, &madeArray);
			}

			return false;
		}

		gl.BindVertexArray(madeArray);
		gl.BindBuffer(GL_ARRAY_BUFFER, madeBuffer);
		gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)size, bytes, GL_STATIC_DRAW);

		for (int i = 0; i < inputCount; i++)
		{
			gl.EnableVertexAttribArray((GLuint)i);
			gl.VertexAttribPointer((GLuint)i, inputs[i].floats, GL_FLOAT, GL_FALSE, (GLsizei)stride, reinterpret_cast<const void *>((uintptr_t)inputs[i].offset));
		}

		gl.BindVertexArray(0);
		gl.BindBuffer(GL_ARRAY_BUFFER, 0);

		buffer = madeBuffer;
		array = madeArray;
		cornerCount = (uint32_t)(size / stride);
		return true;
	}

	// Draws triangles three corners each from firstCorner on; refused (false) when they would read past the corners the buffer has
	bool Corners::DrawTriangles(uint32_t firstCorner, uint32_t triangles)
	{
		if (!array || !Ready() || triangles == 0 || (uint64_t)firstCorner + (uint64_t)triangles * 3 > cornerCount)
		{
			return false;
		}

		gl.BindVertexArray(array);
		gl.DrawArrays(GL_TRIANGLES, (GLint)firstCorner, (GLsizei)(triangles * 3));
		gl.BindVertexArray(0);
		return true;
	}

	// ---- THE GRID WITH ITS SECOND STREAM ----

	// A grid starts as not made
	GridWithStream::GridWithStream() : cornerBuffer(0), indexBuffer(0), array(0), cornerCount(0), indexCount(0), streamBytes(0)
	{
	}

	// Lets the grid go
	GridWithStream::~GridWithStream()
	{
		Release();
	}

	// Lets the grid's two buffers and its vertex array object go, so Make may be called again
	void GridWithStream::Release()
	{
		if ((cornerBuffer || indexBuffer || array) && Ready())
		{
			GLuint const a = array, c = cornerBuffer, i = indexBuffer;

			if (a)
			{
				gl.DeleteVertexArrays(1, &a);
			}

			if (c)
			{
				gl.DeleteBuffers(1, &c);
			}

			if (i)
			{
				gl.DeleteBuffers(1, &i);
			}
		}

		cornerBuffer = indexBuffer = array = 0;
		cornerCount = indexCount = streamBytes = 0;
	}

	// Makes the grid from its corners (two floats each) and its index numbers. False for none, too many, a count that is not whole triangles, an index that names no corner, or when OpenGL would not make it; what was made before is let go first.
	bool GridWithStream::Make(const float *corners, size_t corners2, const uint16_t *indices, size_t indices2)
	{
		Release();

		if (!corners || !indices || corners2 < 3 || corners2 > 65536 || indices2 < 3 || indices2 % 3 != 0 || indices2 > 1u << 20 || !Ready())
		{
			return false;
		}

		for (size_t i = 0; i < indices2; i++)
		{
			if (indices[i] >= corners2)
			{
				return false;
			}
		}

		GLuint madeCorners = 0, madeIndices = 0, madeArray = 0;

		gl.GenBuffers(1, &madeCorners);
		gl.GenBuffers(1, &madeIndices);
		gl.GenVertexArrays(1, &madeArray);

		if (!madeCorners || !madeIndices || !madeArray)
		{
			if (madeCorners)
			{
				gl.DeleteBuffers(1, &madeCorners);
			}

			if (madeIndices)
			{
				gl.DeleteBuffers(1, &madeIndices);
			}

			if (madeArray)
			{
				gl.DeleteVertexArrays(1, &madeArray);
			}

			return false;
		}

		gl.BindVertexArray(madeArray);
		gl.BindBuffer(GL_ARRAY_BUFFER, madeCorners);
		gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(corners2 * 2 * sizeof(float)), corners, GL_STATIC_DRAW);
		gl.EnableVertexAttribArray(0);
		gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), reinterpret_cast<const void *>(0));
		gl.EnableVertexAttribArray(1);   // pointed at a stream at every draw
		gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, madeIndices);
		gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(indices2 * sizeof(uint16_t)), indices, GL_STATIC_DRAW);
		gl.BindVertexArray(0);
		gl.BindBuffer(GL_ARRAY_BUFFER, 0);

		cornerBuffer = madeCorners;
		indexBuffer = madeIndices;
		array = madeArray;
		cornerCount = (uint32_t)corners2;
		indexCount = (uint32_t)indices2;
		streamBytes = (uint32_t)(corners2 * 8);
		return true;
	}

	// Makes a buffer of the second stream from bytes in memory; the size must be exactly what one grid needs (eight bytes a corner). 0 when refused.
	uint32_t GridWithStream::MakeStream(const void *bytes, size_t size)
	{
		if (!array || !bytes || size != streamBytes || !Ready())
		{
			return 0;
		}

		GLuint made = 0;

		gl.GenBuffers(1, &made);

		if (!made)
		{
			return 0;
		}

		gl.BindBuffer(GL_ARRAY_BUFFER, made);
		gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)size, bytes, GL_STATIC_DRAW);
		gl.BindBuffer(GL_ARRAY_BUFFER, 0);
		return made;
	}

	// Lets one stream buffer go
	void GridWithStream::ReleaseStream(uint32_t stream)
	{
		if (stream && Ready())
		{
			GLuint const b = stream;

			gl.DeleteBuffers(1, &b);
		}
	}

	// Draws indexCount index numbers from firstIndex on, with the stream's four 16-bit numbers a corner (as Direct3D 9's SHORT4). False when there is no grid or stream, or the numbers would read past the indices.
	bool GridWithStream::DrawIndexed(uint32_t stream, uint32_t firstIndex, uint32_t indices)
	{
		if (!array || !stream || !Ready() || indices == 0 || (uint64_t)firstIndex + indices > indexCount)
		{
			return false;
		}

		gl.BindVertexArray(array);
		gl.BindBuffer(GL_ARRAY_BUFFER, stream);
		gl.VertexAttribPointer(1, 4, GL_SHORT, GL_FALSE, 8, reinterpret_cast<const void *>(0));   // four whole numbers of 16 bits, as Direct3D 9's SHORT4
		gl.DrawElements(GL_TRIANGLES, (GLsizei)indices, GL_UNSIGNED_SHORT, reinterpret_cast<const void *>((uintptr_t)firstIndex * sizeof(uint16_t)));
		gl.BindVertexArray(0);
		gl.BindBuffer(GL_ARRAY_BUFFER, 0);
		return true;
	}

	// ---- THE COLOUR WRITES ----

	// Sets which colours are written and keeps what was set before, to put it back
	ColourWrites::ColourWrites(bool red, bool green, bool blue, bool alpha) : changed(false)
	{
		was[0] = was[1] = was[2] = was[3] = 1;

		if (!Ready())
		{
			return;
		}

		GLboolean now[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };

		gl.GetBooleanv(GL_COLOR_WRITEMASK, now);

		for (int i = 0; i < 4; i++)
		{
			was[i] = (unsigned char)now[i];
		}

		gl.ColorMask(red ? GL_TRUE : GL_FALSE, green ? GL_TRUE : GL_FALSE, blue ? GL_TRUE : GL_FALSE, alpha ? GL_TRUE : GL_FALSE);
		changed = true;
	}

	// Puts the colour writes back, if they were changed
	ColourWrites::~ColourWrites()
	{
		if (changed && Ready())
		{
			gl.ColorMask(was[0] ? GL_TRUE : GL_FALSE, was[1] ? GL_TRUE : GL_FALSE, was[2] ? GL_TRUE : GL_FALSE, was[3] ? GL_TRUE : GL_FALSE);
		}
	}

	// ---- THE VOLUME ----

	// A volume starts as not made
	Volume::Volume() : texture(0), texels(0)
	{
	}

	// Lets the volume go
	Volume::~Volume()
	{
	}

	// Lets the texture go, so Make may be called again
	void Volume::Release()
	{
		if (texture && Ready())
		{
			GLuint const name = texture;

			gl.DeleteTextures(1, &name);
		}

		texture = 0;
		texels = 0;
	}

	// Makes the cube from its bytes: texels each way, one byte a texel, smoothed between texels and wrapped at the edges. The size and byte count are held to VolumeSizeIsRight first. False when refused or when OpenGL would not make it; true at once if it is made already.
	bool Volume::Make(uint32_t size, const uint8_t *bytes, size_t byteCount)
	{
		if (texture)
		{
			return true;
		}

		// what is asked is held to the bounds before a byte is made (Tao 3): the size is ours, so it is exactly one of ours, and the bytes are exactly its cube
		if (!bytes || !VolumeSizeIsRight(size, byteCount) || !Ready())
		{
			return false;
		}

		GLuint made = 0;

		gl.ActiveTexture(GL_TEXTURE0);
		gl.GenTextures(1, &made);

		if (!made)
		{
			return false;
		}

		gl.BindTexture(GL_TEXTURE_3D, made);
		gl.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		gl.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		gl.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		gl.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		gl.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_REPEAT);
		gl.TexImage3D(GL_TEXTURE_3D, 0, GL_R8, (GLsizei)size, (GLsizei)size, (GLsizei)size, 0, GL_RED, GL_UNSIGNED_BYTE, bytes);
		gl.BindTexture(GL_TEXTURE_3D, 0);

		texture = made;
		texels = size;
		return true;
	}

	// Puts the volume on a texture unit (0 to 7), with the texture's own smoothing and wrapping, then goes back to unit 0
	bool Volume::Bind(uint32_t unit)
	{
		if (!texture || unit > 7 || !Ready())
		{
			return false;
		}

		gl.ActiveTexture(GL_TEXTURE0 + unit);
		gl.BindTexture(GL_TEXTURE_3D, texture);
		gl.BindSampler(unit, 0);   // the texture's own smoothing and wrapping, not a sampler left on the unit
		gl.ActiveTexture(GL_TEXTURE0);
		return true;
	}

	// ---- THE PICTURES ----

	// The four samplers the pictures are bound with (smooth or not, clamped or repeated)
	namespace
	{
		GLuint samplers[2][2] = { { 0, 0 }, { 0, 0 } };   // [smooth][clamped]
		// Whether the four samplers were made
		bool samplersMade = false;

		// Makes the four samplers once; false when the card would not make one
		bool MakeTheSamplers()
		{
			if (samplersMade)
			{
				return true;
			}

			for (int smooth = 0; smooth < 2; smooth++)
			{
				for (int clamped = 0; clamped < 2; clamped++)
				{
					GLuint &sampler = samplers[smooth][clamped];

					gl.GenSamplers(1, &sampler);

					if (!sampler)
					{
						return false;
					}

					gl.SamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
					gl.SamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
					gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_S, clamped ? GL_CLAMP_TO_EDGE : GL_REPEAT);
					gl.SamplerParameteri(sampler, GL_TEXTURE_WRAP_T, clamped ? GL_CLAMP_TO_EDGE : GL_REPEAT);
				}
			}

			samplersMade = true;
			return true;
		}
	}

	// Puts the texture on the unit (0 to 7) with the sampler for smooth or not, clamped or repeated; goes back to unit 0. False for a unit that is not one, no texture, or when the card cannot be called.
	bool BindTexture(uint32_t unit, uint32_t texture, bool smooth, bool clamped)
	{
		if (unit > 7 || texture == 0 || !Ready() || !MakeTheSamplers())
		{
			return false;
		}

		gl.ActiveTexture(GL_TEXTURE0 + unit);
		gl.BindTexture(GL_TEXTURE_2D, texture);
		gl.BindSampler(unit, samplers[smooth ? 1 : 0][clamped ? 1 : 0]);
		gl.ActiveTexture(GL_TEXTURE0);
		return true;
	}

	// The same for one of the game's pictures, by its number
	bool BindPicture(uint32_t unit, texID_t picture, bool smooth, bool clamped)
	{
		return BindTexture(unit, RenderGL_PictureName(picture), smooth, clamped);
	}
}
