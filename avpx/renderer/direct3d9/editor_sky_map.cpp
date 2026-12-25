// editor_sky_map.cpp: see editor_sky_map.h, and renderer.h for what the editor gives (R_SetEditorBalls, R_SetEditorStarGlobe,
// R_EditorSkyMapDrawable). Written 2026-12-08 for the AvP port.
// editor_sky_map.cpp: THE LEVEL EDITOR'S SKY MAP FOR DIRECT3D 9: draws the star system's bodies as little balls, and the stars and gas clouds behind
// them, in the editor's view of the whole system. Without it the editor could not show a system's bodies. READ FIRST: HOW A BALL IS
// DRAWN, below. See editor_sky_map.h, and renderer.h for what the editor gives (R_SetEditorBalls, R_SetEditorStarGlobe, R_EditorSkyMapDrawable).
//
// HOW A BALL IS DRAWN. The editor gives each body's middle and radius in the level's world, its look, its colour, the way to the star that
// lights it and its spin axis. Here its middle is turned into the camera's view (the game's ViewMatrix with up turned over, as the
// editor's triangles are: d3d_render.cpp, DrawEditorWorldTriangles), and a square facing the camera is put round it, wide enough to hold
// its disc on the screen and a star's glow. On that square avpx/shaders/hlsl/editorBall.psh finds, for each pixel, where its look meets the body, as
// the sky's pass finds it for a body on the sky (avpx/shaders/hlsl/skyBody.fxh), and gives the body's own look there (avpx/shaders/hlsl/skyBodyLook.fxh). The
// numbers it reads are the sky's, c1 to c7 (lightSkyBody.psh's list), worked out for this camera the way the sky's pass works them out for
// its own (sun_light.cpp, DrawTheSystemsBodies): the way to the body and its radius on the card, across and up its face, the way to its
// star and its spin axis on its face. The balls are drawn farthest first, so a nearer one is drawn over a farther one.
//
// THE STAR GLOBE behind them is star_globe.h's: the stars and the gas clouds round the system, which nothing of the editor's is in, so a
// level set in space can draw the same globe later. Here it is drawn first in the main view's drawing, over the sky's colour.
//
// WHAT IS CHECKED (Tao 3: the editor's numbers come from a level file's star system, read by the game's own hostile reader, but they are
// checked again here before they reach the card). At most kEditorBallsMost balls are kept. A ball with a radius under 1, or any number
// that isn't one (not a number, or infinite), is left out whole. A ball the eye is inside or nearly so, or behind the eye, is not drawn
// that frame. Every setting this changes on the card is put back afterwards (a state block of everything, as the editor's triangles do).

#include "3dc.h"
#include "d3_func.h"
#include "renderer.h"
#include "logstring.h"
#include "star_globe.h"    // the stars and the gas clouds round the system (StarGlobe_Draw)
#include "view_ways.h"     // a place or a way of the world into the view
#include "hole_gas.h"      // a black hole's turning gas, its picture made in code (HoleGas::Make), for editorHoleBall.psh
#include "planet_picture_file.h"   // a planet's picture file, the game's own checks (PlanetPicture_Check) and its copies (PlanetPicture_CopyBlocks)
#include "editor_sky_map.h"
#include "real_numbers.h"   // IsRealNumber: the ball's numbers told by their bits

#include <math.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

extern float ViewMatrix[12];   // the camera's view of the level for this frame, set once by TranslationSetup (kshape.cpp)

// The things this file keeps to itself: the balls and the globe the editor gave, the effects and pictures made for them, and the sums that draw them.
namespace
{
	std::vector<EditorBall> balls;           // R_SetEditorBalls' last list, each checked
	bool globeOn = false;                    // R_SetEditorStarGlobe's
	// globeSeed: the seed that makes the star globe's sky (the system's own number).
	unsigned int globeSeed = 0;

