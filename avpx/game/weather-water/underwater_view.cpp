// underwater_view.cpp: UNDER THE WATER, the look drawn over the finished frame when the eye is in AvPx's water or a wave crosses it.
// Written 2026-12-05 for the AvP port. See underwater_view.h for what it does and why; shaders/underwater.psh for the look itself.
//
// A test build's look, asked for on 2026-12-05 ("Gun needs to show underwater, hud doesn't"): on by default, the console's UNDERWATER switches it.
// Only AvPx's own water surfaces count (DEBT: the 1999 water patches, D3D_DrawWaterPatch, have none of this).

#include "underwater_view.h"

#include <stdio.h>
#include <string.h>
#include <string>

#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "dynblock.h"
#include "dynamics.h"
#include "bh_types.h"   // with the four above, what los.h needs first, as los.cpp includes them
#include "los.h"
#include "particle.h"
#include "avpx_data.h"
#ifdef USE_D3D9
#include "d3_func.h"
#include "device_reset_hooks.h"
#else
#include "render_common.h"   // d3d.matProjection: the record every renderer keeps
#include "renderStates.h"
#endif
#include "render_gl_underwater.h"   // UnderwaterGL: OpenGL's last step (render_gl_underwater.cpp); the constants are shared
#include "vision.h"
#include "vdb.h"
#include "renderer.h"
#include "render_seam.h"
#include "view_switches.h"
#include "logstring.h"
#include "pheromone.h"      // playerPherModule: the room the player is in, none while a level is still being set up
#include "frame_timing.h"   // FrameTiming_FrameNumber: the frame's number as the log gives it
#include "TextureManager.h"   // Tex_GetTexture: the water's own picture, for its average colour
#include "water_tall.h"             // AvPxTall_FirstRow: where a sheet's rows start in the card's tall pictures
#include "avpx_weather_buildup.h"   // AvPxCardWater_On, AvPxBuildUpModules: the card's water and the map it lies on (THE CARD'S WATER, below)
#include "water_under_cover.h"      // AvPxPlaceAsk: the eye's own ask of the sheet of a place
#include "snow_card_draw.h"         // AvPxSnowCard_Read, AvPxSnowCard_Cells: the card's depth and cells pictures, which the look reads the pool's level from
#include "card_material.h"          // AvPxCardView_Mode: the card's test views (the flow, the speed), which the look stays out of
#include "snow_tint.h"              // AvPxSnowAlphaTest_On: the colour test view, which the look stays out of
#include "flood_snow_view.h"        // FloodSnow::kLiftOffFloor and Grid().cell: how far the ground's corners stand over their floor, and the mesh's grid (the line is the drawn surface)

extern float ViewMatrix[12];       // the camera's view of the level for this frame (kshape.cpp)
extern int NormalFrameTime;        // this frame's length, in 65536ths of a second
extern void NewOnScreenMessage(char *messagePtr);   // hud.cpp
MODULE *ModuleFromPosition(VECTORCH *position, MODULE *startingModule);   // pvisible.cpp: the module a point is in, or none

namespace
{
	// ---- How it looks. Numbers for the first look, to be tuned by eye

	double const kEaseSeconds = 0.06;          // how long each sample's depth takes to follow the water's (UnderwaterSums::Eased)
	float const kSoftEdgePixels = 2.5f;        // how soft the water's line is
	float const kLinePixels = 5.0f;            // how wide the bright line on it is
	float const kLineBrightness = 0.30f;       // and how bright, when it is drawn (UNDERWATERLINE)
	float const kWobbleSize = 0.003f;          // how far the wobble moves the picture, as a share of the screen
	float const kWobbleWaves = 2.5f;           // how many wobbles across the screen
	float const kWobbleTurnsASecond = 0.4f;    // how fast they move
	float const kSeeFarAtStart = 6000.0f;      // how far one sees in the water, in the game's units (millimetres), until asked: 6 metres
	float const kSeeFarLeast = 500.0f;         // the range UNDERWATERTONE DISTANCE takes: half a metre
	float const kSeeFarMost = 100000.0f;       // to 100 metres
	float const kEvenDistance = 3000.0f;       // with no depth picture (Gouraud), the whole view is taken as this far away: an even pull
	float const kToneEaseSeconds = 0.5f;       // how long the place's tone takes to follow what is behind the water, so moving doesn't flicker it
	UINT const kToneSmallest = 24;             // the frame's copy is halved until neither side is longer than this: the place's tone, blurred
	float const kPlaceMurk = 0.8f;             // the place's own tone, darkened this much, is what far things fade into
	float const kFixedMurk = 0.35f;            // a fixed colour (the tint alone, or a vision mode's) darkened this much, as at first
	float const kPictureLight = 2.0f;          // the water's picture as lit: its average times the place's brightness times this
	float const kGunDistance = 400.0f;         // how far away the gun is taken to be, for its murk
	float const kQuadDepth = 0.99999f;         // the screen picture's depth: just in front of a cleared depth buffer (see the two draws below)
	int const kMostLogLines = 200;             // the in-and-out lines a level may write to the log
	int const kColumns = 16;                   // the strips the screen is drawn in, so the line can take a wave's shape
	int const kSamples = 2 * (kColumns + 1);   // the places on the slice asked about: kColumns + 1 along its top, as many along its bottom
	int const kMostHalvings = 16;              // enough halvings for any screen down to kToneSmallest
	float const kCardReach = 150.0f;           // THE CARD'S WATER: a cell's pool counts whole while a place on the slice lies up to this far under that cell's ground, and not at
	                                           // all from twice that, 300 mm, in the game's units (ours: an eye is never further under a floor it stands over; an eye close
	                                           // under a deck that holds a pool is. snowPools.fxh ReadCardWaterTopWithin says what the reach parts). On a sloping floor the
	                                           // cell downhill, whose ground is lower, still says the level

	// the strips and the places asked about are the same number for every renderer (render_gl_underwater.h)
	static_assert(kColumns == UnderwaterGL::kColumns && kSamples == UnderwaterGL::kSamples, "OpenGL's look must have the same strips");

	// ---- Its state

	bool on = true;                            // the console's UNDERWATER
	bool lineOn = false;                       // the console's UNDERWATERLINE: the bright line on the water's edge, for test runs

	// THE TONE, the console's UNDERWATERTONE (added 2026-12-05 for the AvP port): the water's colour is what of these is on, added up. Lights always
	// count: the two pictures are taken as they are lit where the eye is. Each water's own count instead, but for what the console has said (ToneFor)
	bool toneFromPicture = true;               // TEXTURE: the water's own picture's average colour
	bool toneFromBehind = true;                // BEHIND: what is behind the water, the frame itself blurred
	bool toneTintOn = true;                    // TINT: a colour added on top; on its own, the water's colour
	int toneTint[3] = { 120, 170, 255 };       // its red, green and blue, 0 to 255
	int toneTintPercent = 15;                  // how much of it is added to the other two, 0 to 100
	float seeFar = kSeeFarAtStart;             // DISTANCE: how far one sees in the water, in the game's units
	// what of those the console has said since the level started (each counts over the water's own until it starts again: Underwater_LevelStarts)
	bool saidPicture = false, saidBehind = false, saidTintOn = false, saidTint = false, saidDistance = false;
	bool toldOnOff = false;                    // the log has read the switch back

	// The tone in use for the water s (its place in AvPxWaterSurfaces; -1, none: the console's alone). The water's own, from its AVPXWATR record (layout 6,
	// avpx_data.h; the defaults above for a record before it), each held real as the level was read (AvPxRules::WaterRecordWhy, Tao 3), but for
	// what the console has said since the level started. Added 2026-12-05 for the AvP port
	struct Tone
	{
		bool picture, behind, tintOn;
		int tint[3];
		int tintPercent;
		float seeFar;
	};

