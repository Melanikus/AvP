// THE SUN'S PASS OVER THE SCREEN, ALL BUT THE STAR ITSELF (moved here from lightSun.psh 2026-12-06 for the AvP port), for the two shaders
// that draw it: lightSun.psh, with a star, and lightHole.psh, with a black hole in its place (avpx/game/weather-water/sun_light.h, A BLACK HOLE FOR A SUN).
// lightSun.psh's header says what the pass works out for a pixel. Here are the numbers both shaders read, how the sky round the star looks
// (its numbers, and the sums for its banks of cloud), and three sums each shader's ps_main calls, in this order:
//   - CrystalsHere: the ring round the star and its mock suns, over the sky and the walls alike;
//   - SkyRoundTheStar: on a pixel of sky, all that is round the star, for the shader to add up with its own star;
//   - SunOnTheSurface: on a pixel with a surface, the sun's light there.
// Each shader keeps its own star, how it adds up the sky round it, and what its light does on the ground. A change made here is made to
// both; without this file the two skies would be two copies that drift apart. The two used to be one file and its copy, made by a script that is out of use now (lightHole.psh's header).
//
// THE ROOM LEFT: 485 of ps_3_0's 512 instruction slots are used in lightSun.psh (2026-12-14, its disc's edges since worked out once a
// frame: sun_light.h, DiscEdges), and about 511 in lightHole.psh (D3DCompiler_43,
// the compiler the game uses, 2026-12-06; fxc 10 counts one fewer). Make room before adding to either shader, or to what this file
// gives them: a shader past the limit doesn't compile.

// What the screen pass gives: which pixel of the screen this is (VPOS).
struct PS_INPUT
{
    float2 ScreenPlace : VPOS;
};

#include "lightShapes.fxh"

sampler2D SunPicture : register(s3);    // the sun's shadow picture: how far along its ray each spot's first wall is, from 0 to 1

sampler2D SkyPicture : register(s4);    // the sky picture: how far down from the level's top each spot's first roof or ground is, from 0 to 1

// lightGunSun.psh, the sun on the gun, declares c1 to c10 again, with these meanings (its header says why it can't include this file):
// a change to them here is made there too. (Added 2026-12-06 for the AvP port.)
// All in the same space as the light list: the camera's (the eye at 0 0 0). See SunLight_Draw in avpx/game/weather-water/sun_light.cpp.
float4 SunWay       : register(c1);     // .xyz: the way TO the sun, one unit long. .w: how low the sun is, 0 from 20 degrees up to 1 on the
                                        // horizon (avpx/game/weather-water/sun_light.h HowLow)
float4 SunColour    : register(c2);     // .rgb: the sun's colour times its strength, where 1 lights a wall facing it to its texture's own colour.
                                        // .w: the shade's share: how much of the sun every surface gets whether or not the sun sees it, from 0 to 1.
                                        // It follows the sun's height: see DAYLIGHT IN THE SHADE in avpx/game/weather-water/sun_light.h
float4 ToPicture[3] : register(c3);     // from a place to the shadow picture: across it and down it from 0 to 1, and along the rays from 0 to 1
float4 Picture      : register(c6);     // .x: one texel of the shadow picture, as a distance on it. .y: how many world units a texel covers.
                                        // .z: the star's width in times our sun's, as DiscColour.w: its shadows' edges are as soft (sunLook.fxh;
                                        // added 2026-12-06 for the AvP port).
                                        // .w: how many world units ToPicture's "along" covers from 0 to 1

float4 ToSky[3]     : register(c7);     // the same three lines, to the sky picture
float4 Sky          : register(c10);    // the same sizes, of the sky picture

// THE SKY'S LOOK, by the air of the world and the sun's height (avpx/game/weather-water/sun_light.h, THE AIR OF A WORLD and SkyLook)
float4 SkyUp        : register(c11);    // .xyz: which way is up. .w: how strong the ring round the sun and its mock suns are, 0 for none
float4 Horizon      : register(c12);    // .rgb: what the sky at the horizon has more than the sky overhead. .w: where the horizon's line sits for the
                                        // star: 0.5 where the sky has a ground under it, whose horizon hides the star under it; far past the
                                        // whole sky (1000) from a ship, which has none (THE STAR FROM A SHIP, below)
float4 GlowColour   : register(c13);    // .rgb: the colour of the glow round the sun. .w: 1 for a star that is only a point, which gets a halo
float4 JetWay       : register(c15);    // .xyz: the way one of a pulsar's two jets points, from the star. .w: 0 for no jets, or how many times the disc's colour the jets and the star's point are drawn at (1, or more to undo the dimming between flashes)
sampler2D Clouds    : register(s5);     // the game's own cloud picture (graphics/Common/cloudy.RIM), tiled
float4 CloudEast    : register(c17);    // .xyz: one level way across the ground, for the camera. .w: how far the clouds have drifted that way
float4 CloudNorth   : register(c18);    // .xyz: the level way square to it. .w: how far the clouds have drifted that way
float4 Lattice      : register(c16);    // .x: how thick the lattice over this world is, in tenfolds of light taken; 0 for none. .y .z .w: what its cargo does, 0 to 1 each: rings of colour in the banks, sparkle, a colour that changes across the sky
float4 SkyDrawn     : register(c19);    // how the sky is drawn (added 2026-12-06 for the AvP port). .x: which banks of cloud, 1 the game's picture, 2 made here
                                        // (THE BANKS MADE HERE; -renderbanks). .y: 0, or 1 for a second ring round the sun (A SECOND RING). .z .w: how
                                        // far the banks made here have drifted east and north, in their squares, kept under 256 (kMadeStep)
