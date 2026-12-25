// sunPass.fxh.glsl: Everything the sun's pass over the screen works out except the star itself: the sky round it, the ice rings, the cloud banks, and the sun's share on a surface. Shared by the star's shader and the black hole's.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/sunPass.fxh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the sun and the black hole in its place would each hold these sums and could disagree.
// Taken in by #include in lightHole.psh.glsl, lightSun.psh.glsl.
// Modified 2026-12-15 for the AvP port.
//
// sunPass.fxh.glsl: the sun's pass over the screen, all but the star itself, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP
// port. It is avpx/shaders/hlsl/sunPass.fxh (HLSL) line for line, and that file says what every number does and why: change it there and here together.
// lightSun.psh.glsl and lightHole.psh.glsl take it in, after lightShapes.fxh and sunLook.fxh, which this file uses (an included file can't take
// in another here: render_gl.cpp, THE RULES FOR A GLSL FILE). Its three sums, as in the HLSL: CrystalsHere (the ring round the star and its mock
// suns), SkyRoundTheStar (on a pixel of sky, all that is round the star) and SunOnTheSurface (on a pixel with a surface, the sun's light there).
// (: until then this file held only SunOnTheSurface, and the sky was not drawn.)
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Names. The HLSL's Picture (c6, the shadow picture's sizes) is PictureSizes here: Picture is lightShapes.fxh.glsl's own function, and GLSL
//   can't give a function and a number one name. Every number here is read from its register, as the game sets them (pixel_lights.cpp,
//   PixelLights_AddSun; light_passes.cpp, LightPasses_AddSun), so the name doesn't move it. "flat" and the like are not used.
// - Pictures by register: the HLSL's SunPicture (s3), SkyPicture (s4) and Clouds (s5) are Tex3, Tex4 and Tex5. The sun's two pictures are
//   read at 1 - v (sunLook.fxh.glsl, SunLookUp): OpenGL drew them. The clouds' picture is the game's own, sent to the card row by row, so its
//   first row is at OpenGL's place 0 as it is at Direct3D's: it is read where the HLSL reads it, with no turning over.
// - saturate is clamp to 0 and 1, lerp is mix, frac is fract; the HLSL's [branch] is a plain if (GLSL leaves the choice to the card).

uniform sampler2D Tex3;   // SunPicture, register(s3): the sun's shadow picture: how far along its ray each spot's first wall is, from 0 to 1
uniform sampler2D Tex4;   // SkyPicture, register(s4): the sky picture: how far down from the level's top each spot's first roof or ground is
uniform sampler2D Tex5;   // Clouds, register(s5): the game's own cloud picture, tiled

// All in the same space as the light list: the camera's (the eye at 0 0 0). See SunLight_ForThisFrame in avpx/game/weather-water/sun_light.cpp.
uniform vec4 SunWay;         // register(c1): .xyz the way TO the sun, one unit long; .w how low the sun is
uniform vec4 SunColour;      // register(c2): .rgb the sun's colour times its strength; .w the shade's share, 0 to 1
uniform vec4 ToPicture[3];   // register(c3): from a place to the shadow picture: across it and down it from 0 to 1, and along the rays
uniform vec4 PictureSizes;   // register(c6): the HLSL's Picture: one texel, a texel in world units, the star's width, "along" in world units
uniform vec4 ToSky[3];       // register(c7): the same three lines, to the sky picture
uniform vec4 Sky;            // register(c10): the same sizes, of the sky picture

// THE SKY'S LOOK, by the air of the world and the sun's height (avpx/game/weather-water/sun_light.h, THE AIR OF A WORLD and SkyLook)
uniform vec4 SkyUp;          // register(c11): .xyz which way is up; .w how strong the ring round the sun and its mock suns are
uniform vec4 Horizon;        // register(c12): .rgb what the horizon has more than overhead; .w where the horizon's line sits for the star
uniform vec4 GlowColour;     // register(c13): .rgb the glow's colour; .w 1 for a star that is only a point
uniform vec4 DiscColour;     // register(c14): .rgb the disc's colour; .w how wide the disc is, in times our sun's
uniform vec4 JetWay;         // register(c15): .xyz the way one of a pulsar's jets points; .w 0 for no jets, or how bright they are
uniform vec4 Lattice;        // register(c16): .x how thick the lattice is, in tenfolds; .y .z .w what its cargo does
uniform vec4 CloudEast;      // register(c17): .xyz one level way across the ground; .w how far the clouds have drifted that way
uniform vec4 CloudNorth;     // register(c18): .xyz the level way square to it; .w how far the clouds have drifted that way
uniform vec4 SkyDrawn;       // register(c19): .x which banks of cloud; .y 1 for a second ring; .z .w how far the banks made here have drifted

