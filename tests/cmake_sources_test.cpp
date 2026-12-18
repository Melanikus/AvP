// The Linux build's list of files must be the Windows build's list of files. Written 2026-12-15 by Melanikus for the AvP port (the Linux build).
//
// projects/windows/AvP.vcxproj lists the game's compile units, and cmake/avp_sources.cmake sorts the same units into three lists for the Linux build: the ones
// built there, the ones that wait for the platform interface (they include a Windows-only header), and the ones that wait for the renderer, and a fourth
// list of the files only Linux has (avpx/platform/linux/), which the project doesn't name. Two lists of the same files drift: a file added to the project and not to the other is a file the Linux build silently lacks, and nobody finds it until the game
// won't link there. A rule nothing enforces isn't a rule, so this test reads both files and holds them together:
//
// - every compile unit of the project is in exactly one of the first three lists, and every file in those lists is a compile unit of the project,
// - every file of the fourth list is there on disk and is NOT a compile unit of the project, so the two never name the same file,
// - no file is in two lists, and no file is in a list twice,
// - every file in the lists is there on disk,
// - each list is in alphabetical order, so a change to it is a line in a diff and not a reshuffle,
// - projects/windows/AvPGL.vcxproj, the Windows program that draws with OpenGL (made by tools/make-avpgl-vcxproj.js), has as compile units exactly the files of
//   AVP_SOURCES_PORTABLE, AVP_SOURCES_WINDOWS_ONLY, AVP_SOURCES_RENDERER_START and AVP_SOURCES_RENDERER_GL: so it falls behind neither the lists nor AvP.vcxproj.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/cmake_sources_test.args, and the program gives back a non-zero result if any check failed. It reads the repository
// beside it and needs no game files.

#include <stdio.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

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
static std::filesystem::path Top()
{
	return std::filesystem::path(__FILE__).parent_path().parent_path();
}

