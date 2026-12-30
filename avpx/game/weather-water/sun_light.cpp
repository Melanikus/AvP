// The sun the game is showing: its shadow picture, and its pass over the screen. Written 2026-12-05 for the AvP port.
// See sun_light.h for what the sun is here, and for the sums.
//
// THE SHADOW PICTURE is made from the sun's own list of what casts (sun_casters.h): every still wall of the level, on the card with its
// corners in the world. It is drawn once with the sun's own view (shaders/sunDepth.vsh), with both sides of every polygon, because a
// room's ceiling is modelled only from below and the sun meets it from above, and with each polygon's own texture, so that a hole in
// a texture lets the sun through (shaders/sunDepth.psh). It is made again only when one of three things changes: the
// sun's direction, the level, or the card's pictures (a new screen size lets them all go).
//
// THE SKY PICTURE is a second picture of the same kind, made the same way, but looking STRAIGHT DOWN from above the level instead of
// along the sun's rays. It answers one question for every place: is there open sky above it? A place under a roof has none, and so is
// indoors. By day the shade is lit by the sky (sun_light.h, DAYLIGHT IN THE SHADE), and a room has no sky, so only a place that this
// picture says is under the open sky gets the shade's share of the sun (asked for 2026-12-05: "any indoor module is not affected by sun").
// The sun itself still comes in through a door, a window or a hole in a roof, as far as its rays reach. This picture doesn't change
// with the sun, so it is made once for a level.
//
// The list is built the first time a sun is drawn on a level. A level whose list can't be built has no shadow picture, and then there
// is no sun: a sun that lit the inside of every room would be worse than none.
//
// WITH A RENDERER OTHER THAN DIRECT3D 9 (added 2026-12-15 for the AvP port: the OpenGL game, avp_gl, and the headless one, avp_headless). This
// file is built for every renderer. Everything that works out the sun (where it stands, its colour, the day, the air, the star system, the
// numbers its pass reads) is the same for all of them. The two pictures are made and drawn by the renderer's own calls: Direct3D 9's below
// (HavePicture, MakePicture), and any other's through sun_pictures.h. The bodies of a star system and the aurora are worked out the same way
// for every renderer (DrawTheSystemsBodies, DrawTheAurora), and each renderer draws them with its own passes: Direct3D 9's in SunLight_Draw
// (pixel_lights.cpp), any other's in SunLight_DrawThroughTheSeam (light_passes.cpp; added 2026-12-15). Still drawn with Direct3D 9 only, under
// USE_D3D9: a second sun's shadows, the ships and the nebula from a ship. Whether the nebula from a ship is drawn now is
// asked the same way with every renderer (SunLight_NebulaNow), so another renderer can draw it.

#include "sun_light.h"
#include "sun_light_quiet.h"
#include "sun_casters.h"
#include "pulsar_lens.h"
#include "sky_ring.h"   // a planet's ring on the sky, a proof: which body wears it and its numbers (-renderskyring=)
#include "second_sun.h"
#include "eclipse_sums.h"
#include "aurora_sums.h"     // THE AURORA (DrawTheAurora)
#include "star_globe.h"      // THE NEBULA FROM A SHIP (SunLight_DrawTheNebula)
#include "star_system.h"
#include "star_clock_keep.h"   // the editor may ask that the next SetSystem keep the clock (SK-5)
#include "level_sky.h"       // the launch words that took (LevelSky_LaunchWordsTaken): -renderair= wins over the home's air
#include "planet_picture.h"   // a planet's or a moon's own picture (THE PICTURE AND THE AIR)
#include "star_picture_nearest.h"   // the picture a planet or a moon of no type wears: its nearest type's (THE PICTURE AND THE AIR)
#include "static_level.h"
#include "TextureManager.h"
#ifdef USE_D3D9
#include "d3_func.h"
#endif
#include "render_common.h"      // d3d: the effects and the layouts, on every renderer
#include "ShaderManager.h"      // kNullEffectID: an effect that isn't there
#include "VertexDeclaration.h"
#include "logstring.h"
#include "platform_time.h"      // Platform_TickCount64: the machine's clock, which the sky moves by (SkyClockNow)
#include "render_seam.h"        // RenderSeam_FixedTime: -renderfixedtime, under which the sky counts the game's frames instead (SkyClockNow)
#include "sun_pictures.h"       // the two pictures, with any renderer but Direct3D 9 (and which is which, with every renderer)
#include "surface_pictures.h"   // the frame's colours: where the level was drawn, so a ship in the sky is drawn only past it
#include "avpx_data.h"          // a level's ships in the sky (AvPxData_Ships)
#include "sky_clock_line.h"     // the dev-only line of the star system's clock (-dev -renderskyclock)
#include "light_passes.h"       // the sky's passes with any renderer but Direct3D 9 (SunLight_DrawThroughTheSeam), and where they draw (SkyDrawnOn)
#ifndef USE_D3D9
#include "render_screen_passes.h"   // the pulsar's own picture, with any renderer but Direct3D 9 (RenderSeam_BodyPictureBegin)
#endif

#include <stdio.h>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#ifdef USE_D3D9   // the sky's drawing: with Direct3D 9 only, for now (above)
// A LEVEL'S SHIPS IN THE SKY (below, DrawTheShips): sent to the card again with the next frame, and given back by a reset
static void ShipsGoToTheCardAgain();
static void GiveBackTheShips();
#endif   // USE_D3D9

void ToyShadows_ViewMatrix(float *matrix);   // kshape.cpp: the game's view of the world for this frame

#ifdef USE_D3D9   // the sky's drawing: with Direct3D 9 only, for now (above)
// pixel_lights.cpp: the pass over the screen. Declared here, because its own header needs the game's light and polygon types first
void PixelLights_AddSun(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, IDirect3DTexture9 *sunPicture, IDirect3DTexture9 *skyPicture, const float *waysColourPictureLines, const float *skyLook);
void PixelLights_AddSkyBodies(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, const float *lines, int count, IDirect3DTexture9 *skyPicture, const float *skyNumbers,
	IDirect3DTexture9 *secondSunPicture, const float *secondSunNumbers, const float *ownPicture, unsigned int pulsarsAt, unsigned int lookAfter,
	IDirect3DTexture9 *const *wraps, IDirect3DTexture9 *const *clouds, unsigned int holesAt, const float *holeNumbers, unsigned int ringAt, const float *ringNumbers);
bool PixelLights_BodyPictureBegin(LPDIRECT3DDEVICE9 device);
void PixelLights_BodyPictureEnd(LPDIRECT3DDEVICE9 device);
void PixelLights_LensBody(LPDIRECT3DDEVICE9 device, const float *numbers);
void PixelLights_AddAurora(LPDIRECT3DDEVICE9 device, const float *numbers);
// editor_sky_map.cpp (declared here, as renderer.h knows no card types):
// THE EDITOR'S PICTURES FOR THE SKY'S PASS (added 2026-12-14 for the AvP port: the ground view wears what Sky Map's balls wear):
// for body `body` of the star system, the picture and the clouds' picture its ball has (each 0 for none) and how far its clouds have gone
// round by its wind. false when no ball of the editor's is that body (the game, which has none, then has none of its pictures)
bool R_EditorSkyBodyWears(LPDIRECT3DDEVICE9 device, int body, IDirect3DTexture9 **wrap, IDirect3DTexture9 **clouds, float *cloudTurn);
#endif   // USE_D3D9

// THE CLOUDS' PICTURE every planet's or moon's air wears in the game: graphics/AvPx/planets/c1.dds, read and checked as a body's own picture is
// (planet_picture.h), so it counts as one of the level's 16. One for every air is ours (2026-12-14), as the editor's Sky Map wears it; c1, the
// thick overcast, is the one picked from four (relayed that day: "I liked c1-overcast-thick.png")
static unsigned char const kCloudWrapName[StarSystem::kPictureNameBytes] = { 'c', '1' };

// The picture's side, in texels. Each texel covers the level's width over this, so a 400 m level gets about 10 cm a texel at the first
// size. The second is tried if the card won't make the first.
static const int kPictureSides[2] = { 4096, 2048 };

static SunSums::Sun sunNow = { 242, 37, 0, 255, 237, 222 };   // the human sun's place and colour, at no strength: off until asked for

static IDirect3DTexture9 *pictureTexture = 0;
static IDirect3DSurface9 *pictureSurface = 0;
static IDirect3DSurface9 *pictureDepth = 0;     // the card's own depth buffer for drawing the picture: it has to be the picture's size
static int pictureSide = 0;
static bool pictureFailed = false;

// The sky picture, its depth buffer and its side. As fine as the sun's first size: on a level a kilometre across a texel is then about
// 27 cm, and a coarser one could not tell a low ceiling from the floor under it (sunLook.fxh allows a place to be a few texels lower than
// the picture says).
static const int kSkyPictureSide = 4096;
static IDirect3DTexture9 *skyTexture = 0;
static IDirect3DSurface9 *skySurface = 0;
static IDirect3DSurface9 *skyDepth = 0;
static int skyMadeForLevel = 0;

// The view straight down that the sky picture was made with
static float skyLines[12];
static float skyDeep = 1.0f;
static float skyAcross = 1.0f;

// THE SECOND SUN'S SHADOW PICTURE (added 2026-12-08 for the AvP port, star system slice 5; ruled the same day: "We want both suns to cast shadows"). The
// second brightest star of a star system draws its own picture, as the sun's is drawn, the same size, and it borrows the sun's picture's depth
// buffer to draw it (MakePicture clears both before every drawing, and the two are drawn one after the other). Its view, as sunLines is the
// sun's
static IDirect3DTexture9 *secondTexture = 0;
static IDirect3DSurface9 *secondSurface = 0;
static bool secondFailed = false;
static float secondLines[12];
static float secondDeep = 1.0f;
static float secondAcross = 1.0f;

// What the picture in hand was made from. A picture is good only while all three still match.
static int madeForLevel = 0;
static float madeForDirection = -1.0f;
static float madeForHeight = -1.0f;

// WHERE THE SUN STANDS THIS MOMENT: what was set, or where the running day has brought it (sun_light.h, SunLight_RunDay)
static float placeDirection = 242.0f;
static float placeHeight = 37.0f;

// The running day: how many real seconds one day takes (0: the sun stands still), where on the planet, and which minute of the day
// it was at which moment of the machine's own clock
static float daySeconds = 0.0f;
static int dayLatitude = 32;
static double dayStartMinutes = 0.0;
static ULONGLONG dayStartedAt = 0;
static double dayMinutesNow = 0.0;
static bool dayStartSaid = false;

// The show of suns (sun_light.h): whether it runs, which arc it is on, and whether the day is held at its first minute
static bool showRuns = false;
static int showArc = -1;
static bool dayHeld = false;

static void PutOnShowSun(int which);

// THE STAR SYSTEM (sun_light.h; star_system.h; a proof, added 2026-12-08 for the AvP port): the level's, while one is on; its sun's number
// in it; the machine's clock when the system's own clock started (0: not yet, at the first frame that asks where the sun is); and its sky as
// last worked out, with the machine's clock it was worked out for, so it is worked out at most once each time that clock moves on
static bool systemOn = false;
static StarSystem::System systemNow;
static int systemSun = -1;
static ULONGLONG systemStartedAt = 0;
static ULONGLONG systemSkyAt = 0;

// How often the pulsar's beams line and its lens line are written while a pulsar is looked at (added 2026-12-14 for the AvP port; every
// half second before, which made the two about a seventh of a long editing session's log)
static const ULONGLONG kPulsarSaidEveryMs = 5000;

static StarSystem::InTheSky systemSky[StarSystem::kMostBodies];
static int systemSkyCount = 0;
static double systemSunWidth = 0.0;   // how wide the sun looks, in degrees: its true width on the sky
static double systemSunCovered = 0.0;   // how much of the sun's disc nearer bodies cover this moment, 0 to 1 (StarSystem::SunCovered)
static bool systemBodiesOverlap = false;   // whether two bodies' drawn discs meet this moment (SunLight_BodiesOverlap)
// EACH STAR'S COVER (PlaceFromTheSystem): how much of each star's disc nearer bodies cover, 0 to 1, by its place in systemSky (0 for a body
// that is not a star); and the share of all the stars' light on the map left uncovered, 0 to 1 (1 with nothing covered, or no system)
static double systemCovered[StarSystem::kMostBodies];
// each body's half-width as drawn, in degrees (DrawnWidthOf), worked out once a frame with the cover (PlaceFromTheSystem), for the stars'
// mask (SunLight_HidesTheStar), which asks it for each of the level's stars
static double systemDrawnHalf[StarSystem::kMostBodies];
static double systemStarsLeft = 1.0;
// THE STARS BEHIND A BODY, A TEST PROBE (added 2026-12-14, SunLight_StarsOutWords): for each star whose light reaches the map, the
// nearer body it is deepest behind, in words, as PlaceFromTheSystem last found it
static std::string systemStarsBehind;
// THE STARS' LIGHT LEFT AS THE NIGHT SKY'S STARS COUNT IT (2026-12-14, eclipse_sums.h THE NIGHT SKY'S STARS COME OUT): the share of the
// stars' light on the map left when only the covers that count for the stars take any (EclipseSums::StarsOutLightLeft), 1 with none
static double systemStarsOutLeft = 1.0;
// THE OTHER STARS (second_sun.h; added 2026-12-08 for the AvP port, star system slice 5): whether the stars but the sun light the map, whether
// the second sun casts its shadows, and how many times as strongly they light it. As second_sun.h's Words start, unless the launch words
// say otherwise (SunLight_SetOtherStars)
static bool otherStarsLight = true;
static bool secondSunShadows = true;
static float otherStarsBoost = 1.0f;

// THE PULSAR (added 2026-12-08 for the AvP port): the body of the system that is its main pulsar (-1 for none; worked out again each time a system is put on,
// by SunLight_SetSystem, from the record's own body of kind kPulsar), and how many times a minute it turns. It throws two beams (sun_light.h, A PULSAR'S
// JETS; lightSkyPulsar.psh), turning from the moment the system's clock starts, so its beams stand where the clock says, and flashes its light on the map as a
// pulsar sun does. Until 2026-12-17 two launch words could name a pulsar for a record that had none; they are retired (pulsar_lens.h)
static int systemPulsarTurns = PulsarLens::kDefaultTurns;    // the pulsar's on the sky now: its record's own
static int systemPulsar = -1;
// A LONE PULSAR AS THE SUN (asked 2026-12-14: "You pick the initial sun and pick pulsar, blackhole, red giant, etc"; "The 20k pulsar isn't
// supposed to give light, its beams just flash the atmosphere/shield, that's ok"; "if the pulsar is not aimed at the planet/close to its rays
// you just see the beacon spinning on a stary sky (much like the blackhole)"): whether the system's sun is its pulsar (StarSystem::SunOf, with
// no star and no black hole). Then there is no daylight: the pulsar is drawn by the bodies' pass, its beacon and beams, with no light on the
// map, and the air shows its colour only as its beams flash it (PulsarSunFlashNow). THE SKY UNDER IT (changed 2026-12-14, the picks relayed
// that day: "Full sun pass", "Sky only, no map light"): the sun's pass runs as under any star, for the sky alone (its haze, its horizon's
// glow, the lattice's and the air's glow, the beams' glow, the banks, and its own disc and halo round the pulsar), and lights nothing on
// the map (SunLight_ForThisFrame)
static bool pulsarIsSun = false;
// LAYOUT 3 (2026-12-08; star_system.h): a record's own pulsar (a body of kind kPulsar) with its turns a minute and its beams; and whether its beams are
// drawn (false: the pulsar alone, no beams). A record with no pulsar has none
static bool systemPulsarBeams = true;
static_assert(PulsarLens::kMostTurns == SunSums::kMostPulsarTurns, "the lens's most turns is a pulsar sun's");

// THE PULSAR'S BEAMS TO ITS DISTANCE (asked for 2026-12-08: "everything could be twice as far"). A pulsar sun's beams are a fixed length on the
// sky; a system's pulsar's are as long and as thin as they look from the map, against a PICKED CALIBRATION, kPulsarBeamsCalibrationKm: a
// pulsar that far away has them as a pulsar sun does (the first map's pulsar, about 56,000,000 km away, as first drawn). Twice as far, half
// as long; held to a quarter to four times
static double const kPulsarBeamsCalibrationKm = 56000000.0;

// THE SKY'S CLOCK (added 2026-12-15 for the AvP port). Everything in the sky that moves with time reads the time here, and nowhere else: the
// star system's clock, the running day, the pulsars' turns, the drifts (SkyDriftNow: the clouds, the made banks, a black hole's gas, the
// aurora's curtains), a glowing air's held flash, and the log's "every five seconds". For a player it is the machine's own clock, as it always
// was (Platform_TickCount64, milliseconds since the machine started).
// UNDER -renderfixedtime (render_seam.h) the game counts every frame as 16 milliseconds, so that two runs reach the same frame with the same
// world, however fast each one draws. The sky did not: it read the machine's clock, so the same program, at the same frame of a level with a
// running day or a pulsar, drew a different sky when it drew faster (measured 12-15: 18% of the pixels apart at frame 200, capped against
// uncapped). Now it counts the same way: a fixed start, kSkyClockStart, plus the game's frames (GlobalFrameCounter, win95/io.cpp) times
// kSkyFrameMilliseconds, the rule Hudson's timed steps keep (avp/hudson_clock.h). The start is any number every program takes the same,
// but not 0, which the readers below keep for "not started yet". The game starts its frame count again at a level's start or a saved
// game's; the sky's clock then carries on from where it was, so it never goes back (a reader takes time differences, which must not
// come out below 0) and never stands still waiting for the count to catch up
extern int GlobalFrameCounter;
static ULONGLONG const kSkyClockStart = 3600000;      // one hour of the machine's clock
static ULONGLONG const kSkyFrameMilliseconds = 16;    // a frame under -renderfixedtime (win95/io.cpp, FrameCounterHandler)

static ULONGLONG SkyClockNow()
{
	if (!RenderSeam_FixedTime)
	{
		return Platform_TickCount64();
	}

	// where the clock stood when the game's frame count last started again, and the count the last time it was asked
	static ULONGLONG carried = kSkyClockStart;
	static ULONGLONG lastFrames = 0;
	static bool said = false;
	ULONGLONG const frames = (GlobalFrameCounter > 0) ? (ULONGLONG)GlobalFrameCounter : 0;

	if (frames < lastFrames)
	{
		carried += lastFrames * kSkyFrameMilliseconds;

		char line[200];

		snprintf(line, sizeof(line), "sun: the game's frame count started again (frame %llu after %llu), so the sky's clock carries on from %llu ms",
			(unsigned long long)frames, (unsigned long long)lastFrames, (unsigned long long)carried);
		LogString(line);
	}

	if (!said)
	{
		said = true;

		char line[200];

		snprintf(line, sizeof(line), "sun: the sky's clock counts the game's frames, 16 ms each (-renderfixedtime), from %llu ms at frame %llu (said once)",
			(unsigned long long)carried, (unsigned long long)frames);
		LogString(line);
	}

	lastFrames = frames;
	return carried + frames * kSkyFrameMilliseconds;
}

// How far through its turn the pulsar is at the sky's clock (SkyClockNow), 0 to under 1, from when the system's clock started
static float PulsarTurnedAt(ULONGLONG now)
{
	double const minutes = (systemStartedAt && now >= systemStartedAt) ? (double)(now - systemStartedAt) / 60000.0 : 0.0;
	double const turns = minutes * (double)systemPulsarTurns;

	return (float)(turns - floor(turns));
}

// THE PULSARS (changed 2026-12-14: a system may have any number of them; asked that day, 07:02, process-log.md line 5391: "Pulsar, blackholes,
// stars are all the same right, just different shaders, there should be no rule preventing any of them single or in pairs..."). Every body of
// the record's kind kPulsar is drawn as a pulsar, and so is the stand-in the launch words name (systemPulsar, for a record with none): each
// with its own beacon and beams, turning at its own rate from the moment the system's clock starts, leaned by its own axis tilt, its beams on
// or off by its own record. THE MAIN PULSAR, systemPulsar, is the sun when the sun is a pulsar, else the first in the record: it alone is drawn
// on its own picture behind a black hole (THE PULSAR'S OWN LENS), flashes the air as a pulsar sun (PulsarSunFlashNow), leads the aurora's
// surge, and is the one the probes and the log follow. STATED LIMIT (ours, 2026-12-14): a second pulsar has none of those four, only its
// beacon and beams; and every pulsar starts its turn at the same moment, so two of the same rate sweep together
static bool IsSkyPulsar(int body)
{
	return body >= 0 && body < systemNow.count && body < StarSystem::kMostBodies && systemNow.bodies[body].used &&
		(body == systemPulsar || systemNow.bodies[body].kind == StarSystem::kPulsar);
}

// its turns a minute: its record's own for a body of kind kPulsar, else the default
static int PulsarTurnsOf(int body)
{
	return IsSkyPulsar(body) && systemNow.bodies[body].kind == StarSystem::kPulsar ? systemNow.bodies[body].pulseTurns : PulsarLens::kDefaultTurns;
}

// whether its beams are drawn: its record's own for a body of kind kPulsar (layout 3, beams 0 or 1), always for the stand-in
static bool PulsarBeamsOf(int body)
{
	return !(IsSkyPulsar(body) && systemNow.bodies[body].kind == StarSystem::kPulsar) || systemNow.bodies[body].beams != 0;
}

// How far through its own turn a pulsar is at this machine's clock, 0 to under 1 (PulsarTurnedAt, at its own rate)
static float PulsarTurnedOf(int body, ULONGLONG now)
{
	double const minutes = (systemStartedAt && now >= systemStartedAt) ? (double)(now - systemStartedAt) / 60000.0 : 0.0;
	double const turns = minutes * (double)PulsarTurnsOf(body);

	return (float)(turns - floor(turns));
}

// A LONE PULSAR SUN'S FLASH ON THE AIR this moment, 0 to 1 (SunSums::PulsarAirFlash): as directly as its beams sweep this world, by its lean
// (its beam axis tilt), at the same point of its turn its beams are drawn at. 0 with no pulsar sun
static float PulsarSunFlashNow()
{
	if (!pulsarIsSun || systemPulsar < 0)
	{
		return 0.0f;
	}

	return SunSums::PulsarAirFlash((float)systemNow.bodies[systemPulsar].axisTilt / 100.0f, PulsarTurnedAt(SkyClockNow()));
}

// Its beams' size on the sky against a pulsar sun's, to its distance (above); a distance that is not a number takes the smallest
static float PulsarBeamsSize(double distanceKm)
{
	double const ratio = kPulsarBeamsCalibrationKm / distanceKm;

	return (float)(!(ratio > 0.25) ? 0.25 : (ratio > 4.0) ? 4.0 : ratio);
}

// HOW FAR ITS BEAMS REACH ON THE SKY, in degrees from the pulsar's middle (added 2026-12-15, for the pulsar setting by the hole, whose jets
// went all at once): a beam's light falls by e for each kJetLength times its size along the sky, counted as the sine of the angle
// (pulsarLook.fxh: kJetLength 0.6, copied here), and 6 of those leave under 1/400 of it, less than one step of a colour at its brightest.
// A reach of a whole sine or more is past the quarter of the sky round it, and counted as all of the sky (180)
static double PulsarBeamsReachDegrees(double distanceKm)
{
	double const kJetLengthCopied = 0.6;
	double const reach = 6.0 * kJetLengthCopied * (double)PulsarBeamsSize(distanceKm);

	return (reach >= 1.0) ? 180.0 : asin(reach) * 180.0 / 3.14159265358979;
}
static double systemHours = 0.0;      // the system's hour, for the log

// Added 2026-12-08 for the AvP port (for the level editor's Sky Map: one clock for its map of the orbits and its sky). The steps added to the
// system's running clock (SunLight_SystemClockSet), and the clock held still (SunLight_SystemClockHold) at systemClockHeldAt. A system put on
// starts with neither, so the game's own clock is as it was
static int64_t systemClockAdded = 0;
static bool systemClockHeld = false;
static int64_t systemClockHeldAt = 0;
static int64_t const kSystemClockMost = (int64_t)1 << 53;   // the clock is kept under this, so a double counts every step of it exactly

// Added 2026-12-14 for the AvP port (a test run's still pictures of the sky, SunLight_SkyDriftHold). What drifts in the sky by the machine's
// own clock as it is drawn: the clouds, the made banks, a black hole's gas and the aurora's curtains. They read the clock through SkyDriftNow,
// which gives skyDriftHeldAt (milliseconds of that clock) while skyDriftHeld. The game never holds it, so for a player nothing changes
static bool skyDriftHeld = false;
static ULONGLONG skyDriftHeldAt = 0;

// The sky's clock as its drifts read it (SkyClockNow), or where a test run holds it
static ULONGLONG SkyDriftNow()
{
	return skyDriftHeld ? skyDriftHeldAt : SkyClockNow();
}

void SunLight_SkyDriftHold(int64_t ms)
{
	skyDriftHeld = ms >= 0;
	skyDriftHeldAt = skyDriftHeld ? (ULONGLONG)ms : 0;
}

// The system's clock at the machine's clock now: its own (ClockAt, from the moment it started; 0 before it has) plus the steps added, or where it
// is held; always 0 to under kSystemClockMost
static int64_t SystemClockAt(ULONGLONG now)
{
	if (systemClockHeld)
	{
		return systemClockHeldAt;
	}

	int64_t const running = StarSystem::ClockAt(systemNow, systemStartedAt ? now - systemStartedAt : 0) + systemClockAdded;

	return (running < 0) ? 0 : (running >= kSystemClockMost ? kSystemClockMost - 1 : running);
}

// THE DEV-ONLY LINE OF THE CLOCK (-dev -renderskyclock, sky_clock_line.h): the machine's clock at the last line (0 before any, and made 0 by every set so a system's first frame says it)
static ULONGLONG skyClockLoggedAt = 0;

// Says the clock in the log, only when the word was asked (sun_light.h)
void SunLight_SayTheSkyClock(const char *when)
{
	if (!SkyClockLine::Asked())
	{
		return;
	}

	LogString(SkyClockLine::Line(systemOn, systemOn ? SystemClockAt(SkyClockNow()) : 0, systemOn && systemClockHeld, systemNow.name, sizeof(systemNow.name), when));
}
static double DrawnWidthOf(const StarSystem::InTheSky &sky);

// A PULSAR IS DRAWN AS A STAR (2026-12-14): its disc at a star's drawn width, and its own shader's look (lightSkyPulsar.psh draws its beacon
// only for a body it is told is a star, c3.w). Since layout 3 the record's pulsar is a body of its own kind, kPulsar, where the launch
// words' stand-in is a kStar; asked only "a star?", the record's pulsar was drawn with no light at all on the map's sky
static bool DrawnAsAStar(int kind)
{
	return kind == StarSystem::kStar || kind == StarSystem::kPulsar;
}
static double CoverWidthOf(const StarSystem::InTheSky &sky);

// A SHIP AS THE HOME (ship_record.h, layout 2: a ship marked as the home): the level's home ship, its place among the level's ships, while its
// parent is still a body of the system given; -1 for none, and then the map stands on its body as it always did
static int HomeShipIn(const StarSystem::System &system)
{
	std::vector<ShipRecord::Ship> const &ships = AvPxData_Ships();
	int const home = ShipRecord::HomeIndex(ships);

	return (home >= 0 && ships[(size_t)home].parent >= 0 && ships[(size_t)home].parent < system.count && system.bodies[ships[(size_t)home].parent].used) ? home : -1;
}

static int HomeShipNow()
{
	return HomeShipIn(systemNow);
}

// THE MAP'S SUN for a system: the star that gives the most light where the map is as the clock starts (StarSystem::SunOf), where the map is the home
// ship's place when the level has one, so the star its parent goes round lights it, not the one the star system record's body is nearest
static int SunForTheMap(const StarSystem::System &system)
{
	int const home = HomeShipIn(system);

	if (home < 0)
	{
		return StarSystem::SunOf(system);
	}

	StarSystem::Way places[StarSystem::kMostBodies];
	int64_t const clock = StarSystem::ClockAt(system, 0);

	StarSystem::PlacesAt(system, clock, places);

	StarSystem::Way const eye = ShipRecord::HomeGroundAt(AvPxData_Ships()[(size_t)home], system, clock, places).eye;

	return StarSystem::SunOf(system, &eye);
}

// The map's own ways at this clock: the home ship's (ShipRecord::HomeGroundAt: up away from its belly, north its nose, east its right), else the body's
static StarSystem::Ground GroundNow(int64_t clock, const StarSystem::Way *places)
{
	int const home = HomeShipNow();

	return (home >= 0) ? ShipRecord::HomeGroundAt(AvPxData_Ships()[(size_t)home], systemNow, clock, places) : StarSystem::GroundAt(systemNow, clock, places);
}

// Every body on the map's sky at this clock (StarSystem::SkyFrom): from the home ship with none left out, else from the body the map stands on
static int SkyNow(int64_t clock, StarSystem::InTheSky *out, int room)
{
	StarSystem::Way places[StarSystem::kMostBodies];

	StarSystem::PlacesAt(systemNow, clock, places);
	return StarSystem::SkyFrom(systemNow, clock, places, GroundNow(clock, places), HomeShipNow() >= 0 ? -1 : systemNow.standsOn, out, room);
}

