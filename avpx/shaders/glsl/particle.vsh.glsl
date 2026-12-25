// particle.vsh.glsl: Vertex half of the particles: places each corner with the projection and passes the colour and picture place on.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/particle.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, particles would not be placed.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/particle.vsh.glsl for the effect particle (made in avpx/renderer/shared/render_start.cpp).
//
// The particles' vertex shader (d3d_render.cpp draws the game's particles with it): the game works out each corner's place relative to the eye itself, so
// only the projection is applied here; the colour and the place on the picture are handed on as they are.

// Projection: Global variables.
uniform mat4 Projection;

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Diffuse: the corner's colour, red first, 0 to 1, from the game's buffer.
in vec4 Diffuse;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// main: Vertex half of the particles: places each corner with the projection and passes the colour and picture place on.
void main()
{
	vTexture0 = Texture0;
	vDiffuse = Diffuse;
	gl_Position = FromDirect3D(Position * Projection);
}
