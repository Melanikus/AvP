// shadowBlur.vsh.glsl: the corners of a rectangle over the screen, left where they are, for the OpenGL 3.3 core renderer. Written 2026-12-15
// for the AvP port. It is shaders/shadowBlur.vsh (HLSL) line for line. The light passes draw with it: the corners come already in the
// screen's -1 to 1, and the pixel shaders work from where each pixel is, not from these.

in vec4 Position;
in vec2 Texture0;

out vec2 vTexture0;

void main()
{
	gl_Position = FromDirect3D(vec4(Position.xy, 0.0, 1.0));
	vTexture0 = Texture0;
}
