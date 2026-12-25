// render_gl_editor_sky_map.cpp: the level editor's Sky Map (editor_sky_map.h) drawn with OpenGL: its star globe and its balls. Written 2026-12-19 for the AvP port.
//
// avpx/renderer/direct3d9/editor_sky_map.cpp draws it with Direct3D 9 and is in the Direct3D renderer's list only; this file is OpenGL's, with the same public calls (R_SetEditorBalls,
// R_SetEditorBallWrap, R_SetEditorStarGlobe, R_EditorSkyMapDrawable, EditorSkyMap_Draw), so the editor needs nothing per renderer. Read that file first: it says what each number is and
// why. What is the same on both is the same maths, written the same way (a ball's middle into the camera's view, the far band, the square round it, the numbers its shader is given).
// What is OpenGL's is how it reaches the card:
//   the shaders     editorBall.vsh with editorBall.psh (and editorHoleBall.psh), made by the game's own effect system from shaders/glsl/*.glsl as any other pass is
//   the numbers     the pixel registers c1 to c19 (RenderGL_SetPixelRegisters), as Direct3D's SetPixelShaderConstantF sets them; the projection in the vertex registers c0 to c3,
//                   read down its columns (editorBall.vsh.glsl)
//   the pictures    a planet's picture and its clouds' are the game's own DXT5 pictures with all their smaller copies (Tex_CreateDxt5WithCopies), on stages 3 and 5, tiled round and
//                   held at the poles; a black hole's gas is the renderer's own (RenderSeam_HoleGasPicture) on stage 7
//   the card        the mixing is "what it gives, plus what is there times one less its alpha" (not one of the game's own mixings, so it is set with glBlendFunc over the game's
//                   NORMAL and put back), the depth tested and, for a disc, written; everything else is saved and put back
// Nothing is left on the card or in the renderer's record: R_BeginEditorFlatPass notes the record's mixing and depth writes and R_EndEditorFlatPass puts them back.
//
// WHAT IS CHECKED (Tao 3). The same as Direct3D 9's file: at most kEditorBallsMost balls are kept, a ball with a radius under 1 or any number that isn't one is left out whole, a
// ball the eye is inside or nearly so or behind the eye isn't drawn that frame, and a picture file is held to the game's own PlanetPicture_Check twice (the editor checked it too).

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"        // d3d: the effect system, the corners' layout and the game's projection; D3DLVERTEX
#include "render_math.h"          // R_MATRIX, R_MatrixTranspose
#include "VertexDeclaration.h"
#include "ShaderManager.h"        // kNullEffectID
#include "TextureManager.h"       // Tex_CreateDxt5WithCopies and the rest: the game's own pictures
#include "logstring.h"
#include "platform_gl.h"
#include "render_gl_passes.h"     // the registers, and the pictures on the stages
#include "render_screen_passes.h" // RenderSeam_HoleGasPicture, RenderSeam_ScreenGamePictureWithCopies, RenderSeam_ScreenPictureAs
#include "star_globe.h"           // StarGlobe_Draw
#include "view_ways.h"            // a place or a way of the world into the view
#include "planet_picture_file.h"  // a planet's picture file, the game's own checks (PlanetPicture_Check) and its copies (PlanetPicture_CopyBlocks)
#include "editor_sky_map.h"
#include "real_numbers.h"   // IsRealNumber: the ball's numbers told by their bits

#include <math.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

extern float ViewMatrix[12];   // the camera's view of the level for this frame, set once by TranslationSetup (kshape.cpp)

// What the Sky Map keeps for itself: its balls, the pictures wrapped round them, its shaders and the numbers that place them
namespace
{
	std::vector<EditorBall> balls;           // R_SetEditorBalls' last list, each checked
	bool globeOn = false;                    // R_SetEditorStarGlobe's
	// The seed of the star globe, from R_SetEditorStarGlobe
	unsigned int globeSeed = 0;

	effectID_t ballEffect = kNullEffectID;   // editorBall.vsh with editorBall.psh
	bool shadersTried = false;               // tried once a run; one that can't be made is said once

	// THE PICTURES WRAPPED ROUND BALLS (R_SetEditorBallWrap): each one's file as given, and its picture, made the first time a ball wears it (WrapPictureMade) with the file's own smaller
	// copies down to 1 texel, so a small ball reads its picture smoothly. One that can't be made is said once, and its balls are drawn by their colour. The file is a planet picture the
	// game itself reads (planet_picture_file.h: DXT5, twice as wide as high, with all its copies), so the editor and the game wear the same pictures from the same files
	struct Wrap
	{
		std::vector<uint8_t> file;   // the whole file, its heading and every copy, as PlanetPicture_Check passed it
		uint32_t width = 0;
		uint32_t height = 0;
		texID_t picture = 0;
		bool made = false;           // picture is a picture
		bool tried = false;
	};

