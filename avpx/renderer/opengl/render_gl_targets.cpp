// render_gl_targets.cpp: pictures the OpenGL renderer draws INTO, and back to the screen (written 2026-12-15 for the AvP port). render_gl_targets.h says what and why.
//
// HOW IT IS BUILT. A target is one OpenGL framebuffer object with up to 4 colour pictures (textures, so a pass can read them) and perhaps a depth (a renderbuffer, which nothing reads).
// The screen is the window's own framebuffer, number 0, and is never changed: every call that touches the screen's framebuffer puts back the bindings it found.
//
// WHAT IT LEAVES AS IT FOUND IT. The renderer (render_gl.cpp) keeps its own record of the card's settings, and a call here that changed one behind its back would be a bug that shows far
// away. So each call that must change a setting (the texture bound, the framebuffers bound, the draw and read buffers, the scissor test, the colour write mask) reads what was set and puts it
// back before it returns. The two things a bind changes ON PURPOSE are the framebuffer and the viewport, as Direct3D's SetRenderTarget changes them (it sets the viewport to the whole of the
// new target).

#include "render_gl_targets.h"

#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "platform_gl.h"
#include "render_gl_surface.h"   // RenderGL_SetHalfPixelFor: the size of the surface drawn on
#include "render_gl_binds_watch.h"   // the renderer remembers what it has bound: a call of this file that binds says so
#include "logstring.h"

#include <string.h>
#include <deque>
#include <string>
#include <vector>

// The OpenGL functions this file calls, looked up once by name through the window (PlatformGL_ProcAddress), as render_gl.cpp does for its own
#define AVP_TARGET_GL_FUNCTIONS(X) \
	X(PFNGLGETINTEGERVPROC, GetIntegerv) \
	X(PFNGLGETBOOLEANVPROC, GetBooleanv) \
	X(PFNGLGETERRORPROC, GetError) \
	X(PFNGLISENABLEDPROC, IsEnabled) \
	X(PFNGLENABLEPROC, Enable) \
	X(PFNGLDISABLEPROC, Disable) \
	X(PFNGLVIEWPORTPROC, Viewport) \
	X(PFNGLCOLORMASKPROC, ColorMask) \
	X(PFNGLGENTEXTURESPROC, GenTextures) \
	X(PFNGLDELETETEXTURESPROC, DeleteTextures) \
	X(PFNGLACTIVETEXTUREPROC, ActiveTexture) \
	X(PFNGLBINDTEXTUREPROC, BindTexture) \
	X(PFNGLTEXIMAGE2DPROC, TexImage2D) \
	X(PFNGLTEXPARAMETERIPROC, TexParameteri) \
	X(PFNGLBINDBUFFERPROC, BindBuffer) \
	X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
	X(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers) \
	X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) \
	X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
	X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer) \
	X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) \
	X(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers) \
	X(PFNGLDELETERENDERBUFFERSPROC, DeleteRenderbuffers) \
	X(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer) \
	X(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage) \
	X(PFNGLDRAWBUFFERSPROC, DrawBuffers) \
	X(PFNGLREADBUFFERPROC, ReadBuffer) \
	X(PFNGLBLITFRAMEBUFFERPROC, BlitFramebuffer) \
	X(PFNGLCLEARBUFFERFVPROC, ClearBufferfv) \
	X(PFNGLCLEARBUFFERIVPROC, ClearBufferiv) \
	X(PFNGLSTENCILMASKSEPARATEPROC, StencilMaskSeparate)

// What the targets keep for themselves: the OpenGL functions they call, the list of targets, the pictures' handles, the target bound now and which kinds of picture the card can draw into
namespace
{
	// The OpenGL functions this file calls, found by name
	struct GLFunctions
	{
#define AVP_TARGET_GL_MEMBER(type, name) type name;
		AVP_TARGET_GL_FUNCTIONS(AVP_TARGET_GL_MEMBER)
#undef AVP_TARGET_GL_MEMBER
	};

	// The functions, filled in by EnsureFunctions
	GLFunctions gl;
	// Whether the functions were looked for (once a run)
	bool functionsTried = false;
	// Whether every one of them was found
	bool functionsFound = false;

