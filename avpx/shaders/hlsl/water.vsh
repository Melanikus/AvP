// water.vsh: AvPx's water on the card, the vertex shader that makes the water's surface move: the same look as the game's own water, drawn by the card.
// Without it AvPx's water would not be drawn on the card. READ FIRST: waterWaves.fxh (the waves' numbers and sums, shared with lightWater.vsh), then
// this head. See AvPxWater_DrawOnCard in avpx/renderer/shared/d3d_render.cpp. The pixel half is pixel.psh.
//
// One small grid of 128 x 128 corners is the only shape. The game draws each water surface as tiles of it, and this puts each corner where
// stock water puts it: its place in the tile, stock's two waves and every ripple that can reach the tile, as stock's EffectOfRipples
// (avpx/game/effects/particle.cpp) works them out, then stock's see-through and stock's picture, nudged by the waves, as D3D_DrawWaterPatch
// (avpx/renderer/shared/d3d_render.cpp) gives them. The game's circle has 4096 steps (GetSin), so every angle here is in those steps.
//
// A ripple's distance is the real one, so a ring is a circle, and a corner is not cut at 256 either way. It rises as high as its waves and rings add up to, and
// sinks only to the surface's FLOOR: a flat plane its floor depth below the surface (c212's y), where a trough stops.
//
// Its SHAPE (the record's layout 5): c212's z, the SHARPNESS k, bends every wave's and ring's sine as sign(s) times |s| to the power k: k 1 is the sine itself,
// below 1 fuller and rounder, above 1 narrower crests and troughs. It bends both sides alike, so the water's middle level never moves. c212's w, the ring
// EDGE e, eases each ring to nothing at its rim: 0 is a ring that ends where its sine's last turn ends, 1 brings the ring and its slope to 0 at the rim, so it has no crease there.
//
// Its numbers and its sums are in waterWaves.fxh, shared with lightWater.vsh, the water lit per pixel, so the two are one wave.

#include "waterWaves.fxh"

// What the game gives for each corner this vertex shader draws.
struct VS_INPUT
{
    float2 Grid : POSITION;     // the corner's place in its tile: 0 to 127 across (x) and deep (z)
    float4 Edge : TEXCOORD1;    // its numbers from the level (stream 1, avpx_water_stream.h; added 2026-12-05 for the AvP port): x its distance to the
                                // nearest wall, y that wall's run per rise x 2048, z its room, w its calm (waterWaves.fxh WindCalm); only w is read yet
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;
    float4 Specular : COLOR1;
    float2 Texture  : TEXCOORD0;
};

// vs_main: Makes AvPx's water move on the card: one 128 by 128 grid of corners placed per tile by stock's two waves, every ripple that can reach it, the surface's sharpness and edge, then stock's see-through and picture; the sums live in waterWaves.fxh, shared with lightWater.vsh.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // The corner, from the tile's first corner. The last squares of a surface stop at its edge (they fold flat there)
    float2 here = min(In.Grid * Tile.z, Reach.xy);

    // The sea's waves (waterWaves.fxh SeaAt): with no wind stock's two, 32 and 16 high, each bent by the surface's sharpness; with wind the
    // wind's sea, whose crests move the corner sideways as well (move; added 2026-12-05 for the AvP port)
    float2 move;
    float offset = SwellOffsetAndMove(here, move);

    // under a roof the wind's waves fade, never their moves (waterWaves.fxh WindCalm; added 2026-12-05 for the AvP port)
    float calm = WindCalm(In.Edge);

    offset *= calm;

    // Every ripple that can reach the tile (waterWaves.fxh RingLiftWhole), summed apart from the waves and held to 256 up or down, as stock held it
    // (THE RINGS' CUT, waterWaves.fxh RingsHeld; modified 2026-12-05 for the AvP port). The ripples' own part is kept too, for the editor's flat look.
    // In the game's look each ring only as much as has come in as it spreads (THE RINGS' FADE IN, waterWaves.fxh RingGrownIn); in the editor's flat
    // look every ring whole from its birth, so the dip a double-click makes there shows at once, where it was made (since 2026-12-05)
    float wholeInEditor = Editor.x > 0.5f ? 1.0f : 0.0f;
    float rings = 0.0f;

    for (int i = 0; i < RippleCount; i++)
    {
        rings += RingLiftWhole(here, Ripples[i]) * max(RingGrownIn(Ripples[i].z), wholeInEditor);
    }

    float rippled = RingsHeld(rings);

    offset += rippled;

    // A whole number, as stock's. The surface's height first: at stock's (1) nothing changes. Up, no cut on the whole: a crest stands as high as
    // its waves and the held rings add up to. Down (y is down: a positive offset), a trough stops at the surface's floor (since 2026-12-05)
    offset = min(trunc(offset * Height.x), Height.y);

    // Where the corner stands: stock's offset in the game; in the editor's flat look the ripples' alone, as a whole number the same way (no waves)
    float height = Editor.x > 0.5f ? min(trunc(rippled * Height.x), Height.y) : offset;

    // moved sideways by the wind's crests, never in the editor's flat look; its picture (below) rides with the corner on the open sea and stays
    // still under a roof (waterWaves.fxh PicturePlace; modified 2026-12-05 for the AvP port)
    Out.Position = WaterProjected(WaterOnList(Editor.x > 0.5f ? here : here + move, height));

    // Stock's see-through and stock's picture, nudged by the waves (waterWaves.fxh)
    Out.Diffuse  = float4(Colour.rgb, WaterSeeThrough(offset));
    Out.Specular = float4(0.0f, 0.0f, 0.0f, 0.0f);
    Out.Texture  = WaterPicture(Editor.x > 0.5f ? here : PicturePlace(here, move, calm), offset);

    return Out;
}
