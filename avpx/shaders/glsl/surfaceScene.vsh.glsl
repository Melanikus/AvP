// surfaceScene.vsh.glsl: a polygon of the level's fixed buffer, drawn into the scene, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the
// AvP port. It is shaders/surfaceScene.vsh (HLSL) line for line, and that file says what it does and why (3dc/static_scene.cpp draws it).
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The light baked into a corner (the HLSL's Baked, COLOR0) is the input Diffuse here: the loader names a corner's first colour so.
// - LightCount is Direct3D's loop count, an int register (register(i0)). The loop also stops at 64 lights, all that the 128 rows of Lights
//   hold, so no count can make it read past them.
// - "distance" is a function of GLSL's own, so the HLSL's distance is howFar here.
// It hands on vViewPosition besides the usual three, which only surfaceSceneCompare.psh.glsl reads.

in vec4 Position;   // in the world (three numbers in the buffer: w is 1)
in vec2 Texture0;
in vec4 Normal;     // which way this point faces, in the world (three numbers in the buffer)
in vec4 Diffuse;    // the HLSL's Baked. red green blue: the light baked into this corner. alpha: 1 if live lights reach this polygon, 0 if it glows on its own

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;
out vec3 vViewPosition;

uniform vec4 WorldToView[3];      // register(c0): the game's ViewMatrix, a line for each of x, y and z
uniform vec4 ProjectionDown[4];   // register(c3): the game's projection, read down its columns
uniform vec4 GammaSetting;        // register(c7): x the gamma slider, from 0 to 1. A half changes nothing
uniform vec4 Lights[128];         // register(c8): two lines for each light. First: x y z in the world, and its range. Second: red green blue, and 1 if it shines
uniform int LightCount;           // register(i0)

const int kMostLights = 64;   // the lights the 128 rows of Lights hold

// One step of the game's gamma curve, in UpdateGammaSettings
vec3 GammaStep(vec3 number)
{
	return number * number + 2.0 * GammaSetting.x * number * (1.0 - number);
}

// The whole curve: two steps, and a very slight stretch, because the game divides by 255 going in and multiplies by 256 coming out
vec3 Gamma(vec3 number)
{
	return clamp(GammaStep(GammaStep(clamp(number, 0.0, 1.0))) * (256.0 / 255.0), 0.0, 1.0);
}

void main()
{
	vec4 world = vec4(Position.xyz, 1.0);
	vec3 view  = trunc(vec3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2])));

	vec4 onList = vec4(view.x, -view.y, view.z, 1.0);

	gl_Position   = FromDirect3D(vec4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3])));
	vTexture0     = Texture0;
	vViewPosition = onList.xyz;

	vec3 added = vec3(0.0, 0.0, 0.0);
	vec3 shine = vec3(0.0, 0.0, 0.0);

	if (Diffuse.a > 0.5)
	{
		for (int i = 0; i < LightCount && i < kMostLights; i++)
		{
			vec4 place  = Lights[i * 2];
			vec4 colour = Lights[i * 2 + 1];

			vec3 toLight = place.xyz - Position.xyz;
			vec3 away    = abs(toLight);

			// the game's quick distance: the longest side, and a quarter of the other two
			float longest = max(away.x, max(away.y, away.z));
			float howFar  = longest + (away.x + away.y + away.z - longest) * 0.25;

			if (howFar < place.w)
			{
				float strength = place.w - howFar;

				if (howFar > 0.0)
				{
					float turned = dot(Normal.xyz, toLight);

					// (the distance held to a thousandth of a unit, as the HLSL file does and says why: a compiler may work this out even when the `if` says no)
					strength *= (turned > 0.0) ? (turned / max(howFar, 0.001) + 0.25) * 0.5 : 0.125;
				}

				added += strength * colour.rgb;
				shine += strength * colour.rgb * colour.a;
			}
		}
	}

	// A highlight is a quarter of what the same light adds to the colour: the game takes one down by ten bits, and the other by eight
	vDiffuse  = vec4(Gamma(Diffuse.rgb + added), 1.0);
	vSpecular = vec4(Gamma(shine * 0.25), 0.0);
}