	// Finds the functions once a window is there, wraps the ones that bind or let go so the renderer forgets what it had bound, and says in the log which is missing when one is. False for good then.
	bool EnsureFunctions()
	{
		if (functionsTried)
		{
			return functionsFound;
		}

		functionsTried = true;

		if (!PlatformGL_IsReady())
		{
			functionsTried = false;   // no context yet: ask again later
			return false;
		}

		std::string missing;

#define AVP_TARGET_GL_LOAD(type, name) \
		{ \
			void *const address = PlatformGL_ProcAddress("gl" #name); \
			gl.name = reinterpret_cast<type>(address); \
			if (!address) \
			{ \
				missing += " gl" #name; \
			} \
		}
		AVP_TARGET_GL_FUNCTIONS(AVP_TARGET_GL_LOAD)
#undef AVP_TARGET_GL_LOAD

		if (missing.empty())
		{
			// every call that binds or lets go of what the renderer may have bound (render_gl_binds.h)
			RENDERGL_WATCH_BINDS(gl, ActiveTexture)
			RENDERGL_WATCH_BINDS(gl, BindTexture)
			RENDERGL_WATCH_BINDS(gl, BindBuffer)
			RENDERGL_WATCH_BINDS(gl, DeleteTextures)
		}

		functionsFound = missing.empty();

		if (!functionsFound)
		{
			LogString("framebuffers: this OpenGL has no" + missing + ", so no picture can be drawn into");
		}

		return functionsFound;
	}

	// What each kind of colour picture is made of: OpenGL's inside format, the format and type of the zeros it is first filled with, and how many bytes a pixel takes
	struct KindInfo
	{
		GLenum inside;
		GLenum format;
		GLenum type;
		int bytesAPixel;
		const char *name;
	};

	// What a kind of colour picture is made of; NULL for a kind that is none or not one
	KindInfo const *InfoOf(GLTargetColour kind)
	{
		static KindInfo const rgba8 = { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 4, "RGBA8" };
		static KindInfo const rgb10a2 = { GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, 4, "RGB10A2" };
		static KindInfo const r32f = { GL_R32F, GL_RED, GL_FLOAT, 4, "R32F" };
		static KindInfo const rg16f = { GL_RG16F, GL_RG, GL_HALF_FLOAT, 4, "RG16F" };
		static KindInfo const r16f = { GL_R16F, GL_RED, GL_HALF_FLOAT, 2, "R16F" };
		static KindInfo const rgba16f = { GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, 8, "RGBA16F" };

		switch (kind)
		{
			case kGLTargetRGBA8: return &rgba8;
			case kGLTargetRGB10A2: return &rgb10a2;
			case kGLTargetR32F: return &r32f;
			case kGLTargetRG16F: return &rg16f;
			case kGLTargetR16F: return &r16f;
			case kGLTargetRGBA16F: return &rgba16f;
			default: return NULL;
		}
	}

	// One target: its size, its framebuffer, up to four colour pictures (and whether each is its own or another target's), an optional depth and the handle each picture is given out by
	struct Target
	{
		bool used = false;
		int width = 0;
		int height = 0;
		GLuint framebuffer = 0;
		GLuint colour[kGLTargetMostColours] = { 0, 0, 0, 0 };
		int colourCount = 0;
		GLuint depth = 0;            // a renderbuffer, or 0
		GLTargetDepth depthKind = kGLTargetNoDepth;
		GLTargetColour kind[kGLTargetMostColours] = { kGLTargetNone, kGLTargetNone, kGLTargetNone, kGLTargetNone };
		int *handles[kGLTargetMostColours] = { NULL, NULL, NULL, NULL };   // the pictures' handles (GLTarget_PictureHandle): each is a place in handlePool, which is never given out twice
		bool owns[kGLTargetMostColours] = { true, true, true, true };   // false: the picture is another target's (shared), and is not given back with this one
	};

	std::vector<Target> targets;   // the target numbered n is targets[n - 1]

	// The places the pictures' handles point at. A deque, so a place never moves when more are made, and one is never used for a second picture, so a handle kept after its target went
	// matches nothing (a number in a vector that was given out again would match a picture that is not the one it was given for).
	std::deque<int> handlePool;
	// The target drawn into now; 0 is the screen
	GLTargetId bound = 0;
	int canDraw[7] = { -1, -1, -1, -1, -1, -1, -1 };   // by GLTargetColour: -1 not tried, 0 no, 1 yes

	// The target of this number, or NULL for 0, a number past the list or a target given back
	Target *Get(GLTargetId id)
	{
		if (id < 1 || (size_t)id > targets.size() || !targets[(size_t)id - 1].used)
		{
			return NULL;
		}

		return &targets[(size_t)id - 1];
	}

	// What a call found set, to put back (see the top of this file)
	struct Saved
	{
		GLint activeTexture = 0;
		GLint texture = 0;
		GLint unpackBuffer = 0;
		GLint drawFramebuffer = 0;
		GLint readFramebuffer = 0;
		GLint renderbuffer = 0;
		GLint readBuffer = 0;
		GLboolean scissor = GL_FALSE;
		GLboolean colourMask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
	};

	// Reads the texture, buffer and framebuffer bindings a call changes into saved, and makes texture unit 0 the active one
	void SaveTheBindings(Saved *saved)
	{
		gl.GetIntegerv(GL_ACTIVE_TEXTURE, &saved->activeTexture);
		gl.ActiveTexture(GL_TEXTURE0);
		gl.GetIntegerv(GL_TEXTURE_BINDING_2D, &saved->texture);
		gl.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &saved->unpackBuffer);
		gl.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &saved->drawFramebuffer);
		gl.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &saved->readFramebuffer);
		gl.GetIntegerv(GL_RENDERBUFFER_BINDING, &saved->renderbuffer);
	}

	// Puts back what SaveTheBindings read
	void PutTheBindingsBack(const Saved &saved)
	{
		gl.BindTexture(GL_TEXTURE_2D, (GLuint)saved.texture);
		gl.ActiveTexture((GLenum)saved.activeTexture);
		gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)saved.unpackBuffer);
		gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)saved.drawFramebuffer);
		gl.BindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)saved.readFramebuffer);
		gl.BindRenderbuffer(GL_RENDERBUFFER, (GLuint)saved.renderbuffer);
	}

	// The error flag starts empty for what a call does, so an error is its own and not an older one's. (A pass that watches the flag for its own
	// errors finds it as empty as it would have been. Nothing in the game reads it between calls.)
	void EmptyTheErrors()
	{
		for (int i = 0; i < 8 && gl.GetError() != GL_NO_ERROR; i++)
		{
		}
	}

	// True when the card reported an error since the last look (up to 8 are read, so the flag is left empty)
	bool WentWrong()
	{
		bool wrong = false;

		for (int i = 0; i < 8 && gl.GetError() != GL_NO_ERROR; i++)
		{
			wrong = true;
		}

		return wrong;
	}

	// Lets every OpenGL object of the target go (its pictures that are its own, its depth, its framebuffer) and makes the target empty
	void GiveTheStorageBack(Target *target)
	{
		for (int each = 0; each < kGLTargetMostColours; each++)
		{
			if (target->colour[each] != 0 && target->owns[each])
			{
				gl.DeleteTextures(1, &target->colour[each]);
			}

			target->colour[each] = 0;
		}

		if (target->depth != 0)
		{
			gl.DeleteRenderbuffers(1, &target->depth);
			target->depth = 0;
		}

		if (target->framebuffer != 0)
		{
			gl.DeleteFramebuffers(1, &target->framebuffer);
			target->framebuffer = 0;
		}

		*target = Target();
	}

	// The surface drawn on has changed size: the renderer's vertex shaders move each corner by Direct3D's half pixel of THAT surface (render_gl_surface.h)
	void TellTheSize(int width, int height)
	{
		RenderGL_SetHalfPixelFor(width, height);
	}

	// A copy's scissor: the test is off while the copy runs, and on again if it was on. (glBlitFramebuffer is cut by it, which no Direct3D copy is.)
	void ScissorOffForACopy(Saved *saved)
	{
		saved->scissor = gl.IsEnabled(GL_SCISSOR_TEST);

		if (saved->scissor)
		{
			gl.Disable(GL_SCISSOR_TEST);
		}
	}

	// Turns the scissor test back on after a copy, if it was on
	void ScissorBackAfterACopy(const Saved &saved)
	{
		if (saved.scissor)
		{
			gl.Enable(GL_SCISSOR_TEST);
		}
	}

	// The window's size; false with no window or a size under 1
	bool ScreenSize(int *width, int *height)
	{
		return PlatformGL_Size(width, height) && *width > 0 && *height > 0;
	}
}

