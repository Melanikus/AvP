// The generator lookups test: a level's generators get the same extra data and IDs from a Generator_Lookups (avp_chunk.hpp) as from
// the old walks, and with one the game's setup of a level takes a time that grows with its generators, not with their square.
// Written 2026-12-06 for the AvP port.
//
// THE PROBLEM. A generator finds its extra data chunk by walking every chunk beside it for the one with its name
// (AVP_Generator_Chunk::get_extra_data_chunk), and finds the level's name for its ID by walking every chunk of the environment chunk
// (CalculateID). The game's setup asks each generator several times, so G generators cost about G x G steps, and G generators beside
// M more chunks in the environment chunk about G x M. Measured 2026-12-06 with the game's Release switches: the setup's calls for
// 1,024, 2,048 and 4,096 generators took 0.15, 0.57 and 2.19 s for the extra data alone, and 21,845 generators a minute; CalculateID
// for 2,048 generators beside 2,048, 4,096 and 8,192 more RIFFNAMEs took 0.31, 0.66 and 1.64 s. A level file can hold more of both.
// Now the game's setup makes a Generator_Lookups around its loops over the generators, which finds every answer in one walk.
//
// WHAT IT TESTS
//
// The levels are built in memory as bytes and made by the game's own chunk code. No file is read or written.
//   1. The rules. A level made to hit each of them: an extra data chunk before its generator; a generator with none; two extra data
//      chunks of one name (the first is the one); one with no name chunk (passed over); two generators of one name (both get it); one
//      with two name chunks (only the first counts); an empty name; an advanced generator with its settings and its other places; and
//      two RIFFNAMEs (the first is the level's name). For every generator, with a Generator_Lookups and without, the extra data chunk,
//      the extended settings, the other places and the ID are what the old code gives (copied below from b6c66634) and what the level
//      was made to give. One ID is pinned to its number, worked out apart from the game's code.
//   2. A level with no RIFFNAME: every ID is 0 both ways, as it was.
//   3. How long the answers last. While a Generator_Lookups answers, an extra data chunk made after it isn't seen; when it goes, the walk
//      sees it. One made while another answers for the same generators answers for none of them, and when it goes, the first still does.
//   4. The time, for every generator of a level of G generators beside G more RIFFNAMEs, and of 8G beside 8G (one step each takes 8
//      times as long, and the walks 64 times):
//      - without a Generator_Lookups, the old walks for the extra data and for the IDs: 8G take more than 24 times as long as G (the
//        square law, so the test can tell it);
//      - inside one, made for the level each time, the calls setup_generators makes for a generator: one round for 2,048 generators
//        takes under 0.05 s (a walk left in takes a quarter of a second or more, and fails here rather than running for minutes
//        below), and 8G take less than 24 times as long as G (plus 0.01 s), and under a second.
//      Built with the address sanitizer, as tests.yml's sanitizer job builds every test, those two times in seconds are 10 times as
//      long, and the line says so (SanitizerSlowerBy, below). The ones that compare two times are the same.
//   5. The game makes one: setup_generators (object_setup.cpp) and InitNPCs (npcsetup.cpp), before their loops over the generators.
//
// RED FIRST: on b6c66634 with this test and the new avp_chunk.hpp and avp_chunk.cpp, 5 fails (the game's setup doesn't make one) and the
// rest passes; the old walks are what 4 times without one.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <windows.h>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "avp_chunk.hpp"
#include "md5.h"

// The chunk code can open files, through these two functions from another part of the game. This test only gives it bytes in memory,
// so they answer that there is no such file.
HANDLE avp_CreateFile(const char *, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
{
	return INVALID_HANDLE_VALUE;
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

// The memory code stops the game through these if the computer runs out of memory. Here that stops the test, and what it says is the
// last line of the output.
void avp_MessageBox(const char * message, int)
{
	puts(message);
}

void avp_exit(int code)
{
	exit(code);
}

void LogErrorStringC(const char *)
{
}

// The memory code tells the game's sounds about memory that's about to go. There are no sounds in this test.
void Sound_ForgetAddressesInside(const void *, size_t)
{
}

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, std::string const & what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());
	checksRun++;

	if (!passed)
	{
		checksFailed++;
	}
}

// ---- building a level's bytes

