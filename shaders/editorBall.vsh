// editorBall.vsh: THE LEVEL EDITOR'S SKY MAP, its balls and its star globe (3dc/editor_sky_map.h). Written 2026-12-08 for the AvP port.
//
// Each corner comes already turned into the camera's view (3dc/editor_sky_map.cpp, by the game's ViewMatrix with up turned over, as the
// editor's triangles are). This puts it on the screen with the game's projection, and hands the pixel shader the corner's place in the
// view. Spread across the square or the face, that place is the way each pixel looks from the eye, which is the view's 0, 0, 0.

float4x4 Projection;   // the game's projection (d3d.matProjection), set through the effect system as the main shader's WorldViewProj is

struct VS_INPUT
{
    float4 Position : POSITION;
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float3 Look     : TEXCOORD0;   // the corner's place in the camera's view: the way the eye looks at it
};

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = mul(In.Position, Projection);
    Out.Look     = In.Position.xyz;

    return Out;
}
