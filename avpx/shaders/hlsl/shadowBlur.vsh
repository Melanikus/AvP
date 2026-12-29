// shadowBlur.vsh: the vertex shader for one rectangle over the whole screen, which every full-screen pass of the game uses (the lights, the sun, the black hole, the sky's bodies, the aurora, the fog, the snow card's steps, the echo, the shadows' softening):
// the corners are already at the screen's edges, so it moves nothing. Without it none of those passes could be drawn. Nothing here comes from outside the game.

// Vertex shader input structure
struct VS_INPUT
{
    float4 Position   : POSITION;
    float4 Diffuse    : COLOR0;
    float4 Specular   : COLOR1;
    float2 Texture    : TEXCOORD0;
};

// Vertex shader output structure
struct VS_OUTPUT
{
    float4 Position   : POSITION;
    float2 Texture    : TEXCOORD0;
};


// Name: Shadow softening vertex shader
// Type: Vertex shader
// Desc: For one rectangle over the whole screen. Its corners are already at the edges of the screen, so nothing moves them.

// vs_main: Vertex shader for one rectangle over the whole screen (corners already at the screen's edges); used by every full-screen pass: the lights, the sun, the black hole, the sky's bodies, the aurora, the fog, the snow card's steps, the echo, the shadows' softening.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = float4(In.Position.xy, 0.0f, 1.0f);
    Out.Texture  = In.Texture;

    return Out;
}