// One chunk: its name of 8 letters, its size with its 12-byte header, then what it holds
static void Put(std::vector<char> & out, char const * id, std::vector<char> const & data)
{
	int const size = (int)(12 + data.size());
	char head[12];

	memcpy(head, id, 8);
	memcpy(head + 8, &size, 4);
	out.insert(out.end(), head, head + 12);
	out.insert(out.end(), data.begin(), data.end());
}

static void PutInt(std::vector<char> & out, int number)
{
	char bytes[4];

	memcpy(bytes, &number, 4);
	out.insert(out.end(), bytes, bytes + 4);
}

// A name and its zero, padded to a whole number of 4 bytes
static std::vector<char> Name(std::string const & name)
{
	std::vector<char> bytes(name.begin(), name.end());

	bytes.push_back(0);

	while (bytes.size() % 4)
	{
		bytes.push_back(0);
	}

	return bytes;
}

// A generator: its place 12 bytes, its turn 4, its type 4 (0, a generator), its flags 4, four single bytes, then its name
static void PutGenerator(std::vector<char> & out, std::string const & name, int flags)
{
	std::vector<char> data(28, 0);

	memcpy(data.data() + 20, &flags, 4);

	std::vector<char> const bytes = Name(name);

	data.insert(data.end(), bytes.begin(), bytes.end());
	Put(out, "AVPGENER", data);
}

// An extra data chunk holding a name chunk for each of names, and the settings and other places when asked
static void PutExtraData(std::vector<char> & out, std::vector<std::string> const & names, bool settingsAndPlaces)
{
	std::vector<char> extra;

	for (std::string const & name : names)
	{
		Put(extra, "AVPGENNM", Name(name));
	}

	if (settingsAndPlaces)
	{
		// the settings: rate, rate's rise, then four single bytes and two spare numbers (20 bytes), then the weights, which start with
		// their own size (here their size field and the 15 weights, all 0)
		std::vector<char> settings(20, 0);

		PutInt(settings, 64);
		settings.resize(settings.size() + 60, 0);
		Put(extra, "GENEXSET", settings);

		// the other places: a group, a spare number, and a count of 0 places
		std::vector<char> places;

		PutInt(places, 1);
		PutInt(places, 0);
		PutInt(places, 0);
		Put(extra, "ALTLOCAT", places);
	}

	Put(out, "AVPGENEX", extra);
}

// The level: an environment chunk holding its RIFFNAMEs (if any), and the special objects chunk with what special holds
static std::vector<char> Level(std::vector<std::string> const & levelNames, std::vector<char> const & special)
{
	std::vector<char> environment;

	for (std::string const & name : levelNames)
	{
		Put(environment, "RIFFNAME", Name(name));
	}

	Put(environment, "SPECLOBJ", special);

	std::vector<char> level;

	Put(level, "REBENVDT", environment);
	return level;
}

// A level made by the game's chunk code, from bytes. The file chunk holds it, and throws it away when it goes.
struct MadeLevel
{
	File_Chunk file;
	Chunk_With_Children * environment = 0;
	Special_Objects_Chunk * special = 0;

	explicit MadeLevel(std::vector<char> const & bytes)
	{
		Parent_File = &file;
		environment = (Chunk_With_Children *)file.DynCreate(bytes.data());
		special = environment ? (Special_Objects_Chunk *)environment->lookup_single_child("SPECLOBJ") : 0;
	}

	bool Made() const
	{
		return special && file.error_code == 0;
	}

	std::vector<AVP_Generator_Chunk *> Generators() const
	{
		std::vector<AVP_Generator_Chunk *> all;
		List<Chunk *> list;

		special->lookup_child("AVPGENER", list);

		for (LIF<Chunk *> each(&list); !each.done(); each.next())
		{
			all.push_back((AVP_Generator_Chunk *)each());
		}

		return all;
	}

	std::vector<Chunk *> ExtraData() const
	{
		std::vector<Chunk *> all;
		List<Chunk *> list;

		special->lookup_child("AVPGENEX", list);

		for (LIF<Chunk *> each(&list); !each.done(); each.next())
		{
			all.push_back(each());
		}

		return all;
	}
};

// ---- the old code, avp_chunk.cpp at b6c66634, written with what any code may use