// Where the system's sun stands this moment, and every other body: from the system's clock (StarSystem::SkyFrom). A sun the eye would be
// inside is on no sky at all: it is taken as far under the horizon, a night
static void PlaceFromTheSystem()
{
	ULONGLONG const now = SkyClockNow();

	bool const starting = !systemStartedAt;   // the system's first frame: the log says the stars' light at load (below)

	if (!systemStartedAt)
	{
		systemStartedAt = now;
		systemSkyAt = 0;
		SunLight_SayOfTheSystem("sun: the star system's clock starts now");
	}

	// THE DEV-ONLY LINE OF THE CLOCK (-dev -renderskyclock): every 10 s of the machine's clock, asked before the early return below so a frame that works nothing out is counted too
	if (SkyClockLine::Due(SkyClockLine::Asked(), now, skyClockLoggedAt))
	{
		SunLight_SayTheSkyClock("every 10 s");
		skyClockLoggedAt = now;
	}

	if (systemSkyAt == now && systemSkyCount > 0)
	{
		return;
	}

	int64_t const clock = SystemClockAt(now);

	systemSkyAt = now;
	systemHours = StarSystem::HoursAt(systemNow, clock);
	systemSkyCount = SkyNow(clock, systemSky, StarSystem::kMostBodies);   // a black hole (its kind) is never a lamp: it lights nothing
	placeHeight = -90.0f;
	systemSunWidth = 0.0;
	systemSunCovered = 0.0;
	systemBodiesOverlap = false;

	// THE COVER IS THE DRAWN ONE (ruled 2026-12-08: "the light on the map follows the same drawn overlap"; eclipse_sums.h): every cover
	// below is measured with each star at the width it is drawn (DrawnWidthOf), so the share of a star's disc a body hides on the screen is
	// the share of its light taken, and its totality is when the drawn body covers its drawn disc
	StarSystem::InTheSky drawnSky[StarSystem::kMostBodies];

	for (int which = 0; which < systemSkyCount; which++)
	{
		drawnSky[which] = systemSky[which];
		drawnSky[which].width = CoverWidthOf(systemSky[which]);
		systemDrawnHalf[which] = drawnSky[which].width / 2.0;
	}

	// TWO BODIES ONE IN FRONT OF THE OTHER (2026-12-14; shaders/lightSkyBody.psh, A NEARER BODY HIDES A FARTHER ONE): whether the discs of any
	// two bodies the bodies' pass draws (every one but the sun, which is its own pass's; the pulsar too) meet on the screen, each at the width
	// it is drawn (DrawnWidthOf). While they do, the frame is copied after the sun's pass, so the nearer one hides the farther one by day too
	double drawnHalf[StarSystem::kMostBodies];

	for (int which = 0; which < systemSkyCount; which++)
	{
		drawnHalf[which] = DrawnWidthOf(systemSky[which]) / 2.0 * StarSystem::kDegree;
	}

	for (int one = 0; one < systemSkyCount && !systemBodiesOverlap; one++)
	{
		for (int other = one + 1; other < systemSkyCount && !systemBodiesOverlap; other++)
		{
			StarSystem::InTheSky const &a = systemSky[one];
			StarSystem::InTheSky const &b = systemSky[other];
			double const reach = drawnHalf[one] + drawnHalf[other];
			double const dot = a.way[0] * b.way[0] + a.way[1] * b.way[1] + a.way[2] * b.way[2];

			// a way or a width that is not a number meets nothing: every comparison with it is false
			systemBodiesOverlap = a.body != systemSun && b.body != systemSun && reach > 0.0 && acos(dot > 1.0 ? 1.0 : dot < -1.0 ? -1.0 : dot) < reach;
		}
	}

	for (int which = 0; which < systemSkyCount; which++)
	{
		if (systemSky[which].body == systemSun)
		{
			placeDirection = (float)systemSky[which].bearing;
			placeHeight = (float)systemSky[which].height;
			systemSunWidth = systemSky[which].width;

			// A BODY IN FRONT OF THE SUN DIMS THE MAP'S LIGHT BY THE PART IT COVERS (ruling 3, 2026-12-07): its share of the sun's disc as
			// drawn (above), from the same sums that place them (StarSystem::SunCovered). The light, the shadows with it, the sky's light on
			// the map and the glow round the sun take the part left (SunLight_ForThisFrame); and THE SKY DARKENS TOO (ruled 2026-12-08:
			// "Sky darkens too"): the level's own sky takes it as well (SunLight_SkyLeft)
			// and none under a black hole, which has no eclipse (EclipseSums::SunCoverShown)
			systemSunCovered = EclipseSums::SunCoverShown(StarSystem::SunCovered(drawnSky, systemSkyCount, which), SunLight_IsHole());
		}
	}

	// EACH STAR'S COVER, AND THE STARS' LIGHT LEFT (asked for 2026-12-08: "You eclipsed only of the two suns"; picked the same day:
	// "Giant covered, blue left"). Every star's own cover, by the same sums as the sun's (StarSystem::SunCovered measures any star's disc
	// against the bodies nearer than it), and the share of all the stars' light left: each star's light (the sun's 1, another's its share of
	// the sun's, SecondSun::ShareOf) while its rays reach the map (SunSums::DirectLeft), less the part covered. The level's sky goes by that
	// share (SunLight_SkyLeft), so a covered sun with another star still up dims the sky by the light lost, not all of it
	int sunEntry = -1;

	for (int which = 0; which < systemSkyCount; which++)
	{
		sunEntry = (systemSky[which].body == systemSun) ? which : sunEntry;
	}

	double lights[StarSystem::kMostBodies], covers[StarSystem::kMostBodies], lightLeft = 0.0;
	double outLights[StarSystem::kMostBodies], outCovers[StarSystem::kMostBodies];
	double const fullDecades = EclipseSums::StarsFullDecades();
	int colours[StarSystem::kMostBodies][3];
	int stars = 0;
	bool anyCovered = false;
	std::string shares;

	systemStarsBehind.clear();

	for (int which = 0; which < systemSkyCount; which++)
	{
		systemCovered[which] = 0.0;

		if (systemSky[which].kind != StarSystem::kStar)
		{
			continue;
		}

		// EACH STAR'S OWN COVER at the width it is drawn: the pulsar is 0 wide in drawnSky only as a coverer (CoverWidthOf), so a body in
		// front of it still takes its light. StarSystem::SunCovered never counts the star it measures as one of its coverers, so its own
		// drawn width goes back in for its own measure and comes out again after, and every other star still sees the pulsar 0 wide
		double const asCoverer = drawnSky[which].width;

		drawnSky[which].width = DrawnWidthOf(systemSky[which]);
		systemCovered[which] = (which == sunEntry) ? systemSunCovered : StarSystem::SunCovered(drawnSky, systemSkyCount, which);
		drawnSky[which].width = asCoverer;

		// THE MIXED LIGHT (asked for 2026-12-08: the map's colour as one star or the other is covered): each star's light on the map now
		// and its own colour, before the air (EclipseSums::StarsLightLeft)
		StarSystem::Body const &star = systemNow.bodies[systemSky[which].body];
		double const share = (which == sunEntry) ? 1.0 : (sunEntry >= 0) ? SecondSun::ShareOf(systemNow, systemSky[which], systemSky[sunEntry]) : 0.0;

		lights[stars] = share * (double)SunSums::DirectLeft((float)systemSky[which].height);
		covers[stars] = systemCovered[which];
		colours[stars][0] = star.red;
		colours[stars][1] = star.green;
		colours[stars][2] = star.blue;
		lightLeft += lights[stars] * (1.0 - systemCovered[which]);
		anyCovered = anyCovered || systemCovered[which] > 0.0;

		// THE NIGHT SKY'S STARS BEHIND A BODY (eclipse_sums.h): of the bodies nearer than this star, the one it is deepest behind
		// (EclipseSums::StarsOutDepth: its whole drawn disc behind), by drawn half-widths in degrees; the share of its light the stars' rule
		// counts as left goes in as a cover (1 - left), so the share left is weighed by each star's light as the eclipse's own is
		// (EclipseSums::StarsLightLeft)
		double const starHalf = DrawnWidthOf(systemSky[which]) / 2.0;
		double outDepth = -1.0;

		for (int body = 0; body < systemSkyCount; body++)
		{
			double const half = drawnSky[body].width / 2.0;

			if (body == which || !(systemSky[body].distanceKm < systemSky[which].distanceKm) || !(half > 0.0))
			{
				continue;
			}

			double const dot = (double)systemSky[body].way[0] * systemSky[which].way[0] + (double)systemSky[body].way[1] * systemSky[which].way[1]
				+ (double)systemSky[body].way[2] * systemSky[which].way[2];
			double const apart = acos(dot > 1.0 ? 1.0 : dot < -1.0 ? -1.0 : dot) / StarSystem::kDegree;
			double const depth = EclipseSums::StarsOutDepth(apart, starHalf, half);

			outDepth = (depth > outDepth) ? depth : outDepth;
		}

		// weighed by the dusk light the star still gives the sky (SunSums::Twilight), not its direct rays, which go 1.5 degrees under: so a
		// star setting while covered keeps the stars out through its dusk, with no dip as its rays go
		outLights[stars] = share * (double)SunSums::Twilight((float)systemSky[which].height);
		outCovers[stars] = 1.0 - EclipseSums::StarsOutLightLeft(outDepth, fullDecades);

		// THE PROBE (systemStarsBehind): of the nearer bodies, the one this star is deepest behind, by drawn half-widths in degrees: the
		// gap between their middles, how deep the star's nearest edge is inside the body's edge (under 0 while any of it shows), and
		// whether the star's drawn area is a tenth of the body's or less
		if (lights[stars] > 0.0 && systemStarsBehind.size() < 600)
		{
			double bestDepth = -1e9, bestHalf = 0.0, bestApart = 0.0;
			int best = -1;

			for (int body = 0; body < systemSkyCount; body++)
			{
				double const half = drawnSky[body].width / 2.0;

				if (body == which || !(systemSky[body].distanceKm < systemSky[which].distanceKm) || !(half > 0.0))
				{
					continue;
				}

				double const dot = (double)systemSky[body].way[0] * systemSky[which].way[0] + (double)systemSky[body].way[1] * systemSky[which].way[1]
					+ (double)systemSky[body].way[2] * systemSky[which].way[2];
				double const apart = acos(dot > 1.0 ? 1.0 : dot < -1.0 ? -1.0 : dot) / StarSystem::kDegree;
				double const depth = half - (apart + starHalf);

				if (depth > bestDepth)
				{
					bestDepth = depth;
					bestHalf = half;
					bestApart = apart;
					best = body;
				}
			}

			char words[200];

			if (best >= 0)
			{
				_snprintf_s(words, sizeof(words), _TRUNCATE, "%s%s %.0f%% covered, by %s: its half %.3f, the star's %.3f (area %.3f of it), apart %.3f, depth %.3f; counted %.3f radii, light left %.4f",
					systemStarsBehind.empty() ? "" : "; ", star.name, systemCovered[which] * 100.0, systemNow.bodies[systemSky[best].body].name, bestHalf,
					starHalf, (starHalf / bestHalf) * (starHalf / bestHalf), bestApart, bestDepth, outDepth, 1.0 - outCovers[stars]);
			}
			else
			{
				_snprintf_s(words, sizeof(words), _TRUNCATE, "%s%s: no nearer body", systemStarsBehind.empty() ? "" : "; ", star.name);
			}

			systemStarsBehind += words;
		}

		stars++;
	}

	EclipseSums::LightLeft const left = EclipseSums::StarsLightLeft(lights, covers, colours, stars);

	systemStarsLeft = left.share;
	systemStarsOutLeft = EclipseSums::StarsLightLeft(outLights, outCovers, colours, stars).share;

	// each star's share of the light on the map now, and their mixed colour with its brightest part at 255
	for (int which = 0; which < systemSkyCount; which++)
	{
		if (systemSky[which].kind == StarSystem::kStar)
		{
			double const share = (which == sunEntry) ? 1.0 : (sunEntry >= 0) ? SecondSun::ShareOf(systemNow, systemSky[which], systemSky[sunEntry]) : 0.0;
			double const lightNow = share * (double)SunSums::DirectLeft((float)systemSky[which].height) * (1.0 - systemCovered[which]);

			shares += std::string(shares.empty() ? "" : ", ") + systemNow.bodies[systemSky[which].body].name + " " +
					  std::to_string((int)((lightLeft > 0.0 ? lightNow / lightLeft : 0.0) * 100.0 + 0.5)) + "%";
		}
	}

	std::string const colour = (left.colour[0] + left.colour[1] + left.colour[2] > 0) ? std::to_string(left.colour[0]) + " " + std::to_string(left.colour[1]) +
		" " + std::to_string(left.colour[2]) : std::string("none");

	if (starting)
	{
		LogString("star system: at load, the stars' light on the map: " + shares + "; their mixed colour " + colour + " (each star's own colour by its light, "
				  "before the air, the brightest part at 255)");
	}

	// said in the log about once a second while anything covers a star, and once as all come clear again: the sun's line as before, then
	// each other star's cover and the share of all the stars' light left, which the sky takes
	static ULONGLONG coverSaidAt = 0;
	static bool wasCovered = false;

	if ((anyCovered && now - coverSaidAt >= 1000) || (wasCovered && !anyCovered))
	{
		std::string others;

		for (int which = 0; which < systemSkyCount; which++)
		{
			if (systemSky[which].kind == StarSystem::kStar && which != sunEntry)
			{
				others += std::string("; ") + systemNow.bodies[systemSky[which].body].name + " is " + std::to_string((int)(systemCovered[which] * 100.0 + 0.5))
						  + "% covered, so its light is " + std::to_string((int)((1.0 - systemCovered[which]) * 100.0 + 0.5)) + "%";
			}
		}

		coverSaidAt = now;
		LogString("star system: hour " + std::to_string((long long)systemHours) + "; the sun is " + std::to_string((int)(systemSunCovered * 100.0 + 0.5))
				  + "% covered by nearer bodies, so its light is " + std::to_string((int)((1.0 - systemSunCovered) * 100.0 + 0.5)) + "%" + others
				  + "; all the stars' light left " + std::to_string((int)(systemStarsLeft * 100.0 + 0.5)) + "%, and the sky keeps that share; the light on "
				  "the map now: " + shares + "; its mixed colour " + colour);
		wasCovered = anyCovered;
	}
}

// Brings the sun to where the running day has it this moment. It reads the machine's clock and keeps nothing between calls, so it can
// be asked any number of times a frame.
static void PlaceTheSunNow()
{
	// a level's star system says where its sun stands, before any day
	if (systemOn)
	{
		PlaceFromTheSystem();
		return;
	}

	if (daySeconds <= 0.0f)
	{
		return;
	}

	// The day's clock starts the first time the sun is asked for after the day was set going, which is the first frame of a level that
	// draws it: a day set going by a launch word must not run on while the level loads. A held day starts afresh every time it is asked.
	if (!dayStartedAt || dayHeld)
	{
		dayStartedAt = SkyClockNow();

		// said once for a day, not each time a look holds the day at its first minute (SunLight_HoldDay)
		if (!dayStartSaid)
		{
			dayStartSaid = true;
			LogString("sun: the running day's clock starts now");
		}
	}

	double const secondsGone = (double)(SkyClockNow() - dayStartedAt) / 1000.0;

	double const minutesGone = secondsGone * 1440.0 / (double)daySeconds;

	// The show keeps only the arc from dawn to dusk, and each arc has the next star and air
	if (showRuns)
	{
		double const arcLasts = (double)(SunSums::kShowArcEnds - SunSums::kShowArcStarts);
		int const arc = (int)(minutesGone / arcLasts) % SunSums::kShowSuns;

		if (arc != showArc)
		{
			showArc = arc;
			PutOnShowSun(arc);
		}

		dayMinutesNow = (double)SunSums::kShowArcStarts + fmod(minutesGone, arcLasts);
		SunSums::SunByTheClockExact(dayMinutesNow, dayLatitude, &placeDirection, &placeHeight);
		return;
	}

	dayMinutesNow = fmod(dayStartMinutes + minutesGone, 1440.0);
	SunSums::SunByTheClockExact(dayMinutesNow, dayLatitude, &placeDirection, &placeHeight);
}

// The sun's view the picture was made with, kept for every frame's pass
static float sunLines[12];
static float sunDeep = 1.0f;
static float sunAcross = 1.0f;

SunSums::Sun SunLight_Now()
{
	return sunNow;
}

void SunLight_Set(const SunSums::Sun &sun)
{
	sunNow = sun;
	placeDirection = (float)sun.direction;
	placeHeight = (float)sun.height;
}

// The air of the world being shown, and the sky's look it gave the last frame (sun_light.h, THE AIR OF A WORLD)
static int airNow = 0;
// THE AIR OF THE WORLD THE MAP STANDS ON (sun_light.h, SunSums::AirOfTheHome; added 2026-12-08 for the AvP port, a proof on the editor's
// line): the home body's own air while a star system is on and its home names one, -1 for none. It is kept apart from airNow, the level's
// own, so the sky kept and given back (ChoicesNow, PutChoices) is the level's as before; SunLight_SetSystem sets it, and any air asked for
// afterwards (SunLight_SetAir: the console's AIR) clears it, so the last word wins
static int homeAir = -1;

// The air the sky is drawn with: the home's while it is set, else the level's own; the show of suns keeps its own arcs' air
static int AirInUse()
{
	return (homeAir >= 0 && !showRuns) ? homeAir : airNow;
}

// Whether the launch words named the air (-renderair=, level_sky.h): then it wins over the home's, as it does over the level's own
static bool AirAskedByLaunchWords()
{
	for (std::string const &word : LevelSky_LaunchWordsTaken())
	{
		if (word == "-renderair=")
		{
			return true;
		}
	}

	return false;
}
static float skyLook[SunSums::kSkyLookNumbers] = { 0 };
// for the test probe (SunLight_StarLookWords): the star's own colour with its strength, before any air takes from it, and the light on the map the last
// frame gave (lightSun.psh c5 to c7)
static float probeOwnStar[3] = { 0 };
static float probeMapLight[3] = { 0 };
// the star's true width for the frame the sky's look was last made for, in times our sun's: its shadows' edges are as soft
static float shadowsWidth = 1.0f;

// How thick the lattice is, under 0 for "none asked for" (then as thick as the star needs, ThicknessNow below), and whether it is the
// mirror kind (sun_light.h, HOW THICK A LATTICE IS)
static float latticeThick = -1.0f;
static bool latticeMirror = false;
static SunSums::Air airShown;

void SunLight_SetLattice(int hundredths)
{
	latticeThick = (hundredths < 0) ? -1.0f : SunSums::HeldThickness((float)hundredths / 100.0f);
}

void SunLight_SetLatticeMirror(bool mirror)
{
	latticeMirror = mirror;
}

static float StarWidthNow();

// The lattice's thickness for the sums. When none was asked for, a compound's lattice is as thick as its cargo can bear (bears,
// sun_light.h, WHAT A CARGO DOES BESIDES ITS COLOUR). Any other, an element's, is as thick as its star needs (ruled 2026-12-06: how
// thick a lattice has to be is worked out here, not picked by the player): 2 for a star that is only a point in a bare sky, the hot
// ones and the pulsar, whose world then sits ten times closer, and 1 for every other. LATTICE OFF's answer and help say this, and
// view_switches_test ties them to this function's three ways out, so a new one fails there until the words are looked at again.
static float ThicknessNow()
{
	if (latticeThick >= 0.0f)
	{
		return latticeThick;
	}

	// a compound cargo has the thickness its lattice can bear (sun_light.h, WHAT A CARGO DOES BESIDES ITS COLOUR)
	float const bears = SunSums::EffectsOf(SunSums::AirOf(AirInUse()).name).bears;

	if (bears > 0.0f)
	{
		return SunSums::HeldThickness(bears);
	}

	return (StarWidthNow() < SunSums::kPinpointUnder) ? 2.0f : 1.0f;
}

// How big the CDSE-QDOT lattice's dots are, 0 to SunSums::kLargestDots, or -1 for none asked for: the lattice's own colours (sun_light.h,
// DOTS THAT TUNE A SKY)
static int dotsNow = -1;

void SunLight_SetDots(int dots)
{
	dotsNow = SunSums::HeldDots(dots);
}

// how much of the level's own sky is left (sun_light.h, SunLight_SetSkyLeft)
static float skyLeft = 1.0f;

void SunLight_SetSkyLeft(float share)
{
	// written so a share that is not a number gets 1
	skyLeft = (share >= 0.0f && share <= 1.0f) ? share : 1.0f;
}

float SunLight_SkyLeft()
{
	// THE SKY DARKENS TOO (ruled 2026-12-08: "Sky darkens too", for a body in front of a star system's sun): the share times the share of
	// all the stars' light left uncovered (systemStarsLeft, PlaceFromTheSystem; 1 with no star system on). With one sun, at full cover the
	// level's sky goes dark, as in a real total eclipse; with a second star still up, it dims by the light lost. The stars come out only
	// once the star is whole behind a body, all of them 10% of its radius further in (SunLight_StarsShow, since 2026-12-14)
	return skyLeft * (float)systemStarsLeft;
}

// Whether the star is a black hole (sun_light.h, A BLACK HOLE FOR A SUN; added 2026-12-06 for the AvP port)
static bool holeAsked = false;
// LAYOUT 3 (2026-12-08): the black hole asked by the star system's record (its sun of kind kBlackHole), not by the level's own sun record: given back
// when a system without one is put on, and never when the level's own sun record asked for it (SunLight_SetHole takes it as its own)
static bool holeByRecord = false;

// The light on the clouds under a black hole, red green blue, 0 to 255 each (sun_light.h, THE CLOUDS UNDER A BLACK HOLE): made each frame
// with the sky's look (SunLight_ForThisFrame), given by SunLight_CloudLight
static int holeCloudLight[3] = { 0, 0, 0 };

float SunLight_CloudsLeft()
{
	// covered: dimmed by the light the covers leave, back up to none taken as the stars come out (sun_light.h, THE SKY'S CLOUDS IN A DAY
	// ECLIPSE). StarsShow is 1 at night, under a hole and under a dim star, and 0 by day with no eclipse, so those are as they were
	float const shown = SunLight_StarsShow();
	float const covers = (float)systemStarsLeft;

	return skyLeft * (covers + (1.0f - covers) * shown);
}

// The share of the air's own colour left in the sky: the star's share (less what a body in front of the sun covers: SunLight_SkyLeft),
// but none at all at a quarter or less. A tenth of an orange
// sky is still a brown one behind the stars (asked: "why is the background brown and not black?"), and that little light is a night.
// Under a black hole it is always night, whatever the share: a hole gives no light (ruled 2026-12-06, "blackholes light up nothing")
static float AirColourLeft()
{
	// under a lone pulsar sun, only its flash (PulsarSunFlashNow): a night between flashes, and when its beams miss this world
	if (systemOn && pulsarIsSun)
	{
		return PulsarSunFlashNow();
	}

	// the night rule (a quarter or less is a night) is the star's share's, as the level or a launch word set it; what a body in front of a
	// star system's sun takes darkens it smoothly, with no flip (ruled 2026-12-08, of an eclipse: "Smooth fade")
	return (!holeAsked && skyLeft > 0.25f) ? SunLight_SkyLeft() : 0.0f;
}