	effectID_t ballEffect = kNullEffectID;   // editorBall.vsh with editorBall.psh
	bool shadersTried = false;               // tried once a card; one that can't be made is said once
	IDirect3DTexture9 *holeGasPicture = 0;   // a black hole's turning gas (HoleGasPictureMade)
	bool holeGasTried = false;               // tried once a card; one that can't be made is said once

	// THE PICTURES WRAPPED ROUND BALLS (R_SetEditorBallWrap; added 2026-12-12 for the AvP port): each one's file as given, and
	// its picture on the card, made the first time a ball wears it (WrapPictureMade) with the file's own smaller copies down to 1 texel, so a
	// small ball reads its picture smoothly. One that can't be made is said once, and its balls are drawn by their colour. Since 2026-12-14
	// the file is a planet picture the game itself reads (planet_picture_file.h: DXT5, twice as wide as high, with all its copies), so the
	// editor and the game wear the same pictures from the same files
	struct Wrap
	{
		std::vector<uint8_t> file;   // the whole file, its heading and every copy, as PlanetPicture_Check passed it
		UINT width = 0;
		UINT height = 0;
		IDirect3DTexture9 *picture = 0;
		bool tried = false;
	};

	// wraps: the planet pictures the editor gave, by number, each with its card copy once made.
	Wrap wraps[kEditorBallWrapsMost];

	// THE SQUARE ROUND A BALL: a star's glow reaches kGlowReach times its radius (skyBodyLook.fxh kGlowReach), a planet's or a moon's disc
	// its radius; the square is a little wider than either (kSquareRoom), so the soft edge is never cut
	float const kGlowReach = 3.0f;
	// kSquareRoom: how much wider the square round a ball is than its disc or glow, so the soft edge is never cut.
	float const kSquareRoom = 1.1f;

	// A ball whose disc would cover more than this half-angle round the eye's look at it (in radians, about 75 degrees) is too near to draw
	float const kNearestHalfAngle = 1.3f;

	// BALLS KEPT IN FRONT OF THE FAR PLANE (added 2026-12-14; the bug that day: "when I zoom too far into a planet the star
	// dissappears"). Zoomed in on a planet, the rest of the system is millions of metres away, and the card draws nothing past its farthest
	// (the game's zFar: 1000 metres when this was written, 8000 metres since 2026-12-21; avpx/renderer/shared/d3d_render.cpp). So every ball farther
	// from the eye than kBallsFrom is drawn nearer, along the
	// eye's line to it, in the band from kBallsFrom to kBallsMost: its middle and its radius both made smaller by the same share, so it
	// covers the same part of the screen as where it really is. The band is filled from its far end, the farthest ball first, each one's
	// whole round face in front of the one before it with kBallsGap between them, so a nearer ball still hides a farther one where they
	// cross. kBallsFrom is the lines' farthest (the editor brings an orbit line's end in to 500 metres, kOrbitLinesMost), so the lines
	// pass in front of these balls, as they already did of a ball between 500 and 1000 metres. When the band is full (many big balls far
	// away), the last ones are put at its near end, and two of them crossing on the screen may show the wrong one in front
	double const kBallsFrom = 500000.0;
	// The band stays at 500 to 950 metres with the farther plane. It was picked a twentieth inside the old 1000 metres, and is now well inside the
	// 8000. How finely the depth buffer tells things apart out here is set by zNear, not zFar (about 750 mm at 900 metres with either), so
	// kBallsGap still holds. A band reaching further would need a much wider gap at its far end (about 46 m at 7000 metres), so it is left as it is
	double const kBallsMost = 950000.0;
	double const kBallsGap = 2000.0;       // the depth buffer tells apart two things about 750 mm apart this far out (24 bits, zNear 64), so more