float4 DiscColour   : register(c14);    // .rgb: the colour of the sun's disc, nothing once it is under the horizon. .w: how wide the disc is, in times our sun's

// ---- HOW THE SUN'S SHADOWS LOOK AND WHERE THE DAYLIGHT STOPS AT A ROOF'S EDGE: their numbers and the two sixteen-spot look-ups are in
// sunLook.fxh since 2026-12-05 (modified for the AvP port), shared with the water lit per pixel, so the walls and the water always agree.
#include "sunLook.fxh"

// ---- HOW THE SUN ITSELF LOOKS IN THE SKY. These numbers are picked for the look and checked against nothing yet.

// THE DISC. A pixel with no surface on it is sky, and it looks out along a ray from the eye. Where that ray is within this angle of the
// way to the sun, it is looking at the sun. As a cosine: 0.99966 is 1.5 degrees. The real sun is a quarter of a degree, which on a screen
// is a dot; games draw it several times larger, as eyes and cameras see it through glare. The edge fades out to the second number,
// 1.8 degrees, so the disc has no stair-steps.
//
// A STAR'S OWN SIZE (2026-12-06). Those two angles are our sun's. DiscColour.w is how wide this star's disc is in times that: a red
// dwarf's is 3.7, a hot blue star's is a small point (sun_light.h, HOW BIG A STAR LOOKS). So the angles are kept in degrees here, and
// the cosines are worked out for each star.
// (sun_light.h keeps the same disc and spreading numbers for the sun's own pass, SunSums::DiscEdges: change both together)
static const float kDiscInsideDegrees  = 1.5f;
static const float kDiscOutsideDegrees = 1.8f;   // where the disc has faded out, in degrees for our sun. No shader reads it now: the disc's edges come in DiscEdges, worked out by sun_light.h

// A POINT'S HALO. A star that is only a point (GlowColour.w) is too bright to look at, and an eye or a camera sees a ring of light
// round it: here 8 degrees out (0.990 as a cosine), in times the disc's colour. Its glow is also one plus the last number times wider. Only on the
// sky, since it is made in the eye by a star in sight, not by anything in the air. Picked for the look, checked against nothing yet.
static const float kPointHaloAt     = 0.990f;
static const float kPointHaloWidth  = 0.004f;   // how wide the halo's ring is, as a cosine either side of kPointHaloAt
static const float kPointHaloBright = 0.10f;   // how bright the halo is, times the disc's colour
static const float kPointGlowWider  = 3.0f;   // a point's glow is one plus this times wider

// THE GLOW round it: strongest at the disc and falling away. The first number is how strong it is beside the disc, and the second how
// fast it falls: higher is a tighter glow. At 1500 it has faded to a tenth about 3 degrees out. (First tried at 0.45 and 300: a white patch
// 10 degrees across on a blue sky, because what is added to a bright sky burns out quickly.)
static const float kGlowStrength  = 0.30f;
static const float kGlowTightness = 1500.0f;   // how fast the glow falls (the power on how near the look is to the sun): higher is tighter

// A LOW SUN'S GLOW IS LARGER. A sun near the horizon shines through much more air, which spreads its light into a wide patch of sky
// in the colour the air has left it: the red of a sunset. So as the sun gets low (SunWay.w) the glow gets stronger, up to one plus the
// first number times as strong on the horizon, and wider: its tightness is divided by up to one plus the second, which at 9 makes it
// fade to a tenth about 10 degrees out. The sky is darker by then, so the wide patch doesn't burn out as it did by day.
static const float kGlowLowStronger = 2.0f;
static const float kGlowLowWider    = 9.0f;   // on the horizon the tightness is divided by one plus this

// THE HORIZON. The sky is filled with the colour it has overhead, and this adds what the horizon has more, fading upward: the first
// number is how fast, where 4 leaves about a third of it 15 degrees up and almost none at 45. With the sun low the horizon is lit
// mostly on the sun's side: straight away from the sun it keeps only the second number of it.
static const float kHorizonTightness = 4.0f;
static const float kHorizonAwayFromSun = 0.2f;   // with the sun low, the share of the horizon's colour kept straight away from the sun

