// starGlobe.vsh: THE STARS AND THE GAS CLOUDS ROUND A STAR SYSTEM, on a globe seen from inside (avpx/renderer/shared/star_globe.h), the vertex half
// (the pixel half is starGlobe.psh). Without it the globe would not be placed on the screen.
//
// Each corner comes already turned into the eye's view (avpx/renderer/direct3d9/star_globe.cpp, by the game's view with up turned over, as the game's own
// polygons are). This puts it on the screen with the game's projection, and hands the pixel shader the corner's place in the view. Spread
// across the face, that place is the way each pixel looks from the eye, which is the view's 0, 0, 0 (starGlobe.psh turns it into the world).
// Written 2026-12-08 for the AvP port.

float4x4 Projection;   // the game's projection (d3d.matProjection), set through the effect system as the main shader's WorldViewProj is

// What the game gives for each corner this vertex shader draws.
struct VS_INPUT
{
    float4 Position : POSITION;
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float3 Look     : TEXCOORD0;   // the corner's place in the eye's view: the way the eye looks at it
};

// vs_main: Vertex half of the star globe: puts each corner on the screen with the game's projection and hands on its place in the eye's view, which is the way each pixel looks.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = mul(In.Position, Projection);
    Out.Look     = In.Position.xyz;

    return Out;
}
