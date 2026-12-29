// card_shader_limits_test.cpp: the one line the log says at start about what the card says it can run (avpx/renderer/direct3d9/card_shader_limits.h;
// added 2026-12-24 for the AvP port). The pure header is given made-up answers, the hostile ones too (the card's answer is input), and the game's start-up
// is read for the one call that makes the line.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "card_shader_limits.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static void Same(std::string const &got, std::string const &want, std::string const &what)
{
	Check(got == want, what + (got == want ? "" : ": it says \"" + got + "\""));
}

// The top of the repository: /FC in this test's settings makes __FILE__ the whole path of this file
static std::filesystem::path Top()
{
	return std::filesystem::path(__FILE__).parent_path().parent_path();
}

static std::string FileText(std::filesystem::path const &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

int main()
{
	Same(CardShaderLimits_Line(0x0300, 0x0300, 32768, 32768, 16384, 16384),
		"card limits: vertex shaders 3.0 with 32768 instruction slots, pixel shaders 3.0 with 32768 instruction slots, pictures up to 16384 x 16384", "both 3.0 with the big numbers");
	Same(CardShaderLimits_Line(0x0300, 0x0300, 512, 512, 4096, 4096),
		"card limits: vertex shaders 3.0 with 512 instruction slots, pixel shaders 3.0 with 512 instruction slots, pictures up to 4096 x 4096", "both 3.0 with the small numbers");
	// THE ANSWER A REAL CARD SENDS: Direct3D writes a vertex shader version 3.0 as 0xFFFE0300 and a pixel shader version 3.0 as 0xFFFF0300; these are the numbers
	// the one card we have asked gave (4096 slots each side, pictures to 16384): the sentence its start logged
	Same(CardShaderLimits_Line(0xFFFE0300ul, 0xFFFF0300ul, 4096, 4096, 16384, 16384),
		"card limits: vertex shaders 3.0 with 4096 instruction slots, pixel shaders 3.0 with 4096 instruction slots, pictures up to 16384 x 16384", "a real card's own answer: 0xFFFE0300 and 0xFFFF0300 read 3.0 each");
	Same(CardShaderLimits_Line(0x0300, 0x0200, 512, 0, 4096, 2048),
		"card limits: vertex shaders 3.0 with 512 instruction slots, pixel shaders 2.0 (under model 3: no slot count), pictures up to 4096 x 2048", "a pixel side under 3 says its version and no count, the vertex side keeps its count");
	Same(CardShaderLimits_Line(0x0200, 0x0300, 0, 512, 4096, 4096),
		"card limits: vertex shaders 2.0 (under model 3: no slot count), pixel shaders 3.0 with 512 instruction slots, pictures up to 4096 x 4096", "a vertex side under 3 says its version and no count");
	Same(CardShaderLimits_Line(0x0101, 0x0204, 99, 99, 1, 1),
		"card limits: vertex shaders 1.1 (under model 3: no slot count), pixel shaders 2.4 (under model 3: no slot count), pictures up to 1 x 1", "both under 3: no counts, and the minor is printed as it is");
	Same(CardShaderLimits_Line(0, 0, 0, 0, 0, 0), "card limits: none given (a run with no screen, or the card did not answer)", "both versions 0: none given");
	Same(CardShaderLimits_Line(0, 0, 32768, 32768, 16384, 16384), "card limits: none given (a run with no screen, or the card did not answer)", "both versions 0: none given, whatever else came");
	Same(CardShaderLimits_Line(0x0300, 0, 512, 7, 4096, 4096),
		"card limits: vertex shaders 3.0 with 512 instruction slots, pixel shaders 0.0 (under model 3: no slot count), pictures up to 4096 x 4096", "one version 0 and the other given: the given one is said, the 0 as 0.0");

	// THE CARD'S ANSWER IS INPUT: rubbish in the upper half is not read; the numbers are printed as they are, and nothing crashes
	Same(CardShaderLimits_Line(0x12345603, 0x12345603, 1, 2, 3, 4),
		"card limits: vertex shaders 86.3 with 1 instruction slots, pixel shaders 86.3 with 2 instruction slots, pictures up to 3 x 4", "a version with rubbish in its upper half reads its two bytes: 0x12345603 is 86.3");
	Same(CardShaderLimits_Line(0xFFFFFFFFul, 0xFFFFFFFFul, 0xFFFFFFFFul, 0xFFFFFFFFul, 0xFFFFFFFFul, 0xFFFFFFFFul),
		"card limits: vertex shaders 255.255 with 4294967295 instruction slots, pixel shaders 255.255 with 4294967295 instruction slots, pictures up to 4294967295 x 4294967295", "all ones: 255.255 and the numbers printed as the unsigned numbers they are");
	Same(CardShaderLimits_Line(0xFFFF0200ul, 0x00000300ul, 0xFFFFFFFFul, 0xFFFFFFFFul, 4096, 4096),
		"card limits: vertex shaders 2.0 (under model 3: no slot count), pixel shaders 3.0 with 4294967295 instruction slots, pictures up to 4096 x 4096", "an upper half of ones does not make a version 3");
	Same(CardShaderLimits_Line(0x00010000ul, 0x00010000ul, 5, 5, 5, 5),
		"card limits: vertex shaders 0.0 (under model 3: no slot count), pixel shaders 0.0 (under model 3: no slot count), pictures up to 5 x 5",
		"versions with nothing in their two bytes (only an upper half) are read as the two bytes say: 0.0 each, not as none given");

	// the line says nothing of enough or too small
	std::string const line = CardShaderLimits_Line(0x0300, 0x0300, 512, 512, 4096, 4096);
	Check(line.find("enough") == std::string::npos && line.find("small") == std::string::npos && line.find("big") == std::string::npos && line.find("too") == std::string::npos, "the line judges nothing");

	// the start-up's one call (SOURCE rows: read the game's own file, so a change of the call is noticed)
	std::string const render = FileText(Top() / "avpx" / "renderer" / "direct3d9" / "d3_func.cpp");
	Check(render.find("#include \"card_shader_limits.h\"") != std::string::npos, "SOURCE: the start-up includes the header");
	Check(render.find("LogString(CardShaderLimits_Line(d3dCaps.VertexShaderVersion, d3dCaps.PixelShaderVersion, d3dCaps.MaxVertexShader30InstructionSlots, d3dCaps.MaxPixelShader30InstructionSlots, d3dCaps.MaxTextureWidth, d3dCaps.MaxTextureHeight));") != std::string::npos,
		"SOURCE: the line is made from the card's own answer, once the caps are asked");
	size_t const asked = render.find("d3d.lpD3DDevice->GetDeviceCaps(&d3dCaps);");
	size_t const said = render.find("LogString(CardShaderLimits_Line(");
	Check(asked != std::string::npos && said != std::string::npos && asked < said, "SOURCE: and after the caps were asked, not before");

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
