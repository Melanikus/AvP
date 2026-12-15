// debugNormals.psh.glsl: shaders/debugNormals.psh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written
// 2026-12-15 for the AvP port.
//
// The normals view's pixel half. Which way the polygon faces, from how its place changes from this pixel to the next one across and the next one down: the
// two lie in the polygon, so their cross product stands straight out of it. That direction, in the view's space, is the colour: each of its three parts from
// -1 .. 1 to 0 .. 1 (red: facing right, green: facing up or down, blue: facing the viewer or away). Full brightness, no picture and no light.
//
// ONE DIFFERENCE FROM THE HLSL. Direct3D counts a screen's rows downwards and its ddy is the change to the next row down; OpenGL counts them upwards and its
// dFdy is the change to the next row up. So "down" here is minus dFdy, and the colours come out as Direct3D's.

in vec3 vPlace;

out vec4 Color;

void main()
{
	vec3 across = dFdx(vPlace);
	vec3 down = -dFdy(vPlace);
	vec3 facing = cross(down, across);
	float size = length(facing);

	// a polygon seen exactly edge-on (no size across the screen) has no direction: grey
	facing = size > 0.0 ? facing / size : vec3(0.0, 0.0, 0.0);

	Color = AlphaTested(vec4(facing * 0.5 + 0.5, 1.0));
}
