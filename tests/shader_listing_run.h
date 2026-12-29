// shader_listing_run.h: RUNS THE CODE A SHADER COMPILER MADE, on numbers. For tests only. Written 2026-12-23 for the AvP port.
//
// WHY. The game's shader code is made by Microsoft's old D3DX (while the game is built, and for a changed file when it starts); we also check shaders
// with a newer compiler. On 2026-12-23 the old one made different code of a correct line (it dropped one of four sums at the join of the water's two
// sheets): the source read right, the newer compiler's code was right, the same sums in C++ passed their test, and the picture in the game was wrong.
// So a sum a rule depends on is proven by RUNNING the game compiler's own code against the plain sums, not by reading the source.
//
// HOW. D3DX can write its compiled code out as a listing: one plain instruction a line ("add r0.x, r1.y, c2.z"). This file reads such a listing
// (ShaderListing_Read) and runs it (ShaderListing_Run) with the numbers a test gives it: the shader's settings (its c registers), its place (vPos or
// v registers), and a stand-in for its pictures (a function asked for the four numbers at a place of a sampler). Every number is a 32-bit float, as
// on the card. Only the instructions the water's and the snow's passes, readers and ground shaders compile to are known; a listing with any other instruction is REFUSED when it is
// read, with the line said, so a blind spot fails the test instead of passing it.
//
// What each instruction does is Microsoft's own description of the shader model 3 instruction set: pow, log and rsq take the size of their number;
// cmp picks its second number for "0 or more"; exp is 2 to the power; and 1 OVER NOTHING IS THE LARGEST NUMBER THERE IS, not endless (rcp and rsq of 0;
// log of 0 is the largest number with a minus). The compilers lean on that: they turn "sum / weight, or a fallback when the weight is 0" into a plain
// sum x (1 / weight) where the sum is 0 whenever the weight is, which is right with the largest number (0 x it is 0) and is NONE with endless (0 x endless).
// Two things that description does not settle are offered as harder readings (ShaderListing_Run's last two words), for testing a guard against a card,
// or a layer translating Direct3D 9 to something newer, that does otherwise: noneSpreads (a number that is none in EITHER number of a min or a max gives
// none; else it gives the other number, whichever of the two the none is), and nothingDividesEndless (1 over nothing is endless).

#ifndef SHADER_LISTING_RUN_H
#define SHADER_LISTING_RUN_H

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <array>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <vector>

typedef std::array<float, 4> ListingNumbers;

