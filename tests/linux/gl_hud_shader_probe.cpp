// gl_hud_shader_probe.cpp: DRAWS with the OpenGL shaders of the flat screen (shaders/glsl/orthoVertex.vsh.glsl, orthoPixel.psh.glsl, tallText.vsh.glsl, tallText.psh.glsl) on a
// real OpenGL 3.3 core window that is never shown, reads the picture back and checks the pixels. Written 2026-12-15 for the AvP port (the OpenGL build).
//
// WHAT IT TRIES. That each shader compiles and links on the server's OpenGL, and that what is drawn is what the HLSL shader it was written from would draw:
//   ortho    a rectangle of a 2 by 2 picture with four different colours, each quarter in its own place (so the picture is not turned over or round: the top left of the
//            picture is at the top left of the screen), times a colour of the corner; the colour the corners send, as the game sends it (four bytes, blue first, as a D3DCOLOR);
//            a picture whose alpha is 0 is not drawn at all (the alpha test); nothing outside the rectangle is touched
//   tallText the font's picture (a letter and a black space) with the cloud blended into the letter and not into the black, and the cloud's place on its picture worked out in
//            the vertex shader from where the corner is, pX and CloakingPhase: the number of the cloud's picture's texel that is seen is worked out here by hand and compared
// The loader that is written for the renderer (render_gl.cpp) puts "#version 330 core", its helper (FromDirect3D in a vertex shader, AlphaTested in a pixel
// shader) and "#line 1" in front of each file; this probe puts in front of them the same, written the way the loader's rules say (FromDirect3D takes Direct3D's clip space, depth 0 to w, to OpenGL's, -w to w; AlphaTested drops a pixel of alpha 0), so a
// difference between the loader's helpers and these is a thing to look at when they are put together. The matrix goes up turned over (row-major to OpenGL's), as the loader does.
//
// Needs DISPLAY and OpenGL 3.3 core. Run from the top of the repository, or give it the top as its first word. Prints "N ok, M failed".
#include "platform_gl.h"
#include "platform_gl_readback.h"
#include "platform_x11.h"