// Makes a target as the spec says: the framebuffer, each colour picture filled with zeros, the depth, and a handle for each picture. 0, and the log says why, for a size that is not one, a kind the card cannot draw into, a picture taken from a target that does not match, or no room.
GLTargetId GLTarget_Create(const GLTargetSpec &spec)
{
	if (!EnsureFunctions())
	{
		return 0;
	}

	// what was asked, held to what a picture can be
	GLint mostSide = 0, mostRenderbuffer = 0, mostDrawBuffers = 0;

	gl.GetIntegerv(GL_MAX_TEXTURE_SIZE, &mostSide);
	gl.GetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &mostRenderbuffer);
	gl.GetIntegerv(GL_MAX_DRAW_BUFFERS, &mostDrawBuffers);

	GLint const most = mostSide < mostRenderbuffer ? mostSide : mostRenderbuffer;
	int count = 0;

	while (count < kGLTargetMostColours && spec.colour[count] != kGLTargetNone)
	{
		count++;
	}

	for (int after = count; after < kGLTargetMostColours; after++)
	{
		if (spec.colour[after] != kGLTargetNone)
		{
			LogString("framebuffers: a target with a picture after an output that has none is not made");
			return 0;
		}
	}

	if (spec.width < 1 || spec.height < 1 || spec.width > 16384 || spec.height > 16384 || spec.width > most || spec.height > most || count < 1 || count > mostDrawBuffers)
	{
		LogString("framebuffers: a target of " + std::to_string(spec.width) + " x " + std::to_string(spec.height) + " with " + std::to_string(count) + " pictures is not made (this card draws into at most " + std::to_string(most) +
			" a side and " + std::to_string(mostDrawBuffers) + " pictures at once)");
		return 0;
	}

	for (int each = 0; each < count; each++)
	{
		if (InfoOf(spec.colour[each]) == NULL)
		{
			LogString("framebuffers: a target with a picture of a kind that is not one is not made");
			return 0;
		}
	}

	if (spec.depth != kGLTargetNoDepth && spec.depth != kGLTargetD24S8 && spec.depth != kGLTargetD24X8)
	{
		LogString("framebuffers: a target with a depth of a kind that is not one is not made");
		return 0;
	}

	// a picture taken from another target has to be one of its pictures, of the same kind and size
	for (int each = 0; each < count; each++)
	{
		if (spec.shareFrom[each] == 0)
		{
			continue;
		}

		Target const *const owner = Get(spec.shareFrom[each]);

		if (owner == NULL || spec.shareOutput[each] < 0 || spec.shareOutput[each] >= owner->colourCount || owner->kind[spec.shareOutput[each]] != spec.colour[each] ||
			owner->width != spec.width || owner->height != spec.height)
		{
			LogString("framebuffers: a target is not made: its picture " + std::to_string(each) + " is taken from a target's picture that is not there, or is not the same kind and size");
			return 0;
		}
	}

	Saved saved;
	Target made;

	SaveTheBindings(&saved);
	EmptyTheErrors();
	made.width = spec.width;
	made.height = spec.height;
	made.colourCount = count;
	made.depthKind = spec.depth;

	// the pictures: each a texture, filled with zeros
	size_t biggest = 0;

	for (int each = 0; each < count; each++)
	{
		made.kind[each] = spec.colour[each];
		handlePool.push_back(0);
		made.handles[each] = &handlePool.back();

		if (spec.shareFrom[each] != 0)
		{
			made.colour[each] = Get(spec.shareFrom[each])->colour[spec.shareOutput[each]];
			made.owns[each] = false;
			continue;
		}

		size_t const rowBytes = (size_t)spec.width * (size_t)InfoOf(spec.colour[each])->bytesAPixel + 8;   // a row, with room for the rows' own padding

		biggest = rowBytes * (size_t)spec.height > biggest ? rowBytes * (size_t)spec.height : biggest;
	}

	std::vector<unsigned char> zeros(biggest, 0);

	gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

	std::string problem;

	for (int each = 0; each < count && problem.empty(); each++)
	{
		if (!made.owns[each])
		{
			continue;
		}

		KindInfo const *const info = InfoOf(spec.colour[each]);

		gl.GenTextures(1, &made.colour[each]);
		gl.BindTexture(GL_TEXTURE_2D, made.colour[each]);
		gl.TexImage2D(GL_TEXTURE_2D, 0, (GLint)info->inside, spec.width, spec.height, 0, info->format, info->type, zeros.data());
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);

		if (WentWrong())
		{
			problem = std::string("the card would not make a ") + info->name + " picture of that size";
		}
	}

	// the depth: a renderbuffer
	if (problem.empty() && spec.depth != kGLTargetNoDepth)
	{
		gl.GenRenderbuffers(1, &made.depth);
		gl.BindRenderbuffer(GL_RENDERBUFFER, made.depth);
		gl.RenderbufferStorage(GL_RENDERBUFFER, spec.depth == kGLTargetD24S8 ? GL_DEPTH24_STENCIL8 : GL_DEPTH_COMPONENT24, spec.width, spec.height);

		if (WentWrong())
		{
			problem = "the card would not make a depth of that size";
		}
	}

	// the framebuffer, with them on it
	if (problem.empty())
	{
		GLenum buffers[kGLTargetMostColours];

		gl.GenFramebuffers(1, &made.framebuffer);
		gl.BindFramebuffer(GL_FRAMEBUFFER, made.framebuffer);

		for (int each = 0; each < count; each++)
		{
			gl.FramebufferTexture2D(GL_FRAMEBUFFER, (GLenum)(GL_COLOR_ATTACHMENT0 + each), GL_TEXTURE_2D, made.colour[each], 0);
			buffers[each] = (GLenum)(GL_COLOR_ATTACHMENT0 + each);
		}

		if (spec.depth != kGLTargetNoDepth)
		{
			gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, spec.depth == kGLTargetD24S8 ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, made.depth);
		}

		gl.DrawBuffers(count, buffers);
		gl.ReadBuffer(GL_COLOR_ATTACHMENT0);

		GLenum const status = gl.CheckFramebufferStatus(GL_FRAMEBUFFER);

		if (status != GL_FRAMEBUFFER_COMPLETE || WentWrong())
		{
			problem = "the card says the pictures can't be drawn into together (status " + std::to_string((unsigned)status) + ")";
		}
	}

	PutTheBindingsBack(saved);

	if (!problem.empty())
	{
		LogString("framebuffers: a target of " + std::to_string(spec.width) + " x " + std::to_string(spec.height) + " is not made: " + problem);
		GiveTheStorageBack(&made);
		return 0;
	}

	made.used = true;

	for (size_t slot = 0; slot < targets.size(); slot++)
	{
		if (!targets[slot].used)
		{
			targets[slot] = made;
			return (GLTargetId)(slot + 1);
		}
	}

	targets.push_back(made);
	return (GLTargetId)targets.size();
}

