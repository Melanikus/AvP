// decal.vsh: the vertex half of a decal (see decal.psh): a flat picture laid on a surface. It moves the corner to the screen and nudges it
// toward the camera so the decal does not fight with the wall it lies on. Nothing here comes from outside the game; no division, no index.

// What the game gives for each corner: its place, its colour and where on the picture it is.
struct VS_INPUT
{
    float4 Position   : POSITION;
    float4 Diffuse    : COLOR0;
    float2 Texture    : TEXCOORD0;
};

// What goes on to decal.psh: the same three, the place now on the screen.
struct VS_OUTPUT
{
    float4 Position   : POSITION;
    float4 Diffuse    : COLOR0;
    float2 Texture    : TEXCOORD0;
};

// The matrix that takes a corner to the screen: set by the game for each draw.
float4x4 WorldViewProj;


// Name: Decal Vertex Shader
// Type: Vertex shader
// Desc: Transform vertices and move them slightly towards the camera to help lessen z-fighting

// vs_main: Vertex half of a decal: projects the corners and pulls them slightly toward the camera so a decal does not fight with the wall it lies on.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // do view and projection transform
    Out.Position = mul(In.Position, WorldViewProj);
    
    // move towards camera slightly to try help lessen z-fighting
    Out.Position.z -= 0.5f;

    Out.Texture = In.Texture;
    Out.Diffuse = In.Diffuse;

    return Out;
}