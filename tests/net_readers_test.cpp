// The test for GATE 5: what each network reader does with what another machine sent it. Written 2026-12-04 for the AvP port.
//
// WHAT IT TESTS
//
// Every message from another machine is first walked by NetCheckParts (3dc/net_checks.h), against the table in 3dc/avp/win95/pldnet.cpp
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

int main()
{
	std::string const pldnet = ReadSourceFile("3dc/avp/win95/pldnet.cpp");

	TestTheChatLine(pldnet);
	TestThePlayerState(pldnet);
	TestTheDestroyRequest(pldnet);
	TestTheAlienSequences(pldnet);
	TestTheGibbingAndTheAlienSound(pldnet);

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
