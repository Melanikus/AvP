// The test of the save layout's table, read from the game's own text: which behaviour types name which kind of block (avpx/game/levels/save_layout_map.cpp), against
// what the loader's switch in savegame.cpp does with each of them. Written 2026-12-22 for the AvP port ("saves load everywhere", save_layout_map.h).
//
// WHY A TEST THAT READS TEXT. The table is a list of rows, behaviour type -> kind, and the loader is a switch, behaviour type -> a function that reads one struct. If a row
// names the wrong kind (a grenade's number on the rocket's kind), the block would be refused or, worse, converted by the wrong map; if a loader is added and has no row, its
// block would be copied as it is, and would differ from build to build. Nothing the compiler checks says the two agree, and no test links the game's .cpp files for it. So the
// test reads both texts and holds them to one list, written here: every loader there is, and what it does about the layout.
//
// WHAT IT CHECKS:
//   - every loader in the switch is in the list below, as MAPPED (its behaviours have rows, and each row's kind is the one named here) or as UNMAPPED (its block holds no
//     pointer and no long and nothing that moves between builds, proved by the placement check of every one of those structs on MSVC x86 and x64 and gcc 32 and 64; it has no row);
//   - every row is of a behaviour that the switch sends to a mapped loader, and its kind is that loader's;
//   - every kind named here is a row at least once, and every row's kind is declared in save_layout_map.cpp;
//   - a loader that is new (in the switch, not in the list) fails, saying so: that is the point. It is added to the list, mapped or unmapped, with its proof.
//
// WHAT IT DOES NOT CHECK: that a map is right (the compiler checks the map against the struct, save_layout_*_test the converter) or that the struct is the loader's own.

#include <stdio.h>
#include <string.h>

#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

static int checksFailed = 0;
static int checksRun = 0;

static void Check(bool good, const std::string &what)
{
	checksRun++;

	if (!good)
	{
		checksFailed++;
		printf("FAILED: %s\n", what.c_str());
	}
}

// Reads a file of the game as text. /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it.
static std::string ReadSourceFile(char const *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string text = all.str();
	std::string clean;

	for (char c : text)
	{
		if (c != '\r')
		{
			clean += c;
		}
	}

	return clean;
}

// every loader in the game's switch, and what the layout does about it. A mapped one names its kind; an unmapped one has the empty string.
struct LoaderRule { const char *loader; const char *kind; };

