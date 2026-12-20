// gl_surface_pictures_test.cpp: tries avpx/renderer/opengl/render_gl_surface_pictures.cpp against the things a broken or hostile machine hands it. Written 2026-12-15 for the AvP port (the hostile-input tests of the
// OpenGL surface pictures).
//
// NO WINDOW, NO CARD, NO X SERVER. What the file asks of the outside (the window's size, the card's pictures, the eleven OpenGL calls it makes, the list of normals, the relief pictures' switch, the
// game's own record of its shaders) is a FAKE in this file, so each answer the real ones could give, the bad ones too, is a line here, and the test can count what the file did with it. The OpenGL calls
// are a little state machine, so "the card's settings are put back as found" is checked by looking at them before and after. render_gl_surface_pictures.cpp itself is the real file.
//
// EACH CHECK NAMES THE REAL INPUT IT STANDS FOR:
//   no window yet            the renderer asks before the context is made, or the run has no screen (-renderheadless)
//   a window of no size      PlatformGL_Size says 0 x 0, 640 x 0, or negative (a minimised window)
//   the ordinary case        the distance picture made, then the surface pictures that take it as their first; asked again, nothing is made again
//   the window is resized    both are given back, the surface pictures first (they share the distance picture), and made again at the new size
//   the card won't make them a picture refused (no memory, a size past the card's most, 20000 x 20000): nothing is kept (the distance picture too is given back when only the surface pictures were
//                            refused), the log says so once, and the card is not asked again every frame; it is asked again when the window's size changes, as the log says
//   a window dragged        the window is dragged through ten sizes while the card refuses: one ask for each size (two for the surface pictures), and the log has not grown, not one line for each size
//   the card can't draw them no R32F or RGBA8 targets; or the shaders or the list of normals are not there: nothing about the screen's size changes that, so a new size does not ask again (Release does)
//   a draw with no axes      worldAxes is NULL (the caller's numbers are missing)
//   no depth to copy         the world's depth won't copy into the surface pictures, or the card won't bind them: the draw says no, the screen is bound again, and every card setting is as it was found
//   adding to a list drawn   addToWhatIsThere keeps what is in the pictures: nothing is cleared
//   a whole draw             the list drawn once with the card set as the file says while it is, and every setting as found after; relief asked for where a level has no maps (or -reliefoff, or the card has
//                            no tangents) is drawn without it, exactly as if it had not been asked for
//   giving back, twice       Release twice gives nothing back twice, and a failure is forgotten by it
//   the renderer's start and end   the list of normals made for the main list's corners; with a card that can't draw them the relief pictures are turned off (a level's maps would be made for nothing);
//                            the end gives back everything and says how many draws it was asked for
//   the relief switch        -reliefoff, no relief shader, no tangents, no maps made: relief is not drawn
//   the relief walk's numbers the depth is 0 with no walk whatever the player's setting, and the two flips are 1 or -1
// Prints "N ok, M failed". Needs no DISPLAY.

#include "surface_pictures.h"
#include "render_gl_surface_pictures.h"

#include <GL/glcorearb.h>

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"
#include "render_gl_passes.h"
#include "render_tripwire.h"
#include "platform_gl.h"
#include "RenderList.h"
#include "ShaderManager.h"
#include "surface_normals.h"
#include "texture_relief.h"
#include "view_switches.h"
#include "render_start.h"
#include "render_gl_shadow_mask.h"
#include "logstring.h"

#include <math.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#define TRACE(what) do { if (getenv("AVP_TEST_TRACE")) { fprintf(stderr, "      [the file calls] %s\n", what); } } while (0)

static int passed = 0;
static int failed = 0;

