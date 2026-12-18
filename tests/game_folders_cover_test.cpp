// Every file the game is built from is read by the three checks that read the game's code as text. Written 2026-12-18 for the AvP port.
//
// WHY. tools/game-folders.txt says where the game's own code is, for tools/check-hudson-asleep.ps1, tools/check-online-play.ps1 and
// tools/check-new-functions.ps1 (each finds its lines by its own name: hudson-asleep, online-play, new-functions). A check passes on what it
// doesn't read, so a file of the game outside that list is a file no check looks at, and nothing would say so. The build files say what the game
// is really built from. This test reads both and holds them together, on Windows and on Linux:
//
// (a) THE LIST COVERS THE BUILD. Every code file the game is built from lies under each check's lines, with an ending that check reads:
//     - the files projects/windows/AvP.vcxproj and projects/windows/AvPGL.vcxproj compile (ClCompile) and list as headers (ClInclude): the
//       Windows game, drawn with Direct3D and with OpenGL,
//     - every file of every list in cmake/avp_sources.cmake: the Linux game,
//     - and every file of this repository those files #include, and the files those include, all the way down (HOW AN INCLUDE IS FOUND, below).
//     The endings: hudson-asleep and online-play read .c .cc .cpp .cxx .h .hpp .inl, and new-functions reads .c .cc .cpp .h .hpp .inl. So a .cxx
//     file is read by the first two and not by new-functions, and is refused here, with that said. Capitals don't count in an ending (the checks
//     match endings that way too).
// (b) THE GAME INCLUDES ONLY CODE FILES. In every code file under the list's lines and every file of (a), each #include names a file the checks
//     can place. An include by a macro (#include SOME_NAME) is refused: which file it reads is only settled when the game is built. An include in
//     quotes must end with an ending all three checks read (.c .cc .cpp .h .hpp .inl), and so must any include that reaches a file of this
//     repository. An include in <...> that reaches a file of this repository is counted, and the count is printed.
//
// THE ONE EXCEPTION, AND IT IS TEMPORARY. hudson-asleep and online-play don't read avpx/platform/linux yet, apart from the two single files the
// list names for them (it is the Linux game's own folder; new-functions reads all of it). Reading the rest is owed to both checks, and comes with
// the change that makes them read it. Then that folder goes into their lines of tools/game-folders.txt, and kTemporaryException (below) is
// deleted in the same change: this test fails while the exception is still here and no longer used. Until then, a file of the build that those
// two checks don't read is let through only if it is under avpx/platform/linux, and the test prints how many there are. The count is printed,
// never written down here, so the exception can't grow in silence, and it can't hide a file of any other folder.
//
// HOW AN INCLUDE IS FOUND. The way the compilers look for it, widened so that nothing either of them could find is missed:
// - in every folder the build files name for includes (AdditionalIncludeDirectories in the projects, target_include_directories in CMakeLists.txt),
// - in the folder of the file that includes it, and in the folder of every other file reached so far (Microsoft's compiler also looks in the
//   folders of the files that included that one),
// - a name in "..." and one in <...> are looked for the same way, and capitals don't count, as on Windows.
// A name found in none of them is not a file of this repository: a system's header (windows.h, stdio.h), a library's, or a file the build makes
// (shader_built_in_data.h). It holds none of our code, and is only counted.
//
// WHAT IS NOT THE GAME'S CODE, named here so that nothing is left out in silence:
// - The libraries: files under dependencies/ (our copies of other people's code, built from source) and vcpkg_installed/ (what vcpkg builds from
//   vcpkg.json and vcpkg-overlay-ports/). Their includes are followed too, but the three checks don't read them: the library scans do.
// - The include folders made from the build's settings, which hold no file of ours and are not searched: $(IntDir) (the Windows build's own
//   folder, where it writes shader_built_in_data.h from avpx/shaders/hlsl), $(VcpkgInstalledDir) (vcpkg_installed/, the libraries vcpkg builds, such
//   as D3DX's headers: the project must set it there), ${AVP_OPENAL_INCLUDE} (OpenAL's headers, from its pinned source) and ${AVP_THIRD_PARTY_INCLUDE}
//   (the other libraries' headers). A folder made from any other setting is refused, until it is named here.
// - What vcpkg's own step reads to build the libraries (the projects' _ZVcpkgInstallManifestDependenciesInputs items, which must be in
//   vcpkg-overlay-ports/ or vcpkg-overlay-triplets/).
// - The projects' resource script (ResourceCompile: avpx/platform/windows/AvP.rc, the icon and the version words, not code). Its includes are followed.
// - The shaders (the projects' None and BakeShaderSource items): shader code, which the three checks don't read.
// - The libraries' own projects that the Windows projects build (ProjectReference), which must be under dependencies/.
// A build file with anything else this test doesn't know (another kind of item, a forced include, a folder made from another setting, a path of the
// game's folders in CMakeLists.txt outside an include-folder list) is refused, until it is named here.
//
// REFUSES, NEVER SKIPS. A line of tools/game-folders.txt it can't read, a build file it can't open, a path it can't place, and a link (to a file or
// to a folder: a link could take the reading out of the repository) are each a failure, with the line. The list is read by the same rules, and
// refused with the same words, as tools/game-folders.ps1, and the rows at the end of main() give this reader the same bad lists tests/release-test.ps1
// gives that one ("tools/game-folders.txt: the folders"), so the two readers can't drift apart. Hidden files and folders, and names that start with
// a dot, are read like any other: std::filesystem lists them all, and a row below proves it.
//
// HOW IT RUNS. tests/build.ps1 (Windows) and tests/build-linux.sh (Linux) build it from tests/game_folders_cover_test.args and run it from the top of
// the repository. It reads the repository beside it (/FC makes __FILE__ this file's whole path), and it makes small repositories of its own for the
// rows, in the system's folder for temporary files, deleted after each row. It gives back a non-zero result if any check failed.

#include <ctype.h>
#include <stdio.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
// Two of Windows' own calls, said here the way windows.h says them, so that this test doesn't need windows.h (every_test.h does the same for
// SetErrorMode). The number 2 is FILE_ATTRIBUTE_HIDDEN, the Hidden mark.
extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
extern "C" __declspec(dllimport) int __stdcall SetFileAttributesW(wchar_t const *name, unsigned long attributes);
static unsigned long ProcessNumber() { return GetCurrentProcessId(); }
#else
#include <unistd.h>
static unsigned long ProcessNumber() { return (unsigned long)getpid(); }
#endif

namespace fs = std::filesystem;

static std::string::size_type const npos = std::string::npos;

static int checksFailed = 0;
static int checksRun = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// The top of the repository. /FC in this test's settings makes __FILE__ the whole path of this file.
static fs::path Top()
{
	return fs::path(__FILE__).parent_path().parent_path();
}

// --- Small helpers on text ---

static bool StartsWith(std::string const &text, std::string const &start)
{
	return text.compare(0, start.size(), start) == 0;
}

