// editorBall.vsh: THE LEVEL EDITOR'S SKY MAP, its balls and its star globe (3dc/editor_sky_map.h). Written 2026-12-08 for the AvP port.
// editorBall.vsh: THE LEVEL EDITOR'S SKY MAP, its balls and its star globe (avpx/renderer/shared/editor_sky_map.h).
//
// Each corner comes already turned into the camera's view (avpx/renderer/direct3d9/editor_sky_map.cpp, by the game's ViewMatrix with up turned over, as the
// editor's triangles are). This puts it on the screen with the game's projection, and hands the pixel shader the corner's place in the
// view. Spread across the square or the face, that place is the way each pixel looks from the eye, which is the view's 0, 0, 0.
// Nothing here comes from outside the game: no division, no index.

// Projection: the game's projection (d3d.matProjection), set through the effect system as the main shader's WorldViewProj is.
float4x4 Projection;

// What the editor gives for each corner: its place in the camera's view.
struct VS_INPUT
{
    float4 Position : POSITION;
};

// What goes on to editorBall.psh (and the other editor ball shaders): the corner's place on the screen, and its place in the view.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float3 Look     : TEXCOORD0;   // the corner's place in the camera's view: the way the eye looks at it
};

// vs_main: takes one corner (in the camera's view); gives its place on the screen and, as Look, its place in the view.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = mul(In.Position, Projection);
    Out.Look     = In.Position.xyz;

    return Out;
}
