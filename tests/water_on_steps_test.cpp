// The test for water on a step's side (avpx/game/weather-water/water_on_steps.h: the sums of avpx/shaders/hlsl/floodSnowSnow.psh's part of that name).
// Written 2026-12-23 for the AvP port.
// Tried: what counts as a step's side (a floor, the ground's steepest floor, the sheet deep water rides down a stair as, a leaning face, an upright one); the
// way down a face (it lies in the face, it goes down, whichever way the normal is turned); the normal toward the eye; and the shader's own numbers and lines.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

#include "water_on_steps.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static std::string ReadSourceFile(char const *name)
{
	std::ifstream file(name, std::ios::binary);
	std::stringstream text;

	text << file.rdbuf();

	std::string out;

	for (char c : text.str())
	{
		if (c != '\r')
		{
			out += c;
		}
	}

	return out;
}

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
}

static bool Near(float a, float b)
{
	return fabsf(a - b) < 0.001f;
}

// the y of the normal of a face this many degrees from flat
static float UpOf(float degreesFromFlat)
{
	return -cosf(degreesFromFlat * 3.14159265f / 180.0f);
}

int main()
{
	printf("what is a step's side\n");
	{
		Check(AvPxOnSteps_Upright(UpOf(0.0f)) == 0.0f, "a floor is none");
		Check(AvPxOnSteps_Upright(UpOf(55.0f)) == 0.0f, "the steepest floor the ground is laid on (55 degrees) is none: a bank's water is a floor's");
		Check(AvPxOnSteps_Upright(UpOf(31.0f)) == 0.0f && AvPxOnSteps_Upright(UpOf(45.0f)) == 0.0f, "the sheet deep water rides down a stair as (31 to 45 degrees) is none");
		Check(AvPxOnSteps_Upright(UpOf(90.0f)) == 1.0f && AvPxOnSteps_Upright(UpOf(80.0f)) == 1.0f, "an upright face, and one within 15 degrees of it, is one wholly");
		Check(AvPxOnSteps_Upright(UpOf(68.0f)) > 0.3f && AvPxOnSteps_Upright(UpOf(68.0f)) < 0.7f, "half way between (68 degrees) it is about half");
		Check(AvPxOnSteps_Upright(-UpOf(90.0f)) == 1.0f && AvPxOnSteps_Upright(-UpOf(20.0f)) == 0.0f, "whichever way round the normal is");

		bool rising = true;

		for (int tenth = 0; tenth < 900; tenth++)
		{
			rising = rising && AvPxOnSteps_Upright(UpOf((float)tenth * 0.1f)) <= AvPxOnSteps_Upright(UpOf((float)(tenth + 1) * 0.1f)) + 0.0001f
			         && AvPxOnSteps_Upright(UpOf((float)(tenth + 1) * 0.1f)) - AvPxOnSteps_Upright(UpOf((float)tenth * 0.1f)) < 0.02f;
		}

		Check(rising, "from flat to upright it only ever grows, and by under 2 hundredths a tenth of a degree: nothing changes at once");
	}

	printf("the way down a face\n");
	{
		float const riser[3] = { 0.0f, 0.0f, -1.0f }, otherWay[3] = { 0.0f, 0.0f, 1.0f };
		float down[3], downOther[3];

		AvPxOnSteps_DownTheFace(riser, down);
		AvPxOnSteps_DownTheFace(otherWay, downOther);
		Check(Near(down[0], 0.0f) && Near(down[1], 1.0f) && Near(down[2], 0.0f), "down an upright face is straight down (y grows down)");
		Check(Near(downOther[0], down[0]) && Near(downOther[1], down[1]) && Near(downOther[2], down[2]), "whichever way the face's normal is turned");

		float const lean = 75.0f * 3.14159265f / 180.0f;
		float const leaning[3] = { sinf(lean), -cosf(lean), 0.0f };   // 75 degrees from flat, looking toward +x and up

		AvPxOnSteps_DownTheFace(leaning, down);
		Check(Near(down[0] * leaning[0] + down[1] * leaning[1] + down[2] * leaning[2], 0.0f), "down a leaning face lies in the face");
		Check(down[1] > 0.9f && down[0] > 0.0f && Near(down[0] * down[0] + down[1] * down[1] + down[2] * down[2], 1.0f), "goes down, and out the way the face looks, a unit long");

		float const flat[3] = { 0.0f, -1.0f, 0.0f };

		AvPxOnSteps_DownTheFace(flat, down);
		Check(down[0] == down[0] && down[1] == down[1] && down[2] == down[2] && fabsf(down[0]) + fabsf(down[1]) + fabsf(down[2]) < 0.001f, "a floor has none, and the answer is still a number (nothing: the upright share blends none of it in)");
	}

	printf("the normal toward the eye\n");
	{
		float const riser[3] = { 0.0f, 0.0f, 1.0f }, eyeInFront[3] = { 0.2f, -0.3f, -0.9f }, eyeBehind[3] = { 0.2f, -0.3f, 0.9f };
		float out[3];

		AvPxOnSteps_TowardTheEye(riser, eyeInFront, out);
		Check(Near(out[2], -1.0f), "a normal looking away from the eye is turned round");
		AvPxOnSteps_TowardTheEye(riser, eyeBehind, out);
		Check(Near(out[2], 1.0f), "one looking at it is kept");
	}

	printf("the shader holds the same numbers and sums (floodSnowSnow.psh, read as text)\n");
	{
		std::string const ground = ReadSourceFile("avpx/shaders/hlsl/floodSnowSnow.psh");

		Check(Has(ground, "static const float kUprightFrom = 0.5f;") && Has(ground, "static const float kUprightWhole = 0.26f;") && kAvPxUprightFrom == 0.5f && kAvPxUprightWhole == 0.26f,
			"the two angles");
		Check(Has(ground, "static const float kUprightSlides = 3.0f;") && Has(ground, "static const float kUprightStrength = 0.85f;") && kAvPxUprightSlides == 3.0f && kAvPxUprightStrength == 0.85f,
			"the slide and the strength");
		Check(Has(ground, "float upright = (water && Kind.x > 0.5f) ? 1.0f - smoothstep(kUprightWhole, kUprightFrom, abs(drawn.y)) : 0.0f;"), "the share: water on the ground alone, by the drawn face's own normal");
		Check(Has(ground, "float3 drawnToEye = dot(drawn, toEye) < 0.0f ? -drawn : drawn;") && Has(ground, "float3 downTheFace = float3(0.0f, 1.0f, 0.0f) - drawnToEye * drawnToEye.y;")
			&& Has(ground, "downTheFace /= max(length(downTheFace), 0.0001f);"), "the normal toward the eye and the way down the face");
		Check(Has(ground, "faceUp = normalize(lerp(faceUp, drawnToEye, upright));") && Has(ground, "waterNormal = normalize(lerp(waterNormal, drawnToEye, upright));"),
			"the water's normal there is the face's own: no mirror of the sky on a step's side seen square on");
		Check(Has(ground, ", downTheFace, upright);   // (on a step's side: down it)") && Has(ground, "|| upright > 0.01f;") && Has(ground, ", kUprightSlides, upright);") && Has(ground, ", kUprightStrength, upright);"),
			"and its ripples run down the face, always, at the slide and strength above");
		Check(ground.find("float3 drawn = normalize(cross(ddx(In.World.xyz), ddy(In.World.xyz)));") < ground.find("float3 drawnToEye =") && ground.find("float3 drawnToEye =") < ground.find("float3 calmNormal = waterNormal;"),
			"worked out after the drawn face's normal and before the calm normal the mirror and the shake start from");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
