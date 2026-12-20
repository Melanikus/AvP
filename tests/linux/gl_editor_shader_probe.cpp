// gl_editor_shader_probe.cpp: DRAWS with the OpenGL shaders of the level editor's Sky Map balls (avpx/shaders/glsl/editorBall.vsh.glsl, editorBall.psh.glsl, editorHoleBall.psh.glsl) on a real
// OpenGL 3.3 core window that is never shown, reads the picture back and checks the pixels. Written 2026-12-16 for the AvP port (Open Inteng on OpenGL).
//
// WHAT IT TRIES. That each of the three pixel shaders compiles and links with the vertex shader, with the files they take in (#include) put in as the loader puts them in, and that what
// they draw is what the HLSL files say they draw, with the numbers set by name as the loader sets them by register:
//   a planet's or a moon's disc     drawn inside its disc and nothing outside it (clip is discard); its depth is its round face's, so a line at a depth in front of the face is seen and one
//                                   behind it is not, and outside the disc nothing is written to the depth, so a line there is seen whatever its depth
//   a star's glow (the second part) only the pixels outside the disc, out to the glow's reach (skyBodyLook.fxh kGlowReach, 3 radii), which only add light
//   a black hole's shadow           black in the middle, nothing round it; its light (the second part) bright at the rim and nothing in the shadow
// It does not try the looks of the bodies (skyBodyLook.fxh.glsl and holeLook.fxh.glsl are the sky's own, tried where the sky draws them); only where each pixel is drawn, and its depth.
// The loader that is written for the renderer (render_gl.cpp) puts "#version 330 core", its helper and "#line 1" in front of each file and takes in the files a line that is only #include
// names (one level); this probe does the same, written the way the loader's rules say (render_gl.cpp, THE RULES FOR A GLSL FILE).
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
	each(PFNGLUNIFORM1FPROC, glUniform1f) each(PFNGLUNIFORM1IPROC, glUniform1i) each(PFNGLUNIFORM4FPROC, glUniform4f) each(PFNGLUNIFORM4FVPROC, glUniform4fv) \
	each(PFNGLGENBUFFERSPROC, glGenBuffers) each(PFNGLBINDBUFFERPROC, glBindBuffer) each(PFNGLBUFFERDATAPROC, glBufferData) \
	each(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) each(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) each(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
	each(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) each(PFNGLGETATTRIBLOCATIONPROC, glGetAttribLocation) each(PFNGLDELETESHADERPROC, glDeleteShader) \
	each(PFNGLDELETEPROGRAMPROC, glDeleteProgram) each(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) each(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
	each(PFNGLACTIVETEXTUREPROC, glActiveTexture) each(PFNGLGENTEXTURESPROC, glGenTextures) each(PFNGLBINDTEXTUREPROC, glBindTexture) \
	each(PFNGLTEXIMAGE2DPROC, glTexImage2D) each(PFNGLTEXPARAMETERIPROC, glTexParameteri) each(PFNGLDRAWARRAYSPROC, glDrawArrays) \
	each(PFNGLCLEARCOLORPROC, glClearColor) each(PFNGLCLEARPROC, glClear) each(PFNGLVIEWPORTPROC, glViewport) each(PFNGLGETERRORPROC, glGetError) \
	each(PFNGLDELETETEXTURESPROC, glDeleteTextures) each(PFNGLPIXELSTOREIPROC, glPixelStorei) each(PFNGLDISABLEPROC, glDisable) each(PFNGLENABLEPROC, glEnable) \
	each(PFNGLBLENDFUNCPROC, glBlendFunc) each(PFNGLDEPTHFUNCPROC, glDepthFunc) each(PFNGLDEPTHMASKPROC, glDepthMask) each(PFNGLCLEARDEPTHPROC, glClearDepth)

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

static void Check(const char *name, bool held)
{
	if (held)
	{
		passed++;
	}
	else
	{
		failed++;
		printf("  FAILED  %s\n", name);
	}
}

static std::string root = ".";

static std::string ReadShaderText(const std::string &path)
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

// A file of avpx/shaders/glsl/ with the files its #include lines name put in their places, one level, as the loader does it. "" if a file is missing.
static std::string FileWithIncludes(const std::string &name)
{
	std::string const body = ReadShaderText(root + "/avpx/shaders/glsl/" + name);
	std::string out;
	size_t at = 0;

	if (body.empty())
	{
		return "";
	}

	while (at < body.size())
	{
		size_t end = body.find('\n', at);

		if (end == std::string::npos)
		{
			end = body.size();
		}

		std::string line = body.substr(at, end - at);

		at = end + 1;

		while (!line.empty() && (line[line.size() - 1] == '\r' || line[line.size() - 1] == ' ' || line[line.size() - 1] == '\t'))
		{
			line.erase(line.size() - 1);
		}

		if (line.compare(0, 10, "#include \"") == 0)
		{
			size_t const close = line.find('"', 10);
			std::string const taken = ReadShaderText(root + "/avpx/shaders/glsl/" + line.substr(10, close - 10) + ".glsl");

			if (taken.empty())
			{
				return "";
			}

			out += taken + "\n";
		}
		else
		{
			out += line + "\n";
		}
	}

	return out;
}

// What the loader puts in front of a file: the version, the helper of its stage, and the line count back to 1
static const char *kVertexPrefix =
	"#version 330 core\n"
	"vec4 FromDirect3D(vec4 clip) { return vec4(clip.x, clip.y, clip.z * 2.0 - clip.w, clip.w); }\n"
	"#line 1\n";
static const char *kPixelPrefix =
	"#version 330 core\n"
	"uniform vec2 SurfaceSize;\n"   // the loader's helper declares it (render_gl.cpp, kPixelHelpers): ScreenPlace() in the shaders' shared files turns gl_FragCoord over by the surface's own height
	"vec4 AlphaTested(vec4 colour) { if (colour.a <= 0.0) discard; return colour; }\n"
	"#line 1\n";

static GLuint CompileText(GLenum kind, const std::string &label, const std::string &body, std::string *log)
{
	if (body.empty())
	{
		*log = "no file " + label;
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
		*log = label + ": " + buffer;
		glDeleteShader(shader);
		return 0;
	}

	return shader;
}

static GLuint MakeProgramFromText(const std::string &vertexLabel, const std::string &vertexBody, const std::string &pixelLabel, const std::string &pixelBody, std::string *log)
{
	GLuint const vertex = CompileText(GL_VERTEX_SHADER, vertexLabel, vertexBody, log);
	GLuint const pixel = vertex != 0 ? CompileText(GL_FRAGMENT_SHADER, pixelLabel, pixelBody, log) : 0;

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

static GLuint MakeProgram(const char *vertexFile, const char *pixelFile, std::string *log)
{
	return MakeProgramFromText(vertexFile, FileWithIncludes(vertexFile), pixelFile, FileWithIncludes(pixelFile), log);
}

static const int kWidth = 256;
static const int kHeight = 192;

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

	// the same as (r, g, b) to within a few
	bool Is(int x, int y, int r, int g, int b) const
	{
		int pr, pg, pb;

		At(x, y, &pr, &pg, &pb);
		return abs(pr - r) <= 3 && abs(pg - g) <= 3 && abs(pb - b) <= 3;
	}

	// brighter than (r, g, b) by at least `by` in some colour
	bool Brighter(int x, int y, int r, int g, int b, int by) const
	{
		int pr, pg, pb;

		At(x, y, &pr, &pg, &pb);
		return pr - r >= by || pg - g >= by || pb - b >= by;
	}
};

// The background the balls are drawn on
static const int kBackR = 10;
static const int kBackG = 20;
static const int kBackB = 30;

// The camera: a perspective of the kind Direct3D's matrix makes. A place at z is at x / z across the screen, and its depth is DepthA + DepthB / z (DepthSums, c9: the matrix's _33 and _43).
static const float kDepthA = 1.001f;
static const float kDepthB = -100.1f;
static const float kBallAt = 1000.0f;      // the ball's middle, straight ahead
static const float kBallRadius = 200.0f;   // so its radius on the card is 0.2

static void StartFrame()
{
	glViewport(0, 0, kWidth, kHeight);
	glClearColor(kBackR / 255.0f, kBackG / 255.0f, kBackB / 255.0f, 1.0f);
	glClearDepth(1.0);
	glDepthMask(1);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);   // as editor_sky_map.cpp blends: what it gives, plus what is there times one less its alpha
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDisable(0x0B44);   // GL_CULL_FACE: the editor culls none
}

static void Set4(GLuint program, const char *name, float x, float y, float z, float w)
{
	GLint const at = glGetUniformLocation(program, name);

	if (at >= 0)
	{
		glUniform4f(at, x, y, z, w);
	}
}

// One ball: its corners (a square facing the camera round its middle, wide enough to hold its glow), the numbers set by name, and a draw. Part is c10.x: 0 the disc (the shadow), 1 the glow (the light).
// star: BodyUp.w 1. extraW: c11.w (a hole's shadow share).
static void DrawBall(GLuint program, float part, float star, float extraW)
{
	glUseProgram(program);

	// the projection, read down its columns (editorBall.vsh.glsl): x and y over z, the depth sum, z as w
	Set4(program, "ProjectionDown[0]", 1.0f, 0.0f, 0.0f, 0.0f);
	Set4(program, "ProjectionDown[1]", 0.0f, 1.0f, 0.0f, 0.0f);
	Set4(program, "ProjectionDown[2]", 0.0f, 0.0f, kDepthA, kDepthB);
	Set4(program, "ProjectionDown[3]", 0.0f, 0.0f, 1.0f, 0.0f);

	// the body's numbers, c1 to c7: the way to it, across and up its face, the sky's up, the light, its colour, its axis
	Set4(program, "BodyWay", 0.0f, 0.0f, 1.0f, kBallRadius / kBallAt);
	Set4(program, "BodyAcross", 1.0f, 0.0f, 0.0f, 1.0f);
	Set4(program, "BodyUp", 0.0f, 1.0f, 0.0f, star);
	Set4(program, "SkyUp", 0.0f, 1.0f, 0.0f, 0.0f);
	Set4(program, "BodyLight", 0.0f, 0.0f, 1.0f, 0.5f);
	Set4(program, "BodyColour", 0.9f, 0.9f, 0.9f, 0.0f);
	Set4(program, "BodyAxis", 0.0f, 1.0f, 0.0f, 0.0f);

	// this shader's own: the ball, the depth sums, the part, and the extra (a hole's four numbers: the gas not turned, no tilt, no brighter, the shadow's share)
	Set4(program, "Ball", 0.0f, 0.0f, kBallAt, kBallRadius);
	Set4(program, "DepthSums", kDepthA, kDepthB, 0.0f, 0.0f);
	Set4(program, "Part", part, 0.0f, 0.0f, 0.0f);
	Set4(program, "Extra", 0.0f, 0.0f, 0.0f, extraW);
	Set4(program, "WrapMiddle", 0.0f, 0.0f, 1.0f, 0.0f);
	Set4(program, "WrapEast", 1.0f, 0.0f, 0.0f, 0.0f);
	Set4(program, "AirLoss", 0.0f, 0.0f, 0.0f, 0.0f);
	Set4(program, "Clouds", 0.0f, 0.0f, 0.0f, 0.0f);
	Set4(program, "AirMore", 0.0f, 0.0f, 0.0f, 0.0f);
	Set4(program, "HaloLook", 0.0f, 0.0f, 0.0f, 1.0f);

	// the square: 800 either way at the ball's distance, so 0.8 of the screen's half
	float const h = 800.0f;
	float const corner[6][4] = { { -h, -h, kBallAt, 1 }, { h, -h, kBallAt, 1 }, { -h, h, kBallAt, 1 }, { h, -h, kBallAt, 1 }, { h, h, kBallAt, 1 }, { -h, h, kBallAt, 1 } };

	GLuint vao = 0;
	GLuint vbo = 0;

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(corner), corner, GL_STATIC_DRAW);

	GLint const position = glGetAttribLocation(program, "Position");

	if (position >= 0)
	{
		glEnableVertexAttribArray(position);
		glVertexAttribPointer(position, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)0);
	}

	glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArray(0);
	glDeleteBuffers(1, &vbo);
	glDeleteVertexArrays(1, &vao);
}