// The distance picture's target: one R32F picture and an own depth with stencil
GLTargetId GLTarget_CreateDistancePicture(int width, int height)
{
	GLTargetSpec spec;

	spec.width = width;
	spec.height = height;
	spec.colour[0] = kGLTargetR32F;
	spec.depth = kGLTargetD24S8;
	return GLTarget_Create(spec);
}

// The surface pictures' target: distance, normals and colour with an own depth; the distance is taken from distancePicture's output 0 when one is given, else made new
GLTargetId GLTarget_CreateSurfacePictures(int width, int height, GLTargetId distancePicture)
{
	GLTargetSpec spec;

	spec.width = width;
	spec.height = height;
	spec.colour[0] = kGLTargetR32F;
	spec.colour[1] = GLTarget_CanDrawInto(kGLTargetRGB10A2) ? kGLTargetRGB10A2 : kGLTargetRGBA8;
	spec.colour[2] = kGLTargetRGBA8;
	spec.depth = kGLTargetD24S8;

	if (distancePicture != 0)
	{
		spec.shareFrom[0] = distancePicture;
		spec.shareOutput[0] = 0;
	}

	if (spec.colour[1] == kGLTargetRGBA8)
	{
		LogString("framebuffers: the surface pictures' normals are RGBA8: this card can't draw into RGB10A2");
	}

	return GLTarget_Create(spec);
}