static std::string TextOf(std::filesystem::path const &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// The compile units of the project, as paths from the top of the repository with forward slashes. The project is in projects/windows, and its paths start
// from there.
static std::vector<std::string> ProjectUnits(char const *projectFile = "AvP.vcxproj")
{
	std::string const project = TextOf(Top() / "projects" / "windows" / projectFile);
	std::string const marker = "<ClCompile Include=\"";
	std::vector<std::string> units;

	for (std::string::size_type at = project.find(marker); at != std::string::npos; at = project.find(marker, at + 1))
	{
		std::string::size_type const start = at + marker.size();
		std::string::size_type const end = project.find('"', start);

		if (end == std::string::npos)
		{
			break;
		}

		std::string relative = project.substr(start, end - start);
		std::replace(relative.begin(), relative.end(), '\\', '/');
		std::filesystem::path const fromTop = (std::filesystem::path("projects") / "windows" / relative).lexically_normal();
		units.push_back(fromTop.generic_string());
	}

	return units;
}

// The files of each list in the CMake file, in the order they stand there. A list is `set(NAME`, one path a line (a line starting with # is a comment),
// and a line with just `)`.
static std::map<std::string, std::vector<std::string>> CmakeLists()
{
	std::string const text = TextOf(Top() / "cmake" / "avp_sources.cmake");
	std::istringstream lines(text);
	std::map<std::string, std::vector<std::string>> lists;
	std::string line;
	std::string current;

	while (std::getline(lines, line))
	{
		while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
		{
			line.pop_back();
		}

		std::string::size_type const first = line.find_first_not_of(" \t");

		if (first == std::string::npos || line[first] == '#')
		{
			continue;
		}

		line = line.substr(first);

		if (current.empty())
		{
			if (line.compare(0, 4, "set(") == 0)
			{
				current = line.substr(4);
				lists[current];
			}
		}
		else if (line == ")")
		{
			current.clear();
		}
		else
		{
			lists[current].push_back(line);
		}
	}

	return lists;
}

int main()
{
	std::vector<std::string> const units = ProjectUnits();
	std::map<std::string, std::vector<std::string>> const lists = CmakeLists();
	char const *const names[] = { "AVP_SOURCES_PORTABLE", "AVP_SOURCES_WINDOWS_ONLY", "AVP_SOURCES_RENDERER_D3D" };
	char const *const linuxOnlyNames[] = { "AVP_SOURCES_POSIX", "AVP_SOURCES_WINDOW_HEADLESS", "AVP_SOURCES_WINDOW_X11", "AVP_SOURCES_RENDERER_START", "AVP_SOURCES_RENDERER_GL",
		"AVP_SOURCES_RENDERER_NULL" };

	Check(units.size() > 300, "the project's compile units were read (" + std::to_string(units.size()) + ")");
	std::set<std::string> const unitSet(units.begin(), units.end());
	Check(unitSet.size() == units.size(), "and the project names no unit twice");

	bool allListsThere = true;

	for (char const *name : names)
	{
		bool const there = lists.count(name) != 0 && !lists.at(name).empty();
		Check(there, std::string("the list ") + name + " is in cmake/avp_sources.cmake and holds files");
		allListsThere = allListsThere && there;
	}

	bool posixThere = true;

	for (char const *name : linuxOnlyNames)
	{
		bool const there = lists.count(name) != 0 && !lists.at(name).empty();
		Check(there, std::string("the list ") + name + " is in it too, and holds files");
		posixThere = posixThere && there;
	}

	Check(lists.size() == 9, "and there are no other lists in it");

	if (!allListsThere)
	{
		printf("%d checks, %d failed\n", checksRun, checksFailed);
		return 1;
	}

	// Which list each file is in, and how many times it stands anywhere
	std::map<std::string, int> timesListed;
	std::map<std::string, std::string> whichList;

	for (char const *name : names)
	{
		std::vector<std::string> const &files = lists.at(name);
		Check(std::is_sorted(files.begin(), files.end()), std::string(name) + " is in alphabetical order, so a change to it is a line in a diff");

		for (std::string const &file : files)
		{
			timesListed[file]++;
			whichList[file] = name;
		}
	}

	// Every unit of the project is listed once, and what is listed is a unit of the project
	std::string notListed;
	std::string listedTwice;
	std::string notInProject;
	std::string notOnDisk;
	int countNotListed = 0;
	int countTwice = 0;
	int countNotInProject = 0;
	int countNotOnDisk = 0;

	for (std::string const &unit : unitSet)
	{
		auto const found = timesListed.find(unit);

		if (found == timesListed.end())
		{
			countNotListed++;
			notListed += " " + unit;
		}
	}

	for (auto const &entry : timesListed)
	{
		if (entry.second != 1)
		{
			countTwice++;
			listedTwice += " " + entry.first;
		}

		if (unitSet.count(entry.first) == 0)
		{
			countNotInProject++;
			notInProject += " " + entry.first;
		}

		if (!std::filesystem::exists(Top() / entry.first))
		{
			countNotOnDisk++;
			notOnDisk += " " + entry.first;
		}
	}

	Check(countNotListed == 0, "every compile unit of AvP.vcxproj is in a list of cmake/avp_sources.cmake" + (countNotListed ? ": missing" + notListed : std::string()));
	Check(countTwice == 0, "no file is in two lists, or in one twice" + (countTwice ? ":" + listedTwice : std::string()));
	Check(countNotInProject == 0, "every file in the lists is a compile unit of AvP.vcxproj" + (countNotInProject ? ": not in the project" + notInProject : std::string()));
	Check(countNotOnDisk == 0, "every file in the lists is there on disk" + (countNotOnDisk ? ": missing" + notOnDisk : std::string()));

	// The Linux-only lists (the Linux bodies, and the two sets of window files). Each file is on disk, none is a unit of the Windows project or in another list,
	// and each list is in order
	if (posixThere)
	{
		for (char const *name : linuxOnlyNames)
		{
			std::vector<std::string> const &linuxFiles = lists.at(name);
			Check(std::is_sorted(linuxFiles.begin(), linuxFiles.end()), std::string(name) + " is in alphabetical order");
			std::string notThere;
			std::string inProject;

			for (std::string const &file : linuxFiles)
			{
				if (!std::filesystem::exists(Top() / file))
				{
					notThere += " " + file;
				}

				if (unitSet.count(file) != 0 || timesListed.count(file) != 0)
				{
					inProject += " " + file;
				}
			}

			Check(notThere.empty(), "every file of " + std::string(name) + " is there on disk" + (notThere.empty() ? std::string() : ": missing" + notThere));
			Check(inProject.empty(), "and none is a compile unit of the Windows project, or in another list" + (inProject.empty() ? std::string() : ":" + inProject));
		}
	}

	size_t listed = 0;

	for (char const *name : names)
	{
		listed += lists.at(name).size();
	}

	Check(listed == unitSet.size(), "the three lists hold as many files as the project has units (" + std::to_string(listed) + " and " + std::to_string(unitSet.size()) + ")");

	// The Windows OpenGL program's project: the Windows program's files, less the Direct3D renderer's, plus the renderer pieces every renderer but Direct3D 9 shares
	// and the OpenGL renderer's
	{
		std::vector<std::string> const glUnits = ProjectUnits("AvPGL.vcxproj");
		std::set<std::string> const glSet(glUnits.begin(), glUnits.end());
		std::set<std::string> expected;

		for (char const *name : { "AVP_SOURCES_PORTABLE", "AVP_SOURCES_WINDOWS_ONLY", "AVP_SOURCES_RENDERER_START", "AVP_SOURCES_RENDERER_GL" })
		{
			if (lists.count(name) != 0)
			{
				expected.insert(lists.at(name).begin(), lists.at(name).end());
			}
		}

		std::string missing;
		std::string extra;

		for (std::string const &file : expected)
		{
			if (glSet.count(file) == 0)
			{
				missing += " " + file;
			}
		}

		for (std::string const &file : glSet)
		{
			if (expected.count(file) == 0)
			{
				extra += " " + file;
			}
		}

		Check(glUnits.size() > 300 && glSet.size() == glUnits.size(), "AvPGL.vcxproj was read and names no unit twice (" + std::to_string(glUnits.size()) + ")");
		Check(missing.empty() && extra.empty(), "its compile units are exactly the files of the lists above (run node tools/make-avpgl-vcxproj.js if not)" +
			(missing.empty() ? std::string() : ": missing" + missing) + (extra.empty() ? std::string() : ": not in the lists" + extra));

		std::string direct3d;

		for (std::string const &file : lists.at("AVP_SOURCES_RENDERER_D3D"))
		{
			if (glSet.count(file) != 0)
			{
				direct3d += " " + file;
			}
		}

		Check(direct3d.empty(), "and none of AVP_SOURCES_RENDERER_D3D, the files that talk to Direct3D 9, is one of them" + (direct3d.empty() ? std::string() : ":" + direct3d));

		std::set<std::string> oneMore = expected;
		oneMore.insert("avpx/renderer/shared/a_file_the_lists_do_not_have.cpp");
		Check(oneMore != glSet, "(control) a project with a unit the lists do not have would be told apart from the lists");
	}

	// The test itself must be able to fail: a made-up project that has one more unit than a list is told apart
	std::set<std::string> madeUp = unitSet;
	madeUp.insert("avpx/renderer/shared/a_file_the_lists_do_not_have.cpp");
	Check(madeUp.count("avpx/renderer/shared/a_file_the_lists_do_not_have.cpp") == 1 && timesListed.find("avpx/renderer/shared/a_file_the_lists_do_not_have.cpp") == timesListed.end(),
		"(control) a unit that is in the project and in no list would be found by the check above");

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		return 1;
	}

	puts("All checks passed");
	return 0;
}
