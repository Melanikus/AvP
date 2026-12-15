// surfaceStatic.vsh.glsl: the corners of the level's fixed buffer for the surface pictures, for the OpenGL 3.3 core renderer. Written
// 2026-12-15 for the AvP port. It is shaders/surfaceStatic.vsh (HLSL) line for line, and that file says what it does and why each corner
// is cut to whole millimetres. It hands on what surface.psh.glsl reads, and the tangent besides.

in vec4 Position;   // three numbers in the buffer: w is 1
in vec2 Texture0;
in vec4 Normal;
in vec4 Tangent;

out vec3 vViewPosition;
out vec3 vNormal;
out vec2 vTexture0;
out vec3 vKeep;
out vec4 vTangent;

uniform vec4 WorldToView[3];      // register(c0): the game's ViewMatrix, a line for each of x, y and z
uniform vec4 ProjectionDown[4];   // register(c3): the game's projection, read down its columns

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