// THE AIR A SHIP SEES ITS SKY THROUGH: NONE (A SHIP AS THE HOME HAS NO HORIZON: no ground and no air). A ship's sky fill is black already (SkyFillWithShare); the
// star it sees, the light the map gets from it and the other stars' light on the map come through no shield, no haze and no reddening either, whatever air
// the record's own home body has (AirInUse), a world the ship goes round and is not in
static SunSums::Air const &VacuumAir()
{
	static SunSums::Air const vacuum = { "VACUUM", { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { -1, 0, 0 }, 0.0f };

	return vacuum;
}

const SunSums::Air &SunLight_AirNow()
{
	if (HomeShipNow() >= 0)
	{
		return VacuumAir();
	}

	// the dots' colour first, so the thickness then works on it as on any lattice's own colours: at thickness 0, no lattice, the sky
	// is Earth's whatever the dots (sun_light.h, DOTS THAT TUNE A SKY)
	SunSums::Air tuned;

	SunSums::AirWithDots(SunSums::AirOf(AirInUse()), dotsNow, &tuned);
	SunSums::AirAtThickness(tuned, ThicknessNow(), latticeMirror, &airShown);
	return airShown;
}

void SunLight_SetAir(int which)
{
	airNow = (which < 0 || which >= SunSums::kAirs) ? 0 : which;
	homeAir = -1;
}

// How much of the cargo's effects show now (SunSums::CargoShows)
static float CargoShows()
{
	return SunSums::CargoShows(SunSums::AirIsALattice(SunSums::AirOf(AirInUse())), latticeMirror, ThicknessNow());
}

// The sky's colour this frame with share: the share of the air's own colour left (SunLight_SkyFill gives AirColourLeft, the clouds their
// own, SunLight_CloudLight). Under a lone pulsar sun the share is its held flash instead, whatever is given
static void SkyFillWithShare(int *sky, float share)
{
	// FROM A SHIP THERE IS NO AIR (asked that day: space with an atmosphere after Set home on the ship): the sky's fill is the day sky of the air of the record's own
	// home body (AirInUse), a planet the ship is not on; a ship's sky is black, whatever that planet's air was set to
	if (HomeShipNow() >= 0)
	{
		sky[0] = sky[1] = sky[2] = 0;
		return;
	}

	SunSums::CargoEffects const &does = SunSums::EffectsOf(SunSums::AirOf(AirInUse()).name);

	// under a lone pulsar sun the flash lights the air in its own colour wherever the pulsar stands: a high sun's sky, times the flash below
	SunSums::SkyWithCargo(sunNow, (systemOn && pulsarIsSun) ? 90.0f : SunLight_HeightNow(), SunLight_AirNow(), does, CargoShows(), sky);

	// under a pulsar the whole sky flashes with it; a cargo with an afterglow holds each flash and fades in its own time
	// (sun_light.h, A GLOW THAT EACH FLASH REINFORCES). Under a lone pulsar sun the flash is its beams' on the air (AirColourLeft),
	// held the same way since 2026-12-14 (asked that day, of the glowing airs: "glow longer"), so a glowing air keeps glowing between
	// two sweeps of the beams; an air with no afterglow just follows the flash, as before
	static float glowHeld = 1.0f;
	static ULONGLONG glowAt = 0;
	ULONGLONG const now = SkyClockNow();
	bool const lonePulsar = systemOn && pulsarIsSun;

	glowHeld = SunSums::GlowHeld(glowHeld, lonePulsar ? AirColourLeft() : SunLight_PulseNow(), (float)(now - glowAt) / 1000.0f,
		does.afterglow * CargoShows());
	glowAt = now;

	for (int colour = 0; colour < 3; colour++)
	{
		// and under a star left a share of its light, the same share of the sky (sun_light.h, SunLight_SetSkyLeft); under a lone
		// pulsar the held flash above is that share
		sky[colour] = (int)((float)sky[colour] * glowHeld * (lonePulsar ? 1.0f : share));
	}
}

void SunLight_SkyFill(int *sky)
{
	SkyFillWithShare(sky, AirColourLeft());
}

// The light the clouds were last given, for the probe (SunLight_CloudLightWords)
static int cloudLightGiven[3] = { 0, 0, 0 };
static bool cloudLightFromHole = false;
static int cloudStrengthGiven = StarSystem::kCloudsAsNow;

void SunLight_CloudLight(int *light)
{
	cloudLightFromHole = holeAsked;

	if (holeAsked)
	{
		// under a black hole its sky is black (AirColourLeft): the clouds are seen in its gas's glow (sun_light.h, THE CLOUDS UNDER A BLACK HOLE)
		for (int colour = 0; colour < 3; colour++)
		{
			light[colour] = holeCloudLight[colour];
		}
	}
	else
	{
		// THE CLOUDS IN A DAY ECLIPSE, DIM (sun_light.h): the sky's colour as the star leaves it, but a body in front of it takes from the
		// clouds only down to kEclipseCloudsLeast. The sky's own share (AirColourLeft) is 0 when the star is all covered, and clouds in that
		// colour were none; the night rule (a quarter or less of the star's light is a night) stays the sky's
		SkyFillWithShare(light, (skyLeft > 0.25f) ? skyLeft * SunSums::CloudsInAnEclipse((float)systemStarsLeft) : 0.0f);
	}

	// THE CLOUD STRENGTH (star_system.h, kCloudsAsNow): the home's own, a planet's or a moon's in a star system; as before (100) with none.
	// Applied last, to whatever lit them, each colour kept to 255. Read as a whole number, so 0 to 1,000 times 255 never overflows
	int const strength = (systemOn && systemNow.standsOn >= 0 && systemNow.standsOn < systemNow.count && HomeShipNow() < 0)
		? systemNow.bodies[systemNow.standsOn].cloudStrength : StarSystem::kCloudsAsNow;
	int const kept = (strength < 0) ? 0 : (strength > StarSystem::kMostCloudStrength) ? StarSystem::kMostCloudStrength : strength;

	for (int colour = 0; colour < 3; colour++)
	{
		int const lit = (light[colour] < 0) ? 0 : light[colour] * kept / StarSystem::kCloudsAsNow;

		light[colour] = (lit > 255) ? 255 : lit;
		cloudLightGiven[colour] = light[colour];
	}

	cloudStrengthGiven = kept;
}

char const *SunLight_CloudLightWords()
{
	static char words[96];

	_snprintf_s(words, sizeof(words), _TRUNCATE, "from the %s %d %d %d, strength %d", cloudLightFromHole ? "hole's gas" : "sky", cloudLightGiven[0],
		cloudLightGiven[1], cloudLightGiven[2], cloudStrengthGiven);
	return words;
}

const float *SunLight_SkyLook()
{
	return skyLook;
}

// How many times a minute the star turns, 0 for a star that doesn't flash (sun_light.h, A PULSAR FOR A SUN)
static int pulsarTurns = 0;

void SunLight_SetPulsar(int turnsAMinute)
{
	pulsarTurns = SunSums::ClampPulsarTurns(turnsAMinute);

	// a star is a pulsar or a black hole, never both: a pulsar ends the black hole
	if (pulsarTurns > 0)
	{
		holeAsked = false;
	}
}

void SunLight_SetHole(bool hole)
{
	holeAsked = hole;
	holeByRecord = false;   // the level's own sun record's from now on

	// and a black hole stops a pulsar's flashing
	if (hole)
	{
		pulsarTurns = 0;
	}
}

bool SunLight_IsHole()
{
	return holeAsked;
}

// How far through its turn the pulsar is, 0 to 1, by the machine's own clock. Only asked while there is a pulsar.
static float PulsarTurnedNow()
{
	ULONGLONG const oneTurn = 60000 / (ULONGLONG)((pulsarTurns > 0) ? pulsarTurns : 1);

	return (float)(SkyClockNow() % oneTurn) / (float)oneTurn;
}

static int jetsLook = 1;

void SunLight_SetJetsLook(int which)
{
	jetsLook = (which == 2) ? 2 : 1;
}

// Which kind of bank the clouds in a lattice are drawn with: 1 the game's picture, 2 made in the shader (sun_light.h, SunLight_SetBanksLook)
static int banksLook = 1;

void SunLight_SetBanksLook(int which)
{
	banksLook = (which == 2) ? 2 : 1;
}

float SunLight_PulseNow()
{
	if (pulsarTurns <= 0)
	{
		return 1.0f;
	}

	return SunSums::PulseAt(PulsarTurnedNow());
}

bool SunLight_IsOn()
{
	return sunNow.strength > 0;
}

float SunLight_HeightNow()
{
	PlaceTheSunNow();
	return placeHeight;
}

void SunLight_WayNow(float *way)
{
	PlaceTheSunNow();
	SunSums::WayToSun(placeDirection, placeHeight, way);
}

// THE MIDDLE A STAR SYSTEM GOES ROUND (sun_light.h): the system's own sums at this frame's clock, the same the sky is drawn from
// (StarSystem::PlacesAt and GroundAt): the way from the eye to the system's middle, in the world
bool SunLight_WayToSystemMiddle(float *way)
{
	if (!systemOn)
	{
		return false;
	}

	PlaceTheSunNow();

	int64_t const clock = SystemClockAt(SkyClockNow());   // the one clock the sky is drawn at (held or moved on, for the editor's Sky Map)
	StarSystem::Way places[StarSystem::kMostBodies];

	StarSystem::PlacesAt(systemNow, clock, places);

	StarSystem::Ground const ground = GroundNow(clock, places);   // the home ship's when the level has one (HomeShipNow)
	StarSystem::Way const toMiddle = StarSystem::Minus({ 0.0, 0.0, 0.0 }, ground.eye);
	double const length = StarSystem::Length(toMiddle);

	if (!(length > 0.0))
	{
		return false;
	}

	StarSystem::InTheWorld(ground, StarSystem::Times(toMiddle, 1.0 / length), way);
	return true;
}

void SunLight_WayToSystemMiddle_Check(const float *aim, char *line, int room)
{
	float middle[3];

	if (!line || room <= 0)
	{
		return;
	}

	line[0] = 0;

	if (!SunLight_WayToSystemMiddle(middle))
	{
		_snprintf(line, room - 1, "no star system is on");
		line[room - 1] = 0;
		return;
	}

	auto apart = [](const float *a, const float *b)
	{
		double const dot = (double)a[0] * b[0] + (double)a[1] * b[1] + (double)a[2] * b[2];

		return acos(dot > 1.0 ? 1.0 : dot < -1.0 ? -1.0 : dot) / StarSystem::kDegree;
	};

	int used = _snprintf(line, room - 1, "the aim %.2f degrees off the middle", apart(aim, middle));
	double fromMiddle[2] = { 0.0, 0.0 };
	int stars = 0;

	for (int which = 0; which < systemSkyCount && used >= 0 && used < room - 1; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];

		if (sky.kind != StarSystem::kStar)
		{
			continue;
		}

		double const off = apart(sky.way, middle);
		int const more = _snprintf(line + used, room - 1 - used, "; %s %.2f from the middle, %.2f from the aim", systemNow.bodies[sky.body].name, off,
			apart(sky.way, aim));

		used = (more < 0) ? room - 1 : used + more;
		fromMiddle[(stars < 2) ? stars : 1] = off;
		stars++;
	}

	if (stars == 2 && used >= 0 && used < room - 1 && fromMiddle[0] + fromMiddle[1] > 0.0)
	{
		_snprintf(line + used, room - 1 - used, "; the first's share of the two from the middle %.3f", fromMiddle[0] / (fromMiddle[0] + fromMiddle[1]));
	}

	line[room - 1] = 0;
}

bool SunLight_LightsNow()
{
	// from a ship the star is drawn at every height (THE STAR FROM A SHIP, sun_light.h), so the pass runs for the sky there at night too; the map
	// still gets no light from it then (SunLight_ForThisFrame)
	return SunLight_IsOn() && (SunLight_HeightNow() > -SunSums::kTwilightEnds || HomeShipNow() >= 0);
}

// How much of the stars a lone pulsar sun's full flash hides (SunLight_StarsShow): half, the pick relayed 2026-12-14 ("Half stay")
static float const kPulsarFlashHidesStars = 0.5f;

// THE NIGHT SKY'S LIGHT this moment, for what shows only by night: the stars (SunLight_StarsShow) and the aurora (AuroraShow), one sum for
// both. Until 2026-12-14 each kept its own copy, and the aurora's had no lone pulsar sun in it, so under one the aurora and the shield's
// threads never showed (its height counted as day). -1 for a night at any hour; else the light in the sky, 0 (night) to 1 (day):
//   - a night with no sun, and under a black hole, which gives no light at all (ruled 2026-12-06): the stars are out round it at every hour;
//   - under a lone pulsar sun, the light is its beams' flash on the air, and nothing between flashes;
//   - a night under a star whose own share (as the level or a launch word set it, SunLight_SetSkyLeft) is a quarter or less: that little
//     light is a night, as it was before the fade (the 12-06 look: a dim star, a pulsar, -rendersunshare=10);
//   - else the dusk's light at the sun's height times the stars' light left by the covers that count for the stars.
static double NightSkyLight()
{
	if (holeAsked || !SunLight_IsOn())
	{
		return -1.0;
	}

	if (systemOn && pulsarIsSun)
	{
		return (double)PulsarSunFlashNow();
	}

	if (!(skyLeft > 0.25f))
	{
		return -1.0;
	}

	return (double)SunSums::Twilight(SunLight_HeightNow()) * systemStarsOutLeft;
}

float SunLight_StarsShow()
{
	double const light = NightSkyLight();

	// all of them on a night at any hour (NightSkyLight)
	if (light < 0.0)
	{
		return 1.0f;
	}

	// and round a lone pulsar sun, and half of them still while a flash of its beams lights the air (changed 2026-12-14, the pick relayed that
	// day: "Half stay"; it was none at a full flash)
	if (systemOn && pulsarIsSun)
	{
		return 1.0f - kPulsarFlashHidesStars * (float)light;   // light is the flash here (NightSkyLight)
	}

	// else by the one sum (eclipse_sums.h THE NIGHT SKY'S STARS COME OUT): as much of the stars as the light in the sky leaves
	// (StarsShownFor): none by day, all of them 3 degrees under, and in the day from a star whole behind a body, all of them 10% of its
	// radius further in. Until 2026-12-14 they came out at a step 3 degrees under, and at any cover that left a quarter of the light, so
	// they came out while a crescent of the sun still showed
	return (float)EclipseSums::StarsShownFor(light, EclipseSums::StarsFullDecades());
}

float SunLight_StarsThroughTheAir()
{
	// none on a level with no star system, whose night is as it always was
	if (!systemOn)
	{
		return 1.0f;
	}

	// all of them from a ship: it has no air round it to dim them, whatever air the record's own home body has (AirInUse)
	if (HomeShipNow() >= 0)
	{
		return 1.0f;
	}

	// none under a home that names no air of its own (the editor's VACUUM, airKind 0; StarSystem::Read holds standsOn to one of the bodies),
	// unless the launch words named one: there is no air to dim them (the lead's answer, 2026-12-14, from the words asked: "if the planet doesn't
	// have a thick atmosphere I want to see the stars"). Its sky is still drawn with the level's own air (AirOfTheHome), a known limit
	if (systemNow.bodies[systemNow.standsOn].airKind == 0 && !AirAskedByLaunchWords())
	{
		return 1.0f;
	}

	// else the air the sky is drawn with (AirInUse: the home's, or a launch word's), so the stars dim by the air the player sees them through
	return SunSums::StarsThroughTheAir(SunSums::AirOf(AirInUse()));
}

char const *SunLight_PulsarSunWords()
{
	static char words[300];

	if (!systemOn || !pulsarIsSun || systemPulsar < 0)
	{
		return "no pulsar sun";
	}

	StarSystem::Body const &pulsar = systemNow.bodies[systemPulsar];
	float const lean = (float)pulsar.axisTilt / 100.0f;

	_snprintf_s(words, sizeof(words), _TRUNCATE, "%.*s is the sun, turning %d a minute: lean %.2f, sweeps %.2f; its light on the map none; the air's flash now %.3f, the stars shown %.3f",
		(int)strnlen(pulsar.name, sizeof(pulsar.name)), pulsar.name, systemPulsarTurns, (double)lean, (double)SunSums::BeamDirectness(lean),
		(double)PulsarSunFlashNow(), (double)SunLight_StarsShow());
	return words;
}

char const *SunLight_StarsOutWords()
{
	static char words[900];
	float const height = SunLight_IsOn() ? SunLight_HeightNow() : -90.0f;

	_snprintf_s(words, sizeof(words), _TRUNCATE, "shown %.3f, the air lets %.4f through; height %.2f, dusk light %.4f; stars' light left %.4f, as the stars count it %.4f, sky left %.4f; %s",
		SunLight_StarsShow(), SunLight_StarsThroughTheAir(), height, SunSums::Twilight(height), systemStarsLeft, systemStarsOutLeft, SunLight_SkyLeft(),
		systemStarsBehind.empty() ? "no star's light reaches the map" : systemStarsBehind.c_str());
	return words;
}

char const *SunLight_StarLookWords()
{
	static char words[420];

	// the numbers the last frame gave the sun pass for the star's sky look (skyLook, lightSun.psh): c20 the lattice's thickness, c21 to c23 what
	// its cargo does besides its colour, then the disc's colour (c12) and the glow's (c8), which a lattice dims (a mirror one takes the disc away).
	// Then, in whole hundredths (a scene compares whole numbers): ownh the star's own colour with its strength, no air taken from it; disch and
	// glowh those two again; maph the light the map was given; starsh the share of the stars the air lets through
	auto const hundredths = [](float number) { return (int)floorf(number * 100.0f + 0.5f); };

	_snprintf_s(words, sizeof(words), _TRUNCATE,
		"lattice thickness %.2f, iridescence %.2f, sparkle %.2f, across the sky %.2f; disc %.2f %.2f %.2f, glow %.2f %.2f %.2f; hundredths: ownh %d %d %d, disch %d %d %d, glowh %d %d %d, maph %d %d %d, starsh %d",
		(double)skyLook[20], (double)skyLook[21], (double)skyLook[22], (double)skyLook[23], (double)skyLook[12], (double)skyLook[13], (double)skyLook[14],
		(double)skyLook[8], (double)skyLook[9], (double)skyLook[10],
		hundredths(probeOwnStar[0]), hundredths(probeOwnStar[1]), hundredths(probeOwnStar[2]), hundredths(skyLook[12]), hundredths(skyLook[13]), hundredths(skyLook[14]),
		hundredths(skyLook[8]), hundredths(skyLook[9]), hundredths(skyLook[10]), hundredths(probeMapLight[0]), hundredths(probeMapLight[1]), hundredths(probeMapLight[2]),
		hundredths(SunLight_StarsThroughTheAir()));
	return words;
}

bool SunLight_HidesTheStars()
{
	// a star left a quarter of its light or less (SunLight_SetSkyLeft) is no day: the level's stars come out round it, as much as
	// SunLight_StarsShow says
	return SunLight_StarsShow() <= 0.0f;
}

void SunLight_RunDay(float secondsADay, int latitude, int startMinutes)
{
	// stopping leaves the sun where the day had brought it
	PlaceTheSunNow();

	// never shorter than the shortest day, and 0 (stopped) for none (sun_light.h, THE SHORTEST DAY; changed 2026-12-06 for the AvP port)
	daySeconds = SunSums::HeldDaySeconds(secondsADay);
	dayLatitude = latitude;
	dayStartMinutes = (double)startMinutes;
	dayStartedAt = 0;
	dayStartSaid = false;

	// a day set going by hand ends a show
	showRuns = false;
	showArc = -1;
}

// Gives the sun, the air and the pulsar's turning of one of the show's arcs, and says its name
static void PutOnShowSun(int which)
{
	SunSums::ShowSun const &show = SunSums::ShowSunNumber(which);

	bool const pulsar = show.star == SunSums::kShowPulsar;
	SunSums::Star const &star = SunSums::StarNumber(pulsar ? 0 : show.star);

	sunNow.red = pulsar ? SunSums::kPulsarRed : star.red;
	sunNow.green = pulsar ? SunSums::kPulsarGreen : star.green;
	sunNow.blue = pulsar ? SunSums::kPulsarBlue : star.blue;

	// through the one place that holds the flashes under their limit
	SunLight_SetPulsar(show.pulsarTurns);

	// every arc of the show is a star, never a black hole
	SunLight_SetHole(false);

	for (int air = 0; air < SunSums::kAirs; air++)
	{
		if (strcmp(SunSums::AirOf(air).name, show.air) == 0)
		{
			airNow = air;
		}
	}

	LogString(std::string("sun: the show: ") + show.name);
}

void SunLight_RunShow(float secondsADay)
{
	if (secondsADay <= 0.0f)
	{
		SunLight_RunDay(0.0f, dayLatitude, 0);
		return;
	}

	if (!SunLight_IsOn())
	{
		SunLight_Set(SunSums::HumanSun());
	}

	SunLight_RunDay(secondsADay, 32, SunSums::kShowArcStarts);
	showRuns = true;
}

const char *SunLight_ShowName()
{
	return (showRuns && showArc >= 0) ? SunSums::ShowSunNumber(showArc).name : 0;
}

bool SunLight_ShowRuns()
{
	return showRuns;
}

// How wide the star's disc is in the sky, in times our sun's (sun_light.h, HOW BIG A STAR LOOKS): a named star's own width, known by
// its colour; nothing for a pulsar, which is a point; a black hole's given width (SunSums::kHoleWidth); and our sun's for a colour
// that is no named star's.
static float StarWidthNow()
{
	// a black hole has no width of its own, so it is given one (sun_light.h, A BLACK HOLE FOR A SUN); in a star system, by how wide its
	// record's size looks from the map (SunSums::HoleWidthInASystem: twice as far, half as big)
	if (holeAsked)
	{
		if (systemOn)
		{
			PlaceTheSunNow();
			return SunSums::HoleWidthInASystem(systemSunWidth);
		}

		return SunSums::kHoleWidth;
	}

	// any star that flashes is a pulsar, whatever colour it was given
	if (pulsarTurns > 0)
	{
		return 0.0f;
	}

	// a star system's sun is as wide as it looks from the map, in times our sun's (star_system.h)
	if (systemOn)
	{
		PlaceTheSunNow();
		return (float)(systemSunWidth / StarSystem::kOurSunDegrees);
	}

	for (int which = 0; which < SunSums::kStars; which++)
	{
		SunSums::Star const &named = SunSums::StarNumber(which);

		if (named.red == sunNow.red && named.green == sunNow.green && named.blue == sunNow.blue)
		{
			return named.width;
		}
	}

	return 1.0f;
}

static bool labelShown = false;
static bool labelNeverShown = false;   // Added 2026-12-08 for the AvP port: SunLight_NeverShowLabel, for a tool that must never show it

void SunLight_ShowLabel(bool shown)
{
	labelShown = shown;
}

void SunLight_NeverShowLabel()
{
	labelNeverShown = true;
	labelShown = false;
}

const char *SunLight_Label()
{
	static char label[240];
	char star[60];
	float bareAway = 0.0f;       // how far a bare world sits from this star, in times our distance from the sun; 0 for a star with no name
	float acrossKm = 0.0f;

	if (labelNeverShown || !labelShown || !SunLight_IsOn())
	{
		return 0;
	}

	// the star by its name if its colour is a named one, or else by its colour's three numbers
	_snprintf(star, sizeof(star) - 1, "%d %d %d", sunNow.red, sunNow.green, sunNow.blue);
	star[sizeof(star) - 1] = 0;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		SunSums::Star const &named = SunSums::StarNumber(which);

		if (named.red == sunNow.red && named.green == sunNow.green && named.blue == sunNow.blue)
		{
			_snprintf(star, sizeof(star) - 1, "%s", named.name);
			star[sizeof(star) - 1] = 0;
			bareAway = SunSums::StarAway(which);
			acrossKm = SunSums::StarAcrossKm(named.width, bareAway);
		}
	}

	// any star that flashes is a pulsar, whatever colour it was given
	if (pulsarTurns > 0)
	{
		_snprintf(star, sizeof(star) - 1, "A PULSAR");
		star[sizeof(star) - 1] = 0;
		bareAway = SunSums::kPulsarAway;
		acrossKm = SunSums::kPulsarAcrossKm;
	}

	// a black hole, whatever colour it was given: the huge one, the one shown (sun_light.h, A BLACK HOLE). How wide it is, is its
	// shadow's width, the black that no light comes back out of
	if (holeAsked)
	{
		SunSums::Hole const &hole = SunSums::HoleOf(SunSums::kHugeHole);

		_snprintf(star, sizeof(star) - 1, "%s", hole.name);
		star[sizeof(star) - 1] = 0;
		bareAway = hole.away;
		acrossKm = SunSums::HoleShadowAcrossKm(hole);
	}

	// an air whose shield takes some of the star's light is one of the made-up lattices (sun_light.h, THE LATTICE)
	SunSums::Air const &air = SunSums::AirOf(AirInUse());
	bool const lattice = SunSums::AirIsALattice(air);
	char flashes[40] = "";

	// the label is drawn at twice the font and only if its widest line fits the screen, so its words are kept short: the turns a
	// minute, and the lattice's thickness, are said in as few words as are clear (shortened 2026-12-06 for the longest compound names)
	if (pulsarTurns > 0)
	{
		_snprintf(flashes, sizeof(flashes) - 1, ", %d A MINUTE", pulsarTurns);
		flashes[sizeof(flashes) - 1] = 0;
	}

	char thickness[48] = "";

	if (lattice && latticeMirror)
	{
		_snprintf(thickness, sizeof(thickness) - 1, " MIRROR, NO DISC");
	}
	else if (lattice)
	{
		// the thickness asked for, or with none asked the one the cargo bears or the star needs
		float const thick = ThicknessNow();
		// in tenths, with whole numbers only, so the machine's own way of writing a decimal does not come into it
		int const closerTenths = (int)(SunSums::CloserUnderThickness(thick) * 10.0f + 0.5f);

		_snprintf(thickness, sizeof(thickness) - 1, " THICK %d, %d.%dX CLOSER", (int)(thick * 100.0f + 0.5f), closerTenths / 10, closerTenths % 10);
	}

	thickness[sizeof(thickness) - 1] = 0;
	// the second line, for a star with a name: how far away and how wide, in kilometres, each a number times a power of ten, and round a
	// black hole how fast time runs on the world. Whole numbers only, so the machine's own way of writing a decimal does not come into it.
	char sizes[80] = "";

	if (bareAway > 0.0f)
	{
		int away = 0;
		int awayPower = 0;
		int across = 0;
		int acrossPower = 0;
		float const closer = lattice ? SunSums::CloserUnderThickness(ThicknessNow()) : 1.0f;
		char clocks[32] = "";

		// round a black hole, how fast a clock on the world runs against one far away, in hundredths (sun_light.h, A BLACK HOLE,
		// CLOCKS): 1.00 for a bare world, down to 0.87 under a lattice of thickness 3
		if (holeAsked)
		{
			int const clockHundredths = (int)(SunSums::HoleClockRateAt(SunSums::HoleOf(SunSums::kHugeHole), closer) * 100.0f + 0.5f);

			_snprintf(clocks, sizeof(clocks) - 1, ", TIME RUNS %d.%02dX", clockHundredths / 100, clockHundredths % 100);
			clocks[sizeof(clocks) - 1] = 0;
		}

		SunSums::InPowersOfTen(SunSums::StarAwayKm(bareAway, closer), &away, &awayPower);
		SunSums::InPowersOfTen(acrossKm, &across, &acrossPower);
		_snprintf(sizes, sizeof(sizes) - 1, "\n%d.%d X 10^%d KM AWAY, %d.%d X 10^%d KM DIAMETER%s", away / 10, away % 10, awayPower, across / 10,
			across % 10, acrossPower, clocks);
		sizes[sizeof(sizes) - 1] = 0;
	}

	_snprintf(label, sizeof(label) - 1, "STAR: %s%s   %s: %s%s%s%s", star, flashes, lattice ? "UPPER ATMOSPHERE" : "AIR", air.name, lattice ? " LATTICE" : "", thickness, sizes);
	label[sizeof(label) - 1] = 0;
	return label;
}

void SunLight_HoldDay(bool held)
{
	dayHeld = held;
}

bool SunLight_DayIsRunning()
{
	return daySeconds > 0.0f;
}

void SunLight_SetSystem(const StarSystem::System *system)
{
	// THE DEV-ONLY LINE OF THE CLOCK (-dev -renderskyclock): the system on now, as it is taken off (a call that puts none on is the level's unload)
	if (system == nullptr || systemOn)
	{
		SunLight_SayTheSkyClock(system ? "taken off by the next put-on" : "unload");
	}

	skyClockLoggedAt = 0;

	// THE EDITOR'S ASK (star_clock_keep.h, SK-5): when the editor has asked that this set keep the clock, and a system was on, its clock and hold are read here, before they are zeroed; the ask is ended by the set that puts a system on, kept or not (an unload, SetSystem(0), leaves it standing and remembers what it found on).
	// They are put back at the end only if the system put on is the same one
	StarClockKeep::Memory const keep = StarClockKeep::Take(systemOn, systemNow, systemOn && StarClockKeep::Asked() ? SunLight_SystemClockNow() : 0, systemClockHeld, system != nullptr);

	systemOn = false;
	systemSkyCount = 0;
	systemStartedAt = 0;
	systemClockAdded = 0;
	systemClockHeld = false;
	systemClockHeldAt = 0;
	systemSunCovered = 0.0;
	systemBodiesOverlap = false;
	systemStarsLeft = 1.0;
	systemStarsOutLeft = 1.0;
	systemPulsar = -1;
	pulsarIsSun = false;
	homeAir = -1;

	if (!system || SunForTheMap(*system) < 0)
	{
		if (system)
		{
			SunLight_SayTheSkyClock("put-on refused: no sun");
		}

		return;
	}

	systemNow = *system;
	systemSun = SunForTheMap(systemNow);
	systemOn = true;
	pulsarIsSun = systemNow.bodies[systemSun].kind == StarSystem::kPulsar;

	// A BLACK HOLE BY THE RECORD (layout 3): its sun of kind kBlackHole is drawn as the level's own sun record's BLACK HOLE is (it lights nothing,
	// its gas, its lens); a hole only an earlier system's record asked for is given back
	if (holeByRecord)
	{
		holeAsked = false;
		holeByRecord = false;
	}

	if (systemNow.bodies[systemSun].kind == StarSystem::kBlackHole)
	{
		holeAsked = true;
		holeByRecord = true;
		pulsarTurns = 0;   // a black hole doesn't flash (SunLight_SetHole)
		SunLight_SayOfTheSystem("sun: the star system's sun is the black hole \"" + std::string(systemNow.bodies[systemSun].name,
			strnlen(systemNow.bodies[systemSun].name, sizeof(systemNow.bodies[systemSun].name))) + "\" (its record's own kind)");
	}

	// THE PULSAR (above): the record's own (layout 3: a body of kind kPulsar, its turns and beams as Read took them, 1 to 120 and 0 or 1); a record with none has none
	// THE MAIN PULSAR (THE PULSARS, above): the sun when the sun is a pulsar, else the record's first
	int recordPulsar = pulsarIsSun ? systemSun : -1;

	for (int which = 0; which < systemNow.count && recordPulsar < 0; which++)
	{
		recordPulsar = (systemNow.bodies[which].used && systemNow.bodies[which].kind == StarSystem::kPulsar) ? which : -1;
	}

	systemPulsarBeams = true;
	systemPulsarTurns = PulsarLens::kDefaultTurns;

	if (recordPulsar >= 0)
	{
		StarSystem::Body const &pulsar = systemNow.bodies[recordPulsar];

		systemPulsar = recordPulsar;
		systemPulsarTurns = pulsar.pulseTurns;
		systemPulsarBeams = pulsar.beams != 0;
		SunLight_SayOfTheSystem("sun: the star system's pulsar is \"" + std::string(pulsar.name, strnlen(pulsar.name, sizeof(pulsar.name))) + "\" (its record's own kind), turning "
			+ std::to_string(systemPulsarTurns) + " times a minute, its beams " + (systemPulsarBeams ? "on" : "off"));
	}

	// the sun has its star's colour; its strength stays as the level or the launch words put it. A BLACK HOLE keeps the colour the level's
	// own sun record gave it (sun_settings.h, BLACK HOLE: its gas's colour, which the gold standard was drawn in): a body's colour in the
	// system is a star's, and the record put the hole on before the system (projload.cpp, PutOnTheLevelsSun, then PutOnTheLevelsSystem)
	StarSystem::Body const &star = systemNow.bodies[systemSun];

	// A BLACK HOLE OF THE RECORD'S OWN KIND (layout 3) has its gas's colour as its own: the record's colour is the gas's (projload.cpp FoldTheLevelsHole
	// gives a folded hole the gas's colour the sun record gave it). Only a black hole the level's own sun record asked for (a map without a system)
	// keeps that record's colour
	if (!holeAsked || holeByRecord)
	{
		sunNow.red = star.red;
		sunNow.green = star.green;
		sunNow.blue = star.blue;
	}

	// THE AIR OF THE WORLD THE MAP STANDS ON (SunSums::AirOfTheHome): its own air in place of the sun record's, unless the launch words named
	// one. StarSystem::Read held standsOn to one of the bodies and airKind to 0 or the list's numbers, so the system is trusted here
	homeAir = SunSums::AirOfTheHome(systemNow.bodies[systemNow.standsOn].airKind, AirAskedByLaunchWords());

	if (homeAir >= 0)
	{
		SunLight_SayOfTheSystem(std::string("sun: the air of the world the map stands on, ") + SunSums::AirOf(homeAir).name + ", in place of the level's own");
	}

	// each planet's and moon's own picture read now, as the level is put up, so the first frame that draws one reads no file
	// (planet_picture.h: a name is looked for once a level, and asked again it gives the same at once). A star has none, and the body the
	// map stands on is never on its own sky (StarSystem::SkyFrom), so its picture would cost a try and its bytes and never be drawn
	for (int which = 0; which < systemNow.count; which++)
	{
		StarSystem::Body const &body = systemNow.bodies[which];

		if (which != systemNow.standsOn && body.used && body.kind != StarSystem::kStar)
		{
			unsigned char wears[StarSystem::kPictureNameBytes];
			StarPictureNearest::PictureOf(body, wears);
			planetPictures.For(wears);

			// and the clouds' picture, once, for the first body on the sky with an air (THE PICTURE AND THE AIR)
			if (body.airKind != 0)
			{
				planetPictures.For(kCloudWrapName);
			}
		}
	}

	// the same system put on again, the clock the editor asked to keep: set back, and held again if it was held
	if (keep.KeepsFor(systemNow))
	{
		SunLight_SystemClockSet(keep.clock);

		if (keep.held)
		{
			SunLight_SystemClockHold(true);
		}
	}

	SunLight_SayTheSkyClock("put on");
}

