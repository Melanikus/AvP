// reliefMain.vsh.glsl: Vertex half of the relief-map draw: places a polygon exactly where vertex.vsh would and passes on the normal and tangent the march needs (a zero tangent where nobody wrote the polygon down).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/reliefMain.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the relief march would not know which way a polygon's texture runs.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/reliefMain.vsh.glsl for the effect reliefMain (made in avpx/renderer/shared/render_start.cpp).
//
// WHAT DIFFERS FROM THE HLSL: its matrix is set by registers (c0 to c3), so it is a row of four here, and mul(In.Position, WorldViewProj) is
// a dot with each (THE RULES FOR A GLSL FILE, in render_gl.cpp). It hands on vViewPosition, vNormal and vTangent besides the usual three,
// which only reliefMain.psh.glsl reads: this pair is always drawn together.

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Diffuse: the corner's colour, red first, 0 to 1, from the game's buffer.
in vec4 Diffuse;
// Specular: the corner's glint colour, red first, 0 to 1, from the game's buffer.
in vec4 Specular;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;
in vec4 Normal;    // x y z: which way this point faces, in the world. w: 0 if nobody wrote this polygon down
in vec4 Tangent;   // x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
// vViewPosition: the corner's place in the view, blended across the polygon, handed on to the pixel shader.
out vec3 vViewPosition;
// vNormal: x y z: which way this point faces, in the world. w: 0 if nobody wrote this polygon down (handed on to the pixel shader).
out vec3 vNormal;
// vTangent: x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs (handed on to the pixel shader).
out vec4 vTangent;

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection, read down its columns

// main: Vertex half of the relief-map draw: places a polygon exactly where vertex.vsh would and passes on the normal and tangent the march needs (a zero tangent where nobody wrote the polygon down).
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
