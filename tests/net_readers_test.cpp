// The test for GATE 5: what each network reader does with what another machine sent it. Written 2026-12-04 for the AvP port.
//
// WHAT IT TESTS
//
// Every message from another machine is first walked by NetCheckParts (avpx/engine/network/net_checks.h), against the table in avpx/engine/network/pldnet.cpp
// (kNetPartRules): each part's kind is known, it fits, and only the host sends what only a host may. Then the reader for that kind
// (ProcessNetMsg_..., pldnet.cpp) reads its fields. A field that can hold a value the game can't use must be refused there, by name
// (Net_NoteRefused), never by an assert that stops a test build, and never by going on with it. AvP-docs/director/gate5-readers.md lists
// every reader, its checks and the gaps found on 2026-12-04 (G1 to G9).
//
// The readers can't run here: pldnet.cpp needs the whole game. So this test holds each reader to its guard by reading the source, as
// tests/net_start_test.cpp does for the older guards, and the guards' own rules are tested on hostile values where they live
// (tests/net_checks_test.cpp for net_checks.h). One section a gap:
//   G1 the chat line: the message's check, the sender and the reader agree on 1 to 253 letters, and the reader refuses by name.
//   G2 how far a player looks up or down: both player state readers refuse a number no game sends, by name, before using any of it, and
//      both senders make theirs good first, so an honest game is never refused.
//   G3 the Predator's disk: shown only on a Predator's ghost, with no assert left on what another machine said.
//   G4 a request to take away something of ours: only a pickup can be taken; anything else it names (this machine's own player, by the
//      number -1, or one of our rockets or grenades) is refused by name.
//   G5 to G7 the host's alien AI: an animation length of 0, or below nothing other than -1, is refused by name before any of the
//      message is used, with the NPCs' own rule (npc_kinds.h).
//   G8 a gibbing message: how much of a body to blow apart is refused by name outside what a game sends, before any of it is used.
//   H1 a corpse with no body isn't gibbed. It can't have none, and this doesn't rest on that.
//   G9 an alien's sound from the host: a pitch no game sends is refused by name, with the NPCs' rule, before it's added to the sound's own.
// And two sections that close no gap, but hold what was right and held by no test:
//   T1 who may send each kind, and how many a second: the rules table's host-only and limit columns, row by row, against a list written here.
//   The guards the readers had with no test on them: the explosions, the host's status of breakable things and of switches, an NPC's
//      sound and state, any other sound, the far alien's place, the next co-op level and the level's events.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with the settings in tests/net_readers_test.args, from the repository's root, and the program gives back
// a non-zero result if any check failed. It reads the game's source files and nothing else.

