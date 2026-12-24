// The test that the game's code tells a number that is none (NaN) only by its bits, through real_numbers.h. Written 2026-12-24 by Melanikus for
// the AvP port.
//
// WHY. The game's release build uses the compiler's fast rules for fractions (/fp:fast, projects/windows/AvP.vcxproj). Under them the compiler may
// take it that no value is NaN: both the 32-bit and the 64-bit compiler make a number compared with itself, `x == x`, into "true", and isnan(),
// isfinite() and comparisons aren't promised to catch one. Measured 2026-12-24 with the game's flags: four water lookups guarded by `x == x` read
// past their maps when handed a NaN, and the 64-bit game took a saved game's sniper zoom that was no number as a good one. avpx/engine/maths/README.md
// says the rule (use real_numbers.h), and a rule nothing enforces isn't a rule (AVP Tao 2). So this reads every file of the game's code, with its
// comments and the insides of its strings taken out, and fails, naming the file and the line, on:
//   - a library NaN test: isnan, isfinite, isinf, _isnan, _finite, fpclassify, _fpclass;
//   - a number compared with itself: x == x, x != x, a.b == a.b, list[i] != list[i] (each side standing alone, so a - b == b is not one);
//   - a NaN written as a value: nan(), nanf(), nanl(), NAN, quiet_NaN, signaling_NaN, sqrt(-1);
// anywhere but avpx/engine/maths/real_numbers.h itself, which is where the game makes and tells them.
//
// WHAT IT CAN'T FIND: a comparison a NaN slips past (`!(x > 0)` on a float). No reading of the text tells a float from an int. Those are found by
// running the tests that feed a NaN with the game's own flags, at both widths: their .args carry /O2 /fp:fast, and the CI builds them at 32 and
// at 64 bits.
//
// HOW IT RUNS. run-units.sh (or tests/build.ps1) compiles this with tests/nan_guards_test.args; it gives back non-zero if a check failed. Its first
// checks run the reader on lines made up for it, one of each kind it must find and one of each thing it must let pass, so a reader that finds
// nothing fails; and every file it reads is counted, so a tree that moved fails instead of passing with nothing read.

#include <stdio.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

static int checksMade = 0;
static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksMade++;
	checksFailed += good ? 0 : 1;
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
}

static std::string RepositoryTop()
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	return tests == std::string::npos ? std::string() : path.substr(0, tests);
}

