// debugNormals.vsh.glsl: Vertex half of the normals view: the same place on the screen as vertex.vsh, and the corner handed on so the pixel half can find which way the polygon faces.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/debugNormals.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the normals view would not be placed.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/debugNormals.vsh.glsl for the effect debugNormals (made in avpx/renderer/shared/render_start.cpp).
//
// The normals view's vertex half (the HLSL file says what the view is for): the same place on the screen as vertex.vsh gives, and the corner as the
// game gave it (in the view's space: the game has turned it already) handed on to debugNormals.psh.glsl as vPlace, which works out from how it changes
// across the polygon which way the polygon faces. vPlace has three numbers, which the loader's usual hand-on names (vTexture0 and the rest) have only
// two for, so it has a name of its own; the two files are made to be put together, and OpenGL ties them by the name.

// WorldViewProj: The matrix that takes a corner in the view's space to the screen: set by the game, the same as vertex.vsh's.
uniform mat4 WorldViewProj;

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;

// vPlace: the corner in the view's space, blended across the polygon (handed on to the pixel shader).
out vec3 vPlace;

// main: takes one corner; gives its place on the screen and its place in the view's space.
void main()
{
	vPlace = Position.xyz;
	gl_Position = FromDirect3D(Position * WorldViewProj);
}