static AVP_Generator_Extra_Data_Chunk * OldExtraData(Chunk_With_Children * special, char const * name)
{
	List<Chunk *> chlist;
	special->lookup_child("AVPGENEX", chlist);
	if (!chlist.size()) return 0;

	for (LIF<Chunk *> chlif(&chlist); !chlif.done(); chlif.next())
	{
		AVP_Generator_Extra_Data_Chunk * agedc = (AVP_Generator_Extra_Data_Chunk *)chlif();
		List<Chunk *> chlist2;
		agedc->lookup_child("AVPGENNM", chlist2);
		if (chlist2.size())
		{
			const char * ename = ((AVP_Generator_Extra_Name_Chunk *)chlist2.first_entry())->name;
			if (!strcmp(name, ename))
			{
				return agedc;
			}
		}
	}

	return 0;
}

static ObjectID OldID(Chunk_With_Children * environment, char const * name)
{
	ObjectID retval = { 0, 0 };
	List<Chunk *> chlist;
	environment->lookup_child("RIFFNAME", chlist);
	if (!chlist.size()) return retval;
	std::string Name(((RIF_Name_Chunk *)chlist.first_entry())->rif_name);

	Name += name;
	char buffer[16];
	md5_buffer(Name.c_str(), (unsigned int)Name.size(), &buffer[0]);
	buffer[7] = 0;
	memcpy(&retval, buffer, sizeof(retval));
	return retval;
}

static bool SameID(ObjectID const & a, ObjectID const & b)
{
	return a.id1 == b.id1 && a.id2 == b.id2;
}

// Everything a generator answers, asked the way the game asks
struct Answers
{
	AVP_Generator_Extra_Data_Chunk * extra;
	AVP_Generator_Extended_Settings_Chunk * settings;
	Object_Alternate_Locations_Chunk * places;
	ObjectID id;
};

static Answers Ask(AVP_Generator_Chunk * agc)
{
	Answers answers;

	answers.extra = agc->get_extra_data_chunk();
	answers.settings = agc->get_extended_settings();
	answers.places = agc->get_alternate_locations_chunk();
	answers.id = agc->CalculateID();
	return answers;
}

static bool SameAnswers(Answers const & a, Answers const & b)
{
	return a.extra == b.extra && a.settings == b.settings && a.places == b.places && SameID(a.id, b.id);
}

// ---- 1. the rules

static void TestTheRules()
{
	puts("1. The rules, with a Generator_Lookups and without:");

	std::vector<char> special;
	int const advanced = AVPGENFLAG_ADVANCEDGENERATOR;

	PutExtraData(special, { "early" }, false);       // extra data 0
	PutGenerator(special, "early", 0);
	PutGenerator(special, "plain", 0);
	PutGenerator(special, "dup", 0);
	PutExtraData(special, {}, false);                // extra data 1: no name chunk
	PutExtraData(special, { "dup" }, false);         // extra data 2: the first "dup"
	PutExtraData(special, { "dup" }, false);         // extra data 3: never the one
	PutGenerator(special, "twin", 0);
	PutGenerator(special, "twin", 0);
	PutExtraData(special, { "twin" }, false);        // extra data 4
	PutExtraData(special, { "first", "second" }, false); // extra data 5: only "first" counts
	PutGenerator(special, "first", 0);
	PutGenerator(special, "second", 0);
	PutExtraData(special, { "" }, false);            // extra data 6: an empty name
	PutGenerator(special, "", 0);
	PutGenerator(special, "advanced", advanced);
	PutExtraData(special, { "advanced" }, true);     // extra data 7: with its settings and its other places

	MadeLevel level(Level({ "rulesA", "rulesB" }, special));

	Check(level.Made(), "the level is made, with no error");

	if (!level.Made())
	{
		return;
	}

	std::vector<AVP_Generator_Chunk *> const generators = level.Generators();
	std::vector<Chunk *> const extras = level.ExtraData();

	// what each generator was made to get: the extra data chunk's place in the list, or -1 for none
	struct Expected
	{
		char const * name;
		int extra;
	};

	Expected const expected[] = {
		{ "early", 0 }, { "plain", -1 }, { "dup", 2 }, { "twin", 4 }, { "twin", 4 }, { "first", 5 }, { "second", -1 }, { "", 6 },
		{ "advanced", 7 },
	};
	size_t const count = sizeof(expected) / sizeof(expected[0]);

	Check(generators.size() == count && extras.size() == 8, "the level holds its 9 generators and 8 extra data chunks");

	if (generators.size() != count || extras.size() != 8)
	{
		return;
	}

	std::vector<Answers> walked;

	for (AVP_Generator_Chunk * const agc : generators)
	{
		walked.push_back(Ask(agc));
	}

	std::vector<Answers> lookedUp;

	{
		Generator_Lookups const lookups(level.special);

		for (AVP_Generator_Chunk * const agc : generators)
		{
			lookedUp.push_back(Ask(agc));
		}
	}

	int sameBothWays = 0, asTheOldCode = 0, asMade = 0;

	for (size_t i = 0; i < count; i++)
	{
		AVP_Generator_Chunk * const agc = generators[i];
		Chunk * const madeToGet = expected[i].extra < 0 ? 0 : extras[(size_t)expected[i].extra];

		sameBothWays += SameAnswers(walked[i], lookedUp[i]) ? 1 : 0;
		asTheOldCode += (lookedUp[i].extra == OldExtraData(level.special, agc->name) &&
		                 SameID(lookedUp[i].id, OldID(level.environment, agc->name))) ? 1 : 0;
		asMade += (strcmp(agc->name, expected[i].name) == 0 && (Chunk *)lookedUp[i].extra == madeToGet) ? 1 : 0;
	}

	Check(sameBothWays == (int)count, "every generator's extra data, settings, other places and ID are the same both ways (" +
		std::to_string(sameBothWays) + " of 9)");
	Check(asTheOldCode == (int)count, "and the same as the old code gives (" + std::to_string(asTheOldCode) + " of 9)");
	Check(asMade == (int)count, "and each extra data chunk is the one the level was made to give: the first of a name, none for a name no "
		"first name chunk has (" + std::to_string(asMade) + " of 9)");

	Answers const & advancedAnswers = lookedUp[count - 1];

	Check(advancedAnswers.settings != 0 && advancedAnswers.places != 0,
		"the advanced generator finds its settings and its other places through its extra data, both ways");

	// md5 of "rulesAearly", its first 8 bytes with the eighth made 0, read as two whole numbers (worked out with node's crypto)
	Check(lookedUp[0].id.id1 == -468414328 && lookedUp[0].id.id2 == 10159561,
		"the generator \"early\" in the level \"rulesA\" has the ID -468414328, 10159561");
}

