// A test of a released game's side of the test build for a sandboxed host (sandboxed_host.h). Written 2026-12-04 for the AvP port.
//
// WHAT IT IS FOR
//
// Before the game sends anything to a relay server's list, it tells Windows not to fetch anything while the server's certificate is
// read, and where neither setting for that can be set, it sends nothing at all (relay_list.cpp, CallChecked). Only a test build made by
// hand for a sandboxed host goes on there, in a Hudson run alone. This test is compiled as a released game is, without that build's
// define, and checks:
//   - THE ANSWER: a released game never goes on, in a Hudson run or out of one, and holds none of that build's words.
//   - ONE NAME: the game's code (3dc, win32) names the define once, in sandboxed_host.h, and the mark that starts that build's words
//     once, in the same #if half; no file but sandboxed_host.h and relay_list.cpp names any of the header's names.
//   - ONE CALL: relay_list.cpp asks it in one place, where neither setting could be set, and gives the call up there, as before, when
//     the answer is no.
//   - THE PROJECT: AvP.vcxproj makes the define only in its one group for the property, and names neither anywhere else.
//   - NO WORKFLOW, NO TOOL: no workflow, no tool and no other MSBuild file names the define or the property, in any capitals, a .user
//     file included (MSBuild reads one beside a project by itself), so no build GitHub makes, released or not, is that test build.
// tests/sandboxed_host_build_test.cpp is that build's side.
//
// None of the game runs here but sandboxed_host.h, a header alone: the rest reads the game's source (/FC makes __FILE__ the whole path
// of this file, which is how the source is found).
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdio.h>
#include <string>
#include <system_error>
#include "sandboxed_host.h"

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
	checksFailed += good ? 0 : 1;
}

// The names are put together here, so a search for them finds only the files that really use them
static std::string const kDefine = std::string("AVPX_") + "SANDBOXED_HOST";
static std::string const kProperty = std::string("Avpx") + "SandboxedHost";
static std::string const kMark = std::string("AVPX-SANDBOXED-") + "HOST-TEST-BUILD";

// ---- Reading the source

// The top of the repository: the folder above tests/, from this file's own whole path
static std::filesystem::path Top()
{
	return std::filesystem::path(__FILE__).parent_path().parent_path();
}

