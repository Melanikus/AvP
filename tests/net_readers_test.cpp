// The test for GATE 5: what each network reader does with what another machine sent it. Written 2026-12-04 for the AvP port.
//
// WHAT IT TESTS
//
// Every message from another machine is first walked by NetCheckParts (3dc/net_checks.h), against the table in 3dc/avp/win95/pldnet.cpp
// (kNetPartRules): each part's kind is known, it fits, and only the host sends what only a host may. Then the reader for that kind
// (ProcessNetMsg_..., pldnet.cpp) reads its fields. A field that can hold a value the game can't use must be refused there, by name
// (Net_NoteRefused), never by an assert that stops a test build, and never by going on with it. AvP-docs/director/gate5-readers.md lists
// every reader, its checks and the gaps found on 2026-12-04 (G1 to G7).
//
// The readers can't run here: pldnet.cpp needs the whole game. So this test holds each reader to its guard by reading the source, as
// tests/net_start_test.cpp does for the older guards, and the guards' own rules are tested on hostile values where they live
// (tests/net_checks_test.cpp for net_checks.h). One section a gap:
//   G1 the chat line: the message's check, the sender and the reader agree on 1 to 253 letters, and the reader refuses by name.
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

int main()
{
	std::string const pldnet = ReadSourceFile("3dc/avp/win95/pldnet.cpp");

	TestTheChatLine(pldnet);

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
