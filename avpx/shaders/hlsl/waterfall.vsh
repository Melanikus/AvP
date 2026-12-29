// waterfall.vsh: AvPx's waterfall sheets on the card: the vertex shader that lays each sheet's grid out. Without it waterfalls would not be drawn on the card.
// See AvPxFall_DrawOnCard in avpx/renderer/shared/d3d_render.cpp. The pixel half is pixel.psh.
//
// One small grid of 16 x 16 corners is the only shape, made once. Each sheet is one draw of it: this puts each corner where the sheet's own grid
// of cols x rows squares puts it (avpx_water_card.h: SheetGridFor; the tests' SheetCorner), and gives it the sheet's picture, run down by its scroll
// (SheetPicture). A sheet with fewer squares than the grid uses only its first cols x rows of them: every corner past its last column or row
// lands on that last one, so the squares past it fold flat and draw nothing.

// What the game gives for each corner this vertex shader draws.
struct VS_INPUT
{
    float2 Grid : POSITION;     // the corner's place in the grid: 0 to 15 along the lip (c) and 0 to 15 down (r)
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;
    float4 Specular : COLOR1;
    float2 Texture  : TEXCOORD0;
};

// These go straight into these registers: see AvPxFall_DrawOnCard
float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Place             : register(c7);    // x: the lip's start, along it; y: the sheet's top; z: where the sheet stands across the lip;
                                            // w: 0 when the lip runs along x, 1 when it runs along z
float4 Size              : register(c8);    // x: the lip's length; y: the sheet's height; z, w: its squares along and down (cols, rows)
float4 Picture           : register(c9);    // x, y: the picture's u and v at the sheet's first corner (its lip's start, its top);
                                            // z, w: how much u and v grow for each unit along and down
float4 Colour            : register(c10);   // red, green, blue (0 to 1) and the sheet's see-through, its alpha (0 to 1)

// vs_main: Lays out AvPx's waterfall sheets on the card: one 16 by 16 grid made once, placed per sheet by its own grid of squares and given the sheet's picture run down by its scroll.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // The corner, from the sheet's first corner: along the lip and down. Past the sheet's own last column or row it stays on that last one
    float2 cell = min(In.Grid, Size.zw);
    float2 from = Size.xy * cell / Size.zw;

    float along = Place.x + from.x;
    float4 world = Place.w < 0.5f ? float4(along, Place.y + from.y, Place.z, 1.0f) : float4(Place.z, Place.y + from.y, along, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Diffuse  = Colour;
    Out.Specular = float4(0.0f, 0.0f, 0.0f, 0.0f);
    Out.Texture  = float2(Picture.x + from.x * Picture.z, Picture.y + from.y * Picture.w);

    return Out;
}