// THE RING AND THE MOCK SUNS that ice crystals make: a thin ring 22 degrees from the sun (0.927 as a cosine), and a bright spot on it at
// either side of the sun, at the sun's own height. In times the disc's colour. They are drawn over walls too (2026-12-06: the
// ring was cut off behind buildings): the crystals are taken to hang in the air all the way down to the ground, between the eye and
// the wall, as they do in very cold air on Earth ("diamond dust"). But only over a wall that has the open sky above it: there is no
// such air inside a room.
static const float kRingAt       = 0.927f;
static const float kRingWidth    = 0.012f;   // how wide the ring is, as a cosine either side of kRingAt
static const float kRingBright   = 0.12f;   // how bright the ring is, times the disc's colour
static const float kMockSunTall  = 0.035f;   // how far up or down from the sun's height a mock sun fades, in the look's height (the sine of its angle up)
static const float kMockSunBright = 0.45f;   // how bright a mock sun is on top of the ring, times the disc's colour

// A SECOND RING (added 2026-12-06 for the AvP port), for a cargo of crystals that asks for one (SkyDrawn.y; sun_light.h, CargoEffects
// secondRing). The first ring is light bent 22 degrees on its way through two of a crystal's sides; through a side and an end it is bent
// 46 degrees, and makes a second ring round the first (0.695 as a cosine), wider and fainter, as on Earth. Only where there is a first
// ring (its strength, SkyUp.w), and drawn as it is, over walls with the open sky above them too. The angle is real; how wide and how
// bright are picked.
static const float kSecondRingAt     = 0.695f;
static const float kSecondRingWidth  = 0.035f;   // how wide the second ring is, as a cosine either side of kSecondRingAt
static const float kSecondRingBright = 0.05f;   // how bright the second ring is, times the disc's colour

// A PULSAR'S JETS (2026-12-06): two thin beams out of the star, opposite each other, turning with it (sun_light.h, A PULSAR'S JETS). On
// the sky each is a streak from the star: this long when it lies square to the eye (0.6 is about 35 degrees), shorter as it turns
// toward or away from the eye, and gone into the star as it points straight at it. The flash comes when the streaks are at their longest. The second number is half its
// width at the star (0.003 is a sixth of a degree), the third how fast it widens along its length, and the last how bright it is at
// the star in times the disc's colour. Picked for the look, checked against nothing yet.
static const float kJetLength = 0.6f;
static const float kJetThin   = 0.003f;   // half a jet's width at the star
static const float kJetWidens = 0.03f;   // how much wider a jet gets for each unit along it
static const float kJetBright = 1.5f;   // how bright a jet is at the star, times the disc's colour

// THE LATTICE'S HAZE (2026-12-06: a three-dimensional haze in the air, in place of a disc that just went see-through as it set). The
// lattice is a layer high over the whole world, so a look near the horizon goes through far more of it than a look straight up:
// about six times as much (sun_light.h, LatticeCrossed; kShellAlong is the same sum's (world radius / layer radius) squared). So
// each pixel of the sky has its own amount of haze in front of it. What is behind the haze there (the star's disc, its halo, a
// pulsar's jets) is dimmed by that amount, so a big star sinks into the haze bottom first; and the haze itself is lit: by the
// horizon's colour everywhere, and brightly round where the star is, seen or not. kEyeSees: an eye still sees a disc a thousand
// times dimmer, so the haze hides less than it takes of the light on the ground. Picked for the look, like the three after it.
static const float kShellAlong = 0.97535f;
static const float kEyeSees    = 0.35f;   // the share of the haze's tenfolds that dims what the eye sees behind it
static const float kHazeBright = 0.6f;   // how bright the haze is, in the horizon's colour
static const float kHazeBySun  = 1.2f;   // how much brighter the haze is round the star, in the glow's colour
static const float kHazeLobe   = 6.0f;   // how tight that brighter part is (the power on how near the look is to the star)

// CLOUDS IN THE LATTICE, OVER THE STAR (2026-12-06: the sky's cloud picture drawn over the star: a big star behind an
// even haze looked like a spotlight pointed at the sky). The lattice is not even: it drifts in banks, like cloud. The banks are
// the game's own cloud picture, laid on a dome high overhead (THE SKY IS A DOME) and read twice at two sizes drifting two ways, the two
// multiplied, so the banks change shape as they go. Where a bank is, it hides a share of what is behind it (the disc, the halo,
// the jets) and is itself lit a little, hardly more near the star: banks that shone where the star passed behind them looked
// lit from the front, so they are not. The star is spread first (A THICKER LATTICE SPREADS THE STAR'S LIGHT) and the
// banks are laid over the spread star. Only under a lattice. The banks fade out over the last few degrees above the horizon,
// where the haze has taken over anyway. All picked for the look.
static const float kCloudSize    = 0.85f;    // raised from 0.45 (2026-12-06: a dome further away): the banks look smaller, so higher up
static const float kCloudSecond  = 2.3f;   // the picture's second reading is this many times smaller
static const float kCloudWhite   = 2.2f;   // how fast the two readings' white turns to bank
static const float kCloudFrom    = 0.18f;   // the mask's value under which a bank starts, with no lattice
static const float kCloudEdge    = 0.60f;    // was 0.22 (2026-12-14, a fix): soft edges, so a bank reads as thin cloud drifting by, not a cut-out
static const float kCloudMoreBlack = 0.03f;   // how much higher that value goes for each tenfold of thickness
static const float kCloudHides   = 0.35f;    // was 0.85 (2026-12-14, a fix, the same): a bank dims the glow behind it, never darkens it to a hole
static const float kCloudLit     = 0.10f;   // how much a bank is lit, a share of the horizon's colour
static const float kCloudBySun   = 0.2f;   // how much more a bank is lit near the star, in the glow's colour
static const float kCloudLobe    = 3.0f;   // how tight that part near the star is (the power on how near the look is to the star)

