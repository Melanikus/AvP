// fmvVertex.vsh: the vertex half of the full-motion-video picture (see fmvPixel.psh): it places the video's rectangle on the screen and hands on
// where each of the three planes is read. Nothing here comes from outside the game; no division, no index.

// What the game gives for each corner of the video's rectangle: its place on the screen, and where on each plane it reads.
struct VS_INPUT
{
    float4 Position   : POSITION;
    float2 Texture1   : TEXCOORD0;
    float2 Texture2   : TEXCOORD1;
    float2 Texture3   : TEXCOORD2;
};

// What goes on to fmvPixel.psh: the place on the screen and the three plane places.
struct VS_OUTPUT
{
    float4 Position   : POSITION;
    float2 Texture1   : TEXCOORD0;
    float2 Texture2   : TEXCOORD1;
    float2 Texture3   : TEXCOORD2;
};

// OrthographicProj: the flat (orthographic) projection of the screen, set by the game for each draw.
float4x4 OrthographicProj;


// Name: FMV Vertex shader
// Type: Vertex shader
// Desc: Vertex transformation and texture coord pass-through

// vs_main: Vertex half of the video: places its rectangle with the orthographic projection and hands on the three planes' places.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // do orthographic projection transform
    Out.Position = mul(In.Position, OrthographicProj);

    Out.Texture1 = In.Texture1;
    Out.Texture2 = In.Texture2;
    Out.Texture3 = In.Texture3;

    return Out;
}