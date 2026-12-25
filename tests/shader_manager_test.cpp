// The test of the shader lists' setters (avpx/renderer/shared/ShaderManager.cpp) against an id that isn't on their list. Written 2026-12-03
// for the AvP port.
//
// WHAT IT TESTS. An effect or a shader that never compiled has the id kNullShaderID (-1). The setters (EffectManager's SetActive,
// SetVertexShaderConstant and SetPixelShaderConstant; the two shader pools' SetActive and constant setters) indexed their lists with whatever id
// they were given, so -1, or a number past a list's end, read outside it. In a player's game that was a crash at the first use of an effect
// whose shader didn't compile: a card that refuses one, or a shader file changed in the game folder. Each setter must refuse such an id
// (false) and pass nothing to the card. The control: a known effect is still passed on, so the setters aren't simply refusing everything.
// The same goes for letting go of an effect or a shader (Remove) and counting a use of a shader (AddRef), added the same day: they wrote a
// count outside the list. No caller gives them such an id today; they refuse one anyway, and a known one is still counted and let go of.
// A SHADER THAT WAS LET GO OF (2026-12-24). A vertex shader made for an effect whose pixel shader then failed is let go of, and its entry stays on the
// list, marked not valid, with its name. It was found again by that name and handed to the next effect naming the same file, which was added as valid and
// set constants on a shader whose constant table was gone (on the card: a call through an empty pointer). Rows: that next effect gets a shader made again,
// valid; a constant set on a shader that was let go of is refused and reaches nothing; and the card's two constant setters (d3_func.cpp, read as text)
// refuse a shader with no constant table, a register past its list and no number, instead of an assert the game players run leaves out.
//
// HOW IT RUNS. tests/build.ps1 compiles it with ShaderManager.cpp. The card is stood in: the test's own R_ functions count what they're asked
// (the shader records are game_stand_ins.h's). Built with the standard library's bounds checks on (every_test.h), so a read at -1 stops the
// program: on the code before the fix, the test dies at its first refusal row, which is its RED.

#include "ShaderManager.h"

#include <stdio.h>
#include <fstream>
#include <sstream>
#include <string>

static int checks = 0;
// A source file, with its line ends written \n whatever the checkout made them (for the checks that read the card's code as text; run from the
// top of the repository)
static std::string ReadSourceFile(const char *name)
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
static int madeVertex = 0;              // shaders the stand-in card made
static int madePixel = 0;
static bool lastSetVertexValid = false;   // whether the last shader passed to the card was one still held (valid)
static bool lastSetPixelValid = false;

bool R_CreateVertexShader(const std::string &fileName, r_VertexShader &vertexShader, VertexDeclaration *)
{
	vertexShader.isValid = true;
	vertexShader.shaderName = fileName;
	madeVertex++;
	return true;
}

bool R_CreatePixelShader(const std::string &fileName, r_PixelShader &pixelShader)
{
	pixelShader.isValid = true;
	pixelShader.shaderName = fileName;
	madePixel++;
	return true;
}

bool R_SetVertexShader(r_VertexShader &shader)
{
	setVertex++;
	lastSetVertexValid = shader.isValid;
	return true;
}

