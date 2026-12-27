// fmvVertex.vsh.glsl: Vertex half of the video: places its rectangle with the orthographic projection and hands on the three planes' places.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/fmvVertex.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the film would not be placed on the screen.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/fmvVertex.vsh.glsl for the effect fmv (made in avpx/renderer/shared/render_start.cpp).
//
// The films' vertex shader: the frame's rectangle times the screen's flat projection, and its place on each of the frame's three pictures
// (the brightness, Y, and the two colour planes, U and V) handed on as they are.

// OrthographicProj: the flat (orthographic) projection of the screen, set by the game for each draw.
uniform mat4 OrthographicProj;

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;
// Texture1: where the corner is on the second picture, from the game's buffer.
in vec2 Texture1;
// Texture2: where the corner is on the third picture, from the game's buffer.
in vec2 Texture2;

// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
// vTexture1: where this corner is on the second picture, handed on to the pixel shader.
out vec2 vTexture1;
// vTexture2: where this corner is on the third picture, handed on to the pixel shader.
out vec2 vTexture2;

// main: Vertex half of the video: places its rectangle with the orthographic projection and hands on the three planes' places.
void main()
{
	vTexture0 = Texture0;
	vTexture1 = Texture1;
	vTexture2 = Texture2;
	gl_Position = FromDirect3D(Position * OrthographicProj);
}