static bool EndsWith(std::string const &text, std::string const &end)
{
	return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

static std::string Lower(std::string text)
{
	for (char &c : text)
	{
		if (c >= 'A' && c <= 'Z')
		{
			c = (char)(c - 'A' + 'a');
		}
	}

	return text;
}

// The pieces of text between each `mark`, empty ones too ("a,,b" is three pieces, "" is one), the way .NET's String.Split gives them, which
// tools/game-folders.ps1 uses
static std::vector<std::string> Split(std::string const &text, char mark)
{
	std::vector<std::string> pieces(1);

	for (char c : text)
	{
		if (c == mark)
		{
			pieces.emplace_back();
		}
		else
		{
			pieces.back() += c;
		}
	}

	return pieces;
}

static std::string Trimmed(std::string const &text)
{
	std::string::size_type const first = text.find_first_not_of(" \t\r\n");

	if (first == npos)
	{
		return "";
	}

	return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

// The number of the line that holds the byte at `at`, counted from 1
static std::string LineOf(std::string const &text, std::string::size_type at)
{
	return std::to_string(1 + std::count(text.begin(), text.begin() + (std::ptrdiff_t)std::min(at, text.size()), '\n'));
}

// The folder part of a path from the top ("" for a file at the top)
static std::string FolderOf(std::string const &path)
{
	std::string::size_type const slash = path.rfind('/');
	return slash == npos ? "" : path.substr(0, slash);
}

// The ending of a file's name, in small letters, with its dot (".cpp"), or "" if it has none. A name that is only an ending (".cpp") has that
// ending, as .NET's Path.GetExtension says, which the checks use.
static std::string EndingOf(std::string const &path)
{
	std::string const name = path.substr(path.rfind('/') == npos ? 0 : path.rfind('/') + 1);
	std::string::size_type const dot = name.rfind('.');
	return dot == npos ? "" : Lower(name.substr(dot));
}

// The endings every one of the three checks reads, and the one only hudson-asleep and online-play read
static bool CodeForAll(std::string const &ending)
{
	return ending == ".c" || ending == ".cc" || ending == ".cpp" || ending == ".h" || ending == ".hpp" || ending == ".inl";
}

static bool CodeForSome(std::string const &ending)
{
	return CodeForAll(ending) || ending == ".cxx";
}

static bool ReadByCheck(std::string const &check, std::string const &ending)
{
	return CodeForAll(ending) || (ending == ".cxx" && check != "new-functions");
}

// Whether `path` is `entry` or lies under it. Both are paths from the top with forward slashes, and capitals count: a line of the list in other
// capitals is refused on Linux by the checks themselves ("isn't there"), so it is no cover here either.
static bool Under(std::string const &path, std::string const &entry)
{
	return path == entry || StartsWith(path, entry + "/");
}

static bool UnderAny(std::string const &path, std::vector<std::string> const &entries)
{
	for (std::string const &entry : entries)
	{
		if (Under(path, entry))
		{
			return true;
		}
	}

	return false;
}

// The bytes of a file, or false if it can't be opened
static bool ReadAll(fs::path const &path, std::string &bytes)
{
	std::ifstream file(path, std::ios::binary);

	if (!file)
	{
		return false;
	}

	std::ostringstream all;
	all << file.rdbuf();
	bytes = all.str();
	return !file.bad();
}

// --- tools/game-folders.txt, read as tools/game-folders.ps1 reads it ---

static char const *const kListFile = "tools/game-folders.txt";

// The three checks this test holds to the build, and every name the list may hold (input-file-size is a test's own name; no check reads its lines)
static char const *const kChecks[] = { "hudson-asleep", "online-play", "new-functions" };
static char const *const kNamesInTheList[] = { "hudson-asleep", "online-play", "new-functions", "input-file-size" };

// THE TEMPORARY EXCEPTION (the top of this file says why, and when it goes): the one folder where a file of the build may lie outside the lines of
// hudson-asleep and online-play
static char const *const kTemporaryException = "avpx/platform/linux";

// A path as the list allows one: parts of letters, digits and _ . - between /, none starting with a dot or a -. The same as game-folders.ps1's
// \A[A-Za-z0-9_][A-Za-z0-9_.-]*(/[A-Za-z0-9_][A-Za-z0-9_.-]*)*\z
static bool PlainPath(std::string const &path)
{
	bool partStarts = true;

	for (char c : path)
	{
		bool const word = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';

		if (partStarts)
		{
			if (!word)
			{
				return false;
			}

			partStarts = false;
		}
		else if (c == '/')
		{
			partStarts = true;
		}
		else if (!word && c != '.' && c != '-')
		{
			return false;
		}
	}

	return !partStarts;
}

// The lines of one check, from the bytes of the list: game-folders.ps1's Get-GameFoldersOf, rule for rule and in its words. False, with the
// reason in `why`, for a list that can't be believed.
static bool GameFoldersOf(std::string const &bytes, std::string const &check, std::vector<std::string> &entries, std::string &why)
{
	std::string const file = kListFile;
	entries.clear();

	if (bytes.empty())
	{
		why = file + " is empty: nothing says where the game's code is, so " + check + " would read none of it";
		return false;
	}

	for (std::string::size_type i = 0; i < bytes.size(); i++)
	{
		unsigned char const b = (unsigned char)bytes[i];

		if (b != 9 && b != 10 && (b < 32 || b > 126))
		{
			char hex[8];
			snprintf(hex, sizeof hex, "0x%02X", b);
			why = file + " byte " + std::to_string(i + 1) + " is " + hex + ", not plain ASCII (a letter, a digit, a mark, a space, a tab or a line feed): the file is plain text with line feeds for line ends";
			return false;
		}
	}

	if (bytes.back() != '\n')
	{
		why = file + " does not end with a line feed";
		return false;
	}

	std::vector<std::string> const lines = Split(bytes.substr(0, bytes.size() - 1), '\n');
	std::set<std::string> seen;   // the lines' paths in small letters: two that differ only in capitals are the same path

	for (std::size_t n = 0; n < lines.size(); n++)
	{
		std::string const &line = lines[n];
		std::string const number = std::to_string(n + 1);

		if (line.empty() || line[0] == '#')
		{
			continue;
		}

		std::vector<std::string> const columns = Split(line, '\t');

		if (columns.size() != 2)
		{
			why = file + " line " + number + " isn't 'a folder or a file, a tab, the names of the checks that read it'";
			return false;
		}

		std::string const &entry = columns[0];

		if (!PlainPath(entry))
		{
			why = file + " line " + number + " names '" + entry + "', which isn't a plain path (parts of letters, digits, _ . - between /, none starting with a dot)";
			return false;
		}

		std::set<std::string> named;

		for (std::string const &name : Split(columns[1], ' '))
		{
			if (std::find(std::begin(kNamesInTheList), std::end(kNamesInTheList), name) == std::end(kNamesInTheList))
			{
				why = file + " line " + number + " names the check '" + name + "' (one space between the names), and there are only hudson-asleep, online-play, new-functions, input-file-size";
				return false;
			}

			if (!named.insert(name).second)
			{
				why = file + " line " + number + " names the check '" + name + "' twice";
				return false;
			}
		}

		if (!seen.insert(Lower(entry)).second)
		{
			why = file + " line " + number + " names '" + entry + "' a second time (or a path that differs from one above only in capitals)";
			return false;
		}

		if (named.count(check) != 0)
		{
			entries.push_back(entry);
		}
	}

	if (entries.empty())
	{
		why = file + " names nothing for " + check + ", so it would read none of the game's code";
		return false;
	}

	for (std::string const &outer : entries)
	{
		for (std::string const &inner : entries)
		{
			if (StartsWith(inner, outer + "/"))
			{
				why = file + " names '" + inner + "' for " + check + ", which is inside '" + outer + "', also named: its code would be read twice";
				return false;
			}
		}
	}

	return true;
}

// --- The repository on disk: its folders listed once each, capitals not counting, and every refusal said once ---

struct Listed
{
	std::string name;        // as it is on disk
	fs::file_type type;      // regular, directory, or anything else (a link, a junction, a device), which this test refuses to read through
};

struct Repository
{
	fs::path top;
	std::vector<std::string> refusals;
	std::set<std::string> said;
	std::map<std::string, std::map<std::string, std::vector<Listed>>> listings;   // a folder (from the top, "" is the top) -> a name in small letters -> the names it is on disk
	std::map<std::string, std::vector<std::string>> foundBefore;

	explicit Repository(fs::path const &where) : top(where) {}

	void Refuse(std::string const &why)
	{
		if (said.insert(why).second)
		{
			refusals.push_back(why);
		}
	}

	// What a folder holds, read from the disk once. Every name is listed, hidden ones and those that start with a dot too.
	std::map<std::string, std::vector<Listed>> const &List(std::string const &folder)
	{
		auto const known = listings.find(folder);

		if (known != listings.end())
		{
			return known->second;
		}

		std::map<std::string, std::vector<Listed>> &listing = listings[folder];
		std::error_code error;
		fs::directory_iterator walk(folder.empty() ? top : top / fs::u8path(folder), error);

		for (; !error && walk != fs::directory_iterator(); walk.increment(error))
		{
			std::error_code typeError;
			fs::file_type const type = walk->symlink_status(typeError).type();
			std::string const name = walk->path().filename().u8string();
			listing[Lower(name)].push_back({ name, typeError ? fs::file_type::unknown : type });
		}

		if (error)
		{
			Refuse("the folder '" + folder + "' can't be listed (" + error.message() + "): this test reads every folder it needs, or fails");
		}

		return listing;
	}

	// Every file (or, with `folders`, every folder) of this repository that `name` is, looked for from `folder`: part by part, capitals not
	// counting, with . and .. taken as written. On Linux two names can differ only in capitals, so a part can be more than one, and each is taken.
	std::vector<std::string> Find(std::string const &folder, std::string const &name, bool folders = false)
	{
		std::string const key = folder + "\n" + name + (folders ? "\n/" : "");
		auto const known = foundBefore.find(key);

		if (known != foundBefore.end())
		{
			return known->second;
		}

		std::vector<std::string> parts;
		bool aboveTheTop = false;

		for (std::string const &part : Split(folder.empty() ? name : folder + "/" + name, '/'))
		{
			if (part.empty() || part == ".")
			{
				continue;
			}

			if (part == "..")
			{
				if (parts.empty())
				{
					aboveTheTop = true;   // not a file of this repository
					break;
				}

				parts.pop_back();
				continue;
			}

			parts.push_back(part);
		}

		std::vector<std::string> at(1);   // the folders reached so far ("" is the top)

		if (aboveTheTop || parts.empty())
		{
			at.clear();
		}

		for (std::size_t i = 0; i < parts.size() && !at.empty(); i++)
		{
			bool const last = i + 1 == parts.size();
			std::vector<std::string> next;

			for (std::string const &in : at)
			{
				auto const &listing = List(in);
				auto const hit = listing.find(Lower(parts[i]));

				if (hit == listing.end())
				{
					continue;
				}

				for (Listed const &listed : hit->second)
				{
					std::string const path = in.empty() ? listed.name : in + "/" + listed.name;

					if (listed.type != fs::file_type::regular && listed.type != fs::file_type::directory)
					{
						Refuse("'" + path + "' is a link or another kind of name, not a plain file or folder: a link could take the reading out of the repository, so this test reads through none");
					}
					else if (last ? (folders ? listed.type == fs::file_type::directory : listed.type == fs::file_type::regular) : listed.type == fs::file_type::directory)
					{
						next.push_back(path);
					}
				}
			}

			at = next;
		}

		foundBefore[key] = at;
		return at;
	}

	// Every file under a folder, all the way down: hidden ones, and those whose names start with a dot, too
	void Walk(std::string const &folder, std::vector<std::string> &files)
	{
		std::map<std::string, std::vector<Listed>> const listing = List(folder);   // a copy: walking deeper lists more folders

		for (auto const &named : listing)
		{
			for (Listed const &listed : named.second)
			{
				std::string const path = folder.empty() ? listed.name : folder + "/" + listed.name;

				if (listed.type == fs::file_type::directory)
				{
					Walk(path, files);
				}
				else if (listed.type == fs::file_type::regular)
				{
					files.push_back(path);
				}
				else
				{
					Refuse("'" + path + "' is a link or another kind of name, not a plain file or folder: a link could take the reading out of the repository, so this test reads through none");
				}
			}
		}
	}
};

// One check's lines, read from the disk: the list's own rules (GameFoldersOf), then game-folders.ps1's Test-GameFoldersOnDisk in its words:
// each line is there, a folder holds a code file, a single file is one
static bool ReadGameFolders(Repository &repository, std::string const &check, std::vector<std::string> &entries)
{
	std::string bytes;
	std::string why;

	if (!ReadAll(repository.top / kListFile, bytes))
	{
		repository.Refuse(std::string(kListFile) + " isn't in this commit: nothing says where the game's code is, so this check would read none of it");
		return false;
	}

	if (!GameFoldersOf(bytes, check, entries, why))
	{
		repository.Refuse(why);
		return false;
	}

	bool good = true;

	for (std::string const &entry : entries)
	{
		std::string const file = kListFile;

		if (!repository.Find("", entry, true).empty())
		{
			std::vector<std::string> files;

			for (std::string const &folder : repository.Find("", entry, true))
			{
				repository.Walk(folder, files);
			}

			if (std::none_of(files.begin(), files.end(), [](std::string const &f) { return CodeForSome(EndingOf(f)); }))
			{
				repository.Refuse(file + " names the folder '" + entry + "' for " + check + ", and it holds no code file: a list that no longer matches the code would read none of it");
				good = false;
			}
		}
		else if (!repository.Find("", entry).empty())
		{
			if (!CodeForSome(EndingOf(entry)))
			{
				repository.Refuse(file + " names the single file '" + entry + "' for " + check + ", and it isn't a code file");
				good = false;
			}
		}
		else
		{
			repository.Refuse(file + " names '" + entry + "' for " + check + ", and it isn't there: a list that no longer matches the code would read none of it");
			good = false;
		}
	}

	return good;
}

// --- The build files ---

struct Build
{
	std::vector<std::string> starts;              // the files the build compiles or lists, as paths from the top, in the order found
	std::map<std::string, std::string> how;       // each file of the build -> how the build comes to it, for the messages
	std::set<std::string> resourceScripts;        // the projects' resource scripts: followed for their includes, not code
	std::set<std::string> includeFolders;         // the folders the build files name for includes, from the top
	std::size_t projectFiles = 0;
	std::size_t listFiles = 0;
};

static void AddStart(Build &build, std::string const &path, std::string const &how)
{
	if (build.how.count(path) == 0)
	{
		build.how[path] = how;
		build.starts.push_back(path);
	}
}

// A path of a build file as a path from the top. `from` is the build file's own folder; a backslash is taken as /. False for a path that leaves
// the repository, or isn't a plain path (the list's own rule: letters, digits, _ . - between /, no part starting with a dot).
static bool FromTheTop(std::string const &from, std::string written, std::string &path)
{
	std::replace(written.begin(), written.end(), '\\', '/');

	if (written.empty() || written[0] == '/' || written.find(':') != npos)
	{
		return false;
	}

	std::vector<std::string> parts;

	for (std::string const &part : Split(from.empty() ? written : from + "/" + written, '/'))
	{
		if (part.empty() || part == ".")
		{
			continue;
		}

		if (part == "..")
		{
			if (parts.empty())
			{
				return false;
			}

			parts.pop_back();
			continue;
		}

		parts.push_back(part);
	}

	path.clear();

	for (std::string const &part : parts)
	{
		path += (path.empty() ? "" : "/") + part;
	}

	return PlainPath(path);
}

// A folder a build file names for includes: it must be a plain path inside the repository, and there
static void AddIncludeFolder(Repository &repository, Build &build, std::string const &from, std::string const &written, std::string const &where)
{
	std::string path;

	if (!FromTheTop(from, written, path))
	{
		repository.Refuse(where + " names the include folder '" + written + "', which isn't a plain path inside the repository");
		return;
	}

	std::vector<std::string> const found = repository.Find("", path, true);

	if (found.empty())
	{
		repository.Refuse(where + " names the include folder '" + written + "', and it isn't there");
	}

	build.includeFolders.insert(found.begin(), found.end());
}

// One Windows project, projects/windows/<name>: the files it compiles and lists, its resource script, its include folders. Its paths start from
// projects/windows.
static void ReadProject(Repository &repository, Build &build, std::string const &name)
{
	std::string const file = "projects/windows/" + name;
	std::string text;

	if (!ReadAll(repository.top / fs::u8path(file), text))
	{
		repository.Refuse(file + " can't be opened: without it this test can't say what the game is built from");
		return;
	}

	// Every item, <Kind Include="value" ...
	std::string const marker = " Include=\"";

	for (std::string::size_type at = text.find(marker); at != npos; at = text.find(marker, at + 1))
	{
		std::string::size_type const open = text.rfind('<', at);
		std::string::size_type const start = at + marker.size();
		std::string::size_type const end = text.find('"', start);
		std::string const where = file + " line " + LineOf(text, at);

		if (open == npos || end == npos)
		{
			repository.Refuse(where + " has an item this test can't read");
			continue;
		}

		std::string const kind = text.substr(open + 1, at - open - 1);
		std::string const value = text.substr(start, end - start);

		if (kind == "ProjectConfiguration" || kind == "None" || kind == "BakeShaderSource")
		{
			continue;   // a setting (Release|Win32), and the shaders: the top of this file says why each is left aside
		}

		if (kind == "_ZVcpkgInstallManifestDependenciesInputs")
		{
			if (!StartsWith(value, "..\\..\\vcpkg-overlay-ports\\") && !StartsWith(value, "..\\..\\vcpkg-overlay-triplets\\"))
			{
				repository.Refuse(where + " gives vcpkg's step '" + value + "' to read, which isn't in vcpkg-overlay-ports or vcpkg-overlay-triplets: this test doesn't know what it is");
			}

			continue;
		}

		if (kind == "ProjectReference")
		{
			std::string path;

			if (!FromTheTop("projects/windows", value, path) || !StartsWith(path, "dependencies/"))
			{
				repository.Refuse(where + " builds the project '" + value + "', which isn't a library's under dependencies/: this test doesn't read what another project builds");
			}

			continue;
		}

		if (kind != "ClCompile" && kind != "ClInclude" && kind != "ResourceCompile")
		{
			repository.Refuse(where + " has an item of the kind '" + kind + "', which this test doesn't know: say at the top of tests/game_folders_cover_test.cpp whether the game is built from it");
			continue;
		}

		std::string path;

		if (value.find_first_of("*?;$%") != npos || !FromTheTop("projects/windows", value, path))
		{
			repository.Refuse(where + " names '" + value + "', which isn't one plain file inside the repository (a wildcard, a list or a setting can't be placed)");
			continue;
		}

		std::vector<std::string> const found = repository.Find("", path);

		if (found.empty())
		{
			repository.Refuse(where + " names '" + value + "', and it isn't there");
			continue;
		}

		for (std::string const &real : found)
		{
			if (kind == "ResourceCompile")
			{
				build.resourceScripts.insert(real);
			}

			AddStart(build, real, file + (kind == "ClCompile" ? " compiles it" : kind == "ClInclude" ? " lists it" : " builds it as its resource script"));
			build.projectFiles++;
		}
	}

	// The include folders, from every <AdditionalIncludeDirectories>, whatever setting it belongs to
	std::string const folders = "<AdditionalIncludeDirectories";

	for (std::string::size_type at = text.find(folders); at != npos; at = text.find(folders, at + 1))
	{
		std::string::size_type const open = text.find('>', at);
		std::string::size_type const close = text.find("</AdditionalIncludeDirectories>", at);
		std::string const where = file + " line " + LineOf(text, at);

		if (open != npos && text[open - 1] == '/')
		{
			continue;   // <AdditionalIncludeDirectories /> names none
		}

		if (open == npos || close == npos || close < open)
		{
			repository.Refuse(where + " has include folders this test can't read");
			continue;
		}

		for (std::string const &written : Split(text.substr(open + 1, close - open - 1), ';'))
		{
			std::string const folder = Trimmed(written);

			if (folder.empty() || folder == "%(AdditionalIncludeDirectories)" || StartsWith(folder, "$(IntDir"))
			{
				continue;   // the folders of the setting above this one; the build's own folder (the top of this file names it)
			}

			if (StartsWith(folder, "$(VcpkgInstalledDir)"))
			{
				if (text.find("<VcpkgInstalledDir>$(MSBuildProjectDirectory)\\..\\..\\vcpkg_installed\\</VcpkgInstalledDir>") == npos)
				{
					repository.Refuse(where + " names the include folder '" + folder + "', and the project doesn't set $(VcpkgInstalledDir) to $(MSBuildProjectDirectory)\\..\\..\\vcpkg_installed\\, the libraries' folder");
				}

				continue;   // the libraries vcpkg builds (the top of this file names it)
			}

			if (folder.find("$(") != npos || folder.find("%(") != npos)
			{
				repository.Refuse(where + " names the include folder '" + folder + "', made from a setting this test doesn't know: name it at the top of tests/game_folders_cover_test.cpp");
				continue;
			}

			AddIncludeFolder(repository, build, "projects/windows", folder, where);
		}
	}

	// The other ways a project can add an include or a folder for them, which this test doesn't follow (the system's own IncludePath is left as it is)
	for (char const *setting : { "<ForcedIncludeFiles", "<ForcedUsingFiles", "<AdditionalUsingDirectories", "<ExternalIncludePath", "<PublicIncludeDirectories", "<AllProjectIncludesArePublic" })
	{
		if (text.find(setting) != npos)
		{
			repository.Refuse(file + " line " + LineOf(text, text.find(setting)) + " has " + std::string(setting + 1) + ", which this test doesn't follow: teach it, before the game is built with it");
		}
	}

	std::string const includePath = "<IncludePath";

	for (std::string::size_type at = text.find(includePath); at != npos; at = text.find(includePath, at + 1))
	{
		std::string::size_type const open = text.find('>', at);
		std::string::size_type const close = text.find("</IncludePath>", at);

		if (open == npos || close == npos || close < open || text.substr(open + 1, close - open - 1) != "$(IncludePath)")
		{
			repository.Refuse(file + " line " + LineOf(text, at) + " changes IncludePath, which this test doesn't follow: only $(IncludePath), the system's own, is known");
		}
	}
}

// Every file of every list in cmake/avp_sources.cmake: `set(NAME`, one path a line, `)`. Notes (#) and blank lines aside, any other line is refused.
static void ReadSourceLists(Repository &repository, Build &build)
{
	std::string const file = "cmake/avp_sources.cmake";
	std::string text;

	if (!ReadAll(repository.top / fs::u8path(file), text))
	{
		repository.Refuse(file + " can't be opened: without it this test can't say what the Linux game is built from");
		return;
	}

	std::vector<std::string> const lines = Split(text, '\n');
	std::string list;

	for (std::size_t n = 0; n < lines.size(); n++)
	{
		std::string const line = Trimmed(lines[n]);
		std::string const where = file + " line " + std::to_string(n + 1);

		if (line.empty() || line[0] == '#')
		{
			continue;
		}

		if (list.empty())
		{
			if (StartsWith(line, "set(") && PlainPath(line.substr(4)))
			{
				list = line.substr(4);
			}
			else
			{
				repository.Refuse(where + " is '" + line + "', which this test can't read: the file holds lists of files, set(NAME, one path a line, then )");
			}

			continue;
		}

		if (line == ")")
		{
			list.clear();
			continue;
		}

		std::string path;

		if (!FromTheTop("", line, path) || path != line)
		{
			repository.Refuse(where + " names '" + line + "', which isn't a plain path from the top of the repository");
			continue;
		}

		std::vector<std::string> const found = repository.Find("", path);

		if (found.empty())
		{
			repository.Refuse(where + " names '" + line + "', and it isn't there");
		}

		for (std::string const &real : found)
		{
			AddStart(build, real, file + " lists it in " + list);
			build.listFiles++;
		}
	}

	if (!list.empty())
	{
		repository.Refuse(file + " ends inside the list " + list + ", with no )");
	}
}

// The Linux build's include folders: every target_include_directories( and include_directories( in CMakeLists.txt and cmake/*.cmake. And a
// guard, in CMakeLists.txt: a path of the game's folders (avpx/...) stands only in one of those, because the game's files are listed in
// cmake/avp_sources.cmake, which this test reads, and a file listed anywhere else would be a file of the build this test doesn't see.
static void ReadCmakeIncludeFolders(Repository &repository, Build &build)
{
	std::vector<std::string> files = { "CMakeLists.txt" };

	for (auto const &named : repository.List("cmake"))
	{
		for (Listed const &listed : named.second)
		{
			if (EndsWith(Lower(listed.name), ".cmake"))
			{
				files.push_back("cmake/" + listed.name);
			}
		}
	}

	for (std::string const &file : files)
	{
		std::string text;

		if (!ReadAll(repository.top / fs::u8path(file), text))
		{
			repository.Refuse(file + " can't be opened: without it this test can't say where the Linux game looks for its includes");
			continue;
		}

		if (text.find("#[") != npos || text.find("[[") != npos || text.find("[=") != npos)
		{
			repository.Refuse(file + " line " + LineOf(text, std::min({ text.find("#["), text.find("[["), text.find("[=") })) + " has a CMake bracket ([[ ]]), which this test doesn't read");
			continue;
		}

		// The notes taken out (a # to the end of its line, outside "..."), with the line ends kept, so the line numbers stay
		std::string code;
		bool quoted = false;
		bool note = false;

		for (char c : text)
		{
			if (c == '\n')
			{
				note = false;
				quoted = false;
			}
			else if (!note && c == '"')
			{
				quoted = !quoted;
			}
			else if (!note && !quoted && c == '#')
			{
				note = true;
			}

			code += note ? ' ' : c;
		}

		std::string const lower = Lower(code);   // CMake's own command names don't count capitals
		std::vector<std::pair<std::string::size_type, std::string::size_type>> calls;

		for (std::string::size_type at = lower.find("include_directories"); at != npos; at = lower.find("include_directories", at + 1))
		{
			bool const target = at >= 7 && lower.compare(at - 7, 7, "target_") == 0;
			std::string::size_type const name = target ? at - 7 : at;
			std::string::size_type open = at + 19;

			while (open < lower.size() && (lower[open] == ' ' || lower[open] == '\t'))
			{
				open++;
			}

			bool const wordBefore = name > 0 && (isalnum((unsigned char)lower[name - 1]) || lower[name - 1] == '_');

			if (wordBefore || open >= lower.size() || lower[open] != '(')
			{
				continue;   // a longer name, or the words inside another
			}

			std::string::size_type const close = code.find(')', open);
			std::string const where = file + " line " + LineOf(code, name);

			if (close == npos || code.find('(', open + 1) < close)
			{
				repository.Refuse(where + " has an include-folder list this test can't read");
				continue;
			}

			calls.push_back({ name, close });
			std::istringstream words(code.substr(open + 1, close - open - 1));
			std::string word;
			bool first = true;

			while (words >> word)
			{
				if (target && first)
				{
					first = false;
					continue;   // the target the folders are for
				}

				if (word.size() >= 2 && word.front() == '"' && word.back() == '"')
				{
					word = word.substr(1, word.size() - 2);
				}

				if (word == "PRIVATE" || word == "PUBLIC" || word == "INTERFACE" || word == "SYSTEM" || word == "BEFORE" || word == "AFTER" ||
					word == "${AVP_OPENAL_INCLUDE}" || word == "${AVP_THIRD_PARTY_INCLUDE}")
				{
					continue;   // CMake's words; the two folders the top of this file names
				}

				if (word.find('$') != npos)
				{
					repository.Refuse(where + " names the include folder '" + word + "', made from a setting this test doesn't know: name it at the top of tests/game_folders_cover_test.cpp");
					continue;
				}

				AddIncludeFolder(repository, build, "", word, where);
			}
		}

		if (file != "CMakeLists.txt")
		{
			continue;
		}

		for (std::string::size_type at = code.find("avpx/"); at != npos; at = code.find("avpx/", at + 1))
		{
			bool inAList = false;

			for (auto const &call : calls)
			{
				inAList = inAList || (at > call.first && at < call.second);
			}

			if (!inAList)
			{
				std::string::size_type const end = code.find_first_of(" \t\r\n)\"", at);
				repository.Refuse(file + " line " + LineOf(code, at) + " names '" + code.substr(at, end - at) + "' outside an include-folder list: the game's files are listed in cmake/avp_sources.cmake, which this test reads; name any other use at the top of tests/game_folders_cover_test.cpp");
			}
		}
	}
}

// --- The #include lines of a file ---

struct Include
{
	int line;
	char form;          // '"' a name in quotes, '<' a name in <...>, 'm' anything else after #include (a macro)
	std::string name;   // the name, for '"' and '<'; the rest of the line, for 'm'
};

// Spaces, tabs and /* ... */ notes from `at` onward, on one line
static std::string::size_type SkipBlank(std::string const &line, std::string::size_type at)
{
	for (;;)
	{
		while (at < line.size() && (line[at] == ' ' || line[at] == '\t' || line[at] == '\v' || line[at] == '\f'))
		{
			at++;
		}

		if (line.compare(at, 2, "/*") != 0)
		{
			return at;
		}

		std::string::size_type const end = line.find("*/", at + 2);

		if (end == npos)
		{
			return line.size();
		}

		at = end + 2;
	}
}

// Every #include (also #include_next and #import, which read a file the same way) of a file's text. A line ended by a backslash goes on in the
// next, as the compiler reads it. A # may also be written %: (C's other spelling of it). An include inside a /* */ note or an #if that is never
// true is taken too: more read than built, never less.
static std::vector<Include> IncludesOf(std::string const &text)
{
	std::vector<Include> includes;
	std::string line;
	int lineNumber = 1;
	int firstLine = 1;

	for (std::string::size_type i = 0; i <= text.size(); i++)
	{
		bool const end = i == text.size() || text[i] == '\n';

		if (!end)
		{
			line += text[i];
			continue;
		}

		if (!line.empty() && line.back() == '\r')
		{
			line.pop_back();
		}

		if (!line.empty() && line.back() == '\\' && i < text.size())
		{
			line.pop_back();   // the line goes on in the next
			lineNumber++;
			continue;
		}

		std::string::size_type at = SkipBlank(line, 0);
		bool const hash = line.compare(at, 1, "#") == 0;
		bool const percentColon = line.compare(at, 2, "%:") == 0;

		if (hash || percentColon)
		{
			at = SkipBlank(line, at + (hash ? 1 : 2));
			std::string::size_type word = at;

			while (word < line.size() && (isalnum((unsigned char)line[word]) || line[word] == '_'))
			{
				word++;
			}

			std::string const directive = line.substr(at, word - at);

			if (directive == "include" || directive == "include_next" || directive == "import")
			{
				at = SkipBlank(line, word);
				char const open = at < line.size() ? line[at] : '\0';
				std::string::size_type const close = open == '"' ? line.find('"', at + 1) : open == '<' ? line.find('>', at + 1) : npos;

				if (close != npos)
				{
					includes.push_back({ firstLine, open, line.substr(at + 1, close - at - 1) });
				}
				else
				{
					includes.push_back({ firstLine, 'm', Trimmed(line.substr(at)) });
				}
			}
		}

		line.clear();
		lineNumber++;
		firstLine = lineNumber;
	}

	return includes;
}

// An include's name the checks can place: parts of letters, digits and _ . - between /, none ending with a dot unless it is . or .. (Windows
// drops a dot at the end of a name, so "a.h." opens a.h). So no backslash, no space, no ~ (Windows' short names) and no : (Windows' streams).
static bool PlainIncludeName(std::string const &name)
{
	for (std::string const &part : Split(name, '/'))
	{
		if (part.empty() || (part.back() == '.' && part != "." && part != ".."))
		{
			return false;
		}

		for (char c : part)
		{
			if (!isalnum((unsigned char)c) && c != '_' && c != '.' && c != '-')
			{
				return false;
			}
		}
	}

	return true;
}

// --- The whole test on one repository ---

struct Counts
{
	std::size_t projectFiles = 0;
	std::size_t listFiles = 0;
	std::size_t includeFolders = 0;
	std::size_t reached = 0;             // every file of the build and its includes, libraries too
	std::size_t libraries = 0;
	std::size_t codeFiles = 0;           // the game's own code files of the build
	std::size_t exception[2] = { 0, 0 }; // hudson-asleep's and online-play's files under the temporary exception
	std::size_t scanned = 0;             // the files whose includes (b) read
	std::size_t includes = 0;
	std::size_t angleToRepository = 0;
	std::size_t notInRepository = 0;
};

static bool Library(std::string const &path)
{
	return StartsWith(path, "dependencies/") || StartsWith(path, "vcpkg_installed/");
}

static std::vector<std::string> Cover(fs::path const &top, Counts &counts)
{
	Repository repository(top);

	// The lines of each check
	std::map<std::string, std::vector<std::string>> entries;

	for (char const *check : kChecks)
	{
		if (!ReadGameFolders(repository, check, entries[check]))
		{
			return repository.refusals;   // a list that can't be believed: nothing below could be
		}
	}

	// What the game is built from
	Build build;
	ReadProject(repository, build, "AvP.vcxproj");
	ReadProject(repository, build, "AvPGL.vcxproj");
	ReadSourceLists(repository, build);
	ReadCmakeIncludeFolders(repository, build);
	counts.projectFiles = build.projectFiles;
	counts.listFiles = build.listFiles;
	counts.includeFolders = build.includeFolders.size();

	// THE REACH: every file the build's own files #include, all the way down (HOW AN INCLUDE IS FOUND, at the top). The folders searched grow
	// with every file reached, so it goes round until a round finds nothing new.
	std::map<std::string, std::vector<Include>> includesOf;

	auto const includes = [&](std::string const &file) -> std::vector<Include> const & {
		auto const known = includesOf.find(file);

		if (known != includesOf.end())
		{
			return known->second;
		}

		std::string text;

		if (!ReadAll(top / fs::u8path(file), text))
		{
			repository.Refuse(file + " can't be read: this test reads every file of the build, or fails");
		}

		return includesOf[file] = IncludesOf(text);
	};

	std::set<std::string> reached(build.starts.begin(), build.starts.end());
	std::set<std::string> folders;

	for (;;)
	{
		folders = build.includeFolders;

		for (std::string const &file : reached)
		{
			folders.insert(FolderOf(file));
		}

		std::size_t const before = reached.size();

		for (std::string const &file : std::vector<std::string>(reached.begin(), reached.end()))
		{
			for (Include const &include : includes(file))
			{
				if (include.form == 'm' || !PlainIncludeName(include.name))
				{
					continue;   // refused by (b), below
				}

				for (std::string const &folder : folders)
				{
					for (std::string const &found : repository.Find(folder, include.name))
					{
						if (reached.insert(found).second)
						{
							build.how[found] = "#include " + (include.form == '"' ? "\"" + include.name + "\"" : "<" + include.name + ">") + " in " + file + " line " + std::to_string(include.line);
						}
					}
				}
			}
		}

		if (reached.size() == before)
		{
			break;
		}
	}

	counts.reached = reached.size();

	// (a) THE LIST COVERS THE BUILD
	for (std::string const &file : reached)
	{
		if (Library(file))
		{
			counts.libraries++;
			continue;
		}

		if (build.resourceScripts.count(file) != 0)
		{
			continue;   // not code: the top of this file says why
		}

		std::string const ending = EndingOf(file);
		std::string const said = file + " (" + build.how[file] + ")";

		if (!CodeForSome(ending))
		{
			repository.Refuse(said + " is part of the game's build, and no check reads a file " + (ending.empty() ? "with no ending" : "ending in " + ending));
			continue;
		}

		counts.codeFiles++;

		for (int c = 0; c < 3; c++)
		{
			std::string const check = kChecks[c];

			if (UnderAny(file, entries[check]) && ReadByCheck(check, ending))
			{
				continue;
			}

			if (UnderAny(file, entries[check]))
			{
				repository.Refuse(said + " is built into the game, and hudson-asleep and online-play read a .cxx file, but new-functions doesn't (it reads .c .cc .cpp .h .hpp .inl)");
				continue;
			}

			if (c < 2 && Under(file, kTemporaryException))
			{
				counts.exception[c]++;
				continue;
			}

			repository.Refuse(said + " is built into the game, and " + check + " doesn't read it: it is under none of that check's lines in tools/game-folders.txt");
		}
	}

	if (counts.codeFiles != 0 && (counts.exception[0] == 0 || counts.exception[1] == 0))
	{
		repository.Refuse(std::string("the exception for ") + kTemporaryException + " is no longer used by " + (counts.exception[0] == 0 ? "hudson-asleep" : "online-play") +
			": delete kTemporaryException from tests/game_folders_cover_test.cpp, in the change that made the check read it");
	}

	// (b) THE GAME INCLUDES ONLY CODE FILES: in every code file under the lines of any check, and every file of the game's build
	std::set<std::string> scanned;

	for (char const *check : kChecks)
	{
		for (std::string const &entry : entries[check])
		{
			std::vector<std::string> files;

			for (std::string const &folder : repository.Find("", entry, true))
			{
				repository.Walk(folder, files);
			}

			for (std::string const &file : repository.Find("", entry))
			{
				files.push_back(file);
			}

			for (std::string const &file : files)
			{
				if (CodeForSome(EndingOf(file)))
				{
					scanned.insert(file);
				}
			}
		}
	}

	for (std::string const &file : reached)
	{
		if (!Library(file))
		{
			scanned.insert(file);
		}
	}

	counts.scanned = scanned.size();

	for (std::string const &file : scanned)
	{
		std::set<std::string> searched = folders;
		searched.insert(FolderOf(file));

		for (Include const &include : includes(file))
		{
			std::string const where = file + " line " + std::to_string(include.line);
			counts.includes++;

			if (include.form == 'm')
			{
				repository.Refuse(where + ": #include " + include.name + " includes by a macro: which file it reads is settled only when the game is built, so no check can be sure to read it");
				continue;
			}

			std::string const written = include.form == '"' ? "\"" + include.name + "\"" : "<" + include.name + ">";

			if (!PlainIncludeName(include.name))
			{
				repository.Refuse(where + ": #include " + written + " isn't a plain name (letters, digits, _ . - between /, no part ending with a dot), so the checks can't place it");
				continue;
			}

			bool inTheRepository = false;

			for (std::string const &folder : searched)
			{
				inTheRepository = inTheRepository || !repository.Find(folder, include.name).empty();
			}

			std::string const ending = EndingOf(include.name);

			if ((include.form == '"' || inTheRepository) && !CodeForAll(ending))
			{
				repository.Refuse(where + ": #include " + written + (ending == ".cxx" ?
					" names a .cxx file, which hudson-asleep and online-play read and new-functions doesn't (it reads .c .cc .cpp .h .hpp .inl)" :
					" doesn't end with an ending all three checks read (.c .cc .cpp .h .hpp .inl), so they can't be sure to read it"));
			}

			if (include.form == '<' && inTheRepository)
			{
				counts.angleToRepository++;
			}

			if (!inTheRepository)
			{
				counts.notInRepository++;
			}
		}

		std::string text;

		if (ReadAll(top / fs::u8path(file), text) && text.find("include_alias") != npos)
		{
			repository.Refuse(file + " line " + LineOf(text, text.find("include_alias")) + " has include_alias, which makes one include read another file: this test can't follow it");
		}
	}

	return repository.refusals;
}

// --- The rows: small repositories of the test's own ---

// A repository for one row, in the system's folder for temporary files, deleted when the row is done
struct MadeUp
{
	fs::path top;

	explicit MadeUp(std::string const &name)
		: top(fs::temp_directory_path() / ("avp_game_folders_cover_test_" + std::to_string(ProcessNumber()) + "_" + name))
	{
		std::error_code ignored;
		fs::remove_all(top, ignored);
		fs::create_directories(top, ignored);
	}

	~MadeUp()
	{
		std::error_code ignored;
		fs::remove_all(top, ignored);
	}

	void Write(std::string const &path, std::string const &text) const
	{
		std::error_code ignored;
		fs::create_directories((top / fs::u8path(path)).parent_path(), ignored);
		std::ofstream file(top / fs::u8path(path), std::ios::binary);
		file.write(text.data(), (std::streamsize)text.size());
	}

	void Delete(std::string const &path) const
	{
		std::error_code ignored;
		fs::remove(top / fs::u8path(path), ignored);
	}
};

// A project of the made-up game: its items, and its include folders
static std::string Project(std::string const &items, std::string const &includeFolders)
{
	return "<Project>\n  <PropertyGroup>\n    <VcpkgInstalledDir>$(MSBuildProjectDirectory)\\..\\..\\vcpkg_installed\\</VcpkgInstalledDir>\n  </PropertyGroup>\n  <ItemDefinitionGroup>\n    <ClCompile>\n      <AdditionalIncludeDirectories>" + includeFolders +
		";%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>\n    </ClCompile>\n  </ItemDefinitionGroup>\n  <ItemGroup>\n" + items +
		"  </ItemGroup>\n</Project>\n";
}

static std::string const kGoodItems =
	"    <ProjectConfiguration Include=\"Release|Win32\" />\n"
	"    <_ZVcpkgInstallManifestDependenciesInputs Include=\"..\\..\\vcpkg-overlay-ports\\**\\*\" />\n"
	"    <ClCompile Include=\"..\\..\\avpx\\engine\\main.cpp\" />\n"
	"    <ClInclude Include=\"..\\..\\avpx\\engine\\main.h\" />\n"
	"    <ResourceCompile Include=\"..\\..\\avpx\\engine\\game.rc\" />\n"
	"    <None Include=\"..\\..\\avpx\\shaders\\pixel.psh\" />\n"
	"    <ProjectReference Include=\"..\\..\\dependencies\\lib\\lib.vcxproj\" />\n";

static std::string const kGoodFolders = "$(IntDir.TrimEnd('\\'));$(VcpkgInstalledDir)$(VcpkgTriplet)\\include\\a-library;..\\..\\avpx\\engine\\inner";

// A whole made-up game that passes: a folder of code all three checks read, the Linux folder only new-functions reads (with one file in it, the
// temporary exception's), the three build files, a header found only through an include folder, and one found only through <...>
static void GoodGame(MadeUp const &game)
{
	game.Write(kListFile, "# the made-up game's folders\n\navpx/engine\thudson-asleep new-functions online-play\navpx/platform\tnew-functions\n");
	game.Write("avpx/engine/main.cpp", "#include \"main.h\"\n#  include <thing.h>\n#include <stdio.h>\nint main() { return 0; }\n");
	game.Write("avpx/engine/main.h", "#include \"deep.h\"\n");
	game.Write("avpx/engine/inner/deep.h", "// found through the include folder avpx/engine/inner\n");
	game.Write("avpx/engine/inner/thing.h", "// found through <...>\n");
	game.Write("avpx/engine/game.rc", "#include \"main.h\"\n");
	game.Write("avpx/platform/linux/posix.cpp", "#include \"main.h\"\n");
	game.Write("avpx/shaders/pixel.psh", "float4 main() : COLOR { return 0; }\n");
	game.Write("dependencies/lib/lib.vcxproj", "<Project />\n");
	game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems, kGoodFolders));
	game.Write("projects/windows/AvPGL.vcxproj", Project(kGoodItems, kGoodFolders));
	game.Write("cmake/avp_sources.cmake", "# the made-up game's lists\nset(AVP_SOURCES_PORTABLE\n\tavpx/engine/main.cpp\n)\n\nset(AVP_SOURCES_POSIX\n\tavpx/platform/linux/posix.cpp\n)\n");
	game.Write("CMakeLists.txt", "# avpx/ in a note is no file\nfunction(settings target)\n\ttarget_include_directories(${target} PRIVATE\n\t\tavpx/engine/inner\n\t)\n"
		"\ttarget_include_directories(${target} PRIVATE \"${AVP_OPENAL_INCLUDE}\")\nendfunction()\n");
}