static void Check(const char *name, bool held, long long a = 0, long long b = 0)
{
	if (getenv("AVP_TEST_TRACE"))
	{
		printf("  %s  %s\n", held ? "ok    " : "FAILED", name);   // AVP_TEST_TRACE=1 says every check, so that a crash shows where it was
	}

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

// ---- the game's log
static std::vector<std::string> logged;

void LogString(const std::string &line)
{
	logged.push_back(line);
}

static int LoggedLinesWith(const char *words)
{
	int count = 0;

	for (size_t i = 0; i < logged.size(); i++)
	{
		count += logged[i].find(words) != std::string::npos ? 1 : 0;
	}

	return count;
}

// ---- a run with no screen
bool Headless = false;
bool HeadlessControl = false;

// ---- the game's own record of its shaders and its lists, which the file only reads
RenderCommon d3d;
RenderList *mainList = NULL;
float ShadowSurfaceBias = 0.0f;

bool ReliefHeightFlipped = false;
bool ReliefTiltFlipped = false;
float ReliefDepthNow = 0.0f;

static int aDeclaration = 0;   // d3d.surfaceDecl only has to be there

// ---- the relief pictures' switch: the real class's switch and the answer "are the pictures made", the rest of it left out (texture_relief.cpp needs the whole texture manager)
static bool reliefPicturesMade = false;

TextureRelief::TextureRelief(size_t mostBytes, size_t mostHandMadeBytes, size_t mostTries)
: mostBytesHeld(mostBytes), mostHandMadeBytesHeld(mostHandMadeBytes), limitWasLogged(false), on(true), autoGenerate(false), flatPictureMade(false), flatPicture(0),
  picturesHeld(0), bytesHeld(0), handMadeBytesHeld(0), mostHandMadeTries(mostTries), handMadeTries(0), handMadeBytesTried(0), stoppedTryingWasLogged(false), mapsNotThere(0), levelNumber(1)
{
}

void TextureRelief::TurnOff()
{
	on = false;
}

bool TextureRelief::IsOn() const
{
	return on;
}

bool TextureRelief::IsReady() const
{
	return on && reliefPicturesMade;
}

TextureRelief textureRelief;

// ---- what the file draws with, never reached by a draw that is refused before it: here so that the program links, and counted so that a draw that goes too far is seen
static int listDrawn = 0;
static int effectsSet = 0;
static int lastEffect = -2;
static class VertexDeclaration *lastDeclaration = NULL;
static bool lastWithRelief = false;
static bool lastWithHeight = false;
static bool lastBackwards = false;
static bool stageReadsCopies[8] = { false, false, false, false, false, false, false, false };
static bool seenStageReadsCopies[8] = { false, false, false, false, false, false, false, false };
static int smallerCopyCalls = 0;
static void SeeTheCard();   // keeps what the card is set to at the moment the list is drawn (below, where the card is)

void RenderList::DrawOpaqueAgain(class VertexDeclaration *declaration, bool withRelief, bool withHeight, bool backwards, bool, bool)
{
	TRACE("RenderList::DrawOpaqueAgain");
	listDrawn++;
	lastDeclaration = declaration;
	lastWithRelief = withRelief;
	lastWithHeight = withHeight;
	lastBackwards = backwards;
	memcpy(seenStageReadsCopies, stageReadsCopies, sizeof(stageReadsCopies));
	SeeTheCard();
}

bool EffectManager::SetActive(effectID_t effect)
{
	TRACE("EffectManager::SetActive");
	effectsSet++;
	lastEffect = (int)effect;
	return true;
}

void R_StraightSetFiltering(uint32_t, enum FILTERING_MODE_ID)
{
}

static int anEffectManager = 0;   // d3d.effectSystem only has to be there: the fake SetActive never reads it
static int aRenderList = 0;       // and so for mainList and the fake DrawOpaqueAgain

// ---- the list of normals
static bool normalsReady = false;
static bool tangentsReady = false;
static int normalsCreates = 0;
static uint32_t normalsCreatedFor = 0;
static int normalsReleases = 0;

void SurfaceNormals_Create(uint32_t vertices)
{
	normalsCreates++;
	normalsCreatedFor = vertices;
}

void SurfaceNormals_Release()
{
	normalsReleases++;
}

bool SurfaceNormals_Ready()
{
	return normalsReady;
}

bool SurfaceNormals_TangentsReady()
{
	return tangentsReady;
}

void SurfaceNormals_UseList()
{
	TRACE("SurfaceNormals_UseList");
}

void SurfaceNormals_StopUsingList()
{
}

void SurfaceNormals_UseTangents()
{
}

void SurfaceNormals_StopUsingTangents()
{
}

// ---- the shadow mask, which the end of the renderer gives back
static int maskReleases = 0;

void GLShadowMask_Release()
{
	maskReleases++;
}

// ---- the shaders' numbers a draw sets
static std::vector<float> pixelRegisters;
static uint32_t pixelRegistersFirst = 99;
static int pixelRegisterCalls = 0;

bool RenderGL_SetPixelRegisters(uint32_t first, const float *values, uint32_t count)
{
	TRACE("RenderGL_SetPixelRegisters");
	if (getenv("AVP_TEST_TRACE")) { fprintf(stderr, "         first %u count %u values %p\n", (unsigned)first, (unsigned)count, (const void *)values); }
	if (getenv("AVP_TEST_TRACE")) { fprintf(stderr, "         the vector holds %lu, has room for %lu, at %p; first value %f last %f\n", (unsigned long)pixelRegisters.size(), (unsigned long)pixelRegisters.capacity(), (const void *)pixelRegisters.data(), values[0], values[15]); }
	pixelRegisterCalls++;
	pixelRegistersFirst = first;
	pixelRegisters.assign(values, values + count * 4);
	return true;
}

bool RenderGL_SetVertexRegisters(uint32_t, const float *, uint32_t)
{
	TRACE("RenderGL_SetVertexRegisters");
	return true;
}

void RenderGL_SetStageReadsSmallerCopies(uint32_t stage, bool on)
{
	TRACE("RenderGL_SetStageReadsSmallerCopies");
	smallerCopyCalls++;

	if (stage < 8)
	{
		stageReadsCopies[stage] = on;
	}
}

// ---- the window and the card's OpenGL calls: a little state machine of the settings the file changes
struct CardState
{
	bool depthTest, blend, cull, stencil, offsetFill;
	GLboolean depthWrites;
	GLboolean colourWrites[4];
	GLint depthFunction;
	GLfloat offsetFactor, offsetUnits;
	GLint viewport[4];
};

static CardState card;
static CardState seenWhileDrawn;

static void SeeTheCard()
{
	seenWhileDrawn = card;
}

static bool *SwitchOf(GLenum what)
{
	switch (what)
	{
		case GL_DEPTH_TEST: return &card.depthTest;
		case GL_BLEND: return &card.blend;
		case GL_CULL_FACE: return &card.cull;
		case GL_STENCIL_TEST: return &card.stencil;
		case GL_POLYGON_OFFSET_FILL: return &card.offsetFill;
		default: return NULL;
	}
}

static GLboolean FakeIsEnabled(GLenum what)
{
	bool *const kept = SwitchOf(what);

	return (kept && *kept) ? GL_TRUE : GL_FALSE;
}

static void FakeEnable(GLenum what)
{
	bool *const kept = SwitchOf(what);

	if (kept)
	{
		*kept = true;
	}
}

static void FakeDisable(GLenum what)
{
	bool *const kept = SwitchOf(what);

	if (kept)
	{
		*kept = false;
	}
}

static void FakeGetIntegerv(GLenum what, GLint *data)
{
	if (what == GL_DEPTH_FUNC)
	{
		data[0] = card.depthFunction;
	}
	else if (what == GL_VIEWPORT)
	{
		memcpy(data, card.viewport, sizeof(card.viewport));
	}
}

static void FakeGetBooleanv(GLenum what, GLboolean *data)
{
	if (what == GL_DEPTH_WRITEMASK)
	{
		data[0] = card.depthWrites;
	}
	else if (what == GL_COLOR_WRITEMASK)
	{
		memcpy(data, card.colourWrites, sizeof(card.colourWrites));
	}
}

static void FakeGetFloatv(GLenum what, GLfloat *data)
{
	if (what == GL_POLYGON_OFFSET_FACTOR)
	{
		data[0] = card.offsetFactor;
	}
	else if (what == GL_POLYGON_OFFSET_UNITS)
	{
		data[0] = card.offsetUnits;
	}
}

static void FakeDepthFunc(GLenum function)
{
	card.depthFunction = (GLint)function;
}

static void FakeDepthMask(GLboolean on)
{
	card.depthWrites = on;
}

static void FakeColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha)
{
	card.colourWrites[0] = red;
	card.colourWrites[1] = green;
	card.colourWrites[2] = blue;
	card.colourWrites[3] = alpha;
}