	// The pictures wrapped round balls, by number (kEditorBallWrapsMost of them)
	Wrap wraps[kEditorBallWrapsMost];

	// THE SQUARE ROUND A BALL: a star's glow reaches kGlowReach times its radius (skyBodyLook.fxh kGlowReach), a planet's or a moon's disc its radius; the square is a little wider
	// than either (kSquareRoom), so the soft edge is never cut
	float const kGlowReach = 3.0f;
	// How much wider than the ball's reach the square drawn round it is, so the soft edge is never cut
	float const kSquareRoom = 1.1f;

	// A ball whose disc would cover more than this half-angle round the eye's look at it (in radians, about 75 degrees) is too near to draw
	float const kNearestHalfAngle = 1.3f;

	// BALLS KEPT IN FRONT OF THE FAR PLANE (see avpx/renderer/direct3d9/editor_sky_map.cpp for why): every ball farther from the eye than kBallsFrom is drawn nearer, along the eye's line to it, in the
	// band from kBallsFrom to kBallsMost, its middle and its radius both made smaller by the same share
	double const kBallsFrom = 500000.0;
	// The farthest a ball is drawn from the eye once it is brought in front of the far plane
	double const kBallsMost = 950000.0;
	// How much clear distance is kept between one ball's back and the nearest point of the one drawn before it, so balls in the band keep their order of depth
	double const kBallsGap = 2000.0;

	// THE TWO PARTS OF A BALL (editorBall.psh, c10.x): its disc, which hides what is behind it and has its round face's depth; and a star's glow round its disc, which only adds light and
	// has no depth of its own
	float const kTheDisc = 0.0f;
	// The second part of a ball: a star's glow, which only adds light and has no depth of its own
	float const kTheGlow = 1.0f;

	// THE KINDS (renderer.h kEditorBallStar to kEditorBallHole): which pixel shader draws each (with editorBall.vsh), whether it has a glow drawn as the second part, and how far its drawing
	// reaches from its middle, in its radii, when the ball gives none (EditorBall::reach). A kind with a shader of its own reads the same registers as editorBall.psh, c1 to c10, and its
	// own four numbers in c11 (EditorBall::extra). Its shader is made the first time a ball of its kind is drawn; one that can't be made is said once in the log, and its balls are drawn
	// by editorBall.psh with the numbers they were given
	struct Kind
	{
		char const *name;    // the effect's name
		char const *pixel;   // its pixel shader's file
		bool glows;          // its glow is drawn as the second part (kTheGlow)
		float reach;         // in its radii
	};

	// The five kinds, in the order of the kEditorBall kinds: star, planet or moon, gas giant, pulsar, black hole
	Kind const kKinds[kEditorBallLooks] =
	{
		{ "editorBall", "editorBall.psh", true, kGlowReach },          // a star: its glow (skyBodyLook.fxh kGlowReach)
		{ "editorBall", "editorBall.psh", false, 1.0f },                // a planet or a moon
		{ "editorBall", "editorBall.psh", false, 1.0f },                // a gas giant
		{ "editorPulsarBall", "editorPulsarBall.psh", true, kGlowReach },  // a pulsar: a star, with its beams (its own shader)
		{ "editorHoleBall", "editorHoleBall.psh", true, 4.0f },         // a black hole: its shadow, then its ring, gas and glow as its second part (its own shader)
	};

	// The effect of each kind that has a shader of its own, made the first time a ball of that kind is drawn
	effectID_t kindEffect[kEditorBallLooks] = { kNullEffectID, kNullEffectID, kNullEffectID, kNullEffectID, kNullEffectID };
	// Whether each kind's effect was tried; one that cannot be made is not tried again
	bool kindTried[kEditorBallLooks] = {};

	// True when every number of the ball is a number (not infinite or not-a-number), so a ball with a bad one is left out whole
	bool AllNumbers(EditorBall const &ball)
	{
		float const each[] = { ball.toLamp[0], ball.toLamp[1], ball.toLamp[2], ball.darkSide, ball.axis[0], ball.axis[1], ball.axis[2], ball.reach,
			ball.extra[0], ball.extra[1], ball.extra[2], ball.extra[3], ball.wrapMiddle[0], ball.wrapMiddle[1], ball.wrapMiddle[2], ball.wrapEast[0],
			ball.wrapEast[1], ball.wrapEast[2], ball.airLoss[0], ball.airLoss[1], ball.airLoss[2], ball.airLoss[3], ball.cloudColour[0], ball.cloudColour[1],
			ball.cloudColour[2], ball.cloudTurn, ball.haze };

		for (float one : each)
		{
			if (!IsRealNumber(one))
			{
				return false;
			}
		}

		return true;
	}

