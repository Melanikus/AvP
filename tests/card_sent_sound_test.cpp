// card_sent_sound_test.cpp: the numbers sent to the card are looked at where they enter it (avpx/game/weather-water/card_sent_sound.h; added 2026-12-24 for the
// AvP port). A level's file is input from outside, and the card's pictures are worked out from it: a number that is NONE (no answer, such as 0 / 0) or ENDLESS
// (past the largest number) must never reach a pass or the drawing. The header's sums are fed each kind of such a number in each place in turn, and the card's
// own file is read for the one way a picture of 32-bit numbers is sent.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "card_sent_sound.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// A 32-bit number made from its bits (so the compiler works nothing out about it)
static float FromBits(uint32_t bits)
{
	float value = 0.0f;

	memcpy(&value, &bits, sizeof value);
	return value;
}

static bool SameBits(std::vector<float> const &a, std::vector<float> const &b)
{
	return a.size() == b.size() && (a.empty() || memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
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

static size_t CountOf(std::string const &text, std::string const &what)
{
	size_t count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
	{
		count++;
	}

	return count;
}

// THE KINDS OF NUMBER THAT ARE NOT ONE: none (quiet, its sign set, the kind that signals, the smallest and the largest that can be written) and endless (both signs)
struct Kind
{
	char const *name;
	uint32_t bits;
};

static Kind const kinds[] = {
	{ "none", 0x7FC00000u }, { "none with its sign set", 0xFFC00000u }, { "none of the kind that signals", 0x7FA00000u }, { "none, the smallest written", 0x7F800001u },
	{ "none, the largest written", 0xFFFFFFFFu }, { "endless", 0x7F800000u }, { "endless below nothing", 0xFF800000u },
};

int main()
{
	// WHAT IS A NUMBER
	for (Kind const &kind : kinds)
	{
		Check(!AvPxSent_IsANumber(FromBits(kind.bits)), std::string("a number that is ") + kind.name + " is not a number");
	}

	uint32_t const real[] = { 0x00000000u, 0x80000000u, 0x00000001u, 0x807FFFFFu, 0x3F800000u, 0xBF800000u, 0x7F7FFFFFu, 0xFF7FFFFFu, 0x4B800000u };
	bool allReal = true;

	for (uint32_t bits : real)
	{
		allReal = allReal && AvPxSent_IsANumber(FromBits(bits));
	}

	Check(allReal, "nothing, nothing with its sign set, the smallest numbers there are, 1, -1 and the largest there are, both signs, are numbers");

	// A SOUND LIST: nothing marked, nothing laid, not a bit of it changed
	{
		std::vector<float> list = { 1.0f, 1.0f, 300.0f, -4379.0f, 0.0f, 0.0f, 300.0f, 1.0e9f, 1.0f, -1.0f, 300.0f, FromBits(0x7F7FFFFFu) };
		std::vector<float> const before = list;
		std::vector<uint8_t> mark(3, 0);
		long long const found = AvPxSent_Mark(list.data(), 3, 4, mark.data());
		long long const laid = AvPxSent_LayNoCell(list.data(), 3, 4, kAvPxSentNoCell, mark.data());

		Check(found == 0 && laid == 0 && mark[0] == 0 && mark[1] == 0 && mark[2] == 0 && SameBits(list, before), "a sound list: nothing is marked, nothing is laid, and not a bit of it changes");
	}

	// EACH KIND IN EACH PLACE IN TURN, in pictures of four numbers a cell and of one: the cell is marked, counted once, laid as no cell; its neighbours keep every bit
	for (int numbersACell = 1; numbersACell <= 4; numbersACell += 3)
	{
		bool marked = true, counted = true, laidRight = true, othersKept = true, sound = true;
		int tries = 0;

		for (Kind const &kind : kinds)
		{
			for (int place = 0; place < numbersACell; place++)
			{
				for (size_t cell = 0; cell < 5u; cell++)
				{
					std::vector<float> list(5u * (size_t)numbersACell);

					for (size_t i = 0; i < list.size(); i++)
					{
						list[i] = 7.0f + (float)i;
					}

					std::vector<float> const before = list;
					std::vector<uint8_t> mark(5, 0);
					float const *const noCell = numbersACell == 4 ? kAvPxSentNoCell : kAvPxSentNothing;

					list[cell * (size_t)numbersACell + (size_t)place] = FromBits(kind.bits);

					long long const found = AvPxSent_Mark(list.data(), 5, numbersACell, mark.data());
					long long const laid = AvPxSent_LayNoCell(list.data(), 5, numbersACell, noCell, mark.data());

					counted = counted && found == 1 && laid == 1;

					for (size_t c = 0; c < 5u; c++)
					{
						marked = marked && mark[c] == (c == cell ? 1 : 0);

						for (int k = 0; k < numbersACell; k++)
						{
							size_t const i = c * (size_t)numbersACell + (size_t)k;

							sound = sound && AvPxSent_IsANumber(list[i]);
							laidRight = laidRight && (c != cell || memcmp(&list[i], &noCell[k], sizeof(float)) == 0);
							othersKept = othersKept && (c == cell || memcmp(&list[i], &before[i], sizeof(float)) == 0);
						}
					}

					tries++;
				}
			}
		}

		std::string const which = std::to_string(numbersACell) + (numbersACell == 1 ? " number a cell" : " numbers a cell") + ", each of the 7 kinds in each place of each cell in turn (" + std::to_string(tries) + " lists)";

		Check(marked, which + ": that cell is marked and no other");
		Check(counted, which + ": one number is counted and one cell is laid");
		Check(laidRight, which + ": the cell holds the picture's numbers for no cell, every one of them");
		Check(othersKept, which + ": every other cell keeps every bit");
		Check(sound, which + ": the list that goes to the card holds numbers only");
	}

	// A LIST WITH NO MARKS IS STILL MADE SOUND (the processor's snow and trail, sent for the check, have no marks)
	{
		std::vector<float> list = { 3.0f, FromBits(0x7FC00000u), 5.0f, FromBits(0xFF800000u), 9.0f };
		long long const laid = AvPxSent_LayNoCell(list.data(), 5, 1, kAvPxSentNothing, nullptr);

		Check(laid == 2 && list[0] == 3.0f && list[1] == 0.0f && list[2] == 5.0f && list[3] == 0.0f && list[4] == 9.0f, "with no marks given, a cell holding such a number is still laid as no cell, and counted: 2 of 5");
	}

	// SEVERAL IN ONE CELL: each number is counted, the cell once
	{
		std::vector<float> list = { 1.0f, 2.0f, 3.0f, 4.0f, FromBits(0x7FC00000u), FromBits(0x7F800000u), 3.0f, FromBits(0xFF800000u) };
		std::vector<uint8_t> mark(2, 0);
		long long const found = AvPxSent_Mark(list.data(), 2, 4, mark.data());
		long long const laid = AvPxSent_LayNoCell(list.data(), 2, 4, kAvPxSentNone, mark.data());

		Check(found == 3 && laid == 1 && mark[0] == 0 && mark[1] == 1 && list[3] == 4.0f && list[4] == -1.0f && list[5] == -1.0f && list[6] == -1.0f && list[7] == -1.0f,
			"three such numbers in one cell: 3 numbers counted, 1 cell laid, and its sound number goes with the rest (-1 in each place)");
	}

	// A CELL IS NO CELL IN EVERY ONE OF ITS PICTURES: the card marks all the lists of a map's cells into one set of marks and lays each list by it (snow_card_draw.cpp
	// Ready). Here cell 2's TABLE holds the number: its cells' picture, which is sound, must lose its ground too, or water would stand on a cell with no table
	{
		std::vector<float> cells = { 1.0f, 1.0f, 300.0f, -100.0f, 1.0f, 1.0f, 300.0f, -200.0f, 1.0f, 1.0f, 300.0f, -300.0f, 1.0f, 1.0f, 300.0f, -400.0f };
		std::vector<float> lips(16, -1.0f);
		std::vector<float> next = { 1.0f, -1.0f, -1.0f, -1.0f, 2.0f, 0.0f, -1.0f, -1.0f, 3.0f, FromBits(0x7FC00000u), -1.0f, -1.0f, -1.0f, 2.0f, -1.0f, -1.0f };
		std::vector<float> doors = { 0.0f, 0.0f, 3.0f, 0.0f };
		std::vector<float> const cellsBefore = cells, nextBefore = next;
		std::vector<uint8_t> mark(4, 0);
		long long found = AvPxSent_Mark(cells.data(), 4, 4, mark.data()) + AvPxSent_Mark(lips.data(), 4, 4, mark.data());

		found += AvPxSent_Mark(next.data(), 4, 4, mark.data()) + AvPxSent_Mark(doors.data(), 4, 1, mark.data());

		long long laid = AvPxSent_LayNoCell(cells.data(), 4, 4, kAvPxSentNoCell, mark.data()) + AvPxSent_LayNoCell(lips.data(), 4, 4, kAvPxSentNone, mark.data());

		laid += AvPxSent_LayNoCell(next.data(), 4, 4, kAvPxSentNone, mark.data()) + AvPxSent_LayNoCell(doors.data(), 4, 1, kAvPxSentNothing, mark.data());

		Check(found == 1 && laid == 4, "a number that is none in one cell's table: 1 number counted, and the cell is laid in each of its four pictures");
		Check(cells[8] == 0.0f && cells[9] == 0.0f && cells[10] == 1.0f && cells[11] == 0.0f, "its cells' picture, sound as it was, says no ground there (the first number 0), with a hold that is never 0");
		Check(next[8] == -1.0f && next[9] == -1.0f && next[10] == -1.0f && next[11] == -1.0f && doors[2] == 0.0f, "its table says no neighbour on any side, and its door's cell says no door");
		Check(memcmp(cells.data(), cellsBefore.data(), 8 * sizeof(float)) == 0 && memcmp(&cells[12], &cellsBefore[12], 4 * sizeof(float)) == 0
			&& memcmp(next.data(), nextBefore.data(), 8 * sizeof(float)) == 0 && memcmp(&next[12], &nextBefore[12], 4 * sizeof(float)) == 0, "and the other three cells keep every bit, in both");
	}

	// A PASS'S OWN NUMBERS
	{
		float const sound[8] = { 0.25f, 0.5f, 1000.0f, 0.03f, 0.0f, 1000.0f, 1.0f / 60.0f, 3000.0f };
		bool refused = true;

		for (Kind const &kind : kinds)
		{
			for (int place = 0; place < 8; place++)
			{
				float numbers[8];

				memcpy(numbers, sound, sizeof numbers);
				numbers[place] = FromBits(kind.bits);
				refused = refused && !AvPxSent_AllNumbers(numbers, 8);
			}
		}

		Check(AvPxSent_AllNumbers(sound, 8), "a pass's eight numbers, all sound: they are all numbers");
		Check(refused, "each of the 7 kinds in each of the eight places in turn (56 lists): not all numbers, every time");
		Check(AvPxSent_AllNumbers(nullptr, 0) && !AvPxSent_AllNumbers(nullptr, 4) && AvPxSent_AllNumbers(sound, 0), "no numbers at all: yes; a count with no list: no");
	}

	// NOTHING TO READ OR TO WRITE: nothing is done
	{
		std::vector<float> list = { FromBits(0x7FC00000u), 2.0f };
		std::vector<float> const before = list;
		std::vector<uint8_t> mark(2, 0);

		Check(AvPxSent_Mark(nullptr, 2, 1, mark.data()) == 0 && AvPxSent_Mark(list.data(), 2, 1, nullptr) == 0 && AvPxSent_Mark(list.data(), 2, 0, mark.data()) == 0
			&& AvPxSent_Mark(list.data(), 2, 5, mark.data()) == 0 && AvPxSent_Mark(list.data(), 0, 1, mark.data()) == 0 && mark[0] == 0 && mark[1] == 0,
			"marking with no list, no marks, no cells, or 0 or 5 numbers a cell: nothing is marked");
		Check(AvPxSent_LayNoCell(nullptr, 2, 1, kAvPxSentNothing, nullptr) == 0 && AvPxSent_LayNoCell(list.data(), 2, 1, nullptr, nullptr) == 0 && AvPxSent_LayNoCell(list.data(), 2, 0, kAvPxSentNothing, nullptr) == 0
			&& AvPxSent_LayNoCell(list.data(), 2, 5, kAvPxSentNothing, nullptr) == 0 && AvPxSent_LayNoCell(list.data(), 0, 1, kAvPxSentNothing, nullptr) == 0 && SameBits(list, before),
			"laying with no list, no numbers for no cell, no cells, or 0 or 5 numbers a cell: nothing is written");
	}

	// WHAT "NO CELL" IS: numbers themselves, and the ones the passes read as nothing there
	{
		bool numbers = true;

		for (int k = 0; k < 4; k++)
		{
			numbers = numbers && AvPxSent_IsANumber(kAvPxSentNoCell[k]) && AvPxSent_IsANumber(kAvPxSentNone[k]) && AvPxSent_IsANumber(kAvPxSentNothing[k]);
		}

		Check(numbers && kAvPxSentNoCell[0] == 0.0f && kAvPxSentNoCell[2] > 0.0f && kAvPxSentNone[0] == -1.0f && kAvPxSentNone[3] == -1.0f && kAvPxSentNothing[0] == 0.0f,
			"the numbers for no cell are numbers: no ground with a hold over 0 for the cells, -1 for the tables, 0 for the rest");
	}

	// THE CARD'S OWN FILE: one way in, and the look is on it
	std::string const card = FileText(Top() / "avpx" / "renderer" / "shared" / "snow_card_draw.cpp");
	size_t const sendAt = card.find("IDirect3DTexture9 *Send(LPDIRECT3DDEVICE9 device, int x, int z, int numbers, const float *from, const float *noCell, const uint8_t *mark, long long *laid)");
	size_t const sendEnds = sendAt == std::string::npos ? std::string::npos : card.find("\n\t}", sendAt);
	std::string const send = (sendAt != std::string::npos && sendEnds != std::string::npos) ? card.substr(sendAt, sendEnds - sendAt) : std::string();

	Check(!send.empty() && card.find("#include \"card_sent_sound.h\"") != std::string::npos, "SOURCE: the card's file has its one sender, which takes the numbers for no cell, the marks and a count");
	Check(CountOf(card, "D3DPOOL_MANAGED") == 1 && CountOf(send, "D3DPOOL_MANAGED") == 1, "SOURCE: the file makes one kind of picture to fill from the processor, and makes it in the sender only");
	Check(CountOf(card, "LockRect(") == 2 && CountOf(send, "made->LockRect(0, &locked, NULL, 0)") == 1 && CountOf(card, "D3DLOCK_READONLY") == 1,
		"SOURCE: the file opens a picture to write in the sender only (its one other opening is the developer's measure, to read)");

	size_t const copied = send.find("memcpy(to, from + (size_t)row * (size_t)x * (size_t)numbers, (size_t)x * (size_t)numbers * sizeof(float));");
	size_t const looked = send.find("*laid += AvPxSent_LayNoCell(to, (size_t)x, numbers, noCell, mark ? mark + (size_t)row * (size_t)x : nullptr);");
	size_t const closed = send.find("made->UnlockRect(0);");

	Check(CountOf(send, "memcpy(") == 1 && copied != std::string::npos && looked != std::string::npos && closed != std::string::npos && copied < looked && looked < closed,
		"SOURCE: every row the sender copies is looked at, cell by cell, before the picture is closed");
	Check(send.find("if ((numbers != 1 && numbers != 4) || x < 1 || z < 1 || !from || !noCell || !laid)") != std::string::npos, "SOURCE: the sender sends nothing without the numbers for no cell and a count, or for a picture that is not 1 or 4 numbers a cell");

	// (every place the file calls the sender: the statement up to its end names the count it adds to)
	size_t sends = 0, counted = 0;

	for (size_t at = card.find(" Send(device, "); at != std::string::npos; at = card.find(" Send(device, ", at + 1))
	{
		size_t const ends = card.find(';', at);

		sends++;
		counted += (ends != std::string::npos && card.substr(at, ends - at).find(", &laid)") != std::string::npos) ? 1 : 0;
	}

	Check(sends >= 3 && counted == sends, "SOURCE: every picture sent goes through it with its count (" + std::to_string(sends) + " places send, " + std::to_string(counted) + " with a count)");

	char const *const marks[] = {
		"AvPxSent_Mark(inputs.cells.data(), count, 4, none.data())", "AvPxSent_Mark(inputs.lips.data(), count, 4, none.data())", "AvPxSent_Mark(inputs.next.data(), count, 4, none.data())",
		"AvPxSent_Mark(inputs.doors.data(), count, 1, none.data())", "AvPxSent_Mark(inputs.cells1.data(), count, 4, none1.data())", "AvPxSent_Mark(inputs.next1.data(), count, 4, none1.data())",
	};
	bool allMarked = true;

	for (char const *mark : marks)
	{
		allMarked = allMarked && CountOf(card, mark) == 1;
	}

	Check(allMarked, "SOURCE: each of the map's six lists is marked before any is sent: the cells, the lips, the table and the doors into one set of marks, the second sheet's cells and table into its own");
	Check(card.find("THE MAP'S NUMBERS HELD ") != std::string::npos, "SOURCE: and the log says how many numbers and how many grounds, when there are any");

	size_t const passAt = card.find("bool Pass(effectID_t effect, IDirect3DTexture9 *into");
	size_t const passLooks = card.find("if (registers > 0 && !AvPxSent_AllNumbers(numbers, numbers ? (size_t)registers * 4u : 0u))", passAt == std::string::npos ? 0 : passAt);
	size_t const passSends = card.find("seam.ScreenConstants(firstNumbers, numbers, registers);", passAt == std::string::npos ? 0 : passAt);

	Check(passAt != std::string::npos && passLooks != std::string::npos && passSends != std::string::npos && passLooks < passSends && CountOf(card, "seam.ScreenConstants(firstNumbers, numbers, registers);") == 1,
		"SOURCE: a pass looks at its own numbers before it sends them, and is not drawn with one that is none or endless");

	// THE MAP'S PICTURES ARE SENT TALL (water_tall.h): every one goes through the tall sender, which lays "no cell" before the places are named and passes its
	// count on to the one sender
	{
		size_t const tallAt = card.find("IDirect3DTexture9 *SendTall(LPDIRECT3DDEVICE9 device");
		size_t const tallEnds = tallAt == std::string::npos ? std::string::npos : card.find("\n\t}", tallAt);
		std::string const tall = (tallAt != std::string::npos && tallEnds != std::string::npos) ? card.substr(tallAt, tallEnds - tallAt) : std::string();
		size_t const marksLaid = tall.find("!AvPxTall_LayMarks(*mark, card.cellsX, card.cellsZ, card.sheets, markSheet, &tallMarks)");
		size_t const noCellLaid = tall.find("laid += AvPxSent_LayNoCell(tall.data(), tallMarks.size(), (int)numbersACell, noCell, tallMarks.data());");
		size_t const namedAt = tall.find("AvPxTall_NameThePlaces(");
		size_t const sentAt = tall.find("return Send(device, card.cellsX, TallRows(), (int)numbersACell, tall.data(), noCell, nullptr, &laid);");

		Check(marksLaid != std::string::npos && noCellLaid != std::string::npos && namedAt != std::string::npos && sentAt != std::string::npos && marksLaid < noCellLaid && noCellLaid < namedAt && namedAt < sentAt,
			"SOURCE: the tall sender lays each sheet's marks, makes those cells no cell, and only then names the places and sends");

		size_t tallSends = 0, tallCounted = 0;

		for (size_t at = card.find(" SendTall(device, "); at != std::string::npos; at = card.find(" SendTall(device, ", at + 1))
		{
			size_t const ends = card.find(';', at);
			std::string const statement = card.substr(at, ends == std::string::npos ? std::string::npos : ends - at);

			tallSends++;
			tallCounted += statement.find("}, laid") != std::string::npos ? 1 : 0;
		}

		Check(tallSends >= 4 && tallCounted == tallSends && tall.find("const float *noCell, std::initializer_list<std::vector<uint8_t> const *> marks, long long &laid") != std::string::npos,
			"SOURCE: every picture of the map sent tall gives its numbers for no cell, its marks and the count: the tall sender takes no call without them (" + std::to_string(tallSends) + " places send, " + std::to_string(tallCounted) + " with them)");

		// MORE THAN THE PICTURES IS MADE OF THE MAP'S NUMBERS (the doors' two cells, the ghosts' sources and grounds): after the look, nothing reads the build-up's own lists
		size_t const from = card.find("// FROM HERE ON ONLY THE LOOKED-AT LISTS");
		size_t const to = from == std::string::npos ? std::string::npos : card.find("card.inputsVersion = inputs.version;", from);
		std::string const after = (from != std::string::npos && to != std::string::npos) ? card.substr(from, to - from) : std::string();
		char const *const own[] = { "inputs.cells", "inputs.lips", "inputs.next", "inputs.doors" };
		size_t ownRead = 0;

		for (char const *list : own)
		{
			ownRead += CountOf(after, list);
		}

		Check(after.size() > 2000u && ownRead == 0 && CountOf(card, "AvPxSent_LayNoCell(cells0.data(), count, 4, kAvPxSentNoCell, none.data())") == 1
			&& CountOf(card, "AvPxSent_LayNoCell(next1.data(), count, 4, kAvPxSentNone, none1.data())") == 1 && CountOf(card, "AvPxSent_LayNoCell(doors0.data(), count, 1, kAvPxSentNothing, noneDoor.data())") == 1,
			"SOURCE: the map's lists are made sound once, by their marks, and everything after (the pictures, the doors' cells, the ghosts' sources and grounds) is made from those: the build-up's own are read "
			+ std::to_string(ownRead) + " times there");
	}

	// NO OTHER FILE OF THE DIRECT3D 9 RENDERER SENDS A PICTURE OF NUMBERS WITH A POINT (it is the only renderer that steps the card: snow_card_draw.cpp is left out of
	// every other). A picture made to be filled from the processor (not one to draw into) is of whole numbers there, which cannot hold a number that is none: each
	// names such a kind, or takes its kind from its caller in a file that names no kind with a point anywhere (the game's own image loaders)
	{
		int made = 0, withPoint = 0, fromCaller = 0, callerCouldPoint = 0;
		std::string where;
		char const *const folders[2] = { "direct3d9", "shared" };

		for (char const *folder : folders)
		{
			for (std::filesystem::directory_entry const &entry : std::filesystem::recursive_directory_iterator(Top() / "avpx" / "renderer" / folder))
			{
				std::string const name = entry.path().filename().string();

				if (!entry.is_regular_file() || (entry.path().extension() != ".cpp" && entry.path().extension() != ".h") || name == "snow_card_draw.cpp")
				{
					continue;
				}

				std::string const text = FileText(entry.path());
				bool const namesAPoint = text.find("16F") != std::string::npos || text.find("32F") != std::string::npos;

				for (size_t at = text.find("->CreateTexture("); at != std::string::npos; at = text.find("->CreateTexture(", at + 1))
				{
					size_t const ends = text.find(", NULL)", at);
					std::string const statement = text.substr(at, ends == std::string::npos ? std::string::npos : ends - at);

					if (statement.find("D3DUSAGE_RENDERTARGET") != std::string::npos || statement.find("D3DUSAGE_DEPTHSTENCIL") != std::string::npos)
					{
						continue;   // a picture to draw into: the card writes it, nothing is sent
					}

					made++;

					if (statement.find("16F") != std::string::npos || statement.find("32F") != std::string::npos)
					{
						withPoint++;
						where += " " + name;
					}
					else if (statement.find("D3DFMT_") == std::string::npos)
					{
						fromCaller++;
						callerCouldPoint += namesAPoint ? 1 : 0;
						where += namesAPoint ? " " + name : std::string();
					}
				}
			}
		}

		Check(made >= 10 && withPoint == 0, "SOURCE: of the " + std::to_string(made) + " other pictures the Direct3D 9 renderer makes to fill from the processor, none names a kind with a point" + (withPoint ? ":" + where : std::string()));
		Check(callerCouldPoint == 0, "SOURCE: and the " + std::to_string(fromCaller) + " of them that take their kind from their caller are in files that name no kind with a point at all" + (callerCouldPoint ? ":" + where : std::string()));
	}

	printf("\n%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
