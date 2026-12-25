// starGlobe.psh.glsl: Draws the stars and soft gas clouds round a star system on a globe seen from inside, made wholly from the way each pixel looks and the system's own number (no sky picture): same sky every frame, run and card.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/starGlobe.psh, which says the maths and the reasons. Compared by a script: the numbers are the same except in the HLSL file only: 0.5x2 (counts of the same number written another way).
// Without it, a star system would have a plain black sky behind its bodies.
// Loaded by avpx/renderer/opengl/render_gl_star_globe.cpp (the card layer, avpx/renderer/opengl/render_gl_card.cpp), drawn with avpx/shaders/glsl/avpx/starGlobe.vsh.glsl.
// Written 2026-12-15 for the AvP port.
//
// starGlobe.psh.glsl: avpx/shaders/hlsl/starGlobe.psh in GLSL, for the OpenGL renderer's own drawing of the star globe (avpx/renderer/opengl/render_gl_star_globe.cpp). The HLSL file
// says how the stars and the gas clouds are made and why (THE GAS CLOUDS, THE STARS); this is its maths word for word, with the registers as names, and the two pictures it reads:
//   Tex1: the noise volume, a sampler3D (HLSL's tex3Dlod at level 0), smoothed between texels and wrapped at its edges;
//   Kinds: the star kinds' colours. HLSL reads a picture of sixteen texels a point at a time (tex2Dlod at each texel's middle, never smoothed), which is sixteen numbers, so here they are
//          sixteen numbers, each the 0 to 1 colour a texel of eight bits a colour reads as. The kind picked is the same one: floor(numbers.z * 16).
//
// Nothing is read from a picture of the sky: everything is made here from the way each pixel looks, and from the system's own number (from its name), so each system has its own sky, the same
// every frame, every run and on every card.

in vec3 vLook;   // the way this pixel looks, in the eye's view (starGlobe.vsh.glsl); any length

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform vec4 Globe;       // c0. .x: the system's own number, 0 to 1. .y: cells from the ball's middle to its edge. .z: the share of cells that hold a star. .w: one pixel's width on the sky, in radians, at the screen's middle
uniform vec4 ToWorld[3];  // c1 to c3: the eye's view turned back into the world's ways, a row each (x, y and z of the world)
uniform vec4 Clouds;      // c4. .xyz: where in the noise this system's clouds are (from its number), in texels. .w: how bright they are
uniform vec4 Kinds[16];   // the star kinds' colours, each kind in as many as how often it comes
uniform sampler3D Tex1;   // the noise volume, kNoiseTexels each way

const float kKindsAcross   = 16.0;   // the Kinds' length (avpx/game/weather-water/star_globe_data.h kKindsAcross)
const float kInCell        = 0.7;    // a star stays this far inside its cell's middle, so it is never cut at the cell's edge
const float kFaintest      = 9.0;    // the brightness is a number 0 to 1 to this power: many faint stars, few bright
const float kBrightest     = 1.4;    // and times this
const float kWidePixels    = 0.5;    // a faint star's width on the screen, in pixels (the soft spot's spread)
const float kWiderBright   = 0.8;    // how much wider a bright star is drawn, in pixels, as an eye sees a bright light
const float kTint          = 0.25;   // how much of its kind's colour a star takes: the rest is white

const float kNoiseTexels   = 32.0;                          // the noise volume's size each way (avpx/game/weather-water/star_globe_data.h kNoiseTexels)
const float kCloudSize     = 3.0;                           // the largest clouds: texels of noise for one unit of the way
const vec3  kStreakAcross  = vec3(0.36, 0.80, 0.48);        // the way of the sky the clouds are squeezed across (one unit long)
const float kStreakSqueeze = 2.6;                           // how much: the streaks are that many times longer than wide
const float kBend          = 1.6;                           // how far the slow layer bends the look, in texels
const float kCloudsFrom    = 0.34;                          // the noise's value where the clouds begin
const float kCloudsFull    = 0.82;                          // and where they are at their fullest
const vec3  kCloudDeep     = vec3(0.004, 0.030, 0.150);     // the thin clouds' colour: a deep blue
const vec3  kCloudBright   = vec3(0.006, 0.065, 0.300);     // the full clouds' colour
const vec3  kCloudViolet   = vec3(0.045, 0.040, 0.290);     // the violet some of them lean to
const vec3  kSpaceColour   = vec3(0.000, 0.004, 0.018);     // the sky between the clouds: nearly black, a touch of blue
const float kStreakBright  = 0.30;                          // how much brighter the streaks along the clouds are
const float kLaneDark      = 0.75;                          // how much the darkest lanes take away, of the clouds and the stars

// Three numbers 0 to 1 for a place, with no pattern the eye finds (a mix of the place's numbers with picked ones, folded into 0 to 1)
vec3 MadeRandom(vec3 place)
{
	vec3 mixed = fract(place * vec3(0.1031, 0.1030, 0.0973) + Globe.x);

	mixed += dot(mixed, mixed.yxz + 33.33);

	return fract((mixed.xxy + mixed.yxx) * mixed.zyx);
}

