// particle.vsh: the vertex half of the game's particles: it places each corner with the projection and passes the colour and the picture's place on.
// Without it particles would not be placed. The pixel half is particle.psh (made as d3d.particleEffect in avpx/renderer/shared/render_start.cpp).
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
float4x4 Projection;


// Name: Particle Vertex Shader
// Type: Vertex shader
// Desc: Does projection vertex transform for particles
// and passthrough for Texture, Diffuse

// vs_main: Vertex half of the particles: places each corner with the projection and passes the colour and picture place on.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = mul(In.Position, Projection);

    Out.Texture  = In.Texture;
    Out.Diffuse  = In.Diffuse;

    return Out;
}