// A flat colour over the whole screen at a window depth: what a line of the editor's would be, to see whether the ball is in front of it or behind it
static GLuint flatProgram = 0;

static bool MakeFlat()
{
	std::string log;

	flatProgram = MakeProgramFromText("flat.vsh", "in vec2 Position;\nvoid main() { gl_Position = vec4(Position, 0.0, 1.0); }\n", "flat.psh",
		"uniform vec4 Tint;\nout vec4 Color;\nvoid main() { Color = Tint; gl_FragDepth = Tint.a; }\n", &log);
	return flatProgram != 0;
}

static void DrawFlat(float depth, float r, float g, float b)
{
	float const corner[6][2] = { { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };

	glUseProgram(flatProgram);

	// the colour in .rgb; the alpha is the window depth the fragment gives (gl_FragDepth), and the blend gives the colour whole, whatever it is
	glUniform4f(glGetUniformLocation(flatProgram, "Tint"), r, g, b, depth);
	glBlendFunc(GL_ONE, 0);   // GL_ZERO: the colour as it is

	GLuint vao = 0;
	GLuint vbo = 0;

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(corner), corner, GL_STATIC_DRAW);

	GLint const position = glGetAttribLocation(flatProgram, "Position");

	glEnableVertexAttribArray(position);
	glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (const void *)0);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArray(0);
	glDeleteBuffers(1, &vbo);
	glDeleteVertexArrays(1, &vao);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