// A file's text with its line ends as \n alone, or nothing if it can't be read
static std::string ReadFile(const std::filesystem::path &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	std::string plain;

	for (char c : all.str())
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static std::string ReadSourceFile(const char *name)
{
	return ReadFile(Top() / name);
}

static bool Has(const std::string &text, const std::string &what)
{
	return text.find(what) != std::string::npos;
}

static int CountOf(const std::string &text, const std::string &what)
{
	int count = 0;

	for (std::string::size_type at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

static std::string Lower(std::string text)
{
	for (char &c : text)
	{
		c = (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
	}

	return text;
}

static std::string Relative(const std::filesystem::path &path)
{
	return std::filesystem::relative(path, Top()).generic_string();
}

// ---- The checks

static void TheAnswer()
{
	Check(!SandboxedHost_GoesOnWithoutTheNoChainSettings(true),
		"THE ANSWER: a released game's Hudson run doesn't go on without the no-chain settings");
	Check(!SandboxedHost_GoesOnWithoutTheNoChainSettings(false), "THE ANSWER: nor does any other run of it");
	Check(!kSandboxedHost_ThisBuildIsOne && kSandboxedHost_Words[0] == 0, "THE ANSWER: and it holds none of the test build's words");
}

static void OneName()
{
	int looked = 0;
	int defines = 0;
	int marks = 0;
	std::string definesIn;
	std::string marksIn;
	std::string namesIn;

	for (const char *folder : { "3dc", "win32" })
	{
		for (const auto &entry : std::filesystem::recursive_directory_iterator(Top() / folder))
		{
			std::string const extension = Lower(entry.path().extension().string());

			if (!entry.is_regular_file() || (extension != ".c" && extension != ".cpp" && extension != ".h" && extension != ".hpp" &&
				extension != ".inl"))
			{
				continue;
			}

			looked++;
			std::string const text = Lower(ReadFile(entry.path()));
			std::string const relative = Relative(entry.path());
			int const defineHere = CountOf(text, Lower(kDefine));
			int const markHere = CountOf(text, Lower(kMark));

			if (defineHere > 0)
			{
				defines += defineHere;
				definesIn += (definesIn.empty() ? "" : ", ") + relative;
			}

			if (markHere > 0)
			{
				marks += markHere;
				marksIn += (marksIn.empty() ? "" : ", ") + relative;
			}

			if (Has(text, "sandboxedhost_") && relative != "3dc/sandboxed_host.h" && relative != "3dc/relay_list.cpp")
			{
				namesIn += (namesIn.empty() ? "" : ", ") + relative;
			}
		}
	}

	Check(looked > 100, "ONE NAME: the game's code was found and read (" + std::to_string(looked) + " files)");
	Check(defines == 1 && definesIn == "3dc/sandboxed_host.h", "ONE NAME: the game's code names the test build's define once, in "
		"sandboxed_host.h (named " + std::to_string(defines) + " times, in: " + definesIn + ")");
	Check(marks == 1 && marksIn == "3dc/sandboxed_host.h", "ONE NAME: and the mark that starts its words once, in the same file (named " +
		std::to_string(marks) + " times, in: " + marksIn + ")");
	Check(namesIn.empty(), "ONE NAME: no file but sandboxed_host.h and relay_list.cpp names the header's names (named in: " + namesIn + ")");

	// The define and the words are in the #if half alone, with nothing else between it and the #else half, a released game's, which
	// says no and holds no words
	std::string const header = ReadSourceFile("3dc/sandboxed_host.h");
	std::string const ifHalf = "#if defined(" + kDefine + ")\nconstexpr bool kSandboxedHost_ThisBuildIsOne = true;\n"
		"constexpr char kSandboxedHost_Words[] = \"" + kMark + ": ";
	std::string const elseHalf = "\n#else\nconstexpr bool kSandboxedHost_ThisBuildIsOne = false;\n"
		"constexpr char kSandboxedHost_Words[] = \"\";\n#endif\n";
	std::string::size_type const ifAt = header.find(ifHalf);
	std::string::size_type const elseAt = header.find(elseHalf);
	Check(CountOf(header, ifHalf) == 1 && CountOf(header, elseHalf) == 1 && ifAt < elseAt && header.find('#', ifAt + 1) == elseAt + 1,
		"ONE NAME: only the #if half of sandboxed_host.h, the test build's, says yes and holds the words; the #else half says no and holds none");
	Check(Has(header, "inline bool SandboxedHost_GoesOnWithoutTheNoChainSettings(bool hudsonRunIsOn)\n{\n"
		"\treturn kSandboxedHost_ThisBuildIsOne && hudsonRunIsOn;\n}\n"), "ONE NAME: it goes on only in such a build, and only in a Hudson run");
}

static void OneCall()
{
	std::string const relay = ReadSourceFile("3dc/relay_list.cpp");
	Check(relay.size() > 50000, "ONE CALL: relay_list.cpp was found and read");

	// Where neither no-chain setting could be set: the call is given up as before, unless the answer is yes. The two pieces may have
	// comment lines between them, and nothing else.
	std::string const refused = "\t\tif (!noChain)\n\t\t{\n\t\t\tif (!SandboxedHost_GoesOnWithoutTheNoChainSettings(HudsonRunIsOn))\n\t\t\t{\n"
		"\t\t\t\tCloseAll(NULL, NULL, session);\n\t\t\t\ta.why = kNoChainOff;\n\t\t\t\treturn a;\n\t\t\t}\n";
	std::string const said = "\t\t\tstatic LONG saidSo = 0;\n\n\t\t\tif (InterlockedExchange(&saidSo, 1) == 0)\n\t\t\t{\n"
		"\t\t\t\tTell(s, kSandboxedHost_Words);\n\t\t\t}\n\t\t}\n\n\t\tHINTERNET connection = WinHttpConnect(";
	std::string::size_type const refusedAt = relay.find(refused);
	std::string::size_type const saidAt = relay.find(said);
	bool const both = CountOf(relay, refused) == 1 && CountOf(relay, said) == 1 && refusedAt < saidAt;
	std::string between = both ? relay.substr(refusedAt + refused.size(), saidAt - refusedAt - refused.size()) : std::string("missing");
	std::stringstream lines(between);
	std::string line;
	std::string notComment;

	while (std::getline(lines, line))
	{
		if (!line.empty() && line.rfind("\t\t\t// ", 0) != 0)
		{
			notComment += line;
		}
	}

	Check(both && notComment.empty(), "ONE CALL: where neither no-chain setting could be set, the call is given up with the list's own words "
		"unless the test build's answer is yes; then it goes on, and says so once a run, through the list's news");
	Check(CountOf(Lower(relay), "sandboxedhost_") == 2 && CountOf(relay, "#include \"sandboxed_host.h\"") == 1,
		"ONE CALL: relay_list.cpp asks it nowhere else, and reads nothing else of it but the words");
	Check(CountOf(relay, "a.why = kNoChainOff;") == 1, "ONE CALL: the list's own words for it are given in that one place");
}

static void TheProject()
{
	// The project makes the define in its one group, only for the property, and names neither anywhere else, in any capitals (comments
	// included, so its own note mustn't name them)
	std::string const project = ReadSourceFile("win32/VS2026/AvP.vcxproj");
	std::string const group = "<ItemDefinitionGroup Condition=\"'$(" + kProperty + ")'=='1'\">\n    <ClCompile>\n      "
		"<PreprocessorDefinitions>" + kDefine + ";%(PreprocessorDefinitions)</PreprocessorDefinitions>\n    </ClCompile>\n  "
		"</ItemDefinitionGroup>\n";
	Check(CountOf(project, group) == 1 && CountOf(Lower(project), Lower(kDefine)) == 1 && CountOf(Lower(project), Lower(kProperty)) == 1,
		"THE PROJECT: AvP.vcxproj makes the define only in its one group for the property, and names neither anywhere else");
}

static void NoWorkflowNoTool()
{
	// No workflow, no tool and no other MSBuild file names either, in any capitals: MSBuild takes an environment variable as the property
	// of the same name, whatever its capitals. The files tools/check-online-play.ps1 reads for online play's property (rule O):
	// everything in .github and tools, and every .props, .targets, .rsp, .vcxproj, .sln and Directory.Build file anywhere, the project
	// itself left out, as it was read above; and every .user file too, which MSBuild reads beside a project by itself.
	int looked = 0;
	std::string naming;
	std::error_code walking;

	for (auto entry = std::filesystem::recursive_directory_iterator(Top(), std::filesystem::directory_options::skip_permission_denied, walking);
		!walking && entry != std::filesystem::recursive_directory_iterator(); entry.increment(walking))
	{
		std::string const name = entry->path().filename().string();

		if (entry->is_directory() && (name == ".git" || name == "vcpkg_installed"))
		{
			entry.disable_recursion_pending();   // the history, and the libraries a build fetched: none of it is this repository's own
			continue;
		}

		if (!entry->is_regular_file())
		{
			continue;
		}

		std::string const relative = Relative(entry->path());
		std::string const extension = Lower(entry->path().extension().string());
		bool const buildFolder = relative.rfind(".github/", 0) == 0 || relative.rfind("tools/", 0) == 0;
		bool const buildFile = extension == ".props" || extension == ".targets" || extension == ".rsp" || extension == ".vcxproj" ||
			extension == ".sln" || extension == ".user" || name.rfind("Directory.Build.", 0) == 0;

		if ((!buildFolder && !buildFile) || relative == "win32/VS2026/AvP.vcxproj")
		{
			continue;
		}

		looked++;
		std::string const text = Lower(ReadFile(entry->path()));

		if (Has(text, Lower(kDefine)) || Has(text, Lower(kProperty)))
		{
			naming += (naming.empty() ? "" : ", ") + relative;
		}
	}

	Check(!walking && looked > 20, "NO WORKFLOW, NO TOOL: the workflows, the tools and the MSBuild files were found and read (" +
		std::to_string(looked) + " files)");
	Check(naming.empty(), "NO WORKFLOW, NO TOOL: none names the define or the property, so no build GitHub makes, released or not, is the "
		"test build (named in: " + naming + ")");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // every line out at once, so a test that stops still shows how far it got
	puts("A released game's side of the test build for a sandboxed host");

	TheAnswer();
	OneName();
	OneCall();
	TheProject();
	NoWorkflowNoTool();

	if (checksFailed > 0)
	{
		printf("%d check%s FAILED\n", checksFailed, checksFailed == 1 ? "" : "s");
		return 1;
	}

	printf("Every check passed\n");
	return 0;
}
