// platform_name_finder.h: finds the file a Windows path names on a system that tells capital letters apart. Written 2026-12-15 for the AvP
// port (the platform interface, step 3: files and paths). It uses nothing of the operating system itself: the system gives it two
// small functions (read a folder's names; say when a folder last changed), so the very same code is tried on Windows (tests/name_finder_test.cpp)
// and used by avpx/platform/linux/os_compat_posix.cpp.
//
// WHY: Windows finds "avp_huds/pred_hud.rif" when the disk says "pred_hud.RIF". Linux does not, and Steam's files are never renamed. So
// the path is taken one part at a time, from the left, and each part is looked for in its folder's list of names, ignoring the capitals
// A to Z (no locale, no other letters), and the disk's own spelling is used from then on.
//
// A PATH is the game's own bytes with either slash; the slashes are made forward ones. A part of "." is dropped, and a part of ".." is
// kept as it is and looked for nothing. A path that starts with a slash starts at the top of the disk.
//
// A FOLDER'S NAMES are read once and kept. When a part is not in them, the folder is asked when it last changed, and only if that is not
// what it was, the names are read once more and the part looked for again (so a file the game has just written is found, and a game that
// looks for a thousand files that are not there does not read a folder a thousand times).
//
// TWO NAMES in one folder that differ only in capitals (a map pack can ship both: hostile input, and Windows can't hold both) make that part
// refused, and the answer says which folder and which names.

#ifndef PLATFORM_NAME_FINDER_H
#define PLATFORM_NAME_FINDER_H

#include <stdint.h>

#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// Finds how a path is spelled on the disk when a file is asked for in other capitals, as the 1999 game and its levels do on Windows; keeps what it read of each folder until the folder changes
class PlatformNameFinder
{
public:
	// Gives the names in a folder (files and folders, not "." or ".."), and the folder's change mark; false if the folder can't be read.
	typedef std::function<bool(const std::string &folder, std::vector<std::string> *names, uint64_t *changeMark)> ReadFolder;

	// Gives only the change mark; false if the folder can't be read.
	typedef std::function<bool(const std::string &folder, uint64_t *changeMark)> MarkOfFolder;

	// What Find found: the path as the disk spells it, a part missing, or two names that differ only in capitals
	enum Answer
	{
		kFound,     // every part is there: the path is spelled as the disk spells it
		kMissing,   // a part is not there: the path is spelled as far as it was found, then as it was given
		kRefused    // a part is two names that differ only in capitals: why says which
	};

	// Makes a finder over the two ways of looking at a folder
	PlatformNameFinder(ReadFolder readFolder, MarkOfFolder markOfFolder) : readFolder(readFolder), markOfFolder(markOfFolder)
	{
	}

	// Finds the path as the disk spells it, part by part (backslashes read as slashes), looking in each folder for the name in any capitals; says why when two names differ only in capitals
	Answer Find(const std::string &path, std::string *spelled, std::string *why)
	{
		std::lock_guard<std::mutex> hold(lock);
		std::string forward = path;

		for (char &letter : forward)
		{
			if (letter == '\\')
			{
				letter = '/';
			}
		}

		std::vector<std::string> parts;
		bool const fromTheTop = !forward.empty() && forward[0] == '/';
		size_t start = 0;

		while (start <= forward.size())
		{
			size_t const end = forward.find('/', start);
			std::string const part = forward.substr(start, end == std::string::npos ? std::string::npos : end - start);

			if (!part.empty() && part != ".")
			{
				parts.push_back(part);
			}

			if (end == std::string::npos)
			{
				break;
			}

			start = end + 1;
		}

		why->clear();
		spelled->clear();

		if (parts.empty())
		{
			*spelled = fromTheTop ? "/" : "";
			return kMissing;
		}

		std::string folder = fromTheTop ? "/" : "";

		for (size_t at = 0; at < parts.size(); at++)
		{
			std::string const &part = parts[at];
			std::string chosen = part;

			if (part != "..")
			{
				std::vector<std::string> same;
				bool const first = Matches(folder, part, &same);

				if (same.size() > 1)
				{
					*why = "the folder \"" + (folder.empty() ? std::string(".") : folder) + "\" holds " + std::to_string(same.size()) + " names that differ only in capitals, \"" + same[0] + "\" and \"" + same[1] + "\"" + (same.size() > 2 ? " and more" : "") + ", so \"" + part + "\" is refused";
					*spelled = path;
					return kRefused;
				}

				if (same.empty())
				{
					(void)first;
					*spelled = folder;

					for (size_t rest = at; rest < parts.size(); rest++)
					{
						*spelled += parts[rest];

						if (rest + 1 < parts.size())
						{
							*spelled += "/";
						}
					}

					return kMissing;
				}

				chosen = same[0];
			}

			folder += chosen;

			if (at + 1 < parts.size())
			{
				folder += "/";
			}
		}

		*spelled = folder;
		return kFound;
	}

	// Forgets every folder's names, so the next look reads them again.
	void ForgetAll()
	{
		std::lock_guard<std::mutex> hold(lock);
		kept.clear();
	}

private:
	// Names: what is kept of one folder: whether it could be read, the mark of its last change, and its names by their lower-case spelling.
	struct Names
	{
		bool readable = false;
		uint64_t changeMark = 0;
		std::unordered_map<std::string, std::vector<std::string> > byLowerName;
	};

	// A text with its capital letters made small
	static std::string Small(const std::string &text)
	{
		std::string made = text;

		for (char &letter : made)
		{
			if (letter >= 'A' && letter <= 'Z')
			{
				letter = (char)(letter - 'A' + 'a');
			}
		}

		return made;
	}

	// The folder's names, read now.
	void Read(const std::string &folder, Names *into)
	{
		std::vector<std::string> names;
		uint64_t mark = 0;

		into->byLowerName.clear();
		into->readable = readFolder(folder.empty() ? std::string(".") : folder, &names, &mark);
		into->changeMark = mark;

		if (into->readable)
		{
			for (std::string const &name : names)
			{
				into->byLowerName[Small(name)].push_back(name);
			}
		}
	}

	// Every name in the folder that is this part ignoring capitals. First: the folder's names were read just now for this look.
	bool Matches(const std::string &folder, const std::string &part, std::vector<std::string> *same)
	{
		bool readNow = false;
		auto place = kept.find(folder);

		if (place == kept.end())
		{
			place = kept.insert(std::make_pair(folder, Names())).first;
			Read(folder, &place->second);
			readNow = true;
		}

		auto found = place->second.byLowerName.find(Small(part));

		if (found == place->second.byLowerName.end() && !readNow)
		{
			uint64_t mark = 0;

			if (markOfFolder(folder.empty() ? std::string(".") : folder, &mark) != place->second.readable || mark != place->second.changeMark)
			{
				Read(folder, &place->second);
				readNow = true;
				found = place->second.byLowerName.find(Small(part));
			}
		}

		if (found != place->second.byLowerName.end())
		{
			*same = found->second;
		}

		return readNow;
	}

	ReadFolder readFolder;
	MarkOfFolder markOfFolder;
	std::mutex lock;
	std::map<std::string, Names> kept;
};

#endif
