// water.vsh.glsl: shaders/water.vsh in GLSL, for the OpenGL renderer's own drawing of AvPx's water (3dc/render_gl_water.cpp). Written 2026-12-15 for the AvP port. The HLSL file
// says the same maths and says why; this is it word for word, with the registers as names; the waves' sums are in waterWaves.glslh.
//
// One small grid of 128 x 128 corners is the only shape. The game draws each water surface as tiles of it, and this puts each corner where stock water puts it: its place in the
// tile, the sea's waves and every ripple that can reach the tile, then stock's see-through and stock's picture, nudged by the waves. Every angle is in the game's 4096 steps.

#include "waterWaves.glslh"

in vec4 Grid;   // the corner's place in its tile: 0 to 127 across (x) and deep (z)
in vec4 Edge;   // its numbers from the level (stream 1): its distance to the nearest wall, that wall's run per rise x 2048, its room, its calm; only the calm is read

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;

void main()
{
	// The corner, from the tile's first corner. The last squares of a surface stop at its edge (they fold flat there)
	vec2 here = min(Grid.xy * Tile.z, Reach.xy);

	// The sea's waves: with no wind stock's two, each bent by the surface's sharpness; with wind the wind's sea, whose crests move the corner sideways as well
	vec2 move;
	float offset = SwellOffsetAndMove(here, move);

	// under a roof the wind's waves fade, never their moves
	float calm = WindCalm(Edge);

	offset *= calm;

	// Every ripple that can reach the tile, summed apart from the waves and held to 256 up or down, as stock held it. In the editor's flat look every ring whole from its birth
	float wholeInEditor = Editor.x > 0.5 ? 1.0 : 0.0;
	float rings = 0.0;

	for (int i = 0; i < RippleCount; i++)
	{
		rings += RingLiftWhole(here, Ripples[i]) * max(RingGrownIn(Ripples[i].z), wholeInEditor);
	}

	float rippled = RingsHeld(rings);

	offset += rippled;

	// A whole number, as stock's. The surface's height first; up, no cut on the whole; down (y is down: a positive offset), a trough stops at the surface's floor
	offset = min(trunc(offset * Height.x), Height.y);

	// Where the corner stands: stock's offset in the game; in the editor's flat look the ripples' alone
	float height = Editor.x > 0.5 ? min(trunc(rippled * Height.x), Height.y) : offset;

	// moved sideways by the wind's crests, never in the editor's flat look
	gl_Position = FromDirect3D(WaterProjected(WaterOnList(Editor.x > 0.5 ? here : here + move, height)));

	// Stock's see-through and stock's picture, nudged by the waves
	vDiffuse = vec4(Colour.rgb, WaterSeeThrough(offset));
	vSpecular = vec4(0.0);
	vTexture0 = WaterPicture(Editor.x > 0.5 ? here : PicturePlace(here, move, calm), offset);
}