// THE PICTURE AS A MASK (the same night: the picture's black and white is the mask, and the thicker the
// air the more of it is a bank). The cloud picture is white cloud on a dark sky. Where both readings are white
// cloud there is a bank, with a soft edge (kCloudEdge wide); everywhere else the star shows at its full brightness
// (BanksFromPicture turns the readings over for this; the white is the cloud, 2026-12-06).
// (Changed 2026-12-14, a fix: with a hard edge and 85% hidden, the banks cut dark shapes out of a black hole's wide glow that moved and
// changed shape, hard shadows and a moving blur over the clouds; so they are softer and
// fainter. The drift is the sky clouds' own, so it is left as it is.)
// A thicker lattice has more of the sky under banks (kCloudMoreBlack more of the picture counts as cloud for each tenfold) and
// darker ones: a bank hides kCloudThinnest of kCloudHides at no thickness and kCloudByThick more for each tenfold.
static const float kCloudThinnest = 0.45f;
static const float kCloudByThick  = 0.18f;   // how much more of what is behind it a bank hides, for each tenfold of thickness

// THE BANKS MADE HERE (added 2026-12-06 for the AvP port; -renderbanks=2, SkyDrawn.x), a second kind of bank to set beside the picture's.
// They are made in the shader with no picture, so nothing in them repeats where it can be seen: the picture repeats every 1 / kCloudSize
// units of the layer (1.2), and the dome reaches 3 units out each way, so the sky holds it several times over. They are value noise:
// the layer is cut into squares, each corner of a square gets a number from 0 to 1 that looks random (MadeRandom), and inside a square
// the four are blended on a smooth curve. That is done at two sizes, the second 2.24 times smaller than the first and turned 27 degrees
// against it so that no grid's lines show, and added up with the second half as strong: a bank's outline, then its lumps (a third
// size, for the fringe, was taken out to leave the shader room). The two drift two ways (SkyDrawn.zw, turned for the second), so the
// banks change shape as they go, as the picture's two readings do. What comes out goes into the same mask as the picture's value (THE
// PICTURE AS A MASK), spread by kMadeLevel and kMadeSpread so that as much of the sky is under a bank as under the picture's, at every
// thickness; kMadeSquares is how many squares of the larger size one unit of the layer holds, so the banks are as large as the
// picture's (a value stops being like its neighbour's at the same distance): 10.87 squares to one width of the picture, so it
// follows kCloudSize. Those three were measured against the picture on the device (scratch proof, 2026-12-06); the rest is picked.
// Both sizes repeat exactly every 256 squares (kMadeStep, one over 256: a power of two, so a corner's place on it comes out exact
// however the card arranges the sums, and the number it gets never flickers), and the drift is kept under that (sun_light.h
// kMadeBanksRepeat), so it never jumps. For the larger size that is 256 / kMadeSquares, 28 units of the layer: more than
// four times as far as from one horizon to the other (THE SKY IS A DOME). All for the look.
static const float kMadeSquares = kCloudSize * 10.87f;
static const float kMadeStep    = 1.0f / 256.0f;   // one over 256: the banks made here repeat every 256 squares
static const float kMadeSecond  = 0.5f;   // how strong the second, smaller size is against the first
static const float kMadeLevel   = 0.28f;   // where the two sizes' average is moved to (measured against the picture's banks)
static const float kMadeSpread  = 0.79f;   // how far it is spread about there (measured, the same)
static const float kMadeShare   = kMadeSpread / (1.0f + kMadeSecond);   // the two sizes' sum to the spread: divided by 1.5, never 0

// A THICKER LATTICE SPREADS THE STAR'S LIGHT (2026-12-06: a thicker air makes the sun more diffuse). Light that
// comes through a thick layer of fine stuff is scattered on the way, so the star's edge is no longer a line: the disc is brightest
// in its middle and falls away to well outside its true edge, and is less bright overall, the same light over more sky. diffuse is
// 0 with no lattice and kDiffuseByThick more for each tenfold of thickness, up to 1. At 1 the falling-away starts kDiffuseIn of the
// way in from the edge and ends kDiffuseOut of a width outside it, and the disc is kDiffuseDims dimmer. The banks' edges soften the
// same way. Picked for the look.
static const float kDiffuseByThick = 0.5f;
static const float kDiffuseIn      = 0.4f;    // halved from 0.8 (2026-12-06: the star half again as sharp)
static const float kDiffuseOut     = 0.6f;    // halved from 1.2, for the same
static const float kDiffuseDims    = 0.35f;   // how much dimmer the disc is when it is spread the most
static const float kDiffuseBanks   = 1.0f;    // halved from 2.0 (2026-12-06: less of the clouds' spread everywhere)