// ---- 2. no RIFFNAME

static void TestNoLevelName()
{
	puts("2. A level with no RIFFNAME:");

	std::vector<char> special;

	PutGenerator(special, "alone", 0);

	MadeLevel level(Level({}, special));
	std::vector<AVP_Generator_Chunk *> const generators = level.Generators();

	if (!level.Made() || generators.size() != 1)
	{
		Check(false, "the level is made, with its one generator");
		return;
	}

	ObjectID const walked = generators[0]->CalculateID();
	ObjectID lookedUp = { 1, 1 };

	{
		Generator_Lookups const lookups(level.special);
		lookedUp = generators[0]->CalculateID();
	}

	Check(walked.id1 == 0 && walked.id2 == 0 && lookedUp.id1 == 0 && lookedUp.id2 == 0, "its generator's ID is 0, 0 both ways, as it was");
}

// ---- 3. how long the answers last

static void TestHowLongTheAnswersLast()
{
	puts("3. How long the answers last:");

	std::vector<char> special;

	PutGenerator(special, "late", 0);

	MadeLevel level(Level({ "lasting" }, special));
	std::vector<AVP_Generator_Chunk *> const generators = level.Generators();

	if (!level.Made() || generators.size() != 1)
	{
		Check(false, "the level is made, with its one generator");
		return;
	}

	AVP_Generator_Chunk * const agc = generators[0];
	std::vector<char> lateExtra;

	PutExtraData(lateExtra, { "late" }, false);

	Chunk * made = 0;
	bool unseenWhileAnswered = false, outerStillAnswers = false;

	{
		Generator_Lookups const outer(level.special);

		made = level.special->DynCreate(lateExtra.data());
		unseenWhileAnswered = agc->get_extra_data_chunk() == 0;

		{
			Generator_Lookups const inner(level.special);
		}

		outerStillAnswers = agc->get_extra_data_chunk() == 0;
	}

	Check(made != 0 && unseenWhileAnswered, "an extra data chunk made while a Generator_Lookups answers isn't seen: the answer is what it "
		"found");
	Check(outerStillAnswers, "one made while another answers for the same generators answers for none, and its end leaves the first "
		"answering");
	Check(made != 0 && agc->get_extra_data_chunk() == (AVP_Generator_Extra_Data_Chunk *)made, "when it goes, the walk finds the new one");
}

