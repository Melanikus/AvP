// rhw.vsh: the vertex half of the game's already-transformed (screen-space, rhw) draws: it applies the projection and passes the colour and the
// picture's place on. Without it those draws would not be placed. The pixel half is rhw.psh (made as d3d.rhwEffect in avpx/renderer/shared/render_start.cpp).
// Nothing here comes from outside the game.

// Vertex shader input structure
struct VS_INPUT
{
    float4 Position   : POSITION;
    float4 Diffuse    : COLOR0;
    float2 Texture    : TEXCOORD0;
};

// Vertex shader output structure
struct VS_OUTPUT
{
    float4 Position   : POSITION;
    float4 Diffuse    : COLOR0;
    float2 Texture    : TEXCOORD0;
};


// Global variables
// Melanikus 18/11/11 NVidia 3D Vision Fix
// 
float4x4 Projection;

// Name: RHW Pretransformed Vertex Shader
// Type: Vertex shader
// Desc: Does nothing

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = mul(In.Position, Projection);
    Out.Texture  = In.Texture;
    Out.Diffuse  = In.Diffuse;

    return Out;
}