// ---- HOW THE SUN ITSELF LOOKS IN THE SKY (the HLSL says what each is)
const float kDiscInsideDegrees  = 1.5;
// kDiscOutsideDegrees: where the disc has faded out, in degrees for our sun. No shader reads it now: the disc's edges come in DiscEdges, worked out by sun_light.h.
const float kDiscOutsideDegrees = 1.8;

// kPointHaloAt: A POINT'S HALO. A star that is only a point (GlowColour.w) is too bright to look at, and an eye or a camera sees a ring of light round it: here 8 degrees out (0.990 as a cosine), in times the disc's colour. Its glow is also one plus the last number times wider. Only on the sky, since it is made in the eye by a star in sight, not by anything in the air. Picked for the look, checked against nothing yet.
const float kPointHaloAt     = 0.990;
// kPointHaloWidth: how wide the halo's ring is, as a cosine either side of kPointHaloAt.
const float kPointHaloWidth  = 0.004;
// kPointHaloBright: how bright the halo is, times the disc's colour.
const float kPointHaloBright = 0.10;
// kPointGlowWider: a point's glow is one plus this times wider.
const float kPointGlowWider  = 3.0;

// kGlowStrength: THE GLOW round it: strongest at the disc and falling away. The first number is how strong it is beside the disc, and the second how fast it falls: higher is a tighter glow. At 1500 it has faded to a tenth about 3 degrees out. (First tried at 0.45 and 300: a white patch 10 degrees across on a blue sky, because what is added to a bright sky burns out quickly.).
const float kGlowStrength  = 0.30;
// kGlowTightness: how fast the glow falls (the power on how near the look is to the sun): higher is tighter.
const float kGlowTightness = 1500.0;

// kGlowLowStronger: A LOW SUN'S GLOW IS LARGER. A sun near the horizon shines through much more air, which spreads its light into a wide patch of sky in the colour the air has left it: the red of a sunset. So as the sun gets low (SunWay.w) the glow gets stronger, up to one plus the first number times as strong on the horizon, and wider: its tightness is divided by up to one plus the second, which at 9 makes it fade to a tenth about 10 degrees out. The sky is darker by then, so the wide patch doesn't burn out as it did by day.
const float kGlowLowStronger = 2.0;
// kGlowLowWider: on the horizon the tightness is divided by one plus this.
const float kGlowLowWider    = 9.0;

// kHorizonTightness: THE HORIZON. The sky is filled with the colour it has overhead, and this adds what the horizon has more, fading upward: the first number is how fast, where 4 leaves about a third of it 15 degrees up and almost none at 45. With the sun low the horizon is lit mostly on the sun's side: straight away from the sun it keeps only the second number of it.
const float kHorizonTightness   = 4.0;
// kHorizonAwayFromSun: with the sun low, the share of the horizon's colour kept straight away from the sun.
const float kHorizonAwayFromSun = 0.2;

// kRingAt: THE RING AND THE MOCK SUNS that ice crystals make: a thin ring 22 degrees from the sun (0.927 as a cosine), and a bright spot on it at either side of the sun, at the sun's own height. In times the disc's colour. They are drawn over walls too (2026-12-06: the ring was cut off behind buildings): the crystals are taken to hang in the air all the way down to the ground, between the eye and the wall, as they do in very cold air on Earth ("diamond dust"). But only over a wall that has the open sky above it: there is no such air inside a room.
const float kRingAt        = 0.927;
// kRingWidth: how wide the ring is, as a cosine either side of kRingAt.
const float kRingWidth     = 0.012;
// kRingBright: how bright the ring is, times the disc's colour.
const float kRingBright    = 0.12;
// kMockSunTall: how far up or down from the sun's height a mock sun fades, in the look's height (the sine of its angle up).
const float kMockSunTall   = 0.035;
// kMockSunBright: how bright a mock sun is on top of the ring, times the disc's colour.
const float kMockSunBright = 0.45;

