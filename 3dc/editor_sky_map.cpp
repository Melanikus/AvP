// editor_sky_map.cpp: see editor_sky_map.h, and renderer.h for what the editor gives (R_SetEditorBalls, R_SetEditorStarGlobe,
// R_EditorSkyMapDrawable). Written 2026-12-08 for the AvP port.
//
// HOW A BALL IS DRAWN. The editor gives each body's middle and radius in the level's world, its look, its colour, the way to the star that
// lights it and its spin axis. Here its middle is turned into the camera's view (the game's ViewMatrix with up turned over, as the
// editor's triangles are: d3d_render.cpp, DrawEditorWorldTriangles), and a square facing the camera is put round it, wide enough to hold
// its disc on the screen and a star's glow. On that square shaders/editorBall.psh finds, for each pixel, where its look meets the body, as
// the sky's pass finds it for a body on the sky (shaders/skyBody.fxh), and gives the body's own look there (shaders/skyBodyLook.fxh). The
// numbers it reads are the sky's, c1 to c7 (lightSkyBody.psh's list), worked out for this camera the way the sky's pass works them out for
// its own (sun_light.cpp, DrawTheSystemsBodies): the way to the body and its radius on the card, across and up its face, the way to its
// star and its spin axis on its face. The balls are drawn farthest first, so a nearer one is drawn over a farther one.
//
// HOW THE STAR GLOBE IS DRAWN. A sphere of kGlobeRows by kGlobeColumns faces round the eye, seen from inside (asked for: "a 'globe' with no
// backfacing holding the system"): of its faces, only those turned toward the inside are drawn. Its corners are fixed ways in the world,
// turned into the camera's view each frame, so its stars keep their places as the camera turns, and it is round the eye, so it never
// comes nearer as the camera moves. Which way round a face turns on the screen depends on the view (the game's turns up over), so the
// card's cull is chosen each frame from how one face in front of the eye turns there. It is drawn first, over whatever the view drew
// before (the sky's colour too), with no depth: everything after it is in front of it. Its stars are made by shaders/editorStarGlobe.psh.
//
// WHAT IS CHECKED (Tao 3: the editor's numbers come from a level file's star system, read by the game's own hostile reader, but they are
// checked again here before they reach the card). At most kEditorBallsMost balls are kept. A ball with a radius under 1, or any number
// that isn't one (not a number, or infinite), is left out whole. A ball the eye is inside or nearly so, or behind the eye, is not drawn
// that frame. Every setting this changes on the card is put back afterwards (a state block of everything, as the editor's triangles do).

#include "3dc.h"
#include "d3_func.h"
#include "renderer.h"
#include "logString.h"
#include "star_system.h"   // the star kinds' colours, for the globe's stars (StarSystem::StarKindNumber)
#include "hole_gas.h"      // a black hole's turning gas, its picture made in code (HoleGas::Make), for editorHoleBall.psh
#include "editor_sky_map.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

extern float ViewMatrix[12];   // the camera's view of the level for this frame, set once by TranslationSetup (kshape.cpp)

namespace
{
	std::vector<EditorBall> balls;           // R_SetEditorBalls' last list, each checked
	bool globeOn = false;                    // R_SetEditorStarGlobe's
	unsigned int globeSeed = 0;

	effectID_t ballEffect = kNullEffectID;   // editorBall.vsh with editorBall.psh
	effectID_t globeEffect = kNullEffectID;  // editorBall.vsh with editorStarGlobe.psh
	bool shadersTried = false;               // both are tried once a card; one that can't be made is said once
	IDirect3DTexture9 *kindsPicture = 0;     // the star kinds' colours for the globe (MakeTheKindsPicture)
	IDirect3DTexture9 *holeGasPicture = 0;   // a black hole's turning gas (HoleGasPictureMade)
	bool holeGasTried = false;               // tried once a card; one that can't be made is said once

	// THE GLOBE'S SIZE: kGlobeRows bands from pole to pole, each cut into kGlobeColumns faces round, two triangles each. Enough that its
	// faces' straight edges never show: each pixel finds its own way from them (editorBall.vsh), and the stars are made from that way
	int const kGlobeRows = 24;
	int const kGlobeColumns = 48;

