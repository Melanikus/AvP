// render_gl_underwater.cpp: the look under AvPx's water drawn with OpenGL (render_gl_underwater.h). Written 2026-12-15 for the AvP port.
//
// The same steps as Direct3D 9's (underwater_view.cpp, under USE_D3D9), in the same order, with what OpenGL has instead of what Direct3D has:
//   1. CopyFrame: the finished frame copied into a picture of its own (Direct3D's StretchRect of the back buffer; here GLTarget_CopyScreenToColour).
//   2. MakePlaceTone: that copy halved down to a few pixels each way (the average of 2 by 2 each time, drawn by shaders/glsl/underwaterHalf.psh.glsl), and the smallest eased
//      over half a second into the place's tone (drawn by shaders/glsl/underwaterEase.psh.glsl into the other of two pictures, which then swap). Both sums are made in whole
//      numbers with their rounding stated, because the card's own blit and blend round each in its own way (measured on NVIDIA and on llvmpipe, 2026-12-15) and the two read
//      different tones at the same frame.
//   3. Draw: the screen drawn back as 16 strips through shaders/glsl/underwaterTone.psh.glsl, each strip given its own four depths. The world's pixels and the gun's
//      are told apart by the depth buffer: the gun is drawn over a cleared one, so after it only the gun's pixels are nearer than the strips' depth.
//
// The settings this changes are put back after, in the way each is kept: the mixing and the depth writes through the game's own calls (so its record of them stays true),
// and the depth test and its comparison by asking the card first. The screen is always the target drawn into after.

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // windows.h would make min and max macros
#endif
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>     // OpenGL 1.1's names, which every system's OpenGL library exports: glEnable, glDisable, glIsEnabled, glDepthFunc, glGetIntegerv

#include "3dc.h"
#include "renderer.h"
#include "renderStates.h"
#include "TextureManager.h"
#include "device_reset_hooks.h"
#include "gl_picture.h"
#include "logstring.h"
#include "platform_gl.h"
#include "render_gl_card.h"
#include "render_gl_targets.h"
#include "render_gl_underwater.h"

#include <stdint.h>

#include <vector>

extern RENDERSTATES CurrentRenderStates;   // the record of the card's settings (render_gl_states.cpp keeps it)

// What the look under the water keeps for itself: its programs, the strips' corners and the pictures it draws into
namespace
{
	int const kMostHalvings = 16;           // enough halvings for any screen down to kToneSmallest (underwater_view.cpp has the same two)
	int const kToneSmallest = 24;           // the copy is halved until neither side is longer than this
	float const kQuadDepth = 0.99999f;      // the strips' depth: just in front of a cleared depth buffer (underwater_view.cpp)
	int const kQuads = UnderwaterGL::kColumns + 1;   // the strips, and one for the whole screen after them (the ease's)

	// The corner of a quad: where it is on the screen (x and y, -1 to 1, y up), its depth in Direct3D's 0 to 1, and its place on the picture (0, 0 at the top left)
	RenderGLCard::Input const kInputs[2] = { { "Corner", 3, 0 }, { "Picture", 2, 3 * sizeof(float) } };
	// The bytes of one corner of a quad: five floats
	uint32_t const kStride = 5 * sizeof(float);

	// The program that draws the look, strip by strip (underwater.vsh.glsl with underwaterTone.psh.glsl)
	RenderGLCard::Program lookProgram;
	// The program that eases the place's tone toward the new one
	RenderGLCard::Program easeProgram;
	RenderGLCard::Program halfProgram;   // one halving of a picture, in whole numbers (shaders/glsl/underwaterHalf.psh.glsl)
	// Whether the log has said that the halving shader could not be made
	bool toldNoHalf = false;
	// The quads: one for each strip and one for the whole screen after them, made once
	RenderGLCard::Corners quads;
	// Whether the quads were made or tried; refused quads are not tried again
	bool quadsTried = false;

	// What the card was drawn into, for the screen's size it was made at
	GLTargetId copyId = 0;
	// The pictures the copy is halved into, each half the one before; the last is a few pixels across
	GLTargetId halves[kMostHalvings] = {};
	// How many halvings were made for this screen's size
	int halvings = 0;
	GLTargetId toneId = 0;       // the tone eased so far: what the look reads
	GLTargetId toneNext = 0;     // the other of the pair: the next tone is drawn here, and the two swap
	// The screen size the pictures above were made at
	int madeWidth = 0, madeHeight = 0;
	bool toneFresh = true;     // the eased tone is to be filled in full: made new, or the look starting again
	// Whether the log has said that the tone's pictures could not be made
	bool toldNoTone = false;
	// Whether the hook that lets these pictures go when the device is reset was added
	bool hookAdded = false;
	int resetHolder = 0;       // what the reset hook is held by: only its address is used

