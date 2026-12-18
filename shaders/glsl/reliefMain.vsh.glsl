// reliefMain.vsh.glsl: vertex.vsh for Relief map only, with what the march needs passed along too, for the OpenGL 3.3 core renderer. Written
// 2026-12-15 for the AvP port. It is shaders/reliefMain.vsh (HLSL) line for line, and that file says what it does (DrawSolidsWithHeights in
// d3d_render.cpp draws it). The normals and tangents come from the second and third streams (the lists kept beside the game's own corners).
//
// WHAT DIFFERS FROM THE HLSL: its matrix is set by registers (c0 to c3), so it is a row of four here, and mul(In.Position, WorldViewProj) is
// a dot with each (THE RULES FOR A GLSL FILE, in render_gl.cpp). It hands on vViewPosition, vNormal and vTangent besides the usual three,
// which only reliefMain.psh.glsl reads: this pair is always drawn together.

in vec4 Position;
in vec4 Diffuse;
in vec4 Specular;
in vec2 Texture0;
in vec4 Normal;    // x y z: which way this point faces, in the world. w: 0 if nobody wrote this polygon down
in vec4 Tangent;   // x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;
out vec3 vViewPosition;
out vec3 vNormal;
out vec4 vTangent;

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection, read down its columns

void main()
{
	gl_Position   = FromDirect3D(vec4(dot(Position, WorldViewProj[0]), dot(Position, WorldViewProj[1]), dot(Position, WorldViewProj[2]), dot(Position, WorldViewProj[3])));
	vDiffuse      = Diffuse;
	vSpecular     = Specular;
	vTexture0     = Texture0;
	vViewPosition = Position.xyz;
	vNormal       = Normal.xyz;

	// A polygon nobody wrote a normal for gets a tangent of zero: its entry in that list can be left over from another frame, and the march
	// takes a zero tangent to mean this polygon stays where it is
	vTangent      = (Normal.w < 0.5) ? vec4(0.0, 0.0, 0.0, 0.0) : Tangent;
}
