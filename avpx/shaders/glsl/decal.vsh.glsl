// decal.vsh.glsl: Vertex half of a decal: projects the corners and pulls them slightly toward the camera so a decal does not fight with the wall it lies on.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/decal.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, decals would not be placed.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/decal.vsh.glsl for the effect decal (made in avpx/renderer/shared/render_start.cpp).
//
// The decals' vertex shader (the marks the game puts on its walls): a corner's place times the game's matrix, then moved a little towards the
// eye, so the mark is drawn over the wall it lies on and not mixed into it; its colour and its place on its picture handed on as they are.
// The move is made on Direct3D's depth, before FromDirect3D changes it to OpenGL's, as the HLSL makes it.

// WorldViewProj: The matrix that takes a corner to the screen: set by the game for each draw.
uniform mat4 WorldViewProj;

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

// main: Vertex half of a decal: projects the corners and pulls them slightly toward the camera so a decal does not fight with the wall it lies on.
void main()
{
	vec4 place = Position * WorldViewProj;
	place.z -= 0.5;

	vTexture0 = Texture0;
	vDiffuse = Diffuse;
	gl_Position = FromDirect3D(place);
}