// The shadow mask's target: one R16F picture (RGBA16F when the card cannot draw into R16F) and an own depth with stencil
GLTargetId GLTarget_CreateShadowMask(int width, int height)
{
	GLTargetSpec spec;

	spec.width = width;
	spec.height = height;
	spec.colour[0] = GLTarget_CanDrawInto(kGLTargetR16F) ? kGLTargetR16F : kGLTargetRGBA16F;
	spec.depth = kGLTargetD24S8;
	return GLTarget_Create(spec);
}

// The light total's target: one RG16F picture (RGBA16F when the card cannot draw into RG16F) and no depth
GLTargetId GLTarget_CreateLightTotal(int width, int height)
{
	GLTargetSpec spec;

	spec.width = width;
	spec.height = height;
	spec.colour[0] = GLTarget_CanDrawInto(kGLTargetRG16F) ? kGLTargetRG16F : kGLTargetRGBA16F;
	return GLTarget_Create(spec);
}

// Whether a picture of this kind can be drawn into on this card: found by making a 4 x 4 target of it once, and the answer kept (the log says once when it cannot)
bool GLTarget_CanDrawInto(GLTargetColour kind)
{
	if (InfoOf(kind) == NULL)
	{
		return false;
	}

	if (!EnsureFunctions())
	{
		return false;
	}

	if (canDraw[(int)kind] < 0)
	{
		GLTargetSpec test;

		test.width = 4;
		test.height = 4;
		test.colour[0] = kind;

		GLTargetId const id = GLTarget_Create(test);

		canDraw[(int)kind] = id != 0 ? 1 : 0;

		if (id != 0)
		{
			GLTarget_Release(id);
		}
		else
		{
			LogString(std::string("framebuffers: this card can't draw into a ") + InfoOf(kind)->name + " picture");
		}
	}

	return canDraw[(int)kind] == 1;
}