	// A place of the world, and a way, into the camera's view (view_ways.h, on this frame's ViewMatrix)
	void PlaceIntoView(double x, double y, double z, double out[3])
	{
		ViewWays_Place(ViewMatrix, x, y, z, out);
	}

	// A way of the world turned into the camera's view (view_ways.h on this frame's ViewMatrix); false when it cannot be
	bool WayIntoView(float const way[3], double out[3])
	{
		return ViewWays_Way(ViewMatrix, way, out);
	}

	// A WRAPPED PICTURE ON THE CARD, with all its smaller copies: DXT5, as the file holds it, each copy's blocks copied as the game copies a planet's picture (planet_picture.cpp,
	// PlanetPicture_CopyBlocks). MISSING_TEXTURE when there is none, or the card can't make it (said once)
	texID_t WrapPictureMade(int number)
	{
		Wrap &wrap = wraps[number];

		if (wrap.tried || wrap.width == 0)
		{
			return wrap.made ? wrap.picture : MISSING_TEXTURE;
		}

		wrap.tried = true;

		uint32_t const levels = PlanetPicture_Levels(wrap.width);
		texID_t const picture = Tex_CreateDxt5WithCopies("the level editor's Sky Map picture " + std::to_string(number), wrap.width, wrap.height, levels);

		if (picture == MISSING_TEXTURE)
		{
			LogString("the level editor's Sky Map (OpenGL): the card couldn't make a planet's picture, so its balls are drawn by their colour (said once)");
			return MISSING_TEXTURE;
		}

		for (uint32_t level = 0; level < levels; level++)
		{
			uint8_t *to = 0;
			uint32_t pitch = 0;

			if (!Tex_LockCopy(picture, level, &to, &pitch))
			{
				Tex_Release(picture);
				LogString("the level editor's Sky Map (OpenGL): the card wouldn't let a planet's picture be written, so its balls are drawn by their colour (said once)");
				return MISSING_TEXTURE;
			}

			// the file passed PlanetPicture_Check when it was given (R_SetEditorBallWrap), so each copy is where CopyAt says and as long as it should be; CopyBlocks writes
			// nothing when the card's rows are shorter than a row of blocks
			bool const copied = PlanetPicture_CopyBlocks(wrap.file.data() + PlanetPicture_CopyAt(wrap.width, wrap.height, level),
				PlanetPicture_LevelSide(wrap.width, level), PlanetPicture_LevelSide(wrap.height, level), to, pitch);

			Tex_UnlockCopy(picture, level);

			if (!copied)
			{
				Tex_Release(picture);
				LogString("the level editor's Sky Map (OpenGL): the card made a planet's picture's rows too short, so its balls are drawn by their colour (said once)");
				return MISSING_TEXTURE;
			}
		}

		wrap.picture = picture;
		wrap.made = true;
		return picture;
	}

	// The balls' shader, tried once a run; false when it can't be made (the editor then draws its plain solids)
	bool ShadersMade()
	{
		if (!shadersTried && d3d.effectSystem && d3d.mainDecl)
		{
			shadersTried = true;
			ballEffect = d3d.effectSystem->Add("editorBall", "editorBall.vsh", "editorBall.psh", d3d.mainDecl);

			if (ballEffect == kNullEffectID)
			{
				LogString("the level editor's Sky Map (OpenGL): its balls' shader (editorBall.vsh.glsl, editorBall.psh.glsl) couldn't be made, so its plain solids are drawn");
			}
		}

		return ballEffect != kNullEffectID;
	}

	// One corner of the square a ball is drawn in: its place, white, no light and no picture place
	D3DLVERTEX Corner(double const at[3])
	{
		D3DLVERTEX made;

		made.x = (float)at[0];
		made.y = (float)at[1];
		made.z = (float)at[2];
		made.color = 0xFFFFFFFFu;
		made.specular = 0;
		made.u = 0.0f;
		made.v = 0.0f;
		return made;
	}

	// One ball's numbers in the camera's view, for drawing farthest first
	struct BallInView
	{
		double middle[3];
		double distance;
		double radius;       // its radius as drawn: the ball's own, or less with its middle when it is drawn nearer (BALLS KEPT IN FRONT OF THE FAR PLANE)
		EditorBall const *ball;
	};

	effectID_t activeEffect = kNullEffectID;   // the effect set for the balls (DrawTheBalls, DrawOneBall)

