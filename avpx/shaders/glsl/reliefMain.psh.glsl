// reliefMain.psh.glsl: Pixel half of the relief-map draw: marches the eye's line down through the height picture to find the part of the texture this pixel really shows, then lights it as pixel.psh does (the level's baked light in the vertex colour).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/reliefMain.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, a relief map could not show under the level's own baked light, only the lights added per pixel would see any depth.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/reliefMain.psh.glsl for the effect reliefMain (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//

// Tex0: Global variables. reliefMarch.fxh holds the rest.
uniform sampler2D Tex0;

#include "reliefMarch.fxh"

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), from the vertex shader, blended across the triangle.
in vec4 vSpecular;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;
// vViewPosition: the corner's place in the view, blended across the polygon, from the vertex shader.
in vec3 vViewPosition;
// vNormal: which way the polygon faces, in the world's ways, from the vertex shader.
in vec3 vNormal;
// vTangent: the way the texture runs across the polygon, from the vertex shader.
in vec4 vTangent;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Pixel half of the relief-map draw: marches the eye's line down through the height picture to find the part of the texture this pixel really shows, then lights it as pixel.psh does (the level's baked light in the vertex colour).
void main()
{
	ReliefHit hit = ReliefMarch(vTexture0, vViewPosition, vNormal, vTangent);

	Color = AlphaTested(textureGrad(Tex0, hit.place, hit.dx, hit.dy) * vDiffuse + vSpecular);
}