// kSecondRingAt: A SECOND RING (added 2026-12-06 for the AvP port), for a cargo of crystals that asks for one (SkyDrawn.y; sun_light.h, CargoEffects secondRing). The first ring is light bent 22 degrees on its way through two of a crystal's sides; through a side and an end it is bent 46 degrees, and makes a second ring round the first (0.695 as a cosine), wider and fainter, as on Earth. Only where there is a first ring (its strength, SkyUp.w), and drawn as it is, over walls with the open sky above them too. The angle is real; how wide and how bright are picked.
const float kSecondRingAt     = 0.695;
// kSecondRingWidth: how wide the second ring is, as a cosine either side of kSecondRingAt.
const float kSecondRingWidth  = 0.035;
// kSecondRingBright: how bright the second ring is, times the disc's colour.
const float kSecondRingBright = 0.05;

// kJetLength: A PULSAR'S JETS (2026-12-06): two thin beams out of the star, opposite each other, turning with it (sun_light.h, A PULSAR'S JETS). On the sky each is a streak from the star: this long when it lies square to the eye (0.6 is about 35 degrees), shorter as it turns toward or away from the eye, and gone into the star as it points straight at it. The flash comes when the streaks are at their longest. The second number is half its width at the star (0.003 is a sixth of a degree), the third how fast it widens along its length, and the last how bright it is at the star in times the disc's colour. Picked for the look, checked against nothing yet.
const float kJetLength = 0.6;
// kJetThin: half a jet's width at the star.
const float kJetThin   = 0.003;
// kJetWidens: how much wider a jet gets for each unit along it.
const float kJetWidens = 0.03;
// kJetBright: how bright a jet is at the star, times the disc's colour.
const float kJetBright = 1.5;

// kShellAlong: THE LATTICE'S HAZE (2026-12-06: a three-dimensional haze in the air, in place of a disc that just went see-through as it set). The lattice is a layer high over the whole world, so a look near the horizon goes through far more of it than a look straight up: about six times as much (sun_light.h, LatticeCrossed; kShellAlong is the same sum's (world radius / layer radius) squared). So each pixel of the sky has its own amount of haze in front of it. What is behind the haze there (the star's disc, its halo, a pulsar's jets) is dimmed by that amount, so a big star sinks into the haze bottom first; and the haze itself is lit: by the horizon's colour everywhere, and brightly round where the star is, seen or not. kEyeSees: an eye still sees a disc a thousand times dimmer, so the haze hides less than it takes of the light on the ground. Picked for the look, like the three after it.
const float kShellAlong = 0.97535;
// kEyeSees: the share of the haze's tenfolds that dims what the eye sees behind it.
const float kEyeSees    = 0.35;
// kHazeBright: how bright the haze is, in the horizon's colour.
const float kHazeBright = 0.6;
// kHazeBySun: how much brighter the haze is round the star, in the glow's colour.
const float kHazeBySun  = 1.2;
// kHazeLobe: how tight that brighter part is (the power on how near the look is to the star).
const float kHazeLobe   = 6.0;

// kCloudSize: CLOUDS IN THE LATTICE, OVER THE STAR (2026-12-06: the sky's cloud picture drawn over the star: a big star behind an even haze looked like a spotlight pointed at the sky). The lattice is not even: it drifts in banks, like cloud. The banks are the game's own cloud picture, laid on a dome high overhead (THE SKY IS A DOME) and read twice at two sizes drifting two ways, the two multiplied, so the banks change shape as they go. Where a bank is, it hides a share of what is behind it (the disc, the halo, the jets) and is itself lit a little, hardly more near the star: banks that shone where the star passed behind them looked lit from the front, so they are not. The star is spread first (A THICKER LATTICE SPREADS THE STAR'S LIGHT) and the banks are laid over the spread star. Only under a lattice. The banks fade out over the last few degrees above the horizon, where the haze has taken over anyway. All picked for the look. raised from 0.45 (2026-12-06: a dome further away): the banks look smaller, so higher up.
const float kCloudSize      = 0.85;
// kCloudSecond: the picture's second reading is this many times smaller.
const float kCloudSecond    = 2.3;
// kCloudWhite: how fast the two readings' white turns to bank.
const float kCloudWhite     = 2.2;
// kCloudFrom: the mask's value under which a bank starts, with no lattice.
const float kCloudFrom      = 0.18;
// kCloudEdge: was 0.22 (2026-12-14, a fix): soft edges, so a bank reads as thin cloud drifting by, not a cut-out.
const float kCloudEdge      = 0.60;
// kCloudMoreBlack: how much higher that value goes for each tenfold of thickness.
const float kCloudMoreBlack = 0.03;
// kCloudHides: was 0.85 (2026-12-14, a fix, the same): a bank dims the glow behind it, never darkens it to a hole.
const float kCloudHides     = 0.35;
// kCloudLit: how much a bank is lit, a share of the horizon's colour.
const float kCloudLit       = 0.10;
// kCloudBySun: how much more a bank is lit near the star, in the glow's colour.
const float kCloudBySun     = 0.2;
// kCloudLobe: how tight that part near the star is (the power on how near the look is to the star).
const float kCloudLobe      = 3.0;