// Gives one target back: binds the screen first if it is the one bound, lets its OpenGL objects go and frees its place on the list
void GLTarget_Release(GLTargetId id)
{
	Target *const target = Get(id);

	if (target == NULL || !EnsureFunctions())
	{
		return;
	}

	if (bound == id)
	{
		GLTarget_BindScreen();
	}

	GiveTheStorageBack(target);
}

// Gives every target back and binds the screen again
void GLTarget_ReleaseAll(void)
{
	if (!EnsureFunctions())
	{
		targets.clear();
		bound = 0;
		return;
	}

	GLTarget_BindScreen();

	for (Target &target : targets)
	{
		if (target.used)
		{
			GiveTheStorageBack(&target);
		}
	}

	targets.clear();
}

// Draws into this target from now on: binds its framebuffer, sets the viewport to its whole size and tells the half-pixel shift that size. Target 0 is the screen. False for a number that is not a target.
bool GLTarget_Bind(GLTargetId id)
{
	if (id == 0)
	{
		GLTarget_BindScreen();
		return true;
	}

	Target *const target = Get(id);

	if (target == NULL || !EnsureFunctions())
	{
		return false;
	}

	gl.BindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
	gl.Viewport(0, 0, target->width, target->height);
	bound = id;
	TellTheSize(target->width, target->height);
	return true;
}

// Draws into the screen again: the window's framebuffer, its back buffer, a viewport of the whole window
void GLTarget_BindScreen(void)
{
	if (!EnsureFunctions())
	{
		bound = 0;
		return;
	}

	GLenum const back = GL_BACK;
	int width = 0, height = 0;

	gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
	gl.DrawBuffers(1, &back);
	bound = 0;

	if (ScreenSize(&width, &height))
	{
		gl.Viewport(0, 0, width, height);
		TellTheSize(width, height);
	}
}

// The target bound now; 0 for the screen
GLTargetId GLTarget_Bound(void)
{
	return bound;
}

// The picture of an output as a pointer that stays the same while the target lives; NULL for a number that is not a target or an output with no picture
void *GLTarget_PictureHandle(GLTargetId id, int output)
{
	Target *const target = Get(id);

	if (target == NULL || output < 0 || output >= target->colourCount)
	{
		return NULL;
	}

	return target->handles[output];
}

// Which target and output a pointer made by GLTarget_PictureHandle stands for. False for a pointer that is not one of ours or whose target has gone.
bool GLTarget_WhichPicture(const void *handle, GLTargetId *id, int *output)
{
	for (size_t slot = 0; slot < targets.size(); slot++)
	{
		Target const &target = targets[slot];

		if (!target.used)
		{
			continue;
		}

		for (int each = 0; each < target.colourCount; each++)
		{
			if (handle != NULL && handle == target.handles[each])
			{
				*id = (GLTargetId)(slot + 1);
				*output = each;
				return true;
			}
		}
	}

	return false;
}

// The OpenGL texture of a pointer made by GLTarget_PictureHandle; 0 for a pointer that is not one of ours
unsigned int GLTarget_TextureOfHandle(const void *handle)
{
	GLTargetId id = 0;
	int output = 0;

	return GLTarget_WhichPicture(handle, &id, &output) ? GLTarget_Colour(id, output) : 0;
}

// The OpenGL texture of a target's output, to read in a shader; 0 for a number that is not a target or an output with no picture
unsigned int GLTarget_Colour(GLTargetId id, int output)
{
	Target const *const target = Get(id);

	if (target == NULL || output < 0 || output >= target->colourCount)
	{
		return 0;
	}

	return target->colour[output];
}

// The size of a target; false for the screen and for a number that is not a target
bool GLTarget_Size(GLTargetId id, int *width, int *height)
{
	Target const *const target = Get(id);

	if (target == NULL)
	{
		return false;
	}

	*width = target->width;
	*height = target->height;
	return true;
}