// Whether the nebula from a ship is drawn now, with any renderer (sun_light.h; added 2026-12-15 for the AvP port). Direct3D 9's
// SunLight_DrawTheNebula, below, asks it here too, so the rule is in one place
bool SunLight_NebulaNow(unsigned int *globeSeed)
{
	if (!systemOn || HomeShipNow() < 0)
	{
		return false;
	}

	if (globeSeed)
	{
		*globeSeed = StarSystem::GlobeSeedOf(systemNow);
	}

	return true;
}

#ifdef USE_D3D9   // the sky's drawing: with Direct3D 9 only, for now (at the top)
bool SunLight_DrawTheNebula(IDirect3DDevice9 *device)
{
	unsigned int seed = 0;

	return device && SunLight_NebulaNow(&seed) && StarGlobe_Draw(device, seed, true);
}
#endif   // USE_D3D9

bool SunLight_SkyBodiesUp()
{
	return systemOn;
}

const StarSystem::System *SunLight_SystemInUse()
{
	return systemOn ? &systemNow : nullptr;
}

const char *SunLight_HomeShipName()
{
	int const home = HomeShipNow();

	return home >= 0 ? AvPxData_Ships()[(size_t)home].name : "";
}

// Added 2026-12-08 for the AvP port: the system's one clock, read, set and held (sun_light.h)
void SunLight_KeepClockOnNextSet(bool keep)
{
	StarClockKeep::Ask(keep);
}

int64_t SunLight_SystemClockNow()
{
	return systemOn ? SystemClockAt(SkyClockNow()) : 0;
}

void SunLight_SystemClockSet(int64_t clock)
{
	if (!systemOn)
	{
		return;
	}

	ULONGLONG const now = SkyClockNow();

	// the clock starts now if no frame has started it yet, so what is set here is what the first frame reads
	if (!systemStartedAt)
	{
		systemStartedAt = now;
		SunLight_SayOfTheSystem("sun: the star system's clock starts now");
	}

	int64_t const wanted = (clock < 0) ? 0 : (clock >= kSystemClockMost ? kSystemClockMost - 1 : clock);

	if (systemClockHeld)
	{
		systemClockHeldAt = wanted;
	}
	else
	{
		systemClockAdded = wanted - StarSystem::ClockAt(systemNow, now - systemStartedAt);
	}

	systemSkyAt = 0;   // the sky worked out again at the next frame, at the clock set
}

void SunLight_SystemClockHold(bool held)
{
	if (!systemOn || held == systemClockHeld)
	{
		return;
	}

	int64_t const at = SystemClockAt(SkyClockNow());

	systemClockHeld = held;

	if (held)
	{
		systemClockHeldAt = at;
	}
	else
	{
		SunLight_SystemClockSet(at);   // let run again from where it was held
	}

	systemSkyAt = 0;
}

bool SunLight_SystemClockHeld()
{
	return systemOn && systemClockHeld;
}

// Added 2026-12-08 for the AvP port (the level editor's "From the ground" view, sun_light.h): the sky the sun's pass placed last, read only
int SunLight_SystemSkyNow(StarSystem::InTheSky *out, int room, double *hours)
{
	int const count = (!systemOn || !out || room <= 0) ? 0 : (systemSkyCount < room ? systemSkyCount : room);

	for (int which = 0; which < count; which++)
	{
		out[which] = systemSky[which];
	}

	if (hours)
	{
		*hours = systemHours;
	}

	return count;
}

int SunLight_SystemSunBody()
{
	return systemOn ? systemSun : -1;
}

const char *SunLight_SystemBodyName(int body, int *length)
{
	bool const known = systemOn && body >= 0 && body < systemNow.count;
	char const *const name = known ? systemNow.bodies[body].name : "";

	if (length)
	{
		*length = known ? (int)strnlen(name, sizeof(systemNow.bodies[body].name)) : 0;
	}

	return name;
}

bool SunLight_PulsarTurnedOf(int body, float *turned)
{
	bool const drawn = systemOn && IsSkyPulsar(body);

	if (turned)
	{
		*turned = drawn ? PulsarTurnedOf(body, SkyClockNow()) : 0.0f;
	}

	return drawn;
}

// WHAT THE LAST FRAME'S SKY DID (SunLight_SeenWords): every body the sky placed, its place in the sky's own frame and as the camera sees its way
// (x across, y up, z ahead), and whether a pass drew it. Made when a frame's sky begins (SeeTheSky), marked by the passes (SeenDrawn)
struct SeenBody
{
	int body;
	std::string name;
	const char *kind;       // "", " (sun)" or " (pulsar)"
	double bearing, height; // in the sky's frame
	float way[3];           // in the camera's space, one unit long
	bool drawn;
};

static std::vector<SeenBody> seenBodies;
static double seenHours = 0.0;

static void SeeTheSky(const float *view)
{
	seenBodies.clear();
	seenHours = systemHours;

	for (int which = 0; systemOn && which < systemSkyCount && seenBodies.size() < (size_t)StarSystem::kMostBodies; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];

		if (sky.body < 0 || sky.body >= systemNow.count || sky.body >= StarSystem::kMostBodies)
		{
			continue;
		}

		StarSystem::Body const &one = systemNow.bodies[sky.body];
		SeenBody seen = {};

		seen.body = sky.body;
		seen.name.assign(one.name, strnlen(one.name, sizeof(one.name)));

		// a double quote made a single one (the state line quotes a field with double quotes)
		for (char &c : seen.name)
		{
			c = (c == '"') ? '\'' : c;
		}

		seen.kind = (sky.body == systemSun) ? " (sun)" : IsSkyPulsar(sky.body) ? " (pulsar)" : "";
		seen.bearing = sky.bearing;
		seen.height = sky.height;
		SunSums::WayToSunForCamera(view, sky.way, seen.way);
		seenBodies.push_back(seen);
	}
}

static void SeenDrawn(int body)
{
	for (SeenBody &seen : seenBodies)
	{
		seen.drawn = seen.drawn || seen.body == body;
	}
}

char const *SunLight_SeenWords()
{
	static std::string words;
	char line[240];

	_snprintf_s(line, sizeof(line), _TRUNCATE, "hour %.2f", seenHours);
	words = line;

	for (SeenBody const &seen : seenBodies)
	{
		float const across = seen.way[0], up = seen.way[1], ahead = seen.way[2];
		char inView[80];

		if (!(ahead > 0.0f))
		{
			_snprintf_s(inView, sizeof(inView), _TRUNCATE, "behind");
		}
		else
		{
			double const right = atan2((double)across, (double)ahead) / StarSystem::kDegree;
			double const high = atan2((double)up, sqrt((double)across * (double)across + (double)ahead * (double)ahead)) / StarSystem::kDegree;

			_snprintf_s(inView, sizeof(inView), _TRUNCATE, "%.1f right %.1f up", right, high);
		}

		_snprintf_s(line, sizeof(line), _TRUNCATE, "; %s%s bearing %.2f height %.2f, %s, %s", seen.name.c_str(), seen.kind, seen.bearing, seen.height, inView,
			seen.drawn ? "drawn" : "not drawn");
		words += line;
	}

	return (!systemOn || seenBodies.empty()) ? "none" : words.c_str();
}

char const *SunLight_PulsarsWords()
{
	static std::string words;

	words.clear();

	for (int body = 0; systemOn && body < systemNow.count && body < StarSystem::kMostBodies; body++)
	{
		if (!IsSkyPulsar(body))
		{
			continue;
		}

		StarSystem::Body const &one = systemNow.bodies[body];
		double bearing = 0.0, height = -90.0;

		for (int which = 0; which < systemSkyCount; which++)
		{
			bearing = (systemSky[which].body == body) ? systemSky[which].bearing : bearing;
			height = (systemSky[which].body == body) ? systemSky[which].height : height;
		}

		// its name as the level file has it, a double quote made a single one (the state line quotes a field with double quotes)
		std::string name(one.name, strnlen(one.name, sizeof(one.name)));

		for (char &c : name)
		{
			c = (c == '"') ? '\'' : c;
		}

		char line[200];

		_snprintf_s(line, sizeof(line), _TRUNCATE, "%s%s %s, turning %d a minute, turned %.3f, beams %s, lean %.2f, at bearing %.2f height %.2f",
			words.empty() ? "" : "; ", name.c_str(), body == systemPulsar ? "main" : "other", PulsarTurnsOf(body),
			(double)PulsarTurnedOf(body, SkyClockNow()), PulsarBeamsOf(body) ? "on" : "off", (double)one.axisTilt / 100.0, bearing, height);
		words += line;
	}

	if (words.empty())
	{
		words = "none";
	}

	return words.c_str();
}

void SunLight_SetOtherStars(bool light, bool shadows, float boost)
{
	otherStarsLight = light;
	secondSunShadows = shadows;
	// written so a boost that is not a number is 1 too
	otherStarsBoost = (boost >= 1.0f && boost <= 100.0f) ? boost : 1.0f;
}

// THE SKY A LEVEL CHOSE (sun_light.h, SunSums::SkyKeeper): this file's own, copied out and back whole
static SunSums::SkyKeeper skyKeeper;

// The sky as it is now: every field of SkyChoices, copied out of this file's own, by name. A field left out here or in PutChoices would
// carry one level's own sky into the next level; view_switches_test (TheSkyKeptWhole) fails if either leaves one out.
static SunSums::SkyChoices ChoicesNow()
{
	SunSums::SkyChoices now = {};

	now.sun = sunNow;
	now.direction = placeDirection;
	now.height = placeHeight;
	now.daySeconds = daySeconds;
	now.dayLatitude = dayLatitude;
	now.dayStartMinutes = dayStartMinutes;
	now.dayStartedAt = dayStartedAt;
	now.showRuns = showRuns;
	now.showArc = showArc;
	now.air = airNow;
	now.latticeThick = latticeThick;
	now.latticeMirror = latticeMirror;
	now.dots = dotsNow;
	now.skyLeft = skyLeft;
	now.pulsarTurns = pulsarTurns;
	now.hole = holeAsked;
	now.jetsLook = jetsLook;
	now.banksLook = banksLook;
	now.label = labelShown;
	return now;
}

// The sky given back: every field of SkyChoices into this file's own, by name (ChoicesNow says why each one)
static void PutChoices(SunSums::SkyChoices const &choices)
{
	sunNow = choices.sun;
	placeDirection = choices.direction;
	placeHeight = choices.height;
	daySeconds = choices.daySeconds;
	dayLatitude = choices.dayLatitude;
	dayStartMinutes = choices.dayStartMinutes;
	dayStartedAt = choices.dayStartedAt;
	showRuns = choices.showRuns;
	showArc = choices.showArc;
	airNow = choices.air;
	latticeThick = choices.latticeThick;
	latticeMirror = choices.latticeMirror;
	dotsNow = choices.dots;
	skyLeft = choices.skyLeft;
	pulsarTurns = choices.pulsarTurns;
	holeAsked = choices.hole;
	holeByRecord = false;   // a sky given back is never a record's hole: the sun record that asked for one went with its level (added 2026-12-11 for the AvP port)
	jetsLook = choices.jetsLook;
	banksLook = choices.banksLook;
	labelShown = choices.label;
}

bool SunLight_GiveBackSky()
{
	SunSums::SkyChoices given = {};

	if (!skyKeeper.GiveBack(&given))
	{
		return false;
	}

	PutChoices(given);
	LogString("sun: the last level's own sky is taken off: the sky is as it was before that level");
	return true;
}

void SunLight_KeepSky()
{
	skyKeeper.Keep(ChoicesNow());
}

#ifdef USE_D3D9   // Direct3D 9's own pictures, queries and the sky's drawing, down to SunLight_Release (with any other renderer: sun_pictures.h)
template <typename Thing>
static void GiveBack(Thing *&thing)
{
	if (thing)
	{
		thing->Release();
		thing = 0;
	}
}

// THE AURORA'S TIME ON THE CARD (asked for 2026-12-14: how long the aurora's pass takes, owed since its first version). Around each aurora pass the
// card is asked for its clock before and after (timestamp queries), with no waiting: the answers are read on a later frame, once they have
// come in, so timing never holds a frame up. A frame whose timer still waits for its answer goes untimed. Every kAuroraTimesLogged
// answers, the log says the average and the most, in milliseconds. A clock that changed speed meanwhile spoils an answer, and it is left
// out. The queries are given back with the sun's pictures (SunLight_Release), when the screen changes; a card that has no such queries
// is timed never, and asked again after the next change
static int const kAuroraTimers = 4;
static int const kAuroraTimesLogged = 300;

struct AuroraTimer
{
	IDirect3DQuery9 *clockChanged;
	IDirect3DQuery9 *clockSpeed;
	IDirect3DQuery9 *started;
	IDirect3DQuery9 *ended;
	bool asked;
};

static AuroraTimer auroraTimers[kAuroraTimers] = {};
static bool auroraTimersFailed = false;
static int auroraTimerNext = 0;
static double auroraMsAdded = 0.0;
static double auroraMsMost = 0.0;
static int auroraMsCount = 0;

static void GiveBackTheAuroraTimers()
{
	for (AuroraTimer &timer : auroraTimers)
	{
		GiveBack(timer.clockChanged);
		GiveBack(timer.clockSpeed);
		GiveBack(timer.started);
		GiveBack(timer.ended);
		timer.asked = false;
	}

	auroraTimersFailed = false;
	auroraTimerNext = 0;
}

// The answers that have come in, added up; never waits
static void ReadTheAuroraTimers()
{
	for (AuroraTimer &timer : auroraTimers)
	{
		BOOL changed = TRUE;
		UINT64 speed = 0, started = 0, ended = 0;

		if (!timer.asked || timer.clockChanged->GetData(&changed, sizeof(changed), 0) != S_OK ||
			timer.clockSpeed->GetData(&speed, sizeof(speed), 0) != S_OK || timer.started->GetData(&started, sizeof(started), 0) != S_OK ||
			timer.ended->GetData(&ended, sizeof(ended), 0) != S_OK)
		{
			continue;
		}

		timer.asked = false;

		if (changed || speed == 0 || ended < started)
		{
			continue;
		}

		double const ms = (double)(ended - started) * 1000.0 / (double)speed;

		auroraMsAdded += ms;
		auroraMsMost = (ms > auroraMsMost) ? ms : auroraMsMost;
		auroraMsCount++;

		if (auroraMsCount >= kAuroraTimesLogged)
		{
			char said[160] = { 0 };

			_snprintf(said, sizeof(said) - 1, "sun: the aurora's pass on the card, %.3f ms on average and %.3f ms at most, over %d frames",
				auroraMsAdded / (double)auroraMsCount, auroraMsMost, auroraMsCount);
			LogString(said);
			auroraMsAdded = 0.0;
			auroraMsMost = 0.0;
			auroraMsCount = 0;
		}
	}
}

// A timer started for this aurora pass, or 0 for an untimed one
static AuroraTimer *StartAnAuroraTimer(LPDIRECT3DDEVICE9 device)
{
	ReadTheAuroraTimers();

	AuroraTimer &timer = auroraTimers[auroraTimerNext];

	if (auroraTimersFailed || timer.asked)
	{
		return 0;
	}

	if (!timer.started && (FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMPDISJOINT, &timer.clockChanged)) ||
		FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMPFREQ, &timer.clockSpeed)) || FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &timer.started)) ||
		FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &timer.ended)) || !timer.clockChanged || !timer.clockSpeed || !timer.started || !timer.ended))
	{
		GiveBackTheAuroraTimers();
		auroraTimersFailed = true;
		return 0;
	}

	timer.clockChanged->Issue(D3DISSUE_BEGIN);
	timer.started->Issue(D3DISSUE_END);
	return &timer;
}

static void EndTheAuroraTimer(AuroraTimer *timer)
{
	if (!timer)
	{
		return;
	}

	timer->ended->Issue(D3DISSUE_END);
	timer->clockSpeed->Issue(D3DISSUE_END);
	timer->clockChanged->Issue(D3DISSUE_END);
	timer->asked = true;
	auroraTimerNext = (auroraTimerNext + 1) % kAuroraTimers;
}

void SunLight_Release()
{
	GiveBackTheAuroraTimers();
	GiveBack(pictureSurface);
	GiveBack(pictureDepth);
	GiveBack(pictureTexture);
	GiveBack(skySurface);
	GiveBack(skyDepth);
	GiveBack(skyTexture);
	GiveBack(secondSurface);
	GiveBack(secondTexture);
	secondFailed = false;
	GiveBackTheShips();
	pictureSide = 0;
	madeForLevel = 0;
	skyMadeForLevel = 0;

	// a reset can change what the card can do, so it's worth trying again
	pictureFailed = false;
}

// Makes the empty picture and its depth buffer, at the largest side the card gives. false if it gives neither.
static bool HavePicture(LPDIRECT3DDEVICE9 device)
{
	if (pictureSurface && pictureDepth && skySurface && skyDepth)
	{
		return true;
	}

	if (pictureFailed)
	{
		return false;
	}

	for (int i = 0; i < 2; i++)
	{
		int const side = kPictureSides[i];

		if (SUCCEEDED(device->CreateTexture(side, side, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &pictureTexture, NULL))
			&& SUCCEEDED(pictureTexture->GetSurfaceLevel(0, &pictureSurface))
			&& SUCCEEDED(device->CreateDepthStencilSurface(side, side, D3DFMT_D24X8, D3DMULTISAMPLE_NONE, 0, TRUE, &pictureDepth, NULL))
			&& SUCCEEDED(device->CreateTexture(kSkyPictureSide, kSkyPictureSide, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &skyTexture, NULL))
			&& SUCCEEDED(skyTexture->GetSurfaceLevel(0, &skySurface))
			&& SUCCEEDED(device->CreateDepthStencilSurface(kSkyPictureSide, kSkyPictureSide, D3DFMT_D24X8, D3DMULTISAMPLE_NONE, 0, TRUE, &skyDepth, NULL)))
		{
			pictureSide = side;
			return true;
		}

		SunLight_Release();
	}

	pictureFailed = true;
	LogString("sun: the card wouldn't make the shadow picture and the sky picture, so there is no sun until the device resets");
	return false;
}

// Draws the whole level into one of the two pictures, seen along lines (SunView's three lines: the sun's view, or the view straight
// down). Where the card draws to is put back before this returns, whatever happened.
static bool MakePicture(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *picture, IDirect3DSurface9 *pictureItsDepth, const float *lines, const SunCasterRun *runs, int count)
{
	IDirect3DSurface9 *screenWas = 0;
	IDirect3DSurface9 *depthWas = 0;
	D3DVIEWPORT9 viewWas;

	if (FAILED(device->GetRenderTarget(0, &screenWas)))
	{
		return false;
	}

	if (FAILED(device->GetDepthStencilSurface(&depthWas)) || FAILED(device->GetViewport(&viewWas)))
	{
		GiveBack(screenWas);
		GiveBack(depthWas);
		return false;
	}

	// Setting where to draw also sets the view to the whole of it. White is 1: no wall on that ray.
	bool worked = SUCCEEDED(device->SetRenderTarget(0, picture)) && SUCCEEDED(device->SetDepthStencilSurface(pictureItsDepth));

	if (worked)
	{
		device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFFFFFFFF, 1.0f, 0);

		device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
		device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		device->SetRenderState(D3DRS_DEPTHBIAS, 0);
		device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);

		d3d.effectSystem->SetActive(d3d.sunDepthEffect);
		device->SetVertexShaderConstantF(0, lines, 3);

		worked = d3d.surfaceStaticDecl->Set();
		worked = SUCCEEDED(device->SetStreamSource(0, SunCasters_Corners(), 0, sizeof(StaticVertex))) && worked;

		// each run's own texture, read as the game reads it, for the holes in it (sunDepth.psh)
		device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);

		for (int i = 0; worked && i < count; i++)
		{
			SunCasterRun const &run = runs[i];

			// With no texture set, Direct3D 9 reads every texel as solid black, so a solid run stops the sun everywhere (sunDepth.psh)
			device->SetTexture(0, run.solid ? NULL : Tex_GetTexture(run.texture));
			worked = SUCCEEDED(device->DrawPrimitive(D3DPT_TRIANGLELIST, run.firstCorner, run.triangles));
		}
	}

	device->SetTexture(0, NULL);
	device->SetRenderTarget(0, screenWas);
	device->SetDepthStencilSurface(depthWas);
	device->SetViewport(&viewWas);
	GiveBack(screenWas);
	GiveBack(depthWas);

	return worked;
}

// Draws one of the two pictures (sun_pictures.h, SunPictureWhich: the sun's shadow picture or the sky picture) along lines
static bool DrawPicture(LPDIRECT3DDEVICE9 device, int which, const float *lines, const SunCasterRun *runs, int count)
{
	return (which == kSunPictureSky) ? MakePicture(device, skySurface, skyDepth, lines, runs, count) : MakePicture(device, pictureSurface, pictureDepth, lines, runs, count);
}

// One of the two pictures, as the sun's pass reads it
static IDirect3DTexture9 *PictureToRead(int which)
{
	return (which == kSunPictureSky) ? skyTexture : pictureTexture;
}
#else   // any other renderer: the two pictures are the renderer's own (sun_pictures.h), and this is what stands for the calls above

void SunLight_Release()
{
	SunPictures_Release();
	pictureSide = 0;
	madeForLevel = 0;
	skyMadeForLevel = 0;

	// the renderer may start again able to make them, so it's worth trying again
	pictureFailed = false;
	secondFailed = false;
}

// Makes both pictures, the shadow picture at the largest side the renderer gives, as HavePicture does above. false if it gives neither.
static bool HavePicture(LPDIRECT3DDEVICE9)
{
	if (pictureSide)
	{
		return true;
	}

	if (pictureFailed)
	{
		return false;
	}

	for (int i = 0; i < 2; i++)
	{
		int const side = kPictureSides[i];

		if (SunPictures_Make(side, kSkyPictureSide))
		{
			pictureSide = side;
			return true;
		}

		SunLight_Release();
	}

	pictureFailed = true;
	LogString("sun: the renderer wouldn't make the shadow picture and the sky picture, so there is no sun");
	return false;
}

static bool DrawPicture(LPDIRECT3DDEVICE9, int which, const float *lines, const SunCasterRun *runs, int count)
{
	return SunPictures_Draw(which, lines, runs, count);
}

static IDirect3DTexture9 *PictureToRead(int which)
{
	return SunPictures_Picture(which);
}
#endif   // USE_D3D9

// Makes sure the sky picture in hand is of this level. false means there is none to use.
static bool SkyPictureIsGood(LPDIRECT3DDEVICE9 device, int level, const float *low, const float *high, const SunCasterRun *ranges, int count)
{
	if (skyMadeForLevel == level)
	{
		return true;
	}

	// straight up is the way to this picture's "sun": the game's y grows downward
	float const wayUp[3] = { 0.0f, -1.0f, 0.0f };

	SunSums::SunView(wayUp, low, high, skyLines, &skyDeep, &skyAcross);

	if (!DrawPicture(device, kSunPictureSky, skyLines, ranges, count))
	{
		skyMadeForLevel = 0;
		return false;
	}

	skyMadeForLevel = level;

	char line[200];

	_snprintf(line, sizeof(line) - 1, "sun: sky picture made, %d x %d, looking straight down; a texel covers %.0f units, and the level is %.0f units tall",
		kSkyPictureSide, kSkyPictureSide, skyAcross / (float)kSkyPictureSide, skyDeep);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	return true;
}

// Makes sure the pictures in hand are of this level under this sun. false means there is none to use.
static bool PictureIsGood(LPDIRECT3DDEVICE9 device)
{
	float low[3], high[3];
	int count = 0;

	// the list of what casts is built now, the first time a sun needs it on this level
	if (!SunCasters_Ready())
	{
		return false;
	}

	int const level = SunCasters_Box(low, high);
	SunCasterRun const *const ranges = SunCasters_Runs(&count);

	if (!level || !ranges || d3d.sunDepthEffect == kNullEffectID || !d3d.surfaceStaticDecl || !HavePicture(device))
	{
		return false;
	}

	if (!SkyPictureIsGood(device, level, low, high, ranges, count))
	{
		return false;
	}

	// The picture is drawn as a sun at least a degree up sees it: lower than that every shadow is endless, and under the horizon the
	// sun's own rays have gone anyway (SunSums::DirectLeft), so nothing reads the picture.
	float const pictureHeight = (placeHeight < (float)SunSums::kLowestHeight) ? (float)SunSums::kLowestHeight : placeHeight;

	if (madeForLevel == level && madeForDirection == placeDirection && madeForHeight == pictureHeight)
	{
		return true;
	}

	float wayToSun[3];

	SunSums::WayToSun(placeDirection, pictureHeight, wayToSun);
	SunSums::SunView(wayToSun, low, high, sunLines, &sunDeep, &sunAcross);

	if (!DrawPicture(device, kSunPictureShadow, sunLines, ranges, count))
	{
		// once is enough: the picture is tried again when the sun or the level changes
		static bool told = false;

		if (!told)
		{
			LogString("sun: the card refused the sun's casters for the shadow picture, so there is no sun");
			told = true;
		}

		madeForLevel = 0;
		return false;
	}

	madeForLevel = level;
	madeForDirection = placeDirection;
	madeForHeight = pictureHeight;

	// a running day makes the picture again every frame, and says so only now and then (SunLight_ForThisFrame); so does a star system's clock
	if (SunLight_DayIsRunning() || systemOn)
	{
		return true;
	}

	char line[320];

	_snprintf(line, sizeof(line) - 1, "sun: shadow picture made, %d x %d, of %d runs of the sun's casters; the sun stands at %.0f degrees, %.0f high; "
		"the level is %.0f units across as the sun sees it and %.0f deep, so a texel covers %.0f units",
		pictureSide, pictureSide, count, (double)placeDirection, (double)pictureHeight, sunAcross, sunDeep, sunAcross / (float)pictureSide);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	return true;
}

