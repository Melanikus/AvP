// gl_shader_preamble_test.cpp: EVERY GLSL SHADER IS GIVEN WHAT IT ASKS ITS LOADER FOR (added 2026-12-30 for the AvP port).
// The OpenGL renderer has two loaders: render_gl.cpp, for the game's effects, and render_gl_card.cpp, for the water, the rain, the waterfalls, the star globe and the look
// under the water. Each puts a text of its own in front of a shader's file: the version line, a few numbers (HalfPixel, SurfaceSize) and a few functions (FromDirect3D,
// AlphaTested). A shader that uses one its loader does not put there does not compile, and its effect is drawn plainly or not at all, with only a line in the log to say so.
// This reads the loaders' and the shaders' own files, with no card: for each shader each loader compiles, every name that ANY loader gives and the shader uses must be given by
// ITS loader, or be made by the shader itself. It knows the names the loaders give, not every name of the language: a plain mistake in a shader is the card's to find.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>

#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static std::string const kGl = "avpx/renderer/opengl/", kShaders = "avpx/shaders/glsl/";

// A file's whole text; empty, and a failed check, when it cannot be read
static std::string ReadAll(std::string const &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	if (!file || all.str().empty())
	{
		Check(false, path + " can be read");
	}

	return all.str();
}

// The text without its // and /* */ comments
static std::string NoComments(std::string const &text)
{
	std::string out;

	for (size_t i = 0; i < text.size(); i++)
	{
		if (text.compare(i, 2, "//") == 0)
		{
			i = text.find('\n', i);
		}
		else if (text.compare(i, 2, "/*") == 0)
		{
			i = text.find("*/", i + 2);
			i = i == std::string::npos ? i : i + 1;
		}

		if (i == std::string::npos)
		{
			break;
		}

		out += text[i];
	}

	return out;
}

// Every match's first group
static std::set<std::string> Found(std::string const &text, char const *pattern)
{
	std::regex const wanted(pattern);
	std::set<std::string> found;

	for (std::sregex_iterator one(text.begin(), text.end(), wanted), end; one != end; ++one)
	{
		found.insert((*one)[1].str());
	}

	return found;
}

// The numbers and the functions a GLSL text makes itself
static std::set<std::string> MadeBy(std::string const &glsl)
{
	std::set<std::string> made = Found(glsl, "\\buniform\\s+\\w+\\s+(\\w+)");
	std::set<std::string> const functions = Found(glsl, "\\b(?:float|vec[234]|mat[34]|int|bool|void)\\s+(\\w+)\\s*\\(");

	made.insert(functions.begin(), functions.end());
	return made;
}

// The GLSL a loader puts in front: the quoted lines of its `const char *const <name> =` as the card gets them, without the comments
static std::string QuotedText(std::string const &source, std::string const &name)
{
	size_t const start = source.find("const char *const " + name + " =");
	size_t const end = start == std::string::npos ? start : source.find("\"#line 1\\n\";", start);
	std::string text;

	if (end == std::string::npos)
	{
		return text;
	}

	std::istringstream lines(source.substr(start, end - start));

	for (std::string line; std::getline(lines, line);)
	{
		size_t const open = line.find('"'), close = line.rfind("\\n\"");

		if (open != std::string::npos && close != std::string::npos && close > open)
		{
			text += line.substr(open + 1, close - open - 1) + "\n";
		}
	}

	return NoComments(text);
}

// A shader's text with the files it takes in, and theirs: a name ending .glslh is in shaders/glsl/avpx/, any other is the HLSL's name, its twin in shaders/glsl/
static std::string WithIncludes(std::string const &path, int deep = 0)
{
	std::istringstream lines(NoComments(ReadAll(path)));
	std::string out;

	for (std::string line; std::getline(lines, line);)
	{
		size_t const word = line.find("#include \"");

		if (word == std::string::npos)
		{
			out += line + "\n";
			continue;
		}

		std::string const name = line.substr(word + 10, line.find('"', word + 10) - word - 10);
		bool const cards = name.size() > 6 && name.compare(name.size() - 6, 6, ".glslh") == 0;

		if (deep > 4)
		{
			Check(false, path + " takes in files more than five deep");
			break;
		}

		out += WithIncludes(cards ? kShaders + "avpx/" + name : kShaders + name + ".glsl", deep + 1);
	}

	return out;
}