static std::string Joined(std::vector<std::string> const &lines)
{
	std::string all;

	for (std::string const &line : lines)
	{
		all += (all.empty() ? "" : " | ") + line;
	}

	return all.empty() ? "nothing" : all;
}

// A made-up game with one change: refused, and for the reason given
static void ExpectRefused(std::string const &what, std::string const &name, void (*change)(MadeUp const &), std::string const &reason)
{
	MadeUp game(name);
	GoodGame(game);
	change(game);
	Counts counts;
	std::vector<std::string> const refusals = Cover(game.top, counts);
	bool const found = std::any_of(refusals.begin(), refusals.end(), [&](std::string const &r) { return r.find(reason) != npos; });
	Check(found, what + ": refused (" + reason + ")" + (found ? "" : ". It said: " + Joined(refusals)));
}

// The list's bytes alone: refused by this reader as game-folders.ps1 refuses them (tests/release-test.ps1's rows, the same bytes and words)
static void ExpectListRefused(std::string const &what, std::string const &bytes, std::string const &reason)
{
	std::vector<std::string> entries;
	std::string why;
	bool const read = GameFoldersOf(bytes, "new-functions", entries, why);
	Check(!read && why.find(reason) != npos, what + " in tools/game-folders.txt is refused (" + reason + ")" + (!read && why.find(reason) != npos ? "" : ". It said: " + (read ? std::string("nothing") : why)));
}

