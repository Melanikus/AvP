// The test of reading a number out of a file's bytes (avpx/engine/files/bytes_read.h: ReadFromBytes). Written 2026-12-20 for the AvP port.
//
// WHY: a chunk's data and a file's bytes are not always at a multiple of the number's size. A double in a shape-file-name chunk starts 12 bytes into the chunk, so it is at 4
// from a multiple of 8; an int in the character sounds file follows a name of any length. Reading such a place as `*(double *)at` or `*(int *)at` is undefined behaviour
// (the sanitizer reports it on 64-bit Linux; a processor that insists on the alignment stops the program). ReadFromBytes copies the bytes into a variable of the right type
// instead: the same number, at any place.
//
// WHAT THIS TESTS: the numbers come out the same from every offset 0 to 15 of a buffer (so from places that are and are not a multiple of their size), the bytes next to
// the ones read are never touched or read past, and a number that was written (memcpy) comes back whole.

#include "bytes_read.h"

#include <stdio.h>
#include <string.h>
#include <string>

static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	double const wantedDouble = -123456.78125;   // exact in a double
	int const wantedInt = -0x12345678;
	unsigned short const wantedShort = 0xBEEF;
	bool allDouble = true, allInt = true, allShort = true, edgesKept = true;

	for (int offset = 0; offset < 16; offset++)
	{
		// the number is written at `offset` of a buffer whose other bytes are 0x5A, then read back from there; the bytes either side must not have changed (the read is a read)
		char buffer[64];

		memset(buffer, 0x5A, sizeof(buffer));
		memcpy(buffer + offset, &wantedDouble, sizeof(double));
		allDouble = allDouble && ReadFromBytes<double>(buffer + offset) == wantedDouble;

		memset(buffer, 0x5A, sizeof(buffer));
		memcpy(buffer + offset, &wantedInt, sizeof(int));
		allInt = allInt && ReadFromBytes<int>(buffer + offset) == wantedInt;

		memset(buffer, 0x5A, sizeof(buffer));
		memcpy(buffer + offset, &wantedShort, sizeof(unsigned short));
		allShort = allShort && ReadFromBytes<unsigned short>(buffer + offset) == wantedShort;

		// the bytes round the 2 just read (the short, the last one written) are what they were
		for (int i = 0; i < 64; i++)
		{
			bool const inside = i >= offset && i < offset + (int)sizeof(unsigned short);

			edgesKept = edgesKept && (inside || buffer[i] == 0x5A);
		}
	}

	Check(allDouble, "a double comes back whole from every offset 0 to 15 (places that are and are not a multiple of 8)");
	Check(allInt, "an int comes back whole from every offset 0 to 15 (places that are and are not a multiple of 4)");
	Check(allShort, "a short comes back whole from every offset 0 to 15");
	Check(edgesKept, "the bytes round the ones read were not changed");

	// the very end of a buffer: a number that ends exactly at the last byte is read, with nothing read past it (an address-checking build would stop on a byte more)
	char *const exact = new char[sizeof(double) + 3];
	memcpy(exact + 3, &wantedDouble, sizeof(double));
	Check(ReadFromBytes<double>(exact + 3) == wantedDouble, "a double that ends exactly at the last byte of its buffer is read whole");
	delete[] exact;

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
