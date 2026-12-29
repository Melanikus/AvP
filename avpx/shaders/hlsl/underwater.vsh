// underwater.vsh: UNDER THE WATER: the corners of the one picture laid over the whole screen (the vertex half; underwater.psh does the look, and underwaterEase.psh
// shares this vertex shader). Without it the under-water picture would not be placed. See avpx/game/weather-water/underwater_view.cpp for when it is drawn and what each number means.
//
// The game gives each corner as it stands on the screen already (x and y from -1 to 1) and its place on the frame's copy (0 to 1 across and
// down, the top left 0, 0). The corners are moved half a pixel up and left: Direct3D 9 puts a pixel's middle on a whole number, and a
// picture's middle between them, and without the half pixel the copy would be read a little off and look blurred.
// Written 2026-12-05 for the AvP port.

float4 HalfPixel : register(c0);   // x: less one screen width's pixel; y: one screen height's pixel; both as a share of the -1 to 1 screen

// What the game gives for each corner this vertex shader draws.
struct VS_INPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;      // not used: the game's corner layout for screen pictures has it
    float2 Texture  : TEXCOORD0;
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float2 Screen   : TEXCOORD0;
};

// vs_main: Vertex half of the under-water look (shared with underwaterEase.psh): places the one picture laid over the whole screen, moved half a pixel so the frame's copy is read exactly.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    Out.Position = float4(In.Position.x + HalfPixel.x, In.Position.y + HalfPixel.y, In.Position.z, 1.0f);
    Out.Screen = In.Texture;

    return Out;
}