// kCloudThinnest: THE PICTURE AS A MASK (the same night: the picture's black and white is the mask, and the thicker the air the more of it is a bank). The cloud picture is white cloud on a dark sky. Where both readings are white cloud there is a bank, with a soft edge (kCloudEdge wide); everywhere else the star shows at its full brightness (BanksFromPicture turns the readings over for this; the white is the cloud, 2026-12-06). (Changed 2026-12-14, a fix: with a hard edge and 85% hidden, the banks cut dark shapes out of a black hole's wide glow that moved and changed shape, hard shadows and a moving blur over the clouds; so they are softer and fainter. The drift is the sky clouds' own, so it is left as it is.) A thicker lattice has more of the sky under banks (kCloudMoreBlack more of the picture counts as cloud for each tenfold) and darker ones: a bank hides kCloudThinnest of kCloudHides at no thickness and kCloudByThick more for each tenfold.
const float kCloudThinnest = 0.45;
// kCloudByThick: how much more of what is behind it a bank hides, for each tenfold of thickness.
const float kCloudByThick  = 0.18;

// kMadeSquares: THE BANKS MADE HERE (added 2026-12-06 for the AvP port; -renderbanks=2, SkyDrawn.x), a second kind of bank to set beside the picture's. They are made in the shader with no picture, so nothing in them repeats where it can be seen: the picture repeats every 1 / kCloudSize units of the layer (1.2), and the dome reaches 3 units out each way, so the sky holds it several times over. They are value noise: the layer is cut into squares, each corner of a square gets a number from 0 to 1 that looks random (MadeRandom), and inside a square the four are blended on a smooth curve. That is done at two sizes, the second 2.24 times smaller than the first and turned 27 degrees against it so that no grid's lines show, and added up with the second half as strong: a bank's outline, then its lumps (a third size, for the fringe, was taken out to leave the shader room). The two drift two ways (SkyDrawn.zw, turned for the second), so the banks change shape as they go, as the picture's two readings do. What comes out goes into the same mask as the picture's value (THE PICTURE AS A MASK), spread by kMadeLevel and kMadeSpread so that as much of the sky is under a bank as under the picture's, at every thickness; kMadeSquares is how many squares of the larger size one unit of the layer holds, so the banks are as large as the picture's (a value stops being like its neighbour's at the same distance): 10.87 squares to one width of the picture, so it follows kCloudSize. Those three were measured against the picture on the device (scratch proof, 2026-12-06); the rest is picked. Both sizes repeat exactly every 256 squares (kMadeStep, one over 256: a power of two, so a corner's place on it comes out exact however the card arranges the sums, and the number it gets never flickers), and the drift is kept under that (sun_light.h kMadeBanksRepeat), so it never jumps. For the larger size that is 256 / kMadeSquares, 28 units of the layer: more than four times as far as from one horizon to the other (THE SKY IS A DOME). All for the look.
const float kMadeSquares = kCloudSize * 10.87;
// kMadeStep: one over 256: the banks made here repeat every 256 squares.
const float kMadeStep    = 1.0 / 256.0;
// kMadeSecond: how strong the second, smaller size is against the first.
const float kMadeSecond  = 0.5;
// kMadeLevel: where the two sizes' average is moved to (measured against the picture's banks).
const float kMadeLevel   = 0.28;
// kMadeSpread: how far it is spread about there (measured, the same).
const float kMadeSpread  = 0.79;
// kMadeShare: the two sizes' sum to the spread: divided by 1.5, never 0.
const float kMadeShare   = kMadeSpread / (1.0 + kMadeSecond);