// The noise at a place, in texels: 0 to 1, soft (the card smooths between the volume's texels)
float NoiseAt(vec3 place)
{
	return textureLod(Tex1, place / kNoiseTexels, 0.0).r;
}

// Four layers of the noise, each twice as fine and half as strong as the one before, each turned off the cube's lines by a fixed turn
// (the layers' own picked ways), so no grid of the volume shows: 0 to about 1
float Layers(vec3 place)
{
	float sum = 0.5 * NoiseAt(place);

	place = vec3(place.y + place.z * 0.6, place.z - place.x * 0.6, place.x + place.y * 0.6) * 2.03 + 17.1;
	sum += 0.25 * NoiseAt(place);
	place = vec3(place.z + place.y * 0.6, place.x - place.z * 0.6, place.y + place.x * 0.6) * 2.01 + 31.7;
	sum += 0.125 * NoiseAt(place);
	place = vec3(place.y - place.x * 0.6, place.z + place.y * 0.6, place.x - place.z * 0.6) * 1.97 + 7.3;
	sum += 0.0625 * NoiseAt(place);

	return sum / 0.9375;
}

// The eight corners of a cube, from 0, 0, 0
const vec3 kCorner[8] = vec3[8](
	vec3(0.0, 0.0, 0.0), vec3(1.0, 0.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(1.0, 1.0, 0.0),
	vec3(0.0, 0.0, 1.0), vec3(1.0, 0.0, 1.0), vec3(0.0, 1.0, 1.0), vec3(1.0, 1.0, 1.0));

// main: Draws the stars and soft gas clouds round a star system on a globe seen from inside, made wholly from the way each pixel looks and the system's own number (no sky picture): same sky every frame, run and card.
void main()
{
	// the way in the world, as a point on the ball of one unit
	vec3 look = normalize(vLook);
	vec3 way  = normalize(vec3(dot(ToWorld[0].xyz, look), dot(ToWorld[1].xyz, look), dot(ToWorld[2].xyz, look)));

	// THE GAS CLOUDS (the HLSL file says how): the look in the noise, squeezed across the streaks' way, bent by the slow layer, then the four layers; the
	// clouds where those are high enough; the streaks where the clouds' noise is near a middle value of their own; the lanes where it is highest
	vec3  place   = way * kCloudSize + Clouds.xyz;
	vec3  inCloud = place + kStreakAcross * (dot(place, kStreakAcross) * (kStreakSqueeze - 1.0));
	float slow    = NoiseAt(inCloud * 0.5 + 11.0);

	inCloud += kStreakAcross * ((slow - 0.5) * kBend * 2.0) + vec3(slow, -slow, slow) * kBend;

	float dense  = Layers(inCloud);
	float cloud  = smoothstep(kCloudsFrom, kCloudsFull, dense);
	float streak = 1.0 - clamp(abs(dense - 0.62) * 9.0, 0.0, 1.0);
	float lane   = smoothstep(0.80, 0.92, dense) * cloud;
	vec3  hue    = mix(kCloudBright, kCloudViolet, clamp(slow * 1.6 - 0.5, 0.0, 1.0));
	vec3  light  = kSpaceColour + mix(kCloudDeep, hue, cloud) * cloud * (1.0 + kStreakBright * streak) * (1.0 - kLaneDark * lane);

	// THE STARS, over the clouds, dimmed in their dark lanes
	vec3 first = floor(way * Globe.y - 0.5);
	vec3 stars = vec3(0.0);

	for (int corner = 0; corner < 8; corner++)
	{
		vec3 cell    = first + kCorner[corner];
		vec3 numbers = MadeRandom(cell);
		// three more from the same three, mixed again (a second MadeRandom costs the card as many steps again)
		vec3 more    = fract(numbers.yzx * 37.17 + numbers.zxy * 11.13);

		// the star's way: its place in the cell, on the ball of one unit, and how far off this pixel's way that is, in pixels
		vec3  star = normalize(cell + 0.5 + (more - 0.5) * kInCell);
		float off  = length(way - star) / max(Globe.w, 0.000001);

		// whether the cell holds one, how bright it is, how wide, and its colour: white, with a little of its kind's
		float holds  = step(1.0 - Globe.z, numbers.x);
		float bright = holds * kBrightest * pow(numbers.y, kFaintest);
		float wide   = kWidePixels + kWiderBright * bright;
		vec3  kind   = Kinds[clamp(int(floor(numbers.z * kKindsAcross)), 0, 15)].rgb;
		vec3  colour = mix(vec3(1.0), kind, kTint);

		stars += colour * bright * exp(-(off * off) / (wide * wide));
	}

	Color = vec4(light + stars * (1.0 - kLaneDark * lane), 1.0);
}