static const LoaderRule kLoaders[] =
{
	// mapped: the 27 kinds (a loader of a kind whose struct has a pointer, a long, a bit-field that moves, or padding)
	{ "LoadStrategy_Player", "kSaveLayoutPlayer" },
	{ "LoadStrategy_LightFx", "kSaveLayoutLightFx" },
	{ "LoadStrategy_Alien", "kSaveLayoutAlien" },
	{ "LoadStrategy_Autogun", "kSaveLayoutAutogun" },
	{ "LoadStrategy_Corpse", "kSaveLayoutCorpse" },
	{ "LoadStrategy_FaceHugger", "kSaveLayoutFaceHugger" },
	{ "LoadStrategy_Marine", "kSaveLayoutMarine" },
	{ "LoadStrategy_Predator", "kSaveLayoutPredator" },
	{ "LoadStrategy_Queen", "kSaveLayoutQueen" },
	{ "LoadStrategy_Xenoborg", "kSaveLayoutXenoborg" },
	{ "LoadStrategy_Grenade", "kSaveLayoutGrenade" },
	{ "LoadStrategy_ClusterGrenade", "kSaveLayoutClusterGrenade" },
	{ "LoadStrategy_FlareGrenade", "kSaveLayoutFlareGrenade" },
	{ "LoadStrategy_ProxGrenade", "kSaveLayoutProxGrenade" },
	{ "LoadStrategy_Rocket", "kSaveLayoutRocket" },
	{ "LoadStrategy_PPPlasmaBolt", "kSaveLayoutPPPlasma" },
	{ "LoadStrategy_PulseGrenade", "kSaveLayoutPulseGrenade" },
	{ "LoadStrategy_Molotov", "kSaveLayoutPulseGrenade" },            // a molotov is saved in a PULSE_GRENADE_SAVE_BLOCK (SaveStrategy_Molotov)
	{ "LoadStrategy_M79Grenade", "kSaveLayoutM79Grenade" },           // three behaviours reach it (M79Grenade, M79FireGrenade, M79FragGrenade)
	{ "LoadStrategy_PredatorEnergyBolt", "kSaveLayoutPredatorEnergyBolt" },
	{ "LoadStrategy_FrisbeeEnergyBolt", "kSaveLayoutPredatorEnergyBolt" },   // the frisbee's bolt is saved in the predator's bolt block
	{ "LoadStrategy_PredatorDisc", "kSaveLayoutPredatorDisc" },
	{ "LoadStrategy_SpearBolt", "kSaveLayoutSpearBolt" },
	{ "LoadStrategy_Frisbee", "kSaveLayoutFrisbee" },
	{ "LoadStrategy_Grapple", "kSaveLayoutGrapple" },
	{ "LoadStrategy_Debris", "kSaveLayoutDebris" },
	{ "LoadStrategy_HierarchicalDebris", "kSaveLayoutHierDebris" },
	{ "LoadStrategy_InanimateObject", "kSaveLayoutInanimateObject" },
	{ "LoadStrategy_PlatformLift", "kSaveLayoutPlatformLift" },

	// unmapped: the struct is the same size and the same layout on every build and holds no pointer and no long, so the block is copied as it is (the placement check
	// of each, on MSVC x86 and x64 and gcc 32 and 64, is the proof; a struct that fails it gets a map and moves up)
	{ "LoadStrategy_LiftDoor", "" },
	{ "LoadStrategy_ProxDoor", "" },
	{ "LoadStrategy_SwitchDoor", "" },
	{ "LoadStrategy_BinarySwitch", "" },
	{ "LoadStrategy_LinkSwitch", "" },
	{ "LoadStrategy_Generator", "" },
	{ "LoadStrategy_PlacedSound", "" },
	{ "LoadStrategy_Message", "" },
	{ "LoadStrategy_MissionComplete", "" },
	{ "LoadStrategy_TrackObject", "" },
	{ "LoadStrategy_Fan", "" },
	{ "LoadStrategy_PlacedLight", "" },
	{ "LoadStrategy_VideoScreen", "" },
	{ "LoadStrategy_SelfDestruct", "" },
	{ "LoadStrategy_ParticleGenerator", "" },
	{ "LoadStrategy_DeathVolume", "" },
	{ "LoadStrategy_ThrownStaff", "" },
	{ "LoadStrategy_PlacedHierarchy", "" },   // its block's size depends on the model (bh_placed_hierarchy.cpp): no fixed size to hold to
};

static const char *KindOfLoader(const std::string &loader, bool *known)
{
	for (const LoaderRule &r : kLoaders)
	{
		if (loader == r.loader)
		{
			*known = true;
			return r.kind;
		}
	}

	*known = false;
	return "";
}