static void FakePolygonOffset(GLfloat factor, GLfloat units)
{
	card.offsetFactor = factor;
	card.offsetUnits = units;
}

static void FakeViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
	card.viewport[0] = x;
	card.viewport[1] = y;
	card.viewport[2] = width;
	card.viewport[3] = height;
}

static bool contextReady = false;
static bool sizeKnown = false;
static int windowWidth = 0;
static int windowHeight = 0;

bool PlatformGL_IsReady(void)
{
	return contextReady;
}

bool PlatformGL_Size(int *width, int *height)
{
	if (!sizeKnown || !width || !height)
	{
		return false;
	}

	*width = windowWidth;
	*height = windowHeight;
	return true;
}

void *PlatformGL_ProcAddress(const char *name)
{
#define FAKE_OF(gl_name, function) if (strcmp(name, gl_name) == 0) { return reinterpret_cast<void *>(&function); }
	FAKE_OF("glIsEnabled", FakeIsEnabled)
	FAKE_OF("glEnable", FakeEnable)
	FAKE_OF("glDisable", FakeDisable)
	FAKE_OF("glGetIntegerv", FakeGetIntegerv)
	FAKE_OF("glGetBooleanv", FakeGetBooleanv)
	FAKE_OF("glGetFloatv", FakeGetFloatv)
	FAKE_OF("glDepthFunc", FakeDepthFunc)
	FAKE_OF("glDepthMask", FakeDepthMask)
	FAKE_OF("glColorMask", FakeColorMask)
	FAKE_OF("glPolygonOffset", FakePolygonOffset)
	FAKE_OF("glViewport", FakeViewport)
#undef FAKE_OF
	return NULL;
}

// ---- the card's pictures
static const int kCardsMostSide = 16384;   // as render_gl_targets.cpp's own most
static bool canDraw = true;
static bool refuseDistance = false;
static bool refuseSurface = false;
static int nextTarget = 100;
static std::vector<int> made;              // not given back
static int distanceCreates = 0;
static int surfaceCreates = 0;
static int lastShare = -1;
static int lastCreateWidth = 0;
static int lastCreateHeight = 0;
static std::vector<int> releaseOrder;
static int badReleases = 0;
static int releaseAlls = 0;
static bool depthCopyWorks = true;
static int copyCalls = 0;
static bool bindWorks = true;
static int bound = -1;                     // 0 is the screen
static int bindScreenCalls = 0;
static int clearCalls = 0;
static std::vector<int> clearedTargets;
static std::vector<int> clearedOutputs;
static std::vector<float> clearedFirstValues;

static bool IsMade(int id)
{
	for (size_t i = 0; i < made.size(); i++)
	{
		if (made[i] == id)
		{
			return true;
		}
	}

	return false;
}

bool GLTarget_CanDrawInto(GLTargetColour)
{
	return canDraw;
}

GLTargetId GLTarget_CreateDistancePicture(int width, int height)
{
	distanceCreates++;
	lastCreateWidth = width;
	lastCreateHeight = height;

	if (refuseDistance || width < 1 || height < 1 || width > kCardsMostSide || height > kCardsMostSide)
	{
		return 0;
	}

	made.push_back(nextTarget);
	return nextTarget++;
}

GLTargetId GLTarget_CreateSurfacePictures(int width, int height, GLTargetId distancePicture)
{
	surfaceCreates++;
	lastShare = distancePicture;

	// a picture taken from what is not there is refused, as render_gl_targets.cpp does
	if (refuseSurface || !IsMade(distancePicture) || width < 1 || height < 1 || width > kCardsMostSide || height > kCardsMostSide)
	{
		return 0;
	}

	made.push_back(nextTarget);
	return nextTarget++;
}

void GLTarget_Release(GLTargetId id)
{
	if (id == 0)
	{
		return;
	}

	for (size_t i = 0; i < made.size(); i++)
	{
		if (made[i] == id)
		{
			made.erase(made.begin() + (long)i);
			releaseOrder.push_back(id);
			return;
		}
	}

	badReleases++;
}

void GLTarget_ReleaseAll(void)
{
	releaseAlls++;
	made.clear();
}

bool GLTarget_Bind(GLTargetId id)
{
	if (!bindWorks || !IsMade(id))
	{
		return false;
	}

	bound = id;
	return true;
}

void GLTarget_BindScreen(void)
{
	bindScreenCalls++;
	bound = 0;
}

// The level editor's box: after a draw puts the card back, the view's own viewport is put back too (render_gl_screen.cpp makes it; the surface pictures call it). Not linked here, so it is stood in, and COUNTED
static int viewportCalls = 0;

void RenderGL_ApplyTheScreenViewport()
{
	viewportCalls++;
}

bool GLTarget_CopyWorldDepth(GLTargetId id)
{
	copyCalls++;
	return depthCopyWorks && IsMade(id);
}

bool GLTarget_ClearColour(GLTargetId id, int output, float red, float, float, float)
{
	clearCalls++;
	clearedTargets.push_back(id);
	clearedOutputs.push_back(output);
	clearedFirstValues.push_back(red);
	return IsMade(id);
}