	Tone ToneFor(int s)
	{
		Tone t = { toneFromPicture, toneFromBehind, toneTintOn, { toneTint[0], toneTint[1], toneTint[2] }, toneTintPercent, seeFar };

		if (s < 0 || s >= AvPxWaterSurfaceCount || s >= kAvPxWaterMostSurfaces)
		{
			return t;
		}

		AvPxWaterSurface const &water = AvPxWaterSurfaces[s];

		t.picture = saidPicture ? t.picture : water.colourFromPicture;
		t.behind = saidBehind ? t.behind : water.colourFromBehind;
		t.tintOn = saidTintOn ? t.tintOn : water.colourFromTint;

		if (!saidTint)
		{
			t.tint[0] = water.tintRed;
			t.tint[1] = water.tintGreen;
			t.tint[2] = water.tintBlue;
			t.tintPercent = water.tintAmount;
		}

		t.seeFar = saidDistance ? t.seeFar : (float)water.viewDistance;
		return t;
	}
#ifdef USE_D3D9
	effectID_t effect = kNullEffectID;         // the plain look (underwater.vsh/.psh, shader model 2): the water's colour fixed
	effectID_t toneLook = kNullEffectID;       // the look with the water's colour from the place (underwaterTone.vsh/.psh, model 3)
	bool effectLoaded = false;
#endif
	bool toldWhichLook = false;
	bool toldNoEffect = false, toldNoCopy = false, toldNoNumbers = false;
	bool endedInARoom = false;                 // the last frame drawn ended with the player in a room (playerPherModule)

#ifdef USE_D3D9   // Direct3D 9's own: OpenGL's pictures are render_gl_underwater.cpp's
	// The frame's copy: a picture on the card alone, so a device reset loses it (it is let go through device_reset_hooks.h and made again)
	IDirect3DTexture9 *copy = 0;
	UINT copyWidth = 0, copyHeight = 0;
	D3DFORMAT copyFormat = D3DFMT_UNKNOWN;
	bool hookAdded = false;
	int resetHolder = 0;                       // what the hook is held by: only its address is used

	// The place's tone: the frame's copy halved again and again, each a box average of 2 by 2 of the last, and the smallest eased over time into
	// toneEased. Made with the copy, let go with it
	IDirect3DTexture9 *halves[kMostHalvings] = {};
	int halvings = 0;
	IDirect3DTexture9 *toneEased = 0;
	D3DTEXTUREFILTERTYPE halvingFilter = D3DTEXF_POINT;
	bool toneFresh = true;                     // toneEased is to be filled in full: a new size, a reset, or the look starting again
	effectID_t easeEffect = kNullEffectID;     // the ease's draw (shaders/underwaterEase.psh)
	bool toldNoTone = false;
#endif

	// The water's own picture's average colour, worked out once for each picture
	bool pictureKnown = false;
	texID_t pictureOf = 0;
	float pictureAverage[3] = { 0.5f, 0.5f, 0.5f };
	bool toldNoPicture = false;

	// Each sample's depth as shown (eased; set in full at a level's first frame), and whether the last frame showed any water
	float shown[kSamples] = {};
	bool shownValid = false;
	int shownSurface = -1;
	bool wasIn = false;
	int logLines = 0;
	bool wasFromCard = false;                  // the last frame's look was the card's water's
	bool toldCard = false, toldCardNeedsTone = false;

#ifdef USE_D3D9
	void LetGoOfTheCopy(void *)
	{
		if (copy)
		{
			copy->Release();
			copy = 0;
		}

		for (int i = 0; i < halvings; i++)
		{
			if (halves[i])
			{
				halves[i]->Release();
				halves[i] = 0;
			}
		}

		halvings = 0;

		if (toneEased)
		{
			toneEased->Release();
			toneEased = 0;
		}

		toneFresh = true;
		copyWidth = copyHeight = 0;
		copyFormat = D3DFMT_UNKNOWN;
	}

	// The halves and the eased tone for a copy of width by height, in its format. Without them the place's tone is left out (the water takes
	// the tint's colour alone) and the log says so once
	void MakeTheTonePictures(IDirect3DDevice9 *device, UINT width, UINT height, D3DFORMAT format)
	{
		D3DCAPS9 caps;
		halvingFilter = SUCCEEDED(device->GetDeviceCaps(&caps)) && (caps.StretchRectFilterCaps & D3DPTFILTERCAPS_MINFLINEAR) ? D3DTEXF_LINEAR : D3DTEXF_POINT;

		UINT w = width, h = height;
		bool made = true;

		while (made && halvings < kMostHalvings && (w > kToneSmallest || h > kToneSmallest))
		{
			w = w > 1 ? (w + 1) / 2 : 1;
			h = h > 1 ? (h + 1) / 2 : 1;
			made = SUCCEEDED(device->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &halves[halvings], NULL)) && halves[halvings];

			if (made)
			{
				halvings++;
			}
			else
			{
				halves[halvings] = 0;
			}
		}

		made = made && halvings > 0 && SUCCEEDED(device->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &toneEased, NULL)) && toneEased;

		if (!made)
		{
			if (toneEased)
			{
				toneEased->Release();
				toneEased = 0;
			}

			if (!toldNoTone)
			{
				LogString("AvPx under the water: the card couldn't make the place's tone pictures, so the water takes the tint's colour alone (said once)");
				toldNoTone = true;
			}
		}

		toneFresh = true;
	}

	// The water's own picture's average colour, from its smallest level, read as Direct3D reads it (OpenGL's reader is render_gl_underwater.cpp). Tao 3: the sizes are the
	// card's own, and every row read lies inside what the lock gives. False when it can't be read (not a 32-bit picture the processor can read), and rgb is left as it was
	bool ReadPictureAverage(texID_t picture, float rgb[3])
	{
		IDirect3DTexture9 *const texture = Tex_GetTexture(picture);
		DWORD const levels = texture ? texture->GetLevelCount() : 0;
		D3DSURFACE_DESC desc;
		D3DLOCKED_RECT locked;
		bool read = levels > 0 && SUCCEEDED(texture->GetLevelDesc(levels - 1, &desc)) && (desc.Format == D3DFMT_A8R8G8B8 || desc.Format == D3DFMT_X8R8G8B8) &&
		            desc.Width > 0 && desc.Height > 0 && desc.Width <= 4096 && desc.Height <= 4096 && desc.Pool != D3DPOOL_DEFAULT &&
		            SUCCEEDED(texture->LockRect(levels - 1, &locked, NULL, D3DLOCK_READONLY));

		if (read)
		{
			if (locked.pBits && locked.Pitch >= (INT)(desc.Width * 4))
			{
				// at most 256 by 256 pixels read, evenly spread, for a picture with no small levels
				UINT const stepX = desc.Width > 256 ? desc.Width / 256 : 1;
				UINT const stepY = desc.Height > 256 ? desc.Height / 256 : 1;
				double sum[3] = { 0.0, 0.0, 0.0 };
				double pixels = 0.0;

				for (UINT y = 0; y < desc.Height; y += stepY)
				{
					unsigned char const *const row = (unsigned char const *)locked.pBits + (size_t)y * (size_t)locked.Pitch;

					for (UINT x = 0; x < desc.Width; x += stepX)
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
			}
			else
			{
				read = false;
			}

			texture->UnlockRect(levels - 1);
		}

		return read;
	}
#endif

	// The water's own picture's average colour, worked out once for each picture (the card's reading is above, or render_gl_underwater.cpp's). Mid grey when it can't be read, and
	// the log says so once
	void PictureAverageOf(texID_t picture)
	{
		if (pictureKnown && picture == pictureOf)
		{
			return;
		}

		pictureKnown = true;
		pictureOf = picture;
		pictureAverage[0] = pictureAverage[1] = pictureAverage[2] = 0.5f;

#ifdef USE_D3D9
		bool const read = ReadPictureAverage(picture, pictureAverage);
#else
		bool const read = UnderwaterGL::PictureAverage(picture, pictureAverage);
#endif

		if (!read && !toldNoPicture)
		{
			LogString("AvPx under the water: the water's own picture can't be read for its colour, so mid grey stands in for it (said once)");
			toldNoPicture = true;
		}
	}

	void Say(char const *words)
	{
		static char message[120];
		_snprintf(message, sizeof(message) - 1, "%s", words);
		message[sizeof(message) - 1] = 0;

		if (AvP.MainLoopRunning)
		{
			NewOnScreenMessage(message);
		}

		LogString(message);
	}

	// The camera's view turned back: from the eye's space (x across, y down, z ahead) to the world. False when the view can't be turned back
	bool ViewToWorld(double const view[3], double world[3])
	{
		double const a = ViewMatrix[0], b = ViewMatrix[1], c = ViewMatrix[2];
		double const d = ViewMatrix[4], e = ViewMatrix[5], f = ViewMatrix[6];
		double const g = ViewMatrix[8], h = ViewMatrix[9], i = ViewMatrix[10];
		double const det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);

		if (!(fabs(det) > 1.0e-9))
		{
			return false;
		}

		double const px = view[0] - ViewMatrix[3], py = view[1] - ViewMatrix[7], pz = view[2] - ViewMatrix[11];

		world[0] = ((e * i - f * h) * px - (b * i - c * h) * py + (b * f - c * e) * pz) / det;
		world[1] = (-(d * i - f * g) * px + (a * i - c * g) * py - (a * f - c * d) * pz) / det;
		world[2] = ((d * h - e * g) * px - (a * h - b * g) * py + (a * e - b * d) * pz) / det;
		return true;
	}

	// Whether a wall, floor or ceiling of the level lies between the eye and the water straight above or below it (a corridor under a pool is
	// not in the pool). Only the level's own polygons count: a character in the way doesn't make the eye dry (DEBT: one hides a wall behind it)
	bool LevelBetween(double const eye[3], double depth)
	{
		double const length = fabs(depth);

		if (length < 1.0 || length > 1.0e7)
		{
			return false;
		}

		VECTORCH from;
		VECTORCH way;

		from.vx = (int)eye[0];
		from.vy = (int)eye[1];
		from.vz = (int)eye[2];
		way.vx = 0;
		way.vy = depth > 0.0 ? -ONE_FIXED : ONE_FIXED;   // under the water: up (the game's y is down) to its surface; above it: down
		way.vz = 0;

		FindPolygonInLineOfSight(&way, &from, 0, Player);

		return LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObMyModule && (double)LOS_Lambda < length;
	}