	// THE GLOBE'S STARS (editorStarGlobe.psh says how they are made). Picked for the look: kGlobeCells cells from the middle of a ball of
	// one unit to its edge, so about one cell to a degree on the sky, and a star in kGlobeShare of them
	float const kGlobeCells = 60.0f;
	float const kGlobeShare = 0.25f;

	// THE STAR KINDS' COLOURS (the globe's Kinds picture, kKindsAcross texels: editorStarGlobe.psh kKindsAcross). Each kind of the game's
	// table (star_system.h, StarKindNumber) is put in as many texels as how often its stars are among those the eye sees in a night sky:
	// mostly hot blue-white and white stars and orange giants, which are bright enough to be seen from far off. The red dwarfs, the
	// commonest stars there are, are too faint to see; a white dwarf and a brown dwarf too. Real in kind; the counts are picked.
	int const kKindsAcross = 16;
	int const kKindRows[kKindsAcross] =
	{
		0,              // O, the hottest, blue
		1, 1, 1,        // B, blue-white
		2, 2, 2,        // A, white
		3, 3,           // F, yellow-white
		4, 4,           // G, our sun's kind
		5,              // K, orange
		8, 8,           // an orange giant
		9,              // a red giant
		11,             // a blue supergiant
	};

	// THE SQUARE ROUND A BALL: a star's glow reaches kGlowReach times its radius (skyBodyLook.fxh kGlowReach), a planet's or a moon's disc
	// its radius; the square is a little wider than either (kSquareRoom), so the soft edge is never cut
	float const kGlowReach = 3.0f;
	float const kSquareRoom = 1.1f;

	// A ball whose disc would cover more than this half-angle round the eye's look at it (in radians, about 75 degrees) is too near to draw
	float const kNearestHalfAngle = 1.3f;

	// THE TWO PARTS OF A BALL (editorBall.psh, c10.x): its disc, which hides what is behind it and has its round face's depth; and a star's
	// glow round its disc, which only adds light and has no depth of its own, so a line behind a star still shows through its glow
	float const kTheDisc = 0.0f;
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

	Kind const kKinds[kEditorBallLooks] =
	{
		{ "editorBall", "editorBall.psh", true, kGlowReach },          // a star: its glow (skyBodyLook.fxh kGlowReach)
		{ "editorBall", "editorBall.psh", false, 1.0f },                // a planet or a moon
		{ "editorBall", "editorBall.psh", false, 1.0f },                // a gas giant
		{ "editorPulsarBall", "editorPulsarBall.psh", true, kGlowReach },  // a pulsar: a star, with its beams (its own shader)
		{ "editorHoleBall", "editorHoleBall.psh", true, 4.0f },         // a black hole: its shadow, then its ring, gas and glow as its second part (its own shader)
	};

	effectID_t kindEffect[kEditorBallLooks] = { kNullEffectID, kNullEffectID, kNullEffectID, kNullEffectID, kNullEffectID };
	bool kindTried[kEditorBallLooks] = {};

	bool AllNumbers(EditorBall const &ball)
	{
		float const each[] = { ball.toLamp[0], ball.toLamp[1], ball.toLamp[2], ball.darkSide, ball.axis[0], ball.axis[1], ball.axis[2], ball.reach,
			ball.extra[0], ball.extra[1], ball.extra[2], ball.extra[3] };

		for (float one : each)
		{
			if (!isfinite(one))
			{
				return false;
			}
		}

		return true;
	}

	// A place of the world into the camera's view (the game's ViewMatrix, then up turned over, as the editor's triangles are), in doubles
	void PlaceIntoView(double x, double y, double z, double out[3])
	{
		out[0] = ViewMatrix[0] * x + ViewMatrix[1] * y + ViewMatrix[2] * z + ViewMatrix[3];
		out[1] = -(ViewMatrix[4] * x + ViewMatrix[5] * y + ViewMatrix[6] * z + ViewMatrix[7]);
		out[2] = ViewMatrix[8] * x + ViewMatrix[9] * y + ViewMatrix[10] * z + ViewMatrix[11];
	}

