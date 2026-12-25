// vertex.vsh: the game's main vertex shader: it applies the view and projection to each corner and passes the texture's place, the light's colour and the
// shine on. It places the level, the aliens and the weapon, and is the vertex half of the main pixel shader pixel.psh (and of the editor's tint.psh). Without it
// the game would draw no polygons by the card's shaders. lightGun.vsh and lightLampGlass.vsh are this shader again, under names the game compiles as
// shader model 3. Nothing here comes from outside the game.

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
    float4 Diffuse    : COLOR0;
    float4 Specular   : COLOR1;
    float2 Texture    : TEXCOORD0;
};

// Global variables
float4x4 WorldViewProj;


// Name: Main Vertex Shader
// Type: Vertex shader
// Desc: Does view and projection vertex transform for most geometry in the game, 
// and passthrough for Texture, Diffuse and Specular colours 

// vs_main: The game's main vertex shader: applies the view and projection to each corner and passes the texture place, light colour and shine on; draws the level, the aliens and the weapon, and is the vertex half of pixel.psh.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = mul(In.Position, WorldViewProj);

    Out.Texture  = In.Texture;
    Out.Diffuse  = In.Diffuse;
    Out.Specular = In.Specular;

    return Out;
}