	// A kind's effect (THE KINDS, above): the plain ball's for a kind drawn by editorBall.psh, or for one whose own can't be made
	effectID_t EffectFor(int look)
	{
		Kind const &kind = kKinds[look];

		if (strcmp(kind.pixel, "editorBall.psh") == 0)
		{
			return ballEffect;
		}

		if (!kindTried[look])
		{
			kindTried[look] = true;
			kindEffect[look] = d3d.effectSystem->Add(kind.name, "editorBall.vsh", kind.pixel, d3d.mainDecl);

			if (kindEffect[look] == kNullEffectID)
			{
				LogString(std::string("the level editor's Sky Map (OpenGL): the shader ") + kind.pixel + " couldn't be made, so its balls are drawn as plain balls (said once)");
			}
		}

		return (kindEffect[look] != kNullEffectID) ? kindEffect[look] : ballEffect;
	}

	// The game's projection, read down its columns, in the vertex registers c0 to c3 where editorBall.vsh.glsl reads it (Direct3D's mul(Position, Projection) is a dot with each column)
	void GiveTheProjection()
	{
		R_MATRIX down;

		R_MatrixTranspose(&down, &d3d.matProjection);
		RenderGL_SetVertexRegisters(0, reinterpret_cast<const float *>(&down), 4);
	}

	// What the card was set to before the balls, put back after them (Direct3D 9's draw keeps a state block): the depth test and its way of comparing, the culling, the stencil and the
	// scissor, and which colours are written. The mixing and the depth writes are the renderer's record's (R_BeginEditorFlatPass)
	class CardKept
	{
	public:
		// Keeps what the card is set to, then sets it for the balls: depth test on, at less or equal, no culling, stencil or scissor, every colour written.
		CardKept()
		{
			depthTest = glIsEnabled(GL_DEPTH_TEST) != GL_FALSE;
			cull = glIsEnabled(GL_CULL_FACE) != GL_FALSE;
			stencil = glIsEnabled(GL_STENCIL_TEST) != GL_FALSE;
			scissor = glIsEnabled(GL_SCISSOR_TEST) != GL_FALSE;
			glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
			glGetBooleanv(GL_COLOR_WRITEMASK, colours);

			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_LEQUAL);
			glDisable(GL_CULL_FACE);
			glDisable(GL_STENCIL_TEST);
			glDisable(GL_SCISSOR_TEST);
			glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		}

		// Puts back what the Sky Map changed on the card: depth test and function, culling, stencil, scissor and the colour writes
		~CardKept()
		{
			Set(GL_DEPTH_TEST, depthTest);
			Set(GL_CULL_FACE, cull);
			Set(GL_STENCIL_TEST, stencil);
			Set(GL_SCISSOR_TEST, scissor);
			glDepthFunc((GLenum)depthFunc);
			glColorMask(colours[0], colours[1], colours[2], colours[3]);
		}

	private:
		// Turns one of the card's settings on or off.
		static void Set(GLenum what, bool on)
		{
			if (on)
			{
				glEnable(what);
			}
			else
			{
				glDisable(what);
			}
		}

