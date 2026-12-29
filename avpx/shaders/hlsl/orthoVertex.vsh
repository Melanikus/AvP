// orthoVertex.vsh: the vertex half of the flat (orthographic) quads the game draws on the screen: it places each corner with the orthographic
// projection and passes the colour and the picture's place on. Without it 2D pictures would not be placed. The pixel halves are orthoPixel.psh and
// shoulderLamp.psh (both made with it in avpx/renderer/shared/render_start.cpp). Nothing here comes from outside the game.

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
    float4 Specular   : COLOR1;
    float2 Texture    : TEXCOORD0;
};

// Global variables
float4x4 OrthographicProj;


// Name: Simple Vertex Shader
// Type: Vertex shader
// Desc: Vertex transformation and texture coord pass-through

// vs_main: Vertex half of the flat screen quads: places each corner with the orthographic projection and passes the colour and picture place on; shared with the shoulder lamp's pass.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // do orthographic projection transform
    Out.Position = mul(In.Position, OrthographicProj);

    Out.Texture = In.Texture;
    Out.Diffuse = In.Diffuse;
    
    Out.Specular = float4(0.0f, 0.0f, 0.0f, 0.0f);

    return Out;
}