bool SunLight_ForThisFrame(LPDIRECT3DDEVICE9 device, float *numbers, IDirect3DTexture9 **shadowPicture, IDirect3DTexture9 **skyPicture)
{
	// the light on the clouds under a black hole is made below each frame the pass runs; on a frame it does not (at night: the hole has set),
	// none, so the day's light is never kept (sun_light.h, THE CLOUDS UNDER A BLACK HOLE)
	holeCloudLight[0] = holeCloudLight[1] = holeCloudLight[2] = 0;

	// a lone pulsar sun runs the pass too, for the sky only (A LONE PULSAR AS THE SUN; its light on the map is none, below)
	if (!SunLight_LightsNow() || !PictureIsGood(device))
	{
		return false;
	}

	float view[12];
	float wayToSun[3];

	ToyShadows_ViewMatrix(view);
	SunSums::WayToSun(placeDirection, placeHeight, wayToSun);

	// lightSun.psh's c1 to c10: the way to the sun, its colour, the three lines to the shadow picture and that picture's sizes, then the
	// same four for the sky picture
	SunSums::WayToSunForCamera(view, wayToSun, &numbers[0]);
	// how low the sun is, 0 to 1: its glow in the sky grows with this (sunPass.fxh), as it is seen through more air. From a ship there is no air to see it
	// through (THE STAR FROM A SHIP): as high as it can be
	numbers[3] = (HomeShipNow() >= 0) ? 0.0f : SunSums::HowLow(placeHeight);

	// a pulsar's light comes and goes as it turns (SunLight_PulseNow: 1 for any other star); and a body in front of a star system's sun takes
	// the part it covers (systemSunCovered: 0 with no system on) from the light, the shadows, the sky's light on the map, and the disc and
	// its glow, which are all made from this below. The level's own sky takes it through SunLight_SkyLeft
	float const pulse = SunLight_PulseNow() * (float)(1.0 - systemSunCovered);
	float const strength = (float)sunNow.strength / 100.0f * pulse;

	// the sun's own colour, less what the air takes at this height: a low sun is redder and dimmer (sun_light.h, LeftByTheAir)
	float leftByTheAir[3];

	SunSums::Air const &air = SunLight_AirNow();

	SunSums::LeftByTheAir(placeHeight, air.lossInOneAir, leftByTheAir);

	// TWO LIGHTS IN ONE COLOUR AND ONE SHARE. A surface under the open sky gets the sky's light, and one the sun sees gets its rays
	// as well. The sky's light is the star's colour times the shade's share, which lasts through dusk. The rays are the star's colour
	// less what the air takes, times what is left of them as the disc goes under, times the rest of the share. The shaders hold one
	// colour and one share (sunPass.fxh SunOnTheSurface: colour times (share times sky + (1 - share) times facing times reached)), so
	// they get the two lights added up as the colour, and how much of that sum is the sky's as the share. With the sun well up that is
	// what it was before; after sunset the rays are nothing, the share is 1, and the colour fades to nothing: the night with no sun.
	// the star's colour as it comes through this world's shield, if it has one (SunSums::Air, through)
	float const star[3] = { (float)sunNow.red / 255.0f * strength * air.through[0], (float)sunNow.green / 255.0f * strength * air.through[1], (float)sunNow.blue / 255.0f * strength * air.through[2] };
	probeOwnStar[0] = (float)sunNow.red / 255.0f * strength;
	probeOwnStar[1] = (float)sunNow.green / 255.0f * strength;
	probeOwnStar[2] = (float)sunNow.blue / 255.0f * strength;
	// dust or haze fills in some of what the shade lacks, and lets less of the rays through (SunSums::Air)
	float const clearShare = SunSums::ShadeShare(placeHeight);
	float const share = clearShare + (1.0f - clearShare) * air.shadeMore * SunSums::Twilight(placeHeight);
	// under a lattice the rays go out as the sun gets low (sun_light.h, HOW THICK A LATTICE IS); the mirror kind has no rays to lose
	bool const underALattice = SunSums::AirIsALattice(SunSums::AirOf(AirInUse()));
	// A SHIP HAS NO AIR ROUND IT (A SHIP AS THE HOME HAS NO HORIZON), so the lattice of the record's home body is not round it: what a lattice does to the
	// light (the rays gone as the star sinks, the disc a mirror one takes away, the glow it dims, its thickness) is for a world under it only. The star
	// still reads as wide as that world's lattice makes it (underALattice, below): the ship goes round a world that sits that much closer to its star
	bool const inALattice = underALattice && HomeShipNow() < 0;
	float const leftByTheLattice = (inALattice && !latticeMirror) ? SunSums::LeftByTheLattice(placeHeight, ThicknessNow()) : 1.0f;
	float const rays = SunSums::DirectLeft(placeHeight) * air.raysKept * (1.0f - share) * leftByTheLattice;
	float ofTheSky = 0.0f, ofBoth = 0.0f;
	// A BLACK HOLE LIGHTS NOTHING (ruled 2026-12-06: "blackholes light up nothing", always). Its pass still runs, so the hole and its gas
	// are drawn on the sky (lightHole.psh, which adds no ring's light on the ground either), but the light it gives every surface and the
	// water is none: no sunlight, and no sun's shadows, since a shadow is only where that light doesn't reach. Its strength is kept, as
	// the drawing's: the disc and its glow are as bright as the strength and the share say. A strength of 0 would be no sun, and no pass
	float const lightGiven = holeAsked ? 0.0f : 1.0f;

	for (int colour = 0; colour < 3; colour++)
	{
		float const fromTheSky = star[colour] * share;
		float const fromTheRays = star[colour] * leftByTheAir[colour] * rays;

		numbers[4 + colour] = (fromTheSky + fromTheRays) * lightGiven;
		ofTheSky += fromTheSky;
		ofBoth += fromTheSky + fromTheRays;
	}

	numbers[7] = (ofBoth > 0.0f) ? ofTheSky / ofBoth : 0.0f;

	// a lone pulsar sun lights nothing on the map, neither by its rays nor by the sky (A LONE PULSAR AS THE SUN): the walls, the ground, the
	// water and the gun get none of it; the sky above them is drawn as under any star
	if (systemOn && pulsarIsSun)
	{
		numbers[4] = numbers[5] = numbers[6] = 0.0f;
	}

	// at night the sun lights nothing on the map. The pass runs then only from a ship, for its star on the sky (THE STAR FROM A SHIP), and the
	// map is lit as it always was at night: by none of it
	if (SunLight_HeightNow() <= -SunSums::kTwilightEnds)
	{
		numbers[4] = numbers[5] = numbers[6] = 0.0f;
	}

	probeMapLight[0] = numbers[4];
	probeMapLight[1] = numbers[5];
	probeMapLight[2] = numbers[6];

	// THE SKY'S LOOK for lightSun.psh: which way is up for the camera, and the colours of the horizon, the glow and the disc
	{
		float up[3];
		int overhead[3];

		SunSums::WayToSun(0.0f, 90.0f, up);
		SunSums::WayToSunForCamera(view, up, &skyLook[0]);
		SunSums::SkyUnder(sunNow, placeHeight, air.daySky, overhead);

		for (int colour = 0; colour < 3; colour++)
		{
			overhead[colour] = (int)((float)overhead[colour] * pulse);
		}

		// THE STAR FROM A SHIP is seen through no air, as the sky there is black (SkyFillWithShare): its disc and its glow look as they do
		// overhead at any height, never reddened by the home planet's air, and that air's ice throws no ring round it
		bool const fromAShip = HomeShipNow() >= 0;
		float const seenAt = fromAShip ? 90.0f : placeHeight;

		SunSums::SkyLook(air, star, seenAt, overhead, skyLook);

		if (fromAShip)
		{
			skyLook[3] = 0.0f;
		}

		// THE DISC KEEPS ITS OWN BRIGHTNESS UNDER A COVER (asked for 2026-12-08): a star's surface is as bright per pixel however much of it
		// is covered, so its disc's colour is made from the strength with no cover in it, and the body in front is drawn over the part it
		// covers (lightSkyBody.psh, ONLY THE BODY HIDES THE STAR). The light on the map, its shadows and the glow keep the share left (pulse)
		if (systemSunCovered > 0.0)
		{
			float const whole = (float)sunNow.strength / 100.0f * SunLight_PulseNow();
			float const uncovered[3] = { (float)sunNow.red / 255.0f * whole * air.through[0], (float)sunNow.green / 255.0f * whole * air.through[1],
				(float)sunNow.blue / 255.0f * whole * air.through[2] };
			float look[SunSums::kSkyLookNumbers];

			SunSums::SkyLook(air, uncovered, seenAt, overhead, look);
			skyLook[12] = look[12];
			skyLook[13] = look[13];
			skyLook[14] = look[14];
		}

		// the star's own size in the sky, and a halo round one that is only a point
		// from under a lattice the world sits closer, and the star is wider (sun_light.h, HOW THICK A LATTICE IS)
		float const closer = StarWidthNow() * SunSums::CloserUnderThickness(ThicknessNow());   // the same thickness the label and the light use
		float const asked = underALattice ? closer : StarWidthNow();
		float const width = (asked > SunSums::kWidestDisc) ? SunSums::kWidestDisc : asked;
		// how wide the disc is drawn for that: by the square root, never under the smallest disc or over the widest (sun_light.h,
		// A DISC IS DRAWN BY THE SQUARE ROOT OF ITS TRUE WIDTH). Written so a width that is not a number gets the smallest
		float const curved = SunSums::DiscDrawnFor(asked);
		float const discDrawn = !(curved > SunSums::kSmallestDisc) ? SunSums::kSmallestDisc : (curved > SunSums::kWidestDisc) ? SunSums::kWidestDisc : curved;

		// the disc and its glow go out with the rays, but more slowly, as an eye would still see them; under a mirror there is no
		// disc, only a brighter patch of cloud where the star is
		// the disc is not faded here or in the shader (sunPass.fxh, NO FADE ON THE STAR): only the horizon and the banks hide it
		float const discLeft = latticeMirror && inALattice ? 0.0f : 1.0f;

		// no lattice round the star a ship sees, whatever air the record's home body has (AirInUse): that body's lattice is not the ship's (inALattice)
		skyLook[20] = (inALattice && !latticeMirror) ? ThicknessNow() : 0.0f;

		// what the cargo does in the sky besides its colour, for the shader (sun_light.h, WHAT A CARGO DOES BESIDES ITS COLOUR)
		{
			SunSums::CargoEffects const &does = SunSums::EffectsOf(SunSums::AirOf(AirInUse()).name);
			float const shows = fromAShip ? 0.0f : CargoShows();   // no lattice round a ship, so nothing of its cargo

			skyLook[21] = does.iridescence * shows;
			skyLook[22] = does.sparkle * shows;
			skyLook[23] = does.acrossSky * shows;
		}

		// the clouds in the lattice: two level ways for the camera, and how far the clouds have drifted each way, kept under one turn
		// of their picture so the number stays exact however long the game runs. The clock is the sky's (SkyClockNow: for a player the
		// machine's own, Windows' GetTickCount64, counted from when the machine started) taken round every 1000 seconds: in 1000 seconds the clouds drift exactly 12 turns east and
		// 7 north (kCloudDriftEast, kCloudDriftNorth), whole turns, so nothing jumps when the clock comes round
		{
			float east[3], north[3];
			double const seconds = (double)(SkyDriftNow() % 1000000ULL) / 1000.0;

			SunSums::WayToSun(90.0f, 0.0f, east);
			SunSums::WayToSun(0.0f, 0.0f, north);
			SunSums::WayToSunForCamera(view, east, &skyLook[24]);
			SunSums::WayToSunForCamera(view, north, &skyLook[28]);
			skyLook[27] = (float)fmod(seconds * (double)SunSums::kCloudDriftEast, 1.0);
			skyLook[31] = (float)fmod(seconds * (double)SunSums::kCloudDriftNorth, 1.0);
		}

		// HOW THE SKY IS DRAWN (the ninth line, c19): which kind of bank, the second ring if the cargo asks for one (its strength is the
		// first ring's), and how far the banks made in the shader have drifted, in their squares. Those are worked out from the whole
		// time since the machine started, in a double, and kept under the shader's repeat, so they are exact and never jump
		{
			double const sinceStart = (double)SkyDriftNow() / 1000.0;

			skyLook[32] = (float)banksLook;
			skyLook[33] = SunSums::EffectsOf(SunSums::AirOf(AirInUse()).name).secondRing;
			skyLook[34] = (float)fmod(sinceStart * (double)SunSums::kMadeBanksDriftEast, SunSums::kMadeBanksRepeat);
			skyLook[35] = (float)fmod(sinceStart * (double)SunSums::kMadeBanksDriftNorth, SunSums::kMadeBanksRepeat);
		}

		// THE BLACK HOLE'S LINE (the tenth, c20; added 2026-12-06 for the AvP port): how far its gas has turned, by the machine's own
		// clock as a pulsar's turn is, the tilt of its ring on the sky, how much brighter it is drawn at night, and how strongly the sky behind it is bent. All 0 for
		// any other star, so the last is 0 there: no bending
		skyLook[SunSums::kSkyLookHole] = holeAsked ? SunSums::HoleTurnedAt(SkyDriftNow()) : 0.0f;
		skyLook[SunSums::kSkyLookHole + 1] = holeAsked ? SunSums::kHoleTilt : 0.0f;
		skyLook[SunSums::kSkyLookHole + 2] = (holeAsked && AirColourLeft() <= 0.0f) ? SunSums::kHoleNightBrighter : 0.0f;
		skyLook[SunSums::kSkyLookHole + 3] = holeAsked ? SunSums::kHoleBends : 0.0f;
		float const glowLeft = latticeMirror && inALattice ? 0.35f : powf(leftByTheLattice, 0.2f);
		// THE GLARE ROUND THE CRESCENT (asked for 2026-12-08: "they see the this 'aura'"): as a body starts to cover a star system's sun, the
		// glow round the sun's middle fades out (EclipseSums::GlowKept), and the covering body's pass draws a glare round what is left of the
		// disc instead (lightSkyBody.psh, THE GLARE), which fades in as this fades out
		float const glowKept = EclipseSums::GlowKept(systemSunCovered);

		// the disc's colour also feeds a point star's halo and a pulsar's jets, which reach far from the star: they go out over one
		// degree once the whole disc is under the horizon, where the disc itself can no longer be seen to change
		float const drawnWidth = discDrawn;
		float const sunk = placeHeight + 1.8f * drawnWidth + 1.0f;
		float const stillUp = (sunk > 1.0f) ? 1.0f : (sunk > 0.0f) ? sunk : 0.0f;

		// a ship as the home has no horizon: what the shader adds at the horizon, in full under it (sunPass.fxh, THE HORIZON), would fill all of the sky
		// under the ship with the star's colour, a flat fill in front of everything under it
		float const horizonLeft = (HomeShipNow() >= 0) ? 0.0f : 1.0f;
		// and no horizon's line to hide the star under it (sunPass.fxh, Horizon.w: where that line sits, 0.5 with a ground, 1000 from a ship,
		// far under the whole sky), nor any of its disc gone under (stillUp): from a ship the whole star is drawn at every height (THE STAR FROM A SHIP)
		skyLook[7] = (HomeShipNow() >= 0) ? 1000.0f : 0.5f;
		float const discUp = (HomeShipNow() >= 0) ? 1.0f : stillUp;
		// A PULSAR SUN'S JETS SINK A PART AT A TIME (fixed 2026-12-15, asked of a pulsar setting: its jets went all at once): its jets are
		// drawn in the disc's colour and reach far over the sky, so faded with the disc they went a degree after it, most of them still up.
		// For a pulsar sun the colour is left whole, and the shader cuts the jets, like the disc, at the horizon's line (sunPass.fxh,
		// discSeen); what has to go with the disc goes by its own share: the halo round the point (GlowColour.w, skyLook[11], below), and
		// the ring and the mock suns (SkyUp.w, skyLook[3])
		bool const jetsSink = pulsarTurns > 0;

		// the clouds under a black hole are seen in its gas's glow while it is up (sun_light.h, THE CLOUDS UNDER A BLACK HOLE): the disc's
		// colour before what sets it is taken off below, and how much of it is up and not behind a body as its own number (a body
		// in front of it hides its glow, as one in front of a star takes the sky's light)
		if (holeAsked)
		{
			SunSums::HoleCloudLight(&skyLook[12], discLeft * stillUp * (float)(1.0 - systemSunCovered), holeCloudLight);
		}

		for (int colour = 0; colour < 3; colour++)
		{
			// the horizon's colour and the glow round the star are the sky's too: left the share the sky is left
			skyLook[4 + colour] *= AirColourLeft() * horizonLeft;
			skyLook[8 + colour] *= glowLeft * skyLeft * glowKept;
			skyLook[12 + colour] *= discLeft * (jetsSink ? 1.0f : discUp);
		}

		if (jetsSink)
		{
			skyLook[3] *= discUp;
		}

		// a pulsar's jets: the way one of them points, for the camera, and 1 for "draw them"; all 0 for any other star
		float jet[3] = { 0.0f, 0.0f, 0.0f };

		if (pulsarTurns > 0)
		{
			float toStar[3];

			SunSums::WayToSun(placeDirection, placeHeight, toStar);
			SunSums::JetWay(toStar, PulsarTurnedNow(), jet);
		}

		SunSums::WayToSunForCamera(view, jet, &skyLook[16]);
		// The last number: 0 for no jets, or how many times the disc's colour the jets and the star's point are drawn at. The disc's
		// colour dims between flashes, and this undoes it, so the beams are as bright all the way round as at the flash (PulseAt is
		// never under kPulseBetween, so nothing is divided by 0). THE BEAMS NEVER DIM (asked for 2026-12-06: "they don't project the
		// full beams when at 90 degrees"): a beam is longest on the sky when it lies across our view, and that is a quarter turn from
		// the flash, when the star's light is at its least; drawn in that light the beams were nearly gone just when all of them
		// could be seen. What flashes is the star's halo, below, and the light on the map.
		skyLook[19] = (pulsarTurns <= 0) ? 0.0f : 1.0f / SunLight_PulseNow();

		skyLook[15] = discDrawn;
		shadowsWidth = (width < SunSums::kSmallestDisc) ? SunSums::kSmallestDisc : width;
		// a point star's halo: 1 for all of it. In the first look a pulsar's halo flashes with its light (the point and the beams are
		// held steady above, so the halo's share is the flash); in the second look the halo is steady too
		skyLook[11] = (width < SunSums::kPinpointUnder) ? ((pulsarTurns > 0 && jetsLook != 2) ? SunLight_PulseNow() : 1.0f) : 0.0f;
		skyLook[11] *= jetsSink ? discUp : 1.0f;   // a pulsar sun's halo goes with its disc (A PULSAR SUN'S JETS SINK A PART AT A TIME, above)
	}

	// the edges of the sun's disc, from the lattice's thickness and the disc's drawn width as they are now (SunSums::DiscEdges): every
	// frame, so the line is never left from an older sky
	SunSums::DiscEdges(skyLook[20], skyLook[15], &skyLook[SunSums::kSkyLookDisc]);

	// A running day says where it is every five seconds, so a run's log can be set beside its pictures
	if (SunLight_DayIsRunning())
	{
		static ULONGLONG saidAt = 0;
		ULONGLONG const now = SkyClockNow();

		if (now - saidAt >= 5000)
		{
			char said[240];

			saidAt = now;
			_snprintf(said, sizeof(said) - 1, "sun: the day runs: %d:%02d, the sun at %.1f degrees, %.1f high; its rays %.2f of full, the sky's share %.2f; colour %.2f %.2f %.2f",
				(int)(dayMinutesNow / 60.0), (int)dayMinutesNow % 60, (double)placeDirection, (double)placeHeight, (double)SunSums::DirectLeft(placeHeight), (double)share,
				(double)numbers[4], (double)numbers[5], (double)numbers[6]);
			said[sizeof(said) - 1] = 0;
			LogString(said);
		}
	}

	SunSums::CameraToSunPicture(view, sunLines, (float)pictureSide, &numbers[8]);

	numbers[20] = 1.0f / (float)pictureSide;
	numbers[21] = sunAcross / (float)pictureSide;
	// the star's width as its disc is drawn: its shadows' edges are as soft (shaders/sunLook.fxh, A STAR'S OWN SIZE), but never wider than
	// sixteen spots can carry (sun_light.h THE WIDEST SHADOW EDGE). Written so a width that is not a number would get the widest, too
	// the shadows' edges go by the star's true width, not the width its disc is drawn at, so they are as soft as they were
	float const shadowWidth = shadowsWidth;

	numbers[22] = (shadowWidth <= SunSums::kWidestShadowEdge) ? shadowWidth : SunSums::kWidestShadowEdge;
	numbers[23] = sunDeep;

	SunSums::CameraToSunPicture(view, skyLines, (float)kSkyPictureSide, &numbers[24]);

	numbers[36] = 1.0f / (float)kSkyPictureSide;
	numbers[37] = skyAcross / (float)kSkyPictureSide;
	numbers[38] = 0.0f;
	numbers[39] = skyDeep;

	// numbers[39] is the last of the kSunNumbers numbers the shaders read (sun_light.h), so every one of them has been written by here. If
	// kSunNumbers changes, the game won't build until what this writes changes with it (added 2026-12-06 for the AvP port)
	static_assert(kSunNumbers == 39 + 1, "numbers[39] is the last of the kSunNumbers numbers the shaders read, and the last written here");

	*shadowPicture = PictureToRead(kSunPictureShadow);
	*skyPicture = PictureToRead(kSunPictureSky);
	return true;
}

#ifdef USE_D3D9   // the second sun's picture with Direct3D 9: made, drawn and read with the card's own calls (any other renderer's below)
// The second sun's picture made, once the sun's own picture and its depth buffer are there. false: the card won't make it, said once
static bool HaveSecondPicture(LPDIRECT3DDEVICE9 device)
{
	if (secondSurface)
	{
		return true;
	}

	if (secondFailed || !pictureSide)
	{
		return false;
	}

	if (SUCCEEDED(device->CreateTexture(pictureSide, pictureSide, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &secondTexture, NULL))
		&& SUCCEEDED(secondTexture->GetSurfaceLevel(0, &secondSurface)))
	{
		return true;
	}

	GiveBack(secondSurface);
	GiveBack(secondTexture);
	secondFailed = true;
	LogString("sun: the card wouldn't make the second sun's shadow picture, so it gives the soft light instead until the device resets");
	return false;
}

// The second sun's casters drawn into its picture, seen along lines, as the sun's are into the sun's (MakePicture, with the sun's depth buffer)
static bool DrawSecondPicture(LPDIRECT3DDEVICE9 device, const float *secondLines, const SunCasterRun *ranges, int count)
{
	return MakePicture(device, secondSurface, pictureDepth, secondLines, ranges, count);
}

// The second sun's picture, as the bodies' pass reads it
static IDirect3DTexture9 *SecondPictureToRead()
{
	return secondTexture;
}
#else   // any other renderer (added 2026-12-15 for the AvP port): the renderer's own picture (sun_pictures.h, kSunPictureSecond)

// The second sun's picture made, once the sun's two are there, as HaveSecondPicture does above. false: the renderer won't make it, said once
static bool HaveSecondPicture(LPDIRECT3DDEVICE9)
{
	if (SunPictures_Picture(kSunPictureSecond))
	{
		return true;
	}

	if (secondFailed || !pictureSide)
	{
		return false;
	}

	if (SunPictures_MakeSecond())
	{
		return true;
	}

	secondFailed = true;
	LogString("sun: the renderer wouldn't make the second sun's shadow picture, so it gives the soft light instead until the renderer starts again");
	return false;
}

static bool DrawSecondPicture(LPDIRECT3DDEVICE9, const float *secondLines, const SunCasterRun *ranges, int count)
{
	return SunPictures_Draw(kSunPictureSecond, secondLines, ranges, count);
}

static IDirect3DTexture9 *SecondPictureToRead()
{
	return SunPictures_Picture(kSunPictureSecond);
}
#endif   // USE_D3D9

// THE SECOND SUN'S SHADOWS THIS FRAME (made for every renderer on 2026-12-15; each makes, draws and reads its picture with its own three calls,
// above): its picture drawn again from where it stands (bearing and height, as the sun's place is), and its
// sixteen numbers for lightSkyBody.psh's c12 to c15, laid out as the sun's c3 to c6 (SunLight_ForThisFrame's numbers[8] to [23]). width is
// how wide it looks, in times our sun's: its shadows' edges are as soft. false: no picture this frame
static bool SecondSunPicture(LPDIRECT3DDEVICE9 device, float bearing, float height, float width, float *numbers, IDirect3DTexture9 **picture)
{
	float low[3], high[3];
	int count = 0;

	if (!SunCasters_Ready())
	{
		return false;
	}

	int const level = SunCasters_Box(low, high);
	SunCasterRun const *const ranges = SunCasters_Runs(&count);

	if (!level || !ranges || d3d.sunDepthEffect == kNullEffectID || !d3d.surfaceStaticDecl || !HavePicture(device) || !HaveSecondPicture(device))
	{
		return false;
	}

	// drawn as a star at least a degree up sees it, as the sun's is (PictureIsGood)
	float const pictureHeight = (height < (float)SunSums::kLowestHeight) ? (float)SunSums::kLowestHeight : height;
	float wayToIt[3];

	SunSums::WayToSun(bearing, pictureHeight, wayToIt);
	SunSums::SunView(wayToIt, low, high, secondLines, &secondDeep, &secondAcross);

	if (!DrawSecondPicture(device, secondLines, ranges, count))
	{
		return false;
	}

	float view[12];

	ToyShadows_ViewMatrix(view);
	SunSums::CameraToSunPicture(view, secondLines, (float)pictureSide, &numbers[0]);

	numbers[12] = 1.0f / (float)pictureSide;
	numbers[13] = secondAcross / (float)pictureSide;
	numbers[14] = (width < SunSums::kSmallestDisc) ? SunSums::kSmallestDisc : (width <= SunSums::kWidestShadowEdge) ? width : SunSums::kWidestShadowEdge;
	numbers[15] = secondDeep;
	*picture = SecondPictureToRead();
	return true;
}

// THE SKY PICTURE FOR THE OTHER STARS' LIGHT (added 2026-12-08 for the AvP port, star system slice 5). Every star after the second sun lights
// only what is under the open sky (ruled 2026-12-08), read from the picture taken straight down that the sun's shade reads. The sun's pass makes that picture
// the first time the sun lights (PictureIsGood); a night lit by another star alone has to make it too, so it is made here as well, once a
// level (SkyPictureIsGood). Then its numbers for this frame's view, as SunLight_ForThisFrame's numbers[24] to [39]: lightSkyBody.psh's c8
// to c11. false: no picture, and then no star but the sun lights anything
static bool SkyPictureForTheStars(LPDIRECT3DDEVICE9 device, float *skyNumbers, IDirect3DTexture9 **sky)
{
	float low[3], high[3];
	int count = 0;

	if (!SunCasters_Ready())
	{
		return false;
	}

	int const level = SunCasters_Box(low, high);
	SunCasterRun const *const ranges = SunCasters_Runs(&count);

	if (!level || !ranges || d3d.sunDepthEffect == kNullEffectID || !d3d.surfaceStaticDecl || !HavePicture(device) ||
		!SkyPictureIsGood(device, level, low, high, ranges, count))
	{
		return false;
	}

	float view[12];

	ToyShadows_ViewMatrix(view);
	SunSums::CameraToSunPicture(view, skyLines, (float)kSkyPictureSide, &skyNumbers[0]);

	skyNumbers[12] = 1.0f / (float)kSkyPictureSide;
	skyNumbers[13] = skyAcross / (float)kSkyPictureSide;
	skyNumbers[14] = 0.0f;
	skyNumbers[15] = skyDeep;
	*sky = PictureToRead(kSunPictureSky);
	return true;
}

// HOW WIDE A BODY IS DRAWN, in degrees (EclipseSums::DrawnWidth), from under a lattice wider by how much closer the world sits, as the sun's
// disc is: a star by the square root of its true width, a planet or a moon at its true width
static double DrawnWidthOf(const StarSystem::InTheSky &sky)
{
	bool const underALattice = SunSums::AirIsALattice(SunSums::AirOf(AirInUse()));
	float const closer = underALattice ? SunSums::CloserUnderThickness(ThicknessNow()) : 1.0f;

	return EclipseSums::DrawnWidth(sky.width, DrawnAsAStar(sky.kind), closer);
}

// How much of the system's sun the bodies in front of it cover on the screen now, 0 to 1 (sun_light.h)
float SunLight_SunCovered()
{
	return systemOn ? (float)systemSunCovered : 0.0f;
}

// The ring a body of the star system wears now (sky_ring.h SkyRing::WornBy): its own, or the one the developer's word gives it; null for none
static StarSystem::Ring const *RingOf(int body)
{
	return (systemOn && body >= 0 && body < systemNow.count) ? SkyRing::WornBy(systemNow.bodies[body], body) : nullptr;
}

// Whether a ring may be seen now: a planet on the sky wears one, and some of it may be over the horizon (never the planet the map stands on, which is not on its
// own sky). A ship as the home has no horizon
static bool RingIsUp()
{
	for (int which = 0; systemOn && which < systemSkyCount; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];
		StarSystem::Ring const *const ring = RingOf(sky.body);

		if (ring && (HomeShipNow() >= 0 || SkyRing::IsUp(*ring, sky.width / 2.0, sky.height)))
		{
			return true;
		}
	}

	return false;
}

// Whether two bodies of the star system on the sky are drawn one in front of the other now, or a planet and its own ring are (sun_light.h)
bool SunLight_BodiesOverlap()
{
	return systemOn && (systemBodiesOverlap || RingIsUp());
}

// Whether a body of the star system hides a star of the level's night sky at this way from the eye (sun_light.h)
bool SunLight_HidesTheStar(const float *way)
{
	for (int which = 0; systemOn && which < systemSkyCount; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];
		double const half = systemDrawnHalf[which];

		// the bodies the bodies' pass draws (DrawTheSystemsBodies): not the sun, which is its own pass's, nor one wholly under the horizon
		if (sky.body != systemSun && half < 80.0 && !(HomeShipNow() < 0 && sky.height < -half - 1.0) && EclipseSums::HidesTheStar(way, sky.way, half))
		{
			return true;
		}
	}

	return false;
}

// HOW WIDE A BODY COVERS, in degrees: as wide as it is drawn (DrawnWidthOf; THE COVER IS THE DRAWN ONE), but 0 for the star system's pulsar,
// at every hour: it is drawn by a shader of its own, lightSkyPulsar.psh, which has no eclipse's look (a star about 20 km across hides no
// sun's disc behind it). So it covers no star, is never the body covering the sun most, and hides none of the level's stars
// (SunLight_HidesTheStar, through systemDrawnHalf)
static double CoverWidthOf(const StarSystem::InTheSky &sky)
{
	return IsSkyPulsar(sky.body) ? 0.0 : DrawnWidthOf(sky);
}