// kDiffuseByThick: A THICKER LATTICE SPREADS THE STAR'S LIGHT (2026-12-06: a thicker air makes the sun more diffuse). Light that comes through a thick layer of fine stuff is scattered on the way, so the star's edge is no longer a line: the disc is brightest in its middle and falls away to well outside its true edge, and is less bright overall, the same light over more sky. diffuse is 0 with no lattice and kDiffuseByThick more for each tenfold of thickness, up to 1. At 1 the falling-away starts kDiffuseIn of the way in from the edge and ends kDiffuseOut of a width outside it, and the disc is kDiffuseDims dimmer. The banks' edges soften the same way. Picked for the look.
const float kDiffuseByThick = 0.5;
// kDiffuseIn: halved from 0.8 (2026-12-06: the star half again as sharp).
const float kDiffuseIn      = 0.4;
// kDiffuseOut: halved from 1.2, for the same.
const float kDiffuseOut     = 0.6;
// kDiffuseDims: how much dimmer the disc is when it is spread the most.
const float kDiffuseDims    = 0.35;
// kDiffuseBanks: halved from 2.0 (2026-12-06: less of the clouds' spread everywhere).
const float kDiffuseBanks   = 1.0;

// kHorizonEdge: how soft the horizon's line across the star and its sky is: a smoothstep from minus this to this, in the look's height (SkyRoundTheStar, where the ground hides what is under the horizon).
const float kHorizonEdge = 0.004;

// kFilmRings: WHAT A CARGO DOES IN THE SKY (sun_light.h, WHAT A CARGO DOES BESIDES ITS COLOUR). All picked for the look. - Rings of colour: near the star the banks take colours that run through red, green and blue kFilmRings times between the star and a quarter of the sky away, as thin cloud near the sun really does, strongest in the banks. - Sparkle: fine grains all over the dome, each lighting for a moment in its own time, with no pattern that repeats (the first try read the cloud picture finely, and its repeats showed as tiles). - Across the sky: green added from none on one side of the sky to kAcrossMost on the other, which turns a red sky orange and then yellow.
const float kFilmRings      = 3.0;
// kFilmBright: how bright the rings of colour are next to the star.
const float kFilmBright     = 0.35;
// kSparkleGrains: how many grains fit across the sky straight overhead to a third of the way down.
const float kSparkleGrains  = 260.0;
// kSparkleShare: the share of the grains that ever light.
const float kSparkleShare   = 0.35;
// kSparkleSlowest: how many times a grain comes round while the clouds drift once across the picture.
const float kSparkleSlowest = 30.0;
// kSparkleFaster: and how many more times the quickest grain does.
const float kSparkleFaster  = 90.0;
// kSparkleShort: how short each flash is: the higher, the shorter.
const float kSparkleShort   = 10.0;
// kSparkleBright: how bright a lit grain is.
const float kSparkleBright  = 0.3;

// kAirGlowBright: THE AIR ITSELF GLOWS (2026-12-06: like Cherenkov light in the air, but green). A crystal that turns one hard ray into one flash would sparkle only if the rays came a few at a time. Under a pulsar they come by the billion, and the eye sees no grains: it sees the air glow, smooth and a little uneven, like the blue glow round a reactor under water. So a sparkling cargo's sky is mostly this glow, with the grains a faint shimmer on top. Under a pulsar the glow lies in a broad band along its two beams and sweeps round with them (kAirBeamWide: how wide, as a part of the sky); between the beams, and under a star with no beams, kAirGlowLeast of it is left. Its unevenness is the cloud picture's, read once for the banks already (four more made-up numbers here made the shader longer than a card must take). That such stuff glows smoothly is real; the band along the beams is for the look.
const float kAirGlowBright = 0.55;
// kAirGlowLeast: the share of the air's glow left between the beams, or under a star with no beams.
const float kAirGlowLeast  = 0.25;
// kAirBeamWide: how wide the band along the beams is, as a part of the sky.
const float kAirBeamWide   = 0.38;

