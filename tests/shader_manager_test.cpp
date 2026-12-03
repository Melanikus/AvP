// The test of the shader lists' setters (3dc/ShaderManager.cpp) against an id that isn't on their list. Written 2026-12-03
// for the AvP port.
//
// WHAT IT TESTS. An effect or a shader that never compiled has the id kNullShaderID (-1). The setters (EffectManager's SetActive,
// SetVertexShaderConstant and SetPixelShaderConstant; the two shader pools' SetActive and constant setters) indexed their lists with whatever id
// they were given, so -1, or a number past a list's end, read outside it. In a player's game that was a crash at the first use of an effect
// whose shader didn't compile: a card that refuses one, or a shader file changed in the game folder. Each setter must refuse such an id
// (false) and pass nothing to the card. The control: a known effect is still passed on, so the setters aren't simply refusing everything.
//
// HOW IT RUNS. tests/build.ps1 compiles it with ShaderManager.cpp. The card is stood in: the test's own R_ functions count what they're asked
// (the shader records are game_stand_ins.h's). Built with the standard library's bounds checks on (every_test.h), so a read at -1 stops the
// program: on the code before the fix, the test dies at its first refusal row, which is its RED.

#include "ShaderManager.h"

#include <stdio.h>
#include <string>

static int checks = 0;
static int checksFailed = 0;

static void Check(bool ok, const char *what)
{
	checks++;

	if (!ok)
	{
		checksFailed++;
	}

	printf("%s: %s\n", ok ? "ok" : "FAILED", what);
	fflush(stdout);
}

// The card, stood in: each call the lists make is counted
static int setVertex = 0;
static int setPixel = 0;
static int setVertexConstant = 0;
static int setPixelConstant = 0;

bool R_CreateVertexShader(const std::string &fileName, r_VertexShader &vertexShader, VertexDeclaration *)
{
	vertexShader.isValid = true;
	vertexShader.shaderName = fileName;
	return true;
}

bool R_CreatePixelShader(const std::string &fileName, r_PixelShader &pixelShader)
{
	pixelShader.isValid = true;
	pixelShader.shaderName = fileName;
	return true;
}

bool R_SetVertexShader(r_VertexShader &)
{
	setVertex++;
	return true;
}

bool R_SetPixelShader(r_PixelShader &)
{
	setPixel++;
	return true;
}

bool R_SetVertexShaderConstant(r_VertexShader &, uint32_t, enum SHADER_CONSTANT, const void *)
{
	setVertexConstant++;
	return true;
}

bool R_SetPixelShaderConstant(r_PixelShader &, uint32_t, enum SHADER_CONSTANT, const void *)
{
	setPixelConstant++;
	return true;
}

void R_ReleaseVertexShader(r_VertexShader &)
{
}

void R_ReleasePixelShader(r_PixelShader &)
{
}

bool R_UnsetVertexShader()
{
	return true;
}

bool R_UnsetPixelShader()
{
	return true;
}

void FrameTiming_NoteEffectUsed(uint32_t, const char *)
{
}

void Con_PrintMessage(const std::string &)
{
}

int main()
{
	float constant[4] = { 1.0f, 2.0f, 3.0f, 4.0f };

	{
		EffectManager effects;

		// The control first: an effect whose two shaders the stand-in card makes is on the list, and setting it reaches the card
		effectID_t const known = effects.Add("known", "known.vsh", "known.psh", nullptr);
		Check(known != kNullEffectID, "an effect whose shaders were made is on the list");
		Check(effects.SetActive(known) && setVertex == 1 && setPixel == 1, "setting a known effect passes its two shaders to the card");
		Check(effects.SetVertexShaderConstant(known, 0, CONST_VECTOR4, constant) && setVertexConstant == 1,
			"a known effect's vertex constant reaches the card");
		Check(effects.SetPixelShaderConstant(known, 0, CONST_VECTOR4, constant) && setPixelConstant == 1,
			"a known effect's pixel constant reaches the card");

		// An effect that never compiled (kNullShaderID, -1), and one past the list's end
		Check(!effects.SetActive(kNullEffectID), "SetActive(-1), an effect that never compiled: refused");
		Check(!effects.SetActive(known + 1), "SetActive with an id past the list's end: refused");
		Check(!effects.SetVertexShaderConstant(kNullEffectID, 0, CONST_VECTOR4, constant), "a vertex constant for effect -1: refused");
		Check(!effects.SetPixelShaderConstant(kNullEffectID, 0, CONST_VECTOR4, constant), "a pixel constant for effect -1: refused");
		Check(setVertex == 1 && setPixel == 1 && setVertexConstant == 1 && setPixelConstant == 1, "and nothing refused reached the card");
	}

	{
		// The pools on their own: a shader that never compiled (-1), and one past the list's end
		VertexShaderPool vertexPool;
		PixelShaderPool pixelPool;
		Check(!vertexPool.SetActive(kNullShaderID), "the vertex shader pool's SetActive(-1): refused");
		Check(!vertexPool.SetActive(0), "the vertex shader pool's SetActive(0), with no shader on the list: refused");
		Check(!pixelPool.SetActive(kNullShaderID), "the pixel shader pool's SetActive(-1): refused");
		Check(!vertexPool.SetVertexShaderConstant(kNullShaderID, 0, CONST_VECTOR4, constant), "a vertex shader constant for -1: refused");
		Check(!pixelPool.SetPixelShaderConstant(kNullShaderID, 0, CONST_VECTOR4, constant), "a pixel shader constant for -1: refused");
		Check(setVertex == 1 && setPixel == 1 && setVertexConstant == 1 && setPixelConstant == 1, "and nothing refused reached the card");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
