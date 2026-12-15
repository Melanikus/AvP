// render_gl.cpp: the renderer that draws with OpenGL, behind the render seam (render_seam.h). Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The game fills its render lists, and the seam's walk (RenderList::DrawThroughSeam) asks a renderer for a few plain things, one
// after another: the list's buffers, the depth's writes, how a polygon mixes with what is there, and triangles. This renderer answers them
// with OpenGL, into the window platform_gl.h names (X11 and GLX on Linux, WGL on Windows). The same file builds on both.
//
// THIS FIRST STEP: TRIANGLES IN THEIR CORNERS' COLOURS. It draws with OpenGL 1.1's own fixed pipeline: client arrays (the corners are read
// straight from the game's own bytes), one projection matrix, and the depth test. Everything it calls is in OpenGL 1.1, which every system's
// OpenGL library exports by name (libGL on Linux, opengl32.dll on Windows), so nothing has to be looked up first. The window's context has to be
// a "compatibility" one (Mesa's on Linux is), because OpenGL's "core" contexts have dropped the fixed pipeline. No pictures yet: SetPicture,
// the filtering and the wrapping are taken and not used, and every triangle is its corners' colours, which are the game's own lighting.
//
// WHAT IT KEEPS. A buffer the game fills (VertexBuffer, IndexBuffer) is kept in memory here as plain bytes (RendererThing, below). A buffer's
// layout (VertexDeclaration) is copied when it is made, because VertexDeclaration::Create forgets its own copy once the renderer says yes.
//
// THE MATRIX. The game works out each corner's place relative to the eye itself, and the card only applies the projection: d3d_render.cpp sets
// it in the shader's register 0 ("WorldViewProj") before a list is drawn. Here R_SetVertexShaderConstant keeps register 0's matrix, and the
// next list is drawn with it. Direct3D writes a corner as a row of numbers times the matrix, OpenGL as the matrix times a column, so the same 16
// numbers in memory mean the same to both (Direct3D keeps a matrix by rows, OpenGL by columns). One thing differs: what can be seen has a depth
// of 0 to 1 in Direct3D and -1 to 1 in OpenGL, so the depth column is changed to match (the new depth is twice the old, less w).
//
// THE COLOURS. A corner's colour is Direct3D's: four bytes in memory, blue, green, red, alpha. OpenGL 1.1 reads red first, so a list's colours
// are copied with blue and red swapped, into a list of this renderer's own, when the list starts.
//
// WHAT COMES IN IS CHECKED (Tao 3). OpenGL reads the corners straight from memory, so a corner number past the buffer's end would be a read past
// it. Every number of a draw is checked against its buffer before the draw; a draw with one that isn't is refused whole, and counted.

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include "render_seam.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "platform_gl.h"
#include "render_tripwire.h"   // Headless

#include <stdint.h>
#include <string.h>
#include <new>
#include <vector>

// THE WINDOW IS SHOWN. The renderer that draws nothing (render_null.cpp, in both Linux programs) sets Headless to true for every run, because
// it has no screen, and the Linux window (platform_window_x11_game.cpp) keeps itself hidden while Headless is true. A program with this renderer
// has a screen, so Headless is set back to false here, before the game starts; the word -renderheadless still sets it to true, as on Windows,
// and then the window stays hidden while it is drawn into. C++ gives every variable that starts as a plain constant (render_null.cpp's
// "bool Headless = true") its value before it runs any code like this line, so this always comes after it, and before main. On Windows Headless
// already starts as false (render_tripwire.cpp), and -rendergl sets it to true after this, so this changes nothing there.
static bool const theWindowIsShown = (Headless = false, true);

// What this renderer makes for the game (render_null_handles.h only declares it): a buffer's bytes, or the layout of a buffer's corners
struct RendererThing
{
	std::vector<uint8_t> bytes;
	std::vector<vertexElement> layout;
};

namespace
{
	// Register 0's matrix, as the game last set it (Direct3D's order), and whether it has set one
	float projection[16];
	bool haveProjection = false;

	// Draws refused because a number in them was outside its buffer
	unsigned long refusedDraws = 0;

	RendererThing *MakeThing()
	{
		return new (std::nothrow) RendererThing();
	}

	// A buffer's bytes, made to the size asked for. False when there is no memory for them.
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

	// The element of a layout with this use and number, or 0
	const vertexElement *FindElement(const std::vector<vertexElement> &layout, VD_USAGE usage, uint8_t usageIndex)
	{
		for (size_t i = 0; i < layout.size(); i++)
		{
			if (layout[i].usage == usage && layout[i].usageIndex == usageIndex && layout[i].stream == 0)
			{
				return &layout[i];
			}
		}

		return 0;
	}