// The pictures the shaders read, bound where they are read: a 1 x 1 each, the planet's picture (s3), its clouds' (s5) and a black hole's gas (s7: red 128 is no streaks)
static void MakePictures()
{
	static const unsigned char gray[4] = { 128, 0, 0, 255 };

	for (int stage = 0; stage < 9; stage++)
	{
		if (stage != 3 && stage != 5 && stage != 7)
		{
			continue;
		}

		GLuint name = 0;

		glActiveTexture(0x84C0 + stage);   // GL_TEXTURE0 + stage
		glGenTextures(1, &name);
		glBindTexture(GL_TEXTURE_2D, name);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, gray);
	}

	glActiveTexture(0x84C0);
}

static void SetSamplers(GLuint program)
{
	glUseProgram(program);

	for (int stage = 0; stage < 9; stage++)
	{
		char name[8];

		snprintf(name, sizeof(name), "Tex%d", stage);

		GLint const at = glGetUniformLocation(program, name);

		if (at >= 0)
		{
			glUniform1i(at, stage);
		}
	}
}

// Where on the screen a place across the ball is, in pixels from the middle (128, 96): across 1 is the ball's radius, which is 0.2 of the screen's half width
static int Across(float radii)
{
	return 128 + (int)(radii * 0.2f * 128.0f);
}

