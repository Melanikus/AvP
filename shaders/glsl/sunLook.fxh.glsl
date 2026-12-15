// sunLook.fxh.glsl: how the sun's shadows and the open sky are read, for every OpenGL shader that lights with the sun. Written 2026-12-15 for the
// AvP port. It is shaders/sunLook.fxh (HLSL) line for line, and that file says what every number does and why: change a number there and here
// together. lightSun.psh.glsl and lightGunSun.psh.glsl take it in (#include "sunLook.fxh").
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Reading the sun's two pictures. OpenGL drew them (sunDepth.vsh.glsl), so their first row is at the bottom, and the HLSL's places count
//   from the top. SunLookUp reads the place the HLSL means, as lightShapes.fxh.glsl's Picture does for the surface pictures; it is its own
//   function here because lightGunSun.psh.glsl doesn't take in lightShapes.fxh.glsl (its header says why).
// - The arrays of spots are GLSL's: const vec2 name[16] = vec2[16](...).

// ---- HOW THE SUN'S SHADOWS LOOK

const float kSunLiftTexels = 1.5;
const float kSunSlackTexels = 1.0;
const float kSunSlackSlantTexels = 3.0;

// ---- WHERE THE DAYLIGHT STOPS AT A ROOF'S EDGE

const float kSkySpreadTexels = 2.0;
const float kSkyLiftTexels  = 1.5;
const float kSkySlackTexels = 2.0;

// A WIDER STAR'S SPOTS ON A SLANTED SURFACE
const float kSunMostLean = 6.0;

// THE SPOTS: our sun's and a smaller star's, four by four, a step apart
const vec2 kSpotsOfOurSun[16] = vec2[16](
	vec2(-1.5, -1.5), vec2(-0.5, -1.5), vec2(0.5, -1.5), vec2(1.5, -1.5),
	vec2(-1.5, -0.5), vec2(-0.5, -0.5), vec2(0.5, -0.5), vec2(1.5, -0.5),
	vec2(-1.5,  0.5), vec2(-0.5,  0.5), vec2(0.5,  0.5), vec2(1.5,  0.5),
	vec2(-1.5,  1.5), vec2(-0.5,  1.5), vec2(0.5,  1.5), vec2(1.5,  1.5));

// PAST OUR SUN'S WIDTH, EACH SPOT IN A ROW AND A COLUMN OF ITS OWN
const vec2 kSpotsPastOurSun[16] = vec2[16](
	vec2(-0.9, -0.9), vec2(-1.3, -0.5), vec2(-1.1,  0.7), vec2(-1.5,  1.1),
	vec2(-0.1, -1.1), vec2(-0.3, -0.7), vec2(-0.7,  0.3), vec2(-0.5,  1.3),
	vec2( 0.3, -1.5), vec2( 0.1, -0.3), vec2( 0.5,  0.1), vec2( 0.7,  1.5),
	vec2( 1.1, -1.3), vec2( 1.5, -0.1), vec2( 0.9,  0.5), vec2( 1.3,  0.9));

// One of the sun's two pictures read at a place counted from the top, as the HLSL counts: see above
float SunLookUp(sampler2D picture, vec2 place)
{
	return textureLod(picture, vec2(place.x, 1.0 - place.y), 0.0).r;
}

// SOFT EDGES: how many of sixteen spots of the sun's shadow picture round this place the sun's ray reaches, 0 to 16
float SunReachedSpots(sampler2D shadows, vec4 toPicture[3], vec4 picture, vec3 position, vec3 normal, float facing)
{
	// where this place falls on the sun's picture, lifted a little off its own surface
	vec4  lifted = vec4(position + normal * (kSunLiftTexels * picture.y), 1.0);
	vec2  onPicture = vec2(dot(lifted, toPicture[0]), dot(lifted, toPicture[1]));
	float along = dot(lifted, toPicture[2]);
	float slack = (kSunSlackTexels + kSunSlackSlantTexels * (1.0 - facing)) * picture.y / picture.w;
	float reached = 0.0;

	// A WIDER STAR'S SPOTS ON A SLANTED SURFACE (the HLSL says how)
	vec3  acrossFaced = cross(toPicture[1].xyz, normal);
	vec3  downFaced   = cross(normal, toPicture[0].xyz);
	float turn        = dot(toPicture[0].xyz, acrossFaced);
	vec2  lean        = vec2(dot(toPicture[2].xyz, acrossFaced), dot(toPicture[2].xyz, downFaced));
	float mostLean    = kSunMostLean * abs(turn) * picture.y / (picture.w * picture.x);

	lean *= min(1.0, mostLean / max(length(lean), 1.0e-30));

	vec2 leanPerSpot = (turn != 0.0 ? lean / turn : vec2(0.0, 0.0)) * (picture.x * max(picture.z - 1.0, 0.0));
	bool pastOurSun  = picture.z > 1.0;   // THE SPOTS (above): each in a row and a column of its own

	for (int k = 0; k < 16; k++)
	{
		vec2 fromMiddle = pastOurSun ? kSpotsPastOurSun[k] : kSpotsOfOurSun[k];
		vec2 spot       = onPicture + fromMiddle * (picture.x * picture.z);

		reached += (SunLookUp(shadows, spot) + slack >= along + dot(fromMiddle, leanPerSpot)) ? 1.0 : 0.0;
	}

	return reached;
}

// THE OPEN SKY: the same sixteen spots on the picture taken straight down, spread wider. How many have nothing above this place, 0 to 16
float SkyOpenSpots(sampler2D skyPicture, vec4 toSky[3], vec4 sky, vec3 position, vec3 normal)
{
	vec4  liftedForSky = vec4(position + normal * (kSkyLiftTexels * sky.y), 1.0);
	vec2  onSky = vec2(dot(liftedForSky, toSky[0]), dot(liftedForSky, toSky[1]));
	float down = dot(liftedForSky, toSky[2]);
	float skySlack = kSkySlackTexels * sky.y / sky.w;
	float open = 0.0;

	for (int skyRow = 0; skyRow < 4; skyRow++)
	{
		for (int skyColumn = 0; skyColumn < 4; skyColumn++)
		{
			vec2 spot = onSky + (vec2(float(skyColumn), float(skyRow)) - 1.5) * (kSkySpreadTexels * sky.x);

			open += (SunLookUp(skyPicture, spot) + skySlack >= down) ? 1.0 : 0.0;
		}
	}

	return open;
}
