// shoulderLamp.psh.glsl: Paints the marine's shoulder lamp over the finished picture: a soft round spot (the only part that lights anything, and adds the walls' own colour in a dark room) and a faint cone of haze from the shoulder; every size and strength comes from the game.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/shoulderLamp.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the lamp would have no spot and no beam on the screen.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/shoulderLamp.psh.glsl for the effect shoulderLamp (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
// Modified 2026-12-21 for the AvP port.
//
// The loader puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file. The loader ties a picture to
// a stage by its name, so the HLSL file's SurfaceColour (stage 3) is Tex3 here and its SurfaceDistance (stage 4) is Tex4. An empty stage reads as
// black, as on Direct3D, and black adds nothing.
//
// WHAT DIFFERS FROM THE HLSL: the pictures are read the right way up. vTexture0 counts down the screen, as the HLSL's Place does, but
// the pictures on stages 3 and 4 were drawn by OpenGL, so their first row is the bottom one (lightShapes.fxh.glsl's Picture() does the
// same). Read at vTexture0 as it is, the spot took each pixel's surface, colour and distance from the pixel mirrored about the middle row.
//
// The game's numbers for this file's uniforms are their places in the order of their names: 0 Beam, 1 Edges, 2 Lamp, 3 Middle, 4 Spill, 5 Spot, 6 Swing,
// 7 Tex3, 8 Tex4. DrawShoulderLamp sends them by those numbers. (: Edges, the spot's edges from the cone, and Spill.)

// kSizeAtShoulder: How far the cone reaches from its line, where it leaves the shoulder.
const float kSizeAtShoulder = 0.02;
// kEdgeSoftness: How much of the cone's edge is a soft slope, from 0 for a hard line to 1 for soft all the way in. The saved look was 0.6. (Modified 2026-12-21 for the AvP port: the spot's edges were this too; they're the cone's angles now, from the game, and the hot middle's size and softness are kShoulderLampMiddleSize and kShoulderLampMiddleSoftness there.).
const float kEdgeSoftness = 0.48;
// kLightInTheMiddle: How much of the spot's light is in its brighter middle, from 0 to 1. The saved look was 0.5.
const float kLightInTheMiddle = 0.5;
// kHaze: THE CONE'S BRIGHTNESS: the haze it adds to the picture, as a colour from 0 to 1, where it's strongest. It can't show anything of what's behind it, whatever this is.
const vec3 kHaze = vec3(0.040, 0.037, 0.030);
// kBrightnessAtShoulder: How bright the cone is where it leaves the shoulder, where its far end is 1. The saved look was 0.3.
const float kBrightnessAtShoulder = 0.3;
// kBrighten: How much each brightening adds to what's already there in the spot, for red, green and blue. 1 is double, and it brightens twice. The saved look was 1, 0.92, 0.78.
const vec3 kBrighten = vec3(1.0, 0.92, 0.78);
// kGlow: The little glow that's added in the spot, as a colour from 0 to 1. The saved look was 0.026, 0.024, 0.019.
const vec3 kGlow = vec3(0.026, 0.024, 0.019);
// kOnWalls: How much of a wall's own colour the spot shows, where it's strongest and the wall is close. 1 shows the wall as bright as its picture.
const vec3 kOnWalls = vec3(1.1, 1.02, 0.88);

in vec2 vTexture0;   // the HLSL file's Place: how far across and down the screen, each from 0 to 1

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex3;   // SurfaceColour: what colour each wall really is, with no light on it, and alpha 1 where a surface is
uniform sampler2D Tex4;   // SurfaceDistance: how far away it is

uniform vec4 Lamp;     // .x how strong now, .y 0 to brighten and 1 to add, .z how much of the walls' own colour, .w how wide the screen is for its height
uniform vec4 Swing;    // .zw where the cone starts
uniform vec4 Spot;     // .x how far the spot reaches (where its light is gone), .y where it starts to fall, .z how strong, .w one over the half-distance on walls
uniform vec4 Beam;     // .xy the cone's line, .z one over its length squared
uniform vec4 Middle;   // .xy the spot's middle, .z 1 when there are no pictures to say where a surface is
uniform vec4 Edges;    // the spot's edges from the cone, ready to use: a distance times .x plus .y, and times .z plus .w for the hot middle
uniform vec4 Spill;    // the spill round the spot, ready to use: a distance times .x plus .y, 1 inside the cone and 0 at the spill's edge; .z how strong (LAMPSPILL)

// 1 well inside the edge, 0 outside it, and a slope between
float Inside(float distance, float edge)
{
	return 1.0 - smoothstep(edge * (1.0 - kEdgeSoftness), edge, distance);
}

// The same slope, for an edge given as where along it this is: 0 or less is inside, 1 or more outside
float Falls(float along)
{
	float t = clamp(along, 0.0, 1.0);
	return 1.0 - t * t * (3.0 - 2.0 * t);
}

// main: Paints the marine's shoulder lamp over the finished picture: a soft round spot (the only part that lights anything, and adds the walls' own colour in a dark room) and a faint cone of haze from the shoulder; every size and strength comes from the game.
void main()
{
	vec2 wide = vec2(Lamp.w, 1.0);
	vec2 here = vTexture0 * wide;
	vec2 start = Swing.zw;
	vec2 aim = Middle.xy;
	vec2 beam = Beam.xy;

	// The cone
	float along = clamp(dot(here - start, beam) * Beam.z, 0.0, 1.0);
	float cone = Inside(distance(here, start + beam * along), mix(kSizeAtShoulder, Spot.x, along)) * mix(kBrightnessAtShoulder, 1.0, along);
	vec3 haze = kHaze * cone;

	// The spot, a wide layer and a smaller one
	float fromAim = distance(here, aim);
	float spot = max(mix(Falls(fromAim * Edges.x + Edges.y), Falls(fromAim * Edges.z + Edges.w), kLightInTheMiddle), clamp(fromAim * Spill.x + Spill.y, 0.0, 1.0) * Spill.z) * Spot.z;

	// The wall's own colour, less the further away it is
	vec2 onPicture = vec2(vTexture0.x, 1.0 - vTexture0.y);   // see the top: the pictures' first row is the bottom one
	vec4 surface = texture(Tex3, onPicture);
	float howFar = texture(Tex4, onPicture).r * Spot.w;
	vec3 onWall = surface.rgb * kOnWalls * Lamp.z / (1.0 + howFar * howFar);

	// The spot only where a surface is, unless Middle.z says there's no picture to tell
	spot *= clamp(surface.a + Middle.z, 0.0, 1.0);

	Color = AlphaTested(vec4(mix(kBrighten * spot, (kGlow + onWall) * spot + haze, Lamp.y) * Lamp.x, 1.0));
}
