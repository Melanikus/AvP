// flow_settings_test.cpp: THE WATER'S PLACED THINGS, AVPXFLOW (avpx/game/weather-water/flow_settings.h). Written 2026-12-24 for the AvP port.
// The item's writer and its hostile reader are the game's AND the editor's, so what they make of each byte is held here:
//   - GOOD ITEMS of the three kinds (a breach, a drain, a door that holds water): written to the bytes the layout says, and read back as written;
//   - HOSTILE ITEMS: a kind that is no kind, a layout of 0, a breaking number from the future, a place or a rate out of its range, a door whose name is no name, an item cut off
//     by its own end: each is left out whole or takes its default and is counted, as the header says, with the key of the first;
//   - THE FIELD TABLE: every field of it is written, read and refused by its own range, by one row that walks the table, so a field added to it is tested by being there.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "flow_settings.h"

using namespace FlowSettings;

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static void Same(std::string const &got, std::string const &wanted, std::string const &what)
{
	Check(got == wanted, what + (got == wanted ? "" : ": got [" + got + "], wanted [" + wanted + "]"));
}

// what the reader makes of an item, in a line: read or not and why, how many fell back and the first one's key, and the numbers that kind holds
static std::string ReadOf(std::vector<unsigned char> const &bytes, int length = -1)
{
	Reading const r = Read(bytes.data(), length < 0 ? (int)bytes.size() : length);

	if (!r.read)
	{
		return "left out [" + r.why + "]";
	}

	Item const &i = r.item;
	std::string out = "read fell " + std::to_string(r.fellBack) + " first [" + r.firstBad + "] kind " + std::to_string(i.kind);

	if (i.kind == kBreach)
	{
		out += " at " + std::to_string(i.atX) + "," + std::to_string(i.atY) + "," + std::to_string(i.atZ) + " to " + std::to_string(i.toX) + "," + std::to_string(i.toY) + "," + std::to_string(i.toZ)
			+ " ml " + std::to_string(i.mlASecond) + " upTo " + std::to_string(i.upToY) + " starts " + std::to_string(i.starts) + " after " + std::to_string(i.after) + " by " + std::to_string(i.byIndex)
			+ " [" + i.byName + "] litres " + std::to_string(i.litresInAll) + " for " + std::to_string(i.forSeconds);
	}
	else if (i.kind == kDrain)
	{
		out += " at " + std::to_string(i.atX) + "," + std::to_string(i.atY) + "," + std::to_string(i.atZ) + " radius " + std::to_string(i.radius) + " ml " + std::to_string(i.mlASecond) + " starts "
			+ std::to_string(i.starts) + " after " + std::to_string(i.after) + " by " + std::to_string(i.byIndex) + " [" + i.byName + "]";
	}
	else
	{
		out += " door " + std::to_string(i.doorIndex) + " [" + i.doorName + "] holds " + std::to_string(i.holds);
	}

	return out;
}

// a game file's text from the top of the repository, line ends as plain \n (SOURCE rows)
static std::string TextOf(char const *path)
{
	std::string text;
	FILE *const file = fopen(path, "rb");

	if (!file)
	{
		return text;
	}

	char buffer[4096];
	size_t got = 0;

	while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
	{
		for (size_t i = 0; i < got; i++)
		{
			if (buffer[i] != '\r')
			{
				text += buffer[i];
			}
		}
	}

	fclose(file);
	return text;
}

static int CountOf(std::string const &text, std::string const &part)
{
	int count = 0;

	for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
	{
		count++;
	}

	return count;
}

static void Name(std::vector<unsigned char> *bytes, int at, char const *name)
{
	for (int i = 0; i < kNameBytes; i++)
	{
		(*bytes)[(size_t)(at + i)] = 0;
	}

	memcpy(bytes->data() + at, name, strlen(name));
}

// a good breach: at 1000,-2000,3000 to 4000,-2000,3000, 5000 ml a second, up to -1000, after 60 seconds, 100000 litres in all, for 300 seconds
static std::vector<unsigned char> Breach()
{
	std::vector<unsigned char> b((size_t)kBreachBytes, 0);
	int const numbers[][2] = { { 0, 1 }, { 4, kBreach }, { 8, 1000 }, { 12, -2000 }, { 16, 3000 }, { 20, 4000 }, { 24, -2000 }, { 28, 3000 }, { 32, 5000 }, { 36, -1000 }, { 40, kAfterSeconds }, { 44, 60 },
		{ 48, 0 }, { 116, 100000 }, { 120, 300 } };

	for (auto const &n : numbers)
	{
		PutNumber(b.data(), n[0], n[1]);
	}

	return b;
}

