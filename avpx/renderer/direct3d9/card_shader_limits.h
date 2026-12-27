// card_shader_limits.h: THE ONE LINE THE LOG SAYS, AT START, ABOUT WHAT THE CARD SAYS IT CAN RUN (added 2026-12-24 for the AvP port).
//
// "At start the log says what the card says it can run: its vertex and pixel shader versions, how many instruction slots each takes, and the
// largest picture it makes." Nothing of Direct3D is in this file: the game's start-up reads the numbers out of the card's answer (D3DCAPS9) and gives
// them here, and the line is made from them alone, so the sentence can be tested with made-up answers (tests/card_shader_limits_test.cpp).
//
// THE CARD'S ANSWER IS INPUT. A version is Direct3D's own number: major = (v >> 8) & 0xFF, minor = v & 0xFF; the upper half is not read. Whatever comes,
// two bytes are printed and nothing is indexed by them. The slot counts and the picture's sides are printed as the unsigned numbers they are, never
// clamped or judged: this line says no "enough" and no "too small", and no decision of the game is taken from it.
#pragma once

#include <string>

namespace card_shader_limits_detail
{
	// A version's two bytes, as "major.minor"
	inline std::string VersionWords(unsigned long version)
	{
		return std::to_string((version >> 8) & 0xFF) + "." + std::to_string(version & 0xFF);
	}

	// One side (vertex or pixel shaders): its version and its slot count; a side under model 3 has no slot count to give
	inline std::string SideWords(unsigned long version, unsigned long slots)
	{
		if (((version >> 8) & 0xFF) >= 3)
		{
			return VersionWords(version) + " with " + std::to_string(slots) + " instruction slots";
		}

		return VersionWords(version) + " (under model 3: no slot count)";
	}
}

// The card's limits as one plain line (see the top of this file). Both versions 0: a run with no screen, or the card did not answer
inline std::string CardShaderLimits_Line(unsigned long vertexVersion, unsigned long pixelVersion, unsigned long vertexSlots, unsigned long pixelSlots, unsigned long mostWide, unsigned long mostTall)
{
	if (vertexVersion == 0 && pixelVersion == 0)
	{
		return "card limits: none given (a run with no screen, or the card did not answer)";
	}

	return "card limits: vertex shaders " + card_shader_limits_detail::SideWords(vertexVersion, vertexSlots) + ", pixel shaders " + card_shader_limits_detail::SideWords(pixelVersion, pixelSlots)
		+ ", pictures up to " + std::to_string(mostWide) + " x " + std::to_string(mostTall);
}