#include <stdio.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "net_checks.h"
#include "source_slice.h"

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// A source file as text, without its carriage returns, so a check reads the same on a checkout with either kind of line end
static std::string ReadSourceFile(const std::string &name)
{
	std::ifstream file(name, std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	std::string withoutReturns;

	for (char const c : all.str())
	{
		if (c != '\r')
		{
			withoutReturns += c;
		}
	}

	if (withoutReturns.empty())
	{
		Check(false, "the test couldn't read " + name);
	}

	return withoutReturns;
}

static bool Has(const std::string &text, const std::string &what)
{
	return text.find(what) != std::string::npos;
}

// How many times this text is in that
static int CountOf(const std::string &text, const std::string &what)
{
	int count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

// Whether this text is there, and that one too, after it
static bool ComesBefore(const std::string &text, const std::string &first, const std::string &then)
{
	size_t const at = text.find(first);

	return at != std::string::npos && text.find(then, at + first.size()) != std::string::npos;
}

// The text from one marker up to the next (source_slice.h). A marker that isn't there is a failed check of its own, named by the marker.
static std::string Between(const std::string &text, const std::string &from, const std::string &to)
{
	return SourceSlice(text, from, to, kSliceEndAfterTheStart, [](const std::string &why) { Check(false, why.c_str()); });
}

// A function's whole body, from its first line to the first closing bracket alone at the left margin
static std::string Body(const std::string &text, const std::string &firstLine)
{
	return Between(text, firstLine + "\n{", "\n}\n");
}

// ---- G1: the chat line

static void TestTheChatLine(const std::string &pldnet)
{
	puts("G1, the chat line:");

	std::string const sender = Body(pldnet, "void AddNetMsg_ChatBroadcast(char *string, BOOL same_species_only)");
	std::string const reader = Body(pldnet, "static unsigned char *ProcessNetMsg_ChatBroadcast(unsigned char *subMessagePtr, NetID senderId)");

	// A game sends 1 to 253 letters: its count starts at 1, stops under 255, and a count of 1 (no letters) or 255 isn't sent
	Check(Has(sender, "unsigned char stringLength = 1;") && Has(sender, "while (*ptr && stringLength < 255)") &&
		Has(sender, "if (stringLength == 1 || stringLength >= 255) {\n\t\treturn;"), "a game sends a chat line of 1 to 253 letters");
	Check(Has(sender, "messageSize = stringLength + 1;"), "and its part is the letters, the byte saying who it's for and the zero");

	// The message's check takes exactly those: the longest part it takes is the longest a game sends (253 letters + 2 = 255)
	Check(kNetMostChatLetters + 2 == 255, "the message's check takes no longer a line than a game sends");
	Check(Has(pldnet, "case NetMT_ChatBroadcast:\n\t\t\treturn NetChatPartLength(part, bytesLeft);"), "and a chat part's length is that check's");

	// The reader counts the same way, and refuses anything else by name instead of stopping a test build
	Check(Has(reader, "int stringLength = 1;") && Has(reader, "while (*ptr++ && stringLength < 255) {"), "the reader counts the letters as the sender does");
	Check(Has(reader, "if (stringLength == 1 || stringLength >= 255) {\n\t\tNet_NoteRefused("), "and refuses a line with no letters, or too many, by name");
	Check(!Has(reader, "LOCALASSERT(0)"), "with no assert left to stop a test build on what another machine sent");
}

// ---- G2 and G3: the player state readers

static void TestThePlayerState(const std::string &pldnet)
{
	puts("G2 and G3, the player state:");

	std::string const full = Body(pldnet, "static void ProcessNetMsg_PlayerState(NETMESSAGE_PLAYERSTATE *messagePtr, NetID senderId)");
	std::string const small = Body(pldnet, "static void ProcessNetMsg_PlayerState_Minimal(NETMESSAGE_PLAYERSTATE_MINIMAL *messagePtr, NetID senderId, BOOL orientation)");
	std::string const refuse = "if (!NetElevationIsGood(messagePtr->Elevation))\n\t{\n\t\tNet_NoteRefused(";

	// Refused before anything in the message is used: the first use of the number is after the check, and so is the first thing written
	Check(Has(full, refuse) && full.find(refuse) < full.find("(int)messagePtr->Elevation"), "the full player state refuses an elevation no game sends before it uses it");
	Check(full.find(refuse) < full.find("lastKnownPosition = position;"), "and before it notes anything else the message says");
	Check(Has(small, refuse) && small.find(refuse) < small.find("(int)messagePtr->Elevation"), "the small one does too");
	Check(small.find(refuse) < small.find("playerAlive = messagePtr->IAmAlive;"), "also before it notes anything else");

	// Both senders send a number made good, so an honest game's message is never the one refused
	Check(CountOf(pldnet, "messagePtr->Elevation = NetElevationMadeGood(playerStatusPtr->ViewPanX);") == 2, "both senders make the number good first");
	Check(!Has(pldnet, "messagePtr->Elevation = playerStatusPtr->ViewPanX;"), "and neither sends it as it is");

	// The disk: only a Predator's ghost has one, and nothing another machine says can stop a test build
	Check(CountOf(pldnet, "if (messagePtr->IHaveADisk && ghostData && ghostData->type == I_BehaviourPredatorPlayer)") == 2, "a disk is shown only on a Predator's ghost, in both readers");
	Check(!Has(pldnet, "GLOBALASSERT(ghostData->type == I_BehaviourPredatorPlayer);"), "with no assert on the ghost's kind left");
}

// ---- G4: the destroy request

static void TestTheDestroyRequest(const std::string &pldnet)
{
	puts("G4, a request to take away something of ours:");

	std::string const reader = Body(pldnet, "static void ProcessNetMsg_LocalObjectDestroyed_Request(NETMESSAGE_LOBDESTROYED_REQUEST *messagePtr, NetID senderId)");

	Check(Has(reader, "if (sbPtr->I_SBtype == I_BehaviourInanimateObject) {\n\t\t\tRemovePickedUpObject(sbPtr);"), "a pickup it names is taken away, as before");
	Check(Has(reader, "Net_NoteRefused(") && reader.find("Net_NoteRefused(") > reader.find("else {"), "anything else it names is refused by name");
	Check(!Has(reader, "GLOBALASSERT(0)"), "with no assert left to stop a test build on what another machine sent");
}

// ---- G5 to G7: the host's alien AI messages

static void TestTheAlienSequences(const std::string &pldnet)
{
	puts("G5 to G7, the host's alien AI:");

	std::string const state = Body(pldnet, "static void ProcessNetMsg_AlienAIState(NETMESSAGE_ALIENAISTATE *messagePtr, NetID senderId)");
	std::string const change = Body(pldnet, "static void ProcessNetMsg_AlienAISequenceChange(NETMESSAGE_ALIENSEQUENCECHANGE *messagePtr, NetID senderId)");
	std::string const stateRefuses = "if (!NpcSequenceLength_IsGood(messagePtr->sequence_length))\n\t{\n\t\tNet_NoteRefused(";
	std::string const changeRefuses = "if (!NpcSequenceChangeLength_IsGood(messagePtr->sequence_length))\n\t{\n\t\tNet_NoteRefused(";

	Check(Has(state, stateRefuses), "an alien's state with no animation length is refused by name");
	Check(state.find(stateRefuses) < state.find("FindGhost(senderId, objectId)"), "before its ghost is looked for, so none of it is used");
	Check(Has(change, changeRefuses), "a change of sequence with a length of 0, or below nothing other than -1, is refused by name");
	Check(change.find(changeRefuses) < change.find("FindGhost(senderId, objectId)"), "also before its ghost is looked for");
	Check(Has(change, "if (messagePtr->sequence_length == -1) {\n\t\t\tsequence_length = -1;"), "-1 still keeps the length");
}

// ---- G8, H1 and G9: the gibbing message and an alien's sound

static void TestTheGibbingAndTheAlienSound(const std::string &pldnet)
{
	puts("G8, H1 and G9, the gibbing message and an alien's sound:");

	std::string const gibbing = Body(pldnet, "static void ProcessNetMsg_Gibbing(NETMESSAGE_GIBBING *messagePtr, NetID senderId)");
	std::string const sound = Body(pldnet, "static void ProcessNetMsg_SpotAlienSound(NETMESSAGE_SPOTALIENSOUND *messagePtr, NetID senderId)");
	std::string const gibbRefuses = "if (!NetGibbFactorIsGood(messagePtr->gibbFactor))\n\t{\n\t\tNet_NoteRefused(";
	std::string const noBody = "if (!ghostData->HModelController.section_data) {\n\t\t\treturn;";
	std::string const pitchRefuses = "if (!NpcSoundPitch_IsGood(messagePtr->pitch))\n\t{\n\t\tNet_NoteRefused(";

	Check(Has(gibbing, gibbRefuses), "a gibbing message with a number no game sends is refused by name");
	Check(gibbing.find(gibbRefuses) < gibbing.find("FindGhost(senderId, objectId)"), "before its ghost is looked for, so none of it is used");
	Check(gibbing.find(gibbRefuses) < gibbing.find("-(messagePtr->gibbFactor)"), "and so before a minus number is turned round");
	Check(Has(gibbing, noBody), "a corpse with no body isn't gibbed");
	Check(gibbing.find(noBody) < gibbing.find("Extreme_Gibbing("), "it's looked at before either kind of gibbing walks the body's parts");
	Check(Has(sound, pitchRefuses), "an alien's sound with a pitch no game sends is refused by name");
	Check(sound.find(pitchRefuses) < sound.find("PlayAlienSound("), "before it's played, where it's added to the sound's own");
}

// ---- T1: who may send each kind, and how many a second

// What the rules table (pldnet.cpp, kNetPartRules) says for each kind, in its order: whether only the host may send it, and the name of how
// many a client may send each second ("" for no limit). A row changed to let anyone send what only a host should, or with its limit gone,
// would pass every other test, so each row is written out here, and the table must match it. A row changed on purpose is changed here too,
// in the same commit, where a reviewer sees it.
struct WrittenRule
{
	const char *kind;
	bool onlyFromTheHost;
	const char *mostEachSecond;
};

static const WrittenRule kWrittenRules[] =
{
	{ "NetMT_GameDescription", true, "" },
	{ "NetMT_PlayerDescription", false, "" },
	{ "NetMT_StartGame", true, "" },
	{ "NetMT_PlayerState", false, "" },
	{ "NetMT_PlayerState_Minimal", false, "" },
	{ "NetMT_PlayerState_Medium", false, "" },
	{ "NetMT_PlayerKilled", false, "kMostKillsEachSecond" },
	{ "NetMT_PlayerLeaving", false, "kMostLeavingsEachSecond" },
	{ "NetMT_AllGameScores", true, "" },
	{ "NetMT_PlayerScores", true, "" },
	{ "NetMT_LocalRicochet", false, "" },
	{ "NetMT_LocalObjectState", false, "" },
	{ "NetMT_LocalObjectDamaged", false, "kMostHitsEachSecond" },
	{ "NetMT_LocalObjectDestroyed", false, "kMostThingsDestroyedEachSecond" },
	{ "NetMT_ObjectPickedUp", false, "" },
	{ "NetMT_InanimateObjectDamaged", false, "" },
	{ "NetMT_InanimateObjectDestroyed", true, "" },
	{ "NetMT_LOSRequestBinarySwitch", false, "" },
	{ "NetMT_PlatformLiftState", true, "" },
	{ "NetMT_RequestPlatformLiftActivate", false, "" },
	{ "NetMT_PlayerAutoGunState", true, "" },
	{ "NetMT_MakeDecal", false, "" },
	{ "NetMT_ChatBroadcast", false, "kMostChatLinesEachSecond" },
	{ "NetMT_MakeExplosion", false, "kMostExplosionsEachSecond" },
	{ "NetMT_MakeFlechetteExplosion", false, "kMostExplosionsEachSecond" },
	{ "NetMT_MakePlasmaExplosion", false, "kMostExplosionsEachSecond" },
	{ "NetMT_PredatorSights", false, "" },
	{ "NetMT_LocalObjectOnFire", false, "" },
	{ "NetMT_RestartNetworkGame", true, "" },
	{ "NetMT_FragmentalObjectsStatus", true, "" },
	{ "NetMT_AlienAIState", true, "" },
	{ "NetMT_AlienAISequenceChange", true, "" },
	{ "NetMT_AlienAIKilled", true, "" },
	{ "NetMT_GhostHierarchyDamaged", false, "kMostHitsEachSecond" },
	{ "NetMT_SpotAlienSound", true, "" },
	{ "NetMT_LocalObjectDestroyed_Request", false, "" },
	{ "NetMT_LastManStanding_Restart", true, "" },
	{ "NetMT_LastManStanding_RestartInfo", true, "" },
	{ "NetMT_LastManStanding_RestartCountDown", true, "" },
	{ "NetMT_LastManStanding_LastMan", true, "" },
	{ "NetMT_PredatorTag_NewPredator", true, "" },
	{ "NetMT_EndGame", true, "" },
	{ "NetMT_CreateWeapon", false, "" },
	{ "NetMT_RespawnPickups", true, "" },
	{ "NetMT_ScoreChange", true, "" },
	{ "NetMT_Gibbing", false, "kMostGibbingsEachSecond" },
	{ "NetMT_CorpseDeathAnim", false, "kMostKillsEachSecond" },
	{ "NetMT_StrategySynch", true, "" },
	{ "NetMT_FrameTimer", false, "" },
	{ "NetMT_SpeciesScores", true, "" },
	{ "NetMT_FarAlienPosition", true, "" },
	{ "NetMT_SpotOtherSound", false, "" },
	{ "NetMT_CoopNextLevel", true, "" },
	{ "NetMT_LevelEvent", true, "" },
	{ "NetMT_LevelEventAsk", false, "" },
	{ "NetMT_CoopReady", false, "" },
	{ "NetMT_CoopGo", true, "" },
	{ "NetMT_NpcState", true, "" },
	{ "NetMT_NpcXenoDeltas", true, "" },
	{ "NetMT_NpcKilled", true, "" },
	{ "NetMT_NpcSound", true, "" },
	{ "NetMT_NpcThrownObject", true, "" },
	{ "NetMT_LiftState", true, "" },
	{ "NetMT_CoopCampaignChoice", true, "" },
	{ "NetMT_CoopMapAnswer", false, "kMostMapAnswersEachSecond" },
};

// One row of the table as text, "{ NetMT_Kind, length, length varies, only from the host[, limit] },", split into its fields
static std::vector<std::string> FieldsOfARow(const std::string &row)
{
	std::vector<std::string> fields;
	size_t const open = row.find("{ ");
	size_t const close = row.rfind(" }");

	if (open == std::string::npos || close == std::string::npos || close < open)
	{
		return fields;
	}

	std::string const inside = row.substr(open + 2, close - open - 2);
	size_t from = 0;

	for (;;)
	{
		size_t const comma = inside.find(", ", from);

		fields.push_back(inside.substr(from, comma == std::string::npos ? std::string::npos : comma - from));

		if (comma == std::string::npos)
		{
			return fields;
		}

		from = comma + 2;
	}
}

static void TestTheRulesTable(const std::string &pldnet)
{
	puts("T1, who may send each kind, and how many a second:");

	std::string const table = Between(pldnet, "static constexpr NetPartRule kNetPartRules[] =\n{\n", "\n};");
	std::vector<std::string> rows;
	size_t from = 0;

	while (from < table.size())
	{
		size_t const end = table.find('\n', from);
		std::string const line = table.substr(from, end == std::string::npos ? std::string::npos : end - from);

		if (Has(line, "{ NetMT_"))
		{
			rows.push_back(line);
		}

		from = (end == std::string::npos) ? table.size() : end + 1;
	}

	size_t const written = sizeof(kWrittenRules) / sizeof(kWrittenRules[0]);

	Check(written == 65 && rows.size() == written, "the table has a row for each of the 65 kinds, as written here (" + std::to_string(rows.size()) + " found)");

	int differ = 0;

	for (size_t i = 0; i < rows.size() && i < written; i++)
	{
		std::vector<std::string> const fields = FieldsOfARow(rows[i]);
		std::string const kind = kWrittenRules[i].kind;
		std::string const host = kWrittenRules[i].onlyFromTheHost ? "true" : "false";
		std::string const limit = kWrittenRules[i].mostEachSecond;
		std::string const limitInTheTable = (fields.size() > 4) ? fields[4] : std::string();

		if (fields.size() < 4 || fields.size() > 5 || fields[0] != kind)
		{
			Check(false, "row " + std::to_string(i + 1) + " can't be read as " + kind + ": " + rows[i]);
			differ++;
		}
		else if (fields[3] != host)
		{
			Check(false, kind + ": who may send it isn't as written (only the host: " + host + ")");
			differ++;
		}
		else if (limitInTheTable != limit)
		{
			Check(false, kind + ": how many a second isn't as written (" + (limit.empty() ? std::string("no limit") : limit) + ")");
			differ++;
		}
	}

	Check(differ == 0, "each kind's row says who may send it, and how many a second, as written here");

	// The limits' numbers. The comment over them in pldnet.cpp says why each is far more than a real game sends.
	Check(Has(pldnet, "static const unsigned short kMostKillsEachSecond = 2;") && Has(pldnet, "static const unsigned short kMostChatLinesEachSecond = 4;") &&
		Has(pldnet, "static const unsigned short kMostExplosionsEachSecond = 24;") && Has(pldnet, "static const unsigned short kMostGibbingsEachSecond = 16;") &&
		Has(pldnet, "static const unsigned short kMostThingsDestroyedEachSecond = 60;") && Has(pldnet, "static const unsigned short kMostHitsEachSecond = 240;") &&
		Has(pldnet, "static const unsigned short kMostMapAnswersEachSecond = 4;") && Has(pldnet, "static const unsigned short kMostLeavingsEachSecond = NET_MESSAGEITERATIONS;"),
		"and each limit is the number written");

	// And it's the table every message is walked with, told whether its sender is the host
	Check(Has(pldnet, "switch (NetCheckParts(message + kMessageHeaderSize, size - kMessageHeaderSize, kNetPartRules, sizeof(kNetPartRules) / sizeof(kNetPartRules[0]), fromTheHost, LengthOfANetPart))"),
		"every message is walked with this table, told whether its sender is the host");
}

// ---- The guards that were there with no test on them (gate5-readers.md: "check only", and the two rows held only in part)

static void TestTheGuardsWithNoTest(const std::string &pldnet)
{
	puts("the guards that had no test:");

	std::string const header = ReadSourceFile("avpx/engine/network/pldnet.h");
	std::string const particle = ReadSourceFile("avpx/game/effects/particle.cpp");
	std::string const scream = ReadSourceFile("avpx/engine/sound/scream.cpp");
	std::string const sound = ReadSourceFile("avpx/engine/sound/psnd.cpp");
	std::string const ghosts = ReadSourceFile("avpx/engine/network/pldghost.cpp");
	std::string const levelEvents = ReadSourceFile("avpx/engine/network/level_events.h");

	// Explosions: only the four kinds that go on the network; a flechette burst needs its seed; a plasma one acts on its two kinds only
	std::string const explosion = Body(pldnet, "static void ProcessNetMsg_MakeExplosion(NETMESSAGE_MAKEEXPLOSION *messagePtr)");
	std::string const flechette = Body(pldnet, "static void ProcessNetMsg_MakeFlechetteExplosion(NETMESSAGE_MAKEFLECHETTEEXPLOSION *messagePtr)");
	std::string const plasmaReader = Body(pldnet, "static void ProcessNetMsg_MakePlasmaExplosion(NETMESSAGE_MAKEPLASMAEXPLOSION *messagePtr)");
	std::string const plasma = Body(particle, "extern void MakePlasmaExplosion(VECTORCH *positionPtr, VECTORCH *fromPositionPtr, enum EXPLOSION_ID explosionID)");

	Check(ComesBefore(explosion, "if (messagePtr->ExplosionID != EXPLOSION_SMALL_NOCOLLISIONS && messagePtr->ExplosionID != EXPLOSION_PREDATORPISTOL && messagePtr->ExplosionID != EXPLOSION_HUGE && messagePtr->ExplosionID != EXPLOSION_PULSEGRENADE)\n\t{\n\t\tNet_NoteRefused(", "MakeVolumetricExplosionAt("),
		"an explosion of a kind no game sends is refused by name, before it's made");
	Check(ComesBefore(flechette, "if (messagePtr->Seed == 0)\n\t{\n\t\tNet_NoteRefused(", "MakeFlechetteExplosionAt("), "a flechette burst with no seed is refused by name, before it's made");
	Check(Has(plasmaReader, "MakePlasmaExplosion(&(messagePtr->Position), &(messagePtr->FromPosition), messagePtr->ExplosionID);") && CountOf(plasma, "case ") == 2 &&
		Has(plasma, "\t\tdefault:\n\t\t\tbreak;\n\t}"), "a plasma explosion acts on its two kinds, and on any other does nothing");

	// The host's status of the breakable things and of the switches: each copied whole into an array its own size, and read no further
	std::string const fragments = Body(pldnet, "static void ProcessNetMsg_FragmentalObjectsStatus(NETMESSAGE_FRAGMENTALOBJECTSSTATUS *messagePtr)");
	std::string const synch = Body(pldnet, "static void ProcessNetMsg_StrategySynch(NETMESSAGE_STRATEGYSYNCH *messagePtr)");

	Check(Has(header, "unsigned char StatusBitfield[NUMBER_OF_FRAGMENTAL_OBJECTS];") && Has(pldnet, "static unsigned char FragmentalObjectStatus[NUMBER_OF_FRAGMENTAL_OBJECTS];") &&
		Has(fragments, "for (int i = 0; i < NUMBER_OF_FRAGMENTAL_OBJECTS; i++) {\n\t\tFragmentalObjectStatus[i] = messagePtr->StatusBitfield[i];"),
		"the breakable things' status is copied whole, into an array the message's size");
	Check(CountOf(fragments, "ReadFragmentStatus(fragNumber++)") == 2 && Has(fragments, "else if (sbPtr->I_SBtype == I_BehaviourPlacedLight)") &&
		Has(fragments, "if (fragNumber >= (NUMBER_OF_FRAGMENTAL_OBJECTS << 3)) {\n\t\t\tbreak;") &&
		Has(Body(pldnet, "static int ReadFragmentStatus(int fragmentNumber)"), "int n = fragmentNumber >> 3;"),
		"each thing reads one bit at most, and the reading stops at the last bit the message holds");
	Check(Has(header, "unsigned char StatusBitfield[NUMBER_OF_STRATEGIES_TO_SYNCH>>2];") && Has(pldnet, "static unsigned char StrategySynchArray[NUMBER_OF_STRATEGIES_TO_SYNCH >> 2];") &&
		Has(synch, "for (int i = 0; i<NUMBER_OF_STRATEGIES_TO_SYNCH >> 2; i++)\n\t{\n\t\tStrategySynchArray[i] = messagePtr->StatusBitfield[i];"),
		"the switches' status is copied whole, into an array the message's size");
	Check(CountOf(synch, "ReadStrategySynch(objectNumber++)") == 3 && Has(synch, "switch (sbPtr->I_SBtype)") &&
		Has(synch, "if (objectNumber >= (NUMBER_OF_STRATEGIES_TO_SYNCH))\n\t\t{\n\t\t\tbreak;") &&
		Has(Body(pldnet, "static int ReadStrategySynch(int objectNumber)"), "int n = objectNumber >> 2;") &&
		Has(Body(pldnet, "static int ReadStrategySynch(int objectNumber)"), "unsigned char mask = 3 << shift;"),
		"each switch reads one two-bit status at most (0 to 3), and the reading stops at the last the message holds");

	// Sounds: an NPC's kind and pitch are refused by name; every character's sound checks its voice and category against what was loaded;
	// any other sound's number goes only to Sound_Play, which checks it before it's used, and brings a pitch back to what the card takes
	std::string const npcSound = Body(pldnet, "static void ProcessNetMsg_NpcSound(NETMESSAGE_NPCSOUND *messagePtr, NetID senderId)");
	std::string const play = Body(scream, "void CharacterSoundEffects::PlaySound(int VoiceType,int SoundCategory,int PitchShift,int* ExternalRef,VECTORCH* Location)");
	std::string const other = Body(pldnet, "static void ProcessNetMsg_SpotOtherSound(NETMESSAGE_SPOTOTHERSOUND *messagePtr, NetID senderId)");
	std::string const playOther = Between(ghosts, "void PlayOtherSound(enum soundindex SoundIndex, VECTORCH *position, int explosion) {", "\n}\n");
	std::string const soundPlay = Body(sound, "void Sound_Play(SOUNDINDEX soundNumber, char *format, ...)");

	Check(ComesBefore(npcSound, "if (!NetNumberFitsTable(messagePtr->species, kNpcSoundKinds))\n\t{\n\t\tNet_NoteRefused(", "switch (messagePtr->species)") &&
		ComesBefore(npcSound, "if (!NpcSoundPitch_IsGood(messagePtr->pitch))\n\t{\n\t\tNet_NoteRefused(", "switch (messagePtr->species)"),
		"an NPC's sound of a kind not on the list, or with a pitch no game sends, is refused by name before it's played");
	Check(ComesBefore(play, "if(VoiceType<0 || VoiceType>=num_voice_types) return;", "voice_types[VoiceType].category[SoundCategory]") &&
		ComesBefore(play, "if(SoundCategory<0 || SoundCategory>=num_voice_cats) return;", "voice_types[VoiceType].category[SoundCategory]") &&
		Has(scream, "voice_types[i].category = (ScreamSoundCategory*) AllocateScreamList(num_voice_cats, sizeof(ScreamSoundCategory));"),
		"a character's sound is played only for a voice and a category that were loaded, and every voice has every category");
	Check(Has(other, "PlayOtherSound(messagePtr->SoundIndex, &position, messagePtr->explosion);") && CountOf(playOther, "Sound_Play(SoundIndex,") == 2 &&
		ComesBefore(soundPlay, "if ((soundNumber<0)||(soundNumber>=SID_MAXIMUM)) return;", "GameSounds[soundNumber]"),
		"any other sound's number goes only to Sound_Play, which checks it before it's used");
	Check(Has(soundPlay, "if (pitch > PITCH_MAX) pitch = PITCH_MAX;") && Has(soundPlay, "if (pitch < PITCH_MIN) pitch = PITCH_MIN;"),
		"and a pitch past what the sound card takes is brought back to it");

	// An NPC's state (held only in part until now): its kind, its animation's length and its model, each refused by name before it's used
	std::string const npcState = Body(pldnet, "static void ProcessNetMsg_NpcState(NETMESSAGE_NPCSTATE *messagePtr, NetID senderId)");

	Check(ComesBefore(npcState, "if (!NetNumberFitsTable(messagePtr->kind, kNpcKindCount))\n\t{\n\t\tNet_NoteRefused(", "NpcGhosts_BehaviourOfKind(messagePtr->kind)"),
		"an NPC message of a kind not on the list is refused by name, before the kind is used");
	Check(ComesBefore(npcState, "if (!NpcSequenceLength_IsGood(messagePtr->sequence_length))\n\t{\n\t\tNet_NoteRefused(", "NpcGhosts_ApplyState("),
		"one with an animation of no length too, before any of it is used");
	Check(ComesBefore(npcState, "if (!NpcGhosts_ModelIsLoaded(messagePtr->kind, messagePtr->model))\n\t\t{\n\t\t\tNet_NoteRefused(", "CreateNetGhost("),
		"and one with a model this level hasn't loaded, before a ghost is made with it");

	// The far alien's place (held only in part until now): each number it names is looked at before it's used to find anything
	std::string const far = Body(pldnet, "static void ProcessNetMsg_FarAlienPosition(NETMESSAGE_FARALIENPOSITION *messagePtr, NetID senderId)");

	Check(ComesBefore(far, "if (messagePtr->targetModuleIndex >= (unsigned int)AIModuleArraySize) {\n\t\treturn;", "&AIModuleArray[messagePtr->targetModuleIndex]"),
		"a far alien's module is looked at before it's found in the list");
	Check(ComesBefore(far, "if (messagePtr->index >= (unsigned int)AIModuleArraySize) {\n\t\t\treturn;", "&AIModuleArray[messagePtr->index]"), "so is the module it came from");
	Check(ComesBefore(far, "if (!FALLP_AuxLocs || !NetNumberFitsTable((int)messagePtr->targetModuleIndex, ModuleArraySize)) {\n\t\t\tNet_NoteRefused(", "FALLP_AuxLocs[messagePtr->targetModuleIndex]") &&
		ComesBefore(far, "if (messagePtr->index >= (unsigned int)noOfAuxLocs) {\n\t\t\treturn;", "auxLocsList[messagePtr->index]"),
		"and so are the module's list of far places and the place in it");

	// The next co-op level, and the level's events: a place the campaign can't go to, a name not in this level, or something a client
	// couldn't have, refused by name before anything happens
	std::string const nextLevel = Body(pldnet, "static void ProcessNetMsg_CoopNextLevel(NETMESSAGE_COOPNEXTLEVEL *messagePtr)");
	std::string const event = Body(pldnet, "static void ProcessNetMsg_LevelEvent(NETMESSAGE_LEVELEVENT *messagePtr)");
	std::string const ask = Body(pldnet, "static void ProcessNetMsg_LevelEventAsk(NETMESSAGE_LEVELEVENT *messagePtr, NetID senderId)");

	Check(ComesBefore(nextLevel, "if (!NetCampaignMoveIsGood(messagePtr->campaign, messagePtr->place, netGameData.coopCampaign, netGameData.coopCampaignLevel, Campaign_LevelCount(netGameData.coopCampaign)))\n\t{\n\t\tNet_NoteRefused(", "Coop_GoToPlace(messagePtr->place);"),
		"a next level this campaign can't go to is refused by name, before anyone goes");
	Check(ComesBefore(event, "if (!event)\n\t{\n\t\tNet_NoteRefused(", "LevelEvents_SetOff(event);"), "the host naming something that isn't in this level is refused by name");
	Check(ComesBefore(ask, "if (!LevelEvents_ClientMayHaveThis(event, closeEnough))\n\t{\n\t\tNet_NoteRefused(", "LevelEvents_SetOff(event);") &&
		Has(levelEvents, "return event && event->clientMayAsk && !event->happened && askerIsNear;"),
		"a client asking for something missing, not its to ask for, done already or far away is refused by name");
	Check(Has(levelEvents, "if (memcmp(list->events[i].source, source, kLevelEventNameLength) == 0)") && Has(levelEvents, "kLevelEventNameLength = 8,") &&
		Has(header, "char source[8];"), "and a name is looked up by its 8 bytes, the message's whole name and no more");
}

int main()
{
	std::string const pldnet = ReadSourceFile("avpx/engine/network/pldnet.cpp");

	TestTheChatLine(pldnet);
	TestThePlayerState(pldnet);
	TestTheDestroyRequest(pldnet);
	TestTheAlienSequences(pldnet);
	TestTheGibbingAndTheAlienSound(pldnet);
	TestTheRulesTable(pldnet);
	TestTheGuardsWithNoTest(pldnet);

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