		bool depthTest;
		bool cull;
		bool stencil;
		bool scissor;
		GLint depthFunc;
		GLboolean colours[4];
	};

	// One ball's square, with its numbers (below)
	void DrawOneBall(BallInView const &one);

	// THE BALLS (above)
	void DrawTheBalls()
	{
		std::vector<BallInView> inView;

		for (EditorBall const &ball : balls)
		{
			BallInView one;

			PlaceIntoView((double)ball.x, (double)ball.y, (double)ball.z, one.middle);
			one.distance = sqrt(one.middle[0] * one.middle[0] + one.middle[1] * one.middle[1] + one.middle[2] * one.middle[2]);
			one.radius = (double)ball.radius;
			one.ball = &ball;

			// in front of the eye, and the eye well outside it (its disc no wider than kNearestHalfAngle round the look at it)
			if (one.middle[2] > 0.0 && one.distance > (double)ball.radius / sin(kNearestHalfAngle))
			{
				inView.push_back(one);
			}
		}

		if (inView.empty())
		{
			return;
		}

		std::sort(inView.begin(), inView.end(), [](BallInView const &a, BallInView const &b) { return a.distance > b.distance; });

		// the balls past kBallsFrom drawn nearer, in the band, farthest first (BALLS KEPT IN FRONT OF THE FAR PLANE, above). "room" is the farthest the next one's back may reach;
		// "share" is the sine of the half-angle its disc covers, which the move keeps
		double room = kBallsMost;

		for (BallInView &one : inView)
		{
			if (one.distance <= kBallsFrom)
			{
				break;   // the rest are nearer still (sorted, above)
			}

			double const share = one.radius / one.distance;
			double placed = room / (1.0 + share);

			if (placed > one.distance)
			{
				placed = one.distance;   // not drawn farther than it is, while the band has room
			}

			if (placed * (1.0 - share) < kBallsFrom)
			{
				placed = kBallsFrom / (1.0 - share);   // the band is full: its near end (share is under sin(kNearestHalfAngle), so 1 - share is over 0)

				if (placed > kBallsMost)
				{
					placed = kBallsMost;   // a ball too wide for the band at all: its middle at the band's far end, its face crossing the band
				}
			}

			double const smaller = placed / one.distance;

			one.middle[0] *= smaller;
			one.middle[1] *= smaller;
			one.middle[2] *= smaller;
			one.radius *= smaller;
			one.distance = placed;
			room = placed * (1.0 - share) - kBallsGap;
		}

		// the settings of the balls: the shader and the projection it reads, the main list's corners, the card's own settings (kept, and put back when this goes out of scope), and the
		// renderer's record of the mixing and the depth writes (R_BeginEditorFlatPass notes it, R_EndEditorFlatPass puts it back)
		d3d.effectSystem->SetActive(ballEffect);
		activeEffect = ballEffect;
		GiveTheProjection();
		d3d.mainDecl->Set();

		CardKept card;

		R_BeginEditorFlatPass(0.0f);

		// what it gives, plus what is there times one less its alpha (the sky's own mixing for a body): the game's NORMAL first, so its record and the card say the same, then its second
		// factor changed, and changed back at the end; its round face's depth, compared and written, so the editor's lines after it pass behind and in front of it as round a ball
		ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
		glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		ChangeZWriteEnable(ZWRITE_ENABLED);

		float const depthSums[4] = { d3d.matProjection._33, d3d.matProjection._43, 0.0f, 0.0f };

		RenderGL_SetPixelRegisters(9, depthSums, 1);

		// every ball's disc, farthest first, then every star's glow, which only adds, compared with the discs' depth but writing none
		for (int part = 0; part < 2; part++)
		{
			float const which[4] = { part == 0 ? kTheDisc : kTheGlow, 0.0f, 0.0f, 0.0f };

			RenderGL_SetPixelRegisters(10, which, 1);

			if (part == 1)
			{
				ChangeZWriteEnable(ZWRITE_DISABLED);
			}

			for (BallInView const &one : inView)
			{
				// (a planet's or a moon's air had a rim in the glow part from 2026-12-08 to 2026-12-14; its air is over its face now, editorBall.psh).
				// A hazy air's slightest halo (since 2026-12-14, EditorBall::haze) is drawn in the glow part again, by the same shader
				if (part == 0 || kKinds[one.ball->look].glows || (one.ball->haze > 0.0f && (one.ball->look == kEditorBallPlanet || one.ball->look == kEditorBallGiant)))
				{
					DrawOneBall(one);
				}
			}
		}

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);   // the game's NORMAL, which the record said above
		R_EndEditorFlatPass();

		// the pictures taken off the stages again, and the game's own shader back as the active one: whoever draws next sets what it needs, as after any other pass
		RenderGL_TakeStagePictureOff(3);
		RenderGL_TakeStagePictureOff(5);
		RenderGL_TakeStagePictureOff(7);
		d3d.effectSystem->SetActive(d3d.mainEffect);
		activeEffect = kNullEffectID;
	}

	// One ball's square, with its numbers (DrawTheBalls, above)
	void DrawOneBall(BallInView const &one)
	{
		EditorBall const &ball = *one.ball;
		Kind const &kind = kKinds[ball.look];
		bool const star = ball.look == kEditorBallStar || ball.look == kEditorBallPulsar;

		// its kind's shader (THE KINDS, above), set only when it is not the one set already
		effectID_t const effect = EffectFor(ball.look);

		if (effect != activeEffect)
		{
			d3d.effectSystem->SetActive(effect);
			activeEffect = effect;
		}

		double const way[3] = { one.middle[0] / one.distance, one.middle[1] / one.distance, one.middle[2] / one.distance };
		double const radius = one.radius;   // the ball's own, or less when it is drawn nearer (BALLS KEPT IN FRONT OF THE FAR PLANE)

		// its radius on the card: the tangent of the half-angle its disc covers round the look at it (the sky's c1.w)
		double const halfAngle = asin(radius / one.distance);
		double const onCard = tan(halfAngle);

		// up its face: the camera's up, less its part along the way to the body, made one unit long; across it: square to both (as the sky's pass makes them, with the camera's up for
		// the sky's). A body straight above or below the eye takes the view's ahead
		double up[3] = { 0.0, 1.0, 0.0 };
		double along = up[1] * way[1];

		if (fabs(along) > 0.999)
		{
			up[0] = 0.0;
			up[1] = 0.0;
			up[2] = 1.0;
			along = way[2];
		}

		double upFace[3] = { up[0] - way[0] * along, up[1] - way[1] * along, up[2] - way[2] * along };
		double const upLength = sqrt(upFace[0] * upFace[0] + upFace[1] * upFace[1] + upFace[2] * upFace[2]);

		if (!(upLength > 1e-6))
		{
			return;
		}

		upFace[0] /= upLength;
		upFace[1] /= upLength;
		upFace[2] /= upLength;

		double const across[3] =
		{
			upFace[1] * way[2] - upFace[2] * way[1],
			upFace[2] * way[0] - upFace[0] * way[2],
			upFace[0] * way[1] - upFace[1] * way[0],
		};

		// a way on its face: across, up, and toward the eye (the sky's onFace)
		auto onFace = [&](double const w[3], float out[3])
		{
			out[0] = (float)(w[0] * across[0] + w[1] * across[1] + w[2] * across[2]);
			out[1] = (float)(w[0] * upFace[0] + w[1] * upFace[1] + w[2] * upFace[2]);
			out[2] = (float)-(w[0] * way[0] + w[1] * way[1] + w[2] * way[2]);
		};

		float lightOnFace[3] = { 0.0f, 0.0f, 0.0f }, axisOnFace[3] = { 0.0f, 0.0f, 0.0f };
		double lampWay[3], axisWay[3];

		// a body with no star to light it is lit all round, at its dark side's light (a share of 1 there)
		bool const lit = !star && WayIntoView(ball.toLamp, lampWay);
		float const darkSide = lit ? (ball.darkSide < 0.0f ? 0.0f : (ball.darkSide > 1.0f ? 1.0f : ball.darkSide)) : 1.0f;

		if (lit)
		{
			onFace(lampWay, lightOnFace);
		}

		bool const axisKnown = WayIntoView(ball.axis, axisWay);

		if (axisKnown)
		{
			onFace(axisWay, axisOnFace);
		}

		// A PULSAR, as the sky gives one to lightSkyPulsar.psh (sun_light.cpp, THE PULSAR): its axis is the way one of its beams points (the other opposite), given in c7.xyz AS THE
		// CAMERA SEES IT, not on its face; and its beams' size in c4.w (EditorBall::extra[0], 0: none)
		bool const pulsar = ball.look == kEditorBallPulsar;

		// A BLACK HOLE drawn by the plain ball's shader (its own couldn't be made: EffectFor) is drawn black, a dark ball, never a lit one
		bool const holeAsPlain = ball.look == kEditorBallHole && effect == ballEffect;
		unsigned int const colour = holeAsPlain ? 0u : ball.colour;
		float const beam[3] = { axisKnown ? (float)axisWay[0] : 0.0f, axisKnown ? (float)axisWay[1] : 0.0f, axisKnown ? (float)axisWay[2] : 0.0f };

		// the sky's c1 to c7 (lightSkyBody.psh's list), then this shader's c8: the ball's middle in the view and its radius
		float const numbers[8][4] =
		{
			{ (float)way[0], (float)way[1], (float)way[2], (float)onCard },
			{ (float)across[0], (float)across[1], (float)across[2], 1.0f },
			{ (float)upFace[0], (float)upFace[1], (float)upFace[2], star ? 1.0f : 0.0f },
			{ (float)up[0], (float)up[1], (float)up[2], ball.look == kEditorBallGiant ? 1.0f : (pulsar ? ball.extra[0] : 0.0f) },
			{ lightOnFace[0], lightOnFace[1], lightOnFace[2], darkSide },
			// the sky's own light in front of it: none, in space (the sky's night)
			{ (float)((colour >> 16) & 255u) / 255.0f, (float)((colour >> 8) & 255u) / 255.0f, (float)(colour & 255u) / 255.0f, 0.0f },
			{ pulsar ? beam[0] : axisOnFace[0], pulsar ? beam[1] : axisOnFace[1], pulsar ? beam[2] : axisOnFace[2], 0.0f },
			{ (float)one.middle[0], (float)one.middle[1], (float)one.middle[2], (float)radius },
		};

		RenderGL_SetPixelRegisters(1, &numbers[0][0], 8);

		// its kind's own four numbers; none for a hole drawn by the plain shader, which would read them as an air's rim (editorBall.psh)
		float const noNumbers[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		RenderGL_SetPixelRegisters(11, holeAsPlain ? noNumbers : ball.extra, 1);

		// ITS PICTURE WRAPPED ROUND IT (R_SetEditorBallWrap; a planet or a moon drawn by editorBall.psh only): on stage 3, tiled round and held at the poles, read through its smaller
		// copies; c12 and c13 the ways its picture's middle column and a quarter turn east of that face, on its face as its axis is, and c12.w 1 when it wears one. Since 2026-12-14
		// the ways are given whenever they are known, picture or none: its clouds go round it by them too (c15, stage 5, below)
		texID_t const wrapPicture = (effect == ballEffect && !star && ball.wrap >= 0) ? WrapPictureMade(ball.wrap) : MISSING_TEXTURE;
		double wrapMiddleWay[3], wrapEastWay[3];
		float wrapNumbers[2][4] = {};
		bool const waysKnown = effect == ballEffect && !star && WayIntoView(ball.wrapMiddle, wrapMiddleWay) && WayIntoView(ball.wrapEast, wrapEastWay);

		if (waysKnown)
		{
			onFace(wrapMiddleWay, wrapNumbers[0]);
			onFace(wrapEastWay, wrapNumbers[1]);
		}

		if (wrapPicture != MISSING_TEXTURE && waysKnown)
		{
			wrapNumbers[0][3] = 1.0f;
			RenderSeam_ScreenGamePictureWithCopies(3, wrapPicture);
		}

		RenderGL_SetPixelRegisters(12, &wrapNumbers[0][0], 2);

		// ITS AIR SEEN FROM SPACE (EditorBall::airLoss, cloudColour, cloud): c14 what its air takes and lets through, c15 its clouds' colour and, in .w, 1 when its clouds' picture is on
		// stage 5, tiled round as its picture is. A planet or a moon drawn by editorBall.psh with an air only; c14 and c15 are 0 for every other ball, and editorBall.psh then draws no air
		bool const airy = effect == ballEffect && !star && ball.extra[3] > 0.5f;
		texID_t const cloudPicture = (airy && waysKnown && ball.cloud >= 0) ? WrapPictureMade(ball.cloud) : MISSING_TEXTURE;
		float airNumbers[2][4] = {};

		if (airy)
		{
			memcpy(airNumbers[0], ball.airLoss, sizeof(airNumbers[0]));
			memcpy(airNumbers[1], ball.cloudColour, sizeof(ball.cloudColour));
		}

		if (cloudPicture != MISSING_TEXTURE)
		{
			airNumbers[1][3] = 1.0f;
			RenderSeam_ScreenGamePictureWithCopies(5, cloudPicture);   // the stage the sky's pass gives its clouds
		}

		RenderGL_SetPixelRegisters(14, &airNumbers[0][0], 2);

		// ITS WIND AND ITS HAZE (EditorBall::cloudTurn, haze): c16, 0s for every ball but a planet or a moon with an air
		float const airMore[4] = { airy ? ball.cloudTurn : 0.0f, airy ? ball.haze : 0.0f, 0.0f, 0.0f };

		RenderGL_SetPixelRegisters(16, airMore, 1);

		// ITS HALO (EditorBall::haloLook): c19, its colour and its reach, 0s for every ball but a planet or a moon with an air
		float const haloLook[4] = { airy ? ball.haloLook[0] : 0.0f, airy ? ball.haloLook[1] : 0.0f, airy ? ball.haloLook[2] : 0.0f, airy ? ball.haloLook[3] : 0.0f };

		RenderGL_SetPixelRegisters(19, haloLook, 1);

		// A BLACK HOLE's gas picture on stage 7, where holeGas.fxh reads it, wrapped round the disc and held across it, as the sky's
		if (ball.look == kEditorBallHole && !holeAsPlain)
		{
			RenderSeam_ScreenPictureAs(7, RenderSeam_HoleGasPicture(), true, true, false);
		}

		// the square round it, facing the camera, at its middle's depth. The look at its disc's edge (or its glow's) is reach off the look at its middle, as the shader measures it on
		// the card (kGlowReach of its radius there for a star's glow); the body is offMiddle off the view's own ahead. On the square's plane, the farthest that look lands from the
		// body's middle is on the side away from the view's middle: tan(offMiddle + reach) less tan(offMiddle), times the plane's distance ahead. Held under 83 degrees
		double const reach = atan((ball.reach >= 1.0f ? (double)ball.reach : (double)kind.reach) * onCard);
		double const offMiddle = acos(way[2] < 1.0 ? way[2] : 1.0);
		double const outer = (offMiddle + reach < 1.45) ? offMiddle + reach : 1.45;
		double const half = kSquareRoom * one.middle[2] * (tan(outer) - tan(offMiddle < outer ? offMiddle : outer));
		double const corners[4][3] =
		{
			{ one.middle[0] - half, one.middle[1] - half, one.middle[2] },
			{ one.middle[0] + half, one.middle[1] - half, one.middle[2] },
			{ one.middle[0] + half, one.middle[1] + half, one.middle[2] },
			{ one.middle[0] - half, one.middle[1] + half, one.middle[2] },
		};
		D3DLVERTEX const square[4] = { Corner(corners[0]), Corner(corners[1]), Corner(corners[2]), Corner(corners[3]) };

		// Direct3D 9 draws the square as a fan of two triangles; OpenGL's list takes the two as a list of six corners
		D3DLVERTEX const triangles[6] = { square[0], square[1], square[2], square[0], square[2], square[3] };

		R_DrawListFromMemory(*d3d.mainDecl, triangles, 6, sizeof(D3DLVERTEX));
	}
}