// The same bytes in a made-up repository with code in it, for the rows that need the disk
static void ExpectListOnDiskRefused(std::string const &what, std::string const *bytes, std::string const &reason)
{
	MadeUp game("list");
	game.Write("3dc/game.cpp", "int main()\n{\n\treturn 0;\n}\n");
	game.Write("3dc/avp/inner.cpp", "void Inner()\n{\n}\n");
	game.Write("notes/README.md", "notes\n");

	if (bytes != nullptr)
	{
		game.Write(kListFile, *bytes);
	}

	Repository repository(game.top);
	std::vector<std::string> entries;
	bool const read = ReadGameFolders(repository, "new-functions", entries);
	bool const found = !read && std::any_of(repository.refusals.begin(), repository.refusals.end(), [&](std::string const &r) { return r.find(reason) != npos; });
	Check(found, what + " in tools/game-folders.txt is refused (" + reason + ")" + (found ? "" : ". It said: " + Joined(repository.refusals)));
}

static std::vector<std::string> EntriesOf(std::string const &bytes, std::string const &check)
{
	std::vector<std::string> entries;
	std::string why;
	GameFoldersOf(bytes, check, entries, why);
	return entries;
}

int main()
{
	// THE REAL GAME
	printf("The game's build (projects/windows/AvP.vcxproj and AvPGL.vcxproj, cmake/avp_sources.cmake, CMakeLists.txt) against tools/game-folders.txt:\n");
	Counts counts;
	std::vector<std::string> const refusals = Cover(Top(), counts);

	for (std::string const &refusal : refusals)
	{
		Check(false, refusal);
	}

	printf("  The projects name %zu files and cmake/avp_sources.cmake %zu; the build files name %zu include folders. With every file they #include, all\n"
		"  the way down, the build reaches %zu files: %zu of them the libraries' (dependencies/, vcpkg_installed/), and %zu code files of the game's own.\n",
		counts.projectFiles, counts.listFiles, counts.includeFolders, counts.reached, counts.libraries, counts.codeFiles);
	Check(counts.projectFiles > 600 && counts.listFiles > 300 && counts.includeFolders > 20 && counts.codeFiles > counts.listFiles,
		"the build files were read, and their includes followed (more than 600 project files, 300 CMake list files, 20 include folders, and more code than the lists name)");
	Check(refusals.empty(), "every code file of the game's build is under the lines of hudson-asleep, online-play and new-functions, with an ending each reads");
	printf("  THE TEMPORARY EXCEPTION: %zu of those files are not read by hudson-asleep and %zu not by online-play, every one under %s (the top of\n"
		"  tests/game_folders_cover_test.cpp says why, and when it goes). new-functions reads them all.\n", counts.exception[0], counts.exception[1], kTemporaryException);
	printf("  Includes: %zu files read (every code file under the list's lines, and every file of the build), %zu #include lines. %zu of the names are\n"
		"  in <...> and reach a file of this repository (counted, not refused); %zu reach no file of this repository (a system's, a library's, or one the\n"
		"  build makes).\n", counts.scanned, counts.includes, counts.angleToRepository, counts.notInRepository);
	Check(counts.scanned >= counts.codeFiles && counts.includes > 5000, "the includes of every code file were read (more than 5000 #include lines)");

	// THE LIST'S READER: tests/release-test.ps1's bad lists ("tools/game-folders.txt: the folders"), the same bytes, refused with the same words
	printf("The list's reader, with the bad lists of tests/release-test.ps1:\n");
	std::string const bomUtf16 = std::string("\xFF\xFE", 2) + std::string("3\0d\0c\0\t\0n\0e\0w\0-\0f\0u\0n\0c\0t\0i\0o\0n\0s\0\n\0", 36);
	ExpectListOnDiskRefused("no list at all", nullptr, "tools/game-folders.txt isn't in this commit");
	ExpectListRefused("an empty list", "", "tools/game-folders.txt is empty");
	ExpectListRefused("a list in UTF-16 with its byte-order mark", bomUtf16, "tools/game-folders.txt byte 1 is 0xFF");
	ExpectListRefused("a list in UTF-8 with a byte-order mark", "\xEF\xBB\xBF" "3dc\tnew-functions\n", "tools/game-folders.txt byte 1 is 0xEF");
	ExpectListRefused("a list with Windows line ends", "3dc\tnew-functions\r\n", "is 0x0D, not plain ASCII");
	ExpectListRefused("a list that does not end with a line feed", "3dc\tnew-functions", "does not end with a line feed");
	ExpectListRefused("a list with a letter from outside plain ASCII", "# a note \xC3\xA3\n3dc\tnew-functions\n", "is 0xC3, not plain ASCII");
	ExpectListRefused("a line with no tab", "3dc new-functions\n", "tools/game-folders.txt line 1 isn't 'a folder or a file, a tab, the names of the checks that read it'");
	ExpectListRefused("a line with three columns", "3dc\tnew-functions\tmore\n", "tools/game-folders.txt line 1 isn't 'a folder or a file, a tab, the names of the checks that read it'");
	ExpectListRefused("a check that does not exist", "3dc\tnew-function\n", "names the check 'new-function'");
	ExpectListRefused("a check named by its short old name", "3dc\thudson\n", "names the check 'hudson'");
	ExpectListRefused("a check named twice on one line", "3dc\tnew-functions new-functions\n", "names the check 'new-functions' twice");
	ExpectListRefused("two spaces between the names", "3dc\tonline-play  new-functions\n", "names the check '' (one space between the names)");
	ExpectListRefused("nothing for this check", "3dc\thudson-asleep online-play\n", "names nothing for new-functions");
	ExpectListRefused("a list of nothing but notes", "# only a note\n", "names nothing for new-functions");
	ExpectListRefused("a path named twice", "3dc\tnew-functions\n3dc\tonline-play\n", "a second time");
	ExpectListRefused("a path named twice in other capitals", "3dc\tnew-functions\n3DC\tonline-play\n", "a second time");
	ExpectListRefused("a folder inside another", "3dc\tnew-functions\n3dc/avp\tnew-functions\n", "names '3dc/avp' for new-functions, which is inside '3dc'");
	ExpectListRefused("a single file inside a folder that is named", "3dc\tnew-functions\n3dc/game.cpp\tnew-functions\n", "names '3dc/game.cpp' for new-functions, which is inside '3dc'");
	std::string const notThere = "3dc\tnew-functions\nnowhere\tnew-functions\n";
	std::string const noCode = "3dc\tnew-functions\nnotes\tnew-functions\n";
	std::string const notCode = "3dc\tnew-functions\nnotes/README.md\tnew-functions\n";
	ExpectListOnDiskRefused("an entry that is not there", &notThere, "names 'nowhere' for new-functions, and it isn't there");
	ExpectListOnDiskRefused("a folder that holds no code file", &noCode, "names the folder 'notes' for new-functions, and it holds no code file");
	ExpectListOnDiskRefused("a single file that is not code", &notCode, "names the single file 'notes/README.md' for new-functions, and it isn't a code file");
	ExpectListRefused("a path from the root of the drive", "/3dc\tnew-functions\n", "names '/3dc', which isn't a plain path");
	ExpectListRefused("a path with a wildcard", "3dc/*.cpp\tnew-functions\n", "names '3dc/*.cpp', which isn't a plain path");
	ExpectListRefused("a path that is a git pathspec", ":(exclude)3dc\tnew-functions\n", "names ':(exclude)3dc', which isn't a plain path");
	ExpectListRefused("a path that climbs out with ..", "3dc/../notes\tnew-functions\n", "names '3dc/../notes', which isn't a plain path");
	ExpectListRefused("a path with a backslash", "3dc\\avp\tnew-functions\n", "names '3dc\\avp', which isn't a plain path");
	ExpectListRefused("a path that starts with a dot", ".3dc\tnew-functions\n", "names '.3dc', which isn't a plain path");

	// and the good lists of the same rows: each check gets its own lines only
	Check(EntriesOf("3dc\tinput-file-size new-functions\nwin32\tinput-file-size\n", "new-functions") == std::vector<std::string>{ "3dc" },
		"a line that also names input-file-size is read for the checks it names, and a line only that test reads is left alone");
	Check(EntriesOf("# a note\n\n3dc\thudson-asleep online-play new-functions\nwin32\tnew-functions\n", "new-functions") == std::vector<std::string>{ "3dc", "win32" } &&
		EntriesOf("# a note\n\n3dc\thudson-asleep online-play new-functions\nwin32\tnew-functions\n", "hudson-asleep") == std::vector<std::string>{ "3dc" },
		"a list with a note and a blank line is read, and each check gets only its own lines");
	Check(EntriesOf("3dc/game.cpp\tnew-functions\n3dc/avp/inner.cpp\tnew-functions\n", "new-functions") == std::vector<std::string>{ "3dc/game.cpp", "3dc/avp/inner.cpp" },
		"single files are lines of their own");

	// THE COVER, on made-up games: the good one passes, and each change to it is refused for its own reason
	printf("The cover, on made-up games:\n");
	{
		MadeUp game("good");
		GoodGame(game);
		Counts good;
		std::vector<std::string> const said = Cover(game.top, good);
		Check(said.empty() && good.codeFiles == 5 && good.exception[0] == 1 && good.exception[1] == 1 && good.angleToRepository == 1,
			"a made-up game whose list covers its build passes: 5 code files (2 listed, 3 reached only through #include, one through an include folder, one through <...>), "
			"its one Linux file counted under the exception, one <...> include of a file of the repository counted. It said: " + Joined(said) +
			"; " + std::to_string(good.codeFiles) + " code files, " + std::to_string(good.exception[0]) + " under the exception, " + std::to_string(good.angleToRepository) + " <...>");
	}

	ExpectRefused("a file the Windows project compiles, under no line", "unit", [](MadeUp const &game) {
		game.Write("avpx/other/x.cpp", "\n");
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <ClCompile Include=\"..\\..\\avpx\\other\\x.cpp\" />\n", kGoodFolders));
	}, "avpx/other/x.cpp (projects/windows/AvP.vcxproj compiles it) is built into the game, and hudson-asleep doesn't read it");

	ExpectRefused("a header the OpenGL project lists, under no line of new-functions", "header", [](MadeUp const &game) {
		game.Write("avpx/other/y.h", "\n");
		game.Write("projects/windows/AvPGL.vcxproj", Project(kGoodItems + "    <ClInclude Include=\"..\\..\\avpx\\other\\y.h\" />\n", kGoodFolders));
	}, "avpx/other/y.h (projects/windows/AvPGL.vcxproj lists it) is built into the game, and new-functions doesn't read it");

	ExpectRefused("a file of a Linux list, under no line of new-functions", "list", [](MadeUp const &game) {
		game.Write("avpx/other/z.cpp", "\n");
		game.Write("cmake/avp_sources.cmake", "set(AVP_SOURCES_PORTABLE\n\tavpx/engine/main.cpp\n\tavpx/other/z.cpp\n)\nset(AVP_SOURCES_POSIX\n\tavpx/platform/linux/posix.cpp\n)\n");
	}, "avpx/other/z.cpp (cmake/avp_sources.cmake lists it in AVP_SOURCES_PORTABLE) is built into the game, and new-functions doesn't read it");

	ExpectRefused("a header no build file names, reached only by an #include through a Linux include folder, in other capitals", "reach", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#include \"deep.h\"\n#include \"OUT.H\"\n");
		game.Write("extra/out.h", "\n");
		game.Write("CMakeLists.txt", "target_include_directories(game PRIVATE avpx/engine/inner extra)\n");
	}, "extra/out.h (#include \"OUT.H\" in avpx/engine/main.h line 2) is built into the game, and online-play doesn't read it");

	ExpectRefused("a header reached by an #include that climbs out of its folder", "climb", [](MadeUp const &game) {
		game.Write("avpx/engine/inner/deep.h", "#include \"../../../outside/far.h\"\n");
		game.Write("outside/far.h", "\n");
	}, "outside/far.h (#include \"../../../outside/far.h\" in avpx/engine/inner/deep.h line 1) is built into the game, and new-functions doesn't read it");

	ExpectRefused("a file outside the lines of hudson-asleep, in the platform folder but not under the exception's", "notlinux", [](MadeUp const &game) {
		game.Write("avpx/platform/windows/w.cpp", "\n");
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <ClCompile Include=\"..\\..\\avpx\\platform\\windows\\w.cpp\" />\n", kGoodFolders));
	}, "avpx/platform/windows/w.cpp (projects/windows/AvP.vcxproj compiles it) is built into the game, and hudson-asleep doesn't read it");

	ExpectRefused("a .cxx file the build compiles, under every line", "cxx", [](MadeUp const &game) {
		game.Write("avpx/engine/c.cxx", "\n");
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <ClCompile Include=\"..\\..\\avpx\\engine\\c.cxx\" />\n", kGoodFolders));
	}, "avpx/engine/c.cxx (projects/windows/AvP.vcxproj compiles it) is built into the game, and hudson-asleep and online-play read a .cxx file, but new-functions doesn't");

	ExpectRefused("a file of the build that no check reads at all", "data", [](MadeUp const &game) {
		game.Write("avpx/engine/main.cpp", "#include <table.dat>\n");
		game.Write("avpx/engine/table.dat", "1, 2, 3\n");
	}, "avpx/engine/table.dat (#include <table.dat> in avpx/engine/main.cpp line 1) is part of the game's build, and no check reads a file ending in .dat");

	ExpectRefused("the exception, once hudson-asleep and online-play read the Linux folder", "unused", [](MadeUp const &game) {
		game.Write(kListFile, "avpx/engine\thudson-asleep new-functions online-play\navpx/platform\thudson-asleep new-functions online-play\n");
	}, "the exception for avpx/platform/linux is no longer used by hudson-asleep: delete kTemporaryException");

	ExpectRefused("an include in quotes of a file that isn't code", "inc", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#include \"deep.h\"\n#include \"table.inc\"\n");
	}, "avpx/engine/main.h line 2: #include \"table.inc\" doesn't end with an ending all three checks read");

	ExpectRefused("an include of a .cxx file", "includecxx", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#include \"more.cxx\"\n");
	}, "avpx/engine/main.h line 1: #include \"more.cxx\" names a .cxx file, which hudson-asleep and online-play read and new-functions doesn't");

	ExpectRefused("an include by a macro", "macro", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#define THE_HEADER \"deep.h\"\n#include THE_HEADER\n");
	}, "avpx/engine/main.h line 2: #include THE_HEADER includes by a macro");

	ExpectRefused("an include by a macro, spelled %: and cut over two lines", "macro2", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "%: /* a note */ inc\\\nlude WHICH\n");
	}, "avpx/engine/main.h line 1: #include WHICH includes by a macro");

	ExpectRefused("an include in <...> that reaches a file of this repository that isn't code", "angle", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#include <deep.h>\n#include <words.txt>\n");
		game.Write("avpx/engine/inner/words.txt", "words\n");
	}, "avpx/engine/main.h line 2: #include <words.txt> doesn't end with an ending all three checks read");

	ExpectRefused("include_alias, which makes one include read another file", "alias", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#pragma include_alias(\"deep.h\", \"other.h\")\n#include \"deep.h\"\n");
	}, "avpx/engine/main.h line 1 has include_alias");

	ExpectRefused("an include whose name has a backslash", "backslash", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#include \"inner\\deep.h\"\n");
	}, "avpx/engine/main.h line 1: #include \"inner\\deep.h\" isn't a plain name");

	ExpectRefused("an include whose name ends with a dot (Windows opens deep.h for it)", "dot", [](MadeUp const &game) {
		game.Write("avpx/engine/main.h", "#include \"deep.h.\"\n");
	}, "avpx/engine/main.h line 1: #include \"deep.h.\" isn't a plain name");

	ExpectRefused("a file in a folder whose name starts with a dot, under a line, that no build file names", "dotfolder", [](MadeUp const &game) {
		game.Write("avpx/engine/.notes/.look.cpp", "#include \"seen.txt\"\n");
	}, "avpx/engine/.notes/.look.cpp line 1: #include \"seen.txt\" doesn't end with an ending all three checks read");