	// THE TWO PARTS OF A BALL (editorBall.psh, c10.x): its disc, which hides what is behind it and has its round face's depth; and a star's
	// glow round its disc, which only adds light and has no depth of its own, so a line behind a star still shows through its glow
	float const kTheDisc = 0.0f;
	// kTheGlow: the value of Part.x for the second drawing, a star's glow round its disc.
	float const kTheGlow = 1.0f;

	// THE KINDS (renderer.h kEditorBallStar to kEditorBallHole): which pixel shader draws each (with editorBall.vsh), whether it has a glow
	// drawn as the second part, and how far its drawing reaches from its middle, in its radii, when the ball gives none (EditorBall::reach).
	// A kind with a shader of its own reads the same registers as editorBall.psh, c1 to c10, and its own four numbers in c11 (EditorBall::
	// extra). Its shader is made the first time a ball of its kind is drawn; one that can't be made is said once in the log, and its balls
	// are drawn by editorBall.psh with the numbers they were given
	struct Kind
	{
		char const *name;    // the effect's name
		char const *pixel;   // its pixel shader's file
		bool glows;          // its glow is drawn as the second part (kTheGlow)
		float reach;         // in its radii
	};

	// kKinds: for each kind of ball, its effect's name, its pixel shader's file, whether it has a glow drawn as the second part, and how far it reaches in its radii.
	Kind const kKinds[kEditorBallLooks] =
	{
		{ "editorBall", "editorBall.psh", true, kGlowReach },          // a star: its glow (skyBodyLook.fxh kGlowReach)
		{ "editorBall", "editorBall.psh", false, 1.0f },                // a planet or a moon
		{ "editorBall", "editorBall.psh", false, 1.0f },                // a gas giant
		{ "editorPulsarBall", "editorPulsarBall.psh", true, kGlowReach },  // a pulsar: a star, with its beams (its own shader)
		{ "editorHoleBall", "editorHoleBall.psh", true, 4.0f },         // a black hole: its shadow, then its ring, gas and glow as its second part (its own shader)
	};

	// kindEffect: the effect made for each kind of ball, once tried.
	effectID_t kindEffect[kEditorBallLooks] = { kNullEffectID, kNullEffectID, kNullEffectID, kNullEffectID, kNullEffectID };
	// kindTried: whether the effect of each kind has been tried yet.
	bool kindTried[kEditorBallLooks] = {};

	// AllNumbers: whether every number of a ball is a real number (not "not a number", not infinite), told by its bits.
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

	// WayIntoView: a way of the world into the camera's view (view_ways.h, on this frame's ViewMatrix); false when it has no direction.
	bool WayIntoView(float const way[3], double out[3])
	{
		return ViewWays_Way(ViewMatrix, way, out);
	}

	// A BLACK HOLE'S GAS PICTURE (avpx/game/weather-water/hole_gas.h, avpx/shaders/hlsl/holeGas.fxh): made the first time a hole is drawn on this card, on the managed pool
	// as the sky's own is (pixel_lights.cpp, HoleGasPicture, whose making this copies: a picture of its own here, let go with this file's
	// shaders, EditorSkyMap_LetGo). If it can't be made, a picture of one texel stands in, red 128 and alpha 255, which holeGas.fxh reads as
	// the gas as bright as it is without a picture, as the sky's does; if even that can't be, the log says so once, and the gas reads faint
	IDirect3DTexture9 *PictureOf(LPDIRECT3DDEVICE9 device, UINT width, UINT height, std::vector<uint32_t> const &texels)
	{
		IDirect3DTexture9 *picture = 0;
		D3DLOCKED_RECT locked = {};

		if (width == 0 || height == 0 || texels.size() != (size_t)width * height ||
			FAILED(device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &picture, NULL)) || !picture)
		{
			return 0;
		}

		// each row as the card lays it out: a row can take more room than its texels (its pitch), never less
		if (FAILED(picture->LockRect(0, &locked, NULL, 0)) || !locked.pBits || locked.Pitch < 0 || (UINT)locked.Pitch < width * sizeof(uint32_t))
		{
			picture->Release();
			return 0;
		}

