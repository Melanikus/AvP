// lightLampGlass.vsh: the vertex shader of the shoulder lamp's light on the glass (lightLampGlass.psh). Written 2026-12-21 for the AvP port.
//
// It is vertex.vsh, the level's own, made in shader model 3: its pixel shader needs model 3 to know which pixel of the screen it draws (VPOS), and a card won't join a
// model 3 pixel shader to a model 2 vertex shader (shader_model.h, "light" files are model 3). The corners go where the level's go, so the pane it draws lies exactly on the
// pane the game drew, and the picture's place and the corners' colour pass through.

struct VS_INPUT
{
    float4 Position   : POSITION;
    float4 Diffuse    : COLOR0;
    float4 Specular   : COLOR1;
    float2 Texture    : TEXCOORD0;
};

struct VS_OUTPUT
{
    float4 Position   : POSITION;
    float4 Diffuse    : COLOR0;
    float2 Texture    : TEXCOORD0;
};

float4x4 WorldViewProj;

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = mul(In.Position, WorldViewProj);
    Out.Diffuse  = In.Diffuse;
    Out.Texture  = In.Texture;

    return Out;
}