	// True when the target is there and has this size
	bool TargetIsThere(GLTargetId id, int width, int height)
	{
		int w = 0, h = 0;

		return id != 0 && GLTarget_Size(id, &w, &h) && w == width && h == height;
	}

	// Quad number n: the strips' n of 16 across the screen, and the whole screen as the last. Two triangles, the corners in the order OpenGL draws a front face
	void AddQuad(std::vector<float> &corners, float left, float right)
	{
		float const x0 = -1.0f + 2.0f * left, x1 = -1.0f + 2.0f * right;
		float const topLeft[5] = { x0, 1.0f, kQuadDepth, left, 0.0f };
		float const topRight[5] = { x1, 1.0f, kQuadDepth, right, 0.0f };
		float const bottomLeft[5] = { x0, -1.0f, kQuadDepth, left, 1.0f };
		float const bottomRight[5] = { x1, -1.0f, kQuadDepth, right, 1.0f };
		float const *const triangles[6] = { topLeft, bottomLeft, topRight, topRight, bottomLeft, bottomRight };

		for (int c = 0; c < 6; c++)
		{
			corners.insert(corners.end(), triangles[c], triangles[c] + 5);
		}
	}

	// Neighbouring strips share their edge's numbers exactly (the same sum), so no pixel is left between them or drawn twice
	bool MakeTheQuads()
	{
		if (quads.IsMade())
		{
			return true;
		}

		if (quadsTried)
		{
			return false;
		}

		quadsTried = true;

		std::vector<float> corners;

		corners.reserve((size_t)kQuads * 6 * 5);

		for (int i = 0; i < UnderwaterGL::kColumns; i++)
		{
			AddQuad(corners, (float)i / (float)UnderwaterGL::kColumns, (float)(i + 1) / (float)UnderwaterGL::kColumns);
		}

		AddQuad(corners, 0.0f, 1.0f);

		if (!quads.Make(corners.data(), corners.size() * sizeof(float), kStride, kInputs, 2))
		{
			LogString("AvPx under the water: OpenGL wouldn't make the strips' corners, so the look under the water isn't drawn (said once)");
			return false;
		}

		return true;
	}

	// Called when the device is reset (added with DeviceReset_Add): lets the pictures made here go, so they are made again
	void LetGoOfThem(void *)
	{
		UnderwaterGL::LetGo();
	}

	// The copy, the halves and the eased tone for a screen of width by height. The copy's making is what counts: without the tone's pictures the water takes the tint's
	// colour alone, and the log says so once
	bool MakeTheTargets(int width, int height)
	{
		GLTargetSpec spec;

		spec.width = width;
		spec.height = height;
		spec.colour[0] = kGLTargetRGBA8;
		spec.depth = kGLTargetNoDepth;
		copyId = GLTarget_Create(spec);

		if (copyId == 0)
		{
			return false;
		}

		madeWidth = width;
		madeHeight = height;

		int w = width, h = height;
		bool made = true;

		while (made && halvings < kMostHalvings && (w > kToneSmallest || h > kToneSmallest))
		{
			w = w > 1 ? (w + 1) / 2 : 1;
			h = h > 1 ? (h + 1) / 2 : 1;
			spec.width = w;
			spec.height = h;
			halves[halvings] = GLTarget_Create(spec);
			made = halves[halvings] != 0;

			if (made)
			{
				halvings++;
			}
		}

		toneId = made && halvings > 0 ? GLTarget_Create(spec) : 0;
		toneNext = toneId != 0 ? GLTarget_Create(spec) : 0;

		if (toneId != 0 && toneNext == 0)
		{
			GLTarget_Release(toneId);
			toneId = 0;
		}

		if (toneId == 0 && !toldNoTone)
		{
			LogString("AvPx under the water: OpenGL couldn't make the place's tone pictures, so the water takes the tint's colour alone (said once)");
			toldNoTone = true;
		}

		toneFresh = true;

		// with no hook a reset would find the pictures still held, so with none added they are not kept
		if (!hookAdded)
		{
			hookAdded = DeviceReset_Add(&resetHolder, LetGoOfThem);
		}

		return hookAdded;
	}

