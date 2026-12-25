// surfaceStatic.vsh.glsl: The surface pictures' vertex pass for polygons in the fixed buffer on the card: the game's own world-to-view sum and cut to whole numbers, so they land on exactly the pixels the game drew.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/surfaceStatic.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the fixed buffer's walls would be missing from the surface pictures.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/surfaceStatic.vsh.glsl for the effects surfaceStatic, surfaceStaticRelief (made in avpx/renderer/shared/render_start.cpp).
//

in vec4 Position;   // three numbers in the buffer: w is 1
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;
// Normal: which way this point faces, in the world (from the vertex shader).
in vec4 Normal;
// Tangent: x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs, 0 if there's no tangent (from the vertex shader).
in vec4 Tangent;

// vViewPosition: the corner's place in the view, blended across the polygon, handed on to the pixel shader.
out vec3 vViewPosition;
// vNormal: which way this point faces, in the world (handed on to the pixel shader).
out vec3 vNormal;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
// vKeep: x: 1 if this polygon goes in the pictures; y and z: the alphas the game's own alpha test goes by, handed on to the pixel shader.
out vec3 vKeep;
// vTangent: x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs, 0 if there's no tangent (handed on to the pixel shader).
out vec4 vTangent;

uniform vec4 WorldToView[3];      // register(c0): the game's ViewMatrix, a line for each of x, y and z
uniform vec4 ProjectionDown[4];   // register(c3): the game's projection, read down its columns

// main: The surface pictures' vertex pass for polygons in the fixed buffer on the card: the game's own world-to-view sum and cut to whole numbers, so they land on exactly the pixels the game drew.
void main()
{
	vec4 world = vec4(Position.xyz, 1.0);
	vec3 view  = vec3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
	view = trunc(view);

	vec4 onList = vec4(view.x, -view.y, view.z, 1.0);

	gl_Position   = FromDirect3D(vec4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3])));
	vViewPosition = onList.xyz;
	vNormal       = Normal.xyz;
	vTexture0     = Texture0;
	vKeep         = vec3(1.0, 1.0, 0.0);
	vTangent      = Tangent;
}