static std::string ReadFile(std::filesystem::path const &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	std::string text = all.str();
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

// The text with its comments taken out (// to the end of the line, /* to */) and the insides of its strings and characters made spaces, so a log
// line or a comment that names isnan doesn't count. Every line stays on its line, so the line numbers hold.
static std::string CodeOnly(std::string const &text)
{
	std::string out;
	out.reserve(text.size());
	size_t i = 0;

	while (i < text.size())
	{
		char const c = text[i];
		char const next = i + 1 < text.size() ? text[i + 1] : '\0';

		if (c == '/' && next == '/')
		{
			while (i < text.size() && text[i] != '\n')
			{
				i++;
			}
		}
		else if (c == '/' && next == '*')
		{
			i += 2;

			while (i < text.size() && !(text[i] == '*' && i + 1 < text.size() && text[i + 1] == '/'))
			{
				out += text[i] == '\n' ? '\n' : ' ';
				i++;
			}

			i += 2;
		}
		else if (c == '"' || c == '\'')
		{
			out += c;
			i++;

			while (i < text.size() && text[i] != c && text[i] != '\n')
			{
				if (text[i] == '\\' && i + 1 < text.size())
				{
					out += ' ';
					i++;
				}

				out += ' ';
				i++;
			}

			if (i < text.size() && text[i] == c)
			{
				out += c;
				i++;
			}
		}
		else
		{
			out += c;
			i++;
		}
	}

	return out;
}

static bool IsNameLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static size_t SkipSpacesForward(std::string const &line, size_t at)
{
	while (at < line.size() && (line[at] == ' ' || line[at] == '\t'))
	{
		at++;
	}

	return at;
}

// A side of a comparison standing alone, read backward from just before the operator: a name, then any number of .name, ->name and [...] after
// it. Empty when what is there isn't one. *startOut: where it starts
static std::string SideBefore(std::string const &line, size_t end, size_t *startOut)
{
	size_t at = end;

	while (at > 0 && (line[at - 1] == ' ' || line[at - 1] == '\t'))
	{
		at--;
	}

	size_t const last = at;

	while (at > 0)
	{
		char const c = line[at - 1];

		if (IsNameLetter(c) || c == '.')
		{
			at--;
		}
		else if (c == ']')
		{
			int depth = 0;

			while (at > 0)
			{
				char const d = line[at - 1];
				depth += d == ']' ? 1 : (d == '[' ? -1 : 0);
				at--;

				if (depth == 0)
				{
					break;
				}
			}
		}
		else if (c == '>' && at > 1 && line[at - 2] == '-')
		{
			at -= 2;
		}
		else
		{
			break;
		}
	}

	*startOut = at;
	std::string side = line.substr(at, last - at);
	return (!side.empty() && !(side[0] >= '0' && side[0] <= '9') && side[0] != '.') ? side : std::string();
}

// The same read forward from just after the operator. *endOut: where it ends
static std::string SideAfter(std::string const &line, size_t start, size_t *endOut)
{
	size_t at = SkipSpacesForward(line, start);
	size_t const first = at;

	while (at < line.size())
	{
		char const c = line[at];

		if (IsNameLetter(c) || c == '.')
		{
			at++;
		}
		else if (c == '[')
		{
			int depth = 0;

			while (at < line.size())
			{
				char const d = line[at];
				depth += d == '[' ? 1 : (d == ']' ? -1 : 0);
				at++;

				if (depth == 0)
				{
					break;
				}
			}
		}
		else if (c == '-' && at + 1 < line.size() && line[at + 1] == '>')
		{
			at += 2;
		}
		else
		{
			break;
		}
	}

	*endOut = at;
	std::string side = line.substr(first, at - first);
	return (!side.empty() && !(side[0] >= '0' && side[0] <= '9') && side[0] != '.') ? side : std::string();
}

// What ends an expression on the left of a side standing alone (nothing binds to it tighter than the comparison) and on its right
static bool EndsOnTheLeft(std::string const &line, size_t start)
{
	size_t at = start;

	while (at > 0 && (line[at - 1] == ' ' || line[at - 1] == '\t'))
	{
		at--;
	}

	if (at == 0)
	{
		return true;
	}

	char const c = line[at - 1];

	if (c == '(' || c == ',' || c == '!' || c == '?' || c == ':' || c == ';' || c == '{' || c == '=' || c == '&' || c == '|')
	{
		return true;
	}

	// a keyword before it: return x == x
	size_t word = at;

	while (word > 0 && IsNameLetter(line[word - 1]))
	{
		word--;
	}

	return line.substr(word, at - word) == "return";
}

static bool EndsOnTheRight(std::string const &line, size_t end)
{
	size_t const at = SkipSpacesForward(line, end);

	if (at >= line.size())
	{
		return true;
	}

	char const c = line[at];
	return c == ')' || c == ',' || c == ';' || c == '?' || c == ':' || c == '&' || c == '|' || c == '}';
}

// What is wrong on one line of code (comments and strings already out): the first thing found, or empty
static std::string WhatIsWrong(std::string const &line)
{
	static char const *const libraryTests[] = { "isnan", "isfinite", "isinf", "_isnan", "_isnanf", "_finite", "_finitef", "fpclassify", "_fpclass" };
	static char const *const madeValues[] = { "nan", "nanf", "nanl" };

	// names, one at a time, with what follows them
	for (size_t i = 0; i < line.size();)
	{
		if (!IsNameLetter(line[i]) || (i > 0 && IsNameLetter(line[i - 1])))
		{
			i++;
			continue;
		}

		size_t end = i;

		while (end < line.size() && IsNameLetter(line[end]))
		{
			end++;
		}

		std::string const name = line.substr(i, end - i);
		size_t const after = SkipSpacesForward(line, end);
		bool const called = after < line.size() && line[after] == '(';

		for (char const *test : libraryTests)
		{
			if (called && name == test)
			{
				return "a library NaN test, " + name + "()";
			}
		}

		for (char const *made : madeValues)
		{
			if (called && name == made)
			{
				return "a NaN written as a value, " + name + "()";
			}
		}

		if (name == "NAN" || name == "quiet_NaN" || name == "signaling_NaN")
		{
			return "a NaN written as a value, " + name;
		}

		if (called && (name == "sqrt" || name == "sqrtf"))
		{
			size_t const inside = SkipSpacesForward(line, after + 1);

			if (inside + 1 < line.size() && line[inside] == '-' && line[SkipSpacesForward(line, inside + 1)] == '1')
			{
				return "a NaN written as a value, " + name + "(-1)";
			}
		}

		i = end;
	}

	// a number compared with itself
	for (size_t i = 0; i + 1 < line.size(); i++)
	{
		bool const equals = line[i] == '=' && line[i + 1] == '=' && (i == 0 || (line[i - 1] != '=' && line[i - 1] != '!' && line[i - 1] != '<' && line[i - 1] != '>'));
		bool const differs = line[i] == '!' && line[i + 1] == '=';

		if (!equals && !differs)
		{
			continue;
		}

		size_t start = 0, end = 0;
		std::string const left = SideBefore(line, i, &start), right = SideAfter(line, i + 2, &end);

		if (!left.empty() && left == right && EndsOnTheLeft(line, start) && EndsOnTheRight(line, end))
		{
			return "a number compared with itself, " + left + (equals ? " == " : " != ") + right;
		}
	}

	return std::string();
}

// The reader on lines made up for it: each thing it must find, and each it must let pass
static void TestTheReader()
{
	puts("the reader, on lines made up for it");
	char const *const found[] = {
		"if (isnan(x))", "return std::isfinite(v) ? v : 0;", "if (!(a == a) || !(b == b))", "return (light == light) ? 1.0 : 0.0;", "if (x != x) return;",
		"ok = p->depth == p->depth;", "if (!(list[i] == list[i]))", "v = nanf(\"\");", "float const n = NAN;", "x = std::numeric_limits<float>::quiet_NaN();",
		"y = sqrtf(-1.0f);", "if (_isnan(d))", "c = fpclassify(f);" };
	char const *const passed[] = {
		"if (IsNaN(x))", "if (x == y)", "return a - b == b;", "if (count == countAfter)", "LogString(\"isnan(x) is not trusted\");", "x = myNAN;",
		"isnan_like(x);", "if (a == a2)", "if (x >= x0 && x <= x1)", "x = sqrtf(1.0f);", "if (rows[i] == rows[j])", "p == q->next;" };

	for (char const *line : found)
	{
		std::string const what = WhatIsWrong(CodeOnly(line));
		Check(!what.empty(), std::string("found in \"") + line + "\": " + (what.empty() ? "nothing" : what));
	}

	for (char const *line : passed)
	{
		std::string const what = WhatIsWrong(CodeOnly(line));
		Check(what.empty(), std::string("let pass: \"") + line + "\"" + (what.empty() ? "" : ": it said " + what));
	}

	Check(WhatIsWrong(CodeOnly("x = 1; // a comment saying x == x and isnan(x)")).empty(), "a comment that names them is let pass");
	Check(WhatIsWrong(CodeOnly("/* isnan(x) */ y = 2;")).empty(), "and so is one between /* and */");
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	TestTheReader();

	puts("the game's code");
	std::filesystem::path const top = std::filesystem::path(RepositoryTop()) / "avpx";
	std::error_code error;
	int files = 0;
	bool sawTheSniper = false, sawTheNumbers = false;
	std::vector<std::filesystem::path> paths;

	for (std::filesystem::recursive_directory_iterator it(top, error), done; !error && it != done; it.increment(error))
	{
		std::filesystem::path const &path = it->path();
		std::string const kind = path.extension().string();

		if (it->is_regular_file() && (kind == ".c" || kind == ".cpp" || kind == ".h" || kind == ".hpp" || kind == ".inl"))
		{
			paths.push_back(path);
		}
	}

	std::sort(paths.begin(), paths.end());
	int wrong = 0;

	for (std::filesystem::path const &path : paths)
	{
		std::string const name = std::filesystem::relative(path, std::filesystem::path(RepositoryTop())).generic_string();
		files++;
		sawTheSniper = sawTheSniper || name == "avpx/game/weapons/weapon_sniper_sums.h";

		if (name == "avpx/engine/maths/real_numbers.h")
		{
			sawTheNumbers = true;
			continue;   // where the game makes and tells them
		}

		std::istringstream lines(CodeOnly(ReadFile(path)));
		std::string line;
		int number = 0;

		while (std::getline(lines, line))
		{
			number++;
			std::string const what = WhatIsWrong(line);

			if (!what.empty())
			{
				wrong++;
				Check(false, name + ":" + std::to_string(number) + ": " + what + " (real_numbers.h tells it by its bits)");
			}
		}
	}

	// (973 files of the game's code were tracked when this was written, 2026-12-24: a tree that moved or emptied reads far fewer)
	Check(!error && files > 900 && sawTheSniper && sawTheNumbers, "the game's code was read: " + std::to_string(files) + " files, real_numbers.h and weapon_sniper_sums.h among them");
	Check(wrong == 0, "no NaN told any other way than by its bits, in " + std::to_string(files) + " files");

	printf("\n%d checks, %d failed\n", checksMade, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
