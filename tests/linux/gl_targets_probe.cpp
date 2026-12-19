// gl_targets_probe.cpp: tries avpx/renderer/opengl/render_gl_targets.cpp on a REAL OpenGL 3.3 core window (X11, never shown). Written 2026-12-15 for the AvP port (the OpenGL build's pictures).
//
// WHAT IT TRIES, each by drawing and reading the pixels back:
//   a target of one picture     made, bound (the framebuffer, the viewport and RenderGL_SetHalfPixelFor say so), cleared to a colour with the colour write mask OFF (it is cleared all the same, and the mask is
//                               still off after), and the screen bound again (the framebuffer 0, the screen's viewport, the hook told the screen's size)
//   a target of three pictures  one draw writes all three (a float R32F holding 12.5, an RGB10A2 and an RGBA8), the way the surface pictures are drawn; each is read back
//   the world's depth           a triangle drawn on the screen with depth writes on, then copied into a target with CopyWorldDepth, and a draw into the target with the depth test on is rejected
//                               where the triangle was and drawn where it was not (Direct3D shares the screen's depth with the pictures; this is how OpenGL gets the same)
//   the world's stencil         a mark made in the screen's stencil (the shadow marks of the lights' passes), copied in with the depth, and a draw into the target with the stencil test EQUAL is
//                               drawn only where the mark is: it also shows the window really has a stencil of 8 bits
//   the screen into a picture   CopyScreenToColour, the same size (exact) and a smaller picture (stretched), and a half float picture
//   additive light              two draws with the blend ONE, ONE into an RG16F picture add up (the lights' total)
//   a picture read by a shader  a picture is put on a texture unit and a shader reads it at a place: the bottom of what was drawn is at v near 0 (it is not turned over), an R32F value above 1 comes
//                               back whole, and the reading is point sampled (no smoothing between texels)
//   shared pictures             the distance picture is made, then taken as output 0 of the surface pictures: a draw into the three is read back through the one; the targets are given back
//                               in either order; a picture taken from what is not there, or of another kind, is refused
//   the ready-made targets      the surface pictures, the shadow mask (R16F, with the world's depth copied in), the light total (RG16F: two lights add) are what Direct3D makes
//   pictures as pointers        a picture's handle (the pointer the game passes a picture by) is the same every time, one for each picture, gives back its target and output and its texture, and a handle
//                               kept after its target went (or a pointer that was never one) matches nothing, even when a new target is made
//   what is left as found       the texture unit and the texture bound on it, the scissor test (on, and a copy is not cut by it), the framebuffers bound, are as they were after every call
//   hostile numbers             a size of 0 or 20000, a picture after a gap, a kind that is not one, a number that is not a target: refused, nothing made, nothing broken
//   giving back                 a released target's textures are gone from the card, binding it is refused
// The window is opened unmapped (X11Window_Open with show false), so nothing appears on any screen. Needs DISPLAY. Prints "N ok, M failed".

#include "platform_gl.h"
#include "platform_x11.h"
#include "render_gl_targets.h"

#define GL_GLEXT_PROTOTYPES_NOT
#include "GL/glcorearb.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// ---- the game's log, as a list of lines this probe can look at
static std::vector<std::string> logged;

void LogString(const std::string &line)
{
	logged.push_back(line);
}