	// One halving: the picture of source drawn into result (half its size, rounded up) by shaders/glsl/underwaterHalf.psh.glsl, whose arithmetic is the same on every card. False when it
	// can't be: the caller then lets the card's own smoothing blit do it (the sum is the same; only its rounding may differ), and the log says so once
	bool HalveByShader(GLTargetId source, GLTargetId result)
	{
		int sourceWidth = 0, sourceHeight = 0, width = 0, height = 0;

		if (!MakeTheQuads() || !halfProgram.Make("underwater", "underwaterHalf", kInputs, 2) || !GLTarget_Size(source, &sourceWidth, &sourceHeight) ||
		    !GLTarget_Size(result, &width, &height) || width <= 0 || height <= 0 || !GLTarget_Bind(result))
		{
			return false;
		}

		float const nudge[4] = { -1.0f / (float)width, 1.0f / (float)height, 0.0f, 0.0f };
		float const size[4] = { (float)sourceWidth, (float)sourceHeight, 0.0f, 0.0f };
		TRANSLUCENCY_TYPE const wasMixing = CurrentRenderStates.TranslucencyMode;
		bool drawn = false;

		ChangeTranslucencyMode(TRANSLUCENCY_OFF);

		if (halfProgram.Use() && RenderGLCard::BindTexture(3, GLTarget_Colour(source, 0), false, true))
		{
			halfProgram.SetFloat4s("Nudge", nudge, 1);
			halfProgram.SetFloat4s("Source", size, 1);
			drawn = quads.DrawTriangles((uint32_t)UnderwaterGL::kColumns * 6, 2);
		}

		GLTarget_BindScreen();
		ChangeTranslucencyMode(wasMixing);
		return drawn;
	}

	// Draws the look in its strips, each given its four places along the water's line and its own strip numbers
	void DrawTheStrips(const UnderwaterGL::Look &look, const float *edge)
	{
		int const columns = UnderwaterGL::kColumns;

		lookProgram.SetFloat4s("Edge", edge, 1);

		for (int i = 0; i < columns; i++)
		{
			float const four[4] = { look.shown[i], look.shown[i + 1], look.shown[columns + 1 + i], look.shown[columns + 2 + i] };
			float const strip[4] = { (float)i / (float)columns, (float)columns, 0.0f, 0.0f };

			lookProgram.SetFloat4s("Under", four, 1);
			lookProgram.SetFloat4s("Strip", strip, 1);
			quads.DrawTriangles((uint32_t)i * 6, 2);
		}
	}
}

// The look under the water that render_gl_underwater.h lists
namespace UnderwaterGL
{
	// True when OpenGL can be drawn with: a window and the card layer's functions are there
	bool Ready()
	{
		return RenderGLCard::Ready() && PlatformGL_IsReady();
	}

	// True when the strips' quads and the look's program are made
	bool LookMade()
	{
		return Ready() && MakeTheQuads() && lookProgram.Make("underwater", "underwaterTone", kInputs, 2);
	}

	// Starts the place's tone again from where the eye is now, not from where it last was
	void LookStartsAgain()
	{
		toneFresh = true;
	}

	// Gives back the pictures made here, so the next frame makes them again
	void LetGo()
	{
		// a target that is already gone (the renderer let all of them go together) is told by its size, so only the ones still there are given back
		int w = 0, h = 0;

		for (int i = 0; i < halvings; i++)
		{
			if (halves[i] != 0 && GLTarget_Size(halves[i], &w, &h))
			{
				GLTarget_Release(halves[i]);
			}

			halves[i] = 0;
		}

		halvings = 0;

		if (toneId != 0 && GLTarget_Size(toneId, &w, &h))
		{
			GLTarget_Release(toneId);
		}

		toneId = 0;

		if (toneNext != 0 && GLTarget_Size(toneNext, &w, &h))
		{
			GLTarget_Release(toneNext);
		}

		toneNext = 0;

		if (copyId != 0 && GLTarget_Size(copyId, &w, &h) && w == madeWidth && h == madeHeight)
		{
			GLTarget_Release(copyId);
		}

		copyId = 0;
		madeWidth = madeHeight = 0;
		toneFresh = true;
	}

	// Copies the finished frame into a picture of its own (made at the screen's size, again when that changes) and gives its size. False with no window, a size not from 1 to 16384, or a picture the card would not make.
	bool CopyFrame(int *width, int *height)
	{
		int w = 0, h = 0;

		if (!Ready() || !PlatformGL_Size(&w, &h) || w <= 0 || h <= 0 || w > 16384 || h > 16384)
		{
			return false;
		}

		if (!TargetIsThere(copyId, w, h))
		{
			LetGo();

			if (!MakeTheTargets(w, h))
			{
				LetGo();
				return false;
			}
		}

		if (!GLTarget_CopyScreenToColour(copyId, 0, false))
		{
			return false;
		}

		*width = w;
		*height = h;
		return true;
	}