	// A way of the world into the camera's view: turned only, not moved; made one unit long. False for a way of no length
	bool WayIntoView(float const way[3], double out[3])
	{
		out[0] = ViewMatrix[0] * way[0] + ViewMatrix[1] * way[1] + ViewMatrix[2] * way[2];
		out[1] = -(ViewMatrix[4] * way[0] + ViewMatrix[5] * way[1] + ViewMatrix[6] * way[2]);
		out[2] = ViewMatrix[8] * way[0] + ViewMatrix[9] * way[1] + ViewMatrix[10] * way[2];

		double const length = sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);

		if (!(length > 1e-9))
		{
			return false;
		}

		out[0] /= length;
		out[1] /= length;
		out[2] /= length;
		return true;
	}

	// The view's turn undone: the three rows that turn a way of the camera's view back into the world's (the inverse of ViewMatrix's turn,
	// with up turned over). False when the view's turn has none (it squashes a way to nothing)
	bool ViewBackToWorld(float rows[3][4])
	{
		double const m[3][3] =
		{
			{ ViewMatrix[0], ViewMatrix[1], ViewMatrix[2] },
			{ -ViewMatrix[4], -ViewMatrix[5], -ViewMatrix[6] },
			{ ViewMatrix[8], ViewMatrix[9], ViewMatrix[10] },
		};
		double const det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
			m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);

		if (!(fabs(det) > 1e-12))
		{
			return false;
		}

		// each number of the inverse: its cofactor over the determinant, the rows and columns swapped
		for (int row = 0; row < 3; row++)
		{
			for (int column = 0; column < 3; column++)
			{
				int const r0 = (column + 1) % 3, r1 = (column + 2) % 3, c0 = (row + 1) % 3, c1 = (row + 2) % 3;

				rows[row][column] = (float)((m[r0][c0] * m[r1][c1] - m[r0][c1] * m[r1][c0]) / det);
			}

			rows[row][3] = 0.0f;
		}

		return true;
	}

	// THE STAR KINDS' PICTURE (kKindRows, above): made once a card, on the managed pool, so it outlives a reset
	bool MakeTheKindsPicture(LPDIRECT3DDEVICE9 device)
	{
		if (kindsPicture)
		{
			return true;
		}

		if (FAILED(device->CreateTexture(kKindsAcross, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &kindsPicture, NULL)) || !kindsPicture)
		{
			kindsPicture = 0;
			return false;
		}

		D3DLOCKED_RECT locked;

		if (FAILED(kindsPicture->LockRect(0, &locked, NULL, 0)) || !locked.pBits)
		{
			kindsPicture->Release();
			kindsPicture = 0;
			return false;
		}

		D3DCOLOR *const texels = (D3DCOLOR *)locked.pBits;

		for (int at = 0; at < kKindsAcross; at++)
		{
			StarSystem::StarKind const &kind = StarSystem::StarKindNumber(kKindRows[at]);

			texels[at] = D3DCOLOR_ARGB(255, kind.red & 255, kind.green & 255, kind.blue & 255);
		}

		kindsPicture->UnlockRect(0);
		return true;
	}

	// A BLACK HOLE'S GAS PICTURE (3dc/hole_gas.h, shaders/holeGas.fxh): made the first time a hole is drawn on this card, on the managed pool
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

	// Both shaders, tried once a card; false when the balls' can't be made (the editor then draws its plain solids)
	bool ShadersMade()
	{
		if (!shadersTried && d3d.effectSystem && d3d.mainDecl)
		{
			shadersTried = true;
			ballEffect = d3d.effectSystem->Add("editorBall", "editorBall.vsh", "editorBall.psh", d3d.mainDecl);
			globeEffect = d3d.effectSystem->Add("editorStarGlobe", "editorBall.vsh", "editorStarGlobe.psh", d3d.mainDecl);

			if (ballEffect == kNullEffectID)
			{
				LogString("the level editor's Sky Map: its balls' shader (editorBall.vsh, editorBall.psh) couldn't be made, so its plain solids are drawn");
			}

			if (globeEffect == kNullEffectID)
			{
				LogString("the level editor's Sky Map: its star globe's shader (editorStarGlobe.psh) couldn't be made, so it has no stars round it");
			}
		}

		return ballEffect != kNullEffectID;
	}

	// The card's settings both drawings share: the game's projection on the shared vertex shader, the main list's corners, no fixed-function
	// texture stages, no fog, no lighting, no stencil or scissor, every colour written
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

	// THE STAR GLOBE (above)
	void DrawTheGlobe(LPDIRECT3DDEVICE9 device)
	{
		if (globeEffect == kNullEffectID || !MakeTheKindsPicture(device))
		{
			return;
		}

		float toWorld[3][4];

		if (!ViewBackToWorld(toWorld))
		{
			return;
		}

		// its radius: between the projection's nearest and farthest, so no corner is cut off by either (their geometric middle). The
		// projection's depth is _33 + _43 / z, so its nearest is -_43 / _33 and its farthest _43 / (1 - _33)
		double const a = d3d.matProjection._33, b = d3d.matProjection._43;
		double const nearest = (a != 0.0) ? -b / a : 0.0, farthest = (a != 1.0) ? b / (1.0 - a) : 0.0;

		if (!(nearest > 0.0 && farthest > nearest))
		{
			return;
		}

		double const radius = sqrt(nearest * farthest);

		// its corners: fixed ways in the world (x east, y down, z north, as the level's), turned into the view, at its radius round the eye
		static std::vector<D3DLVERTEX> vertices;
		vertices.clear();
		vertices.reserve((size_t)kGlobeRows * kGlobeColumns * 6);

		auto cornerAt = [&](int row, int column, double out[3])
		{
			double const down = 3.14159265358979 * (double)row / (double)kGlobeRows;            // from the top pole
			double const round = 6.28318530717959 * (double)column / (double)kGlobeColumns;
			float const way[3] = { (float)(sin(down) * cos(round)), (float)-cos(down), (float)(sin(down) * sin(round)) };
			double inView[3];

			if (!WayIntoView(way, inView))
			{
				inView[0] = inView[1] = 0.0;
				inView[2] = 1.0;
			}

			out[0] = inView[0] * radius;
			out[1] = inView[1] * radius;
			out[2] = inView[2] * radius;
		};

		// the cull: from how the first face wholly in front of the eye turns on the screen (above). The card culls by how a face turns as it is
		// seen on the screen, up being up there, as in the projection's own x and y; on those, the sign of the cross of three corners says it
		DWORD cull = D3DCULL_NONE;

		for (int row = 0; row < kGlobeRows; row++)
		{
			for (int column = 0; column < kGlobeColumns; column++)
			{
				double c[4][3];

				cornerAt(row, column, c[0]);
				cornerAt(row + 1, column, c[1]);
				cornerAt(row + 1, column + 1, c[2]);
				cornerAt(row, column + 1, c[3]);

				// two triangles: 0, 1, 2 and 0, 2, 3
				int const faces[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

				for (int face = 0; face < 2; face++)
				{
					double const *p0 = c[faces[face][0]], *p1 = c[faces[face][1]], *p2 = c[faces[face][2]];

					vertices.push_back(Corner(p0));
					vertices.push_back(Corner(p1));
					vertices.push_back(Corner(p2));

					if (cull == D3DCULL_NONE && p0[2] > nearest && p1[2] > nearest && p2[2] > nearest)
					{
						double const x0 = p0[0] / p0[2] * d3d.matProjection._11, y0 = p0[1] / p0[2] * d3d.matProjection._22;
						double const x1 = p1[0] / p1[2] * d3d.matProjection._11, y1 = p1[1] / p1[2] * d3d.matProjection._22;
						double const x2 = p2[0] / p2[2] * d3d.matProjection._11, y2 = p2[1] / p2[2] * d3d.matProjection._22;
						double const turn = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);

						// counterclockwise as seen is kept by culling the clockwise faces (D3DCULL_CW); and the other way round. A face
						// seen edge-on (no turn) says nothing: the next one is asked
						cull = (turn > 1e-12) ? D3DCULL_CW : (turn < -1e-12) ? D3DCULL_CCW : D3DCULL_NONE;
					}
				}
			}
		}

		// one pixel's width on the sky at the screen's middle: the projection's _22 is one over the tangent of half the view's height
		D3DVIEWPORT9 viewport;

		if (FAILED(device->GetViewport(&viewport)) || viewport.Height == 0 || !(d3d.matProjection._22 > 0.0f))
		{
			return;
		}

		float const pixel = 2.0f / (d3d.matProjection._22 * (float)viewport.Height);
		float const globe[4] = { (float)(globeSeed & 0xFFFFu) / 65536.0f, kGlobeCells, kGlobeShare, pixel };

		CommonSettings(device, globeEffect);
		device->SetPixelShaderConstantF(0, globe, 1);
		device->SetPixelShaderConstantF(1, &toWorld[0][0], 3);
		device->SetTexture(0, kindsPicture);
		device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

		// over whatever was there, with no depth: everything after it is in front of it
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_CULLMODE, cull);

		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(vertices.size() / 3), vertices.data(), sizeof(D3DLVERTEX));
	}

	// THE CARD'S TIME FOR THE GLOBE AND THE BALLS (a proof's measure, 2026-12-08: the globe's shader takes 369 steps a pixel, over the whole
	// view). Once every kTimedEvery milliseconds the drawing is timed on the card with timestamp queries and waited for there and then, at
	// most kLongestWait (a short stall, once in that time); the log says the average once every kSaidEvery. The queries are made and let go
	// within the drawing, so nothing of this is on the card between frames, and a reset finds nothing of it
	DWORD const kTimedEvery = 2000;
	DWORD const kSaidEvery = 10000;
	DWORD const kLongestWait = 200;

	struct CardTimer
	{
		IDirect3DQuery9 *disjoint = 0;   // whether the card's clock jumped while timing (then the times are thrown away)
		IDirect3DQuery9 *frequency = 0;  // the card's clock's ticks a second
		IDirect3DQuery9 *marks[3] = {};  // its clock at the start, after the globe, after the balls
	};

	DWORD lastTimed = 0, lastSaid = 0;
	double globeMsSum = 0.0, ballsMsSum = 0.0;
	int timedCount = 0;

	void LetGoOfTimer(CardTimer *timer)
	{
		IDirect3DQuery9 **const all[5] = { &timer->disjoint, &timer->frequency, &timer->marks[0], &timer->marks[1], &timer->marks[2] };

		for (IDirect3DQuery9 **one : all)
		{
			if (*one)
			{
				(*one)->Release();
				*one = 0;
			}
		}
	}

	// The timer started, when it is time to time a drawing and the card has the queries; false (and nothing made) otherwise
	bool StartTimer(LPDIRECT3DDEVICE9 device, CardTimer *timer)
	{
		DWORD const now = GetTickCount();

		if (lastTimed != 0 && now - lastTimed < kTimedEvery)
		{
			return false;
		}

		lastTimed = now;

		if (FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMPDISJOINT, &timer->disjoint)) || FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMPFREQ, &timer->frequency)) ||
			FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &timer->marks[0])) || FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &timer->marks[1])) ||
			FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &timer->marks[2])))
		{
			LetGoOfTimer(timer);
			return false;
		}

		timer->disjoint->Issue(D3DISSUE_BEGIN);
		timer->marks[0]->Issue(D3DISSUE_END);
		return true;
	}

	// One query's answer, waited for at most until the deadline; false when it didn't come
	template <typename Answer> bool Wait(IDirect3DQuery9 *query, Answer *answer, DWORD deadline)
	{
		for (;;)
		{
			HRESULT const got = query->GetData(answer, sizeof(Answer), D3DGETDATA_FLUSH);

			if (got == S_OK)
			{
				return true;
			}

			if (got != S_FALSE || (LONG)(GetTickCount() - deadline) > 0)
			{
				return false;
			}
		}
	}

	// The timer ended: its answers read, added up, and said in the log once every kSaidEvery; the queries let go either way
	void EndTimer(CardTimer *timer, LPDIRECT3DDEVICE9 device)
	{
		timer->frequency->Issue(D3DISSUE_END);
		timer->disjoint->Issue(D3DISSUE_END);

		DWORD const deadline = GetTickCount() + kLongestWait;
		BOOL jumped = TRUE;
		UINT64 ticks = 0, at[3] = { 0, 0, 0 };
		bool const answered = Wait(timer->marks[0], &at[0], deadline) && Wait(timer->marks[1], &at[1], deadline) && Wait(timer->marks[2], &at[2], deadline) &&
			Wait(timer->frequency, &ticks, deadline) && Wait(timer->disjoint, &jumped, deadline);

		LetGoOfTimer(timer);

		if (answered && !jumped && ticks > 0 && at[1] >= at[0] && at[2] >= at[1])
		{
			globeMsSum += (double)(at[1] - at[0]) * 1000.0 / (double)ticks;
			ballsMsSum += (double)(at[2] - at[1]) * 1000.0 / (double)ticks;
			timedCount++;
		}

		DWORD const now = GetTickCount();

		if (timedCount > 0 && (lastSaid == 0 || now - lastSaid >= kSaidEvery))
		{
			D3DVIEWPORT9 viewport = {};

			device->GetViewport(&viewport);

			char said[200];

			_snprintf(said, sizeof(said) - 1, "the level editor's Sky Map on the card: the star globe %.2f ms, the balls %.2f ms, in a view %lu by %lu (the average of %d drawings timed)",
				globeMsSum / timedCount, ballsMsSum / timedCount, (unsigned long)viewport.Width, (unsigned long)viewport.Height, timedCount);
			said[sizeof(said) - 1] = 0;
			LogString(said);
			lastSaid = now;
			globeMsSum = ballsMsSum = 0.0;
			timedCount = 0;
		}
	}

	// One ball's numbers in the camera's view, for drawing farthest first
	struct BallInView
	{
		double middle[3];
		double distance;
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
				if (part == 0 || kKinds[one.ball->look].glows)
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
		double const radius = (double)ball.radius;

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
		device->SetPixelShaderConstantF(11, ball.extra, 1);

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
		}
	}
}

