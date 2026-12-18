// rhw.psh.glsl: shaders/rhw.psh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15 for the
// AvP port.
//
// The pixel shader for corners already on the screen: the corners' colour alone. The HLSL names a picture (Tex0) and never reads it, so
// Direct3D's compiler drops it; it is not named here either, so the constants are numbered the same.

in vec4 vDiffuse;

out vec4 Color;

void main()
{
	Color = AlphaTested(vDiffuse);
}