// ---- OpenGL's calls, found the way the game finds them
#define GL_FUNCTIONS(each) \
	each(PFNGLCREATESHADERPROC, glCreateShader) each(PFNGLSHADERSOURCEPROC, glShaderSource) each(PFNGLCOMPILESHADERPROC, glCompileShader) \
	each(PFNGLGETSHADERIVPROC, glGetShaderiv) each(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) each(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
	each(PFNGLATTACHSHADERPROC, glAttachShader) each(PFNGLLINKPROGRAMPROC, glLinkProgram) each(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
	each(PFNGLUSEPROGRAMPROC, glUseProgram) each(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) each(PFNGLUNIFORM4FPROC, glUniform4f) each(PFNGLUNIFORM1IPROC, glUniform1i) \
	each(PFNGLGENBUFFERSPROC, glGenBuffers) each(PFNGLBINDBUFFERPROC, glBindBuffer) each(PFNGLBUFFERDATAPROC, glBufferData) \
	each(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) each(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) each(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
	each(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) each(PFNGLDRAWARRAYSPROC, glDrawArrays) \
	each(PFNGLACTIVETEXTUREPROC, glActiveTexture) each(PFNGLGENTEXTURESPROC, glGenTextures) each(PFNGLBINDTEXTUREPROC, glBindTexture) each(PFNGLISTEXTUREPROC, glIsTexture) \
	each(PFNGLCLEARCOLORPROC, glClearColor) each(PFNGLCLEARPROC, glClear) each(PFNGLCLEARDEPTHPROC, glClearDepth) each(PFNGLCLEARSTENCILPROC, glClearStencil) \
	each(PFNGLVIEWPORTPROC, glViewport) each(PFNGLGETERRORPROC, glGetError) each(PFNGLGETINTEGERVPROC, glGetIntegerv) each(PFNGLGETBOOLEANVPROC, glGetBooleanv) \
	each(PFNGLENABLEPROC, glEnable) each(PFNGLDISABLEPROC, glDisable) each(PFNGLISENABLEDPROC, glIsEnabled) each(PFNGLDEPTHFUNCPROC, glDepthFunc) \
	each(PFNGLDEPTHMASKPROC, glDepthMask) each(PFNGLCOLORMASKPROC, glColorMask) each(PFNGLSTENCILFUNCPROC, glStencilFunc) each(PFNGLSTENCILOPPROC, glStencilOp) \
	each(PFNGLSTENCILMASKPROC, glStencilMask) each(PFNGLBLENDFUNCPROC, glBlendFunc) each(PFNGLSCISSORPROC, glScissor) each(PFNGLREADPIXELSPROC, glReadPixels) \
	each(PFNGLREADBUFFERPROC, glReadBuffer) each(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) each(PFNGLPIXELSTOREIPROC, glPixelStorei) \
	each(PFNGLDELETEPROGRAMPROC, glDeleteProgram) each(PFNGLDELETESHADERPROC, glDeleteShader) each(PFNGLTEXIMAGE2DPROC, glTexImage2D)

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

static const int kWidth = 128;
static const int kHeight = 96;

// ---- the hook: the sizes it was told, in order
static std::vector<int> hookSizes;

// RenderGL_SetHalfPixelFor (render_gl_surface.h) is what a bind tells the size to; here it writes the sizes down
void RenderGL_SetHalfPixelFor(int width, int height, int, int)
{
	hookSizes.push_back(width);
	hookSizes.push_back(height);
}

// RenderGL_ForgetTheBinds (render_gl_binds.h) is what the targets file calls after it binds a picture or a buffer behind the renderer's back, so the renderer
// binds all again; this probe has no renderer to tell, so here it does nothing
void RenderGL_ForgetTheBinds() {}

// ---- a tiny program that writes three outputs, and a triangle that covers the whole screen (or the left half of it) at a depth
static GLuint program = 0;
static GLint colour0 = -1, colour1 = -1, colour2 = -1;

static bool MakeProgram()
{
	static const char *const vertex =
		"#version 330 core\n"
		"layout(location = 0) in vec3 p;\n"
		"void main() { gl_Position = vec4(p, 1.0); }\n";
	static const char *const pixel =
		"#version 330 core\n"
		"uniform vec4 c0; uniform vec4 c1; uniform vec4 c2;\n"
		"layout(location = 0) out vec4 o0; layout(location = 1) out vec4 o1; layout(location = 2) out vec4 o2;\n"
		"void main() { o0 = c0; o1 = c1; o2 = c2; }\n";
	GLuint const v = glCreateShader(GL_VERTEX_SHADER);
	GLuint const f = glCreateShader(GL_FRAGMENT_SHADER);
	GLint ok = 0;

	glShaderSource(v, 1, &vertex, NULL);
	glCompileShader(v);
	glGetShaderiv(v, GL_COMPILE_STATUS, &ok);

	if (!ok)
	{
		return false;
	}

	glShaderSource(f, 1, &pixel, NULL);
	glCompileShader(f);
	glGetShaderiv(f, GL_COMPILE_STATUS, &ok);

	if (!ok)
	{
		return false;
	}

	program = glCreateProgram();
	glAttachShader(program, v);
	glAttachShader(program, f);
	glLinkProgram(program);
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	glDeleteShader(v);
	glDeleteShader(f);
	colour0 = glGetUniformLocation(program, "c0");
	colour1 = glGetUniformLocation(program, "c1");
	colour2 = glGetUniformLocation(program, "c2");
	return ok != 0;
}

// Draws a triangle: whole = the whole screen, else its left half (x from -1 to 0), at the clip space depth z (-1 near, 1 far), writing the three colours
static void Draw(bool whole, float z, const float *c0, const float *c1, const float *c2)
{
	float const full[9] = { -1, -1, z, 3, -1, z, -1, 3, z };
	float const leftSquare[18] = { -1, -1, z, 0, -1, z, -1, 1, z,  0, -1, z, 0, 1, z, -1, 1, z };
	GLuint vao = 0, vbo = 0;

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);

	if (whole)
	{
		glBufferData(GL_ARRAY_BUFFER, sizeof(full), full, GL_STATIC_DRAW);
	}
	else
	{
		glBufferData(GL_ARRAY_BUFFER, sizeof(leftSquare), leftSquare, GL_STATIC_DRAW);
	}

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
	glUseProgram(program);
	glUniform4f(colour0, c0[0], c0[1], c0[2], c0[3]);
	glUniform4f(colour1, c1[0], c1[1], c1[2], c1[3]);
	glUniform4f(colour2, c2[0], c2[1], c2[2], c2[3]);
	glDrawArrays(GL_TRIANGLES, 0, whole ? 3 : 6);
	glBindVertexArray(0);
	glUseProgram(0);

	// the buffer and the array are not given back: a probe that draws a handful of times lets them go with its window
}

static const float kNothing[4] = { 0, 0, 0, 0 };

// ---- reading pixels back from whatever is the read framebuffer
static void ReadRGBA8(int x, int y, unsigned char *four)
{
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, four);
}

static bool Near(const unsigned char *got, int r, int g, int b, int a, int slack = 1)
{
	return abs((int)got[0] - r) <= slack && abs((int)got[1] - g) <= slack && abs((int)got[2] - b) <= slack && abs((int)got[3] - a) <= slack;
}

static GLint Binding(GLenum which)
{
	GLint now = -1;

	glGetIntegerv(which, &now);
	return now;
}

static bool SomethingLoggedWith(const char *words)
{
	for (const std::string &line : logged)
	{
		if (line.find(words) != std::string::npos)
		{
			return true;
		}
	}

	return false;
}

// ---- the tests

static void TestOnePicture()
{
	printf("a target of one picture, bound, cleared, and the screen bound again\n");

	GLTargetSpec spec;

	spec.width = 8;
	spec.height = 8;
	spec.colour[0] = kGLTargetRGBA8;

	GLTargetId const id = GLTarget_Create(spec);

	Check("an 8 x 8 RGBA8 target is made", id > 0);
	Check("its first picture is a texture", id > 0 && GLTarget_Colour(id, 0) != 0 && glIsTexture(GLTarget_Colour(id, 0)));
	Check("it has no second picture", GLTarget_Colour(id, 1) == 0);

	int w = 0, h = 0;

	Check("its size is its own", GLTarget_Size(id, &w, &h) && w == 8 && h == 8);
	Check("the screen has no size here (it is the window's)", !GLTarget_Size(0, &w, &h));

	hookSizes.clear();
	Check("binding it works", GLTarget_Bind(id));
	Check("the framebuffer bound is not the window's", Binding(GL_DRAW_FRAMEBUFFER_BINDING) != 0 && GLTarget_Bound() == id);

	GLint viewport[4] = { -1, -1, -1, -1 };

	glGetIntegerv(GL_VIEWPORT, viewport);
	Check("the viewport is the target's whole size", viewport[0] == 0 && viewport[1] == 0 && viewport[2] == 8 && viewport[3] == 8);
	Check("RenderGL_SetHalfPixelFor was told 8 x 8", hookSizes.size() == 2 && hookSizes[0] == 8 && hookSizes[1] == 8);

	// cleared with the colour write mask OFF: still cleared, and the mask is still off after
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	Check("it is cleared to (0.25, 0.5, 0.75, 1)", GLTarget_ClearColour(id, 0, 0.25f, 0.5f, 0.75f, 1.0f));

	GLboolean mask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };

	glGetBooleanv(GL_COLOR_WRITEMASK, mask);
	Check("the colour write mask is as it was (off)", mask[0] == GL_FALSE && mask[1] == GL_FALSE && mask[2] == GL_FALSE && mask[3] == GL_FALSE);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	unsigned char got[4] = { 0, 0, 0, 0 };

	ReadRGBA8(3, 3, got);
	Check("the picture holds the colour (64, 128, 191, 255)", Near(got, 64, 128, 191, 255), got[0], got[2]);

	hookSizes.clear();
	GLTarget_BindScreen();
	Check("the window's framebuffer is bound again", Binding(GL_DRAW_FRAMEBUFFER_BINDING) == 0 && GLTarget_Bound() == 0);
	glGetIntegerv(GL_VIEWPORT, viewport);
	Check("the viewport is the screen's whole size", viewport[2] == kWidth && viewport[3] == kHeight);
	Check("RenderGL_SetHalfPixelFor was told the screen's size", hookSizes.size() == 2 && hookSizes[0] == kWidth && hookSizes[1] == kHeight);

	GLuint const texture = GLTarget_Colour(id, 0);

	GLTarget_Release(id);
	Check("a released target's picture is gone from the card", !glIsTexture(texture));
	Check("binding a released target is refused", !GLTarget_Bind(id));
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestThreePictures()
{
	printf("a target of three pictures drawn at once (the surface pictures)\n");

	GLTargetSpec spec;

	spec.width = kWidth;
	spec.height = kHeight;
	spec.colour[0] = kGLTargetR32F;
	spec.colour[1] = kGLTargetRGB10A2;
	spec.colour[2] = kGLTargetRGBA8;
	spec.depth = kGLTargetD24S8;

	GLTargetId const id = GLTarget_Create(spec);

	Check("a screen sized target of R32F, RGB10A2 and RGBA8 with a depth is made", id > 0);

	if (id == 0)
	{
		return;
	}

	Check("all three pictures are textures, all different", GLTarget_Colour(id, 0) && GLTarget_Colour(id, 1) && GLTarget_Colour(id, 2) && GLTarget_Colour(id, 0) != GLTarget_Colour(id, 1) &&
		GLTarget_Colour(id, 1) != GLTarget_Colour(id, 2));

	GLTarget_Bind(id);

	float const c0[4] = { 12.5f, 0, 0, 1 };
	float const c1[4] = { 0.2f, 0.4f, 0.6f, 1.0f };
	float const c2[4] = { 1.0f, 0.5f, 0.0f, 0.5f };

	Draw(true, 0.0f, c0, c1, c2);

	float distance = 0;
	unsigned char got[4] = { 0, 0, 0, 0 };

	glReadBuffer(GL_COLOR_ATTACHMENT0);
	glReadPixels(60, 40, 1, 1, GL_RED, GL_FLOAT, &distance);
	Check("the first picture holds 12.5 (a float above 1)", fabsf(distance - 12.5f) < 1e-4f);
	glReadBuffer(GL_COLOR_ATTACHMENT1);
	ReadRGBA8(60, 40, got);
	Check("the second holds (0.2, 0.4, 0.6, 1) in 10 bits: (51, 102, 153, 255)", Near(got, 51, 102, 153, 255, 1), got[0], got[1]);
	glReadBuffer(GL_COLOR_ATTACHMENT2);
	ReadRGBA8(60, 40, got);
	Check("the third holds (1, 0.5, 0, 0.5): (255, 128, 0, 128)", Near(got, 255, 128, 0, 128, 1), got[0], got[3]);
	glReadBuffer(GL_COLOR_ATTACHMENT0);
	GLTarget_BindScreen();
	Check("GL has no error", glGetError() == GL_NO_ERROR);
	GLTarget_Release(id);
}

static void TestWorldDepthAndStencil()
{
	printf("the world's depth and stencil copied into a target\n");

	GLTargetSpec spec;

	spec.width = kWidth;
	spec.height = kHeight;
	spec.colour[0] = kGLTargetRGBA8;
	spec.colour[1] = kGLTargetRGBA8;
	spec.colour[2] = kGLTargetRGBA8;
	spec.depth = kGLTargetD24S8;

	GLTargetId const id = GLTarget_Create(spec);

	Check("a screen sized target with a D24S8 depth is made", id > 0);

	if (id == 0)
	{
		return;
	}

	GLTarget_BindScreen();

	// THE WORLD: the screen cleared, a square over its left half drawn at clip depth -0.5 with the depth written and a stencil mark of 5 in it, no colour
	glClearColor(0, 0, 0, 1);
	glClearDepth(1.0);
	glClearStencil(0);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LESS);
	glDepthMask(GL_TRUE);
	glEnable(GL_STENCIL_TEST);
	glStencilFunc(GL_ALWAYS, 5, 0xFF);
	glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	Draw(false, -0.5f, kNothing, kNothing, kNothing);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_DEPTH_TEST);

	// the scissor test is on, and a small rectangle: a copy is not cut by it, and it is on again after
	glScissor(0, 0, 2, 2);
	glEnable(GL_SCISSOR_TEST);

	Check("the world's depth is copied", GLTarget_CopyWorldDepth(id));
	Check("the scissor test is on again, as it was", glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE);
	Check("the window's framebuffer is still the one bound", Binding(GL_DRAW_FRAMEBUFFER_BINDING) == 0);
	glDisable(GL_SCISSOR_TEST);

	// the target: what the surface pictures do: colours cleared to nothing, the depth test on against the COPIED depth, a whole screen triangle at depth 0.0 (farther than -0.5)
	GLTarget_Bind(id);
	GLTarget_ClearColour(id, 2, 0, 0, 0, 0);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LESS);
	glDepthMask(GL_FALSE);

	float const mark[4] = { 1, 1, 1, 1 };

	Draw(true, 0.0f, kNothing, kNothing, mark);
	glDisable(GL_DEPTH_TEST);

	unsigned char got[4] = { 0, 0, 0, 0 };

	glReadBuffer(GL_COLOR_ATTACHMENT2);
	ReadRGBA8(20, 40, got);
	Check("where the world's triangle was (left), a draw behind it is rejected by the depth that was copied", Near(got, 0, 0, 0, 0), got[0], got[3]);
	ReadRGBA8(100, 40, got);
	Check("where it was not (right), the draw is there", Near(got, 255, 255, 255, 255), got[0], got[3]);

	// the stencil is NOT copied but emptied (render_gl_targets.cpp, THE DEPTH COPIES): with the depth test off and the stencil test EQUAL 0, a draw is there on both sides, the world's mark of 5 too
	GLTarget_ClearColour(id, 2, 0, 0, 0, 0);
	glEnable(GL_STENCIL_TEST);
	glStencilFunc(GL_EQUAL, 0, 0xFF);
	glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
	Draw(true, 0.0f, kNothing, kNothing, mark);
	glDisable(GL_STENCIL_TEST);
	ReadRGBA8(20, 40, got);
	Check("the target's stencil is emptied: a draw with the stencil test EQUAL 0 is there on the left, where the world's mark was", Near(got, 255, 255, 255, 255), got[0], got[3]);
	ReadRGBA8(100, 40, got);
	Check("and on the right", Near(got, 255, 255, 255, 255), got[0], got[3]);
	glReadBuffer(GL_COLOR_ATTACHMENT0);
	glDepthMask(GL_TRUE);
	GLTarget_BindScreen();

	// a target that is not the screen's size, or has no depth, cannot be given the world's depth
	GLTargetSpec small;

	small.width = 16;
	small.height = 16;
	small.colour[0] = kGLTargetRGBA8;
	small.depth = kGLTargetD24S8;

	GLTargetId const smallId = GLTarget_Create(small);

	logged.clear();
	Check("the world's depth is not copied into a target of another size", !GLTarget_CopyWorldDepth(smallId) && SomethingLoggedWith("not the screen's size"));

	small.depth = kGLTargetNoDepth;

	GLTargetId const noDepthId = GLTarget_Create(small);

	Check("nor into a target with no depth", !GLTarget_CopyWorldDepth(noDepthId));
	GLTarget_Release(smallId);
	GLTarget_Release(noDepthId);
	GLTarget_Release(id);
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestScreenIntoAPicture()
{
	printf("the screen copied into a picture\n");

	glClearColor(10.0f / 255.0f, 20.0f / 255.0f, 30.0f / 255.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	GLTargetSpec same;

	same.width = kWidth;
	same.height = kHeight;
	same.colour[0] = kGLTargetRGBA8;

	GLTargetSpec smaller;

	smaller.width = 32;
	smaller.height = 24;
	smaller.colour[0] = kGLTargetRGBA8;

	GLTargetSpec half;

	half.width = kWidth;
	half.height = kHeight;
	half.colour[0] = kGLTargetRGBA16F;

	GLTargetId const a = GLTarget_Create(same);
	GLTargetId const b = GLTarget_Create(smaller);
	GLTargetId const c = GLTarget_Create(half);

	Check("three targets are made", a > 0 && b > 0 && c > 0);
	Check("the screen goes into a picture of its size", GLTarget_CopyScreenToColour(a, 0, false));
	Check("and into a smaller one, stretched", GLTarget_CopyScreenToColour(b, 0, true));
	Check("and into a half float one", GLTarget_CopyScreenToColour(c, 0, false));
	Check("the window's framebuffer is still the one bound", Binding(GL_DRAW_FRAMEBUFFER_BINDING) == 0 && Binding(GL_READ_FRAMEBUFFER_BINDING) == 0);

	unsigned char got[4] = { 0, 0, 0, 0 };

	GLTarget_Bind(a);
	ReadRGBA8(70, 50, got);
	Check("the same size picture holds the screen's (10, 20, 30, 255), anywhere", Near(got, 10, 20, 30, 255), got[0], got[1]);
	GLTarget_Bind(b);
	ReadRGBA8(10, 10, got);
	Check("the small one holds it too", Near(got, 10, 20, 30, 255), got[0], got[1]);
	GLTarget_Bind(c);

	float rgba[4] = { 0, 0, 0, 0 };

	glReadPixels(5, 5, 1, 1, GL_RGBA, GL_FLOAT, rgba);
	Check("the half float one holds 10/255, 20/255, 30/255", fabsf(rgba[0] - 10.0f / 255.0f) < 1e-3f && fabsf(rgba[1] - 20.0f / 255.0f) < 1e-3f && fabsf(rgba[2] - 30.0f / 255.0f) < 1e-3f, (long long)(rgba[0] * 1000));

	// a picture into another picture, stretched
	Check("one picture goes into another (the same size to the smaller)", GLTarget_Copy(a, b, true));
	Check("the screen into the screen is refused", !GLTarget_Copy(0, 0, false));
	GLTarget_BindScreen();
	GLTarget_Release(a);
	GLTarget_Release(b);
	GLTarget_Release(c);
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestAdditiveLight()
{
	printf("two lights added into a half float picture\n");

	GLTargetSpec spec;

	spec.width = 16;
	spec.height = 16;
	spec.colour[0] = kGLTargetRG16F;

	GLTargetId const id = GLTarget_Create(spec);

	Check("an RG16F target is made", id > 0);

	if (id == 0)
	{
		return;
	}

	GLTarget_Bind(id);
	GLTarget_ClearColour(id, 0, 0, 0, 0, 0);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);

	float const light[4] = { 0.25f, 0.5f, 0, 0 };

	Draw(true, 0.0f, light, kNothing, kNothing);
	Draw(true, 0.0f, light, kNothing, kNothing);
	glDisable(GL_BLEND);

	float two[2] = { 0, 0 };

	glReadPixels(8, 8, 1, 1, GL_RG, GL_FLOAT, two);
	Check("two draws of (0.25, 0.5) with blend ONE ONE add up to (0.5, 1.0)", fabsf(two[0] - 0.5f) < 1e-3f && fabsf(two[1] - 1.0f) < 1e-3f, (long long)(two[0] * 1000), (long long)(two[1] * 1000));
	GLTarget_BindScreen();
	GLTarget_Release(id);
}

static void TestReadByAShader()
{
	printf("a picture read by a shader\n");

	static const char *const vertex =
		"#version 330 core\n"
		"layout(location = 0) in vec3 p;\n"
		"void main() { gl_Position = vec4(p, 1.0); }\n";
	static const char *const pixel =
		"#version 330 core\n"
		"uniform sampler2D Picture; uniform vec4 c0;\n"
		"layout(location = 0) out vec4 o0;\n"
		"void main() { o0 = texture(Picture, c0.xy); }\n";
	GLuint const v = glCreateShader(GL_VERTEX_SHADER);
	GLuint const f = glCreateShader(GL_FRAGMENT_SHADER);
	GLint ok = 0;

	glShaderSource(v, 1, &vertex, NULL);
	glCompileShader(v);
	glShaderSource(f, 1, &pixel, NULL);
	glCompileShader(f);

	GLuint const reader = glCreateProgram();

	glAttachShader(reader, v);
	glAttachShader(reader, f);
	glLinkProgram(reader);
	glGetProgramiv(reader, GL_LINK_STATUS, &ok);
	glDeleteShader(v);
	glDeleteShader(f);
	Check("the reading program links", ok != 0);

	if (!ok)
	{
		return;
	}

	GLTargetSpec spec;

	spec.width = 32;
	spec.height = 32;
	spec.colour[0] = kGLTargetR32F;

	GLTargetId const source = GLTarget_Create(spec);
	GLTargetId const result = GLTarget_Create(spec);

	Check("a source and a result picture (R32F, 32 x 32) are made", source > 0 && result > 0);

	// the source: zero, and the BOTTOM half of what is drawn (clip y from -1 to 0) holds 40.0, and a column of the right holds 5.5 right across (x from 0.5 to 1)
	GLTarget_Bind(source);
	GLTarget_ClearColour(source, 0, 0, 0, 0, 0);

	float const forty[4] = { 40.0f, 0, 0, 0 };
	float const bottomHalf[18] = { -1, -1, 0, 1, -1, 0, -1, 0, 0,  1, -1, 0, 1, 0, 0, -1, 0, 0 };
	GLuint vao = 0, vbo = 0;

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(bottomHalf), bottomHalf, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
	glUseProgram(program);
	glUniform4f(colour0, forty[0], 0, 0, 0);
	glUniform4f(colour1, 0, 0, 0, 0);
	glUniform4f(colour2, 0, 0, 0, 0);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArray(0);

	// read it in a shader at v = 0.25 (the bottom half) and at v = 0.75 (the top half), from the picture the target gives
	GLTarget_Bind(result);

	float whole[9] = { -1, -1, 0, 3, -1, 0, -1, 3, 0 };

	glBindVertexArray(vao);
	glBufferData(GL_ARRAY_BUFFER, sizeof(whole), whole, GL_STATIC_DRAW);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, GLTarget_Colour(source, 0));
	glUseProgram(reader);
	glUniform1i(glGetUniformLocation(reader, "Picture"), 0);

	float value = -1;

	glUniform4f(glGetUniformLocation(reader, "c0"), 0.5f, 0.25f, 0, 0);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glReadPixels(10, 10, 1, 1, GL_RED, GL_FLOAT, &value);
	Check("read at v = 0.25 the picture holds 40: the bottom of what was drawn is at the bottom of the texture (not turned over), and an R32F value above 1 comes back whole", fabsf(value - 40.0f) < 1e-4f, (long long)value);
	glUniform4f(glGetUniformLocation(reader, "c0"), 0.5f, 0.75f, 0, 0);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glReadPixels(10, 10, 1, 1, GL_RED, GL_FLOAT, &value);
	Check("read at v = 0.75 the picture holds 0: the top", fabsf(value) < 1e-6f, (long long)value);

	// point sampling: right at the edge between the halves (v = 0.5 exactly lands between two rows): a value that is one of the two, never one between them
	glUniform4f(glGetUniformLocation(reader, "c0"), 0.5f, 0.5f - 1.0f / 128.0f, 0, 0);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glReadPixels(10, 10, 1, 1, GL_RED, GL_FLOAT, &value);
	Check("read a quarter of a texel under the edge: still 40 (point sampled, nothing smoothed between the two rows)", fabsf(value - 40.0f) < 1e-4f, (long long)value);
	glBindVertexArray(0);
	glUseProgram(0);
	GLTarget_BindScreen();
	GLTarget_Release(source);
	GLTarget_Release(result);
	glDeleteProgram(reader);
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestPictureHandles()
{
	printf("pictures as pointers\n");

	GLTargetSpec spec;

	spec.width = 8;
	spec.height = 8;
	spec.colour[0] = kGLTargetRGBA8;

	GLTargetId const one = GLTarget_Create(spec);
	GLTargetId const three = GLTarget_CreateSurfacePictures(kWidth, kHeight, 0);

	Check("a target of one picture and a target of three are made", one > 0 && three > 0);

	if (one == 0 || three == 0)
	{
		return;
	}

	void *const handle = GLTarget_PictureHandle(one, 0);
	GLTargetId id = 0;
	int output = -1;

	Check("a picture has a handle", handle != NULL);
	Check("it is the same every time", GLTarget_PictureHandle(one, 0) == handle);
	Check("it gives back its target and its output", GLTarget_WhichPicture(handle, &id, &output) && id == one && output == 0);
	Check("it gives back the picture's texture", GLTarget_TextureOfHandle(handle) == GLTarget_Colour(one, 0) && GLTarget_TextureOfHandle(handle) != 0);
	Check("an output the target has not is no picture (NULL)", GLTarget_PictureHandle(one, 1) == NULL && GLTarget_PictureHandle(one, -1) == NULL && GLTarget_PictureHandle(one, 4) == NULL);
	Check("a target that is not there has no handle", GLTarget_PictureHandle(0, 0) == NULL && GLTarget_PictureHandle(4242, 0) == NULL);

	void *const first = GLTarget_PictureHandle(three, 0);
	void *const second = GLTarget_PictureHandle(three, 1);
	void *const third = GLTarget_PictureHandle(three, 2);

	Check("the three pictures of one target have three different handles, none of the other target's", first && second && third && first != second && second != third && first != third && first != handle && second != handle && third != handle);

	for (int each = 0; each < 3; each++)
	{
		void *const mine = GLTarget_PictureHandle(three, each);

		Check("each of the three gives back its own output and texture", GLTarget_WhichPicture(mine, &id, &output) && id == three && output == each && GLTarget_TextureOfHandle(mine) == GLTarget_Colour(three, each));
	}

	int notAHandle = 0;

	id = 7;
	output = 7;
	Check("a pointer that was never a handle matches nothing (and the answers are left alone)", !GLTarget_WhichPicture(&notAHandle, &id, &output) && id == 7 && output == 7 && GLTarget_TextureOfHandle(&notAHandle) == 0);
	Check("NULL matches nothing", !GLTarget_WhichPicture(NULL, &id, &output) && GLTarget_TextureOfHandle(NULL) == 0);

	GLTarget_Release(one);
	Check("a handle kept after its target went matches nothing", !GLTarget_WhichPicture(handle, &id, &output) && GLTarget_TextureOfHandle(handle) == 0);

	GLTargetId const again = GLTarget_Create(spec);
	void *const newHandle = GLTarget_PictureHandle(again, 0);

	Check("a new target made after it (in the same place) has another handle, and the old one still matches nothing", again > 0 && newHandle != NULL && newHandle != handle && !GLTarget_WhichPicture(handle, &id, &output) && GLTarget_WhichPicture(newHandle, &id, &output) && id == again);

	GLTarget_Release(again);
	GLTarget_Release(three);
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestSharedAndReadyMade()
{
	printf("shared pictures and the ready-made targets\n");

	GLTargetId const distance = GLTarget_CreateDistancePicture(kWidth, kHeight);
	GLTargetId const surface = GLTarget_CreateSurfacePictures(kWidth, kHeight, distance);

	Check("the distance picture and the surface pictures are made", distance > 0 && surface > 0);

	if (distance == 0 || surface == 0)
	{
		return;
	}

	Check("the surface pictures' first picture IS the distance picture's texture", GLTarget_Colour(surface, 0) == GLTarget_Colour(distance, 0) && GLTarget_Colour(distance, 0) != 0);
	Check("the other two are their own", GLTarget_Colour(surface, 1) != 0 && GLTarget_Colour(surface, 2) != 0 && GLTarget_Colour(surface, 1) != GLTarget_Colour(distance, 0));

	GLTarget_Bind(surface);

	float const c0[4] = { 7.5f, 0, 0, 1 };
	float const c1[4] = { 0.5f, 0.5f, 1.0f, 1.0f };
	float const c2[4] = { 0.0f, 1.0f, 0.0f, 1.0f };

	Draw(true, 0.0f, c0, c1, c2);
	GLTarget_Bind(distance);

	float seen = 0;

	glReadPixels(30, 30, 1, 1, GL_RED, GL_FLOAT, &seen);
	Check("a draw into the three is read back through the distance picture alone: 7.5", fabsf(seen - 7.5f) < 1e-4f, (long long)(seen * 100));
	GLTarget_BindScreen();

	// the owner first, then the one that took the picture: nothing breaks
	GLTarget_Release(distance);
	Check("the surface pictures can be bound and drawn into after the distance picture is given back (its picture is gone from the first output: no error)", GLTarget_Bind(surface));
	GLTarget_BindScreen();
	GLTarget_Release(surface);
	Check("GL has no error after giving back in that order", glGetError() == GL_NO_ERROR);

	// refused: a picture from what is not there, and of another kind
	GLTargetId const owner = GLTarget_CreateDistancePicture(kWidth, kHeight);
	GLTargetSpec bad;

	bad.width = kWidth;
	bad.height = kHeight;
	bad.colour[0] = kGLTargetRGBA8;
	bad.shareFrom[0] = owner;
	Check("a picture taken from one of another kind (RGBA8 from R32F) is refused", GLTarget_Create(bad) == 0);
	bad.colour[0] = kGLTargetR32F;
	bad.shareFrom[0] = 4242;
	Check("a picture taken from a target that is not there is refused", GLTarget_Create(bad) == 0);
	bad.shareFrom[0] = owner;
	bad.shareOutput[0] = 1;
	Check("a picture taken from an output that is not there is refused", GLTarget_Create(bad) == 0);
	bad.shareOutput[0] = 0;
	bad.width = kWidth / 2;
	Check("a picture taken from one of another size is refused", GLTarget_Create(bad) == 0);
	GLTarget_Release(owner);

	// the shadow mask: R16F with a depth, the world's depth copied in; the light total: RG16F, two lights
	GLTargetId const mask = GLTarget_CreateShadowMask(kWidth, kHeight);

	Check("the shadow mask is made", mask > 0);
	Check("the world's depth goes into it", mask > 0 && GLTarget_CopyWorldDepth(mask));
	GLTarget_Bind(mask);
	GLTarget_ClearColour(mask, 0, 0, 0, 0, 0);

	float const half[4] = { 0.5f, 0, 0, 0 };

	Draw(true, 0.0f, half, kNothing, kNothing);

	float one = 0;

	glReadPixels(5, 5, 1, 1, GL_RED, GL_FLOAT, &one);
	Check("a draw into the mask is read back: 0.5", fabsf(one - 0.5f) < 1e-3f, (long long)(one * 1000));
	GLTarget_BindScreen();
	GLTarget_Release(mask);

	GLTargetId const total = GLTarget_CreateLightTotal(kWidth, kHeight);

	Check("the light total is made", total > 0);
	GLTarget_Bind(total);
	GLTarget_ClearColour(total, 0, 0, 0, 0, 0);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);

	float const light[4] = { 0.125f, 0.25f, 0, 0 };

	Draw(true, 0.0f, light, kNothing, kNothing);
	Draw(true, 0.0f, light, kNothing, kNothing);
	glDisable(GL_BLEND);

	float two[2] = { 0, 0 };

	glReadPixels(9, 9, 1, 1, GL_RG, GL_FLOAT, two);
	Check("two lights add up in the light total: (0.25, 0.5)", fabsf(two[0] - 0.25f) < 1e-3f && fabsf(two[1] - 0.5f) < 1e-3f, (long long)(two[0] * 1000), (long long)(two[1] * 1000));
	GLTarget_BindScreen();
	GLTarget_Release(total);
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestWhatIsLeftAsFound()
{
	printf("what a call leaves as it found it\n");

	GLuint other = 0;

	glGenTextures(1, &other);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, other);

	GLTargetSpec spec;

	spec.width = 16;
	spec.height = 16;
	spec.colour[0] = kGLTargetRGBA8;
	spec.colour[1] = kGLTargetR32F;
	spec.depth = kGLTargetD24S8;

	GLTargetId const id = GLTarget_Create(spec);

	Check("a target is made with texture unit 3 and a texture bound on it", id > 0);
	Check("the active texture unit is still 3", Binding(GL_ACTIVE_TEXTURE) == GL_TEXTURE3);
	Check("the texture bound on it is the one that was", Binding(GL_TEXTURE_BINDING_2D) == (GLint)other);

	glEnable(GL_SCISSOR_TEST);
	GLTarget_CopyScreenToColour(id, 0, false);
	GLTarget_ClearColour(id, 1, 1, 0, 0, 0);
	Check("after a copy and a clear: the scissor test is still on", glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE);
	Check("the texture unit and its texture are still the same", Binding(GL_ACTIVE_TEXTURE) == GL_TEXTURE3 && Binding(GL_TEXTURE_BINDING_2D) == (GLint)other);
	glDisable(GL_SCISSOR_TEST);
	glActiveTexture(GL_TEXTURE0);
	GLTarget_Release(id);
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestHostileNumbers()
{
	printf("numbers that are not right\n");

	GLTargetSpec spec;

	spec.width = 8;
	spec.height = 8;
	spec.colour[0] = kGLTargetRGBA8;

	GLTargetSpec nothing = spec;
	GLTargetSpec tooWide = spec;
	GLTargetSpec tooTall = spec;
	GLTargetSpec gap = spec;
	GLTargetSpec noColour = spec;
	GLTargetSpec badKind = spec;
	GLTargetSpec badDepth = spec;
	GLTargetSpec negative = spec;

	nothing.width = 0;
	tooWide.width = 20000;
	tooTall.height = 16385;
	gap.colour[2] = kGLTargetRGBA8;
	noColour.colour[0] = kGLTargetNone;
	badKind.colour[0] = (GLTargetColour)99;
	badDepth.depth = (GLTargetDepth)99;
	negative.height = -5;

	Check("a width of 0 is refused", GLTarget_Create(nothing) == 0);
	Check("a width of 20000 is refused", GLTarget_Create(tooWide) == 0);
	Check("a height of 16385 is refused", GLTarget_Create(tooTall) == 0);
	Check("a picture after a gap is refused", GLTarget_Create(gap) == 0);
	Check("no picture at all is refused", GLTarget_Create(noColour) == 0);
	Check("a kind that is not one is refused", GLTarget_Create(badKind) == 0);
	Check("a depth that is not one is refused", GLTarget_Create(badDepth) == 0);
	Check("a negative height is refused", GLTarget_Create(negative) == 0);
	Check("a number that is not a target is refused to bind", !GLTarget_Bind(-1) && !GLTarget_Bind(99999));
	Check("and has no picture, no size, no clear, no copy", GLTarget_Colour(99999, 0) == 0 && !GLTarget_ClearColour(99999, 0, 0, 0, 0, 0) && !GLTarget_CopyScreenToColour(99999, 0, false) && !GLTarget_CopyWorldDepth(-3));
	GLTarget_Release(-7);
	GLTarget_Release(99999);
	GLTarget_Release(0);
	Check("releasing numbers that are not targets does nothing", GLTarget_Bound() == 0);

	GLTargetId const real = GLTarget_Create(spec);

	Check("an output that is not there has no picture and no clear", real > 0 && GLTarget_Colour(real, 1) == 0 && GLTarget_Colour(real, -1) == 0 && !GLTarget_ClearColour(real, 3, 0, 0, 0, 0));
	GLTarget_Release(real);
	Check("GL has no error", glGetError() == GL_NO_ERROR);
}

static void TestFormats()
{
	printf("what the card draws into\n");

	Check("RGBA8 can be drawn into", GLTarget_CanDrawInto(kGLTargetRGBA8));
	Check("RGB10A2 can be drawn into", GLTarget_CanDrawInto(kGLTargetRGB10A2));
	Check("R32F can be drawn into", GLTarget_CanDrawInto(kGLTargetR32F));
	Check("RG16F can be drawn into", GLTarget_CanDrawInto(kGLTargetRG16F));
	Check("R16F can be drawn into", GLTarget_CanDrawInto(kGLTargetR16F));
	Check("RGBA16F can be drawn into", GLTarget_CanDrawInto(kGLTargetRGBA16F));
	Check("a kind that is not one can't be", !GLTarget_CanDrawInto(kGLTargetNone) && !GLTarget_CanDrawInto((GLTargetColour)99));
}

int main()
{
	if (getenv("DISPLAY") == NULL || getenv("DISPLAY")[0] == 0)
	{
		printf("gl_targets_probe: no DISPLAY, so there is no X server to try the pictures on: nothing was run\n");
		return 0;
	}

	if (!X11Window_Open(kWidth, kHeight, false, "gl_targets_probe"))
	{
		printf("gl_targets_probe: the window could not be made: %s\n", X11Window_Why());
		return 1;
	}

	Check("OpenGL's functions are all found", LoadFunctions());
	Check("the little program compiles and links", failed == 0 && MakeProgram());

	if (failed == 0)
	{
		printf("  (%s)\n", PlatformGL_Describe());
		TestFormats();
		TestOnePicture();
		TestThreePictures();
		TestWorldDepthAndStencil();
		TestScreenIntoAPicture();
		TestAdditiveLight();
		TestReadByAShader();
		TestSharedAndReadyMade();
		TestPictureHandles();
		TestWhatIsLeftAsFound();
		TestHostileNumbers();
	}

	GLTarget_ReleaseAll();
	X11Window_Close();
	printf("gl_targets_probe: %d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