// kDomeRadius: THE SKY IS A DOME (2026-12-06: a huge dome, not a flat plane). The cloud layer is a shell round the world, not a flat sheet over it. A flat sheet runs away to a line at the horizon; a shell curves down to meet it. kDomeRadius is the world's radius counted in heights of the layer: along a look straight up the layer is 1 away, and along a level look it is the square root of twice that plus one (3 here). Picked for the look: a real world's is far larger, and its clouds do crowd at the horizon.
const float kDomeRadius = 4.0;
// kAcrossMost: the most green added across the sky, from one side to the other (WHAT A CARGO DOES IN THE SKY).
const float kAcrossMost = 0.45;

// A surface with no direction of its own (NormalHere makes it exactly zero) takes this much of the sun, as if half turned to it.
const float kNoDirectionFacing = 0.5;

// THE PICTURE'S BANKS: the game's cloud picture read at two sizes drifting two ways, the two multiplied, 0 to 1 (the HLSL says how)
float BanksFromPicture(float bankA, vec2 onLayer, vec2 drift)
{
	float bankB = textureLod(Tex5, onLayer * (kCloudSize * kCloudSecond) - drift.yx * 2.0, 0.0).r;

	// THE WHITE OF THE PICTURE IS THE CLOUD (the HLSL says why each reading is turned over)
	return 1.0 - clamp(bankA * bankB * kCloudWhite, 0.0, 1.0);
}

// THE BANKS MADE HERE: a number from 0 to 1 that looks random for each of four corners at once (the HLSL says how)
vec4 MadeRandom(vec4 a, vec4 b)
{
	vec4 mixed = a + b * 0.618034;
	vec4 once  = fract(mixed * (mixed * 53.17 + 13.71));

	return fract((once + mixed) * (once * 71.13 + 31.7));
}

// The noise at two places at once, p.xy and p.zw, each in its own squares (the HLSL says how)
vec2 MadeNoiseTwo(vec4 p)
{
	vec4 inside = fract(p);
	vec4 corner = p - inside;
	vec4 eased  = inside * inside * (3.0 - 2.0 * inside);
	vec4 across = fract(corner.xzxz * kMadeStep + vec4(0.0, 0.0, kMadeStep, kMadeStep));
	vec4 down   = fract(corner.yyww * kMadeStep + vec4(0.0, kMadeStep, 0.0, kMadeStep));
	vec4 left   = MadeRandom(across.xxyy, down);
	vec4 right  = MadeRandom(across.zzww, down);
	vec4 rows   = mix(left, right, eased.xxzz);

	return mix(rows.xz, rows.yw, eased.yw);
}

// The banks made here, 0 to 1 (the HLSL says how)
float BanksMadeHere(vec2 onLayer, vec2 drift)
{
	vec2 first  = onLayer * kMadeSquares;
	vec2 second = vec2(2.0 * first.x + first.y, 2.0 * first.y - first.x);
	vec2 sizes  = MadeNoiseTwo(vec4(first + drift, second - drift.yx + 17.37));

	return clamp(kMadeShare * (sizes.x + kMadeSecond * sizes.y) + (kMadeLevel - 0.5 * kMadeSpread), 0.0, 1.0);
}

// THE RING AND THE MOCK SUNS here, and A SECOND RING where it is asked for, in times the disc's colour: drawn over the sky and the walls alike
vec3 CrystalsHere(float toward, float up)
{
	float offRing    = (toward - kRingAt) / kRingWidth;
	float ring       = exp(-offRing * offRing);
	float offLevel   = (up - dot(SunWay.xyz, SkyUp.xyz)) / kMockSunTall;
	float offSecond  = (toward - kSecondRingAt) / kSecondRingWidth;
	float secondRing = exp(-offSecond * offSecond) * SkyDrawn.y * kSecondRingBright;
	vec3  crystals   = DiscColour.rgb * (SkyUp.w * (ring * (kRingBright + kMockSunBright * exp(-offLevel * offLevel)) + secondRing));

	return crystals;
}

// ALL THAT IS ROUND THE STAR on one pixel of sky, for the shader to add up with its own star
struct SkyRound
{
	float glow;        // the glow round the star, in times GlowColour
	float jets;        // a pulsar's two jets, in times the disc's colour
	float halo;        // the halo round a star that is only a point, in times the disc's colour
	float steady;      // how much brighter a pulsar's point and halo are drawn: 1 at the least
	float discSeen;    // how much of the star the ground and the banks leave in sight
	vec3  horizon;     // what the horizon adds
	vec3  haze;        // the lattice's haze, lit
	vec3  bankLight;   // the banks' own light
	vec3  rings;       // a cargo's rings of colour
	vec3  sparkles;    // the air's glow and its sparkle
	vec3  across;      // a colour that changes across the sky
};

