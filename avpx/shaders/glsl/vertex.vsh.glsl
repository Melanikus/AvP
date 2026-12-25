// vertex.vsh.glsl: The game's main vertex shader: applies the view and projection to each corner and passes the texture place, light colour and shine on; draws the level, the aliens and the weapon, and is the vertex half of pixel.psh.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/vertex.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the game would draw no polygons by the card's shaders.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/vertex.vsh.glsl for the effects main, tint (made in avpx/renderer/shared/render_start.cpp).
//
// The game's own vertex shader for the level, its objects and the weapon: a corner's place times the game's matrix, and its colour (the
// game's Gouraud lighting, worked out per corner), its glint (the specular colour) and its place on its picture handed on as they are.

// WorldViewProj: Global variables.
uniform mat4 WorldViewProj;

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Diffuse: the corner's colour, red first, 0 to 1, from the game's buffer.
in vec4 Diffuse;
// Specular: the corner's glint colour, red first, 0 to 1, from the game's buffer.
in vec4 Specular;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// main: The game's main vertex shader: applies the view and projection to each corner and passes the texture place, light colour and shine on; draws the level, the aliens and the weapon, and is the vertex half of pixel.psh.
void main()
{
	vTexture0 = Texture0;
	vDiffuse = Diffuse;
	vSpecular = Specular;
	gl_Position = FromDirect3D(Position * WorldViewProj);
}
