// The test of BK-P31 (dependencies/libbinkdec/src/BinkAudio.cpp, float_to_int16_one): the float a Bink film's sound is made of, held to the 16-bit range BEFORE it is made an int. Written 2026-12-20 for the
// AvP port. Found by the Linux editor's fuzz over a real film (02 Colony.bik, UBSan: "signed integer overflow: 2147453952 + 32768" in av_clip_int16_c): a film's bits can make a float of 2^31 or more, an
// infinity or a NaN, and the cast of those to int is undefined; on x86 it gives -2147483648, which the old clip turned into -32768, so a LOUD POSITIVE sample came out as the loudest NEGATIVE one.
//
// HOW IT RUNS: the function is static, so the test includes BinkAudio.cpp itself (and is built with the rest of the decoder's sources, without that file: tests/bink_audio_clip_test.args). It checks what a
// sample comes out as for every kind of number: in range (cut short, towards 0), at the range's ends, past them, 2^31 and more, both infinities, and a NaN (-32768, what x86's cast and the old clip gave).
// Run under the undefined-behaviour checker (gcc: -fsanitize=undefined) the old function stops the program at the first number past the int's range; this one never does.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <limits>
#include <string>

#include "../dependencies/libbinkdec/src/BinkAudio.cpp"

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

static int Clip(float value)
{
	return float_to_int16_one(&value);
}

int main()
{
	printf("BK-P31: a float made a 16-bit sample\n");

	Check(Clip(0.0f) == 0 && Clip(1.9f) == 1 && Clip(-1.9f) == -1 && Clip(100.5f) == 100 && Clip(-100.5f) == -100, "in range: cut short, towards 0");
	Check(Clip(32767.0f) == 32767 && Clip(32767.9f) == 32767 && Clip(-32768.0f) == -32768 && Clip(-32767.5f) == -32767, "the range's ends");
	Check(Clip(32768.0f) == 32767 && Clip(40000.0f) == 32767 && Clip(-32769.0f) == -32768 && Clip(-40000.0f) == -32768, "past the ends, held to them");
	Check(Clip(2147483648.0f) == 32767, "2^31 is the loudest POSITIVE sample (the old clip made it -32768)");
	Check(Clip(4294967296.0f) == 32767 && Clip(3.0e9f) == 32767 && Clip(1.0e30f) == 32767 && Clip(std::numeric_limits<float>::max()) == 32767, "2^32, 3e9, 1e30 and the largest float: 32767");
	Check(Clip(-2147483648.0f) == -32768 && Clip(-3.0e9f) == -32768 && Clip(-1.0e30f) == -32768 && Clip(-std::numeric_limits<float>::max()) == -32768, "-2^31, -3e9, -1e30 and the smallest float: -32768");
	Check(Clip(std::numeric_limits<float>::infinity()) == 32767 && Clip(-std::numeric_limits<float>::infinity()) == -32768, "the two infinities");
	Check(Clip(std::numeric_limits<float>::quiet_NaN()) == -32768, "a NaN is -32768 (what x86's cast and the old clip gave)");

	// the same numbers through the whole interleave (stereo and mono), the way the decoder calls it
	{
		float left[4] = { 2147483648.0f, -2147483648.0f, 1.5f, std::numeric_limits<float>::quiet_NaN() };
		float right[4] = { std::numeric_limits<float>::infinity(), 40000.0f, -1.5f, 0.0f };
		const float *source[2] = { left, right };
		int16_t stereo[8];
		int16_t mono[4];

		float_to_int16_interleave_c(stereo, source, 4, 2);
		float_to_int16_interleave_c(mono, source, 4, 1);

		Check(stereo[0] == 32767 && stereo[1] == 32767 && stereo[2] == -32768 && stereo[3] == 32767 && stereo[4] == 1 && stereo[5] == -1 && stereo[6] == -32768 && stereo[7] == 0, "stereo, interleaved");
		Check(mono[0] == 32767 && mono[1] == -32768 && mono[2] == 1 && mono[3] == -32768, "mono");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