#define GL_GLEXT_PROTOTYPES_NOT
#include "GL/glcorearb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// ---- the OpenGL calls, found the way the game finds them
#define GL_FUNCTIONS(each) \
	each(PFNGLCREATESHADERPROC, glCreateShader) each(PFNGLSHADERSOURCEPROC, glShaderSource) each(PFNGLCOMPILESHADERPROC, glCompileShader) \
	each(PFNGLGETSHADERIVPROC, glGetShaderiv) each(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) each(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
	each(PFNGLATTACHSHADERPROC, glAttachShader) each(PFNGLLINKPROGRAMPROC, glLinkProgram) each(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
	each(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) each(PFNGLUSEPROGRAMPROC, glUseProgram) each(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
	each(PFNGLUNIFORM1FPROC, glUniform1f) each(PFNGLUNIFORM1IPROC, glUniform1i) each(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv) \
	each(PFNGLGENBUFFERSPROC, glGenBuffers) each(PFNGLBINDBUFFERPROC, glBindBuffer) each(PFNGLBUFFERDATAPROC, glBufferData) \
	each(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) each(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) each(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
	each(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) each(PFNGLGETATTRIBLOCATIONPROC, glGetAttribLocation) each(PFNGLDELETESHADERPROC, glDeleteShader) \
	each(PFNGLDELETEPROGRAMPROC, glDeleteProgram) each(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) each(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
	each(PFNGLACTIVETEXTUREPROC, glActiveTexture) each(PFNGLGENTEXTURESPROC, glGenTextures) each(PFNGLBINDTEXTUREPROC, glBindTexture) \
	each(PFNGLTEXIMAGE2DPROC, glTexImage2D) each(PFNGLTEXPARAMETERIPROC, glTexParameteri) each(PFNGLDRAWARRAYSPROC, glDrawArrays) \
	each(PFNGLCLEARCOLORPROC, glClearColor) each(PFNGLCLEARPROC, glClear) each(PFNGLVIEWPORTPROC, glViewport) each(PFNGLGETERRORPROC, glGetError) \
	each(PFNGLDELETETEXTURESPROC, glDeleteTextures) each(PFNGLPIXELSTOREIPROC, glPixelStorei) each(PFNGLDISABLEPROC, glDisable)

#define DECLARE_FUNCTION(type, name) static type name = NULL;
GL_FUNCTIONS(DECLARE_FUNCTION)

static bool LoadFunctions()
{
	bool all = true;

#define LOAD_FUNCTION(type, name) name = reinterpret_cast<type>(PlatformGL_ProcAddress(#name)); all = all && name != NULL;
	GL_FUNCTIONS(LOAD_FUNCTION)
	return all;
}

static int passed = 0;
static int failed = 0;

static void Check(const char *name, bool held, long long a = 0, long long b = 0)
{
	if (held)
	{
		passed++;
	}
	else
	{
		failed++;
		printf("  FAILED  %s   (%lld, %lld)\n", name, a, b);
	}
}

static std::string root = ".";

static std::string ReadFile(const std::string &path)
{
	FILE *f = fopen(path.c_str(), "rb");
	std::string text;

	if (f != NULL)
	{
		char buffer[4096];
		size_t got;

		while ((got = fread(buffer, 1, sizeof(buffer), f)) > 0)
		{
			text.append(buffer, got);
		}

		fclose(f);
	}

	return text;
}

// What the loader puts in front of a file: the version, the helper of its stage (a vertex shader has FromDirect3D, a pixel shader AlphaTested: "discard" is a pixel
// shader's alone), and the line count back to 1
static const char *kVertexPrefix =
	"#version 330 core\n"
	"vec4 FromDirect3D(vec4 clip) { return vec4(clip.x, clip.y, clip.z * 2.0 - clip.w, clip.w); }\n"
	"#line 1\n";
static const char *kPixelPrefix =
	"#version 330 core\n"
	"vec4 AlphaTested(vec4 colour) { if (colour.a <= 0.0) discard; return colour; }\n"
	"#line 1\n";

static GLuint Compile(GLenum kind, const std::string &file, std::string *log)
{
	std::string const body = ReadFile(root + "/shaders/glsl/" + file);

	if (body.empty())
	{
		*log = "no file " + file;
		return 0;
	}

	GLuint const shader = glCreateShader(kind);
	std::string const text = std::string(kind == GL_VERTEX_SHADER ? kVertexPrefix : kPixelPrefix) + body;
	const char *source = text.c_str();

	glShaderSource(shader, 1, &source, NULL);
	glCompileShader(shader);

	GLint ok = 0;

	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);

	if (!ok)
	{
		char buffer[2048] = { 0 };

		glGetShaderInfoLog(shader, sizeof(buffer) - 1, NULL, buffer);
		*log = file + ": " + buffer;
		glDeleteShader(shader);
		return 0;
	}

	return shader;
}

static GLuint MakeProgram(const char *vertexFile, const char *pixelFile, std::string *log)
{
	GLuint const vertex = Compile(GL_VERTEX_SHADER, vertexFile, log);
	GLuint const pixel = vertex != 0 ? Compile(GL_FRAGMENT_SHADER, pixelFile, log) : 0;

	if (vertex == 0 || pixel == 0)
	{
		return 0;
	}

	GLuint const program = glCreateProgram();

	glAttachShader(program, vertex);
	glAttachShader(program, pixel);
	glLinkProgram(program);
	glDeleteShader(vertex);
	glDeleteShader(pixel);

	GLint ok = 0;

	glGetProgramiv(program, GL_LINK_STATUS, &ok);

	if (!ok)
	{
		char buffer[2048] = { 0 };

		glGetProgramInfoLog(program, sizeof(buffer) - 1, NULL, buffer);
		*log = std::string("link: ") + buffer;
		glDeleteProgram(program);
		return 0;
	}

	return program;
}

// A picture of width x height, 4 bytes a texel (red, green, blue, alpha), nearest, repeated
static GLuint MakePicture(int width, int height, const unsigned char *rgba)
{
	GLuint name = 0;

	glGenTextures(1, &name);
	glBindTexture(GL_TEXTURE_2D, name);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	return name;
}

// A corner as the game's corners are: the place (3 floats), the colour as a D3DCOLOR (0xAARRGGBB, 4 bytes), the place on the picture
struct Corner
{
	float x, y, z;
	unsigned int colour;
	float u, v;
};

// The rectangle from (left, top) to (right, bottom) of the screen as two triangles, the picture across it from (0, 0) at its top left to (1, 1) at its bottom right
static void Rectangle(Corner *six, float left, float top, float right, float bottom, unsigned int colour)
{
	Corner const c[4] = { { left, top, 0, colour, 0, 0 }, { right, top, 0, colour, 1, 0 }, { left, bottom, 0, colour, 0, 1 }, { right, bottom, 0, colour, 1, 1 } };
	static const int order[6] = { 0, 1, 2, 1, 3, 2 };

	for (int i = 0; i < 6; i++)
	{
		six[i] = c[order[i]];
	}
}

static const int kWidth = 256;
static const int kHeight = 192;

// The 2D matrix of d3d_render.cpp's OrthoScreenMatrix, for this window: row-major, row vectors (x' = x * m11 + ... + m41)
static void ScreenMatrix(float *m)
{
	memset(m, 0, 16 * sizeof(float));
	m[0] = 2.0f / kWidth;
	m[5] = -2.0f / kHeight;
	m[12] = -1.0f;
	m[13] = 1.0f;
	m[14] = 0.5f;
	m[15] = 1.0f;
}

struct Frame
{
	std::vector<unsigned char> bytes;   // blue, green, red, not used; the top row first

	bool Read()
	{
		bytes.assign(kWidth * kHeight * 4, 0);
		return PlatformGL_ReadFrame(kWidth, kHeight, &bytes[0]);
	}

	void At(int x, int y, int *r, int *g, int *b) const
	{
		const unsigned char *p = &bytes[((size_t)y * kWidth + x) * 4];

		*b = p[0];
		*g = p[1];
		*r = p[2];
	}

	bool Is(int x, int y, int r, int g, int b, int tolerance = 2) const
	{
		int pr, pg, pb;

		At(x, y, &pr, &pg, &pb);
		return abs(pr - r) <= tolerance && abs(pg - g) <= tolerance && abs(pb - b) <= tolerance;
	}
};

static void StartFrame()
{
	glViewport(0, 0, kWidth, kHeight);
	glDisable(GL_BLEND);
	glClearColor(10.0f / 255.0f, 20.0f / 255.0f, 30.0f / 255.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
}

// Draws one rectangle with the program, the corners' attributes found by name as the loader finds them
static void DrawRectangle(GLuint program, const Corner *six, bool secondPlace)
{
	(void)secondPlace;

	GLuint vao = 0;
	GLuint vbo = 0;

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, 6 * sizeof(Corner), six, GL_STATIC_DRAW);

	GLint const position = glGetAttribLocation(program, "Position");
	GLint const diffuse = glGetAttribLocation(program, "Diffuse");
	GLint const texture0 = glGetAttribLocation(program, "Texture0");

	if (position >= 0)
	{
		glEnableVertexAttribArray(position);
		glVertexAttribPointer(position, 3, GL_FLOAT, GL_FALSE, sizeof(Corner), (const void *)offsetof(Corner, x));
	}

	if (diffuse >= 0)
	{
		glEnableVertexAttribArray(diffuse);
		glVertexAttribPointer(diffuse, GL_BGRA, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Corner), (const void *)offsetof(Corner, colour));
	}

	if (texture0 >= 0)
	{
		glEnableVertexAttribArray(texture0);
		glVertexAttribPointer(texture0, 2, GL_FLOAT, GL_FALSE, sizeof(Corner), (const void *)offsetof(Corner, u));
	}

	glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArray(0);
	glDeleteBuffers(1, &vbo);
	glDeleteVertexArrays(1, &vao);
}

static void TestOrtho()
{
	printf("the flat-screen shaders (orthoVertex, orthoPixel)\n");

	std::string log;
	GLuint const program = MakeProgram("orthoVertex.vsh.glsl", "orthoPixel.psh.glsl", &log);

	Check("orthoVertex and orthoPixel compile and link", program != 0);

	if (program == 0)
	{
		printf("    %s\n", log.c_str());
		return;
	}

	glUseProgram(program);

	float matrix[16];

	ScreenMatrix(matrix);
	glUniformMatrix4fv(glGetUniformLocation(program, "OrthographicProj"), 1, GL_TRUE, matrix);   // row-major up, turned over, as the loader does
	glUniform1i(glGetUniformLocation(program, "Tex0"), 0);

	// four colours: red and green on the top row, blue and yellow below (row 0 of the picture is the top)
	static const unsigned char colours[16] = { 255, 0, 0, 255,  0, 255, 0, 255,  0, 0, 255, 255,  255, 255, 0, 255 };
	GLuint const picture = MakePicture(2, 2, colours);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, picture);

	Corner six[6];
	Frame frame;

	// the rectangle (32, 24) to (224, 168), white corners: each quarter is its own colour, in its own place
	StartFrame();
	Rectangle(six, 32, 24, 224, 168, 0xFFFFFFFF);
	DrawRectangle(program, six, false);
	Check("GL has no error after the draw", glGetError() == GL_NO_ERROR);
	Check("the picture is read back", frame.Read());
	Check("top left of the rectangle is the picture's top left, red", frame.Is(60, 50, 255, 0, 0));
	Check("top right is the picture's top right, green", frame.Is(200, 50, 0, 255, 0));
	Check("bottom left is blue", frame.Is(60, 150, 0, 0, 255));
	Check("bottom right is yellow", frame.Is(200, 150, 255, 255, 0));
	Check("outside the rectangle nothing is touched: the clear colour (10, 20, 30), at the top left, the middle of the left, and the bottom right of the window", frame.Is(5, 5, 10, 20, 30) && frame.Is(10, 96, 10, 20, 30) && frame.Is(250, 186, 10, 20, 30));
	Check("the rectangle's own edges: just inside is the picture, just outside is not", frame.Is(34, 26, 255, 0, 0) && frame.Is(29, 26, 10, 20, 30) && frame.Is(222, 166, 255, 255, 0) && frame.Is(227, 166, 10, 20, 30));

	// the colour of the corners is the colour of the pixels, as the game writes it: 0xAARRGGBB, red in the third byte
	StartFrame();
	Rectangle(six, 32, 24, 224, 168, 0xFF804020);
	DrawRectangle(program, six, false);
	Check("the picture is read back again", frame.Read());
	Check("a corner colour 0xFF804020 (red 0x80, green 0x40, blue 0x20) times red is (128, 0, 0)", frame.Is(60, 50, 128, 0, 0));
	Check("times green is (0, 64, 0)", frame.Is(200, 50, 0, 64, 0));
	Check("times blue is (0, 0, 32)", frame.Is(60, 150, 0, 0, 32));
	Check("times yellow is (128, 64, 0)", frame.Is(200, 150, 128, 64, 0));

	// a picture with an alpha of 0 is not drawn at all
	static const unsigned char clear[4] = { 255, 255, 255, 0 };
	GLuint const nothing = MakePicture(1, 1, clear);

	glBindTexture(GL_TEXTURE_2D, nothing);
	StartFrame();
	Rectangle(six, 32, 24, 224, 168, 0xFFFFFFFF);
	DrawRectangle(program, six, false);
	Check("the picture is read back a third time", frame.Read());
	Check("a picture of alpha 0 draws nothing (the alpha test): the middle of the rectangle is the clear colour", frame.Is(128, 96, 10, 20, 30));

	// a corner colour with an alpha of 0 makes the whole of what it is drawn alpha 0 too
	glBindTexture(GL_TEXTURE_2D, picture);
	StartFrame();
	Rectangle(six, 32, 24, 224, 168, 0x00FFFFFF);
	DrawRectangle(program, six, false);
	Check("the picture is read back a fourth time", frame.Read());
	Check("and so does a corner colour of alpha 0: nothing is drawn", frame.Is(60, 50, 10, 20, 30) && frame.Is(200, 150, 10, 20, 30));

	glDeleteTextures(1, &picture);
	glDeleteTextures(1, &nothing);
	glUseProgram(0);
	glDeleteProgram(program);
	Check("GL has no error at the end", glGetError() == GL_NO_ERROR);
}

static void TestTallText()
{
	printf("the large font's shaders (tallText)\n");

	std::string log;
	GLuint const program = MakeProgram("tallText.vsh.glsl", "tallText.psh.glsl", &log);

	Check("tallText's two shaders compile and link", program != 0);

	if (program == 0)
	{
		printf("    %s\n", log.c_str());
		return;
	}

	glUseProgram(program);

	// The corners are given in half pixels here (the matrix takes a place of 128 by 96 to the whole window), so that a pixel's middle is a quarter or three quarters of the way
	// across a unit (k / 2 + 1/4), not always the half of one: the cloud's place is minus the corner's x, and minus a half is a half, so with whole pixels a wrong sign could not be seen
	float matrix[16];

	ScreenMatrix(matrix);
	matrix[0] *= 2.0f;
	matrix[5] *= 2.0f;
	glUniformMatrix4fv(glGetUniformLocation(program, "OrthographicProj"), 1, GL_TRUE, matrix);
	glUniform1i(glGetUniformLocation(program, "Tex0"), 0);
	glUniform1i(glGetUniformLocation(program, "Tex1"), 1);

	// the font, 2 by 2 texels: a letter (white) and a black space on the top row; on the bottom row a texel that is red alone (not black, but not all of red, green and blue
	// either: the shader's test is that ALL THREE are above black) and a space that is not there at all (black, alpha 0)
	static const unsigned char font[16] = { 255, 255, 255, 255,  0, 0, 0, 255,  255, 0, 0, 255,  0, 0, 0, 0 };
	GLuint const fontPicture = MakePicture(2, 2, font);

	// the cloud: a red texel and a blue one, side by side
	static const unsigned char cloud[8] = { 255, 0, 0, 255,  0, 0, 255, 255 };
	GLuint const cloudPicture = MakePicture(2, 1, cloud);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, fontPicture);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, cloudPicture);
	glActiveTexture(GL_TEXTURE0);

	Corner six[6];
	Frame frame;

	// The cloud's place across is -x + pX + (CloakingPhase / 64) * 0.005 at each corner, so in the middle of the pixel in column k, where x = k / 2 + 1/4, it is
	// -k / 2 - 1/4 + pX (+ the phase's part): in an even column that is 3/4 of the way across a unit and in an odd one 1/4 (the cloud picture has two texels, the first of them
	// the first half of a unit), so with pX 0 an even column is the cloud's second texel (blue) and an odd column the first (red)
	GLint const pX = glGetUniformLocation(program, "pX");
	GLint const phase = glGetUniformLocation(program, "CloakingPhase");

	glUniform1f(phase, 0.0f);
	glUniform1f(pX, 0.0f);
	StartFrame();
	Rectangle(six, 16, 12, 112, 84, 0xFFFFFFFF);
	DrawRectangle(program, six, true);
	Check("GL has no error after the draw", glGetError() == GL_NO_ERROR);
	Check("the picture is read back", frame.Read());
	Check("on the letter with pX 0: an even column shows the cloud's blue, the next one its red (the cloud's place is minus the corner's x)", frame.Is(60, 50, 0, 0, 255) && frame.Is(61, 50, 255, 0, 0) &&
		frame.Is(100, 50, 0, 0, 255) && frame.Is(101, 50, 255, 0, 0));
	Check("on the black space the cloud does not: black", frame.Is(180, 50, 0, 0, 0) && frame.Is(181, 50, 0, 0, 0));
	Check("on a texel that is red alone the cloud does not come in either (all three of red, green and blue must be above black): red as it is", frame.Is(60, 150, 255, 0, 0) &&
		frame.Is(61, 150, 255, 0, 0));
	Check("a texel of alpha 0 is not drawn (the alpha test): the clear colour", frame.Is(180, 150, 10, 20, 30) && frame.Is(181, 150, 10, 20, 30));
	Check("outside the rectangle: the clear colour", frame.Is(5, 5, 10, 20, 30) && frame.Is(240, 100, 10, 20, 30));

	// pX 0.5 takes the cloud half a unit along: the columns swap
	glUniform1f(pX, 0.5f);
	StartFrame();
	DrawRectangle(program, six, true);
	Check("the picture is read back again", frame.Read());
	Check("with pX 0.5 the columns swap: even red, odd blue", frame.Is(60, 50, 255, 0, 0) && frame.Is(61, 50, 0, 0, 255) && frame.Is(100, 50, 255, 0, 0) && frame.Is(101, 50, 0, 0, 255));

	// CloakingPhase 6400: (6400 / 64) * 0.005 = 0.5 more across, the same as pX 0.5; with pX 0 again
	glUniform1f(pX, 0.0f);
	glUniform1f(phase, 6400.0f);
	StartFrame();
	DrawRectangle(program, six, true);
	Check("the picture is read back a third time", frame.Read());
	Check("a CloakingPhase of 6400 moves the cloud half a unit along, as pX 0.5 does: even red, odd blue", frame.Is(60, 50, 255, 0, 0) && frame.Is(61, 50, 0, 0, 255));
	glUniform1f(phase, 3200.0f);
	StartFrame();
	DrawRectangle(program, six, true);
	Check("the picture is read back a fourth time", frame.Read());
	Check("a CloakingPhase of 3200 moves it a quarter of a unit: the middle of each pixel is then on the edge of a texel, so only that the picture is still drawn is looked at", frame.Is(180, 50, 0, 0, 0) && frame.Is(60, 150, 255, 0, 0));

	// the colour of the corners goes over both: blue 0x40, red 0x80
	glUniform1f(phase, 0.0f);
	StartFrame();
	Rectangle(six, 16, 12, 112, 84, 0xFF80FF40);
	DrawRectangle(program, six, true);
	Check("the picture is read back a fifth time", frame.Read());
	Check("the letter is the cloud's blue times the corner colour 0xFF80FF40 (blue 0x40) in an even column and its red times red 0x80 in an odd one", frame.Is(60, 50, 0, 0, 64) && frame.Is(61, 50, 128, 0, 0));
	Check("the black space is black times that: black", frame.Is(180, 50, 0, 0, 0));

	glDeleteTextures(1, &fontPicture);
	glDeleteTextures(1, &cloudPicture);
	glUseProgram(0);
	glDeleteProgram(program);
	Check("GL has no error at the end", glGetError() == GL_NO_ERROR);
}

int main(int argc, char **argv)
{
	if (argc > 1)
	{
		root = argv[1];
	}

	if (getenv("DISPLAY") == NULL || getenv("DISPLAY")[0] == 0)
	{
		printf("gl_hud_shader_probe: no DISPLAY, so there is no X server to try the shaders on: nothing was run\n");
		return 0;
	}

	if (!X11Window_Open(kWidth, kHeight, false, "gl_hud_shader_probe"))
	{
		printf("gl_hud_shader_probe: the window could not be made: %s\n", X11Window_Why());
		return 1;
	}

	Check("OpenGL's functions are all found", LoadFunctions());

	if (failed == 0)
	{
		printf("  (%s)\n", PlatformGL_Describe());
		TestOrtho();
		TestTallText();
	}

	X11Window_Close();
	printf("gl_hud_shader_probe: %d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
