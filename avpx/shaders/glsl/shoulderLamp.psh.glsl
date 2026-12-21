// shoulderLamp.psh.glsl: the marine's shoulder lamp, its spot and its cone, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port.
// It is shaders/shoulderLamp.psh (HLSL) line for line, and that file says what every number does and why it looks as it does: change a number
// there and here together. It pairs with orthoVertex.vsh.glsl, and DrawShoulderLamp in 3dc/d3d_render.cpp draws it over the whole screen.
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
// 7 Tex3, 8 Tex4. DrawShoulderLamp sends them by those numbers. (Modified 2026-12-21 for the AvP port: Edges, the spot's edges from the cone, and Spill.)

const float kSizeAtShoulder = 0.02;
const float kEdgeSoftness = 0.48;
const float kLightInTheMiddle = 0.5;
const vec3 kHaze = vec3(0.040, 0.037, 0.030);
const float kBrightnessAtShoulder = 0.3;
const vec3 kBrighten = vec3(1.0, 0.92, 0.78);
const vec3 kGlow = vec3(0.026, 0.024, 0.019);
const vec3 kOnWalls = vec3(1.1, 1.02, 0.88);

in vec2 vTexture0;   // the HLSL file's Place: how far across and down the screen, each from 0 to 1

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
