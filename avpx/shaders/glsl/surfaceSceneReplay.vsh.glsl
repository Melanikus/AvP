// surfaceSceneReplay.vsh.glsl: the polygons of the game's own list that are also in the level's fixed buffer, and nothing else, for comparing
// the two, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port. It is shaders/surfaceSceneReplay.vsh (HLSL) line for line,
// and that file says what it does (surface_pictures.cpp draws it).
//
// WHAT DIFFERS FROM THE HLSL: its matrix is set by registers (c0 to c3), so it is a row of four here, and mul(In.Position, WorldViewProj) is
// a dot with each (THE RULES FOR A GLSL FILE, in render_gl.cpp). A corner left out goes behind the near edge, so OpenGL clips it, as Direct3D does.

in vec4 Position;
in vec4 Diffuse;
in vec4 Specular;
in vec2 Texture0;
in vec4 Normal;   // w: 2 if this polygon is in the fixed buffer. See surface_normals.cpp

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;
out vec3 vViewPosition;

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection, read down its columns

void main()
{
	vec4 placed = vec4(dot(Position, WorldViewProj[0]), dot(Position, WorldViewProj[1]), dot(Position, WorldViewProj[2]), dot(Position, WorldViewProj[3]));

	gl_Position   = FromDirect3D((Normal.w > 1.5) ? placed : vec4(0.0, 0.0, -1.0, 1.0));
	vDiffuse      = Diffuse;
	vSpecular     = Specular;
	vTexture0     = Texture0;
	vViewPosition = Position.xyz;
}