int main()
{
	std::string const files = ReadAll(kGl + "render_gl.cpp"), card = ReadAll(kGl + "render_gl_card.cpp");
	std::string const filesVertex = QuotedText(files, "kVertexHelpers"), filesPixel = QuotedText(files, "kPixelHelpers");

	// What the card's loader hands the compiler for a pixel shader: the first loader's own text, or one it keeps itself
	bool const cardTakesTheFirsts = card.find("Compile(GL_FRAGMENT_SHADER, RenderGL_PixelHelpers(),") != std::string::npos;
	std::string const cardPixel = cardTakesTheFirsts ? filesPixel : QuotedText(card, "kPixelHelpers");

	Check(MadeBy(filesVertex).count("HalfPixel") == 1 && MadeBy(filesVertex).count("FromDirect3D") == 1, "the text before a vertex shader is found, with HalfPixel and FromDirect3D in it");
	Check(MadeBy(filesPixel).count("AlphaTested") == 1 && MadeBy(filesPixel).count("SurfaceSize") == 1, "the text before a pixel shader is found, with AlphaTested and SurfaceSize in it");
	Check(MadeBy(cardPixel).count("AlphaTested") == 1, "the card's text before a pixel shader is found, with AlphaTested in it");
	Check(card.find("Compile(GL_VERTEX_SHADER, RenderGL_VertexHelpers(),") != std::string::npos, "the card's text before a vertex shader is the first loader's");
	Check(card.find("RenderGL_SurfaceSize(") != std::string::npos, "the card's programs are sent the size of the surface drawn on, as SurfaceSize");

	std::set<std::string> given;

	for (std::string const &text : { filesVertex, filesPixel, cardPixel })
	{
		std::set<std::string> const some = MadeBy(text);
		given.insert(some.begin(), some.end());
	}

	// One shader a loader compiles: its file, and the text put in front of it
	struct Compiled
	{
		std::string loader, path;
		std::string const *before;
	};

	std::vector<Compiled> compiled;

	// The first loader is given names by the game, so every file of its folder is taken as one it compiles
	for (auto const &entry : std::filesystem::directory_iterator(kShaders))
	{
		std::string const name = entry.path().filename().string();

		if (name.find(".vsh.glsl") != std::string::npos || name.find(".psh.glsl") != std::string::npos)
		{
			compiled.push_back({ "render_gl.cpp", kShaders + name, name.find(".vsh.glsl") != std::string::npos ? &filesVertex : &filesPixel });
		}
	}

	size_t const byTheFirst = compiled.size();
	std::set<std::string> cardFiles;

	// The card's loader is asked by name, Make("<vertex>", "<pixel>", ...): either may be a choice of several
	for (auto const &entry : std::filesystem::directory_iterator(kGl))
	{
		if (entry.path().extension() != ".cpp")
		{
			continue;
		}

		std::string const source = NoComments(ReadAll(kGl + entry.path().filename().string()));
		std::regex const call("(?:\\.|->)Make\\(([^,]*\"[^,]*),([^,]*\"[^,]*),");

		for (std::sregex_iterator one(source.begin(), source.end(), call), end; one != end; ++one)
		{
			for (std::string const &name : Found((*one)[1].str(), "\"(\\w+)\""))
			{
				cardFiles.insert(kShaders + "avpx/" + name + ".vsh.glsl");
			}

			for (std::string const &name : Found((*one)[2].str(), "\"(\\w+)\""))
			{
				cardFiles.insert(kShaders + name + ".psh.glsl");
			}
		}
	}

	for (std::string const &path : cardFiles)
	{
		compiled.push_back({ "render_gl_card.cpp", path, path.find(".vsh.glsl") != std::string::npos ? &filesVertex : &cardPixel });
	}

	Check(byTheFirst > 0, "the first loader's shaders are found");
	Check(cardFiles.count(kShaders + "lightWater.psh.glsl") == 1 && cardFiles.count(kShaders + "lightWaterSun.psh.glsl") == 1 && cardFiles.count(kShaders + "avpx/rain.vsh.glsl") == 1, "the card's shaders are found, the lit water's and the rain's among them");

	for (auto const &entry : std::filesystem::directory_iterator(kShaders + "avpx"))
	{
		std::string const name = entry.path().filename().string();

		if (name.find(".vsh.glsl") != std::string::npos)
		{
			Check(cardFiles.count(kShaders + "avpx/" + name) == 1, "avpx/" + name + " is one the card's loader is asked for");
		}
	}

	for (Compiled const &one : compiled)
	{
		std::string const text = WithIncludes(one.path);
		std::set<std::string> has = MadeBy(*one.before);
		std::set<std::string> const own = MadeBy(text), words = Found(text, "\\b([A-Za-z_]\\w*)\\b");
		std::string lacks;

		has.insert(own.begin(), own.end());

		for (std::string const &name : given)
		{
			if (words.count(name) != 0 && has.count(name) == 0)
			{
				lacks += " " + name;
			}
		}

		Check(lacks.empty(), one.loader + " gives " + one.path + " what it asks for" + (lacks.empty() ? "" : ": NOT" + lacks));
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