static std::vector<unsigned char> Drain()
{
	std::vector<unsigned char> b((size_t)kDrainBytes, 0);
	int const numbers[][2] = { { 0, 1 }, { 4, kDrain }, { 8, 500 }, { 12, 100 }, { 16, -700 }, { 20, 800 }, { 24, 2500 }, { 28, kAtStart }, { 32, 0 }, { 36, 0 } };

	for (auto const &n : numbers)
	{
		PutNumber(b.data(), n[0], n[1]);
	}

	return b;
}

static std::vector<unsigned char> Door()
{
	std::vector<unsigned char> b((size_t)kDoorBytes, 0);

	PutNumber(b.data(), 0, 1);
	PutNumber(b.data(), 4, kDoor);
	PutNumber(b.data(), 8, 42);
	Name(&b, 12, "LC-BDR02");
	PutNumber(b.data(), 76, 1);
	return b;
}

int main()
{
	char const *const goodBreach = "read fell 0 first [] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 1 after 60 by 0 [] litres 100000 for 300";

	printf("good items, as the layout says\n");
	Same(ReadOf(Breach()), goodBreach, "a breach");
	Same(ReadOf(Drain()), "read fell 0 first [] kind 2 at 500,100,-700 radius 800 ml 2500 starts 0 after 0 by 0 []", "a drain");
	Same(ReadOf(Door()), "read fell 0 first [] kind 3 door 42 [LC-BDR02] holds 1", "a door that holds water");
	{
		std::vector<unsigned char> b = Breach();

		PutNumber(b.data(), 40, kBySwitch);
		PutNumber(b.data(), 48, 7);
		Name(&b, 52, "valve 1");
		Same(ReadOf(b), "read fell 0 first [] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 2 after 60 by 7 [valve 1] litres 100000 for 300", "a breach a switch starts");
	}
	{
		std::vector<unsigned char> b = Drain();

		PutNumber(b.data(), 28, kBySwitch);
		PutNumber(b.data(), 36, 9);
		Name(&b, 40, "CansEnt Dr02 BUTTON");
		Same(ReadOf(b), "read fell 0 first [] kind 2 at 500,100,-700 radius 800 ml 2500 starts 2 after 0 by 9 [CansEnt Dr02 BUTTON]", "a drain a switch starts, a name with spaces and capitals");
	}
	{
		std::vector<unsigned char> b = Door();

		PutNumber(b.data(), 76, 0);
		Same(ReadOf(b), "read fell 0 first [] kind 3 door 42 [LC-BDR02] holds 0", "a door the water passes");
	}

	printf("hostile items: left out whole\n");
	{
		std::vector<unsigned char> b = Breach();

		PutNumber(b.data(), 4, 0);
		Same(ReadOf(b), "left out [its kind is not a breach, a drain or a door]", "kind 0");
		PutNumber(b.data(), 4, 4);
		Same(ReadOf(b), "left out [its kind is not a breach, a drain or a door]", "kind 4");
		PutNumber(b.data(), 4, -1);
		Same(ReadOf(b), "left out [its kind is not a breach, a drain or a door]", "kind -1");
		b = Breach();
		PutNumber(b.data(), 0, 0);
		Same(ReadOf(b), "left out [its layout is 0]", "layout 0");
		PutNumber(b.data(), 0, 1 | (1 << 16));
		Same(ReadOf(b), "left out [its breaking number is newer than this game knows]", "a breaking number of 1");
		Same(ReadOf(Breach(), 7), "left out [it is too short to hold its version and its kind]", "7 bytes");
		Same(ReadOf(Breach(), 0), "left out [it is too short to hold its version and its kind]", "no bytes");
		Check(!Read(nullptr, 124).read, "no item at all");

		b = Breach();
		PutNumber(b.data(), 8, kFarthest + 1);
		Same(ReadOf(b), "left out [its atX is out of its range]", "a breach's place past the level's box");
		b = Breach();
		PutNumber(b.data(), 16, -kFarthest - 1);
		Same(ReadOf(b), "left out [its atZ is out of its range]", "a breach's place below the level's box");
		b = Breach();
		PutNumber(b.data(), 32, 0);
		Same(ReadOf(b), "left out [its mlASecond is out of its range]", "a breach that lets in nothing");
		PutNumber(b.data(), 32, kMostMlASecond + 1);
		Same(ReadOf(b), "left out [its mlASecond is out of its range]", "a breach past the most it lets in");
		PutNumber(b.data(), 32, -5);
		Same(ReadOf(b), "left out [its mlASecond is out of its range]", "a breach with a negative rate");
		Same(ReadOf(Breach(), 32), "left out [its mlASecond is cut off by its end]", "a breach cut off before its rate");

		std::vector<unsigned char> d = Drain();

		PutNumber(d.data(), 12, 2000000000);
		Same(ReadOf(d), "left out [its atY is out of its range]", "a drain's place far past the box");

		std::vector<unsigned char> o = Door();

		PutNumber(o.data(), 8, -1);
		Same(ReadOf(o), "left out [its doorIndex is out of its range]", "a door with a negative number");
		o = Door();
		Name(&o, 12, "");
		Same(ReadOf(o), "left out [the door's name is no name: its name is empty]", "a door with no name");
		o = Door();
		o[13] = 0x01;
		Same(ReadOf(o), "left out [the door's name is no name: its name has a character that is not plain]", "a door whose name holds a control character");
		o = Door();
		o[14] = 0xFF;
		Same(ReadOf(o), "left out [the door's name is no name: its name has a character that is not plain]", "a door whose name holds a byte past plain");
		o = Door();
		o[40] = 'x';
		Same(ReadOf(o), "left out [the door's name is no name: its name has something after its end]", "a door whose name has something after its end");
		o = Door();

		for (int i = 0; i < kNameBytes; i++)
		{
			o[(size_t)(12 + i)] = 'a';
		}

		Same(ReadOf(o), "left out [the door's name is no name: its name has no end]", "a door whose name has no NUL in its 64 bytes");
		Same(ReadOf(Door(), 70), "left out [the door's name is cut off by its end]", "a door cut off in the middle of its name");
	}

	printf("hostile items: a number takes its default and is counted\n");
	{
		std::vector<unsigned char> b = Breach();

		PutNumber(b.data(), 20, kFarthest + 1);
		Same(ReadOf(b), "read fell 1 first [toX] kind 1 at 1000,-2000,3000 to 1000,-2000,3000 ml 5000 upTo -1000 starts 1 after 60 by 0 [] litres 100000 for 300", "an edge's other end past the box is the first end, counted");
		b = Breach();
		PutNumber(b.data(), 36, kFarthest + 5);
		Same(ReadOf(b), "read fell 1 first [upToY] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -2000 starts 1 after 60 by 0 [] litres 100000 for 300", "the height up to out of its range is the place's own height");
		b = Breach();
		PutNumber(b.data(), 40, 3);
		Same(ReadOf(b), "read fell 1 first [starts] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 0 after 60 by 0 [] litres 100000 for 300", "starts 3 is at the start, counted");
		b = Breach();
		PutNumber(b.data(), 44, 86401);
		Same(ReadOf(b), "read fell 1 first [after] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 1 after 0 by 0 [] litres 100000 for 300", "after 86401 seconds is 0, counted");
		b = Breach();
		PutNumber(b.data(), 116, -1);
		PutNumber(b.data(), 120, 86401);
		Same(ReadOf(b), "read fell 2 first [litresInAll] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 1 after 60 by 0 [] litres 0 for 0", "a total below 0 and a time past a day are none, counted");
		b = Breach();
		PutNumber(b.data(), 40, kBySwitch);
		Same(ReadOf(b), "read fell 1 first [by] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 0 after 60 by 0 [] litres 100000 for 300", "a switch with no name starts with the level, counted: never guessed");
		b = Breach();
		PutNumber(b.data(), 40, kBySwitch);
		Name(&b, 52, "valve");
		b[53] = 0x7F;
		Same(ReadOf(b), "read fell 1 first [by] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 0 after 60 by 0 [] litres 100000 for 300", "a switch whose name holds a byte that is not plain");
		Same(ReadOf(Breach(), 36), "read fell 6 first [upToY] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -2000 starts 0 after 0 by 0 [] litres 0 for 0", "a breach cut off after its rate: the six fields after it take their default, counted");
		Same(ReadOf(Breach(), 120), "read fell 1 first [forSeconds] kind 1 at 1000,-2000,3000 to 4000,-2000,3000 ml 5000 upTo -1000 starts 1 after 60 by 0 [] litres 100000 for 0", "a breach cut off before its last number");

		std::vector<unsigned char> d = Drain();

		PutNumber(d.data(), 20, 99);
		Same(ReadOf(d), "read fell 1 first [radius] kind 2 at 500,100,-700 radius 500 ml 2500 starts 0 after 0 by 0 []", "a drain's radius of 99 is 500, counted");
		PutNumber(d.data(), 20, 20001);
		Same(ReadOf(d), "read fell 1 first [radius] kind 2 at 500,100,-700 radius 500 ml 2500 starts 0 after 0 by 0 []", "a drain's radius of 20001 is 500, counted");
		PutNumber(d.data(), 20, 100);
		PutNumber(d.data(), 24, 0);
		Same(ReadOf(d), "read fell 0 first [] kind 2 at 500,100,-700 radius 100 ml 0 starts 0 after 0 by 0 []", "a drain of 0 takes all that reaches it, as written");
		PutNumber(d.data(), 24, -1);
		Same(ReadOf(d), "read fell 1 first [mlASecond] kind 2 at 500,100,-700 radius 100 ml 0 starts 0 after 0 by 0 []", "a drain with a negative rate takes all, counted");

		std::vector<unsigned char> o = Door();

		PutNumber(o.data(), 76, 2);
		Same(ReadOf(o), "read fell 1 first [holds] kind 3 door 42 [LC-BDR02] holds 1", "holds 2 is 1, counted");
		Same(ReadOf(Door(), 76), "read fell 1 first [holds] kind 3 door 42 [LC-BDR02] holds 1", "a door cut off after its name: holds is 1, counted");
	}

	printf("a layout newer than this game's is read as far as it knows\n");
	{
		std::vector<unsigned char> b = Breach();

		b.resize(140, 0);
		PutNumber(b.data(), 0, 2);
		PutNumber(b.data(), 124, 12345);
		Same(ReadOf(b), goodBreach, "a layout 2 breach that is longer: the fields this game knows, the rest skipped");
	}

	printf("the writer: the same bytes the reader takes, and what it holds\n");
	{
		for (int kind : { (int)kBreach, (int)kDrain, (int)kDoor })
		{
			std::vector<unsigned char> source = kind == kBreach ? Breach() : (kind == kDrain ? Drain() : Door());
			Reading const first = Read(source.data(), (int)source.size());
			unsigned char out[kBreachBytes];
			int length = 0;
			int const held = Write(first.item, out, &length);

			Check(first.read && held == 0 && length == BytesOf(kind) && memcmp(out, source.data(), (size_t)length) == 0, "kind " + std::to_string(kind) + ": an item read is written back to the bytes it came from (" + std::to_string(length) + " bytes)");
		}

		Item item;
		unsigned char out[kBreachBytes];
		int length = 99;

		Check(Write(item, out, &length) == -1 && length == 0, "an item with no kind writes nothing");

		item.kind = kBreach;
		item.atX = kFarthest + 1;
		item.mlASecond = 5;
		Check(Write(item, out, &length) == -1 && length == 0, "a breach with a place out of its range writes nothing");

		item.atX = 0;
		item.mlASecond = 0;
		Check(Write(item, out, &length) == -1 && length == 0, "a breach that lets in nothing writes nothing");

		item.mlASecond = 5;
		item.toX = 4;
		item.toY = 5;
		item.toZ = -kFarthest - 7;
		item.upToY = kFarthest + 1;
		item.after = -3;
		int const held = Write(item, out, &length);

		Check(held == 3 && length == kBreachBytes && NumberAt(out, 28) == item.atZ && NumberAt(out, 36) == item.atY && NumberAt(out, 44) == 0, "an edge's end, the height up to and a time out of their ranges are written as what the reader would take, and counted: " + std::to_string(held));

		Item door;

		door.kind = kDoor;
		door.doorIndex = 3;
		door.doorName = "Door 1";
		Check(Write(door, out, &length) == 0 && length == kDoorBytes && Read(out, length).read && Read(out, length).item.doorName == "Door 1", "a door is written with its name, and read back");

		door.doorName = "";
		Write(door, out, &length);
		Check(!Read(out, length).read, "a door with no name is written, and the reader leaves it out: the editor's own check comes first");
	}

	printf("two items, one door\n");
	{
		int a = 0, b = 0;
		std::vector<const void *> taken;

		Check(DoorTaken(&taken, &a) && taken.size() == 1, "the first item for a door takes it");
		Check(!DoorTaken(&taken, &a) && taken.size() == 1, "a second item for the same door is left out, and the door is noted once");
		Check(DoorTaken(&taken, &b) && taken.size() == 2, "an item for another door takes that door");
		Check(!DoorTaken(&taken, nullptr) && !DoorTaken(nullptr, &a), "no door, or nowhere to note one: never taken");
		Check(!DoorTaken(&taken, &b) && !DoorTaken(&taken, &a) && taken.size() == 2, "each door is taken once however many items name it, in any order");
	}

	printf("the field table: one row walks it\n");
	{
		bool places = true, ranges = true, keys = true, none = true;
		int readOk = 0, refusedOk = 0, total = 0, outOk = 0;

		for (int k = 0; k < kFieldCount; k++)
		{
			Field const &f = kFields[k];

			bool const overlapsName = NameAt(f.kind) > 0 && f.at < NameAt(f.kind) + kNameBytes && f.at + 4 > NameAt(f.kind);

			places = places && f.kind >= kBreach && f.kind <= kDoor && f.at >= 8 && f.at % 4 == 0 && f.at + 4 <= BytesOf(f.kind) && !overlapsName;
			ranges = ranges && f.least <= f.most && f.least <= f.byDefault && f.byDefault <= f.most && f.key && f.key[0] && f.words && f.words[0];
			keys = keys && f.into;

			for (int j = 0; j < k; j++)
			{
				none = none && !(kFields[j].kind == f.kind && kFields[j].at == f.at) && !(kFields[j].kind == f.kind && std::string(kFields[j].key) == f.key);
			}

			std::vector<unsigned char> base = f.kind == kBreach ? Breach() : (f.kind == kDrain ? Drain() : Door());

			// every value in the range is read back from its place: the least, the most and the default
			for (int value : { f.least, f.most, f.byDefault })
			{
				std::vector<unsigned char> b = base;

				PutNumber(b.data(), f.at, value);

				if (f.into == &Item::starts && value == kBySwitch)
				{
					Name(&b, NameAt(f.kind), "sw");   // a switch to start it needs its name
				}

				Reading const r = Read(b.data(), (int)b.size());

				total++;
				readOk += (r.read && r.item.*f.into == value) ? 1 : 0;
			}

			// one outside either end: a field that cannot be done without leaves the item out; any other takes its default (or the field it follows) and is counted
			for (int value : { f.least - 1, f.most + 1 })
			{
				std::vector<unsigned char> b = base;

				PutNumber(b.data(), f.at, value);

				Reading const r = Read(b.data(), (int)b.size());
				bool const good = f.needed ? !r.read : (r.read && r.fellBack >= 1 && r.firstBad == f.key);

				refusedOk += good ? 1 : 0;
				outOk++;
			}
		}

		Check(places, "every field's four bytes lie inside its kind's item, at a multiple of four, and clear of the name");
		Check(ranges && keys, "every field has its words, its key, a place to read into, and a default inside its range");
		Check(none, "no two fields of a kind share a place or a key");
		Check(readOk == total, "each field's least, most and default is read from its place: " + std::to_string(readOk) + " of " + std::to_string(total));
		Check(refusedOk == outOk, "a value one outside either end leaves the item out for a needed field, and is counted with its key for any other: " + std::to_string(refusedOk) + " of " + std::to_string(outOk));
	}

	printf("the game's side: the walk hands each item to the reader, the level keeps them and lets them go\n");
	{
		std::string const projload = TextOf("avpx/game/levels/projload.cpp");
		std::string const rules = TextOf("avpx/game/levels/avpx_data_rules.cpp");

		Check(CountOf(projload, "case 'L': TakeFlow(level, file, found.record, found.item, found.body, found.bytes); break;") == 1, "projload.cpp gives each item of the walk to TakeFlow, with the level's own list");
		Check(CountOf(projload, "FlowSettings::DoorTaken(&levelFlowDoors, door)") == 1 && CountOf(projload, "levelFlowDoors.clear();") == 1 && CountOf(projload, "this door has its item already") == 1, "projload.cpp leaves out a second item for a door that has one, says so, and forgets the doors with the level");
		Check(CountOf(projload, "levelFlow.clear();") == 1 && CountOf(projload, "levelFlow.push_back(placed);") == 1, "projload.cpp keeps an item once it is read and its door or switch looked for, and lets them all go with the level");
		Check(CountOf(projload, "FlowSettings::Read(reinterpret_cast<const unsigned char *>(body), bytes)") == 1 && CountOf(projload, "FlowSettings::MostOf(kind)") >= 2, "projload.cpp reads an item only through FlowSettings::Read, and holds each kind to the game's most");
		Check(CountOf(rules, "!memcmp(here, \"AVPXFLOW\", 8)") == 1 && CountOf(rules, "one.kind == 'P' || one.kind == 'L'") == 1, "the walk knows AVPXFLOW as kind L and unpacks it as one record per kind");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
