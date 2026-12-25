// render_gl_sun_pictures.cpp: the sun's two pictures on OpenGL (written 2026-12-15 for the AvP port). sun_pictures.h says what they
// are and who asks for them; sun_light.cpp's MakePicture is Direct3D 9's own drawing of them, and this is the same drawing, step for step, with
// render_gl_targets.h's framebuffers.
//
// THE DRAW, as MakePicture does it:
//   1. the picture becomes the place drawn into, with its own depth (GLTarget_Bind sets the view to the whole picture, as Direct3D's
//      SetRenderTarget does)
//   2. the picture is cleared to 1 (no wall on that ray) and its depth to 1, the whole of both: the scissor is off first
//   3. the card's settings for it: depth tested (nearer or the same) and written, no depth bias, both sides drawn, filled, nothing mixed, no
//      stencil, every colour written
//   4. the sunDepth shader pair (shaders/glsl/sunDepth.vsh.glsl and sunDepth.psh.glsl), the picture's three lines in the vertex shader's c0 to
//      c2, and the casters' corners in the layout of the level's fixed buffer (d3d.surfaceStaticDecl)
//   5. each run of the casters with its own texture on stage 0, smoothed and repeated, for the holes in it. A solid run is drawn with the white
//      picture, which has no hole: Direct3D 9 reads a stage with no texture as solid black, and the alpha, all sunDepth.psh reads, is 1 in both
//   6. where the card draws to, and every setting changed here, put back as they were found
//
// THE CORNERS. sun_casters.cpp keeps them in memory with any renderer but Direct3D 9 (SunCasters_CornersInMemory). They are copied into one of
// the game's vertex buffers when the casters are built again (each level), and drawn through the renderer's own R_DrawIndexedPrimitive, which
// checks every number it reads. The game's index numbers are 16 bits, so one index buffer counts 0 to 65534 (21845 triangles), and a run is
// drawn in parts of at most that many triangles, each part from its own first corner.
//
// THE WAY UP. A picture here is stored the way OpenGL draws (render_gl_targets.h), so the shaders that read it read it at (u, 1 - v)
// (shaders/glsl/sunLook.fxh.glsl, SunLookUp). The numbers in it are the same as Direct3D's.
//
// THE TARGETS' NUMBERS are kept here from when they are made until SunPictures_Release. render_gl.cpp's end gives them back through
// SunLight_Release before every target goes (GLTarget_ReleaseAll), because a number given back can be given to another target later.

#include "sun_pictures.h"

#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"        // d3d: the effects and the layouts
#include "render_gl_passes.h"     // RenderGL_SetVertexRegisters, RenderGL_SetStagePicture
#include "render_gl_surface.h"    // RenderGL_SetHalfPixelFor
#include "render_gl_targets.h"
#include "render_gl_textures.h"   // RenderGL_PictureName
#include "platform_gl.h"
#include "ShaderManager.h"        // kNullEffectID, the effect system
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "static_level.h"         // StaticVertex: one corner of the casters
#include "sun_casters.h"
#include "logstring.h"

#include <stdint.h>
#include <string.h>
#include <new>
#include <string>

// The OpenGL functions this file calls, looked up once by name through the window, as render_gl.cpp does for its own
#define AVP_SUN_GL_FUNCTIONS(X) \
	X(PFNGLGETINTEGERVPROC, GetIntegerv) \
	X(PFNGLGETBOOLEANVPROC, GetBooleanv) \
	X(PFNGLGETFLOATVPROC, GetFloatv) \
	X(PFNGLISENABLEDPROC, IsEnabled) \
	X(PFNGLENABLEPROC, Enable) \
	X(PFNGLDISABLEPROC, Disable) \
	X(PFNGLDEPTHFUNCPROC, DepthFunc) \
	X(PFNGLDEPTHMASKPROC, DepthMask) \
	X(PFNGLCOLORMASKPROC, ColorMask) \
	X(PFNGLPOLYGONMODEPROC, PolygonMode) \
	X(PFNGLPOLYGONOFFSETPROC, PolygonOffset) \
	X(PFNGLCLEARDEPTHPROC, ClearDepth) \
	X(PFNGLCLEARPROC, Clear) \
	X(PFNGLVIEWPORTPROC, Viewport)

