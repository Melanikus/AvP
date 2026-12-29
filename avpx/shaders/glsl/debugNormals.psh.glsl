// debugNormals.psh.glsl: Pixel half of the developer's normals view: colours each pixel by the way its polygon faces, at full brightness.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/debugNormals.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the developer's normals view could not colour a polygon by its facing.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/debugNormals.psh.glsl for the effect debugNormals (made in avpx/renderer/shared/render_start.cpp).
//
// The normals view's pixel half. Which way the polygon faces, from how its place changes from this pixel to the next one across and the next one down: the
// two lie in the polygon, so their cross product stands straight out of it. That direction, in the view's space, is the colour: each of its three parts from
// -1 .. 1 to 0 .. 1 (red: facing right, green: facing up or down, blue: facing the viewer or away). Full brightness, no picture and no light.
//
// ONE DIFFERENCE FROM THE HLSL. Direct3D counts a screen's rows downwards and its ddy is the change to the next row down; OpenGL counts them upwards and its
// dFdy is the change to the next row up. So "down" here is minus dFdy, and the colours come out as Direct3D's.

// vPlace: the corner's place in the view, blended across the polygon, from the vertex shader.
in vec3 vPlace;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: takes the pixel's place in the view's space; gives the colour of the way its polygon faces, alpha 1.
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
