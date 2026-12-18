// reliefMain.psh.glsl: pixel.psh for Relief map only, the same sum with the texture read at the place the march found, for the OpenGL 3.3 core
// renderer. Written 2026-12-15 for the AvP port. It is shaders/reliefMain.psh (HLSL) line for line, and that file says what it does. With the
// game's alpha test, as every draw of the level's walls has it. reliefMarch.fxh.glsl holds the walk.

uniform sampler2D Tex0;

#include "reliefMarch.fxh"

in vec4 vDiffuse;
in vec4 vSpecular;
in vec2 vTexture0;
in vec3 vViewPosition;
in vec3 vNormal;
in vec4 vTangent;

out vec4 Color;

void main()
{
	ReliefHit hit = ReliefMarch(vTexture0, vViewPosition, vNormal, vTangent);

	Color = AlphaTested(textureGrad(Tex0, hit.place, hit.dx, hit.dy) * vDiffuse + vSpecular);
}