bool R_SetPixelShader(r_PixelShader &shader)
{
	setPixel++;
	lastSetPixelValid = shader.isValid;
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

static int releasedVertex = 0;
static int releasedPixel = 0;

void R_ReleaseVertexShader(r_VertexShader &)
{
	releasedVertex++;
}

void R_ReleasePixelShader(r_PixelShader &)
{
	releasedPixel++;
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

		// Letting go of an effect that isn't on the list (it read the effect's two shader ids from outside the list, and let go of what
		// they named)
		effects.Remove(kNullEffectID);
		effects.Remove(known + 1);
		Check(releasedVertex == 0 && releasedPixel == 0, "Remove(-1), and Remove with an id past the list's end: refused, nothing let go of");

		// The control: letting go of the known effect lets go of its two shaders
		effects.Remove(known);
		Check(releasedVertex == 1 && releasedPixel == 1, "letting go of a known effect lets go of its two shaders, once each");
	}

	{
		// The pools on their own: a shader that never compiled (-1), and one past the list's end
		releasedVertex = 0;
		releasedPixel = 0;
		VertexShaderPool vertexPool;
		PixelShaderPool pixelPool;
		Check(!vertexPool.SetActive(kNullShaderID), "the vertex shader pool's SetActive(-1): refused");
		Check(!vertexPool.SetActive(0), "the vertex shader pool's SetActive(0), with no shader on the list: refused");
		Check(!pixelPool.SetActive(kNullShaderID), "the pixel shader pool's SetActive(-1): refused");
		Check(!vertexPool.SetVertexShaderConstant(kNullShaderID, 0, CONST_VECTOR4, constant), "a vertex shader constant for -1: refused");
		Check(!pixelPool.SetPixelShaderConstant(kNullShaderID, 0, CONST_VECTOR4, constant), "a pixel shader constant for -1: refused");
		Check(setVertex == 1 && setPixel == 1 && setVertexConstant == 1 && setPixelConstant == 1, "and nothing refused reached the card");

		// Counting a use of, or letting go of, a shader that isn't on the list (they changed a count outside the list)
		vertexPool.AddRef(kNullShaderID);
		pixelPool.AddRef(kNullShaderID);
		vertexPool.Remove(kNullShaderID);
		pixelPool.Remove(kNullShaderID);
		vertexPool.Remove(0);
		Check(releasedVertex == 0 && releasedPixel == 0, "AddRef(-1), Remove(-1), and Remove(0) with no shader on the list: refused, nothing let go of");

		// The control: a shader on the list is counted, and let go of only with its last use
		r_VertexShader shader = { true, 0, "pool.vsh" };
		shaderID_t const id = vertexPool.Add(shader);
		vertexPool.AddRef(id);
		vertexPool.AddRef(id);
		vertexPool.Remove(id);
		Check(id == 0 && releasedVertex == 0 && vertexPool.shaderList[0].refCount == 1, "a shader with two uses, one let go of: still kept");
		vertexPool.Remove(id);
		Check(releasedVertex == 1 && !vertexPool.shaderList[0].isValid, "and let go of with its last");
	}

	// A CONSTANT SET ON A SHADER THAT WAS LET GO OF is refused and reaches nothing, in both pools; one on a held shader still reaches the card (the control)
	{
		VertexShaderPool vertexPool;
		PixelShaderPool pixelPool;
		r_VertexShader vertex = { true, 0, "gone.vsh" };
		r_PixelShader pixel = { true, 0, "gone.psh" };
		shaderID_t const vertexId = vertexPool.Add(vertex), pixelId = pixelPool.Add(pixel);
		int const vertexBefore = setVertexConstant, pixelBefore = setPixelConstant;

		Check(vertexPool.SetVertexShaderConstant(vertexId, 0, CONST_VECTOR4, constant) && pixelPool.SetPixelShaderConstant(pixelId, 0, CONST_VECTOR4, constant)
			&& setVertexConstant == vertexBefore + 1 && setPixelConstant == pixelBefore + 1, "a constant on a held shader reaches the card, in each pool (the control)");
		vertexPool.Remove(vertexId);
		pixelPool.Remove(pixelId);
		Check(!vertexPool.SetVertexShaderConstant(vertexId, 0, CONST_VECTOR4, constant) && !pixelPool.SetPixelShaderConstant(pixelId, 0, CONST_VECTOR4, constant)
			&& setVertexConstant == vertexBefore + 1 && setPixelConstant == pixelBefore + 1, "a constant on a shader that was let go of: refused in each pool, and nothing reaches the card");
		Check(vertexPool.GetShaderByName("gone.vsh") == kNullShaderID && pixelPool.GetShaderByName("gone.psh") == kNullShaderID, "and its name is no longer found");
	}

	// THE CARD'S TWO CONSTANT SETTERS (avpx/renderer/direct3d9/d3_func.cpp; they need a card, so their text is read): each refuses a shader with no constant
	// table, a register past the shader's list and no number, BEFORE it reads the list or calls the table; no assert is left in their place
	{
		std::string const setters = ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp");
		bool const vertexRefuses = setters.find("\tif (!vertexShader.constantTable || !constantData || registerIndex >= vertexShader.constantsArray.size())\n\t{\n\t\treturn false;\n\t}") != std::string::npos;
		bool const pixelRefuses = setters.find("\tif (!pixelShader.constantTable || !constantData || registerIndex >= pixelShader.constantsArray.size())\n\t{\n\t\treturn false;\n\t}") != std::string::npos;
		bool const noAssert = setters.find("assert(registerIndex < vertexShader.constantsArray.size());") == std::string::npos && setters.find("assert(registerIndex < pixelShader.constantsArray.size());") == std::string::npos;
		size_t const vertexAt = setters.find("bool R_SetVertexShaderConstant("), pixelAt = setters.find("bool R_SetPixelShaderConstant(");
		bool const beforeTheCall = vertexAt != std::string::npos && pixelAt != std::string::npos &&
			setters.find("!vertexShader.constantTable", vertexAt) < setters.find("vertexShader.constantTable->SetValue", vertexAt) &&
			setters.find("!pixelShader.constantTable", pixelAt) < setters.find("pixelShader.constantTable->SetValue", pixelAt);

		Check(vertexRefuses && pixelRefuses && noAssert && beforeTheCall, "the card's two constant setters refuse a shader with no constant table, a register past its list and no number, before they call the table");
	}

	// WHERE A SHADER IS MADE (avpx/renderer/direct3d9/d3_func.cpp; it needs a card, so its text is read): each of the two functions takes the answer of the
	// call that counts the shader's constants, with the count starting at 0. The pixel shader's call was made and its answer never taken (2026-12-23): the
	// test under it read the call before, and a failure went on to size a list by a count nothing had set
	{
		std::string const made = ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp");
		size_t starts = 0, asked = 0;

		for (size_t at = made.find("D3DXCONSTANTTABLE_DESC constantTableDesc = {};"); at != std::string::npos; at = made.find("D3DXCONSTANTTABLE_DESC constantTableDesc = {};", at + 1))
		{
			starts++;
		}

		for (size_t at = made.find("constantTable->GetDesc(&constantTableDesc);"); at != std::string::npos; at = made.find("constantTable->GetDesc(&constantTableDesc);", at + 1))
		{
			asked++;
		}

		Check(starts == 2 && asked == 2 && made.find("LastError = vertexShader.constantTable->GetDesc(&constantTableDesc);\n\tif (FAILED(LastError))") != std::string::npos
			&& made.find("LastError = pixelShader.constantTable->GetDesc(&constantTableDesc);\n\tif (FAILED(LastError))") != std::string::npos,
			"making a shader: the count of its constants starts at 0, and each of the two functions takes that call's own answer before it reads the count");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