// Clears one colour picture of a target to a colour, the whole of it whatever scissor is set, and puts back what it changed. False for a number that is not a target or an output with no picture.
bool GLTarget_ClearColour(GLTargetId id, int output, float red, float green, float blue, float alpha)
{
	Target *const target = Get(id);

	if (target == NULL || output < 0 || output >= target->colourCount || !EnsureFunctions())
	{
		return false;
	}

	Saved saved;
	GLfloat const colour[4] = { red, green, blue, alpha };

	gl.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &saved.drawFramebuffer);
	gl.GetBooleanv(GL_COLOR_WRITEMASK, saved.colourMask);
	gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, target->framebuffer);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	gl.ClearBufferfv(GL_COLOR, output, colour);
	gl.ColorMask(saved.colourMask[0], saved.colourMask[1], saved.colourMask[2], saved.colourMask[3]);
	gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)saved.drawFramebuffer);
	return true;
}

// THE DEPTH COPIES (GLTarget_CopyWorldDepth, GLTarget_CopyDepth; changed 2026-12-15 for the AvP port: the depth only, and from a target too). The depth of framebuffer from (0: the window's)
// into target to's own, the two the same size, and to's stencil emptied to 0. Measured on Mesa's OpenGL over Direct3D 12 (WSL, an RTX card, 1920 x 1080), the card's time of one copy:
// the window's depth and stencil about 8 ms, the window's depth alone about 4.5 ms, one target's depth into another's 0.08 ms. So the window's depth is read once a frame and handed on
// (GLTarget_CopyDepth), and its stencil is never copied, because no pass reads it: the surface pictures draw with the stencil test off, and the mask empties the stencil inside
// each light's reach before it marks it there, and reads it only there (render_gl_shadows.cpp, ShadowMarks_Mark). False when the card refused. The scissor and the bound framebuffers
// are as they were afterwards.
static bool CopyDepthInto(GLuint from, Target *to, int width, int height)
{
	Saved saved;

	gl.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &saved.drawFramebuffer);
	gl.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &saved.readFramebuffer);
	ScissorOffForACopy(&saved);
	EmptyTheErrors();
	gl.BindFramebuffer(GL_READ_FRAMEBUFFER, from);
	gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, to->framebuffer);
	gl.BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);

	// the target's stencil emptied: every bit written, then the stencil writes put back as they were
	if (to->depthKind == kGLTargetD24S8)
	{
		GLint stencilWrites = 0;
		GLint const empty = 0;

		gl.GetIntegerv(GL_STENCIL_WRITEMASK, &stencilWrites);
		gl.StencilMaskSeparate(GL_FRONT, 0xFF);
		gl.ClearBufferiv(GL_STENCIL, 0, &empty);
		gl.StencilMaskSeparate(GL_FRONT, (GLuint)stencilWrites);
	}

	bool const wrong = WentWrong();

	gl.BindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)saved.readFramebuffer);
	gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)saved.drawFramebuffer);
	ScissorBackAfterACopy(saved);
	return !wrong;
}

// Copies the world's depth and stencil (the window's own) into a target of the screen's size that has a depth. False, and the log says why, for a target with no depth, another size or a card that will not copy.
bool GLTarget_CopyWorldDepth(GLTargetId id)
{
	Target *const target = Get(id);

	if (target == NULL || !EnsureFunctions())
	{
		return false;
	}

	int width = 0, height = 0;

	if (target->depthKind == kGLTargetNoDepth)
	{
		LogString("framebuffers: the world's depth can't be copied into a target that has no depth");
		return false;
	}

	if (!ScreenSize(&width, &height) || width != target->width || height != target->height)
	{
		LogString("framebuffers: the world's depth can't be copied into a target that is not the screen's size (" + std::to_string(target->width) + " x " + std::to_string(target->height) +
			", the screen's is " + std::to_string(width) + " x " + std::to_string(height) + ")");
		return false;
	}

	if (!CopyDepthInto(0, target, width, height))
	{
		LogString("framebuffers: the card would not copy the world's depth (the window's depth and the target's own are not the same kind)");
		return false;
	}

	return true;
}

