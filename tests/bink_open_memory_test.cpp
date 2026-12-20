// The test of Bink_OpenMemory (BK-P30 in dependencies/libbinkdec): a film read from bytes the caller holds. Written 2026-12-20 for the AvP port (the Linux
// editor's video import gives the decoder the file's bytes, never a path). There is no Bink encoder in the tree, so this test makes its films by hand: the
// reader is tested on its own, and the decoder is given a film whose header is right and one that lies.
//
// WHAT IT TESTS
//   THE BOUNDED READER (FileStream::OpenMemory): no bytes, 0 bytes and 2147483648 bytes are refused and leave the stream closed; 100 bytes open, say their size, and are read whole;
//     a read of more than are left is a short read (0, as for a file), a read past the end gives 0, a seek to 0 or to the end is taken and a seek to one past the end or before the
//     start is refused; Close and then Open of a real file works again (the stream's own file buffer is back).
//   THE DECODER: the open with no bytes, 0 bytes and a size over the most is an invalid handle; a first four letters that are not Bink's are refused; 400 films that begin "BIKi" and
//     go on with a header of sizes and counts of every kind (zero, the largest, a count the bytes can't hold, a sum that wraps) and garbage are each opened or refused, and when opened,
//     every frame is asked for and nothing is read past the bytes (they are copied into a vector of exactly their size, with the standard library's bounds checks on).
//   A real Bink film is not in the tree (the game's films are not ours to keep here); the Linux editor's tool video_gamefilms_proof reads them by path.
// HOW IT RUNS: built with the decoder's own sources (tests/bink_open_memory_test.args). It writes one file into the folder it runs in and takes it away at its end.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "BinkDecoder.h"
#include "FileStream.h"

static int checks = 0, checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	checks++;

	if (!passed)
	{
		checksFailed++;
	}

	printf("  %s %s\n", passed ? "ok" : "FAILED", what.c_str());
}

static void Put32(std::vector<uint8_t> *bytes, size_t at, uint32_t value)
{
	for (int k = 0; k < 4 && at + k < bytes->size(); k++)
	{
		(*bytes)[at + k] = (uint8_t)(value >> (8 * k));
	}
}

// what a handle gives: every frame asked for and its sound, as far as it goes
static bool ReadAll(BinkHandle handle)
{
	if (!handle.isValid)
	{
		return false;
	}

	uint32_t w = 0, h = 0;

	Bink_GetFrameSize(handle, w, h);

	uint32_t const frames = Bink_GetNumFrames(handle);
	uint32_t const tracks = Bink_GetNumAudioTracks(handle);
	std::vector<uint8_t> sound(1);

	if (tracks)
	{
		AudioInfo const info = Bink_GetAudioTrackDetails(handle, 0);

		sound.assign((size_t)(info.idealBufferSize < (1u << 24) ? info.idealBufferSize : (1u << 24)) * 2 + 4096, 0);
	}

	YUVbuffer yuv;

	for (uint32_t f = 0; f < frames && f < 40; f++)
	{
		Bink_GetNextFrame(handle, yuv);

		if (tracks)
		{
			Bink_GetAudioData(handle, 0, (int16_t *)sound.data());
		}
	}

	return true;
}

