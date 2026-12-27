// lightOneEcho.psh.glsl: The Alien's echo mode: a black world seen as pale-blue outlines and faint texture where a sound's wave has reached, with layers of the walls' texture throbbing off with her heartbeat.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightOneEcho.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the Alien's echo mode would have no picture: the world is black in that mode.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightOneEcho.psh.glsl for the effect lightOneEcho (made in avpx/renderer/shared/render_start.cpp).
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for where a pixel is (ScreenPlace) and how a picture is read (Picture). Besides that:
// - Pictures by register: the HLSL's WavePicture (s4) is Tex4; Depth, Normals and Colours (s0, s1, s2) are Tex0, Tex1, Tex2, which the shared file declares.
// - Names. "distance" and "sample" are GLSL's own words (a function, and a word kept for later), so the HLSL's distance is howFar here and its sample is tap.
// - The loop is a plain for, and the two constant arrays are GLSL's constant arrays, the same numbers.
// - Direct3D draws this with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, as lightOne.psh's does.
//
// The game's numbers for this file's uniforms, as the loader numbers them (the names in order, with the shared file's, samplers among them):
// 0 Echo, 1 LampAim, 2 LampCone, 3 LampFall, 4 Screen, 5 Sound, 6 Tex0, 7 Tex1, 8 Tex2, 9 Tex4, 10 ViewOnPicture. Direct3D sets them by register:
// Screen c0, Echo c6, Sound c7, ViewOnPicture c200.

#include "lightShapes.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex4;   // WavePicture, register(s4): from lightOneEchoWaves.psh. Red, how strong the waves are on the surface at each pixel, 0 to 1 (0 where there's no surface); green, their notes there (0 where no wave is)

uniform vec4 Echo;    // register(c6): x how many pixels a layer pulsing off a wall goes out in one heartbeat, in this room; y not used; z the wave pass's; w how far through her heartbeat it is, 0 to 1
uniform vec4 Sound;   // register(c7): x the speed of sound, as how many heartbeats each mm from her eyes holds a wall's throb back (-renderechosoundspeed); 0: every wall throbs at once

// The pale blue everything shows in
const vec3 kTint = vec3(0.55, 0.78, 1.0);

// How much of each: a surface's own texture (faint), its edges and outlines (bright), and the walls' texture pulsing off them
const float kTexture = 0.3;
// kOutline: how bright the outlines are, as a share of full light.
const float kOutline = 1.3;
// kPulsing: how bright the walls' pulsing texture is, as a share of full light.
const float kPulsing = 0.12;

// THE WALLS PULSING: this many layers at once, each going out over as many heartbeats
const int kLayers = 4;

// How far a layer goes in all, in steps, and how it goes: logarithmically
const float kOutSteps = 3.0;
// kOutFast: how quick the throb off the wall is: after a time a layer is log(1 + kOutFast x the beats) of the way out, so the larger, the quicker the throb and the slower the drift after it.
const float kOutFast = 3.0;

// Its opacity, logarithmic too: this much on the wall, falling as it goes out, quickly at first, to nothing at the end of its way
const float kOpacityAtWall = 0.8;

// EVERY PLACE A PIXEL READS THE PICTURES AT, in one list (the HLSL file says why, and what x y z w are)
const vec4 kSamples[37] = vec4[37](
    vec4(0.0, 0.0, 0.0, 0.0),   // the pixel itself
    vec4(2.0, 0.0, 1.0, 0.0),   // its four neighbours, for the outlines: whole pixels. A step of 1.5 landed exactly between two
                                      // pixels, and the card's rounding picked one on some rows and the other on the rest: on a floor,
                                      // each row it picked the nearer one, the outline's step was smaller, and it showed as a thin dark line
    vec4(0.0, 2.0, 1.0, 0.0),
    vec4(-2.0, 0.0, 1.0, 0.0),
    vec4(0.0, -2.0, 1.0, 0.0),
    vec4(1.0, 0.0, 2.0, 0.0),   // the layers, eight ways each
    vec4(0.7071, 0.7071, 2.0, 0.0),
    vec4(0.0, 1.0, 2.0, 0.0),
    vec4(-0.7071, 0.7071, 2.0, 0.0),
    vec4(-1.0, 0.0, 2.0, 0.0),
    vec4(-0.7071, -0.7071, 2.0, 0.0),
    vec4(0.0, -1.0, 2.0, 0.0),
    vec4(0.7071, -0.7071, 3.0, 0.0),
    vec4(1.0, 0.0, 2.0, 1.0),
    vec4(0.7071, 0.7071, 2.0, 1.0),
    vec4(0.0, 1.0, 2.0, 1.0),
    vec4(-0.7071, 0.7071, 2.0, 1.0),
    vec4(-1.0, 0.0, 2.0, 1.0),
    vec4(-0.7071, -0.7071, 2.0, 1.0),
    vec4(0.0, -1.0, 2.0, 1.0),
    vec4(0.7071, -0.7071, 3.0, 1.0),
    vec4(1.0, 0.0, 2.0, 2.0),
    vec4(0.7071, 0.7071, 2.0, 2.0),
    vec4(0.0, 1.0, 2.0, 2.0),
    vec4(-0.7071, 0.7071, 2.0, 2.0),
    vec4(-1.0, 0.0, 2.0, 2.0),
    vec4(-0.7071, -0.7071, 2.0, 2.0),
    vec4(0.0, -1.0, 2.0, 2.0),
    vec4(0.7071, -0.7071, 3.0, 2.0),
    vec4(1.0, 0.0, 2.0, 3.0),
    vec4(0.7071, 0.7071, 2.0, 3.0),
    vec4(0.0, 1.0, 2.0, 3.0),
    vec4(-0.7071, 0.7071, 2.0, 3.0),
    vec4(-1.0, 0.0, 2.0, 3.0),
    vec4(-0.7071, -0.7071, 2.0, 3.0),
    vec4(0.0, -1.0, 2.0, 3.0),
    vec4(0.7071, -0.7071, 3.0, 3.0)
);