#ifdef USE_D3D9
	void SetStage(IDirect3DDevice9 *device, DWORD stage, IDirect3DTexture9 *picture, D3DTEXTUREFILTERTYPE filter)
	{
		device->SetTexture(stage, picture);
		device->SetSamplerState(stage, D3DSAMP_MINFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MAGFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	// The frame's copy, made (or made again at a new size) when needed. False, and the log says so once, when the card can't make or fill it
	bool CopyTheFrame(IDirect3DDevice9 *device, D3DSURFACE_DESC *size)
	{
		IDirect3DSurface9 *screen = 0;

		if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)) || !screen)
		{
			return false;
		}

		bool done = SUCCEEDED(screen->GetDesc(size)) && size->Width > 0 && size->Height > 0;

		if (done && (!copy || copyWidth != size->Width || copyHeight != size->Height || copyFormat != size->Format))
		{
			LetGoOfTheCopy(0);

			// The copy is a picture the card can draw into, in the screen's own format, so the card copies the screen into it as it is (and
			// smooths an anti-aliased screen down on the way). First asked whether the card can make one
			IDirect3D9 *direct3D = 0;
			D3DDEVICE_CREATION_PARAMETERS made;
			D3DDISPLAYMODE mode;
			bool can = SUCCEEDED(device->GetDirect3D(&direct3D)) && direct3D && SUCCEEDED(device->GetCreationParameters(&made)) &&
			           SUCCEEDED(device->GetDisplayMode(0, &mode)) &&
			           SUCCEEDED(direct3D->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, size->Format));

			if (direct3D)
			{
				direct3D->Release();
			}

			done = can && SUCCEEDED(device->CreateTexture(size->Width, size->Height, 1, D3DUSAGE_RENDERTARGET, size->Format, D3DPOOL_DEFAULT, &copy, NULL)) && copy;

			if (done)
			{
				copyWidth = size->Width;
				copyHeight = size->Height;
				copyFormat = size->Format;
				MakeTheTonePictures(device, size->Width, size->Height, size->Format);

				if (!hookAdded)
				{
					hookAdded = DeviceReset_Add(&resetHolder, LetGoOfTheCopy);
				}

				// with no hook a reset would find the copy still held and be refused (device_reset_hooks.h), so none is kept
				if (!hookAdded)
				{
					LetGoOfTheCopy(0);
					done = false;
				}
			}
			else
			{
				LetGoOfTheCopy(0);
			}
		}

		IDirect3DSurface9 *into = 0;

		done = done && copy && SUCCEEDED(copy->GetSurfaceLevel(0, &into)) && into && SUCCEEDED(device->StretchRect(screen, NULL, into, NULL, D3DTEXF_NONE));

		if (into)
		{
			into->Release();
		}

		screen->Release();

		if (!done && !toldNoCopy)
		{
			LogString("AvPx under the water: the card couldn't copy the frame, so the look under the water isn't drawn (said once)");
			toldNoCopy = true;
		}

		return done;
	}

