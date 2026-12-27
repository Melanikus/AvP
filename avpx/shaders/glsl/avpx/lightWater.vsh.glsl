// lightWater.vsh.glsl: Vertex half of the per-pixel lit water: places the water's corners as water.vsh does and hands on where each is, which way the water faces there, the floor's baked light and whether the eye is above the water.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightWater.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the lit water would not move with the swells and rings.
// Loaded by avpx/renderer/opengl/render_gl_water.cpp (the card layer), when lights are added per pixel, drawn with lightWater.psh.glsl or lightWaterSun.psh.glsl.
//
// The same corners as water.vsh.glsl, by the same sums (waterWaves.glslh: one wave for both), and for lightWater.psh.glsl two things more: where the corner is, in the space the
// light list's shaders use (lightShapes.fxh: the eye at 0 0 0), and which way the water faces there, from the waves' own slopes (SeaAt, RingSlope), so its light follows every
// swell and ring as they are drawn; and the floor's baked light under the corner (FloorBase). The colour is the lights' (lightWater.psh.glsl).

#include "waterWaves.glslh"

// THE FLOOR'S BAKED LIGHT at the tile's four corners: red, green and blue from 0 to 1 at its first corner, then along x, then along z, then the far one; mixed across the tile below
uniform vec4 FloorBase[4];

in vec4 Grid;   // the corner's place in its tile: 0 to 127 across (x) and deep (z)
in vec4 Edge;   // its numbers from the level, as water.vsh.glsl's (stream 1): only w, its calm, is read

out vec4 vDiffuse;    // alpha: stock's see-through
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
out vec2 vTexture0;   // stock's picture, nudged by the waves
out vec3 vPlace;      // where the corner is, in the light list's space
out vec3 vFacing;     // which way the water faces there, in the same space (not made one long: the pixel shader does that)
out vec3 vBase;       // the floor's baked light under it, 0 to 1
out float vAbove;     // 1 when the eye is above the water, 0 when it is under it

// main: Vertex half of the per-pixel lit water: places the water's corners as water.vsh does and hands on where each is, which way the water faces there, the floor's baked light and whether the eye is above the water.
void main()
{
	// The corner, from the tile's first corner, and its waves and rings, as water.vsh.glsl: with each one's slope as well
	vec2 here = min(Grid.xy * Tile.z, Reach.xy);
	vec2 move, slope;
	float offset = SeaAt(here, move, slope);   // with wind, its crests move the corner sideways as well (waterWaves.glslh)
	float calm = WindCalm(Edge);               // under a roof the wind's waves fade, their slopes with them, never their moves

	offset *= calm;
	slope *= calm;

	// the rings summed apart from the waves and held as water.vsh.glsl holds them, their slope with them: none where their sum is held
	float rings = 0.0;
	vec2 ringSlope = vec2(0.0, 0.0);

	for (int i = 0; i < RippleCount; i++)
	{
		rings += RingLift(here, Ripples[i]);
		ringSlope += RingSlope(here, Ripples[i]);
	}

	offset += RingsHeld(rings);
	slope += ringSlope * RingsSlopeKept(rings);

	// The height as water.vsh.glsl has it; where a trough is cut at the floor, the water there is flat. Never the level editor's flat look
	float drawn = offset * Height.x;
	vec2 tilted = slope * Height.x * (drawn < Height.y ? 1.0 : 0.0);

	// Never leaning more than kMostLean (Tao 3: the slopes come from numbers in the level file)
	const float kMostLean = 16.0;

	tilted *= min(1.0, kMostLean / max(length(tilted), 1.0e-6));

	offset = min(trunc(offset * Height.x), Height.y);

	vec4 onList = WaterOnList(here + move, offset);

	gl_Position = FromDirect3D(WaterProjected(onList));
	vDiffuse = vec4(1.0, 1.0, 1.0, WaterSeeThrough(offset));
	vSpecular = vec4(0.0);
	vTexture0 = WaterPicture(PicturePlace(here, move, calm), offset);   // still under a roof (waterWaves.glslh)
	vPlace = onList.xyz;

	// The floor's baked light here: the tile's four corners, mixed by how far across the tile the corner is (Reach is never under 1 in the sum, so it never divides by 0)
	vec2 across = here / max(Reach.xy, 1.0);

	vBase = mix(mix(FloorBase[0].rgb, FloorBase[1].rgb, across.x), mix(FloorBase[2].rgb, FloorBase[3].rgb, across.x), across.y);

	// Which way it faces: up out of the water (y is down in the world, so up is -y), leaning toward each way the water drops, turned into the light list's space as the corner was
	// (WaterOnList), with no move (a way, not a place)
	vec3 up = vec3(tilted.x, -1.0, tilted.y);

	vFacing = vec3(dot(up, WorldToView[0].xyz), -dot(up, WorldToView[1].xyz), dot(up, WorldToView[2].xyz));

	// Seen from under the water, it faces down, toward the eye. Which side the eye is on is the FLAT surface's, the same for every corner
	vec3 flatUp = vec3(-WorldToView[0].y, WorldToView[1].y, -WorldToView[2].y);

	float under = (dot(flatUp, WaterOnList(here, 0.0).xyz) > 0.0) ? 1.0 : 0.0;

	vFacing *= 1.0 - 2.0 * under;

	// and the same side for the pixel shader, which mirrors the sky only to an eye above the water
	vAbove = 1.0 - under;
}