int main()
{
	const std::string saves = ReadSourceFile("avpx/game/levels/savegame.cpp");
	const std::string table = ReadSourceFile("avpx/game/levels/save_layout_map.cpp");

	Check(!saves.empty() && !table.empty(), "the two source files are read");

	// the loader's switch: from `switch(header->bhvr_type)` to the end of its block. Each `case I_BehaviourX :` (they may be stacked) goes to the first loader call after it.
	std::map<std::string, std::string> loaderOf;   // behaviour -> loader
	std::vector<std::string> loadersSeen;
	{
		const std::string::size_type begin = saves.find("switch(header->bhvr_type)");
		Check(begin != std::string::npos, "the loader's switch is found in savegame.cpp");

		if (begin != std::string::npos)
		{
			const std::string::size_type end = saves.find("\n}", begin);
			const std::string sw = saves.substr(begin, end - begin);
			std::vector<std::string> pending;
			std::istringstream lines(sw);
			std::string line;

			while (std::getline(lines, line))
			{
				const std::string::size_type c = line.find("case I_Behaviour");

				if (c != std::string::npos)
				{
					const std::string::size_type e = line.find_first_of(" :\t", c + 5);
					pending.push_back(line.substr(c + 5, e - c - 5));
					continue;
				}

				const std::string::size_type l = line.find("LoadStrategy_");

				if (l != std::string::npos && !pending.empty())
				{
					const std::string::size_type e = line.find('(', l);
					const std::string loader = line.substr(l, e - l);

					for (const std::string &b : pending)
					{
						loaderOf[b] = loader;
					}

					loadersSeen.push_back(loader);
					pending.clear();
				}
			}
		}
	}

	Check(loaderOf.size() > 40, "the switch has the number of behaviours it has (read " + std::to_string(loaderOf.size()) + ")");

	// the table's rows: `{ I_BehaviourX, &kSaveLayoutY },`
	std::map<std::string, std::string> kindOf;   // behaviour -> kind
	{
		std::string::size_type at = 0;

		while ((at = table.find("{ I_Behaviour", at)) != std::string::npos)
		{
			const std::string::size_type comma = table.find(',', at);
			const std::string::size_type amp = table.find('&', comma);
			const std::string::size_type close = table.find_first_of(" }", amp);

			if (comma == std::string::npos || amp == std::string::npos || close == std::string::npos)
			{
				break;
			}

			std::string behaviour = table.substr(at + 2, comma - at - 2);
			std::string kind = table.substr(amp + 1, close - amp - 1);
			Check(kindOf.find(behaviour) == kindOf.end(), "a behaviour has one row: " + behaviour);
			kindOf[behaviour] = kind;
			at = close;
		}
	}

	Check(kindOf.size() == 31, "the table has 31 rows (27 kinds, the molotov, two more M79 behaviours, the frisbee's bolt): read " + std::to_string(kindOf.size()));

	// every loader of the switch is in the list
	for (const std::string &loader : loadersSeen)
	{
		bool known;
		KindOfLoader(loader, &known);
		Check(known, loader + " is in the switch and is not in this test's list: say whether its block is mapped (and give it a row) or the same on every build (and run the placement check on its struct)");
	}

	// every behaviour of the switch: a mapped loader has the row with its kind, an unmapped one has none
	for (const auto &e : loaderOf)
	{
		bool known;
		const std::string wanted = KindOfLoader(e.second, &known);

		if (!known)
		{
			continue;   // said above
		}

		const auto row = kindOf.find(e.first);

		if (wanted.empty())
		{
			Check(row == kindOf.end(), e.first + " goes to " + e.second + ", whose block is the same on every build, and has a row anyway");
		}
		else
		{
			Check(row != kindOf.end() && row->second == wanted, e.first + " goes to " + e.second + " and its row names " + (row == kindOf.end() ? std::string("nothing") : row->second) + ", not " + wanted);
		}
	}

	// every row is of a behaviour the switch knows
	std::set<std::string> kindsNamed;

	for (const auto &r : kindOf)
	{
		Check(loaderOf.find(r.first) != loaderOf.end(), "the row of " + r.first + " is of a behaviour that the loader's switch does not send anywhere");
		kindsNamed.insert(r.second);

		// each kind is declared in the table's own file
		Check(table.find("extern const SaveLayoutKind " + r.second + ";") != std::string::npos, r.second + " is declared in save_layout_map.cpp");
	}

	// every mapped loader has at least one behaviour (a loader in the list that the switch lost would hide a deleted case)
	for (const LoaderRule &rule : kLoaders)
	{
		bool seen = false;

		for (const std::string &l : loadersSeen)
		{
			seen = seen || l == rule.loader;
		}

		Check(seen, std::string(rule.loader) + " is in this test's list and not in the loader's switch any more");
	}

	// the 27 kinds are each named by a row
	Check(kindsNamed.size() == 27, "27 kinds are named by the rows: read " + std::to_string(kindsNamed.size()));

	printf("save_layout_rows_test: %d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
