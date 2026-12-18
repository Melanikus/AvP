# tests/film_decode: the game's films on Linux, shown by decoding and by playing

Written 2026-12-15 for the AvP port (the Linux build's films).

The game's films are Bink (`.bik`: the menu background, the logos, the intros and outros, the level music) and Smacker (`.smk`: the messages). On Linux the game's own film
code plays them (`avpx/engine/film/FmvCutscenes.cpp`, `avpx/engine/film/FmvPlayback.cpp`, `avpx/engine/film/BinkPlayback.cpp`, `avpx/engine/film/SmackerPlayback.cpp`), through the same decoders as on Windows
(`dependencies/libbinkdec`, `dependencies/libsmackerdec`), and their sound goes to the game's own sound stream (`avpx/engine/sound/openal_stream.cpp`) and OpenAL Soft, as on Windows: through ALSA where there is a sound card, and through OpenAL Soft's
null sound system (silent, at the pace the sound would play) where there is none or in a Hudson run (`avpx/platform/linux/platform_sound_posix.cpp`). `tests/linux/run-sound-tests.sh` plays films and
music through ALSA's own "file" PCM and holds what comes out to the decoder's sound, sample for sample. The picture is drawn by the OpenGL renderer's film shaders.

## film_decode_probe: the same films, the same pictures

`film_decode_probe <film> ...` (each the plain name of a file in the folder it runs in: see "What a name on the command line is", below) decodes every frame of each film the way the game's decoding threads do and prints a line of sums (64-bit FNV-1a, in the order the frames came):
the frames, the size, the rate, the sound tracks, the pictures and the sound. It is three files because the two decoders have classes and headers of the same names, so one file
cannot include both (`film_decode_bink.cpp`, `film_decode_smacker.cpp`, `film_decode_probe.cpp`; `-DFILM_ONLY_BINK` and `-DFILM_ONLY_SMACKER` build it with one decoder, to show that
linking both, as the game does, changes nothing).

Run on Windows (Microsoft's compiler, the decoders' own Release settings) and on Linux (gcc 32-bit, `-msse2 -ffp-contract=off -O2`) on all 79 films of the Steam game's FMVs folder
(23 `.bik`, 56 `.smk`; 89,160 frames), 2026-12-15. `film-sums-windows.txt` and `film-sums-linux.txt` are the two outputs. Result:

* the **frames, sizes, rates and numbers of sound tracks**: the same for all 79 films;
* the **pictures** (every pixel of every frame, all three planes of a Bink frame, the palette and picture of a Smacker one): the same for all 79 films;
* the **Smacker sound**: the same for all 56 films, byte for byte;
* the **Bink sound**: the same number of bytes for all 79, but the sums differ for the 22 films that have sound. The Bink audio is made with floating point (a transform), which the two
  compilers round differently. For `logos.bik`, sample by sample (with `FILM_DECODE_DUMP_SOUND` set the decoder writes the sound it gave to `film_decode_sound.raw` in the folder it runs in): 144 of 1,390,080 samples differ, by at most 1
  of 32,767. Nothing hears that (and `tests/linux/run-sound-tests.sh` holds what the game plays to what the Linux decoder gives).

## film_play_probe: the game's own players, played

`film_play_probe <film> [stop after this many milliseconds [music]]` (the film a plain name in the folder it runs in) opens a film with `BinkPlayback` or `SmackerPlayback` as the game does, takes each frame the decoding thread has ready the way
the drawing does (`ConvertFrame`, into stand-in textures that are memory only), and says how many frames the file has, how many came, how long it took against how long the film is, and
how much sound the stream was given and OpenAL "heard". The film's sound goes through the sound system as the game starts it, with the device at the film's own rate (tests/linux/run-sound-tests.sh
holds it to the decoder's). With `music` a `.bik` is opened as a level's music is (sound only, by its own clock). Linux, 2026-12-15:

| film | frames | took | the film is |
| --- | --- | --- | --- |
| `Menubackground.bik` (no sound) | 110 of 110 | 7.30 s | 7.33 s |
| `message121.smk` | 164 of 164 | 10.94 s | 10.93 s |
| `logos.bik` | 236 of 236 | 15.62 s | 15.73 s |

A film stopped part way (`02 Colony.bik` at 1.5 s, `message2.smk` at 1.2 s) stops at once, lets go of its textures and threads, and leaves nothing running.

## What a name on the command line is

The three tools (the two probes and the converter, tests/avpx_raw_to_mp4_test.cpp) never make a path of what they are given on their command line, or in the environment: a word is only a name to look for.
`plain_file_here.h` walks the files of the folder the tool runs in and gives back the name the folder itself lists, which is exactly the word; a word with a slash, a colon or a control character in it,
`.` or `..`, a name over 255 bytes, or no regular file of that name here, is refused with a reason (the decode probe then gives back 1; the play probe 2). So no word can point at a place outside the
folder, and nothing written is named by a caller: the decode probe writes its sound dump to `film_decode_sound.raw`, the converter writes `<film>.mp4` (and, with `--peek <n>`, `<film>-film-<number>.png`)
beside the raw film. To use a film in another folder, run the tool in that folder, or link the film into one: `tests/linux/run-sound-tests.sh` links each film into its own folder and runs the probes there.
(Why: the Snyk Code gate read every path made from a word on a command line as a Path Traversal, and a name looked for in a folder is how a path stops being one. 2026-12-16.)

## To run them

Linux (the 32-bit libraries, as the game's build has them): build `dependencies/libbinkdec/src/*` and `dependencies/libsmackerdec/src/*` each with its own `-I<lib>/include`, and
the three probe files, as the comments above say; the play probe also needs `avpx/engine/film/BinkPlayback.cpp`, `SmackerPlayback.cpp`, `avpx/engine/film/FmvPlayback.cpp`, `avpx/engine/film/RingBuffer.cpp`,
`avpx/engine/sound/openal_stream.cpp`, `avpx/platform/linux/platform_sound_posix.cpp` and `avpx/platform/linux/platform_time_posix.cpp`, linked with the build's own OpenAL Soft (`third_party/install/lib/libopenal.so`, made by
`cmake/openal_soft.cmake`); `tests/linux/run-sound-tests.sh` builds and runs it. Windows: the same decoder files and the three probe files with `cl`, as `/O2 /arch:SSE /fp:precise /MD` (no `/J`).