// What the sun's pictures keep for themselves: the OpenGL functions they call, the pictures' targets and sides, the casters' corners on the card and the index numbers every part of a run is drawn with
namespace
{
	// The OpenGL functions this file calls, found by name
	struct GLFunctions
	{
#define AVP_SUN_GL_MEMBER(type, name) type name;
		AVP_SUN_GL_FUNCTIONS(AVP_SUN_GL_MEMBER)
#undef AVP_SUN_GL_MEMBER
	};

	// The functions, filled in by EnsureFunctions
	GLFunctions gl;
	// Whether the functions were looked for (once a run)
	bool functionsTried = false;
	// Whether every one of them was found
	bool functionsFound = false;

	// Finds the functions once a window is there; false for good, and the log says so once, when one is missing
	bool EnsureFunctions()
	{
		if (functionsTried)
		{
			return functionsFound;
		}

		if (!PlatformGL_IsReady())
		{
			return false;   // no context yet: ask again later
		}

		functionsTried = true;

		bool all = true;

#define AVP_SUN_GL_LOAD(type, name) \
		{ \
			void *const address = PlatformGL_ProcAddress("gl" #name); \
			gl.name = reinterpret_cast<type>(address); \
			all = all && address != NULL; \
		}
		AVP_SUN_GL_FUNCTIONS(AVP_SUN_GL_LOAD)
#undef AVP_SUN_GL_LOAD

		functionsFound = all;

		if (!all)
		{
			LogString("sun pictures: this OpenGL has not the functions the sun's pictures need, so there is no sun");
		}

		return all;
	}

	// The pictures (kSunPictureShadow, kSunPictureSky, and the second sun's, kSunPictureSecond, when asked for): each a target of one
	// 32-bit float a texel and a depth of its own, and its side
	GLTargetId targets[kSunPictures] = { 0, 0, 0 };
	// The side of each picture, in texels (it is square); 0 when the picture is not made
	int sides[kSunPictures] = { 0, 0, 0 };

	// The casters' corners on the card, the casters' build they were copied from (SunCasters_Box) and how many, and the index numbers 0 to
	// 65534 every part of a run is drawn with
	VertexBuffer *corners = 0;
	// The build of the casters (SunCasters_Box) the corners on the card were copied from
	int cornersOfBuild = 0;
	// How many corners are on the card now
	uint32_t cornersHeld = 0;
	// The index buffer that counts 0 up to 65534, which every part of a run is drawn with
	IndexBuffer *counting = 0;

	uint32_t const kTrianglesInOnePart = 21845;                  // 65535 index numbers, the most 16 bits count from 0
	// The most index numbers one part of a run uses: three for each triangle
	uint32_t const kIndicesInOnePart = kTrianglesInOnePart * 3;
	uint64_t const kMostCornerBytes = 512u * 1024u * 1024u;      // sun_casters.cpp's 2 000 000 triangles at most are 288 MB of corners

	// Each thing that can go wrong is said in the log once a run, so a run's log says why there is no sun without a line every frame
	bool toldCorners = false;
	// Whether the log has said why a draw was refused
	bool toldDraw = false;

	// Lets the casters' corners go and forgets which build they were from
	void GiveBackTheCorners()
	{
		delete corners;   // its own Release gives the renderer's copy back
		corners = 0;
		cornersOfBuild = 0;
		cornersHeld = 0;
	}

	// Gives back the pictures' targets, so a number given back is not used again
	void GiveBackTheTargets()
	{
		for (int which = 0; which < kSunPictures; which++)
		{
			GLTarget_Release(targets[which]);
			targets[which] = 0;
			sides[which] = 0;
		}
	}

	// The index numbers 0 to 65534, made once and kept until the renderer's end
	bool HaveTheCounting()
	{
		if (counting)
		{
			return true;
		}

		counting = new (std::nothrow) IndexBuffer;

		uint16_t *numbers = 0;

		if (!counting || !counting->Create(kIndicesInOnePart, USAGE_STATIC) || !counting->Lock(&numbers) || !numbers)
		{
			delete counting;
			counting = 0;
			return false;
		}

		for (uint32_t i = 0; i < kIndicesInOnePart; i++)
		{
			numbers[i] = (uint16_t)i;
		}

		counting->Unlock();
		counting->SetSize(kIndicesInOnePart);
		return true;
	}

	// The casters' corners on the card, copied again when the casters were built again (a new level). False when there are none, or they
	// can't be copied: there is no picture then.
	bool HaveTheCorners()
	{
		uint32_t count = 0;
		StaticVertex const *const inMemory = SunCasters_CornersInMemory(&count);
		float low[3], high[3];
		int const build = SunCasters_Box(low, high);

		if (!inMemory || count == 0 || build == 0)
		{
			return false;
		}

		if (corners && cornersOfBuild == build && cornersHeld == count)
		{
			return true;
		}

		GiveBackTheCorners();

		uint64_t const bytes = (uint64_t)count * sizeof(StaticVertex);

		if (bytes > kMostCornerBytes)
		{
			if (!toldCorners)
			{
				LogString("sun pictures: the level's casters have " + std::to_string(count) + " corners, more than this renderer takes, so there is no sun (said once)");
				toldCorners = true;
			}

			return false;
		}

		corners = new (std::nothrow) VertexBuffer;

		void *into = 0;

		if (!corners || !corners->Create(count, (uint32_t)sizeof(StaticVertex), USAGE_STATIC) || !corners->Lock(&into) || !into)
		{
			GiveBackTheCorners();

			if (!toldCorners)
			{
				LogString("sun pictures: the casters' corners couldn't be put in a buffer, so there is no sun (said once)");
				toldCorners = true;
			}

			return false;
		}

		memcpy(into, inMemory, (size_t)bytes);
		corners->Unlock();
		corners->SetSize(count);
		cornersOfBuild = build;
		cornersHeld = count;

		// what goes to the card, once a level: nothing of the casters is sent again until they are built again (the renderer sends a buffer's
		// bytes once, the first time a draw reads them)
		LogString("sun pictures: the casters' corners are in a buffer for the card, " + std::to_string(count) + " corners, " +
			std::to_string((unsigned long long)(bytes / 1024)) + " KB, sent once until the casters are built again");
		return true;
	}

	// The card's settings a drawing changes, as found
	struct Saved
	{
		GLTargetId target = 0;
		GLboolean depthTest = GL_FALSE;
		GLboolean blend = GL_FALSE;
		GLboolean cull = GL_FALSE;
		GLboolean stencil = GL_FALSE;
		GLboolean scissor = GL_FALSE;
		GLboolean offsetFill = GL_FALSE;
		GLboolean depthWrites = GL_TRUE;
		GLboolean colourWrites[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
		GLint depthFunction = GL_LESS;
		GLint polygonMode[2] = { GL_FILL, GL_FILL };
		GLfloat offsetFactor = 0.0f;
		GLfloat offsetUnits = 0.0f;
		GLfloat depthClear = 1.0f;
		GLint viewport[4] = { 0, 0, 0, 0 };
	};

	// Reads every setting of the card the drawing changes into saved, to put back after
	void Capture(Saved *saved)
	{
		saved->target = GLTarget_Bound();
		saved->depthTest = gl.IsEnabled(GL_DEPTH_TEST);
		saved->blend = gl.IsEnabled(GL_BLEND);
		saved->cull = gl.IsEnabled(GL_CULL_FACE);
		saved->stencil = gl.IsEnabled(GL_STENCIL_TEST);
		saved->scissor = gl.IsEnabled(GL_SCISSOR_TEST);
		saved->offsetFill = gl.IsEnabled(GL_POLYGON_OFFSET_FILL);
		gl.GetBooleanv(GL_DEPTH_WRITEMASK, &saved->depthWrites);
		gl.GetBooleanv(GL_COLOR_WRITEMASK, saved->colourWrites);
		gl.GetIntegerv(GL_DEPTH_FUNC, &saved->depthFunction);
		gl.GetIntegerv(GL_POLYGON_MODE, saved->polygonMode);
		gl.GetFloatv(GL_POLYGON_OFFSET_FACTOR, &saved->offsetFactor);
		gl.GetFloatv(GL_POLYGON_OFFSET_UNITS, &saved->offsetUnits);
		gl.GetFloatv(GL_DEPTH_CLEAR_VALUE, &saved->depthClear);
		gl.GetIntegerv(GL_VIEWPORT, saved->viewport);
	}

	// Turns a card setting on or off
	void Turn(GLenum what, bool on)
	{
		if (on)
		{
			gl.Enable(what);
		}
		else
		{
			gl.Disable(what);
		}
	}

	// Everything back as it was found: the target first, since binding one sets the view to its whole size, and then the view as it was
	void PutBack(const Saved &saved)
	{
		if (saved.target == 0 || !GLTarget_Bind(saved.target))
		{
			GLTarget_BindScreen();
		}

		Turn(GL_DEPTH_TEST, saved.depthTest == GL_TRUE);
		Turn(GL_BLEND, saved.blend == GL_TRUE);
		Turn(GL_CULL_FACE, saved.cull == GL_TRUE);
		Turn(GL_STENCIL_TEST, saved.stencil == GL_TRUE);
		Turn(GL_SCISSOR_TEST, saved.scissor == GL_TRUE);
		Turn(GL_POLYGON_OFFSET_FILL, saved.offsetFill == GL_TRUE);
		gl.DepthMask(saved.depthWrites);
		gl.ColorMask(saved.colourWrites[0], saved.colourWrites[1], saved.colourWrites[2], saved.colourWrites[3]);
		gl.DepthFunc((GLenum)saved.depthFunction);
		gl.PolygonMode(GL_FRONT_AND_BACK, (GLenum)saved.polygonMode[0]);
		gl.PolygonOffset(saved.offsetFactor, saved.offsetUnits);
		gl.ClearDepth((GLdouble)saved.depthClear);
		gl.Viewport(saved.viewport[0], saved.viewport[1], saved.viewport[2], saved.viewport[3]);
		if (saved.target == 0)
		{
			RenderGL_ApplyTheScreenViewport();   // (the level editor's box has its own half pixel)
		}
	}

	// One picture's target made, of this side, with a depth of its own: 0, and the log says so, when the card won't make it
	GLTargetId MakeOne(int side)
	{
		GLTargetSpec spec;

		spec.width = side;
		spec.height = side;
		spec.colour[0] = kGLTargetR32F;
		spec.depth = kGLTargetD24X8;

		GLTargetId const made = GLTarget_Create(spec);   // the log says why when it can't

		if (made == 0)
		{
			LogString("sun pictures: the card wouldn't make a picture of " + std::to_string(side) + " x " + std::to_string(side));
		}

		return made;
	}

	// Whether the target this file made for a picture is still that one: there, and of the side it was made at
	bool PictureIsThere(int which)
	{
		int width = 0, height = 0;

		return targets[which] != 0 && GLTarget_Size(targets[which], &width, &height) && width == sides[which] && height == sides[which];
	}
}

// Makes the shadow picture and the sky picture of the sun, each a square of one 32-bit float a texel with a depth of its own, at the sides given. True at once when they are made at those sides already; false (the log says why once) when the card cannot draw into such a picture or cannot make one.
bool SunPictures_Make(int shadowSide, int skySide)
{
	if (PictureIsThere(kSunPictureShadow) && PictureIsThere(kSunPictureSky) && sides[kSunPictureShadow] == shadowSide && sides[kSunPictureSky] == skySide)
	{
		return true;
	}

	GiveBackTheTargets();

	if (!EnsureFunctions())
	{
		return false;
	}

	if (!GLTarget_CanDrawInto(kGLTargetR32F))
	{
		LogString("sun pictures: this card can't draw into a picture of one 32-bit float a texel, so there is no sun");
		return false;
	}

	// the two only: the second sun's is made when asked for (SunPictures_MakeSecond)
	int const wanted[2] = { shadowSide, skySide };

	for (int which = kSunPictureShadow; which <= kSunPictureSky; which++)
	{
		targets[which] = MakeOne(wanted[which]);
		sides[which] = wanted[which];

		if (targets[which] == 0)
		{
			GiveBackTheTargets();
			return false;
		}
	}

	return true;
}

// Makes the second sun's picture, at the shadow picture's side, once the two are made. True when it is there.
bool SunPictures_MakeSecond()
{
	if (!PictureIsThere(kSunPictureShadow))
	{
		return false;
	}

	if (PictureIsThere(kSunPictureSecond) && sides[kSunPictureSecond] == sides[kSunPictureShadow])
	{
		return true;
	}

	GLTarget_Release(targets[kSunPictureSecond]);
	targets[kSunPictureSecond] = MakeOne(sides[kSunPictureShadow]);
	sides[kSunPictureSecond] = (targets[kSunPictureSecond] != 0) ? sides[kSunPictureShadow] : 0;
	return targets[kSunPictureSecond] != 0;
}

// Draws the casters into one of the pictures (which): clears it to 1 with its depth, then each run of the casters with its own picture on stage 0, in parts of at most 21845 triangles, with every setting put back as found. False for a bad number, no picture, no casters' shader or layout, or a draw the renderer refused.
bool SunPictures_Draw(int which, const float *lines, const SunCasterRun *runs, int count)
{
	if (which < 0 || which >= kSunPictures || !lines || count < 0 || (count > 0 && !runs) || !EnsureFunctions() || !PictureIsThere(which))
	{
		return false;
	}

	if (d3d.sunDepthEffect == kNullEffectID || !d3d.surfaceStaticDecl || !d3d.effectSystem || !HaveTheCorners() || !HaveTheCounting())
	{
		return false;
	}

	// 1. the picture is where the card draws, the whole of it
	Saved saved;

	Capture(&saved);

	if (!GLTarget_Bind(targets[which]))
	{
		PutBack(saved);
		return false;
	}

	// 2. cleared: 1 in the picture, no wall on that ray, and the far end in its depth. A clear keeps to the scissor, so it is off first.
	gl.Disable(GL_SCISSOR_TEST);
	GLTarget_ClearColour(targets[which], 0, 1.0f, 1.0f, 1.0f, 1.0f);
	gl.DepthMask(GL_TRUE);
	gl.ClearDepth(1.0);
	gl.Clear(GL_DEPTH_BUFFER_BIT);

	// 3. the card's settings for the drawing
	gl.Enable(GL_DEPTH_TEST);
	gl.DepthFunc(GL_LEQUAL);
	gl.Disable(GL_POLYGON_OFFSET_FILL);
	gl.PolygonOffset(0.0f, 0.0f);
	gl.Disable(GL_CULL_FACE);
	gl.PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	gl.Disable(GL_BLEND);
	gl.Disable(GL_STENCIL_TEST);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	// 4. the shader pair, its three lines, and the corners in the fixed buffer's layout
	d3d.effectSystem->SetActive(d3d.sunDepthEffect);
	RenderGL_SetVertexRegisters(0, lines, 3);

	bool worked = d3d.surfaceStaticDecl->Set();

	worked = corners->Set() && worked;
	worked = counting->Set() && worked;

	// 5. each run with its own texture, in parts of at most 21845 triangles. A run that would read past the corners on the card is refused,
	// and so is the picture.
	unsigned int const white = RenderGL_PictureName(NO_TEXTURE);

	for (int i = 0; worked && i < count; i++)
	{
		SunCasterRun const &run = runs[i];

		if ((uint64_t)run.firstCorner + (uint64_t)run.triangles * 3 > (uint64_t)cornersHeld)
		{
			worked = false;
			break;
		}

		RenderGL_SetStagePicture(0, run.solid ? white : RenderGL_PictureName((texID_t)run.texture), true, false);

		for (uint32_t done = 0; worked && done < run.triangles; done += kTrianglesInOnePart)
		{
			uint32_t const triangles = (run.triangles - done < kTrianglesInOnePart) ? run.triangles - done : kTrianglesInOnePart;

			worked = R_DrawIndexedPrimitive(run.firstCorner + done * 3, 0, triangles * 3, 0, triangles);
		}
	}

	// 6. stage 0 reads the game's own picture again, and everything else is put back
	RenderGL_TakeStagePictureOff(0);
	PutBack(saved);

	if (!worked && !toldDraw)
	{
		LogString("sun pictures: the renderer refused a drawing of the sun's casters (said once; render_gl.cpp's count of refused draws says which kind)");
		toldDraw = true;
	}

	return worked;
}

// The picture as the pointer the game hands about (the handle of its target's picture); 0 when it is not made
IDirect3DTexture9 *SunPictures_Picture(int which)
{
	if (which < 0 || which >= kSunPictures || targets[which] == 0)
	{
		return 0;
	}

	return reinterpret_cast<IDirect3DTexture9 *>(GLTarget_PictureHandle(targets[which], 0));
}

// The picture as the whole-screen passes read it (the texture's name as a pointer); 0 when it is not made
void *SunPictures_ForThePasses(int which)
{
	if (which < 0 || which >= kSunPictures || targets[which] == 0)
	{
		return 0;
	}

	return (void *)(uintptr_t)GLTarget_Colour(targets[which], 0);
}

// Gives back the pictures, the casters' corners and the index buffer; called by the renderer's end before every target goes
void SunPictures_Release()
{
	GiveBackTheTargets();
	GiveBackTheCorners();
	delete counting;
	counting = 0;
}