// The colour each sample's layer takes on (times the pale blue): this beat's as it is, each older one a little more violet
const vec3 kSampleTint[37] = vec3[37](
    vec3(1.0, 1.0, 1.0),   // the pixel itself
    vec3(1.0, 1.0, 1.0),   // its four neighbours, for the outlines
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),   // the layers, eight ways each
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.0, 1.0, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.07, 0.93, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.13, 0.87, 1.0),
    vec3(1.2, 0.8, 1.0),
    vec3(1.2, 0.8, 1.0),
    vec3(1.2, 0.8, 1.0),
    vec3(1.2, 0.8, 1.0),
    vec3(1.2, 0.8, 1.0),
    vec3(1.2, 0.8, 1.0),
    vec3(1.2, 0.8, 1.0),
    vec3(1.2, 0.8, 1.0)
);

// What the pictures say at a place on the screen: how strong the waves are on the surface there, 0 to 1 (0 where there's no surface), and
// the notes there, both from the wave picture; the surface's colour, which way it faces (as the light list has it, and across the screen)
// and how far away it is
float SeenAt(vec2 screenPlace, out float notes, out vec3 colour, out vec3 normal, out vec2 facing, out float howFar)
{
	vec4 place = PlaceOnPicture(screenPlace);
	vec4 waves = Picture(Tex4, place);

	normal  = NormalHere(place);
	facing  = vec2(normal.x, -normal.y);   // the screen's y runs down, the light list's up
	colour  = Picture(Tex2, place).rgb;
	howFar  = Picture(Tex0, place).r;
	notes   = waves.g;

	return waves.r;
}

// main: gives the echo's pale-blue light for this pixel: where no wave's notes reach it, black; else its faint texture, the outlines where the surface turns or steps, and the walls' layers pulsing off, alpha 1. Takes the pixel's place on the screen (VPOS).
void main()
{
	vec2  screenPlace = ScreenPlace();
	vec3  colour    = vec3(0.0, 0.0, 0.0);
	vec3  normal    = vec3(0.0, 0.0, 0.0);
	float howFar    = 0.0;
	float seenHere  = 0.0;
	float notesHere = 0.0;
	float most      = 0.0;
	float beat      = 0.0;
	float edge      = 0.0;
	vec3  pulsing   = vec3(0.0, 0.0, 0.0);
	vec3  layerSum  = vec3(0.0, 0.0, 0.0);

	for (int s = 0; s < 37; s++)
	{
		vec4 tap = kSamples[s];

		// THE WALLS PULSING WITH HER HEARTBEAT: see the HLSL file
		float age       = beat + tap.w;
		float travelled = log(1.0 + kOutFast * age) / log(1.0 + kOutFast * float(kLayers));
		vec2  offset    = (tap.z < 1.5) ? tap.xy : -tap.xy * max(most * travelled, 2.0);

		vec3  thereColour, thereNormal;
		vec2  there;
		float thereDistance, thereNotes;
		float seen = SeenAt(screenPlace + offset, thereNotes, thereColour, thereNormal, there, thereDistance);

		if (tap.z < 0.5)
		{
			// The pixel itself, first
			seenHere  = seen;
			notesHere = thereNotes;
			colour    = thereColour;
			normal    = thereNormal;
			howFar    = thereDistance;
			most      = Echo.x * notesHere * kOutSteps;

			// THE SPEED OF SOUND: a wall throbs when her heartbeat's sound reaches it, so the further this pixel's surface is from her
			// eyes, the later its beat (Sound.x heartbeats for each mm; 0, every wall at once)
			float hasSurface = Picture(Tex2, PlaceOnPicture(screenPlace)).a;
			float fromHer    = (hasSurface > 0.5) ? length(PositionHere(screenPlace, howFar)) : 0.0;

			beat = fract(Echo.w - fromHer * Sound.x);
		}
		else if (tap.z < 1.5)
		{
			// THE OUTLINES: where the surface turns, or another one starts in front of or behind it, between this pixel and the ones
			// beside it
			float turned  = 1.0 - clamp(dot(normal, thereNormal), 0.0, 1.0);
			float stepped = clamp(abs(thereDistance - howFar) / (howFar * 0.02 + 20.0), 0.0, 1.0);

			edge = max(edge, clamp(turned * 2.0 + stepped, 0.0, 1.0) * max(seenHere, seen));
		}
		else
		{
			float across = length(there);

			if (seen > 0.0 && across > 0.1)
			{
				layerSum += thereColour * (seen * clamp(dot(there / across, tap.xy), 0.0, 1.0));
			}

			// A layer's last way: the layer's eight are added in, in its colour
			if (tap.z > 2.5)
			{
				pulsing += kSampleTint[s] * (kOpacityAtWall * (1.0 - travelled)) * layerSum;
				layerSum = vec3(0.0, 0.0, 0.0);
			}
		}
	}

	vec3 shown = seenHere * kTexture * colour + kOutline * edge + kPulsing * pulsing;

	// A point no wave reaches shows nothing of its own, not even the layers and outlines of the lit surfaces beside it: the echo is only
	// ever seen where a sound is
	float waveHere = (notesHere > 0.0) ? 1.0 : 0.0;

	Color = vec4(kTint * shown * waveHere, 1.0);
}