	// How many bytes an element of this type takes, or 0 for a type this renderer doesn't read
	uint32_t ElementBytes(VD_TYPE type)
	{
		switch (type)
		{
			case VDTYPE_FLOAT1: return 4;
			case VDTYPE_FLOAT2: return 8;
			case VDTYPE_FLOAT3: return 12;
			case VDTYPE_FLOAT4: return 16;
			case VDTYPE_COLOR:  return 4;
			default:            return 0;
		}
	}

	class OpenGLRenderer : public RenderBackend
	{
	public:
		void BeginList(VertexDeclaration &layout, VertexBuffer &corners, IndexBuffer &order) override
		{
			drawing = false;
			cornerBytes = 0;
			cornerStride = 0;
			cornersHeld = 0;
			orderNumbers = 0;
			indicesHeld = 0;
			colours.clear();

			RendererThing const *const shape = layout.declaration;
			RendererThing const *const cornerThing = corners._vertexBuffer.vertexBuffer;
			RendererThing const *const orderThing = order._indexBuffer.indexBuffer;

			if (!PlatformGL_IsReady() || !shape || !cornerThing || !orderThing || corners._stride == 0)
			{
				return;
			}

			// Where each corner's place and colour are, inside a corner's bytes
			const vertexElement *const place = FindElement(shape->layout, VDUSAGE_POSITION, 0);
			const vertexElement *const colour = FindElement(shape->layout, VDUSAGE_COLOR, 0);

			if (!place || (place->type != VDTYPE_FLOAT3 && place->type != VDTYPE_FLOAT4) ||
				(uint32_t)place->offset + ElementBytes(place->type) > corners._stride ||
				(colour && (colour->type != VDTYPE_COLOR || (uint32_t)colour->offset + 4 > corners._stride)))
			{
				return;
			}

			// The corners there are: the ones the game says it filled, and never more than the buffer holds
			cornerStride = corners._stride;
			cornersHeld = (uint32_t)(cornerThing->bytes.size() / cornerStride);
			if (corners.GetSize() < cornersHeld)
			{
				cornersHeld = corners.GetSize();
			}

			indicesHeld = (uint32_t)(orderThing->bytes.size() / 2);
			if (order.GetSize() < indicesHeld)
			{
				indicesHeld = order.GetSize();
			}

			cornerBytes = cornerThing->bytes.data();
			orderNumbers = reinterpret_cast<const uint16_t *>(orderThing->bytes.data());

			// The colours, red first (or white, for a layout with none)
			try
			{
				colours.resize((size_t)cornersHeld * 4);
			}
			catch (const std::bad_alloc &)
			{
				return;
			}

			for (uint32_t i = 0; i < cornersHeld; i++)
			{
				uint8_t *const to = &colours[(size_t)i * 4];

				if (colour)
				{
					const uint8_t *const from = cornerBytes + (size_t)i * cornerStride + colour->offset;
					to[0] = from[2];
					to[1] = from[1];
					to[2] = from[0];
					to[3] = from[3];
				}
				else
				{
					to[0] = to[1] = to[2] = to[3] = 255;
				}
			}

			// Everything this list changes is put back at its end (EndList), as the seam asks
			glPushAttrib(GL_ALL_ATTRIB_BITS);
			glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);

			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			LoadTheProjection();
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			glLoadIdentity();

			glDisable(GL_LIGHTING);
			glDisable(GL_TEXTURE_2D);
			glDisable(GL_CULL_FACE);       // the game draws with Direct3D's culling off (d3_func.cpp sets D3DCULL_NONE)
			glDisable(GL_ALPHA_TEST);
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_LEQUAL);        // Direct3D's own default, which the game keeps
			glDepthMask(GL_TRUE);
			glShadeModel(GL_SMOOTH);
			glDisable(GL_BLEND);