// kHorizonEdge: how soft the horizon's line across the star and its sky is: a smoothstep from minus this to this, in the look's height
// (SkyRoundTheStar, where the ground hides what is under the horizon).
static const float kHorizonEdge = 0.004f;

// WHAT A CARGO DOES IN THE SKY (sun_light.h, WHAT A CARGO DOES BESIDES ITS COLOUR). All picked for the look.
//   - Rings of colour: near the star the banks take colours that run through red, green and blue kFilmRings times between the
//     star and a quarter of the sky away, as thin cloud near the sun really does, strongest in the banks.
//   - Sparkle: fine grains all over the dome, each lighting for a moment in its own time, with no pattern that repeats (the
//     first try read the cloud picture finely, and its repeats showed as tiles).
//   - Across the sky: green added from none on one side of the sky to kAcrossMost on the other, which turns a red sky orange
//     and then yellow.
static const float kFilmRings   = 3.0f;
static const float kFilmBright  = 0.35f;   // how bright the rings of colour are next to the star
static const float kSparkleGrains  = 260.0f;   // how many grains fit across the sky straight overhead to a third of the way down
static const float kSparkleShare   = 0.35f;    // the share of the grains that ever light
static const float kSparkleSlowest = 30.0f;    // how many times a grain comes round while the clouds drift once across the picture
static const float kSparkleFaster  = 90.0f;    // and how many more times the quickest grain does
static const float kSparkleShort   = 10.0f;    // how short each flash is: the higher, the shorter
static const float kSparkleBright  = 0.3f;   // how bright a lit grain is

// THE AIR ITSELF GLOWS (2026-12-06: like Cherenkov light in the air, but green). A crystal that turns one hard ray
// into one flash would sparkle only if the rays came a few at a time. Under a pulsar they come by the billion, and the eye sees
// no grains: it sees the air glow, smooth and a little uneven, like the blue glow round a reactor under water. So a sparkling
// cargo's sky is mostly this glow, with the grains a faint shimmer on top. Under a pulsar the glow lies in a broad band along
// its two beams and sweeps round with them (kAirBeamWide: how wide, as a part of the sky); between the beams, and under a
// star with no beams, kAirGlowLeast of it is left. Its unevenness is the cloud picture's, read once for the banks already (four
// more made-up numbers here made the shader longer than a card must take). That such stuff glows smoothly is real; the band
// along the beams is for the look.
static const float kAirGlowBright = 0.55f;
static const float kAirGlowLeast  = 0.25f;   // the share of the air's glow left between the beams, or under a star with no beams
static const float kAirBeamWide   = 0.38f;   // how wide the band along the beams is, as a part of the sky

// THE SKY IS A DOME (2026-12-06: a huge dome, not a flat plane). The cloud layer is a shell round the world, not a flat
// sheet over it. A flat sheet runs away to a line at the horizon; a shell curves down to meet it. kDomeRadius is the world's radius
// counted in heights of the layer: along a look straight up the layer is 1 away, and along a level look it is the square root of
// twice that plus one (3 here). Picked for the look: a real world's is far larger, and its clouds do crowd at the horizon.
static const float kDomeRadius = 4.0f;
static const float kAcrossMost  = 0.45f;   // the most green added across the sky, from one side to the other (WHAT A CARGO DOES IN THE SKY, above)

// A surface with no direction of its own (NormalHere makes it exactly zero) takes this much of the sun, as if half turned to it.
static const float kNoDirectionFacing = 0.5f;


// THE PICTURE'S BANKS (CLOUDS IN THE LATTICE): the game's cloud picture read at two sizes drifting two ways, the two multiplied, 0 to 1.
// bankA is the first reading, made in SkyRoundTheStar because the air's glow uses it too; onLayer is where the look meets the layer, drift how
// far the picture has drifted each way (CloudEast.w, CloudNorth.w)
float BanksFromPicture(float bankA, float2 onLayer, float2 drift)
{
    // the second bank drifts the other way at twice the pace: twice is a whole number, so when a drift comes round from 1 to 0
    // the second bank's picture moves two whole turns and lands where it was, and nothing jumps
    float bankB = tex2Dlod(Clouds, float4(onLayer * (kCloudSize * kCloudSecond) - drift.yx * 2.0f, 0.0f, 0.0f)).r;

    // THE WHITE OF THE PICTURE IS THE CLOUD (2026-12-06): what blocks a sun's light is the white part, not the black. The
    // picture is white cloud on a dark sky. The sum that follows counts a LOW number as a bank, so each reading is turned over
    // first: where both readings are white cloud the number is low, and the star is hidden there.
    // where both readings are white the product is high: that is the bank. kCloudWhite is how fast white turns to bank (picked: about
    // a third of the sky under banks at no thickness, so the star is a bright disc with dark cloud over parts of it)
    return 1.0f - saturate(bankA * bankB * kCloudWhite);
}