	// Halves the copy, picture by picture, down to a few pixels and eases that tone into the place's tone over the seconds given (copied in full when it was just made or the look starts again). False when a picture is missing or the card would not draw.
	bool MakePlaceTone(double seconds)
	{
		if (halvings <= 0 || toneId == 0 || toneNext == 0 || copyId == 0 || !Ready())
		{
			return false;
		}

		GLTargetId from = copyId;

		for (int i = 0; i < halvings; i++)
		{
			// in whole numbers, the same on every card; the card's own smoothing blit only if that can't be made
			if (!HalveByShader(from, halves[i]))
			{
				if (!toldNoHalf)
				{
					LogString("AvPx under the water: the halving shader couldn't be made, so the card's own smoothing blit halves the frame (its rounding differs from card to card) (said once)");
					toldNoHalf = true;
				}

				if (!GLTarget_Copy(from, halves[i], true))
				{
					return false;
				}
			}

			from = halves[i];
		}

		GLTargetId const smallest = halves[halvings - 1];

		if (toneFresh)
		{
			toneFresh = !GLTarget_Copy(smallest, toneId, false);
			return !toneFresh;
		}

		// the next tone drawn into the other picture, from the tone so far and this frame's smallest at this frame's share of half a second, in whole numbers
		// (shaders/glsl/underwaterEase.psh.glsl says why); then the two swap. The screen is drawn into again and the mixing put back after
		int easedWidth = 0, easedHeight = 0;

		if (!MakeTheQuads() || !easeProgram.Make("underwater", "underwaterEase", kInputs, 2) || !GLTarget_Size(toneNext, &easedWidth, &easedHeight) || easedWidth <= 0 ||
		    easedHeight <= 0 || !GLTarget_Bind(toneNext))
		{
			return false;
		}

		double const share = seconds / 0.5;
		float const take[4] = { (float)(share < 0.0 ? 0.0 : (share > 1.0 ? 1.0 : share)), 0.0f, 0.0f, 0.0f };
		float const nudge[4] = { -1.0f / (float)easedWidth, 1.0f / (float)easedHeight, 0.0f, 0.0f };
		TRANSLUCENCY_TYPE const wasMixing = CurrentRenderStates.TranslucencyMode;
		bool drawn = false;

		ChangeTranslucencyMode(TRANSLUCENCY_OFF);

		if (easeProgram.Use() && RenderGLCard::BindTexture(3, GLTarget_Colour(smallest, 0), false, true) && RenderGLCard::BindTexture(4, GLTarget_Colour(toneId, 0), false, true))
		{
			easeProgram.SetFloat4s("Take", take, 1);
			easeProgram.SetFloat4s("Nudge", nudge, 1);
			drawn = quads.DrawTriangles((uint32_t)UnderwaterGL::kColumns * 6, 2);
		}

		GLTarget_BindScreen();
		ChangeTranslucencyMode(wasMixing);

		if (drawn)
		{
			GLTargetId const done = toneNext;

			toneNext = toneId;
			toneId = done;
		}

		return drawn;
	}

	// The average colour of a 32 bits a pixel picture of the game's, 0 to 1 each for red, green and blue, read from its smallest copy. False for a picture that is not one or cannot be read; rgb is then left as it was.
	bool PictureAverage(texID_t picture, float rgb[3])
	{
		if (picture == (texID_t)-1 || !rgb)
		{
			return false;
		}

		Texture const &details = Tex_GetTextureDetails(picture);

		if (!details.isValid || details.bitsPerPixel != 32)
		{
			return false;
		}

		GLPicture *const held = reinterpret_cast<GLPicture *>(Tex_GetTexture(picture));
		uint32_t const levels = held ? GLPicture_Levels(held) : 0;

		if (levels == 0)
		{
			return false;
		}

		// the smallest copy's size, as the picture halves it (a side never less than 1); every row read lies inside what the lock gives (Tao 3: the sizes are the picture's own)
		uint32_t const level = levels - 1;
		uint32_t const width = (GLPicture_RealWidth(held) >> level) > 0 ? (GLPicture_RealWidth(held) >> level) : 1;
		uint32_t const height = (GLPicture_RealHeight(held) >> level) > 0 ? (GLPicture_RealHeight(held) >> level) : 1;
		uint8_t *data = 0;
		uint32_t pitch = 0;

		if (width > 4096 || height > 4096 || !GLPicture_Lock(held, level, &data, &pitch))
		{
			return false;
		}

		bool read = false;

		if (data && pitch >= width * 4)
		{
			// at most 256 by 256 pixels read, evenly spread, for a picture with no small copies
			uint32_t const stepX = width > 256 ? width / 256 : 1;
			uint32_t const stepY = height > 256 ? height / 256 : 1;
			double sum[3] = { 0.0, 0.0, 0.0 };
			double pixels = 0.0;

			for (uint32_t y = 0; y < height; y += stepY)
			{
				uint8_t const *const row = data + (size_t)y * (size_t)pitch;

				for (uint32_t x = 0; x < width; x += stepX)
				{
					sum[0] += row[x * 4 + 2];   // the bytes of a pixel are blue, green, red, alpha
					sum[1] += row[x * 4 + 1];
					sum[2] += row[x * 4 + 0];
					pixels += 255.0;
				}
			}

			for (int c = 0; c < 3; c++)
			{
				rgb[c] = (float)(sum[c] / pixels);
			}

			read = pixels > 0.0;
		}

		// only read, so nothing is sent back to OpenGL
		GLPicture_Unlock(held, level, false);
		return read;
	}