static void TestTheProgramsMake(GLuint *planet, GLuint *hole)
{
	std::string log;

	*planet = MakeProgram("editorBall.vsh.glsl", "editorBall.psh.glsl", &log);
	Check("editorBall.vsh.glsl and editorBall.psh.glsl compile and link", *planet != 0);

	if (*planet == 0)
	{
		printf("    %s\n", log.c_str());
	}

	log.clear();
	*hole = MakeProgram("editorBall.vsh.glsl", "editorHoleBall.psh.glsl", &log);
	Check("editorBall.vsh.glsl and editorHoleBall.psh.glsl compile and link", *hole != 0);

	if (*hole == 0)
	{
		printf("    %s\n", log.c_str());
	}
}

static void TestAPlanetsDisc(GLuint planet)
{
	printf("a planet's or a moon's disc (editorBall)\n");
	SetSamplers(planet);
	StartFrame();
	DrawBall(planet, 0.0f, 0.0f, 0.0f);

	Frame frame;

	Check("the frame is read back", frame.Read());
	Check("inside the disc a pixel is drawn (the middle is not the background)", !frame.Is(128, 96, kBackR, kBackG, kBackB));
	Check("just inside its edge it is drawn too", !frame.Is(Across(0.8f), 96, kBackR, kBackG, kBackB));
	Check("outside the disc nothing is drawn (clip is discard)", frame.Is(Across(1.3f), 96, kBackR, kBackG, kBackB) && frame.Is(Across(1.8f), 96, kBackR, kBackG, kBackB));
	Check("the corner of the square is the background", frame.Is(128 + 100, 96 + 70, kBackR, kBackG, kBackB));
}