void *GLTarget_PictureHandle(GLTargetId id, int output)
{
	return IsMade(id) ? reinterpret_cast<void *>((size_t)(id * 8 + output + 1)) : NULL;
}

// ---- helpers
static void WindowIs(int width, int height)
{
	sizeKnown = true;
	windowWidth = width;
	windowHeight = height;
}

static bool SameCard(const CardState &a, const CardState &b)
{
	return a.depthTest == b.depthTest && a.blend == b.blend && a.cull == b.cull && a.stencil == b.stencil && a.offsetFill == b.offsetFill && a.depthWrites == b.depthWrites
		&& memcmp(a.colourWrites, b.colourWrites, sizeof(a.colourWrites)) == 0 && a.depthFunction == b.depthFunction && a.offsetFactor == b.offsetFactor && a.offsetUnits == b.offsetUnits
		&& memcmp(a.viewport, b.viewport, sizeof(a.viewport)) == 0;
}

// settings that are none of the defaults of the draw, so that a draw that leaves any of them changed is seen
static void TheCardIsInAnOddState()
{
	card.depthTest = false;
	card.blend = true;
	card.cull = true;
	card.stencil = true;
	card.offsetFill = false;
	card.depthWrites = GL_TRUE;
	card.colourWrites[0] = GL_TRUE;
	card.colourWrites[1] = GL_FALSE;
	card.colourWrites[2] = GL_TRUE;
	card.colourWrites[3] = GL_FALSE;
	card.depthFunction = (GLint)GL_GREATER;
	card.offsetFactor = 3.0f;
	card.offsetUnits = 4.0f;
	card.viewport[0] = 5;
	card.viewport[1] = 6;
	card.viewport[2] = 7;
	card.viewport[3] = 8;
}

static const float kAxes[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };

static bool Draw(bool addToWhatIsThere = false, const float *axes = kAxes)
{
	return SurfacePictures_Draw(NULL, NULL, axes, false, false, false, false, addToWhatIsThere);
}

static int drawsAsked = 0;   // how many times this test called Draw: the end of the renderer says the same number
static int drawsDone = 0;     // and how many of them said yes

static bool AskedDraw(bool addToWhatIsThere = false, const float *axes = kAxes)
{
	drawsAsked++;

	bool const done = Draw(addToWhatIsThere, axes);

	drawsDone += done ? 1 : 0;
	return done;
}

static bool AskedDrawWith(bool relief, bool march, bool backwards)
{
	drawsAsked++;

	bool const done = SurfacePictures_Draw(NULL, NULL, kAxes, relief, false, march, backwards, false);

	drawsDone += done ? 1 : 0;
	return done;
}

// the relief pictures' switch is turned on again: the class can only be turned off, so it is made again in its own place
static void ReliefIsOn()
{
	textureRelief.~TextureRelief();
	new (&textureRelief) TextureRelief();
}

static void NoDrawSeenYet()
{
	listDrawn = 0;
	effectsSet = 0;
	lastEffect = -2;
	lastDeclaration = NULL;
	lastWithRelief = false;
	lastWithHeight = false;
	lastBackwards = false;
	memset(seenStageReadsCopies, 0, sizeof(seenStageReadsCopies));
}