// ---- 4. the time

// The address sanitizer checks every read and write, so built with it (/fsanitize=address, which defines __SANITIZE_ADDRESS__, as
// tests.yml's sanitizer job builds every test) the calls take about 9 times as long: 8,192 generators for 10 rounds took 0.59 to 1.04 s
// with it, and 0.07 to 0.10 s without, measured 2026-12-06, the same before and after the level-file changes that came next. With
// a bound of a second, a run under the sanitizer failed now and then on a busy computer. So with it, the two bounds in seconds below
// are 10 times as long. A walk left in still fails at once: with the sanitizer, the old walk for the extra data of 2,048 generators
// takes 8 to 11 s, against the 0.5 s one round of them may take. (Added 2026-12-06 for the AvP port.)
#if defined(__SANITIZE_ADDRESS__)
static double const SanitizerSlowerBy = 10;
static char const * const SanitizerSays = ", 10 times the plain bound, as this was built with the address sanitizer";
#else
static double const SanitizerSlowerBy = 1;
static char const * const SanitizerSays = "";
#endif

// The calls setup_generators makes for a generator of type 0 (object_setup.cpp), for every generator, as many times as rounds
static double TimeTheSetupsCalls(MadeLevel const & level, bool lookups, int rounds)
{
	std::vector<AVP_Generator_Chunk *> const generators = level.Generators();
	auto const start = std::chrono::steady_clock::now();
	unsigned sum = 0;

	for (int round = 0; round < rounds; round++)
	{
		if (lookups)
		{
			Generator_Lookups const lookupsForTheLevel(level.special);

			for (AVP_Generator_Chunk * const agc : generators)
			{
				Answers const answers = Ask(agc);
				sum += (unsigned)answers.id.id1 + (answers.extra ? 1u : 0u);
			}
		}
		else
		{
			for (AVP_Generator_Chunk * const agc : generators)
			{
				Answers const answers = Ask(agc);
				sum += (unsigned)answers.id.id1 + (answers.extra ? 1u : 0u);
			}
		}
	}

	double const seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

	return sum == 1 ? seconds + 1 : seconds; // the sum is used, so the calls can't be left out
}

// CalculateID alone, for every generator
static double TimeTheIDs(MadeLevel const & level)
{
	std::vector<AVP_Generator_Chunk *> const generators = level.Generators();
	auto const start = std::chrono::steady_clock::now();
	unsigned sum = 0;

	for (AVP_Generator_Chunk * const agc : generators)
	{
		sum += (unsigned)agc->CalculateID().id1;
	}

	double const seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

	return sum == 1 ? seconds + 1 : seconds;
}

// get_extra_data_chunk alone, for every generator
static double TimeTheExtraData(MadeLevel const & level)
{
	std::vector<AVP_Generator_Chunk *> const generators = level.Generators();
	auto const start = std::chrono::steady_clock::now();
	unsigned found = 0;

	for (AVP_Generator_Chunk * const agc : generators)
	{
		found += agc->get_extra_data_chunk() ? 1u : 0u;
	}

	double const seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

	return found == 1 ? seconds + 1 : seconds;
}

// G generators, each with its own extra data, beside G more RIFFNAMEs after the level's own
static std::vector<char> ManyGenerators(int generators)
{
	std::vector<char> special;

	for (int k = 0; k < generators; k++)
	{
		PutGenerator(special, "g" + std::to_string(k), 0);
	}

	for (int k = 0; k < generators; k++)
	{
		PutExtraData(special, { "g" + std::to_string(k) }, false);
	}

	std::vector<std::string> names(1, "many");

	names.resize((size_t)generators + 1, "more");
	return Level(names, special);
}

template <typename Timer>
static double BestOfThree(Timer timer)
{
	double best = timer();

	for (int i = 0; i < 2; i++)
	{
		double const again = timer();
		best = again < best ? again : best;
	}

	return best;
}