// Whether a number is none (not a number), TOLD BY ITS BITS. A test may be built with the compiler's fast rules for numbers (/fp:fast, as the game is), under
// which "a != a" is folded away and "a >= b" may be turned into "not a < b": with a none in it, a comparison then answers whatever the compiler likes. This
// runner exists to say what the card's code does WITH a none, so every comparison below asks this first and gives a none the answer the card's rules give:
// less than, not less than, more than and equal are all false of a none
inline bool ListingIsNone(float value)
{
	unsigned bits = 0;

	memcpy(&bits, &value, sizeof(bits));
	return (bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0u;
}

// One thing an instruction reads or writes: a register, which of its four places in which order, and whether it is taken as its size and with its sign turned
struct ListingOperand
{
	std::string reg;
	int from[4] = { 0, 1, 2, 3 };   // reading: place i of the result comes from this place of the register
	bool writes[4] = { true, true, true, true };   // writing: which places are written
	bool negate = false, absolute = false;
	int askedFrom = -1;   // reading a setting ASKED BY THE ADDRESS REGISTER (c9[a0.x]): the place of a0 that says how many registers past reg it is; -1: reg itself
};

struct ListingOp
{
	std::string name;        // "add", "cmp", ...; "if", "else", "endif", "rep", "endrep" for the ones that steer
	std::string test;        // for "if": lt, ge, gt, le, eq, ne
	bool saturate = false;   // the result held between 0 and 1
	ListingOperand dst, src[3];
	int sources = 0;
	int sampler = -1;        // for texldl
	size_t orElse = 0, end = 0, start = 0;   // where an if goes when it is not taken, where an else and a rep end, where an endrep began
	std::string line;
};

struct ShaderListing
{
	std::vector<ListingOp> ops;
	std::map<std::string, ListingNumbers> own;   // the numbers the listing sets itself (def, defi)
	std::map<std::string, int> sizes;            // how many registers each setting takes, from the listing's own table ("Doors c9 32"): for an asker to fill them all
};

// The four numbers of sampler `sampler` at the place (u, v) of its picture, 0 to 1 each way
typedef std::function<void(int sampler, float u, float v, float out[4])> ListingSample;

inline std::string ShaderListing_Trim(std::string const &text)
{
	size_t const from = text.find_first_not_of(" \t\r\n"), to = text.find_last_not_of(" \t\r\n");
	return from == std::string::npos ? std::string() : text.substr(from, to - from + 1);
}

inline bool ShaderListing_Operand(std::string const &word, ListingOperand *out)
{
	std::string text = ShaderListing_Trim(word);
	ListingOperand o;

	if (!text.empty() && text[0] == '-')
	{
		o.negate = true;
		text = text.substr(1);
	}

	// a setting asked by the address register, "c9[a0.x]": the asking taken out, the place of a0 kept
	size_t const asked = text.find("[a0.");

	if (asked != std::string::npos)
	{
		char const *const place = asked + 5 < text.size() && text[asked + 5] == ']' ? strchr("xyzw", text[asked + 4]) : NULL;

		if (!place || !*place || asked < 2 || text[0] != 'c' || text.find_first_not_of("0123456789", 1) != asked)
		{
			return false;
		}

		o.askedFrom = (int)(place - "xyzw");
		text = text.substr(0, asked) + text.substr(asked + 6);
	}

	size_t const dot = text.find('.');
	std::string places = dot == std::string::npos ? std::string("xyzw") : text.substr(dot + 1);

	o.reg = text.substr(0, dot);

	if (o.reg.size() > 4 && o.reg.compare(o.reg.size() - 4, 4, "_abs") == 0)
	{
		o.absolute = true;
		o.reg = o.reg.substr(0, o.reg.size() - 4);
	}

	if (o.reg.empty() || places.empty() || places.size() > 4)
	{
		return false;
	}

	int named[4] = { 0, 0, 0, 0 };

	for (size_t i = 0; i < places.size(); i++)
	{
		char const *const at = strchr("xyzwrgba", places[i]);

		if (!at || !places[i])
		{
			return false;
		}

		named[i] = (int)(at - "xyzwrgba") % 4;
	}

	for (int i = 0; i < 4; i++)
	{
		o.from[i] = named[(size_t)i < places.size() ? (size_t)i : places.size() - 1];   // (fewer than four letters: the last one again)
		o.writes[i] = false;
	}

	for (size_t i = 0; i < places.size(); i++)
	{
		o.writes[named[i]] = true;
	}

	*out = o;
	return true;
}

// Reads a listing. False, with *why saying the line, when it holds an instruction this file does not run or a line it cannot read
inline bool ShaderListing_Read(std::string const &text, ShaderListing *out, std::string *why)
{
	static char const *const known[] = { "mov", "abs", "add", "sub", "mul", "mad", "max", "min", "frc", "rcp", "rsq", "pow", "log", "exp", "sge", "slt", "cmp", "lrp", "dp3", "dp4", "dp2add", "nrm",
		"sincos", "dsx", "dsy", "texldl", "texld", "mova" };
	ShaderListing listing;
	std::vector<size_t> open;
	size_t at = 0;

	while (at < text.size())
	{
		size_t const lineEnd = text.find('\n', at);
		std::string const line = ShaderListing_Trim(text.substr(at, lineEnd == std::string::npos ? std::string::npos : lineEnd - at));

		at = lineEnd == std::string::npos ? text.size() : lineEnd + 1;

		if (line.compare(0, 2, "//") == 0)
		{
			// the listing's own table of its settings, "//   Doors   c9   32": how many registers each takes (three words, the second a setting's register)
			std::vector<std::string> said;

			for (size_t from = line.find_first_not_of(" \t", 2); from != std::string::npos && said.size() < 4;)
			{
				size_t const to = line.find_first_of(" \t", from);

				said.push_back(line.substr(from, to == std::string::npos ? std::string::npos : to - from));
				from = to == std::string::npos ? to : line.find_first_not_of(" \t", to);
			}

			if (said.size() == 3 && said[1].size() >= 2 && said[1].size() <= 4 && said[1][0] == 'c' && said[1].find_first_not_of("0123456789", 1) == std::string::npos
				&& !said[2].empty() && said[2].size() <= 3 && said[2].find_first_not_of("0123456789") == std::string::npos && atoi(said[2].c_str()) >= 1)
			{
				listing.sizes[said[1]] = atoi(said[2].c_str());
			}
		}

		if (line.empty() || line.compare(0, 2, "//") == 0)
		{
			continue;
		}

		size_t const space = line.find(' ');
		std::string const name = line.substr(0, space);
		std::vector<std::string> words;

		for (size_t from = space; from != std::string::npos && from < line.size();)
		{
			size_t const comma = line.find(',', from + 1);

			words.push_back(ShaderListing_Trim(line.substr(from + 1, comma == std::string::npos ? std::string::npos : comma - from - 1)));
			from = comma;
		}

		if (name == "ps_3_0" || name == "vs_3_0" || name.compare(0, 3, "dcl") == 0)
		{
			continue;
		}

		ListingOp op;
		op.line = line;

		if (name == "def" || name == "defi")
		{
			if (words.size() != 5)
			{
				*why = "a number's line with other than four numbers: " + line;
				return false;
			}

			ListingNumbers numbers;

			for (size_t i = 0; i < 4; i++)
			{
				numbers[i] = (float)atof(words[i + 1].c_str());
			}

			listing.own[words[0]] = numbers;
			continue;
		}

		if (name.compare(0, 3, "if_") == 0)
		{
			op.name = "if";
			op.test = name.substr(3);

			if (words.size() != 2 || !ShaderListing_Operand(words[0], &op.src[0]) || !ShaderListing_Operand(words[1], &op.src[1])
				|| (op.test != "lt" && op.test != "ge" && op.test != "gt" && op.test != "le" && op.test != "eq" && op.test != "ne"))
			{
				*why = "a test this does not run: " + line;
				return false;
			}

			open.push_back(listing.ops.size());
		}
		else if (name == "else")
		{
			if (open.empty() || listing.ops[open.back()].name != "if")
			{
				*why = "an else with no if: " + line;
				return false;
			}

			op.name = "else";
			listing.ops[open.back()].orElse = listing.ops.size();
			open.push_back(listing.ops.size());
		}
		else if (name == "endif")
		{
			op.name = "endif";

			if (!open.empty() && listing.ops[open.back()].name == "else")
			{
				listing.ops[open.back()].end = listing.ops.size();
				open.pop_back();
			}
			else if (!open.empty() && listing.ops[open.back()].name == "if")
			{
				listing.ops[open.back()].orElse = listing.ops.size();
			}

			if (open.empty() || listing.ops[open.back()].name != "if")
			{
				*why = "an endif with no if: " + line;
				return false;
			}

			listing.ops[open.back()].end = listing.ops.size();
			open.pop_back();
		}
		else if (name == "rep")
		{
			op.name = "rep";

			if (words.size() != 1 || !ShaderListing_Operand(words[0], &op.src[0]))
			{
				*why = "a repeat this does not run: " + line;
				return false;
			}

			open.push_back(listing.ops.size());
		}
		else if (name == "texkill")
		{
			// (a pixel shader throwing its pixel away: one number, no place written)
			op.name = "texkill";

			if (words.size() != 1 || !ShaderListing_Operand(words[0], &op.src[0]))
			{
				*why = "a line this cannot read: " + line;
				return false;
			}
		}
		else if (name == "endrep")
		{
			if (open.empty() || listing.ops[open.back()].name != "rep")
			{
				*why = "an endrep with no rep: " + line;
				return false;
			}

			op.name = "endrep";
			op.start = open.back();
			listing.ops[open.back()].end = listing.ops.size();
			open.pop_back();
		}
		else
		{
			op.saturate = name.size() > 4 && name.compare(name.size() - 4, 4, "_sat") == 0;
			op.name = op.saturate ? name.substr(0, name.size() - 4) : name;

			bool isKnown = false;

			for (char const *const one : known)
			{
				isKnown = isKnown || op.name == one;
			}

			if (!isKnown || words.size() < 2 || words.size() > 4 || !ShaderListing_Operand(words[0], &op.dst))
			{
				*why = "an instruction this does not run: " + line;
				return false;
			}

			if (op.name == "texldl" || op.name == "texld")
			{
				if (words.size() != 3 || !ShaderListing_Operand(words[1], &op.src[0]) || words[2].size() < 2 || words[2][0] != 's')
				{
					*why = "a picture read this does not run: " + line;
					return false;
				}

				op.sources = 1;
				op.sampler = atoi(words[2].c_str() + 1);
			}
			else
			{
				op.sources = (int)words.size() - 1;

				for (int i = 0; i < op.sources; i++)
				{
					if (!ShaderListing_Operand(words[(size_t)i + 1], &op.src[i]))
					{
						*why = "a line this cannot read: " + line;
						return false;
					}
				}
			}
		}

		listing.ops.push_back(op);
	}

	if (!open.empty() || listing.ops.empty())
	{
		*why = listing.ops.empty() ? "no instruction in the listing" : "an if or a rep that never ends";
		return false;
	}

	*out = listing;
	return true;
}

// Runs a listing. settings: the registers the test sets, by name ("c0", "vPos", "v0"). *registers: every register after the run, by name (a pixel shader's
// colour is "oC0", a vertex shader's first output "o0"). noneSpreads: a number that is none in either number of a min or a max gives none (false: the other
// number, whichever of the two the none is). nothingDividesEndless: 1 over 0 is endless (false: the largest number, as Microsoft describes it).
// A pixel shader that throws its pixel away (texkill) leaves 1 in the register "killed". How a number changes to the next pixel (dsx, dsy) cannot be
// known from one place: two small steps that are not in line stand in for it, so what a shader makes from them (a face's slope) is not nothing. False, with *why, when the listing runs longer than any pass of ours could (a loop that never ends)
inline bool ShaderListing_Run(ShaderListing const &listing, std::map<std::string, ListingNumbers> const &settings, ListingSample const &sample,
	std::map<std::string, ListingNumbers> *registers, std::string *why, bool noneSpreads = false, bool nothingDividesEndless = false)
{
	std::map<std::string, ListingNumbers> r = settings;

	for (std::pair<std::string const, ListingNumbers> const &own : listing.own)
	{
		r[own.first] = own.second;   // (a number the listing sets itself is never a setting: it wins)
	}

	std::vector<int> left(listing.ops.size(), 0);
	float const most = nothingDividesEndless ? std::numeric_limits<float>::infinity() : FLT_MAX;   // what 1 over nothing gives
	long long steps = 0;

	auto const read = [&r](ListingOperand const &o, float out[4])
	{
		std::string reg = o.reg;

		if (o.askedFrom >= 0)
		{
			// a setting asked by the address register: that many registers past the named one. What a card gives past the settings it has (256 for a vertex
			// shader) is not defined: here a register never written, which reads 0
			float const by = r["a0"][(size_t)o.askedFrom];
			long const at = atol(o.reg.c_str() + 1) + ((by > -1.0e6f && by < 1.0e6f) ? lroundf(by) : 1000000L);

			reg = (at >= 0 && at < 256) ? "c" + std::to_string(at) : std::string("c past the settings");
		}

		ListingNumbers const &from = r[reg];   // (a register never written reads 0)

		for (int i = 0; i < 4; i++)
		{
			float const v = o.absolute ? fabsf(from[(size_t)o.from[i]]) : from[(size_t)o.from[i]];
			out[i] = o.negate ? -v : v;
		}
	};

	for (size_t pc = 0; pc < listing.ops.size(); pc++)
	{
		ListingOp const &op = listing.ops[pc];

		if (++steps > 4000000)
		{
			*why = "the listing ran past four million instructions";
			return false;
		}

		if (op.name == "if")
		{
			float a[4], b[4];
			read(op.src[0], a);
			read(op.src[1], b);

			// (with a none on either side only "not equal" is true: ListingIsNone says why it is asked)
			bool const aNone = ListingIsNone(a[0]) || ListingIsNone(b[0]);
			bool const taken = aNone ? op.test == "ne"
				: (op.test == "lt" ? a[0] < b[0] : op.test == "ge" ? a[0] >= b[0] : op.test == "gt" ? a[0] > b[0] : op.test == "le" ? a[0] <= b[0] : op.test == "eq" ? a[0] == b[0] : a[0] != b[0]);

			if (!taken)
			{
				pc = op.orElse;   // (on after the else, or after the endif)
			}

			continue;
		}

		if (op.name == "else")
		{
			pc = op.end;   // (the taken side ends here)
			continue;
		}

		if (op.name == "endif")
		{
			continue;
		}

		if (op.name == "rep")
		{
			float count[4];
			read(op.src[0], count);
			left[pc] = (int)count[0];

			if (left[pc] <= 0)
			{
				pc = op.end;
			}

			continue;
		}

		if (op.name == "texkill")
		{
			float asked[4];
			read(op.src[0], asked);

			if ((!ListingIsNone(asked[0]) && asked[0] < 0.0f) || (!ListingIsNone(asked[1]) && asked[1] < 0.0f) || (!ListingIsNone(asked[2]) && asked[2] < 0.0f) || (!ListingIsNone(asked[3]) && asked[3] < 0.0f))
			{
				r["killed"] = ListingNumbers{ 1.0f, 1.0f, 1.0f, 1.0f };
			}

			continue;
		}

		if (op.name == "endrep")
		{
			if (--left[op.start] > 0)
			{
				pc = op.start;
			}

			continue;
		}

		float s[3][4] = { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
		float v[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		for (int i = 0; i < op.sources; i++)
		{
			read(op.src[i], s[i]);
		}

		if (op.name == "texldl" || op.name == "texld")
		{
			sample(op.sampler, s[0][0], s[0][1], v);
		}
		else if (op.name == "dp2add")
		{
			// the first two places of the first two numbers, multiplied pair by pair and added, plus the third number's one place (it is always one place, repeated)
			v[0] = v[1] = v[2] = v[3] = s[0][0] * s[1][0] + s[0][1] * s[1][1] + s[2][0];
		}
		else if (op.name == "nrm")
		{
			// a vector made one long. One of no length: times the largest number it is nothing still; times endless, no number at all
			float const lengthSquared = s[0][0] * s[0][0] + s[0][1] * s[0][1] + s[0][2] * s[0][2], scale = lengthSquared == 0.0f ? most : 1.0f / sqrtf(lengthSquared);

			for (int i = 0; i < 4; i++)
			{
				v[i] = s[0][i] * scale;
			}
		}
		else if (op.name == "mova")
		{
			// the address register takes whole numbers: the nearest one (a number that is none, or past any register there could be, counts as past the settings)
			for (int i = 0; i < 4; i++)
			{
				v[i] = (s[0][i] > -1.0e6f && s[0][i] < 1.0e6f) ? (float)lroundf(s[0][i]) : 1.0e6f;
			}
		}
		else if (op.name == "sincos")
		{
			v[0] = cosf(s[0][0]);
			v[1] = sinf(s[0][0]);
		}
		else if (op.name == "dsx" || op.name == "dsy")
		{
			static float const across[4] = { 0.5f, 0.05f, 0.1f, 0.0f }, down[4] = { 0.05f, 0.1f, 0.5f, 0.0f };   // (the stand-in said above)

			for (int i = 0; i < 4; i++)
			{
				v[i] = op.name == "dsx" ? across[i] : down[i];
			}
		}
		else if (op.name == "dp3" || op.name == "dp4")
		{
			float sum = s[0][0] * s[1][0] + s[0][1] * s[1][1] + s[0][2] * s[1][2];

			if (op.name == "dp4")
			{
				sum += s[0][3] * s[1][3];
			}

			v[0] = v[1] = v[2] = v[3] = sum;
		}
		else
		{
			for (int i = 0; i < 4; i++)
			{
				float const a = s[0][i], b = s[1][i], c = s[2][i];
				bool const aIsNone = ListingIsNone(a), bIsNone = ListingIsNone(b);
				// min and max: with a none among the two, the other number (or none, by the harder reading); the same whichever of the two it is
				float const none = std::numeric_limits<float>::quiet_NaN(), greater = (aIsNone || bIsNone) ? (noneSpreads ? none : (aIsNone ? b : a)) : (a >= b ? a : b),
					lesser = (aIsNone || bIsNone) ? (noneSpreads ? none : (aIsNone ? b : a)) : (a < b ? a : b);

				v[i] = op.name == "mov" ? a : op.name == "abs" ? fabsf(a) : op.name == "add" ? a + b : op.name == "sub" ? a - b : op.name == "mul" ? a * b
					: op.name == "mad" ? a * b + c : op.name == "max" ? greater
					: op.name == "min" ? lesser : op.name == "frc" ? a - floorf(a) : op.name == "rcp" ? (a == 0.0f ? most : 1.0f / a)
					: op.name == "rsq" ? (a == 0.0f ? most : 1.0f / sqrtf(fabsf(a))) : op.name == "pow" ? powf(fabsf(a), b) : op.name == "log" ? (a == 0.0f ? -most : log2f(fabsf(a))) : op.name == "exp" ? powf(2.0f, a)
					: op.name == "sge" ? ((!aIsNone && !bIsNone && a >= b) ? 1.0f : 0.0f) : op.name == "slt" ? ((!aIsNone && !bIsNone && a < b) ? 1.0f : 0.0f) : op.name == "cmp" ? ((!aIsNone && a >= 0.0f) ? b : c)
					: /* lrp */ a * (b - c) + c;
			}
		}

		ListingNumbers &out = r[op.dst.reg];

		for (int i = 0; i < 4; i++)
		{
			if (op.dst.writes[i])
			{
				out[(size_t)i] = op.saturate ? (ListingIsNone(v[i]) ? 0.0f : (v[i] < 0.0f ? 0.0f : (v[i] > 1.0f ? 1.0f : v[i]))) : v[i];
			}
		}
	}

	*registers = r;
	return true;
}

#endif