int main()
{
	setvbuf(stdout, NULL, _IOLBF, 0);   // a line at a time, so that what a crash leaves is seen

	d3d.surfaceEffect = 7;
	d3d.surfaceDecl = reinterpret_cast<class VertexDeclaration *>(&aDeclaration);
	d3d.surfaceReliefEffect = kNullEffectID;
	d3d.surfaceReliefDecl = NULL;
	d3d.effectSystem = reinterpret_cast<class EffectManager *>(&anEffectManager);
	mainList = reinterpret_cast<RenderList *>(&aRenderList);

	// ---- no window yet, and a run with no screen
	contextReady = false;
	Check("no context yet: the card can't draw them", !SurfacePictures_CardCanDrawThem(NULL));
	Check("no context yet: not ready", !SurfacePictures_Ready(NULL));
	Check("no context yet: no targets", GLSurfacePictures_DistanceTarget() == 0 && GLSurfacePictures_Target() == 0);
	Check("no context yet: no pointer for the distance picture", GLSurfacePictures_DistanceHandle() == NULL);
	Check("no context yet: nothing to clear, nothing to empty", !GLSurfacePictures_ClearDistance() && !GLSurfacePictures_Empty());
	Check("no context yet: a draw says no", !AskedDraw());
	Check("no context yet: nothing was asked of the card", distanceCreates == 0 && surfaceCreates == 0 && clearCalls == 0 && copyCalls == 0, distanceCreates, clearCalls);

	contextReady = true;
	Headless = true;
	Check("a run with no screen: the card can't draw them", !SurfacePictures_CardCanDrawThem(NULL));
	Headless = false;

	// ---- a window of no size
	normalsReady = true;
	static const int kNoSizes[][2] = { { 0, 0 }, { 640, 0 }, { 0, 480 }, { -5, -5 }, { -1, 480 } };

	sizeKnown = false;
	Check("a context but a window with no size: no targets", !GLSurfacePictures_MakeTargets());

	for (size_t i = 0; i < sizeof(kNoSizes) / sizeof(kNoSizes[0]); i++)
	{
		WindowIs(kNoSizes[i][0], kNoSizes[i][1]);
		Check("a window of no size: no targets", !GLSurfacePictures_MakeTargets(), kNoSizes[i][0], kNoSizes[i][1]);
	}

	Check("a window of no size: the card is not asked for a picture", distanceCreates == 0 && surfaceCreates == 0, distanceCreates, surfaceCreates);

	// ---- the ordinary case: 640 x 480
	WindowIs(640, 480);
	Check("640 x 480: the card can draw them", SurfacePictures_CardCanDrawThem(NULL));
	Check("640 x 480: ready", SurfacePictures_Ready(NULL));

	int const distance = GLSurfacePictures_DistanceTarget();
	int const surface = GLSurfacePictures_Target();

	Check("640 x 480: both targets are made, and are two pictures", distance != 0 && surface != 0 && distance != surface && IsMade(distance) && IsMade(surface), distance, surface);
	Check("640 x 480: the distance picture was made first and the surface pictures take it", distanceCreates == 1 && surfaceCreates == 1 && lastShare == distance, distanceCreates, lastShare);
	Check("640 x 480: made at the window's size", lastCreateWidth == 640 && lastCreateHeight == 480, lastCreateWidth, lastCreateHeight);
	Check("640 x 480: the distance picture has a pointer for the game to pass it by", GLSurfacePictures_DistanceHandle() != NULL && SurfacePictures_Normal() != NULL && SurfacePictures_Colour() != NULL);
	Check("640 x 480: asked again, nothing is made again", GLSurfacePictures_MakeTargets() && distanceCreates == 1 && surfaceCreates == 1 && GLSurfacePictures_Target() == surface, distanceCreates, surfaceCreates);

	clearCalls = 0;
	clearedTargets.clear();
	clearedOutputs.clear();
	clearedFirstValues.clear();
	Check("the distance picture is cleared to far (1)", GLSurfacePictures_ClearDistance() && clearCalls == 1 && clearedTargets[0] == distance && clearedOutputs[0] == 0 && clearedFirstValues[0] == 1.0f, clearCalls);

	clearCalls = 0;
	clearedTargets.clear();
	clearedOutputs.clear();
	clearedFirstValues.clear();
	Check("Empty clears all three: far in the distance, nothing in the normals and the colour", GLSurfacePictures_Empty() && clearCalls == 3 && clearedTargets[0] == distance && clearedFirstValues[0] == 1.0f
		&& clearedTargets[1] == surface && clearedOutputs[1] == 1 && clearedFirstValues[1] == 0.0f && clearedTargets[2] == surface && clearedOutputs[2] == 2 && clearedFirstValues[2] == 0.0f, clearCalls);

	// ---- a draw with no axes
	TheCardIsInAnOddState();
	CardState const odd = card;

	clearCalls = 0;
	copyCalls = 0;
	Check("a draw with no axes (NULL) says no", !AskedDraw(false, NULL));
	Check("a draw with no axes: nothing cleared, nothing copied, the card as found", clearCalls == 0 && copyCalls == 0 && SameCard(card, odd), clearCalls, copyCalls);

	// ---- no depth to copy: the draw is refused after it has begun, and puts the card back
	depthCopyWorks = false;
	TheCardIsInAnOddState();
	clearCalls = 0;
	copyCalls = 0;
	bindScreenCalls = 0;
	clearedTargets.clear();
	clearedOutputs.clear();
	Check("the world's depth won't copy: the draw says no", !AskedDraw());
	Check("the world's depth won't copy: it was tried, once", copyCalls == 1, copyCalls);
	Check("the world's depth won't copy: every setting of the card is as it was found", SameCard(card, odd));
	Check("the world's depth won't copy: the screen is bound again", bindScreenCalls == 1 && bound == 0, bindScreenCalls, bound);
	Check("the world's depth won't copy: the normals and the colour were emptied first, as a draw does", clearCalls == 2 && clearedTargets[0] == surface && clearedOutputs[0] == 1 && clearedOutputs[1] == 2, clearCalls);

	// adding to a list drawn early: what is in the pictures stays
	TheCardIsInAnOddState();
	clearCalls = 0;
	Check("adding to a list drawn early, no depth to copy: the draw says no", !AskedDraw(true));
	Check("adding to a list drawn early: nothing is cleared", clearCalls == 0, clearCalls);
	Check("adding to a list drawn early: every setting of the card is as it was found", SameCard(card, odd));

	// the card won't bind them
	depthCopyWorks = true;
	bindWorks = false;
	TheCardIsInAnOddState();
	bindScreenCalls = 0;
	Check("the card won't bind the pictures: the draw says no", !AskedDraw());
	Check("the card won't bind the pictures: the card as found, the screen bound again", SameCard(card, odd) && bindScreenCalls == 1, bindScreenCalls);
	bindWorks = true;
	Check("nothing of a refused draw went on to the list or the shaders", listDrawn == 0 && effectsSet == 0, listDrawn, effectsSet);

	// ---- a whole draw
	ShadowSurfaceBias = -0.000001f;   // the game's own default
	TheCardIsInAnOddState();
	CardState const beforeDraw = card;
	int const viewportBefore = viewportCalls;

	NoDrawSeenYet();
	Check("a whole draw says yes", AskedDraw());
	Check("a whole draw puts the editor's viewport back, once, after the card's settings", viewportCalls == viewportBefore + 1, viewportCalls, viewportBefore + 1);
	Check("a whole draw: the list is drawn once, with the surface shader and its layout, with no relief", listDrawn == 1 && lastEffect == 7 && lastDeclaration == d3d.surfaceDecl && !lastWithRelief && !lastWithHeight && !lastBackwards, listDrawn, lastEffect);
	Check("while the list is drawn: depth tested against the world's (not greater), no depth written", seenWhileDrawn.depthTest && seenWhileDrawn.depthFunction == (GLint)GL_LEQUAL && seenWhileDrawn.depthWrites == GL_FALSE, seenWhileDrawn.depthTest, seenWhileDrawn.depthFunction);
	Check("while the list is drawn: every colour written, nothing mixed, both sides, no stencil", seenWhileDrawn.colourWrites[0] == GL_TRUE && seenWhileDrawn.colourWrites[1] == GL_TRUE && seenWhileDrawn.colourWrites[2] == GL_TRUE
		&& seenWhileDrawn.colourWrites[3] == GL_TRUE && !seenWhileDrawn.blend && !seenWhileDrawn.cull && !seenWhileDrawn.stencil);
	Check("while the list is drawn: the surfaces are a hair nearer, as many steps of the depth buffer as the game's bias says", seenWhileDrawn.offsetFill && seenWhileDrawn.offsetFactor == 0.0f && fabs(seenWhileDrawn.offsetUnits - (-0.000001f * 16777216.0f)) < 0.001, (long long)(seenWhileDrawn.offsetUnits * 1000));
	Check("a whole draw: every setting of the card is as it was found, and the screen is bound again", SameCard(card, beforeDraw) && bound == 0);
	Check("a whole draw: no stage is left reading smaller copies", !stageReadsCopies[1] && !stageReadsCopies[2] && !seenStageReadsCopies[1] && !seenStageReadsCopies[2]);

	ShadowSurfaceBias = 0.0f;
	NoDrawSeenYet();
	AskedDraw();
	Check("a bias of 0 is no offset", seenWhileDrawn.offsetUnits == 0.0f && seenWhileDrawn.offsetFactor == 0.0f, (long long)seenWhileDrawn.offsetUnits);
	ShadowSurfaceBias = 3.0f / 16777216.0f;
	NoDrawSeenYet();
	AskedDraw();
	Check("a bias of 3 steps is an offset of 3 units", fabs(seenWhileDrawn.offsetUnits - 3.0f) < 0.001, (long long)(seenWhileDrawn.offsetUnits * 1000));
	ShadowSurfaceBias = -0.000001f;

	// relief asked for, and a level without maps (-reliefoff, no relief shader, no tangents, no maps made): drawn as if it had not been asked for
	d3d.surfaceReliefEffect = kNullEffectID;
	NoDrawSeenYet();
	Check("relief asked for with no relief shader: the draw is made", AskedDrawWith(true, true, false));
	Check("relief asked for with no relief shader: drawn without it, the plain shader and layout", lastEffect == 7 && lastDeclaration == d3d.surfaceDecl && !lastWithRelief && !lastWithHeight && !seenStageReadsCopies[1] && !seenStageReadsCopies[2], lastEffect);

	d3d.surfaceReliefEffect = 9;
	d3d.surfaceReliefDecl = reinterpret_cast<class VertexDeclaration *>(&aRenderList);
	tangentsReady = false;
	reliefPicturesMade = true;
	NoDrawSeenYet();
	AskedDrawWith(true, true, false);
	Check("relief asked for with no tangents: drawn without it", lastEffect == 7 && !lastWithRelief && !lastWithHeight, lastEffect);

	tangentsReady = true;
	reliefPicturesMade = false;
	NoDrawSeenYet();
	AskedDrawWith(true, true, false);
	Check("relief asked for and no maps made (a level with none): drawn without it", lastEffect == 7 && !lastWithRelief && !lastWithHeight, lastEffect);

	reliefPicturesMade = true;
	NoDrawSeenYet();
	AskedDrawWith(true, true, false);
	Check("relief asked for and everything there: the relief shader and its layout, relief and the walk on", lastEffect == 9 && lastDeclaration == d3d.surfaceReliefDecl && lastWithRelief && lastWithHeight, lastEffect);
	Check("the relief draw reads the normal map and the depth map through their smaller copies, as Direct3D 9 does", seenStageReadsCopies[1] && seenStageReadsCopies[2]);
	Check("the relief draw gives the stages back: none reads smaller copies after", !stageReadsCopies[1] && !stageReadsCopies[2]);
	Check("the relief draw leaves the card as it found it", SameCard(card, beforeDraw));

	NoDrawSeenYet();
	AskedDrawWith(true, false, false);
	Check("relief with no walk: the relief shader, no walk, only the normal map reads smaller copies", lastEffect == 9 && lastWithRelief && !lastWithHeight && seenStageReadsCopies[1] && !seenStageReadsCopies[2]);

	NoDrawSeenYet();
	AskedDrawWith(false, true, false);
	Check("a walk asked for without relief: the plain draw (a walk is a part of relief)", lastEffect == 7 && !lastWithRelief && !lastWithHeight && !seenStageReadsCopies[1] && !seenStageReadsCopies[2]);

	NoDrawSeenYet();
	AskedDrawWith(false, false, true);
	Check("a draw backwards (to find where polygons tie) is a draw of the list backwards", lastBackwards && lastEffect == 7);

	ReliefIsOn();
	d3d.surfaceReliefEffect = kNullEffectID;
	d3d.surfaceReliefDecl = NULL;
	tangentsReady = false;
	reliefPicturesMade = false;

	// ---- the window is resized: the surface pictures are given back first, they share the distance picture
	releaseOrder.clear();
	WindowIs(800, 600);
	Check("800 x 600: ready", SurfacePictures_Ready(NULL));
	Check("800 x 600: the old pair was given back, the surface pictures first, and nothing twice", releaseOrder.size() == 2 && releaseOrder[0] == surface && releaseOrder[1] == distance && badReleases == 0, (long long)releaseOrder.size(), badReleases);
	Check("800 x 600: a new pair at the new size", made.size() == 2 && lastCreateWidth == 800 && lastCreateHeight == 600 && GLSurfacePictures_Target() != surface, (long long)made.size(), lastCreateWidth);

	// ---- the card won't make them: the distance picture is refused
	SurfacePictures_Release();
	Check("the end of the targets: Release gives back both, once", made.empty() && badReleases == 0, (long long)made.size(), badReleases);

	WindowIs(1024, 768);
	refuseDistance = true;
	distanceCreates = 0;
	surfaceCreates = 0;
	Check("the card refuses the distance picture: not ready", !SurfacePictures_Ready(NULL));
	Check("the card refuses the distance picture: nothing kept, no surface pictures asked for", made.empty() && GLSurfacePictures_Target() == 0 && GLSurfacePictures_DistanceTarget() == 0 && surfaceCreates == 0, (long long)made.size(), surfaceCreates);
	Check("the card refuses the distance picture: the log says so, once", LoggedLinesWith("the card wouldn't make them") == 1, LoggedLinesWith("the card wouldn't make them"));
	Check("the card refuses the distance picture: not asked again the next frame, nor the one after", !GLSurfacePictures_MakeTargets() && !GLSurfacePictures_MakeTargets() && distanceCreates == 1 && LoggedLinesWith("the card wouldn't make them") == 1, distanceCreates);
	Check("the card refuses the distance picture: a draw says no, and is counted with no targets", !AskedDraw() && GLSurfacePictures_DistanceTarget() == 0);

	// the log said they stay off until the screen's size changes: so a change of size asks again
	refuseDistance = false;
	WindowIs(1280, 720);
	Check("the window's size changed after a refusal, and the card takes it now: ready (the log says they stay off until the size changes)", SurfacePictures_Ready(NULL) && GLSurfacePictures_Target() != 0, distanceCreates, surfaceCreates);
	SurfacePictures_Release();

	// ---- the card makes the distance picture and refuses the surface pictures: the distance picture is not kept
	refuseSurface = true;
	WindowIs(1024, 768);
	distanceCreates = 0;
	surfaceCreates = 0;
	releaseOrder.clear();
	Check("the card refuses the surface pictures: not ready", !SurfacePictures_Ready(NULL));
	Check("the card refuses the surface pictures: the distance picture that was made is given back, and nothing is kept", made.empty() && releaseOrder.size() == 1 && badReleases == 0, (long long)made.size(), (long long)releaseOrder.size());
	Check("the card refuses the surface pictures: both were asked for, once", distanceCreates == 1 && surfaceCreates == 1, distanceCreates, surfaceCreates);
	Check("the card refuses the surface pictures: not asked again the next frame", !GLSurfacePictures_MakeTargets() && distanceCreates == 1 && surfaceCreates == 1, distanceCreates, surfaceCreates);
	refuseSurface = false;
	SurfacePictures_Release();
	Check("Release forgets the failure: the same size is made", SurfacePictures_Ready(NULL) && GLSurfacePictures_Target() != 0);
	SurfacePictures_Release();

	// ---- a size past the card's most
	WindowIs(20000, 20000);
	Check("a window of 20000 x 20000: not ready", !SurfacePictures_Ready(NULL));
	Check("a window of 20000 x 20000: nothing kept", made.empty() && badReleases == 0, (long long)made.size(), badReleases);
	SurfacePictures_Release();

	// ---- a window dragged through many sizes while the card refuses: asked once for each size, and the log says it once
	{
		int const linesBefore = LoggedLinesWith("the card wouldn't make them");

		refuseDistance = true;
		distanceCreates = 0;
		surfaceCreates = 0;

		for (int side = 1000; side < 1010; side++)
		{
			WindowIs(side, side);
			SurfacePictures_Ready(NULL);
			SurfacePictures_Ready(NULL);
		}

		Check("a window dragged through ten sizes, the distance picture refused: the card was asked once for each", distanceCreates == 10 && surfaceCreates == 0, distanceCreates, surfaceCreates);
		Check("a window dragged through ten sizes: the log has not grown (the reason is said once)", LoggedLinesWith("the card wouldn't make them") == linesBefore, LoggedLinesWith("the card wouldn't make them"), linesBefore);

		refuseDistance = false;
		refuseSurface = true;
		distanceCreates = 0;
		surfaceCreates = 0;

		for (int side = 1100; side < 1110; side++)
		{
			WindowIs(side, side);
			SurfacePictures_Ready(NULL);
			SurfacePictures_Ready(NULL);
		}

		Check("a window dragged through ten sizes, the surface pictures refused: both asked once for each size, and nothing is kept", distanceCreates == 10 && surfaceCreates == 10 && made.empty(), distanceCreates, surfaceCreates);
		Check("a window dragged through ten sizes, the surface pictures refused: the log still has not grown", LoggedLinesWith("the card wouldn't make them") == linesBefore, LoggedLinesWith("the card wouldn't make them"), linesBefore);

		refuseSurface = false;
		SurfacePictures_Release();
		WindowIs(640, 480);
	}

	// ---- the card can't draw them; the shaders or the list of normals are not there
	WindowIs(640, 480);
	canDraw = false;
	distanceCreates = 0;
	Check("a card that can't draw into R32F or RGBA8: not ready, and nothing asked for", !SurfacePictures_Ready(NULL) && distanceCreates == 0, distanceCreates);
	Check("a card that can't draw them: the card can't draw them", !SurfacePictures_CardCanDrawThem(NULL));
	SurfacePictures_Release();
	canDraw = true;

	normalsReady = false;
	Check("no list of normals: not ready, and nothing asked for", !SurfacePictures_Ready(NULL) && distanceCreates == 0, distanceCreates);
	Check("no list of normals: the log says the shaders or the list aren't there", LoggedLinesWith("the shaders or the list of normals aren't there") >= 1);
	Check("no list of normals: asked again, and the log says it once", !SurfacePictures_Ready(NULL) && !SurfacePictures_Ready(NULL) && LoggedLinesWith("the shaders or the list of normals aren't there") == 1, LoggedLinesWith("the shaders or the list of normals aren't there"));

	// nothing about the screen's size makes the list or the shaders: a new size does not ask again, and it does not write the line again. The renderer's end (Release) makes them again, so it does.
	normalsReady = true;
	WindowIs(700, 500);
	Check("no list of normals, then it is there and the window has another size: still not asked (the refusal is not about the size)", !SurfacePictures_Ready(NULL) && distanceCreates == 0 && LoggedLinesWith("the shaders or the list of normals aren't there") == 1, distanceCreates);
	SurfacePictures_Release();
	Check("no list of normals, then Release: the pictures are made at the new size", SurfacePictures_Ready(NULL) && GLSurfacePictures_Target() != 0);
	SurfacePictures_Release();
	WindowIs(640, 480);
	distanceCreates = 0;   // the checks below count the card's asks from here

	d3d.surfaceEffect = kNullEffectID;
	Check("no surface shader: not ready, and nothing asked for", !SurfacePictures_Ready(NULL) && distanceCreates == 0, distanceCreates);
	SurfacePictures_Release();
	d3d.surfaceEffect = 7;

	class VertexDeclaration *const aDecl = d3d.surfaceDecl;

	d3d.surfaceDecl = NULL;
	Check("no surface layout: not ready, and nothing asked for", !SurfacePictures_Ready(NULL) && distanceCreates == 0, distanceCreates);
	SurfacePictures_Release();
	d3d.surfaceDecl = aDecl;

	// ---- giving back, twice
	Check("ready again", SurfacePictures_Ready(NULL));
	SurfacePictures_Release();
	SurfacePictures_Release();
	Check("Release twice: nothing was given back twice, and nothing is kept", made.empty() && badReleases == 0, (long long)made.size(), badReleases);
	Check("after Release there are no targets, and no pointer", GLSurfacePictures_DistanceTarget() == 0 && GLSurfacePictures_Target() == 0 && GLSurfacePictures_DistanceHandle() == NULL);
	Check("after Release they are made again at the next ask", SurfacePictures_Ready(NULL) && !made.empty());

	// ---- the renderer's start: the list of normals for the main list's corners
	normalsCreates = 0;
	GLSurfacePictures_Start();
	Check("the start: the list of normals is made for the main list's corners", normalsCreates == 1 && normalsCreatedFor == kMainListCorners, normalsCreates, normalsCreatedFor);
	Check("the start: the relief pictures stay as they were when the card can draw them", textureRelief.IsOn());

	// a card that can't draw them: a level's relief maps would be made for nothing
	canDraw = false;
	normalsCreates = 0;
	GLSurfacePictures_Start();
	Check("the start, a card that can't draw them: no list of normals", normalsCreates == 0, normalsCreates);
	Check("the start, a card that can't draw them: the relief pictures are turned off", !textureRelief.IsOn());
	canDraw = true;

	// ---- the relief switch: on (not turned off), the relief shader, the tangents, and (for CanRun) the pictures made
	// textureRelief is off now (the start above), so first the cases with it off
	d3d.surfaceReliefEffect = 9;
	tangentsReady = true;
	reliefPicturesMade = true;
	Check("-reliefoff: relief could not run, whatever else is there", !SurfacePictures_ReliefCouldRun() && !SurfacePictures_ReliefCanRun());
	Check("the fixed buffer of walls is held on OpenGL", !SurfacePictures_LastDrawWasFromBuffer());

	// ---- the relief walk's numbers
	ReliefDepthNow = 0.375f;
	ReliefHeightFlipped = false;
	ReliefTiltFlipped = false;
	pixelRegisterCalls = 0;
	SurfacePictures_SetReliefConstants(NULL, kAxes, true);
	Check("the relief numbers go to the pixel shader's registers 0 to 3", pixelRegisterCalls == 1 && pixelRegistersFirst == 0 && pixelRegisters.size() == 16, pixelRegisterCalls, (long long)pixelRegisters.size());
	Check("the world's three directions are rows 0 to 2", pixelRegisters.size() == 16 && pixelRegisters[0] == 1 && pixelRegisters[5] == 1 && pixelRegisters[10] == 1 && pixelRegisters[1] == 0 && pixelRegisters[4] == 0);
	Check("with a walk the depth is the player's setting, and the two flips are 1", pixelRegisters.size() == 16 && pixelRegisters[12] == 0.375f && pixelRegisters[13] == 1.0f && pixelRegisters[14] == 1.0f, (long long)(pixelRegisters.size() > 12 ? pixelRegisters[12] * 1000 : -1));

	SurfacePictures_SetReliefConstants(NULL, kAxes, false);
	Check("with no walk the depth is 0 whatever the player's setting", pixelRegisters.size() == 16 && pixelRegisters[12] == 0.0f, (long long)(pixelRegisters.size() > 12 ? pixelRegisters[12] * 1000 : -1));

	ReliefHeightFlipped = true;
	ReliefTiltFlipped = true;
	SurfacePictures_SetReliefConstants(NULL, kAxes, true);
	Check("the flips are -1 when the player flips them", pixelRegisters.size() == 16 && pixelRegisters[13] == -1.0f && pixelRegisters[14] == -1.0f);
	ReliefDepthNow = -2.5f;
	SurfacePictures_SetReliefConstants(NULL, kAxes, true);
	Check("a negative setting of the depth goes through as it is (the shader's own check, kReliefMostShift, holds it)", pixelRegisters.size() == 16 && pixelRegisters[12] == -2.5f);

	// ---- the end of the renderer: everything given back, and the log says how many draws it was asked for
	Check("the end: the pictures are there before it", !made.empty());
	maskReleases = 0;
	normalsReleases = 0;
	releaseAlls = 0;
	GLSurfacePictures_End();
	Check("the end: every target given back", made.empty() && badReleases == 0 && releaseAlls == 1, (long long)made.size(), badReleases);
	Check("the end: the list of normals and the shadow mask given back", normalsReleases == 1 && maskReleases == 1, normalsReleases, maskReleases);
	Check("the end: there are no targets", GLSurfacePictures_DistanceTarget() == 0 && GLSurfacePictures_Target() == 0);
	Check("the end: the log says how many draws it was asked for", LoggedLinesWith((std::to_string(drawsAsked) + " draws asked, " + std::to_string(drawsDone) + " drawn").c_str()) == 1, drawsAsked, drawsDone);

	printf("%d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