// THE BANKS MADE HERE: a number from 0 to 1 that looks random for each of four corners at once. a and b are the corners' places across
// and down, each a whole number of squares times kMadeStep with the whole turns taken off, so the numbers repeat every 256 squares and
// nowhere sooner. Mixed twice by large sums, and kept from 0 to 1 by taking off the whole part. Its 256 by 256 numbers were checked on
// their own (scratch, 2026-12-06): as evenly spread as random ones, and as unlike each other at every shift tried. Picked
float4 MadeRandom(float4 a, float4 b)
{
    float4 mixed = a + b * 0.618034f;
    float4 once  = frac(mixed * (mixed * 53.17f + 13.71f));

    return frac((once + mixed) * (once * 71.13f + 31.7f));
}

// The noise at two places at once, p.xy and p.zw, each in its own squares: for each, its square's four corners' numbers, blended on a
// smooth curve (as smoothstep's). The two are worked out side by side because the card works on four numbers at a time and one place
// fills only two of them, so two places cost little more than one
float2 MadeNoiseTwo(float4 p)
{
    float4 inside  = frac(p);
    float4 corner  = p - inside;
    float4 eased   = inside * inside * (3.0f - 2.0f * inside);
    // the corners' places as MadeRandom takes them. Across: the two places' left sides, then their right sides. Down: the first
    // place's lower and upper sides, then the second's
    float4 across  = frac(corner.xzxz * kMadeStep + float4(0.0f, 0.0f, kMadeStep, kMadeStep));
    float4 down    = frac(corner.yyww * kMadeStep + float4(0.0f, kMadeStep, 0.0f, kMadeStep));
    // the numbers at the left corners and at the right ones, each four in the same order: the first place's lower and upper, then
    // the second's
    float4 left    = MadeRandom(across.xxyy, down);
    float4 right   = MadeRandom(across.zzww, down);
    // blended across, then down
    float4 rows    = lerp(left, right, eased.xxzz);

    return lerp(rows.xz, rows.yw, eased.yw);
}

// The banks made here, 0 to 1: the two sizes added up and spread to match the picture's (THE BANKS MADE HERE). The second size is the
// first's place turned and made smaller by a whole number of squares each way ((2, 1) across and (-1, 2) down), so it repeats where the
// first does; it is moved apart from the first by a few squares, and drifts its own way. The move is not a whole number on purpose:
// the compiler takes a whole number out of a place before it finds where in its square the place is, and then the corner and the
// place inside it are rounded apart when the sum crosses a power of two, the corner is not a whole number, and its number jumps as
// the banks drift (found on the device, 2026-12-06). What comes out is the two sizes' average, 0 to 1, moved to kMadeLevel and spread
// by kMadeSpread, written as a single sum (kMadeShare) because each step of it costs the card a sum of its own
float BanksMadeHere(float2 onLayer, float2 drift)
{
    float2 first  = onLayer * kMadeSquares;
    float2 second = float2(2.0f * first.x + first.y, 2.0f * first.y - first.x);
    float2 sizes  = MadeNoiseTwo(float4(first + drift, second - drift.yx + 17.37f));

    return saturate(kMadeShare * (sizes.x + kMadeSecond * sizes.y) + (kMadeLevel - 0.5f * kMadeSpread));
}


// THE RING AND THE MOCK SUNS here, and A SECOND RING where SkyDrawn.y turns it on, in times the disc's colour: drawn over the sky and the walls
// alike. toward is how near this pixel's look is to the way to the sun, and up how near it is to straight up, both as cosines
float3 CrystalsHere(float toward, float up)
{
    float  offRing  = (toward - kRingAt) / kRingWidth;
    float  ring     = exp(-offRing * offRing);
    float  offLevel = (up - dot(SunWay.xyz, SkyUp.xyz)) / kMockSunTall;
    // and the second ring, where SkyDrawn.y turns it on (A SECOND RING; its width is a number, never 0), added in the same sum
    float  offSecond = (toward - kSecondRingAt) / kSecondRingWidth;
    float  secondRing = exp(-offSecond * offSecond) * SkyDrawn.y * kSecondRingBright;
    float3 crystals = DiscColour.rgb * (SkyUp.w * (ring * (kRingBright + kMockSunBright * exp(-offLevel * offLevel)) + secondRing));

    return crystals;
}

// ALL THAT IS ROUND THE STAR on one pixel of sky, for the shader to add up with its own star: lightSun.psh adds all of it, lightHole.psh
// what a black hole keeps. What a shader never adds, the compiler leaves out of it
struct SkyRound
{
    float  glow;        // the glow round the star (THE GLOW), in times GlowColour
    float  jets;        // a pulsar's two jets (A PULSAR'S JETS), in times the disc's colour
    float  halo;        // the halo round a star that is only a point (A POINT'S HALO), in times the disc's colour
    float  steady;      // how much brighter a pulsar's point and halo are drawn, to be as bright as its jets: 1 at the least
    float  discSeen;    // how much of the star the ground and the banks leave in sight (NO FADE ON THE STAR, below)
    float3 horizon;     // what the horizon adds (THE HORIZON)
    float3 haze;        // the lattice's haze, lit (THE LATTICE'S HAZE)
    float3 bankLight;   // the banks' own light (CLOUDS IN THE LATTICE)
    float3 rings;       // a cargo's rings of colour (WHAT A CARGO DOES IN THE SKY)
    float3 sparkles;    // the air's glow and its sparkle (THE AIR ITSELF GLOWS)
    float3 across;      // a colour that changes across the sky
};

