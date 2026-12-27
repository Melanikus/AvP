// fmvPixel.psh.glsl: Pixel half of the full-motion video: turns the video's Y, U and V planes into one colour.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/fmvPixel.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the films would show their raw planes, not colours.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/fmvPixel.psh.glsl for the effect fmv (made in avpx/renderer/shared/render_start.cpp).
//
// The films' pixel shader: a frame comes as three pictures of one number a pixel (Y, the brightness, on stage 0; U and V, the colour, on
// stages 1 and 2), and this turns the three into one colour, with the same numbers as the HLSL. Each picture's one number is its first
// (.x): an 8-bit picture is one grey (render_gl_textures.cpp, gl_picture.cpp).
//
// The HLSL it comes from is based on a shader by Michael Dominic K., under the MIT X11 license, which goes with it here:

/* based on shader created by Michael Dominic K. obtained from http://www.mdk.org.pl/2007/11/17/gl-colorspace-conversions
 * original license below:
 */

/* YUV -> RGB shader for 4:2:2 I420 format (+ rounded rectangles)
 *
 * MIT X11 license, Copyright (c) 2007 by:
 *
 * Authors:
 *      Michael Dominic K. <mdk@mdk.am>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 *  copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN
 * NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
 * USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

// Tex0: Tex0, Tex1, Tex2: the video's Y plane (brightness), U plane and V plane (the two colour planes), each its own 8-bit picture.
uniform sampler2D Tex0;
// Tex1: the video's U plane (one of its two colour planes), an 8-bit picture.
uniform sampler2D Tex1;
// Tex2: the video's V plane (the other colour plane), an 8-bit picture.
uniform sampler2D Tex2;

// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;
// vTexture1: where this corner is on the second picture, from the vertex shader, blended across the triangle.
in vec2 vTexture1;
// vTexture2: where this corner is on the third picture, from the vertex shader, blended across the triangle.
in vec2 vTexture2;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Pixel half of the full-motion video: turns the video's Y, U and V planes into one colour.
void main()
{
	vec3 pre;

	pre.r = texture(Tex0, vTexture0).x - (16.0  / 256.0);
	pre.g = texture(Tex1, vTexture1).x - (128.0 / 256.0);
	pre.b = texture(Tex2, vTexture2).x - (128.0 / 256.0);

	const vec3 red   = vec3(0.00456621, 0.0, 0.00625893) * 255.0;
	const vec3 green = vec3(0.00456621, -0.00153632, -0.00318811) * 255.0;
	const vec3 blue  = vec3(0.00456621, 0.00791071, 0.0) * 255.0;

	vec4 colour;

	colour.r = dot(red, pre);
	colour.g = dot(green, pre);
	colour.b = dot(blue, pre);
	colour.a = 1.0;

	Color = AlphaTested(colour);
}