#endif

	void LogInOrOut(bool in, int surface, double const under[4], double eyeDepth, char const *eyeModuleName)
	{
		if (logLines >= kMostLogLines)
		{
			return;
		}

		char line[220];

		if (++logLines == kMostLogLines)
		{
			_snprintf(line, sizeof(line) - 1, "AvPx under the water: %d lines written, no more this level", kMostLogLines);
		}
		else
		{
			_snprintf(line, sizeof(line) - 1, "AvPx under the water: %s, surface %d, the eye %.0f below its water, in module %.24s; corners %.0f %.0f %.0f %.0f "
			          "(top left, top right, bottom left, bottom right)", in ? "IN" : "OUT", surface, eyeDepth, eyeModuleName, under[0], under[1], under[2],
			          under[3]);
		}

		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

#ifdef USE_D3D9
	// The copy halved down to the smallest (each StretchRect a box average of 2 by 2 where the card smooths), then the smallest eased into
	// toneEased: drawn over it at this frame's share of kToneEaseSeconds, or copied in full when it is fresh. False when any step fails
	bool MakeThePlaceTone(IDirect3DDevice9 *device, double seconds)
	{
		if (halvings <= 0 || !toneEased || !copy)
		{
			return false;
		}

		IDirect3DTexture9 *from = copy;
		bool done = true;

		for (int i = 0; i < halvings && done; i++)
		{
			IDirect3DSurface9 *a = 0, *b = 0;

			done = SUCCEEDED(from->GetSurfaceLevel(0, &a)) && a && SUCCEEDED(halves[i]->GetSurfaceLevel(0, &b)) && b &&
			       SUCCEEDED(device->StretchRect(a, NULL, b, NULL, halvingFilter));

			if (a)
			{
				a->Release();
			}

			if (b)
			{
				b->Release();
			}

			from = halves[i];
		}

		IDirect3DTexture9 *const smallest = halves[halvings - 1];
		IDirect3DSurface9 *into = 0;

		done = done && SUCCEEDED(toneEased->GetSurfaceLevel(0, &into)) && into;

		if (done && toneFresh)
		{
			IDirect3DSurface9 *last = 0;

			done = SUCCEEDED(smallest->GetSurfaceLevel(0, &last)) && last && SUCCEEDED(device->StretchRect(last, NULL, into, NULL, D3DTEXF_POINT));
			toneFresh = !done;

			if (last)
			{
				last->Release();
			}
		}
		else if (done)
		{
			// drawn into toneEased with the blend at this frame's share; the drawing target, the view and the states changed are put back after
			IDirect3DSurface9 *wasTarget = 0;
			D3DVIEWPORT9 wasView;
			DWORD wasZ = TRUE, wasBlend = FALSE, wasFrom = D3DBLEND_ONE, wasTo = D3DBLEND_ZERO;
			D3DSURFACE_DESC easedSize;   // (not "small": the Windows headers make that word a type)

			done = easeEffect != kNullEffectID && SUCCEEDED(device->GetRenderTarget(0, &wasTarget)) && wasTarget && SUCCEEDED(device->GetViewport(&wasView)) &&
			       SUCCEEDED(device->GetRenderState(D3DRS_ZENABLE, &wasZ)) && SUCCEEDED(device->GetRenderState(D3DRS_ALPHABLENDENABLE, &wasBlend)) &&
			       SUCCEEDED(device->GetRenderState(D3DRS_SRCBLEND, &wasFrom)) && SUCCEEDED(device->GetRenderState(D3DRS_DESTBLEND, &wasTo)) &&
			       SUCCEEDED(into->GetDesc(&easedSize)) && SUCCEEDED(device->SetRenderTarget(0, into));

			if (done)
			{
				double const share = seconds / kToneEaseSeconds;
				float const take[4] = { (float)(share < 0.0 ? 0.0 : (share > 1.0 ? 1.0 : share)), 0.0f, 0.0f, 0.0f };
				float const halfPixel[4] = { -1.0f / (float)easedSize.Width, 1.0f / (float)easedSize.Height, 0.0f, 0.0f };
				ORTHOVERTEX const quad[4] =
				{
					{ -1.0f,  1.0f, kQuadDepth, 0xFFFFFFFF, 0.0f, 0.0f },
					{  1.0f,  1.0f, kQuadDepth, 0xFFFFFFFF, 1.0f, 0.0f },
					{ -1.0f, -1.0f, kQuadDepth, 0xFFFFFFFF, 0.0f, 1.0f },
					{  1.0f, -1.0f, kQuadDepth, 0xFFFFFFFF, 1.0f, 1.0f }
				};

				device->SetRenderState(D3DRS_ZENABLE, FALSE);
				device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				d3d.orthoDecl->Set();
				d3d.effectSystem->SetActive(easeEffect);
				device->SetVertexShaderConstantF(0, halfPixel, 1);
				device->SetPixelShaderConstantF(0, take, 1);
				SetStage(device, 3, smallest, D3DTEXF_POINT);
				device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(ORTHOVERTEX));

				device->SetRenderTarget(0, wasTarget);
				device->SetViewport(&wasView);
				device->SetRenderState(D3DRS_ZENABLE, wasZ);
				device->SetRenderState(D3DRS_ALPHABLENDENABLE, wasBlend);
				device->SetRenderState(D3DRS_SRCBLEND, wasFrom);
				device->SetRenderState(D3DRS_DESTBLEND, wasTo);
			}

			if (wasTarget)
			{
				wasTarget->Release();
			}
		}

		if (into)
		{
			into->Release();
		}

		return done;
	}

	// THE CARD'S WATER (added 2026-12-23 for the AvP port). The water the
	// card builds up is known only to the card and is never read back, so the game can't work out the 34 depths it works out for the old waters. The look's own
	// shader finds the line for it (underwaterTone.psh THE CARD'S WATER): it is handed the card's depth and cells pictures, where the map lies, and the nearest
	// slice's four corners in the world. Here: those two pictures and the map's numbers, when all are there and fit. The numbers are the ones the ground's draw
	// sends (flood_snow_draw.cpp mapPlace, mapSize: the map's low corner, one over its size, its cells), so a place is read in the texel the ground reads.
	// THE TALL PICTURE (water_tall.h): the card's depth and cells pictures hold EVERY sheet, one under the other, so the same two pictures serve whichever sheet; rows says
	// where the sheet is in them (underwaterTone.psh and rain.vsh CardRows, snowPools.fxh CardUvOf): the map's cells along z, the sheet's first row, one over the tall
	// picture's rows, and its rows. sheet: the sheet whose water is round the eye (0 the ground under the sky's; a later one the water under a deck or a roof, on whichever
	// floor the eye is over: water_under_cover.h), when the card has that sheet this frame; else the first sheet's, as before
	bool CardWaterPictures(IDirect3DTexture9 **depth, IDirect3DTexture9 **cells, float mapPlace[4], float mapSize[4], float rows[4], int sheet)
	{
		if (AvPxBuildUpModules.size() != 1)
		{
			return false;   // the card steps one map only
		}

		if (!AvPxFloodSnow_CanDraw())
		{
			return false;   // the card's water is not drawn (a card refused its shaders, or a shader file is missing): no look over water nobody sees
		}

		AvPxBuildUpModule const &map = AvPxBuildUpModules[0];
		int const tallRows = AvPxSnowCard_TallRows();
		int const ready = AvPxSnowCard_SheetsReady();
		int const firstRow = (sheet >= 1 && sheet < ready) ? AvPxTall_FirstRow(map.cellsZ, ready, sheet) : 0;   // (water_tall.h; -1 for a sheet that is none: then the first sheet's)
		IDirect3DTexture9 *const read = AvPxSnowCard_Read();     // none until the card's first step of the level, and after a lost device until its next
		IDirect3DTexture9 *const sent = AvPxSnowCard_Cells();
		D3DSURFACE_DESC readSize = {}, sentSize = {};

		if (!read || !sent || tallRows < 1 || map.cellsX < 1 || map.cellsZ < 1 || map.cellSize < 1 || FAILED(read->GetLevelDesc(0, &readSize)) || FAILED(sent->GetLevelDesc(0, &sentSize)) ||
		    readSize.Width != (UINT)map.cellsX || readSize.Height != (UINT)tallRows || sentSize.Width != (UINT)map.cellsX || sentSize.Height != (UINT)tallRows)
		{
			return false;   // a picture missing, or not the tall picture's size: a place would be read in another cell's texel
		}

		mapPlace[0] = (float)map.originX;
		mapPlace[1] = (float)map.originZ;
		mapPlace[2] = 1.0f / ((float)map.cellsX * (float)map.cellSize);
		mapPlace[3] = 1.0f / ((float)map.cellsZ * (float)map.cellSize);
		mapSize[0] = (float)map.cellsX;
		mapSize[1] = (float)map.cellsZ;
		mapSize[2] = 1.0f / (float)map.cellsX;
		mapSize[3] = 1.0f / (float)map.cellsZ;
		rows[0] = (float)map.cellsZ;
		rows[1] = firstRow > 0 ? (float)firstRow : 0.0f;
		rows[2] = 1.0f / (float)tallRows;
		rows[3] = (float)tallRows;
		*depth = read;
		*cells = sent;
		return true;
	}

	// The screen in kColumns strips side by side, at kQuadDepth: each is given its own four depths (c0: its top left and right, bottom left and
	// right, from shown) and where it lies across the screen (c4), so underwater.psh spreads its four over the strip alone. Across and down are
	// each corner's place on the frame's copy. Neighbours share their edge's numbers exactly, so no pixel is left between them or drawn twice
	void DrawStrips(IDirect3DDevice9 *device)
	{
		for (int i = 0; i < kColumns; i++)
		{
			float const left = (float)i / (float)kColumns;
			float const right = (float)(i + 1) / (float)kColumns;
			float const four[4] = { shown[i], shown[i + 1], shown[kColumns + 1 + i], shown[kColumns + 2 + i] };
			float const strip[4] = { left, (float)kColumns, 0.0f, 0.0f };
			ORTHOVERTEX const quad[4] =
			{
				{ -1.0f + 2.0f * left,   1.0f, kQuadDepth, 0xFFFFFFFF, left,  0.0f },
				{ -1.0f + 2.0f * right,  1.0f, kQuadDepth, 0xFFFFFFFF, right, 0.0f },
				{ -1.0f + 2.0f * left,  -1.0f, kQuadDepth, 0xFFFFFFFF, left,  1.0f },
				{ -1.0f + 2.0f * right, -1.0f, kQuadDepth, 0xFFFFFFFF, right, 1.0f }
			};

			device->SetPixelShaderConstantF(0, four, 1);
			device->SetPixelShaderConstantF(4, strip, 1);
			device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(ORTHOVERTEX));
		}
	}
#endif
}

#ifdef USE_D3D9
void Underwater_LoadEffect()
{
	effect = kNullEffectID;
	toneLook = kNullEffectID;
	easeEffect = kNullEffectID;
	effectLoaded = false;

	if (d3d.effectSystem && d3d.orthoDecl)
	{
		effect = d3d.effectSystem->Add("underwater", "underwater.vsh", "underwater.psh", d3d.orthoDecl);
		// the look with the water's colour from the place, where the card has shader model 3 (a card without it can't load it: the plain look
		// then), and the ease its place's tone is made with
		toneLook = d3d.effectSystem->Add("underwaterTone", "underwaterTone.vsh", "underwaterTone.psh", d3d.orthoDecl);
		easeEffect = d3d.effectSystem->Add("underwaterEase", "underwater.vsh", "underwaterEase.psh", d3d.orthoDecl);
		effectLoaded = true;
	}
}
#else
// OpenGL makes the look's two programs the first time it draws it (render_gl_underwater.cpp): none to make here
void Underwater_LoadEffect()
{
}
#endif