// Keeps the editor's balls for the frame: at most kEditorBallsMost, and a ball with a kind, a radius under 1, a number that is not a number or a reach over a thousand radii is left out whole. A picture number it does not hold becomes none; the clouds' turn is held to 0 up to 1 and the haze to 0 to 1.
void R_SetEditorBalls(const EditorBall *list, int count)
{
	balls.clear();

	if (!list || count <= 0)
	{
		return;
	}

	int const kept = count < kEditorBallsMost ? count : kEditorBallsMost;

	for (int i = 0; i < kept; i++)
	{
		// a kind this file knows, a radius of 1 or more, every number a number, and a reach no more than a thousand radii
		if (list[i].look >= 0 && list[i].look < kEditorBallLooks && list[i].radius >= 1 && AllNumbers(list[i]) && list[i].reach <= 1000.0f)
		{
			balls.push_back(list[i]);

			// a picture number this file doesn't hold is none (its clouds' too)
			if (balls.back().wrap < 0 || balls.back().wrap >= kEditorBallWrapsMost)
			{
				balls.back().wrap = -1;
			}

			if (balls.back().cloud < 0 || balls.back().cloud >= kEditorBallWrapsMost)
			{
				balls.back().cloud = -1;
			}

			// the clouds' turn held to 0 to under 1 of a round, and the haze to 0 to 1
			balls.back().cloudTurn = balls.back().cloudTurn - floorf(balls.back().cloudTurn);
			balls.back().haze = (balls.back().haze < 0.0f) ? 0.0f : (balls.back().haze > 1.0f) ? 1.0f : balls.back().haze;
		}
	}
}