	// True when the handle is a picture the card can read, so the frame's distance picture is used; false for none
	bool DepthUsable(const void *depthPicture)
	{
		return depthPicture != 0 && Ready() && GLTarget_TextureOfHandle(depthPicture) != 0;
	}

	// Draws the look over the copied frame: the world's pixels, then the gun's when it was drawn. Does nothing when there is no copy or the look's programs cannot be made.
	void Draw(const Look &look)
	{
		int width = 0, height = 0;

		if (copyId == 0 || !LookMade() || !GLTarget_Size(copyId, &width, &height) || width <= 0 || height <= 0)
		{
			return;
		}

		unsigned int const copyTexture = GLTarget_Colour(copyId, 0);
		unsigned int const toneTexture = look.placeMade && toneId != 0 ? GLTarget_Colour(toneId, 0) : copyTexture;   // with no tone, a picture that is never used stands in
		unsigned int const depthTexture = look.depthPicture ? GLTarget_TextureOfHandle(look.depthPicture) : 0;       // the frame's distance picture, when it has one

		static bool toldDepth = false;

		if (depthTexture != 0 && !toldDepth)
		{
			LogString("AvPx under the water: OpenGL's murk reads each pixel's own distance from the frame's distance picture (said once)");
			toldDepth = true;
		}
		float const nudge[4] = { -1.0f / (float)width, 1.0f / (float)height, 0.0f, 0.0f };

		// Stages the game's own drawing doesn't use, so what it remembers about its pictures stays true: 3 the frame, smoothed; 4 the distance picture, point sampled (a frame with
		// none: the frame stands in, and is never read, as the world's distance is not below 0 then); 5 the place's tone
		if (!lookProgram.Use() || !RenderGLCard::BindTexture(3, copyTexture, true, true) || !RenderGLCard::BindTexture(4, depthTexture != 0 ? depthTexture : copyTexture, false, true) ||
		    !RenderGLCard::BindTexture(5, toneTexture, true, true))
		{
			return;
		}

		lookProgram.SetFloat4s("Nudge", nudge, 1);
		lookProgram.SetFloat4s("Look", look.look, 1);
		lookProgram.SetFloat4s("Murk", look.tint, 1);
		lookProgram.SetFloat4s("ToneMix", look.toneMix, 1);
		lookProgram.SetFloat4s("PictureTone", look.pictureTone, 1);

		ChangeTranslucencyMode(TRANSLUCENCY_OFF);
		ChangeZWriteEnable(ZWRITE_DISABLED);

		// The world's pixels and the gun's are told apart by the depth buffer: the gun is drawn over a cleared one (1, the farthest), so after it only the gun's pixels are nearer
		// than the strips' depth. The world's take their distance from the depth picture (or an even murk without one), the gun's are kGunDistance away. With no gun drawn, or no
		// depth test, one draw does the whole screen
		GLboolean const depthTest = glIsEnabled(GL_DEPTH_TEST);
		GLint depthFunction = GL_LEQUAL;

		glGetIntegerv(GL_DEPTH_FUNC, &depthFunction);

		if (look.gunDrawn && depthTest != GL_FALSE)
		{
			glDepthFunc(GL_LEQUAL);
			DrawTheStrips(look, look.worldEdge);

			glDepthFunc(GL_GREATER);
			DrawTheStrips(look, look.gunEdge);

			glDepthFunc((GLenum)depthFunction);
		}
		else
		{
			glDisable(GL_DEPTH_TEST);
			DrawTheStrips(look, look.worldEdge);

			if (depthTest != GL_FALSE)
			{
				glEnable(GL_DEPTH_TEST);
			}
		}

		ChangeZWriteEnable(ZWRITE_ENABLED);
	}
}