// The sky round the star on a pixel of sky that looks along ray (toward and up as for CrystalsHere). diffuse is how much a thicker
// lattice spreads the star's light, 0 to 1 (A THICKER LATTICE SPREADS THE STAR'S LIGHT); glowLeft is how much of the glow is left, 1 for
// all of it (lightHole.psh: none comes out of a black hole's shadow)
SkyRound SkyRoundTheStar(float3 ray, float toward, float up, float diffuse, float glowLeft)
{
    float  glow   = pow(saturate(toward), kGlowTightness / ((1.0f + kGlowLowWider * SunWay.w) * (1.0f + kPointGlowWider * GlowColour.w))) * kGlowStrength * (1.0f + kGlowLowStronger * SunWay.w);

    // a pulsar's two jets: how far this pixel is along the jets' line on the sky from the star, and how far off that line
    float3 jetOnSky  = JetWay.xyz - SunWay.xyz * dot(JetWay.xyz, SunWay.xyz);
    float  jetShows  = length(jetOnSky);
    float3 fromStar  = ray - SunWay.xyz * toward;
    float  along     = dot(fromStar, jetOnSky / max(jetShows, 0.0001f));
    float  offJet    = length(fromStar - jetOnSky / max(jetShows, 0.0001f) * along);
    float  jetWide   = kJetThin + kJetWidens * abs(along);
    float  jets      = JetWay.w * kJetBright * step(0.0f, toward) * exp(-(offJet * offJet) / (jetWide * jetWide)) * exp(-abs(along) / (kJetLength * jetShows + 0.0001f));

    // the halo round a star that is only a point
    float  offHalo = (toward - kPointHaloAt) / kPointHaloWidth;
    float  halo    = GlowColour.w * kPointHaloBright * exp(-offHalo * offHalo);

    // how far above the horizon this pixel looks, as a sine, and what the horizon adds there
    float  sunSide  = saturate(toward * 0.5f + 0.5f);
    float  lit      = lerp(1.0f, kHorizonAwayFromSun + (1.0f - kHorizonAwayFromSun) * sunSide * sunSide, SunWay.w);
    float3 horizon  = Horizon.rgb * pow(1.0f - saturate(up), kHorizonTightness) * lit;

    // how much of the lattice this pixel looks through, what that leaves of the things behind it, and the haze's own light.
    // With no lattice (0) all is left and there is no haze. The square root is never of 0: kShellAlong is under 1
    float  highUp   = saturate(up);
    float  crossed  = 1.0f / sqrt(1.0f - kShellAlong * (1.0f - highUp * highUp));
    float  seen     = exp(-2.302585f * Lattice.x * kEyeSees * (crossed - 1.0f));
    // the banks of cloud in the lattice: where this pixel's look meets the layer, which is a dome (THE SKY IS A DOME). The
    // square root is of 2 * kDomeRadius + 1 at the least, never of 0
    float  domeUp   = max(up, 0.0f);
    float  toLayer  = sqrt(kDomeRadius * kDomeRadius * domeUp * domeUp + 2.0f * kDomeRadius + 1.0f) - kDomeRadius * domeUp;
    float2 onLayer  = float2(dot(ray, CloudEast.xyz), dot(ray, CloudNorth.xyz)) * toLayer;
    float2 drift    = float2(CloudEast.w, CloudNorth.w);
    // the cloud picture's first reading: the picture's banks are made with it, and the air's glow takes its unevenness from it
    // whichever banks are drawn
    float  bankA    = tex2Dlod(Clouds, float4(onLayer * kCloudSize + drift, 0.0f, 0.0f)).r;
    // the banks' value, 0 to 1, dark where a bank is: the game's picture's, or the banks made here (-renderbanks=2). A real branch,
    // so a pixel works out only the one it is drawn with
    float  banks;

    [branch] if (SkyDrawn.x > 1.5f)
    {
        banks = BanksMadeHere(onLayer, SkyDrawn.zw);
    }
    else
    {
        banks = BanksFromPicture(bankA, onLayer, drift);
    }

    float  clearFrom = kCloudFrom + kCloudMoreBlack * Lattice.x;
    float  bank     = (1.0f - smoothstep(clearFrom, clearFrom + kCloudEdge * (1.0f + kDiffuseBanks * diffuse), banks)) * saturate(kCloudThinnest + Lattice.x * kCloudByThick) * step(0.0001f, Lattice.x) * saturate(up * 12.0f);
    float  behind   = 1.0f - kCloudHides * bank;
    float3 bankLight = bank * kCloudLit * (Horizon.rgb * lit + GlowColour.rgb * (kCloudBySun * pow(saturate(toward), kCloudLobe)));

    // what the cargo does: rings of colour, sparkle, and a colour that changes across the sky
    float  fromStar01 = saturate((1.0f - toward) * 4.0f);
    float3 film     = 0.5f + 0.5f * cos(6.2832f * (fromStar01 * kFilmRings + float3(0.0f, 0.33f, 0.67f)));
    float3 rings    = film * (Lattice.y * kFilmBright * (1.0f - fromStar01) * (0.3f + 0.7f * bank));
    // the sparkle: the dome cut into fine squares, each with two numbers of its own made from where it is (the sine of a big
    // number, of which only the part after the point is kept: a well-known way to make numbers that look random). The first
    // says whether this square ever lights and how fast it comes round, the second when. A lit square is a soft round grain.
    float2 fine     = onLayer * kSparkleGrains;
    float2 square   = floor(fine);
    float  first    = frac(sin(dot(square, float2(127.1f, 311.7f))) * 43758.5453f);
    float  second   = frac(sin(dot(square, float2(269.5f, 183.3f))) * 43758.5453f);
    float  comes    = pow(saturate(sin(6.2832f * (second + CloudEast.w * floor(kSparkleSlowest + kSparkleFaster * first)))), kSparkleShort);
    float  grain    = saturate(1.0f - length(frac(fine) - 0.5f) * 2.4f);
    // the air's own glow, a little uneven: the unevenness is the first cloud reading, already made for the banks
    float  uneven   = bankA;
    float  alongBeams = lerp(kAirGlowLeast, 1.0f, saturate(JetWay.w) * exp(-(offJet * offJet) / (kAirBeamWide * kAirBeamWide)));
    float3 airGlow  = (Horizon.rgb + 0.15f) * (Lattice.z * kAirGlowBright * (0.55f + 0.45f * uneven) * alongBeams * saturate(up * 12.0f));
    float3 sparkles = airGlow + (Horizon.rgb + 0.15f) * (Lattice.z * kSparkleBright * step(1.0f - kSparkleShare, first) * comes * grain * saturate(up * 12.0f));
    float3 across   = float3(0.0f, kAcrossMost, 0.05f) * (Lattice.w * saturate(dot(ray, CloudEast.xyz) * 0.5f + 0.5f) * saturate(up + 0.3f));

    // how much of the glow is left (glowLeft, above)
    glow *= glowLeft;

    // NO FADE ON THE STAR (2026-12-06): the disc, the halo and the jets are drawn at their full brightness wherever they
    // are above the horizon, and nothing dims them as a whole. What hides them is in front of them: the ground (kHorizonEdge,
    // as a sine, is how soft that line is), and the banks of cloud laid over the star after it has been spread.
    // THE STAR FROM A SHIP (2026-12-14: from a ship the star was cut in half): a ship in space has no ground under it, so nothing
    // hides the star at any height. The line is a smoothstep from -kHorizonEdge to kHorizonEdge, written out by hand so that Horizon.w
    // can move it: with a ground, Horizon.w is 0.5 and this is that smoothstep exactly; from a ship it is 1000, so the line is far under
    // the whole sky and the star is seen at every height. Written this way it costs no more than the smoothstep alone: a lerp on top of
    // it took the sun's pass one slot past the 512 a ps_3_0 shader may have (shader_test, 2026-12-14)
    float  lineUp   = saturate(up * (0.5f / kHorizonEdge) + Horizon.w);
    float  discSeen = behind * (lineUp * lineUp * (3.0f - 2.0f * lineUp));
    float3 haze     = (1.0f - seen) * (Horizon.rgb * (kHazeBright * lit) + GlowColour.rgb * (kHazeBySun * pow(saturate(toward), kHazeLobe)));

    // a pulsar's point and halo are drawn as bright as its jets are
    float  steady = max(JetWay.w, 1.0f);

    SkyRound sky;

    sky.glow      = glow;
    sky.jets      = jets;
    sky.halo      = halo;
    sky.steady    = steady;
    sky.discSeen  = discSeen;
    sky.horizon   = horizon;
    sky.haze      = haze;
    sky.bankLight = bankLight;
    sky.rings     = rings;
    sky.sparkles  = sparkles;
    sky.across    = across;
    return sky;
}

// THE SUN ON A SURFACE: how much of the sun's colour the surface drawn at this pixel gets, 0 to 1. screenPlace is the pixel's place on
// the screen, and place its place on the surface pictures (PlaceOnPicture). open is set to how many of sixteen spots round it have the
// open sky above (sunLook.fxh), for the ring the shader may draw over it
float SunOnTheSurface(float2 screenPlace, float4 place, out float open)
{
    float3 position = PositionHere(screenPlace, tex2Dlod(Depth, place).r);
    float3 normal   = NormalHere(place);

    float turned = dot(normal, SunWay.xyz);
    float facing = (dot(normal, normal) == 0.0f) ? kNoDirectionFacing : saturate(turned);

    // how many of sixteen spots round this pixel the sun's ray reaches, and how many have the open sky above (sunLook.fxh)
    float reached = SunReachedSpots(SunPicture, ToPicture, Picture, position, normal, facing);
    open          = SkyOpenSpots(SkyPicture, ToSky, Sky, position, normal);

    // the shade's share under the open sky, and the rest of the sun wherever it is faced and reached, indoors too
    float sunHere = SunColour.w * (open / 16.0f) + (1.0f - SunColour.w) * facing * (reached / 16.0f);

    return sunHere;
}