static void TestTheTime()
{
	puts("4. The time:");

	// Each comparison is of a level against one 8 times as big: one step each makes that 8 times as long, and the walks 64 times, so 24
	// times tells them apart with room for a busy computer either way. The small level is timed at its best of three, as a moment's wait
	// makes a short time look longer. (Two levels only twice apart were tried first: on a computer running other work their times came
	// too close to the line.)
	{
		MadeLevel const fewer(ManyGenerators(256));
		MadeLevel const many(ManyGenerators(2048));

		if (!fewer.Made() || !many.Made())
		{
			Check(false, "the levels of 256 and 2,048 generators are made");
			return;
		}

		double const extraFew = BestOfThree([&] { return TimeTheExtraData(fewer); });
		double const extraMany = TimeTheExtraData(many);
		double const idFew = BestOfThree([&] { return TimeTheIDs(fewer); });
		double const idMany = TimeTheIDs(many);

		Check(extraMany > 24 * extraFew, "without one, the old walk for the extra data: 2,048 generators take more than 24 times as long as "
			"256 (" + std::to_string(extraFew) + " s and " + std::to_string(extraMany) + " s), so the test can tell the square law");
		Check(idMany > 24 * idFew, "and the old walk for the IDs, beside as many more RIFFNAMEs: the same (" + std::to_string(idFew) +
			" s and " + std::to_string(idMany) + " s)");
	}

	// First one round for 2,048 generators, which takes about 2 ms inside a Generator_Lookups and a quarter of a second or more for the
	// walks, so a walk left in fails here at once, rather than taking minutes over the bigger levels below
	{
		MadeLevel const first(ManyGenerators(2048));

		if (!first.Made())
		{
			Check(false, "the level of 2,048 generators is made");
			return;
		}

		double const once = TimeTheSetupsCalls(first, true, 1);

		double const mostForOnce = 0.05 * SanitizerSlowerBy;

		Check(once < mostForOnce, "inside a Generator_Lookups, one round of the setup's calls for 2,048 generators takes under " +
			std::to_string(mostForOnce) + " s" + SanitizerSays + " (" +
			std::to_string(once) + " s)");

		if (once >= mostForOnce)
		{
			return;
		}
	}

	MadeLevel const fewer(ManyGenerators(1024));
	MadeLevel const many(ManyGenerators(8192));

	if (!fewer.Made() || !many.Made())
	{
		Check(false, "the levels of 1,024 and 8,192 generators are made");
		return;
	}

	int const rounds = 10;
	double const few = BestOfThree([&] { return TimeTheSetupsCalls(fewer, true, rounds); });
	double const lots = BestOfThree([&] { return TimeTheSetupsCalls(many, true, rounds); });

	double const mostForMany = 1.0 * SanitizerSlowerBy;

	Check(lots < 24 * few + 0.01 && lots < mostForMany, "inside a Generator_Lookups made for the level each time, the setup's calls for "
		"8,192 generators take less than 24 times as long as for 1,024 (plus 0.01 s), and under " + std::to_string(mostForMany) + " s" +
		SanitizerSays + " (" + std::to_string(few) + " s and " +
		std::to_string(lots) + " s for " + std::to_string(rounds) + " rounds)");
}

// ---- 5. the game makes one

// One source file, with Windows line ends made plain so the text below can say what it means
static std::string ReadSourceFile(char const * name)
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

	std::string const text = all.str();
	std::string plain;
	plain.reserve(text.size());

	for (char const letter : text)
	{
		if (letter != '\r')
		{
			plain += letter;
		}
	}

	return plain;
}

static void TestTheGameMakesOne()
{
	puts("5. The game makes one:");

	std::string const setup = ReadSourceFile("avpx/game/levels/object_setup.cpp");
	std::string const npcs = ReadSourceFile("avpx/game/levels/npcsetup.cpp");

	Check(setup.find("\t\t\tGenerator_Lookups const lookups(soc);\n\t\t\tList<Chunk *> cl;\n\t\t\tsoc->lookup_child(\"AVPGENER\",cl);\n") !=
		std::string::npos, "object_setup.cpp: setup_generators makes one before its loop over the generators");
	Check(npcs.find("\t\tGenerator_Lookups const lookups(soc);\n\t\tList<Chunk *> cl;\n\t\tsoc->lookup_child(\"AVPGENER\",cl);\n") !=
		std::string::npos, "npcsetup.cpp: InitNPCs makes one before its loop over the generators");
}

int main()
{
	TestTheRules();
	TestNoLevelName();
	TestHowLongTheAnswersLast();
	TestTheTime();
	TestTheGameMakesOne();

	printf("%d checks, %s\n", checksRun, checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