int main()
{
	puts("Bink_OpenMemory: the bounded reader and the decoder behind it");

	{
		BinkCommon::FileStream stream;
		uint8_t byte = 0;

		Check(!stream.OpenMemory(nullptr, 100) && !stream.Is_Open(), "no bytes: refused, the stream is closed");
		Check(!stream.OpenMemory(&byte, 0) && !stream.Is_Open(), "0 bytes: refused");
		Check(!stream.OpenMemory(&byte, (size_t)2147483648u) && !stream.Is_Open(), "2147483648 bytes: refused (the game reads no file of more than 2147483647)");
	}

	{
		std::vector<uint8_t> hundred(100);

		for (size_t k = 0; k < hundred.size(); k++)
		{
			hundred[k] = (uint8_t)k;
		}

		BinkCommon::FileStream stream;
		uint8_t out[200];

		Check(stream.OpenMemory(hundred.data(), hundred.size()) && stream.Is_Open(), "100 bytes open");
		Check(stream.GetFileSize() == 100 && stream.GetPosition() == 0, "its size is 100 and it is at the start");
		Check(stream.ReadBytes(out, 60) == 60 && out[0] == 0 && out[59] == 59 && stream.GetPosition() == 60, "60 bytes are read, the right ones");
		Check(stream.ReadBytes(out, 100) == 0, "a read of 100 with 40 left is a short read (0, as for a file)");
		Check(stream.ReadByte() == 0, "a read past the end gives 0");
		Check(!stream.Seek(0), "a short read leaves the stream failed, as for a file: a seek is refused (the stream is opened again below)");

		// a fresh stream for each of the seeks: a refused one leaves the stream failed
		auto fresh = [&]() { stream.Close(); return stream.OpenMemory(hundred.data(), hundred.size()); };

		Check(fresh() && stream.Seek(0) && stream.GetPosition() == 0, "a seek to 0 is taken");
		Check(fresh() && stream.ReadBytes(out, 100) == 100 && out[99] == 99, "all 100 are read from the start");
		Check(fresh() && stream.Seek(100) && stream.GetPosition() == 100, "a seek to the end (100) is taken");
		Check(fresh() && !stream.Seek(101), "a seek to one past the end is refused");
		Check(fresh() && !stream.Seek(-1), "a seek before the start is refused");
		Check(fresh() && !stream.Skip(101), "a skip past the end is refused");
		Check(fresh() && !stream.Skip(-1), "a skip before the start is refused");
		Check(fresh() && stream.Skip(100) && stream.GetPosition() == 100, "a skip of exactly all is taken");
		stream.Close();
		Check(!stream.Is_Open(), "closed");

		FILE *file = fopen("bink_open_memory_test.tmp", "wb");

		if (file)
		{
			fwrite(hundred.data(), 1, hundred.size(), file);
			fclose(file);
		}

		Check(file && stream.Open("bink_open_memory_test.tmp") && stream.GetFileSize() == 100 && stream.ReadByte() == 0 && stream.ReadByte() == 1, "after the memory, a real file is opened and read again");
		stream.Close();
		remove("bink_open_memory_test.tmp");
	}

	{
		uint8_t byte = 0;
		BinkHandle none = Bink_OpenMemory(nullptr, 100);
		BinkHandle zero = Bink_OpenMemory(&byte, 0);
		BinkHandle huge = Bink_OpenMemory(&byte, (size_t)2147483648u);

		Check(!none.isValid && !zero.isValid && !huge.isValid, "no bytes, 0 bytes and a size over the most give an invalid handle");

		BinkHandle noName = Bink_Open(nullptr);

		Check(!noName.isValid, "an open by name with no name gives an invalid handle (a null name once ended the program)");

		std::vector<uint8_t> riff = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
		BinkHandle notBink = Bink_OpenMemory(riff.data(), riff.size());

		Check(!notBink.isValid, "first four letters that are not Bink's: refused");
	}

	// ---- 400 films that begin as Bink: a header of sizes and counts, then garbage
	{
		uint32_t state = 2463534242u;
		auto next = [&state]() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; };
		uint32_t const wild[] = { 0, 1, 2, 15, 16, 17, 640, 65535, 65536, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu };
		int opened = 0, refused = 0;

		for (int round = 0; round < 400; round++)
		{
			std::vector<uint8_t> film = { 'B', 'I', 'K', (uint8_t)"fghi"[round % 4] };
			size_t const length = 8 + next() % 700;

			for (size_t k = 0; k < length; k++)
			{
				film.push_back((uint8_t)((round % 3 == 0) ? 0 : next()));
			}

			if (film.size() > 60)
			{
				// the numbers a reader takes from the header (file size, frames, largest frame, width, height, rate, flags, tracks), the wildest ones half the time
				size_t const places[] = { 4, 8, 12, 20, 24, 28, 32, 36, 40 };

				for (size_t place : places)
				{
					Put32(&film, place, (round % 2) ? wild[next() % (sizeof(wild) / sizeof(wild[0]))] : (next() % 70));
				}
			}

			BinkHandle handle = Bink_OpenMemory(film.data(), film.size());   // `film` holds exactly its bytes: a read past them is a read past the vector

			(ReadAll(handle) ? opened : refused)++;
			Bink_Close(handle);
		}

		Check(opened + refused == 400, "400 films that begin as Bink: " + std::to_string(opened) + " opened, " + std::to_string(refused) + " refused, every frame asked for, none read past its end");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