			glEnableClientState(GL_VERTEX_ARRAY);
			glVertexPointer(place->type == VDTYPE_FLOAT4 ? 4 : 3, GL_FLOAT, (GLsizei)cornerStride, cornerBytes + place->offset);
			glEnableClientState(GL_COLOR_ARRAY);
			glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours.data());

			drawing = true;
		}

		void ClearDepth() override
		{
			if (!drawing)
			{
				return;
			}

			// Direct3D clears the depth whether its writes are on or not; OpenGL only while they are
			GLboolean writes = GL_TRUE;
			glGetBooleanv(GL_DEPTH_WRITEMASK, &writes);
			glDepthMask(GL_TRUE);
			glClear(GL_DEPTH_BUFFER_BIT);
			glDepthMask(writes);
		}

		void SetDepthWrites(bool on) override
		{
			if (drawing)
			{
				glDepthMask(on ? GL_TRUE : GL_FALSE);
			}
		}

		void SetPicture(uint32_t, texID_t) override {}
		void SetFiltering(uint32_t, enum FILTERING_MODE_ID) override {}
		void SetWrapping(uint32_t, enum TEXTURE_ADDRESS_MODE) override {}

		void SetSeeThrough(enum TRANSLUCENCY_TYPE mode, bool solidsBlend) override
		{
			if (!drawing)
			{
				return;
			}

			// The same kinds and factors as the Direct3D 9 renderer (render_seam.cpp), in OpenGL's names
			GLenum source = GL_ONE;
			GLenum destination = GL_ZERO;
			bool on = true;

			switch (mode)
			{
				case TRANSLUCENCY_OFF:
					if (solidsBlend)
					{
						source = GL_ONE_MINUS_SRC_ALPHA;
						destination = GL_SRC_ALPHA;
					}
					else
					{
						on = false;
					}
					break;
				case TRANSLUCENCY_NORMAL:          source = GL_SRC_ALPHA;           destination = GL_ONE_MINUS_SRC_ALPHA; break;
				case TRANSLUCENCY_COLOUR:          source = GL_ZERO;                destination = GL_SRC_COLOR;           break;
				case TRANSLUCENCY_INVCOLOUR:       source = GL_ZERO;                destination = GL_ONE_MINUS_SRC_COLOR; break;
				case TRANSLUCENCY_GLOWING:         source = GL_SRC_ALPHA;           destination = GL_ONE;                 break;
				case TRANSLUCENCY_BRIGHTEN:        source = GL_DST_COLOR;           destination = GL_ONE;                 break;
				case TRANSLUCENCY_DARKENINGCOLOUR: source = GL_ONE_MINUS_DST_COLOR; destination = GL_ZERO;                break;
				default:
					// Any other kind changes nothing, as on the old route
					return;
			}

			if (on)
			{
				glEnable(GL_BLEND);
				glBlendFunc(source, destination);
			}
			else
			{
				glDisable(GL_BLEND);
			}
		}

		void DrawTriangles(uint32_t cornerCount, uint32_t startIndex, uint32_t triangles) override
		{
			if (!drawing || triangles == 0)
			{
				return;
			}

			// Every number this draw reads has to be inside the order's numbers, and name a corner the buffer holds
			uint64_t const numbers = (uint64_t)triangles * 3;
			uint32_t const corners = cornerCount < cornersHeld ? cornerCount : cornersHeld;

			if ((uint64_t)startIndex + numbers > indicesHeld)
			{
				refusedDraws++;
				return;
			}

			for (uint64_t i = 0; i < numbers; i++)
			{
				if (orderNumbers[startIndex + i] >= corners)
				{
					refusedDraws++;
					return;
				}
			}

			glDrawElements(GL_TRIANGLES, (GLsizei)numbers, GL_UNSIGNED_SHORT, orderNumbers + startIndex);
		}

		void EndList() override
		{
			if (!drawing)
			{
				return;
			}

			glMatrixMode(GL_MODELVIEW);
			glPopMatrix();
			glMatrixMode(GL_PROJECTION);
			glPopMatrix();
			glPopClientAttrib();
			glPopAttrib();
			drawing = false;
		}

		// The whole-screen passes (the per-pixel lights) come later, with the shaders: for now each is taken and does nothing
		void ScreenTarget(void *) override {}
		void ScreenClear() override {}
		void ScreenShader(effectID_t) override {}
		void ScreenConstants(uint32_t, const float *, uint32_t) override {}
		void ScreenPicture(uint32_t, void *) override {}
		void ScreenStopReading(uint32_t) override {}
		void ScreenState(bool, bool) override {}
		void ScreenScissorOn(bool) override {}
		void ScreenScissorPart(const RECT &) override {}
		long ScreenRectangle() override { return 0; }

	private:
		// The game's projection, by OpenGL's rule for depth (see THE MATRIX at the top), or none at all before the game has set one
		void LoadTheProjection()
		{
			if (!haveProjection)
			{
				glLoadIdentity();
				return;
			}

			float m[16];
			memcpy(m, projection, sizeof m);

			// The depth column: each row's third number becomes twice itself less its fourth
			for (int row = 0; row < 4; row++)
			{
				m[row * 4 + 2] = 2.0f * m[row * 4 + 2] - m[row * 4 + 3];
			}

			glLoadMatrixf(m);
		}

		bool drawing = false;
		const uint8_t *cornerBytes = 0;
		uint32_t cornerStride = 0;
		uint32_t cornersHeld = 0;
		const uint16_t *orderNumbers = 0;
		uint32_t indicesHeld = 0;
		std::vector<uint8_t> colours;
	};
}

