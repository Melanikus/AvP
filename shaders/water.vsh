// AvPx's water on the card (Frost, 2026-11-29, a PROOF; the owner: "Same look, modern engine"). See AvPxWater_DrawOnCard in d3d_render.cpp.
//
// One small grid of 128 x 128 corners is the only shape. The game draws each water surface as tiles of it, and this puts each corner where
// stock water puts it: its place in the tile, stock's two waves and every ripple that can reach the tile, as stock's EffectOfRipples
// (particle.cpp) works them out, then stock's see-through and stock's picture, nudged by the waves, as D3D_DrawWaterPatch (d3d_render.cpp)
// gives them. The game's circle has 4096 steps (GetSin), so every angle here is in those steps.

struct VS_INPUT
{
    float2 Grid : POSITION;     // the corner's place in its tile: 0 to 127 across (x) and deep (z)
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;
    float4 Specular : COLOR1;
    float2 Texture  : TEXCOORD0;
};

// These go straight into these registers: see AvPxWater_DrawOnCard
float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Tile              : register(c7);    // x, z of the tile's first corner in the world; the squares' size; the surface's y
float4 Reach             : register(c8);    // x, z: how far the surface goes past the tile's first corner (its last corner);
                                            // z, w: stock's two waves' places, (x + z + phase) and (x - 2z + phase / 2), at the first corner
float4 Picture           : register(c9);    // x, z: where the tile's first corner lies on the picture, in world units; z, w: stock's UScale, VScale
float4 Colour            : register(c10);   // red, green, blue for the vision mode (0 to 1); w: 16 x the surface's y, inside one turn (4096)
float4 Editor            : register(c11);   // x: 1 in the level editor's flat look (R_SetEditorWater), else 0. Modified 2026-12-01 by Melanikus (Vasquez):
                                            // the owner's "not deformable, just animated smoothly": the corner's height is the ripples' alone (the editor's
                                            // own dip and a waterfall's foot), while its picture and see-through stay stock's, waves and all, so they move
float4 Ripples[200]      : register(c12);   // x, z from the tile's first corner; the ripple's radius; its amplitude
int    RippleCount       : register(i0);

static const float kStep = 6.28318530718f / 4096.0f;   // one of the game's 4096 steps of a circle, in radians

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // The corner, from the tile's first corner. The last squares of a surface stop at its edge (they fold flat there)
    float2 here = min(In.Grid * Tile.z, Reach.xy);

    // Stock's two waves, 32 and 16 high
    float offset = 32.0f * sin((Reach.z + here.x + here.y) * kStep) + 16.0f * sin((Reach.w + here.x - 2.0f * here.y) * kStep);

    // Every ripple that can reach the tile: one turn of a wave from its middle to its edge, as high as its amplitude. Its distance is the
    // game's quick one, the longer side and half the shorter. The ripples' own part is kept too, for the editor's flat look
    float rippled = 0.0f;

    for (int i = 0; i < RippleCount; i++)
    {
        float2 away = abs(here - Ripples[i].xy);
        float distance = max(away.x, away.y) + 0.5f * min(away.x, away.y);
        float inside = distance < Ripples[i].z ? 1.0f : 0.0f;

        float lift = inside * Ripples[i].w * sin(distance / Ripples[i].z * 4090.0f * kStep);
        offset += lift;
        rippled += lift;
    }

    // As stock: a whole number, never more than 256 either way
    offset = clamp(trunc(offset), -256.0f, 256.0f);

    // Where the corner stands: stock's offset in the game; in the editor's flat look the ripples' alone, as a whole number the same way (no waves)
    float height = Editor.x > 0.5f ? clamp(trunc(rippled), -256.0f, 256.0f) : offset;

    float4 world = float4(Tile.x + here.x, Tile.w + height, Tile.y + here.y, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));

    // Stock's see-through: 128 less a quarter of how far the corner moved, of 255
    Out.Diffuse  = float4(Colour.rgb, (128.0f - trunc(offset / 4.0f)) / 255.0f);
    Out.Specular = float4(0.0f, 0.0f, 0.0f, 0.0f);

    // Stock's picture: a quarter of the distance, nudged 128 by a wave of the corner's own height, times the scale, and a 256th
    float lifted = Colour.w + 16.0f * offset;
    Out.Texture = float2(((Picture.x + here.x) / 4.0f + 128.0f * sin(lifted * kStep)) * Picture.z + 1.0f / 256.0f,
                         ((Picture.y + here.y) / 4.0f + 128.0f * sin((lifted + 200.0f) * kStep)) * Picture.w + 1.0f / 256.0f);

    return Out;
}