		for (UINT row = 0; row < height; row++)
		{
			memcpy((unsigned char *)locked.pBits + (size_t)row * (size_t)locked.Pitch, &texels[(size_t)row * width], width * sizeof(uint32_t));
		}

		picture->UnlockRect(0);
		return picture;
	}

	// HoleGasPictureMade: the picture of a black hole's gas, made the first time a hole is drawn; a one-texel stand-in if the card cannot make it, 0 if even that fails (said once).
	IDirect3DTexture9 *HoleGasPictureMade(LPDIRECT3DDEVICE9 device)
	{
		if (!holeGasTried)
		{
			std::vector<uint32_t> texels;

			holeGasTried = true;
			HoleGas::Make(texels);
			holeGasPicture = PictureOf(device, (UINT)HoleGas::kAround, (UINT)HoleGas::kAcross, texels);

			if (!holeGasPicture)
			{
				holeGasPicture = PictureOf(device, 1, 1, std::vector<uint32_t>(1, 0xFF800000u));
			}

			if (!holeGasPicture)
			{
				LogString("the level editor's Sky Map: the card couldn't make the picture of a black hole's gas, so its gas is drawn faint (said once)");
			}
		}

		return holeGasPicture;
	}

	// A WRAPPED PICTURE ON THE CARD, with all its smaller copies: DXT5, as the file holds it (the card unpacks DXT5 itself), each copy's blocks
	// copied as the game copies a planet's picture (planet_picture.cpp, PlanetPicture_CopyBlocks). 0 when there is none, or the card can't
	// make it (said once)
	IDirect3DTexture9 *WrapPictureMade(LPDIRECT3DDEVICE9 device, int number)
	{
		Wrap &wrap = wraps[number];

		if (wrap.tried || wrap.width == 0)
		{
			return wrap.picture;
		}

		wrap.tried = true;

		uint32_t const levels = PlanetPicture_Levels(wrap.width);
		IDirect3DTexture9 *picture = 0;

		if (FAILED(device->CreateTexture(wrap.width, wrap.height, levels, 0, D3DFMT_DXT5, D3DPOOL_MANAGED, &picture, NULL)) || !picture ||
			picture->GetLevelCount() != levels)
		{
			if (picture)
			{
				picture->Release();
			}

			LogString("the level editor's Sky Map: the card couldn't make a planet's picture, so its balls are drawn by their colour (said once)");
			return 0;
		}

		for (uint32_t level = 0; level < levels; level++)
		{
			D3DLOCKED_RECT locked = {};

			// the file passed PlanetPicture_Check when it was given (R_SetEditorBallWrap), so each copy is where CopyAt says and as long as it
			// should be; CopyBlocks writes nothing when the card's rows are shorter than a row of blocks
			bool const locks = SUCCEEDED(picture->LockRect(level, &locked, NULL, 0)) && locked.pBits && locked.Pitch > 0;
			bool const copied = locks && PlanetPicture_CopyBlocks(wrap.file.data() + PlanetPicture_CopyAt(wrap.width, wrap.height, level),
				PlanetPicture_LevelSide(wrap.width, level), PlanetPicture_LevelSide(wrap.height, level), (uint8_t *)locked.pBits, (uint32_t)locked.Pitch);

			if (locks)
			{
				picture->UnlockRect(level);
			}

			if (!copied)
			{
				picture->Release();
				LogString("the level editor's Sky Map: the card couldn't fill a planet's picture, so its balls are drawn by their colour (said once)");
				return 0;
			}
		}

		wrap.picture = picture;
		return picture;
	}

	// The balls' shader, tried once a card; false when it can't be made (the editor then draws its plain solids)
	bool ShadersMade()
	{
		if (!shadersTried && d3d.effectSystem && d3d.mainDecl)
		{
			shadersTried = true;
			ballEffect = d3d.effectSystem->Add("editorBall", "editorBall.vsh", "editorBall.psh", d3d.mainDecl);

			if (ballEffect == kNullEffectID)
			{
				LogString("the level editor's Sky Map: its balls' shader (editorBall.vsh, editorBall.psh) couldn't be made, so its plain solids are drawn");
			}
		}

		return ballEffect != kNullEffectID;
	}

	// The balls' settings on the card: the game's projection on their vertex shader, the main list's corners, no fixed-function texture
	// stages, no fog, no lighting, no stencil or scissor, every colour written
	void CommonSettings(LPDIRECT3DDEVICE9 device, effectID_t effect)
	{
		d3d.effectSystem->SetActive(effect);
		d3d.effectSystem->SetVertexShaderConstant(effect, 0, CONST_MATRIX, &d3d.matProjection);
		d3d.mainDecl->Set();

		device->SetRenderState(D3DRS_LIGHTING, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	}

	// Corner: one corner of a ball's square, white, with no picture place.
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

	effectID_t activeEffect = kNullEffectID;   // the effect set on the card for the balls (DrawTheBalls, DrawOneBall)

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
				LogString(std::string("the level editor's Sky Map: the shader ") + kind.pixel + " couldn't be made, so its balls are drawn as plain balls (said once)");
			}
		}

		return (kindEffect[look] != kNullEffectID) ? kindEffect[look] : ballEffect;
	}

	// One ball's square, with its numbers (below)
	void DrawOneBall(LPDIRECT3DDEVICE9 device, BallInView const &one);

	// THE BALLS (above)
	void DrawTheBalls(LPDIRECT3DDEVICE9 device)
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

		// the balls past kBallsFrom drawn nearer, in the band, farthest first (BALLS KEPT IN FRONT OF THE FAR PLANE, above). "room" is the
		// farthest the next one's back may reach; "share" is the sine of the half-angle its disc covers, which the move keeps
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

		CommonSettings(device, ballEffect);
		device->SetTexture(0, NULL);
		activeEffect = ballEffect;

		// what it gives, plus what is there times one less its alpha (the sky's own blend for a body); its round face's depth, compared and
		// written, so the editor's lines after it pass behind and in front of it as round a ball
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
		device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

		float const depthSums[4] = { d3d.matProjection._33, d3d.matProjection._43, 0.0f, 0.0f };

		device->SetPixelShaderConstantF(9, depthSums, 1);

		// every ball's disc, farthest first, then every star's glow, which only adds, compared with the discs' depth but writing none
		for (int part = 0; part < 2; part++)
		{
			float const which[4] = { part == 0 ? kTheDisc : kTheGlow, 0.0f, 0.0f, 0.0f };

			device->SetPixelShaderConstantF(10, which, 1);

			if (part == 1)
			{
				device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
			}

			for (BallInView const &one : inView)
			{
				// (a planet's or a moon's air had a rim in the glow part from 2026-12-08 to 2026-12-14; its air is over its face now, editorBall.psh).
				// A hazy air's slightest halo (since 2026-12-14, EditorBall::haze) is drawn in the glow part again, by the same shader
				if (part == 0 || kKinds[one.ball->look].glows || (one.ball->haze > 0.0f && (one.ball->look == kEditorBallPlanet || one.ball->look == kEditorBallGiant)))
				{
					DrawOneBall(device, one);
				}
			}
		}
	}

	// One ball's square, with its numbers (DrawTheBalls, above)
	void DrawOneBall(LPDIRECT3DDEVICE9 device, BallInView const &one)
	{
		EditorBall const &ball = *one.ball;
		Kind const &kind = kKinds[ball.look];
		bool const star = ball.look == kEditorBallStar || ball.look == kEditorBallPulsar;

		// its kind's shader (THE KINDS, above), set only when it is not the one set already, with the projection it needs
		effectID_t const effect = EffectFor(ball.look);

		if (effect != activeEffect)
		{
			d3d.effectSystem->SetActive(effect);
			d3d.effectSystem->SetVertexShaderConstant(effect, 0, CONST_MATRIX, &d3d.matProjection);
			activeEffect = effect;
		}
		double const way[3] = { one.middle[0] / one.distance, one.middle[1] / one.distance, one.middle[2] / one.distance };
		double const radius = one.radius;   // the ball's own, or less when it is drawn nearer (BALLS KEPT IN FRONT OF THE FAR PLANE)

		// its radius on the card: the tangent of the half-angle its disc covers round the look at it (the sky's c1.w)
		double const halfAngle = asin(radius / one.distance);
		double const onCard = tan(halfAngle);

		// up its face: the camera's up, less its part along the way to the body, made one unit long; across it: square to both (as the
		// sky's pass makes them, with the camera's up for the sky's). A body straight above or below the eye takes the view's ahead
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

		// A PULSAR, as the sky gives one to lightSkyPulsar.psh (sun_light.cpp, THE PULSAR): its axis is the way one of its beams points (the
		// other opposite), given in c7.xyz AS THE CAMERA SEES IT, not on its face; and its beams' size in c4.w (EditorBall::extra[0], 0: none)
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

		device->SetPixelShaderConstantF(1, &numbers[0][0], 8);
		// its kind's own four numbers; none for a hole drawn by the plain shader, which would read them as an air's rim (editorBall.psh)
		float const noNumbers[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		device->SetPixelShaderConstantF(11, holeAsPlain ? noNumbers : ball.extra, 1);

		// ITS PICTURE WRAPPED ROUND IT (R_SetEditorBallWrap; a planet or a moon drawn by editorBall.psh only): on s3, the sampler the sky's list
		// gives a body's picture, tiled round and held at the poles, read through its smaller copies; c12 and c13 the ways its picture's middle
		// column and a quarter turn east of that face, on its face as its axis is, and c12.w 1 when it wears one. The state block put back
		// after the balls (EditorSkyMap_Draw) takes the picture off again
		// SINCE 2026-12-14 the ways are given whenever they are known, picture or none: its clouds go round it by them too (c15, s5, below)
		IDirect3DTexture9 *const wrapPicture = (effect == ballEffect && !star && ball.wrap >= 0) ? WrapPictureMade(device, ball.wrap) : 0;
		double wrapMiddleWay[3], wrapEastWay[3];
		float wrapNumbers[2][4] = {};
		bool const waysKnown = effect == ballEffect && !star && WayIntoView(ball.wrapMiddle, wrapMiddleWay) && WayIntoView(ball.wrapEast, wrapEastWay);

		if (waysKnown)
		{
			onFace(wrapMiddleWay, wrapNumbers[0]);
			onFace(wrapEastWay, wrapNumbers[1]);
		}

		if (wrapPicture && waysKnown)
		{
			int const kWrapSampler = 3;

			wrapNumbers[0][3] = 1.0f;
			device->SetTexture(kWrapSampler, wrapPicture);
			device->SetSamplerState(kWrapSampler, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kWrapSampler, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kWrapSampler, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kWrapSampler, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
			device->SetSamplerState(kWrapSampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		}

		device->SetPixelShaderConstantF(12, &wrapNumbers[0][0], 2);

		// ITS AIR SEEN FROM SPACE (EditorBall::airLoss, cloudColour, cloud; added 2026-12-14): c14 what its air takes and lets through, c15 its
		// clouds' colour and, in .w, 1 when its clouds' picture is on s5, tiled round as its picture is. A planet or a moon drawn by
		// editorBall.psh with an air only; c14 and c15 are 0 for every other ball, and editorBall.psh then draws no air. The state block put
		// back after the balls takes the picture off again
		bool const airy = effect == ballEffect && !star && ball.extra[3] > 0.5f;
		IDirect3DTexture9 *const cloudPicture = (airy && waysKnown && ball.cloud >= 0) ? WrapPictureMade(device, ball.cloud) : 0;
		float airNumbers[2][4] = {};

		if (airy)
		{
			memcpy(airNumbers[0], ball.airLoss, sizeof(airNumbers[0]));
			memcpy(airNumbers[1], ball.cloudColour, sizeof(ball.cloudColour));
		}

		if (cloudPicture)
		{
			int const kCloudSampler = 5;   // the sampler the sky's pass gives its clouds (pixel_lights.cpp kSamplerSunClouds)

			airNumbers[1][3] = 1.0f;
			device->SetTexture(kCloudSampler, cloudPicture);
			device->SetSamplerState(kCloudSampler, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kCloudSampler, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kCloudSampler, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kCloudSampler, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
			device->SetSamplerState(kCloudSampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		}

		device->SetPixelShaderConstantF(14, &airNumbers[0][0], 2);

		// ITS WIND AND ITS HAZE (EditorBall::cloudTurn, haze; added 2026-12-14): c16, 0s for every ball but a planet or a moon with an air
		float const airMore[4] = { airy ? ball.cloudTurn : 0.0f, airy ? ball.haze : 0.0f, 0.0f, 0.0f };

		device->SetPixelShaderConstantF(16, airMore, 1);

		// ITS HALO (EditorBall::haloLook; added 2026-12-14): c19, its colour and its reach, 0s for every ball but a planet or a moon with an air
		float const haloLook[4] = { airy ? ball.haloLook[0] : 0.0f, airy ? ball.haloLook[1] : 0.0f, airy ? ball.haloLook[2] : 0.0f, airy ? ball.haloLook[3] : 0.0f };

		device->SetPixelShaderConstantF(19, haloLook, 1);

		// A BLACK HOLE's gas picture on s7, where holeGas.fxh reads it, wrapped round the disc and held across it, as the sky's (pixel_lights.cpp
		// puts it there the same way). The state block put back after the balls (EditorSkyMap_Draw) takes it off again
		if (ball.look == kEditorBallHole && !holeAsPlain)
		{
			int const kHoleGasSampler = 7;

			device->SetTexture(kHoleGasSampler, HoleGasPictureMade(device));
			device->SetSamplerState(kHoleGasSampler, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kHoleGasSampler, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(kHoleGasSampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
			device->SetSamplerState(kHoleGasSampler, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
			device->SetSamplerState(kHoleGasSampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		}

		// the square round it, facing the camera, at its middle's depth. The look at its disc's edge (or its glow's) is reach off the
		// look at its middle, as the shader measures it on the card (kGlowReach of its radius there for a star's glow); the body is
		// offMiddle off the view's own ahead. On the square's plane, the farthest that look lands from the body's middle is on the side
		// away from the view's middle: tan(offMiddle + reach) less tan(offMiddle), times the plane's distance ahead. Held under 83 degrees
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

		device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, square, sizeof(D3DLVERTEX));
	}
}

// R_SetEditorBalls: takes the editor's balls (at most kEditorBallsMost); a ball with a kind this file does not know, a radius under 1, a number that is not a real number or a reach over a thousand radii is left out whole.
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

			// a picture number this file doesn't hold is none (its clouds' too, since 2026-12-14)
			if (balls.back().wrap < 0 || balls.back().wrap >= kEditorBallWrapsMost)
			{
				balls.back().wrap = -1;
			}

			if (balls.back().cloud < 0 || balls.back().cloud >= kEditorBallWrapsMost)
			{
				balls.back().cloud = -1;
			}

			// the clouds' turn held to 0 to under 1 of a round, and the haze to 0 to 1 (since 2026-12-14)
			balls.back().cloudTurn = balls.back().cloudTurn - floorf(balls.back().cloudTurn);
			balls.back().haze = (balls.back().haze < 0.0f) ? 0.0f : (balls.back().haze > 1.0f) ? 1.0f : balls.back().haze;
		}
	}
}

// R_EditorSkyBodyWears: declared in sun_light.cpp, its one caller (renderer.h knows no card types)
bool R_EditorSkyBodyWears(LPDIRECT3DDEVICE9 device, int body, IDirect3DTexture9 **wrap, IDirect3DTexture9 **clouds, float *cloudTurn)
{
	if (!device || !wrap || !clouds || !cloudTurn || body < 0)
	{
		return false;
	}

	*wrap = 0;
	*clouds = 0;
	*cloudTurn = 0.0f;

	for (EditorBall const &ball : balls)
	{
		if (ball.body == body)
		{
			*wrap = (ball.wrap >= 0) ? WrapPictureMade(device, ball.wrap) : 0;
			*clouds = (ball.cloud >= 0) ? WrapPictureMade(device, ball.cloud) : 0;
			*cloudTurn = ball.cloudTurn;
			return true;
		}
	}

	return false;
}

// R_SetEditorBallWrap: takes a planet picture file by number, after the game's own checks (PlanetPicture_Check); false when the file is refused. A null file clears the number.
bool R_SetEditorBallWrap(int number, const unsigned char *file, size_t bytes)
{
	if (number < 0 || number >= kEditorBallWrapsMost)
	{
		return false;
	}

	Wrap &wrap = wraps[number];

	if (wrap.picture)
	{
		wrap.picture->Release();
	}

	wrap = Wrap();

	if (!file)
	{
		return true;
	}

	// the game's own checks on a planet's picture, again here (the editor checked it before): its length first, then its heading, its shape
	// and that it is exactly as long as its heading says
	uint32_t width = 0, height = 0;

	if (PlanetPicture_Check(file, (uint64_t)bytes, &width, &height) != 0)
	{
		return false;
	}

	wrap.file.assign(file, file + bytes);
	wrap.width = (UINT)width;
	wrap.height = (UINT)height;
	return true;
}

// R_SetEditorStarGlobe: turns the star globe behind the balls on or off, with its seed.
void R_SetEditorStarGlobe(bool on, unsigned int seed)
{
	globeOn = on;
	globeSeed = seed;
}

// R_EditorSkyMapDrawable: whether the balls' shader can be made on this card; false means the editor draws its plain solids.
bool R_EditorSkyMapDrawable()
{
	return ShadersMade();
}

// EditorSkyMap_Draw: draws the star globe and the balls in the main view's drawing (slot 0 only), putting back every setting it changed.
void EditorSkyMap_Draw(int linesSlot)
{
	if (linesSlot != 0 || (!globeOn && balls.empty()) || !d3d.lpD3DDevice)
	{
		return;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)) || !asItWas)
	{
		return;
	}

	if (globeOn)
	{
		StarGlobe_Draw(device, globeSeed);
	}

	if (!balls.empty() && ShadersMade())
	{
		DrawTheBalls(device);
	}

	asItWas->Apply();
	asItWas->Release();
}

// EditorSkyMap_LetGo: lets go of what the sky map made on the card (globe, gas picture, planet pictures' card copies) when the device goes.
void EditorSkyMap_LetGo()
{
	StarGlobe_LetGo();

	if (holeGasPicture)
	{
		holeGasPicture->Release();
		holeGasPicture = 0;
	}

	holeGasTried = false;

	// the wrapped pictures' copies on the card go, their files stay, so the next card makes them again
	for (Wrap &wrap : wraps)
	{
		if (wrap.picture)
		{
			wrap.picture->Release();
			wrap.picture = 0;
		}

		wrap.tried = false;
	}

	ballEffect = kNullEffectID;
	shadersTried = false;
	activeEffect = kNullEffectID;

	for (int look = 0; look < kEditorBallLooks; look++)
	{
		kindEffect[look] = kNullEffectID;
		kindTried[look] = false;
	}
}