#ifdef _WIN32
	ExpectRefused("a file with Windows' Hidden mark, under a line, that no build file names", "hidden", [](MadeUp const &game) {
		game.Write("avpx/engine/marked.cpp", "#include \"seen.txt\"\n");
		Check(SetFileAttributesW((game.top / "avpx" / "engine" / "marked.cpp").wstring().c_str(), 0x2) != 0, "the made-up file was given the Hidden mark");
	}, "avpx/engine/marked.cpp line 1: #include \"seen.txt\" doesn't end with an ending all three checks read");
#endif

	ExpectRefused("a build file that isn't there", "nofile", [](MadeUp const &game) {
		game.Delete("projects/windows/AvPGL.vcxproj");
	}, "projects/windows/AvPGL.vcxproj can't be opened");

	ExpectRefused("a file the project compiles that isn't there", "gone", [](MadeUp const &game) {
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <ClCompile Include=\"..\\..\\avpx\\engine\\gone.cpp\" />\n", kGoodFolders));
	}, "names '..\\..\\avpx\\engine\\gone.cpp', and it isn't there");

	ExpectRefused("a project item of a kind this test doesn't know", "kind", [](MadeUp const &game) {
		game.Write("avpx/engine/fast.asm", "\n");
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <MASM Include=\"..\\..\\avpx\\engine\\fast.asm\" />\n", kGoodFolders));
	}, "has an item of the kind 'MASM', which this test doesn't know");

	ExpectRefused("a project item with a wildcard", "wild", [](MadeUp const &game) {
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <ClCompile Include=\"..\\..\\avpx\\engine\\*.cpp\" />\n", kGoodFolders));
	}, "names '..\\..\\avpx\\engine\\*.cpp', which isn't one plain file inside the repository");

	ExpectRefused("a project that builds another project of the game's", "reference", [](MadeUp const &game) {
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <ProjectReference Include=\"..\\..\\avpx\\more.vcxproj\" />\n", kGoodFolders));
	}, "builds the project '..\\..\\avpx\\more.vcxproj', which isn't a library's under dependencies/");

	ExpectRefused("a project's include folder made from a setting this test doesn't know", "setting", [](MadeUp const &game) {
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems, kGoodFolders + ";$(SolutionDir)include"));
	}, "names the include folder '$(SolutionDir)include', made from a setting this test doesn't know");

	ExpectRefused("a project's include folder that isn't there", "nofolder", [](MadeUp const &game) {
		game.Write("projects/windows/AvPGL.vcxproj", Project(kGoodItems, kGoodFolders + ";..\\..\\avpx\\nowhere"));
	}, "names the include folder '..\\..\\avpx\\nowhere', and it isn't there");

	ExpectRefused("a project whose vcpkg folder isn't vcpkg_installed", "vcpkgdir", [](MadeUp const &game) {
		std::string project = Project(kGoodItems, kGoodFolders);
		project.replace(project.find("..\\..\\vcpkg_installed"), 21, "..\\..\\avpx");
		game.Write("projects/windows/AvP.vcxproj", project);
	}, "and the project doesn't set $(VcpkgInstalledDir) to $(MSBuildProjectDirectory)\\..\\..\\vcpkg_installed\\");

	ExpectRefused("a project that gives vcpkg's step a file of the game to read", "vcpkginput", [](MadeUp const &game) {
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems + "    <_ZVcpkgInstallManifestDependenciesInputs Include=\"..\\..\\avpx\\engine\\main.cpp\" />\n", kGoodFolders));
	}, "gives vcpkg's step '..\\..\\avpx\\engine\\main.cpp' to read, which isn't in vcpkg-overlay-ports or vcpkg-overlay-triplets");

	ExpectRefused("a project with a forced include", "forced", [](MadeUp const &game) {
		game.Write("projects/windows/AvP.vcxproj", "<Project>\n  <ForcedIncludeFiles>first.h</ForcedIncludeFiles>\n</Project>\n");
	}, "has ForcedIncludeFiles, which this test doesn't follow");

	ExpectRefused("a project that changes the system's include folders", "includepath", [](MadeUp const &game) {
		game.Write("projects/windows/AvP.vcxproj", Project(kGoodItems, kGoodFolders) + "<IncludePath>..\\..\\tests;$(IncludePath)</IncludePath>\n");
	}, "changes IncludePath, which this test doesn't follow");

	ExpectRefused("a Linux include folder made from a setting this test doesn't know", "cmakesetting", [](MadeUp const &game) {
		game.Write("CMakeLists.txt", "target_include_directories(game PRIVATE avpx/engine/inner \"${OTHER_INCLUDE}\")\n");
	}, "names the include folder '${OTHER_INCLUDE}', made from a setting this test doesn't know");

	ExpectRefused("a file of the game's folders named in CMakeLists.txt, not in cmake/avp_sources.cmake", "cmakefile", [](MadeUp const &game) {
		game.Write("CMakeLists.txt", "target_include_directories(game PRIVATE avpx/engine/inner)\nadd_library(more OBJECT avpx/engine/main.cpp)\n");
	}, "CMakeLists.txt line 2 names 'avpx/engine/main.cpp' outside an include-folder list");

	ExpectRefused("a line of cmake/avp_sources.cmake outside its lists", "cmakeline", [](MadeUp const &game) {
		game.Write("cmake/avp_sources.cmake", "set(AVP_SOURCES_PORTABLE\n\tavpx/engine/main.cpp\n)\nlist(APPEND AVP_SOURCES_PORTABLE avpx/other/more.cpp)\n");
	}, "cmake/avp_sources.cmake line 4 is 'list(APPEND AVP_SOURCES_PORTABLE avpx/other/more.cpp)', which this test can't read");

	ExpectRefused("a file of a Linux list that isn't a plain path", "cmakepath", [](MadeUp const &game) {
		game.Write("cmake/avp_sources.cmake", "set(AVP_SOURCES_PORTABLE\n\tavpx/engine/main.cpp\n\t${MORE_FILES}\n)\n");
	}, "cmake/avp_sources.cmake line 3 names '${MORE_FILES}', which isn't a plain path");

	{
		// A link in the game's folders. Making one needs a right Windows gives only to some accounts, so where it can't be made the row says so.
		MadeUp game("link");
		GoodGame(game);
		game.Write("outside/far.cpp", "#include \"far.txt\"\n");
		std::error_code made;
		fs::create_directory_symlink(game.top / "outside", game.top / "avpx" / "engine" / "linked", made);

		if (made)
		{
			printf("  --  a link in the game's folders: not made on this machine (%s), so this row didn't run here; it runs on Linux\n", made.message().c_str());
		}
		else
		{
			Counts linked;
			std::vector<std::string> const said = Cover(game.top, linked);
			bool const found = std::any_of(said.begin(), said.end(), [](std::string const &r) { return r.find("'avpx/engine/linked' is a link") != npos; });
			Check(found, "a link in the game's folders is refused, not read through. It said: " + Joined(said));
		}
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