// THE STAR SYSTEM'S OTHER BODIES ON THE SKY (star_system.h; a proof, added 2026-12-08 for the AvP port, drawn by shaders/lightSkyBody.psh (the pulsar by lightSkyPulsar.psh),
// ported by hand from the planets proof of 2026-12-06, with no pictures). One pass over the screen for each body but the sun, the farthest
// first, after the sun's pass, which draws the sun itself. Each gets kSkyBodyNumbers numbers (lightSkyBody.psh says what each is), in the
// camera's space. A star's disc is drawn as the sun's pass draws the sun's (sun_light.h, A DISC IS DRAWN BY THE SQUARE ROOT OF ITS TRUE
// WIDTH; sunPass.fxh's disc of width 1 reaches 1.5 to 1.8 degrees from its middle), so two suns keep their sizes against each other; a
// planet or a moon is drawn at its true width.
// THE PULSAR'S BEAMS AGAINST THE HOLE, said in the log every half second, for a film to be set beside: how near the line of its two beams
// passes the sun's middle on the sky, in degrees and in the hole's ring radii (lightBend.fxh: a ring kBendRing, 2, shadow radii out; the
// shadow kHoleShadow, 2.2, times the disc's radius as drawn, kDiscInsideDegrees, 1.5, times its width: the shaders' own numbers, copied
// here), how far along the line from the pulsar that nearest place is, and whether the pulsar is behind the sun or in front. On the sky the
// two beams lie on one half circle, from the way one beam points, through the pulsar, to the way the other points
static void SayThePulsarsBeams(const StarSystem::InTheSky &sun, const StarSystem::InTheSky &pulsar, const float *jet, float turned, double hours)
{
	double const h[3] = { sun.way[0], sun.way[1], sun.way[2] };
	double const p[3] = { pulsar.way[0], pulsar.way[1], pulsar.way[2] };
	double const pj = jet[0] * p[0] + jet[1] * p[1] + jet[2] * p[2];
	double side[3] = { jet[0] - p[0] * pj, jet[1] - p[1] * pj, jet[2] - p[2] * pj };
	double const sideLength = sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);

	if (!(sideLength > 1e-9))
	{
		return;
	}

	for (int i = 0; i < 3; i++)
	{
		side[i] /= sideLength;
	}

	double const degree = StarSystem::kDegree;
	double const onP = h[0] * p[0] + h[1] * p[1] + h[2] * p[2];
	double const onSide = h[0] * side[0] + h[1] * side[1] + h[2] * side[2];
	double const along = atan2(onSide, onP);                                    // where the sun's nearest place on the circle is, from the pulsar
	double const toJet = acos(pj < -1.0 ? -1.0 : pj > 1.0 ? 1.0 : pj);          // the beam's far end, the way it points, and the other's
	double const inPlane = sqrt(onP * onP + onSide * onSide);
	double apart = acos(inPlane > 1.0 ? 1.0 : inPlane);                       // the sun from the circle

	if (along > toJet || along < toJet - 3.14159265358979)
	{
		apart = 3.14159265358979;   // past either end of the beams: never near them
	}

	float const *const look = SunLight_SkyLook();
	double const ring = 2.0 * 2.2 * 1.5 * (double)look[15] * degree;
	bool const behind = pulsar.distanceKm > sun.distanceKm;
	char said[280];
	SYSTEMTIME clock;

	// the machine's clock, as the film stamps it in its corner, so a time here is a place in the film
	GetLocalTime(&clock);
	_snprintf(said, sizeof(said) - 1, "star system: the pulsar's beams at %02d:%02d:%02d.%03d: hour %.2f, turned %.3f; the beams' line passes %.2f degrees from"
		" the sun (%.2f ring radii), %.1f degrees from the pulsar; the pulsar %s the sun, %.1f degrees from it", clock.wHour, clock.wMinute, clock.wSecond,
		clock.wMilliseconds, hours, (double)turned, apart / degree, ring > 0.0 ? apart / ring : -1.0, along / degree, behind ? "behind" : "in front of",
		acos(onP > 1.0 ? 1.0 : onP < -1.0 ? -1.0 : onP) / degree);
	said[sizeof(said) - 1] = 0;
	LogString(said);
}

// THE PULSAR'S OWN LENS (added 2026-12-08 for the AvP port, as seen and asked for: "the curve jumps from a straight line to bent in 1 frame
// ... I would expect a linear transfer"; ruled the same day: "f = D_ls / (its largest D_ls on this map), sqrt growth from 0 at the hole, the
// full ring at its farthest", one picture and one lens pass, never bent twice, the gas cover turned on by f). Drawn among the bodies behind
// a black hole (THE BODIES BEHIND A BLACK HOLE), a pulsar would be bent with the whole far sky's ring, and in front of it not at all: at the
// moment the two stood at one distance, its beams jumped from straight to bent. So while the sun is a black hole and the card can make it,
// the pulsar's ball is drawn on a picture of its own (pixel_lights.cpp, PixelLights_BodyPictureBegin; part 3 of DrawTheSystemsBodies), never
// in the frame the hole's pass bends, and its own pass (lightLensBody.psh) bends that picture by the pulsar's OWN ring and adds it to the
// frame, after the hole's pass and before the bodies nearer than the hole:
//   - f: how far behind the hole the pulsar is along our line of sight to the hole, over the most it reaches in one turn of the pair along
//     that same line (pulsar_lens.h, MostBehindKm: from the pair's own orbits, worked out again once a second as the line of sight moves
//     slowly). The pair may be seen at a tilt, so that most can be less than their distance apart; f still reaches 1 at its farthest.
//   - its ring: the far sky's (lightBend.fxh, 2 shadow radii) times the square root of f: none at the hole's own distance, the far sky's at
//     its farthest. Real in kind (a lens bends the light of a source by the square root of how far behind it the source is); the scale is
//     picked, so that at its farthest it is bent exactly as the far sky is.
//   - how much the hole's shadow and gas hide it: none in front, rising smoothly to all of it over the first PulsarLens::kCoverRamp.
// ITS BEAMS AT THEIR OWN DEPTH (asked, of the pulsar coming out from behind the hole: "I want the transtion from behind it to the front"):
// with one distance for the whole pulsar, a beam was hidden behind the hole in one frame and drawn over it, straight, the next. So the beams
// are not on its picture: lightLensBody.psh draws them as a line, each point at its own distance behind the hole (the pulsar's, plus as much
// as the beam points away from us along it; pulsar_lens.h, BeamSlope), bent by its own f and hidden by its own f, as 12-degree cones
// with a white core and a lavender sheath, wider where nearer, the one coming at us a little brighter (lightLensBody.psh, THE JETS AS CONES).
// THE PULSAR AS A BALL (asked: "I want to see the pulsar (even if oversized, as no less than a radius of 6 pixel balls)"): on its own picture
// it is drawn no smaller than kPulsarLeastPixels pixels in radius (lightSkyPulsar.psh, OwnPicture), oversized on purpose: from the map its true
// width is a point.
// The pulsar's light on the map is drawn where it was (parts 1 and 2), its disc and beams left out there (lightSkyPulsar.psh: c5.w 2 more).
// STATED LIMITS: its ball keeps one distance for all of it (it is small); and the pulsar is added over the frame, so it never hides what lies
// behind it (the hole's disc when the pulsar is in front of it, or the sky).
// WITH ANY OTHER RENDERER (added 2026-12-15 for the AvP port) it is drawn the same way, through the renderer's whole-screen passes: its own
// picture by render_screen_passes.h (RenderSeam_BodyPictureBegin and End), its pass by light_passes.cpp (LightPasses_LensBody), in
// SunLight_Draw's order (SunLight_DrawThroughTheSeam)
static float const kPulsarLeastPixels = 6.0f;
// the shaders' own numbers for the hole's shadow, copied here: its disc's radius in degrees as drawn at a width of 1 (sunPass.fxh
// kDiscInsideDegrees), and the shadow's size against it (lightHole.psh kHoleShadow)
static double const kHoleDiscInsideDegrees = 1.5;
static double const kHoleShadowOfDisc = 2.20;
static bool pulsarLensThisFrame = false;   // the pulsar is on its own picture this frame (SunLight_Draw): parts 1 and 2 leave its disc out

static int const kPulsarLensNumbers = 7 * 4;     // lightLensBody.psh's c1 to c7 (PulsarLensNumbers)

// lightLensBody.psh's numbers for this frame, kPulsarLensNumbers of them, into lens: the hole's way and its shadow's radius in radians (c1),
// the sky's up and the shadow's slant (c2), one level way and how strongly the sky is bent (c3), f, how much the shadow and gas hide the
// pulsar's ball, the seconds since the system's clock started, kept under 1000, and 1 with a ground, 0 from a ship (c4), the way to the
// pulsar and its beams' size (c5),
// the way one beam points and how much f grows along it (c6), the pulsar's colour and its f before it is held to 0 to 1 (c7). From the sun's
// pass's own numbers (its way, sunPass.fxh c1) and the sky's look (SkyUp c11, DiscColour c14, CloudEast c17, Hole c20). False when the
// system has no pulsar, or the hole has no distance
static bool PulsarLensNumbers(const float *sunNumbers, float *lens)
{
	if (systemPulsar < 0 || systemSun < 0 || !systemStartedAt)
	{
		return false;
	}

	ULONGLONG const now = SkyClockNow();
	int64_t const clock = SystemClockAt(now);   // the one clock the sky is drawn at (held or moved on, for the editor's Sky Map)
	StarSystem::Way places[StarSystem::kMostBodies];

	StarSystem::PlacesAt(systemNow, clock, places);

	StarSystem::Ground const ground = GroundNow(clock, places);   // the home ship's when the level has one (HomeShipNow)
	StarSystem::Way const toHole = StarSystem::Minus(places[systemSun], ground.eye);
	double const holeKm = sqrt(StarSystem::DotOf(toHole, toHole));

	if (!(holeKm > 0.0))
	{
		return false;
	}

	StarSystem::Way const sight = StarSystem::Times(toHole, 1.0 / holeKm);
	double const behindKm = PulsarLens::BehindKm(systemNow, clock, systemPulsar, systemSun, sight);

	// the most it reaches behind the hole, along this line of sight, over one turn of it (above), worked out again once a second
	static ULONGLONG mostAt = 0;
	static double mostKm = 0.0;

	if (!mostAt || now - mostAt >= 1000)
	{
		mostKm = PulsarLens::MostBehindKm(systemNow, clock, systemPulsar, systemSun, sight);
		mostAt = now;
	}

	double const f = PulsarLens::F(behindKm, mostKm);
	double const hidden = PulsarLens::Hidden(f);
	float const *const look = SunLight_SkyLook();
	double const shadowRadians = kHoleShadowOfDisc * kHoleDiscInsideDegrees * (double)look[15] * StarSystem::kDegree;

	// ITS BEAMS AT THEIR OWN DEPTH (above): the way to the pulsar and the way one beam points, as the camera sees them, as its own drawing has
	// them (DrawTheSystemsBodies), its beams' size to its distance, and how much f grows along a beam. Wherever the pulsar is: under the
	// horizon the shader cuts its beams at the horizon's line (lightLensBody.psh, THE HORIZON CUTS THE BEAMS), so they sink a part at a time.
	// (Until 2026-12-15 there were none once its middle was a degree under, and its jets went all at once while most of them were still up)
	float view[12];
	float wayCam[3] = { 0.0f, 0.0f, 0.0f }, beamCam[3] = { 0.0f, 0.0f, 0.0f };
	float beamsSize = 0.0f, slope = 0.0f;

	ToyShadows_ViewMatrix(view);

	for (int which = 0; which < systemSkyCount; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];

		if (sky.body != systemPulsar || !(sky.distanceKm > 0.0))
		{
			continue;
		}

		float beamWorld[3];

		SunSums::JetWay(sky.way, PulsarTurnedAt(now), beamWorld, (float)systemNow.bodies[systemPulsar].axisTilt / 100.0f);   // leaned by its own axis tilt
		SunSums::WayToSunForCamera(view, sky.way, wayCam);
		SunSums::WayToSunForCamera(view, beamWorld, beamCam);
		beamsSize = systemPulsarBeams ? PulsarBeamsSize(sky.distanceKm) : 0.0f;   // 0: no beams (layout 3, its record's beams off)

		double const away = (double)beamCam[0] * wayCam[0] + (double)beamCam[1] * wayCam[1] + (double)beamCam[2] * wayCam[2];
		double const acrossX = beamCam[0] - wayCam[0] * away, acrossY = beamCam[1] - wayCam[1] * away, acrossZ = beamCam[2] - wayCam[2] * away;
		double const shows = sqrt(acrossX * acrossX + acrossY * acrossY + acrossZ * acrossZ);

		slope = (float)PulsarLens::BeamSlope(away, shows, sky.distanceKm, shadowRadians, mostKm);
	}

	StarSystem::Body const &star = systemNow.bodies[systemPulsar];
	float const numbers[kPulsarLensNumbers] =
	{
		sunNumbers[0], sunNumbers[1], sunNumbers[2], (float)shadowRadians,
		look[0], look[1], look[2], look[SunSums::kSkyLookHole + 1],
		look[24], look[25], look[26], look[SunSums::kSkyLookHole + 3],
		// c4.w: 1 with a ground, whose horizon cuts the beams; a ship as the home has no horizon, and its pulsar's beams are whole anywhere
		(float)f, (float)hidden, (float)fmod((double)(now - systemStartedAt) / 1000.0, 1000.0), (HomeShipNow() < 0) ? 1.0f : 0.0f,
		wayCam[0], wayCam[1], wayCam[2], beamsSize,
		beamCam[0], beamCam[1], beamCam[2], slope,
		(float)star.red / 255.0f, (float)star.green / 255.0f, (float)star.blue / 255.0f, (float)PulsarLens::FBefore(behindKm, mostKm),
	};

	memcpy(lens, numbers, sizeof(numbers));

	// every five seconds, the log says how far behind the hole the pulsar is and what its lens does, by the machine's clock as the film stamps
	// it (every half second until 2026-12-14: with the beams' line, about a seventh of a long editing session's log)
	static ULONGLONG saidAt = 0;

	if (now - saidAt >= kPulsarSaidEveryMs)
	{
		char said[280];
		SYSTEMTIME at;

		saidAt = now;
		GetLocalTime(&at);
		_snprintf(said, sizeof(said) - 1, "star system: the pulsar's lens at %02d:%02d:%02d.%03d: hour %.2f; the pulsar %.0f km behind the hole, of %.0f at the most"
			" this turn along this line of sight: f %.3f, its ring %.2f shadow radii, hidden by the hole's shadow and gas %.2f", at.wHour, at.wMinute,
			at.wSecond, at.wMilliseconds, systemHours, behindKm, mostKm, f, 2.0 * sqrt(f), hidden);
		said[sizeof(said) - 1] = 0;
		LogString(said);
	}

	return true;
}

// THE OTHER STARS' SKY PICTURE FOR THIS FRAME (SkyPictureForTheStars): made, its sixteen numbers for this frame's view, and the picture
struct StarsSky
{
	bool made = false;
	float numbers[16] = {};
	IDirect3DTexture9 *picture = 0;
};

// WHERE THE SKY IS DRAWN (added 2026-12-15 for the AvP port, so that every renderer draws the star system's bodies and the aurora from the same
// sums): with Direct3D 9 its card and the frame's depth picture (SunLight_Draw); with any other renderer its whole-screen passes and the frame's
// pictures (SunLight_DrawThroughTheSeam). Each renderer sets its own two and leaves the others 0
struct SkyDrawnOn
{
	LPDIRECT3DDEVICE9 device;            // Direct3D 9's card
	IDirect3DTexture9 *depth;            // and the frame's picture of how far away each pixel is
	RenderBackend *passes;               // any other renderer's whole-screen passes (light_passes.h)
	const LightPassPictures *pictures;   // and the frame's pictures they read
};

// Whether the sky can be drawn there: with Direct3D 9 with the frame's depth picture, as it always was; with any other renderer with its passes
static bool SkyCanBeDrawn(const SkyDrawnOn &on)
{
#ifdef USE_D3D9
	return on.depth != 0;
#else
	return on.passes && on.pictures;
#endif
}

// A PLANET'S OR A MOON'S PICTURE AS THE BODIES' PASS READS IT (THE PICTURE AND THE AIR, below; added 2026-12-15 for the AvP port): with
// Direct3D 9 the card's own texture, the editor's or the game's picture's (0 for none); with any other renderer the game's own picture,
// which its pass puts on the card itself (light_passes.cpp; MISSING_TEXTURE for none, asked for each time: the renderer makes that picture at
// its start, after the game's own numbers are set)
#ifdef USE_D3D9
typedef IDirect3DTexture9 *BodyPicture;

static BodyPicture NoBodyPicture()
{
	return 0;
}

static BodyPicture BodyPictureOf(texID_t picture)
{
	return Tex_GetTexture(picture);
}
#else
typedef texID_t BodyPicture;

static BodyPicture NoBodyPicture()
{
	return MISSING_TEXTURE;
}

static BodyPicture BodyPictureOf(texID_t picture)
{
	return picture;
}
#endif