RenderBackend &RenderSeam_OpenGL()
{
	static OpenGLRenderer renderer;
	return renderer;
}

// How many draws the OpenGL renderer has refused, for a number in them that was outside its buffer
unsigned long RenderGL_RefusedDraws()
{
	return refusedDraws;
}

// ---- THE BUFFERS (renderer.h): kept in memory, as bytes ----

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

	vertexBuffer._vertexBuffer.vertexBuffer = thing;
	vertexBuffer._isLocked = false;
	return true;
}

bool R_ReleaseVertexBuffer(class VertexBuffer &vertexBuffer)
{
	delete vertexBuffer._vertexBuffer.vertexBuffer;
	vertexBuffer._vertexBuffer.vertexBuffer = 0;
	vertexBuffer._isLocked = false;
	return true;
}

// As Direct3D's Lock: an offset and a size of 0 and 0 mean the whole buffer
bool R_LockVertexBuffer(class VertexBuffer &vertexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, void **data, enum R_USAGE)
{
	RendererThing *const thing = vertexBuffer._vertexBuffer.vertexBuffer;

	if (!data || vertexBuffer._isLocked || !thing || offsetToLock > thing->bytes.size() || sizeToLock > thing->bytes.size() - offsetToLock)
	{
		return false;
	}

	*data = thing->bytes.data() + offsetToLock;
	vertexBuffer._isLocked = true;
	return true;
}

bool R_UnlockVertexBuffer(class VertexBuffer &vertexBuffer)
{
	if (!vertexBuffer._isLocked)
	{
		return false;
	}

	vertexBuffer._isLocked = false;
	return true;
}

// The seam's walk hands the buffers to BeginList itself, so there is nothing to set
bool R_SetVertexBuffer(class VertexBuffer &vertexBuffer)
{
	return vertexBuffer._vertexBuffer.vertexBuffer != 0;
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

	indexBuffer._indexBuffer.indexBuffer = thing;
	indexBuffer._isLocked = false;
	return true;
}

bool R_ReleaseIndexBuffer(class IndexBuffer &indexBuffer)
{
	delete indexBuffer._indexBuffer.indexBuffer;
	indexBuffer._indexBuffer.indexBuffer = 0;
	indexBuffer._isLocked = false;
	return true;
}

bool R_LockIndexBuffer(class IndexBuffer &indexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, uint16_t **data, enum R_USAGE)
{
	RendererThing *const thing = indexBuffer._indexBuffer.indexBuffer;

	if (!data || indexBuffer._isLocked || !thing || offsetToLock > thing->bytes.size() || sizeToLock > thing->bytes.size() - offsetToLock ||
		(offsetToLock & 1u))
	{
		return false;
	}

	*data = reinterpret_cast<uint16_t *>(thing->bytes.data() + offsetToLock);
	indexBuffer._isLocked = true;
	return true;
}

bool R_UnlockIndexBuffer(class IndexBuffer &indexBuffer)
{
	if (!indexBuffer._isLocked)
	{
		return false;
	}

	indexBuffer._isLocked = false;
	return true;
}

bool R_SetIndexBuffer(class IndexBuffer &indexBuffer)
{
	return indexBuffer._indexBuffer.indexBuffer != 0;
}

// ---- THE LAYOUT OF A BUFFER'S CORNERS: copied, because VertexDeclaration::Create forgets its own copy once this says yes ----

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
	return declaration.declaration != 0;
}

bool R_ReleaseVertexDeclaration(class VertexDeclaration &declaration)
{
	delete declaration.declaration;
	declaration.declaration = 0;
	return true;
}

// ---- THE SHADERS' NUMBERS: only register 0's matrix is kept, the projection the next list is drawn with ----

bool R_SetVertexShaderConstant(r_VertexShader &, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	if (registerIndex == 0 && type == CONST_MATRIX && constantData)
	{
		memcpy(projection, constantData, sizeof projection);
		haveProjection = true;
	}

	return true;
}

// ---- STRAIGHT TO THE CARD (renderer.h's R_Straight* and R_SetPlainPicture) ----
// RenderList::DrawOpaqueAgain draws a list a second time with these, for the light passes and the level editor's tint and lines. Neither runs on
// OpenGL yet, so these set nothing for now; each gets its body when its pass is drawn here and can be seen. What Direct3D 9 sets for each
// (win32/d3_func.cpp) is said beside it. The picture on a stage (R_StraightSetPicture) is the pictures' own file's, render_gl_textures.cpp.

void R_StraightSetFiltering(uint32_t, enum FILTERING_MODE_ID)   // Direct3D: the stage's filter close up and far away, smooth or not
{
}

void R_StraightTakePictureOff(uint32_t)   // Direct3D: no picture on the stage
{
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