void R_SetEditorStarGlobe(bool on, unsigned int seed)
{
	globeOn = on;
	globeSeed = seed;
}

bool R_EditorSkyMapDrawable()
{
	return ShadersMade();
}

void EditorSkyMap_Draw(int linesSlot)
{
	if (linesSlot != 0 || (!globeOn && balls.empty()) || !d3d.lpD3DDevice || !ShadersMade())
	{
		return;
	}

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DStateBlock9 *asItWas = 0;

	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)) || !asItWas)
	{
		return;
	}

	CardTimer timer;
	bool const timing = StartTimer(device, &timer);

	if (globeOn)
	{
		DrawTheGlobe(device);
	}

	if (timing)
	{
		timer.marks[1]->Issue(D3DISSUE_END);
	}

	if (!balls.empty())
	{
		DrawTheBalls(device);
	}

	if (timing)
	{
		timer.marks[2]->Issue(D3DISSUE_END);
		EndTimer(&timer, device);
	}

	asItWas->Apply();
	asItWas->Release();
}

void EditorSkyMap_LetGo()
{
	if (kindsPicture)
	{
		kindsPicture->Release();
		kindsPicture = 0;
	}

	if (holeGasPicture)
	{
		holeGasPicture->Release();
		holeGasPicture = 0;
	}

	holeGasTried = false;

	ballEffect = kNullEffectID;
	globeEffect = kNullEffectID;
	shadersTried = false;
	activeEffect = kNullEffectID;

	for (int look = 0; look < kEditorBallLooks; look++)
	{
		kindEffect[look] = kNullEffectID;
		kindTried[look] = false;
	}
}
