// film_decode_probe.cpp: decodes every frame of the game's films with the game's own decoders, and prints what came out as short sums, one line to a film. Written 2026-12-15 for
// the AvP port (the Linux build's films).
//
// WHAT IT IS FOR. The game's films (the .bik and .smk files in FMVs) are decoded by libbinkdec and libsmackerdec, which are the same source on Windows and on Linux. This
// proves it: the same file gives the same number of frames, of the same size, and the same pictures and the same sound, to the last byte, on both systems. It runs the way the game's
// decoding threads do (BinkPlayback.cpp's BinkDecodeThread, SmackerPlayback.cpp's SmackerDecodeThread): open, then for each frame ask for the next one and, where the film has sound, its
// sound; nothing is drawn or played. For a Bink film the three planes of each frame (the picture's width and height for the first, half of each for the other two) and the sound each
// frame gives; for a Smacker film the palette, the picture (8 bits a pixel) and the sound of track 0.
//
//   film_decode_probe <film> [<film> ...]
// where each film is the plain name of a file in the folder the probe runs in (plain_file_here.h: what is opened is the name the folder itself lists, never a path made of the command line),
// prints, for each film, a line "<file name>  <bik|smk>  frames <n>  size <w>x<h>  rate <f>  tracks <t>  video <16 hex>  sound <bytes> <16 hex>". The sums are 64-bit FNV-1a, in the order
// the frames came. Compare the lines of two runs (on Windows and on Linux) with diff: no difference is the proof. A film that will not open prints "<name>  CANNOT BE OPENED"; a word that
// is no file here prints "word <n>  CANNOT BE USED: <why>", and the probe gives back 1 when any did.
// With FILM_DECODE_DUMP_SOUND set, the sound of each film that has some is also written to film_decode_sound.raw in this folder (the last film's stays).
//
// Build it on either system from the decoders' own source (dependencies/libbinkdec/src and libsmackerdec/src), as their projects are built (optimised, SSE, plain char signed: no
// -funsigned-char and no /J), or against the libraries the game's build makes.

#include "film_decode_common.h"
#include "plain_file_here.h"

// THE TWO DECODERS HAVE CLASSES OF THE SAME NAMES (FileStream, BitReader, HuffmanVLC, LogError: libbinkdec's and libsmackerdec's own), and a program that links both libraries, as the
// game does, gets only one of each. So the probe can also be built with ONE decoder (-DFILM_ONLY_BINK or -DFILM_ONLY_SMACKER) to show what each decoder alone gives; the sums of the
// two builds are then compared with those of the build with both, which is the game's own.
#if defined(FILM_ONLY_BINK)
void DecodeSmacker(const std::string &path)
{
	printf("%s  smk  NOT DECODED: this build has only the Bink decoder\n", path.c_str());
}
#elif defined(FILM_ONLY_SMACKER)
void DecodeBink(const std::string &path)
{
	printf("%s  bik  NOT DECODED: this build has only the Smacker decoder\n", path.c_str());
}
#endif

// Whether a film's name ends in this ending (lower case), capitals ignored: the name is walked from its last letter back, and a name too short for the ending runs out first. No
// arithmetic is done on the name's length.
static bool NameEndsInThis(const std::string &name, const char *ending)
{
	std::string::const_reverse_iterator at = name.rbegin();

	for (size_t left = strlen(ending); left > 0; left--, ++at)
	{
		if (at == name.rend())
		{
			return false;
		}

		char letter = *at;

		if (letter >= 'A' && letter <= 'Z')
		{
			letter = (char)(letter - 'A' + 'a');
		}

		if (letter != ending[left - 1])
		{
			return false;
		}
	}

	return true;
}

int main(int argc, char **argv)
{
	if (argc < 2)
	{
		printf("usage: film_decode_probe <film.bik|film.smk> [...]   (each the name of a file in this folder)\n");
		return 2;
	}

	int wordsRefused = 0;

	for (int i = 1; i < argc; i++)
	{
		std::string path;
		std::string why;

		// a word from the command line only says which file of this folder to take: the name that is opened is the one the folder lists
		if (!PlainFileHere_Find(argv[i], &path, &why))
		{
			printf("word %d  CANNOT BE USED: %s\n", i, why.c_str());
			wordsRefused++;
		}
		else if (NameEndsInThis(path, ".bik"))
		{
			DecodeBink(path);
		}
		else if (NameEndsInThis(path, ".smk"))
		{
			DecodeSmacker(path);
		}
		else
		{
			printf("%s  NOT A FILM (.bik or .smk)\n", path.c_str());
		}

		fflush(stdout);
	}

	return wordsRefused == 0 ? 0 : 1;
}