// part (THE BODIES BEHIND A BLACK HOLE, sun_light.h SunSums::DrawnBeforeTheSunsPass): 1 draws only the bodies drawn before the sun's pass,
// 2 only the others, after it, 0 every body (under any sun but a hole in a star system, SunLight_Draw draws them all after its pass); 3 only
// the pulsar, on its own picture, with no light on the map (THE PULSAR'S OWN LENS, above).
// ONE SKY FOR EVERY PART: SunLight_Draw works the sky out (PlaceTheSunNow) and gets the other stars' sky picture (starsSky) once a frame,
// before any part, so every part reads the same clock and the same picture. Else a body crossing the hole's distance between two parts
// could be drawn in both, or in neither, for that frame
static void DrawTheSystemsBodies(const SkyDrawnOn &on, int part, const StarsSky &starsSky)
{
	if (!systemOn || !SkyCanBeDrawn(on) || d3d.skyBodyEffect == kNullEffectID)
	{
		return;
	}

	float view[12];
	float up[3], upForCamera[3], north[3], northForCamera[3];

	ToyShadows_ViewMatrix(view);
	SunSums::WayToSun(0.0f, 90.0f, up);
	SunSums::WayToSunForCamera(view, up, upForCamera);
	SunSums::WayToSun(0.0f, 0.0f, north);
	SunSums::WayToSunForCamera(view, north, northForCamera);

	// HOW MUCH OF THE SKY'S OWN LIGHT IS IN FRONT OF A BODY: by day the air between the eye and a body glows, so its dark side shows the
	// sky's colour, as our Moon's does by day, and its lit side adds to it; by night nothing is in front, and it hides the stars behind
	// it. From the sun's height through twilight, 0 at its end to 1 as far over the horizon. Real in kind; the numbers are picked.
	// Under a black hole, none at any hour: its sky is a night whatever its height (AirColourLeft, SunLight_HidesTheStars), so a body in
	// front of the hole hides all behind its disc, the hole's shadow and gas and the stars (tests/hole_gas_test.cpp, A BODY IN FRONT OF A
	// BLACK HOLE). Gone by the height alone, a hole high in the sky made every body there see-through
	float const sunUp = (placeHeight + SunSums::kTwilightEnds) / (2.0f * SunSums::kTwilightEnds);
	float const dayShare = (!SunLight_IsOn() || holeAsked || HomeShipNow() >= 0) ? 0.0f : pulsarIsSun ? PulsarSunFlashNow() : (sunUp > 1.0f) ? 1.0f : (sunUp > 0.0f) ? sunUp : 0.0f;

	// THE OTHER STARS' LIGHT ON THE MAP (second_sun.h says what each star does; lightSkyBody.psh draws it; added 2026-12-08 for the AvP port,
	// star system slice 5). Each star's light is the sun's strength (as the level or the launch words put it) times its share of the sun's light
	// (SecondSun::ShareOf), less what this world's air and lattice take at its height, as the sun's rays are (SunLight_ForThisFrame). Only with
	// the sun in the map's sky, to measure by, and the sky picture, which says what is under the open sky
	int sunAt = -1;

	for (int which = 0; which < systemSkyCount; which++)
	{
		sunAt = (systemSky[which].body == systemSun) ? which : sunAt;
	}

	// whether a body is drawn in this part (above): before the sun's pass under a hole when farther than it, else after
	auto inThisPart = [&](int which)
	{
		if (part == 3)
		{
			return systemSky[which].body == systemPulsar;
		}

		bool const before = sunAt >= 0 && SunSums::DrawnBeforeTheSunsPass(systemSky[which].distanceKm, systemSky[sunAt].distanceKm, holeAsked);

		return part == 0 || (part == 1) == before;
	};

	bool const starsLight = part != 3 && otherStarsLight && sunAt >= 0 && starsSky.made;
	SunSums::Air const &air = SunLight_AirNow();
	bool const underALattice = SunSums::AirIsALattice(SunSums::AirOf(AirInUse()));
	bool const inALattice = underALattice && HomeShipNow() < 0;   // a ship has none round it (SunLight_ForThisFrame); the world it goes round still sits closer (below)
	float const strength = (float)sunNow.strength / 100.0f;
	// every five seconds, the log says where every body is and what the stars give the map, so a run's log can be set beside its film
	static ULONGLONG saidAt = 0;
	ULONGLONG const now = SkyClockNow();
	bool const sayNow = part != 1 && part != 3 && now - saidAt >= 5000;   // said once, from the part after the sun's pass
	std::string shares;

	// THE SECOND SUN (ruled 2026-12-08: both suns cast shadows): the star but the sun giving the most light (SecondSun::PickIn), while its rays
	// reach the map. It is lit as the sun's rays are, with its own shadow picture (SecondSunPicture); every star after it keeps the soft light
	int const secondSun = (starsLight && secondSunShadows) ? SecondSun::PickIn(systemNow, systemSky, systemSkyCount, systemSun) : -1;

	// THE PULSAR (above): how far through its turn it is, from the system's clock
	float const pulsarTurned = PulsarTurnedAt(now);

	float secondSunNumbers[16] = {};
	IDirect3DTexture9 *secondSunPicture = 0;
	bool const secondShadows = secondSun >= 0 && inThisPart(secondSun) && SunSums::DirectLeft((float)systemSky[secondSun].height) > 0.0f &&
		SecondSunPicture(on.device, (float)systemSky[secondSun].bearing, (float)systemSky[secondSun].height,
			(float)(systemSky[secondSun].width / StarSystem::kOurSunDegrees), secondSunNumbers, &secondSunPicture);

	// A STAR'S DISC IS DRAWN AS THE SUN'S IS (DrawTheSun): by the square root of its true width (DiscDrawnFor), from under a lattice wider
	// by how much closer the world sits (CloserUnderThickness, the same thickness the sun's disc uses), and never under kSmallestDisc or
	// over kWidestDisc of ours; a width that is not a number gets the smallest
	float const closer = underALattice ? SunSums::CloserUnderThickness(ThicknessNow()) : 1.0f;

	// A BODY IN FRONT OF THE SUN (2026-12-08: an eclipse by day showed the sun through the body in front of it): the way to the sun, as the
	// camera sees it, and the cosines of its drawn disc's inner and outer edges (lightSun.psh's kDiscInsideDegrees and kDiscOutsideDegrees,
	// 1.5 and 1.8 degrees, times its drawn width; a diffusing lattice spreads the sun's disc a little wider, which this doesn't follow).
	// Each body nearer than the sun gets them. Under a black hole none does: a hole has no eclipse (EclipseSums::SunCoverShown), and its
	// shadow is drawn by its own pass, so the body is drawn over it as over the sky
	float sunWay[3] = { 0.0f, 0.0f, 0.0f };
	float sunInside = 3.0f, sunOutside = 2.0f;   // past any cosine: no disc to hide
	double sunKm = -1.0;
	// how far from its middle the sun's disc reaches as drawn, in degrees: where the soft edge of the part a body hides starts (skyBody.fxh,
	// onSunDisc)
	double sunReach = 0.0;
	// THE ECLIPSE'S LOOK (2026-12-08; lightSkyBody.psh says each): the sun's drawn radius on the card and its own colour; which body covers
	// it most (the nearest middle among the nearer bodies that touch its drawn disc), and the corona's and the diamond ring's strengths
	float sunDrawnRadius = 0.0f, sunColour[3] = { 0.0f, 0.0f, 0.0f };
	int coverBody = -1;
	float corona = 0.0f, ring = 0.0f;

	for (int which = 0; which < systemSkyCount; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];

		if (sky.body == systemSun && !holeAsked && !pulsarIsSun)
		{
			// its drawn width in times ours (EclipseSums::DrawnWidth gives degrees across, to the middle of the soft edge each side)
			double const sunDrawn = EclipseSums::DrawnWidth(sky.width, true, closer) / (2.0 * 1.65);

			SunSums::WayToSunForCamera(view, sky.way, sunWay);
			sunInside = (float)cos(1.5 * (double)sunDrawn * StarSystem::kDegree);
			sunOutside = (float)cos(1.8 * (double)sunDrawn * StarSystem::kDegree);
			sunReach = acos((double)sunOutside - 0.00015) / StarSystem::kDegree;
			sunKm = sky.distanceKm;
			// the drawn disc's radius is taken half way across its soft edge, 1.65 times its drawn width, as a star body's is below
			sunDrawnRadius = (float)tan(1.65 * (double)sunDrawn * StarSystem::kDegree);
			sunColour[0] = (float)systemNow.bodies[sky.body].red / 255.0f;
			sunColour[1] = (float)systemNow.bodies[sky.body].green / 255.0f;
			sunColour[2] = (float)systemNow.bodies[sky.body].blue / 255.0f;
		}
	}

	int sunAtHere = -1;

	for (int other = 0; other < systemSkyCount; other++)
	{
		sunAtHere = (systemSky[other].body == systemSun) ? other : sunAtHere;
	}

	// THE BODY COVERING THE SUN MOST, which gets the eclipse's look (EclipseSums::CoveringBody): each body's distance from the sun on the sky,
	// how wide it covers (CoverWidthOf: 0 for the pulsar) and how far off it is; and none covers a black hole (above)
	EclipseSums::CoverCandidate candidates[StarSystem::kMostBodies] = {};

	for (int which = 0; which < systemSkyCount && sunAtHere >= 0; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];
		StarSystem::InTheSky const &sun = systemSky[sunAtHere];
		double const dot = (double)sky.way[0] * sun.way[0] + (double)sky.way[1] * sun.way[1] + (double)sky.way[2] * sun.way[2];
		double const apart = acos(dot > 1.0 ? 1.0 : dot < -1.0 ? -1.0 : dot) / StarSystem::kDegree;

		candidates[which] = { apart, CoverWidthOf(sky), sky.distanceKm };
	}

	if (sunAtHere >= 0 && !holeAsked)
	{
		coverBody = EclipseSums::CoveringBody(candidates, systemSkyCount, sunAtHere, DrawnWidthOf(systemSky[sunAtHere]), systemSky[sunAtHere].distanceKm);
	}

	// THE CORONA shows as the cover reaches the whole disc; THE DIAMOND RING flares as it nears the whole and goes as it gets there, about a
	// second each way at the eclipse test's pace. Picked. AN ANNULAR ECLIPSE HAS NEITHER: a body narrower than the star never covers it
	// whole (each at its drawn width), a ring of the star stays round it, and neither is drawn for it (EclipseSums)
	bool const coversWhole = coverBody >= 0 && sunAtHere >= 0 && CoverWidthOf(systemSky[coverBody]) >= DrawnWidthOf(systemSky[sunAtHere]);

	corona = EclipseSums::CoronaStrength(systemSunCovered, coversWhole);
	ring = EclipseSums::RingStrength(systemSunCovered, coversWhole);

	// A SHIP AS THE HOME HAS NO GROUND AND NO HORIZON (ship_record.h, layout 2): a body under the horizon is on the sky as any other, so it is drawn
	// whatever its height, and the shader's test for above the horizon (skyBody.fxh, lightSkyPulsar.psh: a look's dot with the sky's up, c4) is given the
	// way to the body in the sky's up's place, which every look at its disc passes
	bool const noHorizon = HomeShipNow() >= 0;
	float lines[StarSystem::kMostBodies * kSkyBodyNumbers];
	BodyPicture wraps[StarSystem::kMostBodies];    // a planet's or a moon's picture and its clouds' (THE PICTURE AND THE AIR, below)
	BodyPicture clouds[StarSystem::kMostBodies];
	int count = 0;

	std::fill(wraps, wraps + StarSystem::kMostBodies, NoBodyPicture());
	std::fill(clouds, clouds + StarSystem::kMostBodies, NoBodyPicture());
	unsigned int pulsarsAt = 0u;   // one bit for each of them that is a pulsar, drawn by its own shader (PixelLights_AddSkyBodies)
	unsigned int holesAt = 0u;     // and for each black hole that is not the map's sun, drawn by its own (lightSkyHoleBody.psh)
	unsigned int ringAt = 0u;      // and for each planet that wears a ring (sky_ring.h): lightSkyRing.psh draws its two halves round it
	float ringNumbers[StarSystem::kMostBodies * SkyRing::kNumbers] = {};
	// how far a black hole's soft glow reaches, in its shadow's radii (lightSkyHoleBody.psh kGlowEnd): its drawn half-width
	static double const kHoleGlowEndRadii = 7.5;
	unsigned int lookAfter = 0;   // and after which of them the eclipse's look's pass is drawn, one bit each (lightSkyEclipse.psh; below)

	for (int which = 0; which < systemSkyCount; which++)
	{
		StarSystem::InTheSky const &sky = systemSky[which];
		StarSystem::Body const &body = systemNow.bodies[sky.body];
		bool const star = DrawnAsAStar(sky.kind);   // the pulsar too (DrawnAsAStar)
		// a black hole that is not the map's sun (two in one system, 2026-12-14): sized by the same sum as the sun's hole (HoleWidthInASystem
		// of how wide it looks, its shadow kHoleShadowOfDisc and kHoleDiscInsideDegrees of that disc), its drawn half-width out to its glow's end
		bool const hole = sky.kind == StarSystem::kBlackHole && sky.body != systemSun;
		float const asked = hole ? SunSums::HoleWidthInASystem(sky.width) : (float)(sky.width / StarSystem::kOurSunDegrees);
		float const curved = (star || hole) ? SunSums::DiscDrawnFor(asked * closer) : 0.0f;
		float const discDrawn = !(curved > SunSums::kSmallestDisc) ? SunSums::kSmallestDisc : (curved > SunSums::kWidestDisc) ? SunSums::kWidestDisc : curved;
		double const holeHalf = kHoleShadowOfDisc * kHoleDiscInsideDegrees * (double)discDrawn * kHoleGlowEndRadii;
		double const half = star ? (double)discDrawn * 1.65 : hole ? (holeHalf < 75.0 ? holeHalf : 75.0) : sky.width / 2.0;

		// THE BEAMS REACH FARTHER THAN THE DISC (fixed 2026-12-15, asked of the pulsar setting by the hole: its jets went all at once): a
		// pulsar with beams is under the horizon only when its beams are too (PulsarBeamsReachDegrees); till then the shader cuts them at the
		// horizon's line (lightSkyPulsar.psh, above), so they sink a part at a time
		double const beamsReach = (IsSkyPulsar(sky.body) && PulsarBeamsOf(sky.body)) ? PulsarBeamsReachDegrees(sky.distanceKm) : 0.0;
		double const reach = (beamsReach > half) ? beamsReach : half;
		// nor is a planet under the horizon while some of its ring may be over it, the shaders cutting both at the horizon's line
		StarSystem::Ring const *const worn = RingOf(sky.body);
		bool const ringUp = worn && SkyRing::IsUp(*worn, half, sky.height);

		// the sun is its own pass's; a body wholly under the horizon isn't drawn, nor one whose half-width is not a number or so wide its
		// tangent runs away
		if ((sky.body == systemSun && !pulsarIsSun) || !(half > 0.0 && half < 80.0) || (!noHorizon && !ringUp && sky.height < -reach - 1.0) || !inThisPart(which))
		{
			continue;
		}

		float way[3], light[3], axis[3];

		SunSums::WayToSunForCamera(view, sky.way, way);
		SunSums::WayToSunForCamera(view, sky.lightWay, light);
		SunSums::WayToSunForCamera(view, sky.axis, axis);

		// the body's face: up it, the sky's up less its part along the way to the body; across it, square to both (SunSums::BodyFace)
		float upFace[3], across[3];

		if (!SunSums::BodyFace(way, upForCamera, northForCamera, upFace, across))
		{
			continue;
		}

		if (part != 3)
		{
			SeenDrawn(sky.body);
		}

		// a way on its face: across, up, and toward the eye
		auto onFace = [&](const float *w, float *out)
		{
			out[0] = w[0] * across[0] + w[1] * across[1] + w[2] * across[2];
			out[1] = w[0] * upFace[0] + w[1] * upFace[1] + w[2] * upFace[2];
			out[2] = -(w[0] * way[0] + w[1] * way[1] + w[2] * way[2]);
		};

		float lightOnFace[3], axisOnFace[3];

		onFace(light, lightOnFace);
		onFace(axis, axisOnFace);

		// a star's light on the map: its share (c7.w), and what the air leaves of each colour at its height (c5.xyz, which a star has no
		// other use for: no star lights it). A planet or a moon gives none
		float starShare = 0.0f;
		bool sunLike = false;   // the second sun: lit as the sun's rays are, with its own shadows (c5.w 1, which a star has no other use for)

		if (star && starsLight)
		{
			double const share = SecondSun::ShareOf(systemNow, sky, systemSky[sunAt]);
			float const height = (float)sky.height;
			float const leftByTheLattice = (inALattice && !latticeMirror) ? SunSums::LeftByTheLattice(height, ThicknessNow()) : 1.0f;
			float leftByTheAir[3];

			SunSums::LeftByTheAir(height, air.lossInOneAir, leftByTheAir);

			starShare = (share > 0.0) ? (float)share * strength * SunSums::DirectLeft(height) * air.raysKept * leftByTheLattice * otherStarsBoost : 0.0f;
			// and a body in front of it takes the part it covers, from its light and its shadows (EACH STAR'S COVER, PlaceFromTheSystem)
			starShare *= (float)(1.0 - systemCovered[which]);
			lightOnFace[0] = leftByTheAir[0] * air.through[0];
			lightOnFace[1] = leftByTheAir[1] * air.through[1];
			lightOnFace[2] = leftByTheAir[2] * air.through[2];
			sunLike = secondShadows && which == secondSun;

			// the launch words' stand-in pulsar flashes on the map as a pulsar sun does (SunSums::PulseAt); the record's own pulsar (kind
			// kPulsar) gives the map none, the sun or not: its beams flash the air only (PulsarSunFlashNow), and it gave none before it was drawn
			starShare *= (sky.body == systemPulsar) ? SunSums::PulseAt(pulsarTurned) : 1.0f;
			starShare = (sky.kind == StarSystem::kPulsar) ? 0.0f : starShare;

			if (sayNow)
			{
				char one[160];

				_snprintf(one, sizeof(one) - 1, "; %s at %d K: %.3f of the sun's light, %.3f on the map, %s", body.name, body.heat, share, (double)starShare,
					sunLike ? "its own shadows" : "soft, under the open sky");
				one[sizeof(one) - 1] = 0;
				shares += one;
			}
		}

		// THE PULSAR (above): the way one of its beams points (SunSums::JetWay, from the way to it and how far through its turn it is), as the
		// camera sees it, in c7.xyz, with its beams' size in c4.w: a star uses neither. And, every half second, how near its beams pass the sun.
		// Every pulsar of the system (THE PULSARS, above), each at its own turn and lean; the log follows the main one
		bool const pulsar = IsSkyPulsar(sky.body);
		float jetWorld[3] = { 0.0f, 0.0f, 0.0f }, jetForCamera[3] = { 0.0f, 0.0f, 0.0f };

		if (pulsar)
		{
			SunSums::JetWay(sky.way, PulsarTurnedOf(sky.body, now), jetWorld, (float)systemNow.bodies[sky.body].axisTilt / 100.0f);   // leaned by its own axis tilt
			SunSums::WayToSunForCamera(view, jetWorld, jetForCamera);

			static ULONGLONG beamsSaidAt = 0;

			if (sunAt >= 0 && part != 3 && sky.body == systemPulsar && now - beamsSaidAt >= kPulsarSaidEveryMs)
			{
				beamsSaidAt = now;
				SayThePulsarsBeams(systemSky[sunAt], sky, jetWorld, pulsarTurned, systemHours);
			}
		}

		// its colour: a star's own; a planet's or a moon's times the colour of the star that lights it, so under an orange star it is
		// warmer. Real. The star that lights it is the one giving it the most light (StarSystem::SkyFrom)
		float lamp[3] = { 1.0f, 1.0f, 1.0f };

		if (!star && !hole && sky.lamp >= 0)
		{
			StarSystem::Body const &lit = systemNow.bodies[sky.lamp];

			lamp[0] = (float)lit.red / 255.0f;
			lamp[1] = (float)lit.green / 255.0f;
			lamp[2] = (float)lit.blue / 255.0f;
		}

		// A PLANET'S OR A MOON'S PICTURE (planet_picture.h): its record's name when that is one of the pictures the game ships, else the
		// picture of the type nearest it by size and colour (star_picture_nearest.h, the same function the editor's Sky Map asks), worn round
		// it as the editor wears a picture (THE PICTURE AND THE AIR, below), in place of its colour. Asked each frame: after the first ask in a
		// level the answer comes from the loader's own list, and no texture is kept here past this frame, as the level's end lets them go
		unsigned char wears[StarSystem::kPictureNameBytes];
		StarPictureNearest::PictureOf(body, wears);
		texID_t const picture = star ? MISSING_TEXTURE : planetPictures.For(wears);
		bool const pictured = picture != MISSING_TEXTURE;

		// A GAS GIANT HAS BANDS: a planet wider than 50,000 km (ours are 49,000 km and up; the rocky ones 13,000 km and under). Real in kind;
		// the line between is picked
		bool const giant = !star && body.sizeKm > 50000;
		// in front of the sun: nearer than it (above)
		bool const coversSun = sunKm > 0.0 && sky.distanceKm < sunKm;
		bool const coversMost = (which == coverBody);

		// THE PICTURE AND THE AIR (added 2026-12-14 for the AvP port: skyBodyLook.fxh BodyWears): a planet's or a moon's picture
		// and clouds' picture where the editor gives them (R_EditorSkyBodyWears), else its record's own picture, its picture's ways on its face, and
		// its air's numbers by the game's own sum (SunSums::AirLookOf), with its wind's turn: the editor's, else kWindByDefault's
		float wrapMiddle[4] = {}, wrapEast[4] = {}, airClear[4] = {}, airLoss[4] = {}, cloudLook[4] = {}, airMore[4] = {}, haloLook[4] = {};

		if (!star && !pulsar && !hole)
		{
			BodyPicture wrap = NoBodyPicture(), cloudPicture = NoBodyPicture();
			float cloudTurn = SunSums::CloudTurnOf((double)SunSums::kWindByDefault, systemHours, (double)body.sizeKm);
			float middleWay[3], eastWay[3];

#ifdef USE_D3D9   // the level editor draws with Direct3D 9 only, so only there can it give a picture
			R_EditorSkyBodyWears(on.device, sky.body, &wrap, &cloudPicture, &cloudTurn);
#endif
			// the game: the record's own picture (planet_picture.h), the editor gives none
			wrap = (wrap == NoBodyPicture() && pictured) ? BodyPictureOf(picture) : wrap;
			SunSums::WayToSunForCamera(view, sky.middle, middleWay);
			SunSums::WayToSunForCamera(view, sky.east, eastWay);
			onFace(middleWay, wrapMiddle);
			onFace(eastWay, wrapEast);
			wrapMiddle[3] = (wrap != NoBodyPicture()) ? 1.0f : 0.0f;
			SunSums::AirLookOf(body.airKind, body.airTint, airClear, airLoss, cloudLook, &airMore[1]);
			SunSums::HaloLookOf(body.airKind, body.airTint, haloLook, &airMore[1]);   // its halo: the air's own fog, scaled down (THE HALO OF ITS AIR)
			// the game's clouds: the one clouds' picture every air wears, as the editor's Sky Map does (kCloudWrapName, above)
			if (cloudPicture == NoBodyPicture() && airClear[3] > 0.5f)
			{
				texID_t const cloudWrap = planetPictures.For(kCloudWrapName);
				cloudPicture = (cloudWrap != MISSING_TEXTURE) ? BodyPictureOf(cloudWrap) : NoBodyPicture();
			}

			cloudLook[3] = (cloudPicture != NoBodyPicture() && airClear[3] > 0.5f) ? 1.0f : 0.0f;
			airMore[0] = cloudTurn;
			wraps[count] = wrap;
			clouds[count] = cloudPicture;
		}

		// c4's .xyz: the sky's up; with no horizon the way to the body, leaned a little toward the sky's up so that the eclipse's side is still defined
		float skyUpGiven[3] = { upForCamera[0], upForCamera[1], upForCamera[2] };

		if (noHorizon)
		{
			float const lean[3] = { way[0] + 0.02f * upForCamera[0], way[1] + 0.02f * upForCamera[1], way[2] + 0.02f * upForCamera[2] };
			float const length = sqrtf(lean[0] * lean[0] + lean[1] * lean[1] + lean[2] * lean[2]);

			for (int k = 0; k < 3; k++)
			{
				skyUpGiven[k] = (length > 0.0f) ? lean[k] / length : way[k];
			}
		}

		float *const line = &lines[count * kSkyBodyNumbers];
		float const numbers[kSkyBodyNumbers] =
		{
			way[0], way[1], way[2], (float)tan(half * StarSystem::kDegree),
			// how bright it is drawn: a star's disc less the part of it covered (EACH STAR'S COVER), any other body 1
			across[0], across[1], across[2], star ? (float)(1.0 - systemCovered[which]) : 1.0f,
			upFace[0], upFace[1], upFace[2], star ? 1.0f : 0.0f,
			// a giant's bands; the pulsar's beams' size, but none on its own picture (THE PULSAR'S OWN LENS: lightLensBody.psh draws them)
			skyUpGiven[0], skyUpGiven[1], skyUpGiven[2], giant ? 1.0f : (pulsar && part != 3 && PulsarBeamsOf(sky.body)) ? PulsarBeamsSize(sky.distanceKm) : 0.0f,
			// its dark side keeps a fiftieth of the light: from the other stars and the sky. Picked. 2 more for the pulsar while it is on its own
			// picture, in the frame's own drawing (THE PULSAR'S OWN LENS)
			lightOnFace[0], lightOnFace[1], lightOnFace[2], (sunLike ? 1.0f : 0.02f) + ((pulsarLensThisFrame && sky.body == systemPulsar && part != 3) ? 2.0f : 0.0f),
			(float)body.red / 255.0f * lamp[0], (float)body.green / 255.0f * lamp[1], (float)body.blue / 255.0f * lamp[2], dayShare,
			pulsar ? jetForCamera[0] : axisOnFace[0], pulsar ? jetForCamera[1] : axisOnFace[1], pulsar ? jetForCamera[2] : axisOnFace[2], starShare,
			// c17 and c18: the sun's disc behind it, for a body in front of the sun (3 and 2: past any cosine, nothing to hide)
			sunWay[0], sunWay[1], sunWay[2], coversSun ? sunOutside : 2.0f,
			coversSun ? sunInside : 3.0f, 0.0f, 0.0f, 0.0f,
			// c19 and c20: for the body covering the sun most, THE CORONA's and THE DIAMOND RING's strengths, the sun's drawn radius on the
			// card and how much of it is covered (THE GLARE), then the sun's own colour; 0s for any other
			coversMost ? corona : 0.0f, coversMost ? ring : 0.0f, coversMost ? sunDrawnRadius : 0.0f, coversMost ? (float)systemSunCovered : 0.0f,
			sunColour[0], sunColour[1], sunColour[2], 0.0f,
			// c28 to c34: a planet's or a moon's picture, air, clouds and halo (THE PICTURE AND THE AIR, above); 0s for any other
			wrapMiddle[0], wrapMiddle[1], wrapMiddle[2], wrapMiddle[3],
			wrapEast[0], wrapEast[1], wrapEast[2], 0.0f,
			airClear[0], airClear[1], airClear[2], airClear[3],
			airLoss[0], airLoss[1], airLoss[2], airLoss[3],
			cloudLook[0], cloudLook[1], cloudLook[2], cloudLook[3],
			airMore[0], airMore[1], 0.0f, 0.0f,
			haloLook[0], haloLook[1], haloLook[2], haloLook[3],
		};

		memcpy(line, numbers, sizeof(numbers));
		pulsarsAt |= pulsar ? (1u << count) : 0u;
		holesAt |= hole ? (1u << count) : 0u;
		// A PLANET'S RING (sky_ring.h), in the frame's own drawing (not the pulsar's own picture): its numbers in this body's row, for lightSkyRing.psh
		if (StarSystem::Ring const *const ring = (part != 3) ? worn : nullptr)
		{
			float ringAxis[3], ringAxisOnFace[3];

			SunSums::WayToSunForCamera(view, sky.ringAxis, ringAxis);
			onFace(ringAxis, ringAxisOnFace);
			SkyRing::Numbers(*ring, ringAxisOnFace, &ringNumbers[count * SkyRing::kNumbers]);
			ringAt |= 1u << count;
		}
		// THE LOOK'S PASS after this body (EclipseSums::LookPassAfter): the covering-most body, and any other in front of the sun whose disc
		// reaches the sun's, for the sky on its face; never the pulsar or a second black hole, whose own shaders never drew that sky
		lookAfter |= (!pulsar && !hole && EclipseSums::LookPassAfter(coversMost, coversSun, candidates[which].apart, half, sunReach)) ? (1u << count) : 0u;
		count++;
	}

	// where every body is, and what the stars give the map (sayNow, above)
	if (sayNow)
	{
		saidAt = now;

		std::string said = "star system: hour " + std::to_string((long long)systemHours);

		for (int which = 0; which < systemSkyCount; which++)
		{
			char one[160];

			_snprintf(one, sizeof(one) - 1, "; %s at %.1f degrees, %.1f high, %.2f wide", systemNow.bodies[systemSky[which].body].name, systemSky[which].bearing,
				systemSky[which].height, systemSky[which].width);
			one[sizeof(one) - 1] = 0;
			said += one;
		}

		LogString(said + "; " + std::to_string(count) + " drawn besides the sun");
		LogString(std::string("star system: the second sun's shadows: ") + (!secondSunShadows ? "off (-rendersecondsunshadowsoff)" : secondShadows ?
			std::string("on, ") + systemNow.bodies[systemSky[secondSun].body].name : secondSun >= 0 ? std::string("no picture this frame") : std::string("no second star")));
		LogString(std::string("star system: the other stars' light: ") + (!otherStarsLight ? "off (-rendersecondsunoff)" : !starsLight ? "none (no sky picture)" : (otherStarsBoost != 1.0f ? "under the open sky, " + std::to_string((int)otherStarsBoost) + " times as strong (-rendersecondsunboost)" : std::string("under the open sky"))) + shares);
	}

	// THE PULSAR'S OWN LENS (above): c16 says whether this is the pulsar's own picture, and the least radius it is drawn at there
	float const ownPicture[4] = { part == 3 ? 1.0f : 0.0f, part == 3 ? kPulsarLeastPixels : 0.0f, 0.0f, 0.0f };

	// a second black hole's own numbers (lightSkyHoleBody.psh): its gas turned by the machine's clock and its disc tilted as the sun hole's,
	// brighter at night, and its shadow's share of its drawn half-width
	float const holeNumbers[4] = { SunSums::HoleTurnedAt(SkyDriftNow()), SunSums::kHoleTilt, AirColourLeft() <= 0.0f ? SunSums::kHoleNightBrighter : 0.0f,
		(float)(1.0 / kHoleGlowEndRadii) };

	// the developer's word asked for a ring round a body that is not a planet of this level's system: none is drawn, said once
	SkyRing::Ask const &ringAsked = SkyRing::Asked();

	if (ringAsked.asked && !RingOf(ringAsked.body))
	{
		static bool ringToldNo = false;

		if (!ringToldNo)
		{
			ringToldNo = true;
			LogString("sky ring: body " + std::to_string(ringAsked.body) + " is no planet of this level's star system, so no ring is drawn (said once)");
		}
	}

	// each renderer draws them with its own passes (SkyDrawnOn): with any other than Direct3D 9, the sky picture and the second sun's as its
	// passes read them
#ifdef USE_D3D9
	PixelLights_AddSkyBodies(on.device, on.depth, lines, count, starsSky.picture, starsSky.numbers, secondSunPicture, secondSunNumbers, ownPicture, pulsarsAt, lookAfter,
		wraps, clouds, holesAt, holeNumbers, ringAt, ringNumbers);
#else
	LightPasses_AddSkyBodies(*on.passes, *on.pictures, lines, count, starsSky.picture ? SunPictures_ForThePasses(kSunPictureSky) : 0, starsSky.numbers,
		secondSunPicture ? SunPictures_ForThePasses(kSunPictureSecond) : 0,
		secondSunNumbers, ownPicture, pulsarsAt, lookAfter, wraps, clouds, holesAt, holeNumbers, ringAt, ringNumbers);
#endif
}

// HOW MUCH OF THE AURORA SHOWS this moment, 0 to 1, for an aurora this strong (aurora_sums.h, AuroraSums::ShownFor): the night sky's own light,
// the stars' own (NightSkyLight), and the aurora's own sum on it: all of it on a night at any hour
static float AuroraShow(float strength)
{
	double const light = NightSkyLight();

	return (light < 0.0) ? 1.0f : (float)AuroraSums::ShownFor(light, strength);
}

// THE AURORA over the world the map stands on (aurora_sums.h says what it is and which worlds have one; added 2026-12-14 for the AvP port,
// the calm ovals): lightSkyAurora.psh's numbers for this frame, every way turned for the camera, and its pass. Only in a star system,
// only on a world with a field, and only as much as the night lets it show (AuroraShow).
// THE WAYS: the map's north is the way to its world's spin pole along the ground (star_system.h, GroundAt), so the pole, from the world's
// middle, is the way at bearing 0 as high as the map is from the equator (its latitude). Noon is the way to the star with the pole's part
// taken out; with the star on the pole, any way square to it does
static void DrawTheAurora(const SkyDrawnOn &on)
{
	if (!systemOn || !SkyCanBeDrawn(on) || d3d.skyAuroraEffect == kNullEffectID || systemNow.standsOn < 0 || systemNow.standsOn >= systemNow.count)
	{
		return;
	}

	StarSystem::Body const &home = systemNow.bodies[systemNow.standsOn];

	// Shielded when the air is the planetary shield: its threads show with a field or without one (aurora_sums.h, THE SHIELD'S THREADS)
	bool const shielded = std::string(SunSums::AirOf(AirInUse()).name) == SunSums::kShieldAir;
	bool const field = AuroraSums::HasField(home.field, home.airKind);

	if ((!field && !shielded) || !(home.sizeKm > 0))
	{
		return;
	}

	AuroraSums::Look const &look = AuroraSums::LookOf(AirInUse());

	// THE SURGE UNDER A PULSAR'S BEAM (aurora_sums.h): how directly the system's pulsar sweeps this world, by its lean (its axis tilt), and
	// its flash this moment (SunSums::PulsarAirFlash); none without a pulsar
	float directness = 0.0f, flash = 0.0f;
	int turns = 0;

	if (systemPulsar >= 0 && systemPulsar < systemNow.count)
	{
		float const lean = (float)systemNow.bodies[systemPulsar].axisTilt / 100.0f;

		directness = SunSums::BeamDirectness(lean);
		flash = SunSums::PulsarAirFlash(lean, PulsarTurnedAt(SkyClockNow()));
		turns = systemPulsarTurns;
	}

	AuroraSums::Surge const surge = AuroraSums::SurgeFor(shielded, directness, turns, flash);
	float const shown = AuroraShow(surge.shownStrength) * look.strength;
	float const bright = field ? shown * surge.bright : 0.0f;
	float const threads = shown * surge.threads;

	if (!(bright > 0.0f) && !(threads > 0.0f))
	{
		return;
	}

	float view[12];
	float up[3], pole[3], star[3];

	ToyShadows_ViewMatrix(view);
	SunSums::WayToSun(0.0f, 90.0f, up);
	SunSums::WayToSun(0.0f, (float)systemNow.latitude / 100.0f, pole);
	SunLight_WayNow(star);

	float const onPole = star[0] * pole[0] + star[1] * pole[1] + star[2] * pole[2];
	float noon[3] = { star[0] - pole[0] * onPole, star[1] - pole[1] * onPole, star[2] - pole[2] * onPole };
	float noonLength = sqrtf(noon[0] * noon[0] + noon[1] * noon[1] + noon[2] * noon[2]);

	if (!(noonLength > 0.001f))
	{
		// the star on the pole, or no way to it: the way square to the pole along the ground's east, which is (1, 0, 0) in the world
		noon[0] = 1.0f;
		noon[1] = 0.0f;
		noon[2] = 0.0f;
		noonLength = 1.0f;
	}

	noon[0] /= noonLength;
	noon[1] /= noonLength;
	noon[2] /= noonLength;

	float const side[3] = { pole[1] * noon[2] - pole[2] * noon[1], pole[2] * noon[0] - pole[0] * noon[2], pole[0] * noon[1] - pole[1] * noon[0] };
	float upCam[3], poleCam[3], noonCam[3], sideCam[3];

	SunSums::WayToSunForCamera(view, up, upCam);
	SunSums::WayToSunForCamera(view, pole, poleCam);
	SunSums::WayToSunForCamera(view, noon, noonCam);
	SunSums::WayToSunForCamera(view, side, sideCam);

	// the clock the curtains drift by, taken round every 1000 seconds (lightSkyAurora.psh, THE CURTAINS' DRIFT), a whole number of times
	// faster under a surge, so its round still joins up
	float const seconds = (float)((SkyDriftNow() * (ULONGLONG)surge.faster) % 1000000ULL) / 1000.0f;
	float const degree = 3.14159265f / 180.0f;
	float const numbers[32] =
	{
		upCam[0], upCam[1], upCam[2], (float)home.sizeKm / 2.0f,
		poleCam[0], poleCam[1], poleCam[2], seconds,
		noonCam[0], noonCam[1], noonCam[2], bright,
		(float)look.top[0] / 255.0f, (float)look.top[1] / 255.0f, (float)look.top[2] / 255.0f,
		(AuroraSums::OvalFromPole(AuroraSums::kOvalMidnight, home.fieldStrength) + surge.midnight - AuroraSums::kOvalMidnight) * degree,
		(float)look.middle[0] / 255.0f, (float)look.middle[1] / 255.0f, (float)look.middle[2] / 255.0f,
		(AuroraSums::OvalFromPole(AuroraSums::kOvalNoon, home.fieldStrength) + surge.noon - AuroraSums::kOvalNoon) * degree,
		(float)look.fringe[0] / 255.0f, (float)look.fringe[1] / 255.0f, (float)look.fringe[2] / 255.0f, surge.halfWide * degree,
		sideCam[0], sideCam[1], sideCam[2], threads,
		surge.threadsThin, surge.threadsFrom, surge.threadsFlicker, 0.0f,
	};

	// each renderer draws it with its own pass (SkyDrawnOn); with Direct3D 9 timed (THE AURORA'S TIME ON THE CARD)
#ifdef USE_D3D9
	AuroraTimer *const timer = StartAnAuroraTimer(on.device);

	PixelLights_AddAurora(on.device, numbers);
	EndTheAuroraTimer(timer);
#else
	LightPasses_AddAurora(*on.passes, *on.pictures, numbers);
#endif
}

#ifdef USE_D3D9   // a level's ships in the sky: with Direct3D 9 only, for now (at the top), down to SunLight_SkyShipsWords
// A LEVEL'S SHIPS IN THE SKY (ship_record.h; added 2026-12-14 for the AvP port). Each ship the level holds (AvPxData_Ships) is a
// real model: its triangles go to the card once for a level, and each frame it is drawn as a shape in the sky with its own shaders
// (lightSkyShip.vsh and .psh), where its orbit puts it at the sky's clock, turned as its record says, lit by the sun from where the ship
// is, and only where the eye sees the sky. Asked 2026-12-14: "the ship should nto be hacked in the shader but sent to the GPU
// and just drawn on the sky like a shape that can be seen from far away". Where it is and how it is turned are worked out every frame and
// sent with each draw, never put into its triangles, so a ship that moves (along a track, later) needs nothing new here. How it is drawn (ours, 2026-12-14):
//   - each ship is put at a fixed distance in the camera's space (kShipDrawnAt), the way its middle is seen, and made as big there as it
//     looks from where the eye is (ShipRecord::DrawnDegrees: its true size, never under its record's apparent size). Only the way to it and
//     its size on the sky matter to the eye; the true kilometres would be past what the card's depth can hold
//   - its parts hide each other with a depth picture of the ship's own (shipDepth), cleared for each ship, with a near and far edge just
//     round it, since the frame's own depth holds the level and its sky has none
//   - the level hides it where the level was drawn (the frame's colours, as the sky's bodies are), and the horizon below it
//   - the body it goes round hides it while it is farther than that body: the pixels whose look falls inside that body's disc
// Not yet (later pieces): the day sky's glow in front of it, the shadow of the body it goes round, the light of a system's other stars,
// and a body other than its own hiding it.
static double const kShipDrawnAt = 10000.0;   // how far from the eye each ship is drawn, in the camera's units (game units)

struct ShipCorner
{
	float place[3];    // the model's point, in steps
	float normal[3];   // its face's outward way, in the model's space: (p1 - p0) x (p2 - p0), as the record says
	float onPicture[2];
};

struct ShipOnCard
{
	IDirect3DVertexBuffer9 *corners;
	IDirect3DTexture9 *picture;
	int triangles;
	// A TEST PROBE (SunLight_SkyShipsWords): the card's count of the pixels of it a frame showed, read a frame or more later
	IDirect3DQuery9 *counter;
	bool counting;      // asked, and not yet answered
	DWORD pixels;       // the last answer
};

// the probe's words, made each frame the ships are drawn (SunLight_SkyShipsWords)
static std::string shipWords;

static std::vector<ShipOnCard> shipsOnCard;
static bool shipsStale = true;               // set when the level's ships are forgotten or read again (SunLight_ShipsChanged), and by a reset
static IDirect3DSurface9 *shipDepth = 0;
static UINT shipDepthWidth = 0, shipDepthHeight = 0;
static D3DMULTISAMPLE_TYPE shipDepthSamples = D3DMULTISAMPLE_NONE;
static DWORD shipDepthQuality = 0;

static void ShipsGoToTheCardAgain()
{
	shipsStale = true;
}

void SunLight_ShipsChanged()
{
	ShipsGoToTheCardAgain();
}

static void GiveBackTheShips()
{
	for (size_t i = 0; i < shipsOnCard.size(); i++)
	{
		GiveBack(shipsOnCard[i].corners);
		GiveBack(shipsOnCard[i].picture);
		GiveBack(shipsOnCard[i].counter);
	}

	shipsOnCard.clear();
	GiveBack(shipDepth);
	shipDepthWidth = shipDepthHeight = 0;
	shipsStale = true;
}