// Keeps the picture file wrapped round balls under a number: the file is held to the game's own checks (PlanetPicture_Check) and its card picture is made when a ball first wears it; the one it had before is let go. A null file takes the picture away. False for a number that is not one or a file that fails the checks.
bool R_SetEditorBallWrap(int number, const unsigned char *file, size_t bytes)
{
	if (number < 0 || number >= kEditorBallWrapsMost)
	{
		return false;
	}

	Wrap &wrap = wraps[number];

	if (wrap.made)
	{
		Tex_Release(wrap.picture);
	}

	wrap = Wrap();

	if (!file)
	{
		return true;
	}

	// the game's own checks on a planet's picture, again here (the editor checked it before): its length first, then its heading, its shape and that it is exactly as long as its
	// heading says
	uint32_t width = 0, height = 0;

	if (PlanetPicture_Check(file, (uint64_t)bytes, &width, &height) != 0)
	{
		return false;
	}

	wrap.file.assign(file, file + bytes);
	wrap.width = width;
	wrap.height = height;
	return true;
}

// Turns the star globe behind the balls on or off and sets its seed
void R_SetEditorStarGlobe(bool on, unsigned int seed)
{
	globeOn = on;
	globeSeed = seed;
}

// True when the balls' shader can be made, so the editor knows the Sky Map can be drawn
bool R_EditorSkyMapDrawable()
{
	return ShadersMade();
}

// Draws the Sky Map in the main view (slot 0 only): the star globe first, then the balls farthest first. Does nothing with no window or nothing to draw.
void EditorSkyMap_Draw(int linesSlot)
{
	if (linesSlot != 0 || (!globeOn && balls.empty()) || !PlatformGL_IsReady())
	{
		return;
	}

	// the star globe first, in the main view's drawing over whatever was there, with no depth (render_gl_star_globe.cpp)
	if (globeOn)
	{
		StarGlobe_Draw(NULL, globeSeed);
	}

	if (!balls.empty() && ShadersMade())
	{
		DrawTheBalls();
	}
}
