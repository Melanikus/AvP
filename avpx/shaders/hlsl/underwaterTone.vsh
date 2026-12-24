// UNDER THE WATER, WITH THE WATER'S COLOUR FROM THE PLACE: the corners of the pictures laid over the screen. Written 2026-12-05 for the AvP port.
// The same as underwater.vsh, line for line, in its own file because this pair is built for shader model 3 (win32/shader_model.h) and a card
// won't join a model 3 pixel shader to a model 2 vertex shader. See underwater_view.cpp; underwaterTone.psh does the look.
// underwaterTone.vsh: UNDER THE WATER, WITH THE WATER'S COLOUR FROM THE PLACE: the corners of the pictures laid over the screen (the vertex half of
// underwaterTone.psh). The same as underwater.vsh, line for line, in its own file because this pair is built for shader model 3 (avpx/renderer/direct3d9/shader_model.h) and a card
// won't join a model 3 pixel shader to a model 2 vertex shader. Without it the model 3 look could not be placed. See avpx/game/weather-water/underwater_view.cpp.
//
// The game gives each corner as it stands on the screen already (x and y from -1 to 1) and its place on the frame's copy (0 to 1 across and
// down, the top left 0, 0). The corners are moved half a pixel up and left: Direct3D 9 puts a pixel's middle on a whole number, and a
// picture's middle between them, and without the half pixel the copy would be read a little off and look blurred.

float4 HalfPixel : register(c0);   // x: less one screen width's pixel; y: one screen height's pixel; both as a share of the -1 to 1 screen

struct VS_INPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;      // not used: the game's corner layout for screen pictures has it
    float2 Texture  : TEXCOORD0;
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float2 Screen   : TEXCOORD0;
};

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = float4(In.Position.x + HalfPixel.x, In.Position.y + HalfPixel.y, In.Position.z, 1.0f);
    Out.Screen = In.Texture;

    return Out;
}