void Underwater_Draw(IDirect3DTexture9 *depthPicture, bool gunDrawn)
{
#ifdef USE_D3D9
	IDirect3DDevice9 *const device = d3d.lpD3DDevice;
	bool const cardIsUp = device != 0;
#else
	bool const cardIsUp = UnderwaterGL::Ready();   // a window to draw on; the program with none gets nothing drawn and nothing asked of the level either
#endif

	if (!toldOnOff)
	{
		LogString(on ? "AvPx under the water: on (the console's UNDERWATER switches it)" : "AvPx under the water: off (the console's UNDERWATER switches it)");
		toldOnOff = true;
	}

	if (!on || !cardIsUp)
	{
		shownValid = false;
		return;
	}

	// THE CARD'S WATER counts as a water to look under while its level is there: the card's material is water, and the level's weathered modules are still listed.
	// That list is forgotten when the level goes (projload.cpp AvPxData_ForgetLevel), with the old waters' count; the material is only set again at the next level's
	// start, and the next level's loading screen draws frames in between, with the last level's pictures still on the card
	bool const cardWater = AvPxCardWater_On() && AvPxRainModuleCount > 0;

	// No level being played (the menus), or a level with no AvPx water of either kind: nothing to look under, and nothing to say
	if (!Player || (AvPxWaterSurfaceCount <= 0 && !cardWater))
	{
		shownValid = false;
		return;
	}

	// Whether this frame began with the player in a room: the last frame drawn ended in one. A level's first frame with a room gets it only part
	// way through (the log's room for it, read as it starts, is still none), and is still being set up
	bool const beganInARoom = endedInARoom;
	endedInARoom = playerPherModule != nullptr;

	// ---- 1. The eye and the nearest slice of the view, in the world

	// The near plane's distance and size, from the projection the frame is drawn with (a Direct3D perspective: _33 is far / (far - near), _43 is
	// less near times that)
	double const nearDistance = d3d.matProjection._33 != 0.0f ? -(double)d3d.matProjection._43 / (double)d3d.matProjection._33 : 0.0;
	double const halfWide = d3d.matProjection._11 != 0.0f ? nearDistance / d3d.matProjection._11 : 0.0;
	double const halfTall = d3d.matProjection._22 != 0.0f ? nearDistance / d3d.matProjection._22 : 0.0;
	double const nowhere[3] = { 0.0, 0.0, 0.0 };
	double eye[3];

	if (!(nearDistance > 0.0 && nearDistance < 10000.0 && halfWide > 0.0 && halfTall > 0.0) || !ViewToWorld(nowhere, eye))
	{
		// Said once, from the level's first frame that began in a room (changed 2026-12-05 for the AvP port): before it, while the level is still
		// being set up, the view isn't set up either, and that is no news. Seven runs that day said it at frames 187 to 216, every one before the
		// first in a room; an eighth, waiting only for the room, at 216, the frame the room came in
		if (!toldNoNumbers && beganInARoom)
		{
			char line[200];
			_snprintf(line, sizeof(line) - 1, "AvPx under the water: frame %d's view can't be turned back into the world, so the look under the water isn't drawn (said once)",
				FrameTiming_FrameNumber());
			line[sizeof(line) - 1] = 0;
			LogString(line);
			toldNoNumbers = true;
		}

		return;
	}

	// The slice's samples: kColumns + 1 places along its top edge, left to right, then as many along its bottom edge. On the screen up is up; in
	// the eye's space y is down
	double sample[kSamples][3];

	for (int k = 0; k < kSamples; k++)
	{
		int const column = k % (kColumns + 1);
		double const view[3] = { (-1.0 + 2.0 * (double)column / (double)kColumns) * halfWide, (k <= kColumns ? -1.0 : 1.0) * halfTall, nearDistance };

		ViewToWorld(view, sample[k]);
	}

	// ---- 2. The water the eye is in, or nearest: of the surfaces over the eye's place that a wave could bring to the slice, the one the eye is
	// least deep in, as the card draws it this frame. Only a water whose own modules hold the eye's module counts (changed 2026-12-05 for the AvP
	// port): a water is where the map puts it, in the modules its record lists, the same ones the card draws it over (avpx_data.h). Under a water's
	// height in a room that isn't one of them the eye is dry, wherever it looks: Colony's start room, 16 m under the water in its lift shaft, was
	// under it whenever the line of sight up (LevelBetween) missed the ceiling, which it did looking level, as it searches only the blocks in play

	double const reachOfTheSlice = sqrt(halfWide * halfWide + halfTall * halfTall + nearDistance * nearDistance);
	int chosen = -1;
	double eyeDepth = 0.0;
	VECTORCH eyePoint;

	eyePoint.vx = (int)eye[0];
	eyePoint.vy = (int)eye[1];
	eyePoint.vz = (int)eye[2];

	// (asked only while the level's own waters are listed: between two levels the modules are gone, and with the card's water alone nothing reads the module)
	MODULE const *const eyeModule = AvPxWaterSurfaceCount > 0 ? ModuleFromPosition(&eyePoint, playerPherModule) : nullptr;   // the player's room first, where the eye nearly always is

	for (int s = 0; s < AvPxWaterSurfaceCount && s < kAvPxWaterMostSurfaces; s++)
	{
		AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
		double most = 0.0;
		double waterY = 0.0;
		bool itsModule = false;

		for (size_t m = 0; eyeModule && !itsModule && m < surface.modules.size(); m++)
		{
			itsModule = surface.modules[m] == eyeModule;
		}

		if (!itsModule || eye[0] < surface.xMin || eye[0] > surface.xMax || eye[2] < surface.zMin || eye[2] > surface.zMax || surface.square <= 0 ||
		    !AvPxWater_SeaMost(s, &most))
		{
			continue;
		}

		// the eye higher over the still water than any of its waves can rise, and the slice reach: no water the eye is in, nor one that can come
		// to it (the game's y is down, so the eye's height over the still water is the surface's y less the eye's)
		if ((double)surface.y - eye[1] > most + reachOfTheSlice || !AvPxWater_SeaYAt(s, eye[0], eye[2], &waterY))
		{
			continue;
		}

		double const depth = eye[1] - waterY;   // more than 0: the eye is under it; less: above it

		if (chosen < 0 || depth < eyeDepth)
		{
			chosen = s;
			eyeDepth = depth;
		}
	}

	// ---- 3. How far under that water each sample is (more than 0: under it), unless the level lies between the eye and it. A sample past the
	// surface's edge is asked about at the edge, where the card's last squares fold flat

	double under[kSamples];
	bool const inThisWater = chosen >= 0 && !LevelBetween(eye, eyeDepth);

	for (int k = 0; k < kSamples; k++)
	{
		under[k] = -1.0e6;   // dry, unless the water says otherwise
	}

	if (inThisWater)
	{
		AvPxWaterSurface const &surface = AvPxWaterSurfaces[chosen];

		for (int k = 0; k < kSamples; k++)
		{
			double const x = sample[k][0] < surface.xMin ? surface.xMin : (sample[k][0] > surface.xMax ? surface.xMax : sample[k][0]);
			double const z = sample[k][2] < surface.zMin ? surface.zMin : (sample[k][2] > surface.zMax ? surface.zMax : sample[k][2]);
			double waterY = 0.0;

			if (AvPxWater_SeaYAt(chosen, x, z, &waterY))
			{
				under[k] = sample[k][1] - waterY;
			}
		}
	}

	// ---- 4. Eased: each sample's shown depth follows over kEaseSeconds; a new water, or the first frame, starts where it is

	double const seconds = NormalFrameTime > 0 ? (double)NormalFrameTime / 65536.0 : 0.0;
	float const dry = -1000.0f;   // where a sample rests out of the water: far enough above the line that nothing shows

	if (!shownValid || chosen != shownSurface)
	{
		for (int k = 0; k < kSamples; k++)
		{
			shown[k] = inThisWater ? (float)under[k] : dry;
		}

		shownValid = true;
		shownSurface = chosen;
	}
	else
	{
		for (int k = 0; k < kSamples; k++)
		{
			float const now = inThisWater ? (float)(under[k] < dry ? dry : under[k]) : dry;
			shown[k] = UnderwaterSums::Eased(shown[k], now, seconds, kEaseSeconds);
		}
	}

	// ---- 5. Nothing to draw while every corner is clear of the line

#ifdef USE_D3D9
	D3DSURFACE_DESC size;
#endif
	int const screenHeight = ScreenDescriptorBlock.SDB_Height > 0 ? ScreenDescriptorBlock.SDB_Height : 480;
	double const unitsAPixel = 2.0 * halfTall / (double)screenHeight;   // how much of the slice one pixel of the screen's height is
	// a sample further above the line than four times the soft edge and the bright line shows nothing; the screen's inside lies between its samples
	float const clearOf = (float)(-(kSoftEdgePixels + kLinePixels) * 4.0 * unitsAPixel);
	bool any = false;

	for (int k = 0; k < kSamples; k++)
	{
		any = any || shown[k] > clearOf;
	}

	if (any != wasIn)
	{
#ifdef USE_D3D9
		toneFresh = toneFresh || any;   // the look starting again: the place's tone starts from where the eye is, not where it last was
#else
		if (any)
		{
			UnderwaterGL::LookStartsAgain();   // the same for OpenGL's eased tone
		}
#endif
		double const corners[4] = { under[0], under[kColumns], under[kColumns + 1], under[kSamples - 1] };

		LogInOrOut(any, chosen, corners, eyeDepth, eyeModule && eyeModule->name ? eyeModule->name : "none");   // the module the rule went by
		wasIn = any;
	}

	// THE CARD'S WATER: when no old water's line is on the screen, the look is the card's. Nothing says whether the eye is under it (it is never read back), so
	// the frame is copied and the look drawn every frame it is there, and the shader leaves every dry pixel as it was
#ifdef USE_D3D9
	IDirect3DTexture9 *cardDepth = nullptr, *cardCells = nullptr;
	float cardMapPlace[4] = {}, cardMapSize[4] = {}, cardRows[4] = {};
	// (not in the colour test view nor in the card's flow and speed views: those are measured, pixel by pixel, and a tint over them would change the counts)
	bool const measuredView = AvPxSnowAlphaTest_On() || (AvPxCardView_Mode() != kAvPxCardViewNormal && AvPxCardView_Mode() != kAvPxCardViewOnPicture);   // (the on-picture view is the real picture: the look stays)
	// THE SHEET THE EYE IS IN: an eye that lies under its
	// cell's first ground at all, where the cell has a ground under cover, is in the room under it, and the water round it is the second sheet's: an eye is never
	// under a ground it stands on. NO MARGIN: the ground's own unevenness (the body's 50 mm) is under the feet, never the eye; and never the reader's reach: a ceiling
	// here is one polygon thick, the roof's top and the room's ceiling in one plane, so with the reach (300 mm) an eye in the top of a room flooded to its ceiling was
	// handed the roof's back and read dry.
	// KNOWN, said: (1) the sheet is picked once a frame by the eye's cell, the level per pixel. For the frames the eye stands outside within the slice's reach
	// of a doorway, the pixels over the room's side read the outside level flat where the drawn surface is the join's ramp: off by at most the ramp's fall that
	// far in (tens of mm), on part of the screen. Picking per pixel would need both sheets' pictures here. (2) On two sheets a floor under cover that is on
	// neither (a third floor) asks the first sheet and reads dry; with a sheet a floor the eye's own floor answers.
	// The one rule (water_under_cover.h AvPxUnderCover_SheetOfAPlace) asked with the EYE'S OWN ask (AvPxPlaceAsk_OfAnEye: the body's with NO slack, so an eye under a floor's height at all
	// is under it, the height one per cell, as it says: an eye just under a ceiling that is one face with the roof is in the room's water, not the roof's; an eye under every floor in the lowest one's water, and a ceiling's
	// back passed over: an eye at the top of a room flooded to its ceiling is in the room's water, not the roof's back read dry; an
	// eye over a back's undrawn water is in the room's under it, which stands under the roof, so not under water). A sheet that is none (-1): the first sheet's (CardWaterPictures)
	int const eyeSheet = AvPxBuildUp_WaterSheetAt(eye[0], eye[1], eye[2], AvPxPlaceAsk_OfAnEye());

	// THE EYE'S SHEET, SAID WHEN IT CHANGES (a developer's line, for the runs that compare the look before and after a change to the sheet of a place): the sheet the
	// eye's cell gives (-1: none, read as the first sheet's), with the eye's place, the first kMostEyeSheetLines times it changes in a run
	{
		static int const kMostEyeSheetLines = 20;
		static int saidEyeSheet = -2, eyeSheetLines = 0;

		if (eyeSheet != saidEyeSheet && eyeSheetLines < kMostEyeSheetLines)
		{
			char line[200];

			_snprintf(line, sizeof(line) - 1, "AvPx under the water: the eye is in sheet %d's water, at %.0f %.0f %.0f (change %d; the first %d are said)", eyeSheet, eye[0], eye[1], eye[2],
				eyeSheetLines + 1, kMostEyeSheetLines);
			line[sizeof(line) - 1] = 0;
			LogString(line);
			saidEyeSheet = eyeSheet;
			eyeSheetLines++;
		}
	}
	bool const cardLook = !any && cardWater && !measuredView && CardWaterPictures(&cardDepth, &cardCells, cardMapPlace, cardMapSize, cardRows, eyeSheet);

	if (cardLook != wasFromCard)
	{
		toneFresh = toneFresh || cardLook;   // the look starting again: the place's tone starts from where the eye is
		wasFromCard = cardLook;
	}

	if (cardLook && !toldCard)
	{
		toldCard = true;
		LogString("AvPx under the water: the card's water: the line is found on the card for each pixel, from the pool's level (a place up to " + std::to_string((int)kCardReach) +
		          " mm under a cell's ground reads its pool whole, and not at all from twice that); nothing is read back, so the frame is copied and the look drawn every frame while the card's water is there, and this log can't say when the eye goes under (said once)");
	}
#else
	bool const cardLook = false;   // the card's water is Direct3D's alone
#endif

	if (!any && !cardLook)
	{
		return;
	}

	// THE TWO LOOKS: the one with the water's colour from the place when it loaded, else the plain one with a fixed colour; neither, nothing drawn
#ifdef USE_D3D9
	bool const withTone = effectLoaded && toneLook != kNullEffectID;
	bool const hasLook = effectLoaded && (effect != kNullEffectID || withTone);
#else
	bool const withTone = true;   // OpenGL's one look is the tone's: with no place counted it is the plain look to the number (shaders/glsl/underwaterTone.psh.glsl)
	bool const hasLook = UnderwaterGL::LookMade();
#endif

#ifdef USE_D3D9
	// the card's water is found in the tone's shader alone (shader model 3, as the card's water itself needs)
	if (cardLook && !withTone)
	{
		if (!toldCardNeedsTone)
		{
			toldCardNeedsTone = true;
			LogString("AvPx under the water: the card's water: shaders/underwaterTone didn't load, so the look under the card's water isn't drawn (said once)");
		}

		return;
	}
#endif

	if (!hasLook)
	{
		if (!toldNoEffect)
		{
			LogString("AvPx under the water: neither shaders/underwaterTone nor shaders/underwater loaded, so the look under the water isn't drawn (said once)");
			toldNoEffect = true;
		}

		return;
	}

	if (!toldWhichLook)
	{
#ifdef USE_D3D9
		LogString(withTone ? "AvPx under the water: the look with the water's colour from the place (shaders/underwaterTone, shader model 3)"
		                   : "AvPx under the water: the plain look, the water's colour fixed (shaders/underwater, shader model 2: the colour from the place needs 3)");
#else
		LogString("AvPx under the water: the look with the water's colour from the place (OpenGL: shaders/glsl/underwaterTone.psh.glsl); the murk reads the frame's distance picture "
		          "when it has one, and is even over the view when not (the same as Direct3D's)");
#endif
		toldWhichLook = true;
	}

	int frameWidth = 0, frameHeight = 0;

#ifdef USE_D3D9
	if (!CopyTheFrame(device, &size))
	{
		return;
	}

	frameWidth = (int)size.Width;
	frameHeight = (int)size.Height;
#else
	if (!UnderwaterGL::CopyFrame(&frameWidth, &frameHeight))
	{
		if (!toldNoCopy)
		{
			LogString("AvPx under the water: the card couldn't copy the frame, so the look under the water isn't drawn (said once)");
			toldNoCopy = true;
		}

		return;
	}
#endif

	// ---- 6. The two draws: the world, then the gun

	double const unitsOnScreen = 2.0 * halfTall / (double)frameHeight;

	// THE TONE, of the water shown (ToneFor). The fixed colour: the tint's when it is on, else stock water's own tones (D3D_DrawWaterPatch),
	// darkened; a vision mode keeps its own, and the place counts for none of it then. How far one sees is the water's DISTANCE
	Tone tone = ToneFor(cardLook ? -1 : chosen);

	if (cardLook)
	{
		tone.picture = false;   // the card's water has no picture of its own: what is behind it, and the tint (the console's, as for any water)
	}
	float tint[4] = { 0.30f, 0.55f, 0.60f, tone.seeFar };
	bool visionOwnsTheTone = true;

	switch (CurrentVisionMode)
	{
		case VISION_MODE_IMAGEINTENSIFIER:
			tint[0] = 0.10f; tint[1] = 0.60f; tint[2] = 0.10f;
			break;
		case VISION_MODE_PRED_THERMAL:
		case VISION_MODE_PRED_SEEALIENS:
		case VISION_MODE_PRED_SEEPREDTECH:
			tint[0] = 0.15f; tint[1] = 0.20f; tint[2] = 0.60f;
			break;
		default:
			visionOwnsTheTone = false;
			break;
	}

	if (withTone && !visionOwnsTheTone && tone.tintOn)   // the plain look keeps stock water's blue-green
	{
		tint[0] = (float)tone.tint[0] / 255.0f;
		tint[1] = (float)tone.tint[1] / 255.0f;
		tint[2] = (float)tone.tint[2] / 255.0f;
	}

	// What of the place counts: what is behind the water and the water's own picture, both as lit, when asked and when the card made the
	// place's tone this frame. Each counted adds up with the other, and the tint is added on top; with neither, the fixed colour alone
	bool const placeWanted = withTone && !visionOwnsTheTone && (tone.behind || tone.picture);
#ifdef USE_D3D9
	bool const placeMade = placeWanted && MakeThePlaceTone(device, seconds);
#else
	bool const placeMade = placeWanted && UnderwaterGL::MakePlaceTone(seconds);
#endif

	if (placeMade && tone.picture && chosen >= 0 && chosen < AvPxWaterSurfaceCount && chosen < kAvPxWaterMostSurfaces)
	{
		PictureAverageOf((texID_t)AvPxWaterSurfaces[chosen].texture);
	}

	float const behind = placeMade && tone.behind ? 1.0f : 0.0f;
	float const picture = placeMade && tone.picture ? 1.0f : 0.0f;
	float const toneMix[4] = { behind, picture, tone.tintOn && behind + picture > 0.0f ? (float)tone.tintPercent / 100.0f : 0.0f,
	                           behind + picture > 0.0f ? kPlaceMurk : kFixedMurk };
	float const pictureTone[4] = { pictureAverage[0], pictureAverage[1], pictureAverage[2], kPictureLight };

	double const clock = RenderSeam_FlickerSeconds();   // the wall clock, unless -renderfixedtime
	float const look[4] = { (float)(kSoftEdgePixels * unitsOnScreen), 1.0f, kWobbleSize, (float)fmod(clock * kWobbleTurnsASecond, 1.0) };

	// The line's brightness and the distance each pass takes: the world's pixels read theirs from the depth picture (or an even murk without one), the gun's are kGunDistance away
	float const lineBrightness = lineOn ? kLineBrightness : 0.0f;
	float const worldEdge[4] = { depthPicture ? -1.0f : kEvenDistance, lineBrightness, (float)(kLinePixels * unitsOnScreen), kWobbleWaves };
	float const gunEdge[4] = { kGunDistance, lineBrightness, (float)(kLinePixels * unitsOnScreen), kWobbleWaves };

#ifdef USE_D3D9
	float const halfPixel[4] = { -1.0f / (float)frameWidth, 1.0f / (float)frameHeight, 0.0f, 0.0f };

	d3d.orthoDecl->Set();
	d3d.effectSystem->SetActive(withTone ? toneLook : effect);
	device->SetVertexShaderConstantF(0, halfPixel, 1);
	device->SetPixelShaderConstantF(1, look, 1);
	device->SetPixelShaderConstantF(2, tint, 1);
	device->SetPixelShaderConstantF(5, toneMix, 1);
	device->SetPixelShaderConstantF(6, pictureTone, 1);
	ChangeTranslucencyMode(TRANSLUCENCY_OFF);
	ChangeZWriteEnable(ZWRITE_DISABLED);

	// Stages the game's own drawing doesn't use, so what it remembers about its textures stays true (as the shoulder lamp does)
	SetStage(device, 3, copy, D3DTEXF_LINEAR);
	SetStage(device, 4, depthPicture, D3DTEXF_POINT);   // a depth picture isn't smoothed between its pixels: many cards can't
	SetStage(device, 5, placeMade ? toneEased : NULL, D3DTEXF_LINEAR);

	// THE CARD'S WATER: the switch, and for it the slice's four corners in the world (its top edge's two ends, then its bottom edge's), where the map lies, and the
	// card's two pictures, each read texel by texel
	float const cardLine[4] = { cardLook ? 1.0f : 0.0f, kCardReach, 0.0f, 0.0f };

	device->SetPixelShaderConstantF(7, cardLine, 1);

	if (cardLook)
	{
		int const corner[4] = { 0, kColumns, kColumns + 1, kSamples - 1 };

		for (int c = 0; c < 4; c++)
		{
			float const at[4] = { (float)sample[corner[c]][0], (float)sample[corner[c]][1], (float)sample[corner[c]][2], 0.0f };

			device->SetPixelShaderConstantF(8 + c, at, 1);
		}

		device->SetPixelShaderConstantF(12, cardMapPlace, 1);
		device->SetPixelShaderConstantF(13, cardMapSize, 1);
		device->SetPixelShaderConstantF(16, cardRows, 1);   // underwaterTone.psh's CardRows: the sheet the eye is in, on the tall picture
		SetStage(device, 6, cardDepth, D3DTEXF_POINT);
		SetStage(device, 7, cardCells, D3DTEXF_POINT);

		// THE LINE IS THE DRAWN SURFACE (underwaterTone.psh says why): the corners' lift-off and the mesh's grid, and the waves bodies make when the ground's corners
		// are moved by them (a card whose vertex shader can't read that picture shows them as light only: the mesh is still, and so is the line)
		bool wavesSmooth = false, wavesMoveTheMesh = false;
		IDirect3DTexture9 *const waves = AvPxSnowCard_Waves(&wavesSmooth, &wavesMoveTheMesh);
		AvPxBuildUpCard const &cardInputs = AvPxBuildUpCardInputs;
		float const wavesSide = (float)cardInputs.wavesSize * (float)kAvPxTrailCell;
		bool const wavesInTheLine = waves && wavesMoveTheMesh && wavesSide > 0.0f;
		float const wavesPlace[4] = { (float)cardInputs.wavesOriginX, (float)cardInputs.wavesOriginZ, wavesInTheLine ? 1.0f / wavesSide : 0.0f, 0.0f };
		float const grid = FloodSnow::Grid().cell >= 1.0f ? FloodSnow::Grid().cell : 250.0f;
		float const surface[4] = { FloodSnow::kLiftOffFloor, grid, 1.0f / grid, 0.0f };

		device->SetPixelShaderConstantF(14, wavesPlace, 1);
		device->SetPixelShaderConstantF(15, surface, 1);
		SetStage(device, 8, wavesInTheLine ? waves : NULL, wavesSmooth ? D3DTEXF_LINEAR : D3DTEXF_POINT);   // (blended between its texels where the card can, as the ground reads it)
	}

	// The world's pixels and the gun's are told apart by the depth buffer: the gun is drawn over a cleared one (1, the farthest), so after it
	// only the gun's pixels are nearer than the screen picture's kQuadDepth. The world's take their distance from the depth picture (or an even
	// murk without one), the gun's are kGunDistance away. With no gun drawn, or no depth test, one draw does the whole screen
	DWORD depthTest = TRUE, depthCompare = D3DCMP_LESSEQUAL;
	bool const canSplit = gunDrawn && SUCCEEDED(device->GetRenderState(D3DRS_ZENABLE, &depthTest)) && depthTest != FALSE &&
	                      SUCCEEDED(device->GetRenderState(D3DRS_ZFUNC, &depthCompare));

	if (canSplit)
	{
		device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		device->SetPixelShaderConstantF(3, worldEdge, 1);
		DrawStrips(device);

		device->SetRenderState(D3DRS_ZFUNC, D3DCMP_GREATER);
		device->SetPixelShaderConstantF(3, gunEdge, 1);
		DrawStrips(device);

		device->SetRenderState(D3DRS_ZFUNC, depthCompare);
	}
	else
	{
		DWORD wasTest = TRUE;
		bool const gotTest = SUCCEEDED(device->GetRenderState(D3DRS_ZENABLE, &wasTest));

		device->SetRenderState(D3DRS_ZENABLE, FALSE);
		device->SetPixelShaderConstantF(3, worldEdge, 1);
		DrawStrips(device);

		if (gotTest)
		{
			device->SetRenderState(D3DRS_ZENABLE, wasTest);
		}
	}

	device->SetTexture(3, NULL);
	device->SetTexture(4, NULL);
	device->SetTexture(5, NULL);
	device->SetTexture(6, NULL);
	device->SetTexture(7, NULL);
	device->SetTexture(8, NULL);
	ChangeZWriteEnable(ZWRITE_ENABLED);
#else
	// OpenGL draws the same numbers (render_gl_underwater.cpp). The frame's distance picture comes as the handle the game passes Direct3D's draw; a handle OpenGL can't read is none, and the
	// world's distance is then the even one
	UnderwaterGL::Look numbers;

	numbers.depthPicture = UnderwaterGL::DepthUsable(depthPicture) ? depthPicture : 0;

	memcpy(numbers.shown, shown, sizeof(numbers.shown));
	memcpy(numbers.look, look, sizeof(numbers.look));
	memcpy(numbers.tint, tint, sizeof(numbers.tint));
	memcpy(numbers.toneMix, toneMix, sizeof(numbers.toneMix));
	memcpy(numbers.pictureTone, pictureTone, sizeof(numbers.pictureTone));
	memcpy(numbers.worldEdge, worldEdge, sizeof(numbers.worldEdge));
	numbers.worldEdge[0] = numbers.depthPicture ? -1.0f : kEvenDistance;
	memcpy(numbers.gunEdge, gunEdge, sizeof(numbers.gunEdge));
	numbers.placeMade = placeMade;
	numbers.gunDrawn = gunDrawn;
	UnderwaterGL::Draw(numbers);
#endif
}

void UnderwaterCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (length == 0)
	{
		on = !on;
	}
	else if (SwitchWords_Are(start, length, "ON") || SwitchWords_Are(start, length, "1"))
	{
		on = true;
	}
	else if (SwitchWords_Are(start, length, "OFF") || SwitchWords_Are(start, length, "0"))
	{
		on = false;
	}
	else
	{
		Say("UNDERWATER TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	Say(on ? "UNDERWATER ON: THE LOOK UNDER AVPX'S WATER IS DRAWN" : "UNDERWATER OFF: NO LOOK UNDER AVPX'S WATER");
}

void UnderwaterLine_Set(bool lineWanted)
{
	lineOn = lineWanted;
}

void Underwater_Set(bool lookWanted)
{
	on = lookWanted;
}

void Underwater_LevelStarts()
{
	saidPicture = saidBehind = saidTintOn = saidTint = saidDistance = false;
	shownSurface = -1;     // the last level's water: the tone said is the console's alone until a water is shown
	shownValid = false;    // and the first frame with water starts where it is
}

void UnderwaterLineCommand(char *words)
{
	char const *start = "";
	size_t length = 0;

	SwitchWords_Trim(words ? words : "", &start, &length);

	if (length == 0)
	{
		lineOn = !lineOn;
	}
	else if (SwitchWords_Are(start, length, "ON") || SwitchWords_Are(start, length, "1"))
	{
		lineOn = true;
	}
	else if (SwitchWords_Are(start, length, "OFF") || SwitchWords_Are(start, length, "0"))
	{
		lineOn = false;
	}
	else
	{
		Say("UNDERWATERLINE TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	Say(lineOn ? "UNDERWATERLINE ON: A BRIGHT LINE ON THE WATER'S EDGE AT THE EYE" : "UNDERWATERLINE OFF: NO LINE ON THE WATER'S EDGE AT THE EYE");
}

// (underwater_view.h: the same pictures and numbers the look itself reads, for the rain)
bool AvPxCardWater_MapOnCard(IDirect3DTexture9 **depth, IDirect3DTexture9 **cells, float mapPlace[4], float mapSize[4], float rows[4])
{
#ifdef USE_D3D9
	return depth && cells && mapPlace && mapSize && rows && CardWaterPictures(depth, cells, mapPlace, mapSize, rows, 0);   // (the rain falls under the sky: the first sheet)
#else
	// the card's water pictures are Direct3D 9's (CardWaterPictures): without them there is none to hand
	(void)depth;
	(void)cells;
	(void)mapPlace;
	(void)mapSize;
	(void)rows;
	return false;
#endif
}

namespace
{
	// A whole number of up to six digits, from least to most; false for anything else (Tao 3: the console's words are hostile)
	bool WholeNumber(char const *start, size_t length, int least, int most, int *value)
	{
		if (length == 0 || length > 6)
		{
			return false;
		}

		int number = 0;

		for (size_t i = 0; i < length; i++)
		{
			if (start[i] < '0' || start[i] > '9')
			{
				return false;
			}

			number = number * 10 + (start[i] - '0');
		}

		if (number < least || number > most)
		{
			return false;
		}

		*value = number;
		return true;
	}

	// Metres, a whole number with up to three places after a point (like 6 or 0.5 or 12.25), as the game's units (millimetres)
	bool Metres(char const *start, size_t length, int *millimetres)
	{
		size_t point = 0;

		while (point < length && start[point] != '.')
		{
			point++;
		}

		int whole = 0, part = 0;
		size_t const places = point < length ? length - point - 1 : 0;

		if (!WholeNumber(start, point, 0, 100000, &whole) || places > 3 || (point < length && (places == 0 || !WholeNumber(start + point + 1, places, 0, 999, &part))))
		{
			return false;
		}

		for (size_t p = places; p < 3; p++)
		{
			part *= 10;
		}

		*millimetres = whole * 1000 + part;
		return true;
	}

	// What is in use for the water last shown, and on a second line, whose: that water's, but for what the console has set (changed 2026-12-05 for
	// the AvP port, with each water's own tone)
	void SayTheTone()
	{
		Tone const t = ToneFor(shownSurface);
		char said[120] = { 0 };

		_snprintf(said, sizeof(said) - 1, "UNDERWATERTONE: TEXTURE %s, BEHIND %s, TINT %s %d %d %d AT %d%%, DISTANCE %.1f M", t.picture ? "ON" : "OFF",
		          t.behind ? "ON" : "OFF", t.tintOn ? "ON" : "OFF", t.tint[0], t.tint[1], t.tint[2], t.tintPercent, t.seeFar / 1000.0f);
		said[sizeof(said) - 1] = 0;
		Say(said);

		bool const any = saidPicture || saidBehind || saidTintOn || saidTint || saidDistance;
		bool const water = shownSurface >= 0 && shownSurface < AvPxWaterSurfaceCount && shownSurface < kAvPxWaterMostSurfaces;

		_snprintf(said, sizeof(said) - 1, "%s%s%s%s%s%s%s", water ? "WATER SURFACE'S OWN" : "NO WATER SHOWN YET: THE CONSOLE'S",
		          water && any ? ", BUT SET HERE:" : "", water && saidPicture ? " TEXTURE" : "", water && saidBehind ? " BEHIND" : "",
		          water && (saidTintOn || saidTint) ? " TINT" : "", water && saidDistance ? " DISTANCE" : "", water ? " (UNTIL THE LEVEL STARTS AGAIN)" : "");
		said[sizeof(said) - 1] = 0;
		Say(said);
	}
}

void UnderwaterToneCommand(char *words)
{
	// its words, at most six, each where it starts and how long it is
	char const *word[6] = { 0 };
	size_t size[6] = { 0 };
	int count = 0;
	char const *at = words ? words : "";
	bool tooMany = false;

	for (;;)
	{
		while (SwitchWords_IsSpace(*at))
		{
			at++;
		}

		if (*at == 0)
		{
			break;
		}

		if (count == 6)
		{
			tooMany = true;
			break;
		}

		word[count] = at;

		while (*at != 0 && !SwitchWords_IsSpace(*at))
		{
			at++;
		}

		size[count] = (size_t)(at - word[count]);
		count++;
	}

	bool understood = !tooMany;

	if (understood && count == 2 && (SwitchWords_Are(word[0], size[0], "TEXTURE") || SwitchWords_Are(word[0], size[0], "BEHIND") || SwitchWords_Are(word[0], size[0], "TINT")))
	{
		bool const yes = SwitchWords_Are(word[1], size[1], "ON") || SwitchWords_Are(word[1], size[1], "1");
		bool const no = SwitchWords_Are(word[1], size[1], "OFF") || SwitchWords_Are(word[1], size[1], "0");
		bool *const which = SwitchWords_Are(word[0], size[0], "TEXTURE") ? &toneFromPicture : (SwitchWords_Are(word[0], size[0], "BEHIND") ? &toneFromBehind : &toneTintOn);

		understood = yes || no;
		*which = understood ? yes : *which;

		// said here: it counts over each water's own until the level starts again
		bool *const said = which == &toneFromPicture ? &saidPicture : (which == &toneFromBehind ? &saidBehind : &saidTintOn);
		*said = *said || understood;
	}
	else if (understood && count == 5 && SwitchWords_Are(word[0], size[0], "TINT"))
	{
		int r = 0, g = 0, b = 0, percent = 0;

		understood = WholeNumber(word[1], size[1], 0, 255, &r) && WholeNumber(word[2], size[2], 0, 255, &g) && WholeNumber(word[3], size[3], 0, 255, &b) &&
		             WholeNumber(word[4], size[4], 0, 100, &percent);

		if (understood)
		{
			toneTint[0] = r;
			toneTint[1] = g;
			toneTint[2] = b;
			toneTintPercent = percent;
			toneTintOn = true;
			saidTint = true;
			saidTintOn = true;
		}
	}
	else if (understood && count == 2 && SwitchWords_Are(word[0], size[0], "DISTANCE"))
	{
		int millimetres = 0;

		understood = Metres(word[1], size[1], &millimetres) && millimetres >= (int)kSeeFarLeast && millimetres <= (int)kSeeFarMost;
		seeFar = understood ? (float)millimetres : seeFar;
		saidDistance = saidDistance || understood;
	}
	else
	{
		understood = understood && count == 0;
	}

	if (!understood)
	{
		Say("UNDERWATERTONE TAKES TEXTURE, BEHIND OR TINT ON OR OFF; TINT R G B PERCENT; DISTANCE 0.5 TO 100 (METRES); OR NOTHING");
		return;
	}

	SayTheTone();
}
