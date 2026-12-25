// lightWater.vsh: AvPx's water LIT PER PIXEL, the vertex half (the pixel half is lightWater.psh). It places the water's corners as water.vsh does
// and hands on where each is and which way the water faces. Without it the lit water would not move with the swells and rings. See
// AvPxWater_DrawOnCard in avpx/renderer/shared/d3d_render.cpp, which uses this only while lights are added per pixel. READ FIRST: waterWaves.fxh.
//
// The same corners as water.vsh, by the same sums (waterWaves.fxh: one wave for both), and for lightWater.psh two things more: where the corner is, in
// the space the light list's shaders use (lightShapes.fxh: the eye at 0 0 0), and which way the water faces there, from the waves' own slopes
// (SwellSlope, RingSlope), so its light follows every swell and ring as they are drawn; and the floor's baked light under the corner (FloorBase,
// below). The colour is the lights' (lightWater.psh). Model 3, as its pixel shader is (its name starts "light": avpx/renderer/direct3d9/shader_model.h).

#include "waterWaves.fxh"

// THE FLOOR'S BAKED LIGHT at the tile's four corners (added 2026-12-05 for the AvP port, a coarse first version: projload.cpp WaterFloorBase, sent by
// d3d_render.cpp): red, green and blue from 0 to 1 at its first corner, then along x, then along z, then the far one; mixed across the tile below
float4 FloorBase[4] : register(c237);

// What the game gives for each corner this vertex shader draws.
struct VS_INPUT
{
    float2 Grid : POSITION;     // the corner's place in its tile: 0 to 127 across (x) and deep (z)
    float4 Edge : TEXCOORD1;    // its numbers from the level, as water.vsh's (stream 1; added 2026-12-05 for the AvP port): only w, its calm, is read yet
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;      // alpha: stock's see-through
    float2 Texture  : TEXCOORD0;   // stock's picture, nudged by the waves
    float3 Place    : TEXCOORD1;   // where the corner is, in the light list's space
    float3 Facing   : TEXCOORD2;   // which way the water faces there, in the same space (not made one long: the pixel shader does that)
    float3 Base     : TEXCOORD3;   // the floor's baked light under it, 0 to 1
    float  Above    : TEXCOORD4;   // 1 when the eye is above the water, 0 when it is under it (below)
};

// vs_main: Vertex half of the per-pixel lit water: places the water's corners as water.vsh does and hands on where each is, which way the water faces there, the floor's baked light and whether the eye is above the water.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // The corner, from the tile's first corner, and its waves and rings, as water.vsh: with each one's slope as well
    float2 here = min(In.Grid * Tile.z, Reach.xy);
    float2 move, slope;
    float offset = SeaAt(here, move, slope);   // with wind, its crests move the corner sideways as well (waterWaves.fxh; added 2026-12-05 for the AvP port)
    float calm = WindCalm(In.Edge);            // under a roof the wind's waves fade, their slopes with them, never their moves (added 2026-12-05 for the AvP port)

    offset *= calm;
    slope *= calm;

    // the rings summed apart from the waves and held as water.vsh holds them, their slope with them: none where their sum is held (waterWaves.fxh
    // THE RINGS' CUT; modified 2026-12-05 for the AvP port)
    float rings = 0.0f;
    float2 ringSlope = float2(0.0f, 0.0f);

    for (int i = 0; i < RippleCount; i++)
    {
        rings += RingLift(here, Ripples[i]);
        ringSlope += RingSlope(here, Ripples[i]);
    }

    offset += RingsHeld(rings);
    slope += ringSlope * RingsSlopeKept(rings);

    // The height as water.vsh has it; where a trough is cut at the floor, the water there is flat. Never the level editor's flat look (the ripples'
    // height alone): the editor is never lit, and d3d_render.cpp draws with this shader only outside that look
    float drawn = offset * Height.x;
    float2 tilted = slope * Height.x * (drawn < Height.y ? 1.0f : 0.0f);

    // Never leaning more than kMostLean (Tao 3: the slopes come from numbers in the level file). Over every number a level may give, the two waves
    // lean at most 1.31 and one ring at most 12.55 (sharpness 25%, height 400%, a ring of radius 200 on squares of 100: worked out 2026-12-05 from these
    // sums), so this only holds back rings piled on one another, and keeps the facing a plain number whatever comes
    const float kMostLean = 16.0f;

    tilted *= min(1.0f, kMostLean / max(length(tilted), 1.0e-6f));

    offset = min(trunc(offset * Height.x), Height.y);

    float4 onList = WaterOnList(here + move, offset);

    Out.Position = WaterProjected(onList);
    Out.Diffuse  = float4(1.0f, 1.0f, 1.0f, WaterSeeThrough(offset));
    Out.Texture  = WaterPicture(PicturePlace(here, move, calm), offset);   // still under a roof (waterWaves.fxh; modified 2026-12-05 for the AvP port)
    Out.Place    = onList.xyz;

    // The floor's baked light here: the tile's four corners, mixed by how far across the tile the corner is (Reach is never under 1 in the sum, so it
    // never divides by 0)
    float2 across = here / max(Reach.xy, 1.0f);

    Out.Base = lerp(lerp(FloorBase[0].rgb, FloorBase[1].rgb, across.x), lerp(FloorBase[2].rgb, FloorBase[3].rgb, across.x), across.y);

    // Which way it faces: up out of the water (y is down in the world, so up is -y), leaning toward each way the water drops, turned into the light
    // list's space as the corner was (WaterOnList), with no move (a way, not a place)
    float3 up = float3(tilted.x, -1.0f, tilted.y);

    Out.Facing = float3(dot(up, WorldToView[0].xyz), -dot(up, WorldToView[1].xyz), dot(up, WorldToView[2].xyz));

    // Seen from under the water, it faces down, toward the eye. Which side the eye is on is the FLAT surface's, the same for every corner (since
    // 2026-12-05; before, each pixel turned by its own leaning facing, and far off, where the eye looks along the water, the far side of each wave
    // turned away and went black)
    float3 flatUp = float3(-WorldToView[0].y, WorldToView[1].y, -WorldToView[2].y);

    float under = (dot(flatUp, WaterOnList(here, 0.0f).xyz) > 0.0f) ? 1.0f : 0.0f;

    Out.Facing *= 1.0f - 2.0f * under;

    // and the same side for the pixel shader, which mirrors the sky only to an eye above the water (lightWater.psh, THE SKY IN THE WATER)
    Out.Above = 1.0f - under;

    return Out;
}