// The sky round the star on a pixel of sky that looks along ray (the HLSL says what each word is)
SkyRound SkyRoundTheStar(vec3 ray, float toward, float up, float diffuse, float glowLeft)
{
	float glow = pow(clamp(toward, 0.0, 1.0), kGlowTightness / ((1.0 + kGlowLowWider * SunWay.w) * (1.0 + kPointGlowWider * GlowColour.w))) * kGlowStrength * (1.0 + kGlowLowStronger * SunWay.w);

	// a pulsar's two jets: how far this pixel is along the jets' line on the sky from the star, and how far off that line
	vec3  jetOnSky = JetWay.xyz - SunWay.xyz * dot(JetWay.xyz, SunWay.xyz);
	float jetShows = length(jetOnSky);
	vec3  fromStar = ray - SunWay.xyz * toward;
	float along    = dot(fromStar, jetOnSky / max(jetShows, 0.0001));
	float offJet   = length(fromStar - jetOnSky / max(jetShows, 0.0001) * along);
	float jetWide  = kJetThin + kJetWidens * abs(along);
	float jets     = JetWay.w * kJetBright * step(0.0, toward) * exp(-(offJet * offJet) / (jetWide * jetWide)) * exp(-abs(along) / (kJetLength * jetShows + 0.0001));

	// the halo round a star that is only a point
	float offHalo = (toward - kPointHaloAt) / kPointHaloWidth;
	float halo    = GlowColour.w * kPointHaloBright * exp(-offHalo * offHalo);

	// how far above the horizon this pixel looks, as a sine, and what the horizon adds there
	float sunSide = clamp(toward * 0.5 + 0.5, 0.0, 1.0);
	float lit     = mix(1.0, kHorizonAwayFromSun + (1.0 - kHorizonAwayFromSun) * sunSide * sunSide, SunWay.w);
	vec3  horizon = Horizon.rgb * pow(1.0 - clamp(up, 0.0, 1.0), kHorizonTightness) * lit;

	// how much of the lattice this pixel looks through, what that leaves of the things behind it, and the haze's own light
	float highUp  = clamp(up, 0.0, 1.0);
	float crossed = 1.0 / sqrt(1.0 - kShellAlong * (1.0 - highUp * highUp));
	float seen    = exp(-2.302585 * Lattice.x * kEyeSees * (crossed - 1.0));
	// the banks of cloud in the lattice: where this pixel's look meets the layer, which is a dome
	float domeUp  = max(up, 0.0);
	float toLayer = sqrt(kDomeRadius * kDomeRadius * domeUp * domeUp + 2.0 * kDomeRadius + 1.0) - kDomeRadius * domeUp;
	vec2  onLayer = vec2(dot(ray, CloudEast.xyz), dot(ray, CloudNorth.xyz)) * toLayer;
	vec2  drift   = vec2(CloudEast.w, CloudNorth.w);
	// the cloud picture's first reading
	float bankA   = textureLod(Tex5, onLayer * kCloudSize + drift, 0.0).r;
	// the banks' value, 0 to 1, dark where a bank is: the game's picture's, or the banks made here (-renderbanks=2)
	float banks;

	if (SkyDrawn.x > 1.5)
	{
		banks = BanksMadeHere(onLayer, SkyDrawn.zw);
	}
	else
	{
		banks = BanksFromPicture(bankA, onLayer, drift);
	}

	float clearFrom = kCloudFrom + kCloudMoreBlack * Lattice.x;
	float bank      = (1.0 - smoothstep(clearFrom, clearFrom + kCloudEdge * (1.0 + kDiffuseBanks * diffuse), banks)) * clamp(kCloudThinnest + Lattice.x * kCloudByThick, 0.0, 1.0) * step(0.0001, Lattice.x) * clamp(up * 12.0, 0.0, 1.0);
	float behind    = 1.0 - kCloudHides * bank;
	vec3  bankLight = bank * kCloudLit * (Horizon.rgb * lit + GlowColour.rgb * (kCloudBySun * pow(clamp(toward, 0.0, 1.0), kCloudLobe)));

	// what the cargo does: rings of colour, sparkle, and a colour that changes across the sky
	float fromStar01 = clamp((1.0 - toward) * 4.0, 0.0, 1.0);
	vec3  film       = 0.5 + 0.5 * cos(6.2832 * (fromStar01 * kFilmRings + vec3(0.0, 0.33, 0.67)));
	vec3  rings      = film * (Lattice.y * kFilmBright * (1.0 - fromStar01) * (0.3 + 0.7 * bank));
	// the sparkle (the HLSL says how each grain is made)
	vec2  fine       = onLayer * kSparkleGrains;
	vec2  square     = floor(fine);
	float first      = fract(sin(dot(square, vec2(127.1, 311.7))) * 43758.5453);
	float second     = fract(sin(dot(square, vec2(269.5, 183.3))) * 43758.5453);
	float comes      = pow(clamp(sin(6.2832 * (second + CloudEast.w * floor(kSparkleSlowest + kSparkleFaster * first))), 0.0, 1.0), kSparkleShort);
	float grain      = clamp(1.0 - length(fract(fine) - 0.5) * 2.4, 0.0, 1.0);
	// the air's own glow, a little uneven: the unevenness is the first cloud reading
	float uneven     = bankA;
	float alongBeams = mix(kAirGlowLeast, 1.0, clamp(JetWay.w, 0.0, 1.0) * exp(-(offJet * offJet) / (kAirBeamWide * kAirBeamWide)));
	vec3  airGlow    = (Horizon.rgb + 0.15) * (Lattice.z * kAirGlowBright * (0.55 + 0.45 * uneven) * alongBeams * clamp(up * 12.0, 0.0, 1.0));
	vec3  sparkles   = airGlow + (Horizon.rgb + 0.15) * (Lattice.z * kSparkleBright * step(1.0 - kSparkleShare, first) * comes * grain * clamp(up * 12.0, 0.0, 1.0));
	vec3  across     = vec3(0.0, kAcrossMost, 0.05) * (Lattice.w * clamp(dot(ray, CloudEast.xyz) * 0.5 + 0.5, 0.0, 1.0) * clamp(up + 0.3, 0.0, 1.0));

	// how much of the glow is left
	glow *= glowLeft;

	// NO FADE ON THE STAR, and THE STAR FROM A SHIP (the HLSL says both): the horizon's line, written out by hand so Horizon.w can move it
	float lineUp   = clamp(up * (0.5 / kHorizonEdge) + Horizon.w, 0.0, 1.0);
	float discSeen = behind * (lineUp * lineUp * (3.0 - 2.0 * lineUp));
	vec3  haze     = (1.0 - seen) * (Horizon.rgb * (kHazeBright * lit) + GlowColour.rgb * (kHazeBySun * pow(clamp(toward, 0.0, 1.0), kHazeLobe)));

	// a pulsar's point and halo are drawn as bright as its jets are
	float steady = max(JetWay.w, 1.0);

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

// THE SUN ON A SURFACE: how much of the sun's colour the surface drawn at this pixel gets, 0 to 1. screenPlace is the pixel's place on the
// screen, and place its place on the surface pictures (PlaceOnPicture). open is set to how many of sixteen spots round it have the open sky
// above (sunLook.fxh.glsl)
float SunOnTheSurface(vec2 screenPlace, vec4 place, out float open)
{
	vec3 position = PositionHere(screenPlace, Picture(Tex0, place).r);
	vec3 normal   = NormalHere(place);

	float turned = dot(normal, SunWay.xyz);
	float facing = (dot(normal, normal) == 0.0) ? kNoDirectionFacing : clamp(turned, 0.0, 1.0);

	// how many of sixteen spots round this pixel the sun's ray reaches, and how many have the open sky above (sunLook.fxh.glsl)
	float reached = SunReachedSpots(Tex3, ToPicture, PictureSizes, position, normal, facing);
	open          = SkyOpenSpots(Tex4, ToSky, Sky, position, normal);

	// the shade's share under the open sky, and the rest of the sun wherever it is faced and reached, indoors too
	float sunHere = SunColour.w * (open / 16.0) + (1.0 - SunColour.w) * facing * (reached / 16.0);

	return sunHere;
}