// One ship's triangles and picture on the card. Its record was read as hostile bytes and checked (ShipRecord::Read): every corner's
// number names one of its points, and its picture's size and palette are whole. Each triangle gets its own three corners, so each face
// has its own outward way and the model looks faceted, as a ship made of flat plates does
static bool ShipToTheCard(LPDIRECT3DDEVICE9 device, const ShipRecord::Ship &ship, ShipOnCard *out)
{
	out->corners = 0;
	out->picture = 0;
	out->counter = 0;
	out->counting = false;
	out->pixels = 0;
	out->triangles = (int)(ship.corners.size() / 3);

	size_t const pointCount = ship.points.size() / 3;

	if (out->triangles <= 0 || ship.places.size() != ship.corners.size() * 2 || ship.palette.size() != (size_t)ShipRecord::kPaletteBytes
		|| ship.pixels.size() != (size_t)ship.width * (size_t)ship.height || ship.width <= 0 || ship.height <= 0)
	{
		return false;
	}

	UINT const bytes = (UINT)(out->triangles * 3 * sizeof(ShipCorner));
	void *at = 0;

	if (FAILED(device->CreateVertexBuffer(bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &out->corners, NULL))
		|| FAILED(out->corners->Lock(0, bytes, &at, 0)))
	{
		GiveBack(out->corners);
		return false;
	}

	ShipCorner *corner = (ShipCorner *)at;

	for (int t = 0; t < out->triangles; t++)
	{
		float p[3][3];

		for (int k = 0; k < 3; k++)
		{
			size_t const point = ship.corners[t * 3 + k];
			size_t const from = (point < pointCount) ? point * 3 : 0;   // (Read has already checked it; a wrong one would be a bug, never a read past)

			p[k][0] = (float)ship.points[from];
			p[k][1] = (float)ship.points[from + 1];
			p[k][2] = (float)ship.points[from + 2];
		}

		float const a[3] = { p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2] };
		float const b[3] = { p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2] };
		float const outward[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };

		for (int k = 0; k < 3; k++, corner++)
		{
			size_t const which = (size_t)t * 3 + k;

			memcpy(corner->place, p[k], sizeof(corner->place));
			memcpy(corner->normal, outward, sizeof(corner->normal));
			// sixteenths of a texel, over the picture's size: 0 to 1 across it, repeated past it
			corner->onPicture[0] = (float)ship.places[which * 2] / (16.0f * (float)ship.width);
			corner->onPicture[1] = (float)ship.places[which * 2 + 1] / (16.0f * (float)ship.height);
		}
	}

	out->corners->Unlock();

	// the picture: each pixel's colour number turned into its palette's colour, the top row first
	D3DLOCKED_RECT rows;

	if (FAILED(device->CreateTexture(ship.width, ship.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &out->picture, NULL))
		|| FAILED(out->picture->LockRect(0, &rows, NULL, 0)))
	{
		GiveBack(out->corners);
		GiveBack(out->picture);
		return false;
	}

	for (int y = 0; y < ship.height; y++)
	{
		DWORD *row = (DWORD *)((unsigned char *)rows.pBits + (size_t)y * rows.Pitch);

		for (int x = 0; x < ship.width; x++)
		{
			unsigned char const *colour = &ship.palette[(size_t)ship.pixels[(size_t)y * ship.width + x] * 3];

			row[x] = D3DCOLOR_ARGB(255, colour[0], colour[1], colour[2]);
		}
	}

	out->picture->UnlockRect(0);
	return true;
}

// The level's ships on the card, made once for a level (shipsStale). false while there are none to draw
static bool HaveTheShips(LPDIRECT3DDEVICE9 device)
{
	if (!shipsStale)
	{
		return !shipsOnCard.empty();
	}

	for (size_t i = 0; i < shipsOnCard.size(); i++)
	{
		GiveBack(shipsOnCard[i].corners);
		GiveBack(shipsOnCard[i].picture);
		GiveBack(shipsOnCard[i].counter);
	}

	shipsOnCard.clear();
	shipsStale = false;

	std::vector<ShipRecord::Ship> const &ships = AvPxData_Ships();

	for (size_t i = 0; i < ships.size(); i++)
	{
		ShipOnCard onCard;

		if (!ShipToTheCard(device, ships[i], &onCard))
		{
			LogString(std::string("sky ships: the card wouldn't take \"") + ships[i].name + "\", so it isn't drawn");
			onCard.triangles = 0;
		}
		else
		{
			LogString(std::string("sky ships: \"") + ships[i].name + "\" on the card, " + std::to_string(onCard.triangles) + " triangles");
		}

		shipsOnCard.push_back(onCard);
	}

	return !shipsOnCard.empty();
}

// A depth picture as big as where the frame is drawn, and of its kind of samples, for the ships' own parts to hide each other
static bool HaveTheShipsDepth(LPDIRECT3DDEVICE9 device)
{
	IDirect3DSurface9 *screen = 0;
	D3DSURFACE_DESC size;

	if (FAILED(device->GetRenderTarget(0, &screen)))
	{
		return false;
	}

	bool const sized = SUCCEEDED(screen->GetDesc(&size));
	GiveBack(screen);

	if (!sized)
	{
		return false;
	}

	if (shipDepth && shipDepthWidth == size.Width && shipDepthHeight == size.Height && shipDepthSamples == size.MultiSampleType
		&& shipDepthQuality == size.MultiSampleQuality)
	{
		return true;
	}

	GiveBack(shipDepth);

	if (FAILED(device->CreateDepthStencilSurface(size.Width, size.Height, D3DFMT_D24X8, size.MultiSampleType, size.MultiSampleQuality, TRUE,
		&shipDepth, NULL)))
	{
		shipDepth = 0;
		return false;
	}

	shipDepthWidth = size.Width;
	shipDepthHeight = size.Height;
	shipDepthSamples = size.MultiSampleType;
	shipDepthQuality = size.MultiSampleQuality;
	return true;
}

// A way in the system's frame, turned into the camera's space: through the game's world (StarSystem::InTheWorld), then the camera
static void ShipWayForCamera(const StarSystem::Ground &ground, const float *view, StarSystem::Way way, float *out)
{
	float world[3];

	StarSystem::InTheWorld(ground, way, world);
	SunSums::WayToSunForCamera(view, world, out);
}

// One ship where it is now, for its draw: false when it can't be placed (it is on the eye, or behind the camera)
struct ShipNow
{
	float vertex[7 * 4];   // lightSkyShip.vsh's c0 to c6
	float pixel[5 * 4];    // lightSkyShip.psh's c0 to c4
	double distanceKm;
	double bearing, height, degrees;
	bool fartherThanItsBody;   // farther than the body it goes round, so that body's disc hides it
	double lampFromEye;        // seen from the ship, the degrees between the star that lights it and the eye: 0 all its lit side shows, 180 none
};

static bool ShipNumbersFor(const ShipRecord::Ship &ship, const StarSystem::Way *places, const StarSystem::Ground &ground, int64_t clock,
	const float *view, const float *skyUp, ShipNow *now)
{
	using namespace StarSystem;

	// the body it goes round, as the level's check held it (projload.cpp CheckTheShips), and still in the system the sky draws
	if (ship.parent < 0 || ship.parent >= systemNow.count || !systemNow.bodies[ship.parent].used)
	{
		return false;
	}

	Way motion;
	Way const at = Plus(places[ship.parent], ShipRecord::OffsetKm(ship, systemNow, clock, &motion));
	Way const fromEye = Minus(at, ground.eye);
	double const distance = Length(fromEye);
	double const radiusMm = ShipRecord::RadiusMm(ship);

	if (!(distance > 0.0) || !(radiusMm > 0.0))
	{
		return false;
	}

	// the way to its middle, in the camera's space, and where its middle is drawn
	float middle[3];
	ShipWayForCamera(ground, view, Times(fromEye, 1.0 / distance), middle);

	double const centre[3] = { middle[0] * kShipDrawnAt, middle[1] * kShipDrawnAt, middle[2] * kShipDrawnAt };

	// its size there: as wide on the sky as it looks from the eye, never under its apparent size
	double const degrees = ShipRecord::DrawnDegrees(ship, distance);
	double const half = degrees / 2.0 * kDegree;
	double const radiusDrawn = kShipDrawnAt * tan(half < 1.5 ? half : 1.5);
	double const perStep = radiusDrawn / radiusMm * ShipRecord::MmPerStep(ship);   // the ship's size taken in (layout 3)

	// its depth's near and far edges, just round it as the camera looks along its own axis; none of it in front of the camera, none drawn
	double const farEdge = centre[2] + radiusDrawn * 1.05;

	if (!(farEdge > 1.0))
	{
		return false;
	}

	double nearEdge = centre[2] - radiusDrawn * 1.05;
	nearEdge = (nearEdge > farEdge * 0.0001) ? nearEdge : farEdge * 0.0001;

	// the model's axes, in the camera's space (FacingFor: down to the body it goes round, the nose the way it flies, then its record's turns)
	Way const toParent = Minus(places[ship.parent], at);
	ShipRecord::Facing const facing = ShipRecord::FacingFor(ship, toParent, motion);
	float axis[3][3];

	ShipWayForCamera(ground, view, facing.x, axis[0]);
	ShipWayForCamera(ground, view, facing.y, axis[1]);
	ShipWayForCamera(ground, view, facing.z, axis[2]);

	float *const v = now->vertex;

	v[0] = d3d.matProjection._11;
	v[1] = d3d.matProjection._22;
	v[2] = (float)(farEdge / (farEdge - nearEdge));
	v[3] = (float)(-nearEdge * farEdge / (farEdge - nearEdge));

	for (int line = 0; line < 3; line++)
	{
		v[4 + line * 4 + 0] = (float)(axis[0][line] * perStep);
		v[4 + line * 4 + 1] = (float)(axis[1][line] * perStep);
		v[4 + line * 4 + 2] = (float)(axis[2][line] * perStep);
		v[4 + line * 4 + 3] = (float)centre[line];

		v[16 + line * 4 + 0] = axis[0][line];
		v[16 + line * 4 + 1] = axis[1][line];
		v[16 + line * 4 + 2] = axis[2][line];
		v[16 + line * 4 + 3] = 0.0f;
	}

	// the way from the ship to the star that lights it, and that star's light, as the sky's planets and moons have them (DrawTheSystemsBodies:
	// the star giving it the most light, StarSystem::LampAt, in that star's colour, and a fiftieth kept on the dark side, from the other
	// stars and the sky; changed 2026-12-14 from the system's sun in plain white and 0.08); with no star lighting it, plain white from nowhere,
	// as a planet's is;
	// (a ship as the home has no day's sky in front of anything: dayShare is 0 there, as under a black hole)
	// and how much of the day's sky lies in front of it, as in front of the sky's bodies (DrawTheSystemsBodies, dayShare): through twilight
	// from 0 at its end to 1 as far over the horizon, and none under a black hole, whose sky is a night at any height
	float const sunUp = (placeHeight + SunSums::kTwilightEnds) / (2.0f * SunSums::kTwilightEnds);
	float const dayShare = (!SunLight_IsOn() || holeAsked || HomeShipNow() >= 0) ? 0.0f : (sunUp > 1.0f) ? 1.0f : (sunUp > 0.0f) ? sunUp : 0.0f;
	float *const p = now->pixel;
	Way toLamp;
	int const lamp = LampAt(systemNow, places, at, &toLamp);
	float sunWay[3] = { 0.0f, 0.0f, 0.0f };

	if (lamp >= 0)
	{
		ShipWayForCamera(ground, view, toLamp, sunWay);
	}

	// for the probe: how much of its lit side the eye sees (the degrees between the star and the eye, from the ship)
	Way const toEye = Minus(ground.eye, at);
	double const eyeDistance = Length(toEye);
	double const lampCos = (lamp >= 0 && eyeDistance > 0.0) ? DotOf(toLamp, Times(toEye, 1.0 / eyeDistance)) : 1.0;

	now->lampFromEye = acos(lampCos > 1.0 ? 1.0 : lampCos < -1.0 ? -1.0 : lampCos) / kDegree;

	p[4] = sunWay[0];
	p[5] = sunWay[1];
	p[6] = sunWay[2];
	p[7] = 0.02f;
	p[8] = (lamp >= 0) ? (float)systemNow.bodies[lamp].red / 255.0f : 1.0f;
	p[9] = (lamp >= 0) ? (float)systemNow.bodies[lamp].green / 255.0f : 1.0f;
	p[10] = (lamp >= 0) ? (float)systemNow.bodies[lamp].blue / 255.0f : 1.0f;
	p[11] = dayShare;
	p[12] = skyUp[0];
	p[13] = skyUp[1];
	p[14] = skyUp[2];
	p[15] = 0.0f;

	// a ship as the home has no horizon: the shader clips what is under the sky's up, so it is given the way to this ship's middle leaned a little to it
	if (HomeShipNow() >= 0)
	{
		double lean[3] = { middle[0] + 0.02 * skyUp[0], middle[1] + 0.02 * skyUp[1], middle[2] + 0.02 * skyUp[2] };
		double const length = sqrt(lean[0] * lean[0] + lean[1] * lean[1] + lean[2] * lean[2]);

		for (int k = 0; k < 3; k++)
		{
			p[12 + k] = (float)((length > 0.0) ? lean[k] / length : middle[k]);
		}
	}

	// the body it goes round: its way and its half-width on the sky, while the ship is farther than it
	Way const parentFromEye = Minus(places[ship.parent], ground.eye);
	double const parentDistance = Length(parentFromEye);
	double const parentRadius = (double)systemNow.bodies[ship.parent].sizeKm / 2.0;
	float parentWay[3] = { 0.0f, 0.0f, 1.0f };
	float hidesWithin = 2.0f;

	if (parentDistance > parentRadius && distance > parentDistance)
	{
		ShipWayForCamera(ground, view, Times(parentFromEye, 1.0 / parentDistance), parentWay);
		hidesWithin = (float)cos(asin(parentRadius / parentDistance));
	}

	p[16] = parentWay[0];
	p[17] = parentWay[1];
	p[18] = parentWay[2];
	p[19] = hidesWithin;

	// for the log: where it is on the sky, and how big it is drawn
	float world[3];
	InTheWorld(ground, Times(fromEye, 1.0 / distance), world);
	double const flat = sqrt((double)world[0] * world[0] + (double)world[2] * world[2]);
	now->bearing = fmod(atan2((double)world[0], (double)world[2]) / kDegree + 360.0, 360.0);
	now->height = atan2(-(double)world[1], flat) / kDegree;
	now->degrees = degrees;
	now->distanceKm = distance;
	now->fartherThanItsBody = hidesWithin < 1.5f;
	return true;
}

// Every ship of the level, drawn on the sky after its bodies (SunLight_Draw). The frame's pictures and the card's settings are as the
// sun's pass left them; DrawTheSun puts the card's settings back after, and this puts back what that doesn't hold: the depth picture
static void DrawTheShips(LPDIRECT3DDEVICE9 device)
{
	shipWords.clear();

	IDirect3DTexture9 *const colours = SurfacePictures_Colour();

	if (!systemOn || d3d.skyShipEffect == kNullEffectID || !d3d.skyShipDecl || !colours || !HaveTheShips(device) || !HaveTheShipsDepth(device))
	{
		return;
	}

	std::vector<ShipRecord::Ship> const &ships = AvPxData_Ships();

	if (ships.size() != shipsOnCard.size())
	{
		shipsStale = true;
		return;
	}

	D3DSURFACE_DESC frame;

	if (FAILED(colours->GetLevelDesc(0, &frame)) || frame.Width == 0 || frame.Height == 0)
	{
		return;
	}

	int64_t const clock = SystemClockAt(SkyClockNow());
	StarSystem::Way places[StarSystem::kMostBodies];
	StarSystem::PlacesAt(systemNow, clock, places);
	StarSystem::Ground const ground = GroundNow(clock, places);   // the home ship's when the level has one (HomeShipNow)

	float view[12];
	float up[3], skyUp[3];

	ToyShadows_ViewMatrix(view);
	SunSums::WayToSun(0.0f, 90.0f, up);
	SunSums::WayToSunForCamera(view, up, skyUp);

	// each ship where it is now, the farthest drawn first
	std::vector<std::pair<double, size_t> > order;
	std::vector<ShipNow> numbers(ships.size());
	int const homeShip = HomeShipNow();   // the eye is inside it: it is not drawn

	for (size_t i = 0; i < ships.size(); i++)
	{
		if ((int)i != homeShip && shipsOnCard[i].triangles > 0 && ShipNumbersFor(ships[i], places, ground, clock, view, skyUp, &numbers[i]))
		{
			order.push_back(std::make_pair(-numbers[i].distanceKm, i));
		}
	}

	std::sort(order.begin(), order.end());

	// every five seconds, the log says where each ship is on the sky, so a run's log can be set beside its stills
	static ULONGLONG saidAt = 0;
	ULONGLONG const tick = SkyClockNow();

	if (tick - saidAt >= 5000)
	{
		saidAt = tick;

		for (size_t i = 0; i < ships.size(); i++)
		{
			bool const placed = std::find_if(order.begin(), order.end(), [i](const std::pair<double, size_t> &o) { return o.second == i; }) != order.end();
			char line[200];

			_snprintf(line, sizeof(line) - 1, "sky ships: \"%s\" %s bearing %.2f, height %.2f, %.3f degrees wide, %.0f km away", ships[i].name,
				placed ? "drawn at" : "not drawn,", numbers[i].bearing, numbers[i].height, numbers[i].degrees, numbers[i].distanceKm);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	// THE PROBE'S WORDS (SunLight_SkyShipsWords): each ship, where it is drawn, and the pixels of it the card last counted
	for (size_t i = 0; i < ships.size(); i++)
	{
		ShipOnCard &onCard = shipsOnCard[i];
		bool const placed = std::find_if(order.begin(), order.end(), [i](const std::pair<double, size_t> &o) { return o.second == i; }) != order.end();
		DWORD answer = 0;

		if (onCard.counting && onCard.counter && onCard.counter->GetData(&answer, sizeof(answer), 0) == S_OK)
		{
			onCard.pixels = answer;
			onCard.counting = false;
		}

		char line[300];

		_snprintf_s(line, sizeof(line), _TRUNCATE, "%sthe ship %s %s bearing %.2f, height %.2f, %.3f degrees wide, %s the body it goes round, %lu pixels shown, its star %.1f degrees from the eye",
			i ? "; " : "", ships[i].name, placed ? "drawn at" : "not drawn,", numbers[i].bearing, numbers[i].height, numbers[i].degrees,
			numbers[i].fartherThanItsBody ? "farther than" : "nearer than", placed ? (unsigned long)onCard.pixels : 0ul, numbers[i].lampFromEye);
		shipWords += line;
	}

	if (order.empty())
	{
		return;
	}

	IDirect3DSurface9 *depthWas = 0;

	if (FAILED(device->GetDepthStencilSurface(&depthWas)))
	{
		return;
	}

	D3DVIEWPORT9 viewWas, viewNow;
	device->GetViewport(&viewWas);
	viewNow = viewWas;
	viewNow.MinZ = 0.0f;
	viewNow.MaxZ = 1.0f;

	if (SUCCEEDED(device->SetDepthStencilSurface(shipDepth)))
	{
		device->SetViewport(&viewNow);
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
		device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		device->SetRenderState(D3DRS_DEPTHBIAS, 0);
		device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		// what it gives, plus what is there times one less its alpha: by day the sky's glow in front of it (lightSkyShip.psh)
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		// the colour only: the frame's alpha is kept as the passes before left it
		device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);

		d3d.effectSystem->SetActive(d3d.skyShipEffect);
		d3d.skyShipDecl->Set();

		device->SetTexture(2, colours);
		device->SetSamplerState(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		device->SetSamplerState(2, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		device->SetSamplerState(2, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		device->SetSamplerState(2, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(3, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		device->SetSamplerState(3, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		device->SetSamplerState(3, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(3, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(3, D3DSAMP_MIPFILTER, D3DTEXF_NONE);

		for (size_t k = 0; k < order.size(); k++)
		{
			size_t const i = order[k].second;
			ShipNow &now = numbers[i];

			// one pixel of the frame's pictures, for the pixel shader's look at the frame's colours
			now.pixel[0] = 1.0f / (float)frame.Width;
			now.pixel[1] = 1.0f / (float)frame.Height;
			now.pixel[2] = now.pixel[3] = 0.0f;

			// each ship's depth is its own, between its own near and far edges, so it starts from clear
			device->Clear(0, NULL, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
			device->SetVertexShaderConstantF(0, now.vertex, 7);
			device->SetPixelShaderConstantF(0, now.pixel, 5);
			device->SetTexture(3, shipsOnCard[i].picture);
			device->SetStreamSource(0, shipsOnCard[i].corners, 0, sizeof(ShipCorner));
			// the probe's count of its pixels shown, asked only when the last one was answered
			ShipOnCard &onCard = shipsOnCard[i];

			if (!onCard.counter)
			{
				device->CreateQuery(D3DQUERYTYPE_OCCLUSION, &onCard.counter);
			}

			bool const count = onCard.counter && !onCard.counting;

			if (count)
			{
				onCard.counter->Issue(D3DISSUE_BEGIN);
			}

			device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, onCard.triangles);

			if (count)
			{
				onCard.counter->Issue(D3DISSUE_END);
				onCard.counting = true;
			}
		}

		device->SetTexture(2, NULL);
		device->SetTexture(3, NULL);
		device->SetStreamSource(0, NULL, 0, 0);
	}

	device->SetDepthStencilSurface(depthWas);
	device->SetViewport(&viewWas);
	GiveBack(depthWas);
}

char const *SunLight_SkyShipsWords()
{
	return shipWords.empty() ? "no ship drawn" : shipWords.c_str();
}
#else   // any other renderer: a level's ships in the sky are not drawn yet (DrawTheShips, above, is Direct3D 9's)

// nothing of them is on the card to be sent again
void SunLight_ShipsChanged()
{
}

// and no ship is drawn, as Direct3D 9's probe says when none is
char const *SunLight_SkyShipsWords()
{
	return "no ship drawn";
}
#endif   // USE_D3D9

// Where a ship is on the map's sky now (sun_light.h): the clock, the places and the ground the ships are drawn with (DrawTheShips)
bool SunLight_SkyShipNow(const ShipRecord::Ship &ship, double *bearing, double *height, double *distanceKm)
{
	if (!systemOn || !bearing || !height || !distanceKm)
	{
		return false;
	}

	int64_t const clock = SystemClockAt(SkyClockNow());
	StarSystem::Way places[StarSystem::kMostBodies];
	StarSystem::PlacesAt(systemNow, clock, places);
	StarSystem::Ground const ground = StarSystem::GroundAt(systemNow, clock, places);
	ShipRecord::OnSky sky = {};

	if (!ShipRecord::OnTheSky(ship, systemNow, clock, places, ground, &sky))
	{
		return false;
	}

	*bearing = sky.bearing;
	*height = sky.height;
	*distanceKm = sky.distanceKm;
	return true;
}

#ifdef USE_D3D9   // the sun's pass and the sky's drawing with Direct3D 9. With any other renderer it is SunLight_DrawThroughTheSeam, below
void SunLight_Draw(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth)
{
	SkyDrawnOn const on = { device, depth, 0, 0 };   // with Direct3D 9 (SkyDrawnOn)
	float numbers[kSunNumbers];
	IDirect3DTexture9 *shadowPicture = 0;
	IDirect3DTexture9 *skyPicture = 0;

	bool const sunDrawn = depth && d3d.lightSunEffect != kNullEffectID && SunLight_ForThisFrame(device, numbers, &shadowPicture, &skyPicture);

	// THE BODIES BEHIND A BLACK HOLE (sun_light.h, SunSums::DrawnBeforeTheSunsPass): under a hole in a star system, those farther than it are
	// drawn first, so they are in the frame its pass bends, and its shadow hides them; the nearer ones after it, over it
	bool const holeSplit = sunDrawn && systemOn && holeAsked;

	// ONE SKY FOR EVERY PART (DrawTheSystemsBodies): the sky worked out, and the other stars' sky picture got, once a frame, before the
	// pulsar's own picture is drawn on (getting the sky picture can draw on a picture of its own, the first time in a level)
	StarsSky starsSky;

	if (systemOn)
	{
		PlaceTheSunNow();

		float seenView[12];

		ToyShadows_ViewMatrix(seenView);
		SeeTheSky(seenView);   // what this frame does is said by SunLight_SeenWords
		starsSky.made = otherStarsLight && SkyPictureForTheStars(device, starsSky.numbers, &starsSky.picture);
	}

	// THE PULSAR'S OWN LENS (above): the pulsar first, on its own picture; then it is left out of the frame's own drawing, and its own pass
	// bends it round the hole and adds it, after the hole's pass and before the bodies nearer than the hole
	float lens[kPulsarLensNumbers];

	pulsarLensThisFrame = false;

	if (holeSplit && d3d.lensBodyEffect != kNullEffectID && d3d.skyPulsarEffect != kNullEffectID && PulsarLensNumbers(numbers, lens) &&
		PixelLights_BodyPictureBegin(device))
	{
		DrawTheSystemsBodies(on, 3, starsSky);
		PixelLights_BodyPictureEnd(device);
		pulsarLensThisFrame = true;
	}

	if (holeSplit)
	{
		DrawTheSystemsBodies(on, 1, starsSky);
	}

	if (sunDrawn)
	{
		PixelLights_AddSun(device, depth, shadowPicture, skyPicture, numbers, SunLight_SkyLook());
		SeenDrawn(systemSun);
	}

	if (pulsarLensThisFrame)
	{
		PixelLights_LensBody(device, lens);
	}

	// a star system's other bodies, after the sun's pass, and on a night with no sun's light too
	DrawTheSystemsBodies(on, holeSplit ? 2 : 0, starsSky);

	// a level's ships in the sky, after its bodies, and behind the aurora, which is in the air (DrawTheShips)
	DrawTheShips(device);

	// the aurora, in the air in front of them all (DrawTheAurora)
	if (depth)
	{
		DrawTheAurora(on);
	}
}
#else   // any other renderer (added 2026-12-15 for the AvP port)
void SunLight_DrawThroughTheSeam(RenderBackend &passes, const LightPassPictures &pictures)
{
	SkyDrawnOn const on = { 0, 0, &passes, &pictures };   // with any other renderer (SkyDrawnOn)
	float numbers[kSunNumbers];
	IDirect3DTexture9 *shadowPicture = 0;
	IDirect3DTexture9 *skyPicture = 0;

	// the sun's numbers and its two pictures for this frame: making them, when the sun or the level has changed, draws with settings of its own
	// and puts every one back (sun_pictures.h)
	bool const sunDrawn = d3d.lightSunEffect != kNullEffectID && SunLight_ForThisFrame(0, numbers, &shadowPicture, &skyPicture) && shadowPicture && skyPicture;

	// THE BODIES BEHIND A BLACK HOLE, as SunLight_Draw says
	bool const holeSplit = sunDrawn && systemOn && holeAsked;

	// ONE SKY FOR EVERY PART, as SunLight_Draw says
	StarsSky starsSky;

	if (systemOn)
	{
		PlaceTheSunNow();

		float seenView[12];

		ToyShadows_ViewMatrix(seenView);
		SeeTheSky(seenView);   // what this frame does is said by SunLight_SeenWords
		starsSky.made = otherStarsLight && SkyPictureForTheStars(0, starsSky.numbers, &starsSky.picture);
	}

	// SunLight_Draw's order, a to g:
	// a. THE PULSAR'S OWN LENS (above): the pulsar first, on its own picture (render_screen_passes.h); then it is left out of the frame's own
	//    drawing
	float lens[kPulsarLensNumbers];
	void *bodyPicture = 0;

	pulsarLensThisFrame = false;

	if (holeSplit && d3d.lensBodyEffect != kNullEffectID && d3d.skyPulsarEffect != kNullEffectID && PulsarLensNumbers(numbers, lens) &&
		RenderSeam_BodyPictureBegin(pictures.width, pictures.height))
	{
		DrawTheSystemsBodies(on, 3, starsSky);
		bodyPicture = RenderSeam_BodyPictureEnd();
		pulsarLensThisFrame = bodyPicture != 0;
	}

	// b. under a black hole, the bodies farther than it
	if (holeSplit)
	{
		DrawTheSystemsBodies(on, 1, starsSky);
	}

	// c. the sun's pass (light_passes.cpp)
	if (sunDrawn)
	{
		LightPasses_AddSun(passes, pictures, SunPictures_ForThePasses(kSunPictureShadow), SunPictures_ForThePasses(kSunPictureSky), numbers,
			SunLight_SkyLook());
		SeenDrawn(systemSun);
	}

	// d. the lens's own pass: the pulsar's own picture bent round the hole, and its jets, added (light_passes.cpp)
	if (pulsarLensThisFrame)
	{
		LightPasses_LensBody(passes, pictures, lens, bodyPicture);
	}

	// e. a star system's other bodies, after the sun's pass, and on a night with no sun's light too
	DrawTheSystemsBodies(on, holeSplit ? 2 : 0, starsSky);

	// f. a level's ships in the sky, after its bodies and behind the aurora: not drawn yet with this renderer. Their call goes here:
	//    void SunLight_DrawShipsThroughTheSeam(RenderBackend &backend, const LightPassPictures &pictures)

	// g. the aurora, in the air in front of them all
	DrawTheAurora(on);
}
#endif   // USE_D3D9
