// surfaceScene.psh.glsl: a polygon of the level's fixed buffer, drawn into the scene, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the
// AvP port. It is shaders/surfaceScene.psh (HLSL) line for line: the same sum as pixel.psh.glsl, the texture times the light, and the highlight
// added on top. With the game's alpha test, as every draw of the level's walls has it.

uniform sampler2D Tex0;

in vec4 vDiffuse;
in vec4 vSpecular;
in vec2 vTexture0;

out vec4 Color;

void main()
{
	Color = AlphaTested(texture(Tex0, vTexture0) * vDiffuse + vSpecular);
}
