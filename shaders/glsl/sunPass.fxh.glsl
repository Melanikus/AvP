// sunPass.fxh.glsl: the sun's pass over the screen, all but the star itself, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP
// port. It is shaders/sunPass.fxh (HLSL) line for line, and that file says what every number does and why: change it there and here together.
// lightSun.psh.glsl and lightHole.psh.glsl take it in, after lightShapes.fxh and sunLook.fxh, which this file uses (an included file can't take
// in another here: render_gl.cpp, THE RULES FOR A GLSL FILE). Its three sums, as in the HLSL: CrystalsHere (the ring round the star and its mock
// suns), SkyRoundTheStar (on a pixel of sky, all that is round the star) and SunOnTheSurface (on a pixel with a surface, the sun's light there).
// (Modified 2026-12-15 for the AvP port: until then this file held only SunOnTheSurface, and the sky was not drawn.)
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

// All in the same space as the light list: the camera's (the eye at 0 0 0). See SunLight_ForThisFrame in 3dc/sun_light.cpp.
uniform vec4 SunWay;         // register(c1): .xyz the way TO the sun, one unit long; .w how low the sun is
uniform vec4 SunColour;      // register(c2): .rgb the sun's colour times its strength; .w the shade's share, 0 to 1
uniform vec4 ToPicture[3];   // register(c3): from a place to the shadow picture: across it and down it from 0 to 1, and along the rays
uniform vec4 PictureSizes;   // register(c6): the HLSL's Picture: one texel, a texel in world units, the star's width, "along" in world units
uniform vec4 ToSky[3];       // register(c7): the same three lines, to the sky picture
uniform vec4 Sky;            // register(c10): the same sizes, of the sky picture

// THE SKY'S LOOK, by the air of the world and the sun's height (3dc/sun_light.h, THE AIR OF A WORLD and SkyLook)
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
const float kDiscOutsideDegrees = 1.8;

const float kPointHaloAt     = 0.990;
const float kPointHaloWidth  = 0.004;
const float kPointHaloBright = 0.10;
const float kPointGlowWider  = 3.0;

const float kGlowStrength  = 0.30;
const float kGlowTightness = 1500.0;

const float kGlowLowStronger = 2.0;
const float kGlowLowWider    = 9.0;

const float kHorizonTightness   = 4.0;
const float kHorizonAwayFromSun = 0.2;

const float kRingAt        = 0.927;
const float kRingWidth     = 0.012;
const float kRingBright    = 0.12;
const float kMockSunTall   = 0.035;
const float kMockSunBright = 0.45;

const float kSecondRingAt     = 0.695;
const float kSecondRingWidth  = 0.035;
const float kSecondRingBright = 0.05;

const float kJetLength = 0.6;
const float kJetThin   = 0.003;
const float kJetWidens = 0.03;
const float kJetBright = 1.5;

const float kShellAlong = 0.97535;
const float kEyeSees    = 0.35;
const float kHazeBright = 0.6;
const float kHazeBySun  = 1.2;
const float kHazeLobe   = 6.0;

const float kCloudSize      = 0.85;
const float kCloudSecond    = 2.3;
const float kCloudWhite     = 2.2;
const float kCloudFrom      = 0.18;
const float kCloudEdge      = 0.60;
const float kCloudMoreBlack = 0.03;
const float kCloudHides     = 0.35;
const float kCloudLit       = 0.10;
const float kCloudBySun     = 0.2;
const float kCloudLobe      = 3.0;

const float kCloudThinnest = 0.45;
const float kCloudByThick  = 0.18;

const float kMadeSquares = kCloudSize * 10.87;
const float kMadeStep    = 1.0 / 256.0;
const float kMadeSecond  = 0.5;
const float kMadeLevel   = 0.28;
const float kMadeSpread  = 0.79;
const float kMadeShare   = kMadeSpread / (1.0 + kMadeSecond);

const float kDiffuseByThick = 0.5;
const float kDiffuseIn      = 0.4;
const float kDiffuseOut     = 0.6;
const float kDiffuseDims    = 0.35;
const float kDiffuseBanks   = 1.0;

const float kHorizonEdge = 0.004;

const float kFilmRings      = 3.0;
const float kFilmBright     = 0.35;
const float kSparkleGrains  = 260.0;
const float kSparkleShare   = 0.35;
const float kSparkleSlowest = 30.0;
const float kSparkleFaster  = 90.0;
const float kSparkleShort   = 10.0;
const float kSparkleBright  = 0.3;

const float kAirGlowBright = 0.55;
const float kAirGlowLeast  = 0.25;
const float kAirBeamWide   = 0.38;

const float kDomeRadius = 4.0;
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