static void TestAStarsGlow(GLuint planet)
{
	printf("a star's glow, the second part (editorBall)\n");
	StartFrame();
	DrawBall(planet, 1.0f, 1.0f, 0.0f);

	Frame frame;

	Check("the frame is read back", frame.Read());
	Check("the glow draws nothing inside the disc (the middle is the background)", frame.Is(128, 96, kBackR, kBackG, kBackB));
	Check("it only adds light just outside the disc (brighter than the background)", frame.Brighter(Across(1.2f), 96, kBackR, kBackG, kBackB, 3));
	Check("it draws nothing past its reach (3 radii: skyBodyLook.fxh kGlowReach)", frame.Is(Across(3.5f), 96, kBackR, kBackG, kBackB));
}

static void TestAHole(GLuint hole)
{
	printf("a black hole (editorHoleBall)\n");
	SetSamplers(hole);

	// the shadow, the first part, half the ball's radius
	StartFrame();
	DrawBall(hole, 0.0f, 1.0f, 0.5f);

	Frame frame;

	Check("the frame is read back", frame.Read());
	Check("the shadow is black in the middle", frame.Is(128, 96, 0, 0, 0));
	Check("round the shadow nothing is drawn", frame.Is(Across(0.7f), 96, kBackR, kBackG, kBackB));

	// the light, the second part
	StartFrame();
	DrawBall(hole, 1.0f, 1.0f, 0.5f);
	Check("the frame is read back", frame.Read());
	Check("the light adds nothing in the shadow (the middle is the background)", frame.Is(128, 96, kBackR, kBackG, kBackB));
	Check("the light is bright at the rim of the shadow (one and a bit shadow radii out)", frame.Brighter(Across(0.52f), 96, kBackR, kBackG, kBackB, 30));
}

static void TestTheDepth(GLuint planet)
{
	printf("a planet's depth is its round face's\n");

	// the face nearest the eye is at 1000 - 200 = 800: its depth is 1.001 - 100.1 / 800 = 0.876. A line at 0.80 is in front of it and is seen; at 0.95 it is behind it and is not
	StartFrame();
	DrawBall(planet, 0.0f, 0.0f, 0.0f);
	DrawFlat(0.80f, 1.0f, 0.0f, 1.0f);

	Frame frame;

	Check("the frame is read back", frame.Read());
	Check("a line in front of the planet's face is seen over it", frame.Is(128, 96, 255, 0, 255));

	StartFrame();
	DrawBall(planet, 0.0f, 0.0f, 0.0f);
	DrawFlat(0.95f, 1.0f, 0.0f, 1.0f);
	Check("the frame is read back", frame.Read());
	Check("a line behind the planet's face is not seen over it", !frame.Is(128, 96, 255, 0, 255));
	Check("round the planet, where it wrote no depth, a line behind its face is seen", frame.Is(Across(1.5f), 96, 255, 0, 255));
}

int main(int argc, char **argv)
{
	if (argc > 1)
	{
		root = argv[1];
	}

	if (getenv("DISPLAY") == NULL || getenv("DISPLAY")[0] == 0)
	{
		printf("gl_editor_shader_probe: no DISPLAY, so there is no X server to try the shaders on: nothing was run\n");
		return 0;
	}

	if (!X11Window_Open(kWidth, kHeight, false, "gl_editor_shader_probe"))
	{
		printf("gl_editor_shader_probe: the window could not be made: %s\n", X11Window_Why());
		return 1;
	}

	Check("OpenGL's functions are all found", LoadFunctions());

	if (failed == 0)
	{
		GLuint planet = 0;
		GLuint hole = 0;

		printf("  (%s)\n", PlatformGL_Describe());
		MakePictures();
		Check("the flat colour program makes", MakeFlat());
		TestTheProgramsMake(&planet, &hole);

		if (planet != 0)
		{
			TestAPlanetsDisc(planet);
			TestAStarsGlow(planet);
			TestTheDepth(planet);
		}

		if (hole != 0)
		{
			TestAHole(hole);
		}
	}

	X11Window_Close();
	printf("gl_editor_shader_probe: %d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
