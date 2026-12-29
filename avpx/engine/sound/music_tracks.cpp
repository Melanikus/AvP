// See music_tracks.h. Written 2026-12-01 for the AvP port.

#include "music_tracks.h"

// What this file keeps for itself, out of the names the rest of the program sees.
namespace
{
	// Whether a character is a digit.
	bool IsDigit(char c)
	{
		return c >= '0' && c <= '9';
	}

	// A letter as a small one: only A to Z change, by setting the bit that makes an ASCII letter small
	char SmallLetter(char c)
	{
		return (c >= 'A' && c <= 'Z') ? static_cast<char>(c | 0x20) : c;
	}

	// A name as Windows gives it from a folder, and nothing else: no folder's mark (/ \ :), no wildcard Windows puts for a letter it couldn't give
	// whole (? *), no control letter, and not too long
	bool IsPlainName(std::string const &name)
	{
		if (name.empty() || name.size() > kMusicTracksMostNameLength)
		{
			return false;
		}

		for (char const c : name)
		{
			unsigned char const u = static_cast<unsigned char>(c);

			if (u < 0x20 || u == 0x7f || c == '/' || c == '\\' || c == ':' || c == '?' || c == '*')
			{
				return false;
			}
		}

		return true;
	}

	// Whether a plain name is track's: its two digits, a space, then anything, ending in .bik in any capitals
	bool IsTracksName(std::string const &name, int track)
	{
		char const tens = static_cast<char>('0' + track / 10), units = static_cast<char>('0' + track % 10);
		size_t const size = name.size();

		if (size < 7 || name[0] != tens || name[1] != units || name[2] != ' ')
		{
			return false;
		}

		return name[size - 4] == '.' && SmallLetter(name[size - 3]) == 'b' && SmallLetter(name[size - 2]) == 'i' && SmallLetter(name[size - 1]) == 'k';
	}
}

// Reads the track list from text of a given size: the lines of track numbers, up to the limits. Counts in leftOut the track numbers that were left out, those above 99 and those past the most on a line.
std::vector<std::vector<int> > MusicTracks_ReadList(char const *text, size_t size, size_t *leftOut)
{
	std::vector<std::vector<int> > lines;
	size_t left = 0;

	if (!text)
	{
		size = 0;
	}

	size_t at = 0;

	while (at < size && lines.size() < kMusicTracksMostLines)
	{
		// one line: from here to its line end (or the end of the text)
		size_t end = at;

		while (end < size && text[end] != '\n')
		{
			end++;
		}

		if (text[at] == '#')
		{
			std::vector<int> tracks;
			size_t k = at + 1;

			while (k < end && text[k] != ';' && text[k] != '\r')
			{
				if (!IsDigit(text[k]))
				{
					k++;
					continue;
				}

				// a number, digit by digit: once it is past 99 it is too big for a file's name, and stays so however many digits follow
				int number = 0;
				bool tooBig = false;

				while (k < end && IsDigit(text[k]))
				{
					if (!tooBig)
					{
						number = number * 10 + (text[k] - '0');
						tooBig = number > kMusicTracksMostTrack;
					}

					k++;
				}

				if (tooBig || tracks.size() >= kMusicTracksMostPerLine)
				{
					left++;
				}
				else
				{
					tracks.push_back(number);
				}
			}

			lines.push_back(tracks);
		}

		at = end + 1;   // past the line end (end == size when the text ends without one, so this leaves the loop)
	}

	if (leftOut)
	{
		*leftOut = left;
	}

	return lines;
}

// Finds the file in FMVs that is a track's: exactly one file must be named for the track, by its two digits. Gives the name, or false and the words that say why not.
bool MusicTracks_FileFor(int track, std::vector<std::string> const &names, std::string *file, std::string *why)
{
	if (track < 0 || track > kMusicTracksMostTrack)
	{
		if (why)
		{
			*why = "track " + std::to_string(track) + " isn't 0 to 99, so no file's two digits are it";
		}

		return false;
	}

	std::vector<std::string> found;

	for (std::string const &name : names)
	{
		if (IsPlainName(name) && IsTracksName(name, track))
		{
			found.push_back(name);
		}
	}

	std::string const digits = std::string(1, static_cast<char>('0' + track / 10)) + static_cast<char>('0' + track % 10);

	if (found.size() == 1)
	{
		if (file)
		{
			*file = found[0];
		}

		return true;
	}

	if (why)
	{
		if (found.empty())
		{
			*why = "no file in FMVs is named \"" + digits + " <name>.bik\"";
		}
		else
		{
			*why = std::to_string(found.size()) + " files in FMVs are named for track " + digits + ", and it has to be exactly one: \"" + found[0] + "\" and \"" +
				found[1] + "\"" + (found.size() > 2 ? ", and more" : "");
		}
	}

	return false;
}

// Gives the next track of a list, going round it, and counts it. -1 if the list is empty.
int MusicTracks_Next(std::vector<int> const &tracks, uint32_t *counter)
{
	if (tracks.empty() || !counter)
	{
		return -1;
	}

	size_t const index = static_cast<size_t>(*counter) % tracks.size();

	(*counter)++;
	return tracks[index];
}