// Copies one target's depth and stencil into another's. Both need a depth and the same size. False, and the log says why, when they do not or the card will not copy.
bool GLTarget_CopyDepth(GLTargetId fromId, GLTargetId toId)
{
	Target *const from = Get(fromId);
	Target *const to = Get(toId);

	if (from == NULL || to == NULL || fromId == toId || !EnsureFunctions())
	{
		return false;
	}

	if (from->depthKind == kGLTargetNoDepth || to->depthKind == kGLTargetNoDepth)
	{
		LogString("framebuffers: a depth can't be copied from or into a target that has no depth");
		return false;
	}

	if (from->width != to->width || from->height != to->height)
	{
		LogString("framebuffers: a depth can't be copied between targets of different sizes (" + std::to_string(from->width) + " x " + std::to_string(from->height) + " into " +
			std::to_string(to->width) + " x " + std::to_string(to->height) + ")");
		return false;
	}

	if (!CopyDepthInto(from->framebuffer, to, to->width, to->height))
	{
		LogString("framebuffers: the card would not copy one target's depth into another's");
		return false;
	}

	return true;
}

// The one piece of copying the two public copies share
namespace
{
	// One colour picture of one framebuffer into one of another's, the sizes of the two being whatever they are. fromId and toId are targets, 0 for the screen. toOutput is the picture
	// of the target written (the screen has only one). Everything it changes is put back.
	bool StretchOnePicture(GLTargetId fromId, GLTargetId toId, int toOutput, bool smooth)
	{
		Target *const from = Get(fromId);
		Target *const to = Get(toId);

		if ((fromId != 0 && from == NULL) || (toId != 0 && to == NULL) || (fromId == 0 && toId == 0) || !EnsureFunctions())
		{
			return false;
		}

		if (to != NULL && (toOutput < 0 || toOutput >= to->colourCount))
		{
			return false;
		}

		int screenWidth = 0, screenHeight = 0;

		if ((fromId == 0 || toId == 0) && !ScreenSize(&screenWidth, &screenHeight))
		{
			return false;
		}

		int const fromWidth = from ? from->width : screenWidth;
		int const fromHeight = from ? from->height : screenHeight;
		int const toWidth = to ? to->width : screenWidth;
		int const toHeight = to ? to->height : screenHeight;
		Saved saved;
		GLenum const back = GL_BACK;
		GLenum const picture = (GLenum)(GL_COLOR_ATTACHMENT0 + toOutput);

		gl.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &saved.drawFramebuffer);
		gl.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &saved.readFramebuffer);
		ScissorOffForACopy(&saved);
		EmptyTheErrors();

		// the screen is read from its back buffer (the picture the scene has just drawn); the buffer it was set to read is put back. A target is read from its first picture, which is how it is made.
		gl.BindFramebuffer(GL_READ_FRAMEBUFFER, from ? from->framebuffer : 0);

		if (from == NULL)
		{
			gl.GetIntegerv(GL_READ_BUFFER, &saved.readBuffer);
			gl.ReadBuffer(GL_BACK);
		}
		gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, to ? to->framebuffer : 0);

		// only the one picture is written: a blit of colour writes every draw buffer there is
		gl.DrawBuffers(1, to ? &picture : &back);
		gl.BlitFramebuffer(0, 0, fromWidth, fromHeight, 0, 0, toWidth, toHeight, GL_COLOR_BUFFER_BIT, smooth ? GL_LINEAR : GL_NEAREST);

		bool const wrong = WentWrong();

		// the target's draw buffers as they were: all its pictures
		if (to != NULL)
		{
			GLenum buffers[kGLTargetMostColours];

			for (int each = 0; each < to->colourCount; each++)
			{
				buffers[each] = (GLenum)(GL_COLOR_ATTACHMENT0 + each);
			}

			gl.DrawBuffers(to->colourCount, buffers);
		}

		if (from == NULL)
		{
			gl.ReadBuffer((GLenum)saved.readBuffer);
		}

		gl.BindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)saved.readFramebuffer);
		gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)saved.drawFramebuffer);
		ScissorBackAfterACopy(saved);

		if (wrong)
		{
			LogString("framebuffers: the card would not stretch one picture into another");
			return false;
		}

		return true;
	}
}

// Copies the window's picture into a colour picture of a target, stretched to its size (smoothed when smooth). False for the screen as the target.
bool GLTarget_CopyScreenToColour(GLTargetId id, int output, bool smooth)
{
	return id != 0 && StretchOnePicture(0, id, output, smooth);
}

// Copies the first colour picture of one target into the first of another, stretched to its size (smoothed when smooth)
bool GLTarget_Copy(GLTargetId from, GLTargetId to, bool smooth)
{
	return StretchOnePicture(from, to, 0, smooth);
}
