// fmvPixel.psh.glsl: shaders/fmvPixel.psh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15
// for the AvP port.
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

uniform sampler2D Tex0;
uniform sampler2D Tex1;
uniform sampler2D Tex2;

in vec2 vTexture0;
in vec2 vTexture1;
in vec2 vTexture2;

out vec4 Color;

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
