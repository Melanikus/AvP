#!/usr/bin/env bash
# run-sound-tests.sh <build dir> <game data folder>: does the Linux game's sound come out right? (written 2026-12-15 by Melanikus for the AvP port)
#
# THE QUESTION. The Linux game plays through OpenAL Soft (built from the pinned source: cmake/openal_soft.cmake) and ALSA. A machine to test on may have no sound card
# (WSL, a build server), and nobody hears a test anyway, so the test listens with ALSA's own "file" PCM: ALSA writes what the game plays to a file. This plays films and music
# through the game's own film players and sound stream (tests/film_decode/film_play_probe.cpp), the sound system started as the game starts it (avpx/platform/linux/platform_sound_posix.cpp),
# and holds what comes out of ALSA to what the film's decoder gives (tests/film_decode/film_decode_probe.cpp) with tests/linux/pcm_compare.cpp: the same length, and the same
# samples. Then it runs the program the game really is (avp_gl, no run of Hudson's) for a few seconds against the same file PCM, to see that its own start-up sound reaches ALSA.
#
# THE FAKE CARD. ALSA's "file" PCM on its "null" PCM takes sound as fast as it is given, and the mixer then makes silence as fast as the disk takes it (6 GB in 40 seconds, 12-15).
# So the "file" PCM writes into a named pipe, and tests/linux/alsa_file_sink.cpp reads the pipe at the pace of a card and keeps at most <the most bytes> of it. Every run below is
# also under ulimit -f. Nothing can fill a disk.
#
# NEEDS: the build dir of a build of this tree (cmake + ninja: it holds libbinkdec.a, libsmackerdec.a and third_party/ with OpenAL Soft), g++ with 32-bit support, and the game's
# data (its FMVs folder). Writes only into $AVP_SOUND_TESTS_OUT (default ~/avp-sound-tests). The last line is "all sound tests passed" or says how many failed; the exit code
# is 0 only for the first.
#
#   bash tests/linux/run-sound-tests.sh <build dir> <game data folder>

set -u

if [ $# -lt 2 ] || [ ! -d "$1/third_party/install/lib" ] || [ ! -d "$2/FMVs" ]; then
	echo "usage: bash tests/linux/run-sound-tests.sh <build dir of this tree> <game data folder, with its FMVs>"
	exit 2
fi

tree="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
build="$(cd "$1" && pwd)"
data="$(cd "$2" && pwd)"
out="${AVP_SOUND_TESTS_OUT:-$HOME/avp-sound-tests}"
openal_lib="$build/third_party/install/lib"
openal_include="$build/third_party/openal-soft-src/include"
failed=0

rm -rf "$out"
mkdir -p "$out" || exit 2

# the same settings the game is built with (CMakeLists.txt), for the files of the game that the probes build
flags="-std=gnu++17 -m32 -msse2 -mfpmath=sse -funsigned-char -ffp-contract=off -fno-strict-aliasing -fwrapv -O2 -w -DNDEBUG -DUSE_OPENAL -DUSE_NULL_RENDERER -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64"
includes="-I$tree/avpx/engine/core -I$tree/avpx/engine/files -I$tree/avpx/engine/film -I$tree/avpx/engine/maths -I$tree/avpx/engine/network -I$tree/avpx/engine/sound -I$tree/avpx/engine/text -I$tree/avpx/engine/world -I$tree/avpx/game/alien-paths -I$tree/avpx/game/hud -I$tree/avpx/game/level-objects -I$tree/avpx/game/levels -I$tree/avpx/game/main -I$tree/avpx/game/menus -I$tree/avpx/game/player -I$tree/avpx/game/weather-water -I$tree/avpx/platform/linux -I$tree/avpx/platform/shared -I$tree/avpx/renderer/opengl -I$tree/avpx/renderer/shared -I$tree/avpx/testing/support -I$tree/avpx/engine/memory -I$tree/avpx/game/creatures -I$tree/avpx/game/effects -I$tree/avpx/game/weapons -I$tree/avpx/testing/hudson -I$tree/dependencies/libbinkdec/include -I$tree/dependencies/libsmackerdec/include -I$tree/avpx/platform/linux/include -I$openal_include"

say() { echo "$*"; }
check() { # check <0 for passed> <what>
	if [ "$1" -eq 0 ]; then say "  ok      $2"; else say "  FAILED  $2"; failed=$((failed + 1)); fi
}

say "== building the test programs"
g++ -m32 -O1 -o "$out/alsa_file_sink" "$tree/tests/linux/alsa_file_sink.cpp" || { echo "alsa_file_sink did not build"; exit 2; }
g++ -m32 -O1 -o "$out/pcm_compare" "$tree/tests/linux/pcm_compare.cpp" || { echo "pcm_compare did not build"; exit 2; }
# the two decoders in one program, as the game has them: the decode probe is three files because the decoders have headers of the same names
g++ $flags -I"$tree/tests/film_decode" -I"$tree/dependencies/libbinkdec/include" -c -o "$out/decode_bink.o" "$tree/tests/film_decode/film_decode_bink.cpp" &&
g++ $flags -I"$tree/tests/film_decode" -I"$tree/dependencies/libsmackerdec/include" -c -o "$out/decode_smacker.o" "$tree/tests/film_decode/film_decode_smacker.cpp" &&
g++ $flags -I"$tree/tests/film_decode" -c -o "$out/decode_main.o" "$tree/tests/film_decode/film_decode_probe.cpp" &&
g++ -m32 -o "$out/film_decode_probe" "$out/decode_main.o" "$out/decode_bink.o" "$out/decode_smacker.o" "$build/libbinkdec.a" "$build/libsmackerdec.a" -lpthread || { echo "film_decode_probe did not build"; exit 2; }
g++ $flags $includes -o "$out/film_play_probe" "$tree/tests/film_decode/film_play_probe.cpp" "$tree/avpx/engine/film/BinkPlayback.cpp" "$tree/avpx/engine/film/SmackerPlayback.cpp" "$tree/avpx/engine/film/FmvPlayback.cpp" \
	"$tree/avpx/engine/film/RingBuffer.cpp" "$tree/avpx/engine/sound/openal_stream.cpp" "$tree/avpx/platform/linux/platform_time_posix.cpp" "$tree/avpx/platform/linux/platform_sound_posix.cpp" "$tree/avpx/platform/linux/os_compat_posix.cpp" \
	"$build/libbinkdec.a" "$build/libsmackerdec.a" -L"$openal_lib" -lopenal -Wl,-rpath,"$openal_lib" -lpthread -ldl || { echo "film_play_probe did not build"; exit 2; }

# ---- the fake card ----

pipe="$out/card.pipe"
card_conf="$out/card.conf"
mkfifo "$pipe" || exit 2
cat > "$card_conf" <<CONF
pcm.!default {
	type file
	slave.pcm { type null }
	file "$pipe"
	format "raw"
}
CONF

# compare_pcm <played file> <decoded sound file> <pcm_compare's words ...>: pcm_compare reads played.pcm and decoded.pcm in the folder it is run in (the names are fixed in the program, nothing is
# opened from its command line), so each file is linked there first and the program is run there.
compare_pcm() {
	local folder="$out/compare"
	mkdir -p "$folder" || return 2
	ln -sf "$1" "$folder/played.pcm"
	ln -sf "$2" "$folder/decoded.pcm"
	shift 2
	( cd "$folder" && "$out/pcm_compare" "$@" )
}

# film_here <film path>: the folder the film tools run in for this film: a folder of its own with the film linked into it under its own name (the film tools take a film by its plain name in
# the folder they run in, never by a path: tests/film_decode/plain_file_here.h). Says the folder.
film_here() {
	local film="$1"
	local folder="$out/film-$(basename "$film")"
	mkdir -p "$folder" || return 2
	ln -sf "$film" "$folder/$(basename "$film")"
	echo "$folder"
}

# decode_here <film path> <where to keep the sound the decoder gave> <where to put its words (stderr)> <where to put its report (stdout)>: film_decode_probe on the film, run in the film's folder.
# With the dump asked for, the decoder writes the sound it gave to film_decode_sound.raw in that folder, which is moved to <where to keep the sound>.
decode_here() {
	local film="$1" keep="$2" format="$3" report="$4"
	local folder
	folder=$(film_here "$film") || return 2
	rm -f "$folder/film_decode_sound.raw"
	( cd "$folder" && FILM_DECODE_DUMP_SOUND=1 "$out/film_decode_probe" "$(basename "$film")" > "$report" 2> "$format" )
	mv -f "$folder/film_decode_sound.raw" "$keep" 2>/dev/null
}

# play_and_compare <name> <film path> <gain or "measure"> [milliseconds to stop after] [music]: the film's decoded sound, then the film played through ALSA's file PCM, then the compare.
# A film stopped part way is compared as far as it was played ("all-played").
play_and_compare() {
	local name="$1" film="$2" gain="${3:-1}" stop_after="${4:-}" as_music="${5:-}"
	local dump="$out/$name.decoded" played="$out/$name.played" log="$out/$name.log"

	say "== $name: $(basename "$film")"
	rm -f "$out/played.pcm" "$played"
	decode_here "$film" "$dump" "$out/$name.format.txt" "$out/$name.decode.txt"
	local format channels rate bits
	format=$(grep "^sound:" "$out/$name.format.txt" | head -n 1)
	channels=$(echo "$format" | sed -E 's/^sound: ([0-9]+) channels.*/\1/')
	rate=$(echo "$format" | sed -E 's/^sound: [0-9]+ channels, ([0-9]+) Hz.*/\1/')
	bits=$(echo "$format" | sed -E 's/^sound: [0-9]+ channels, [0-9]+ Hz, ([0-9]+) bits.*/\1/')
	if [ -z "$channels" ] || [ -z "$rate" ] || [ -z "$bits" ]; then
		check 1 "$name: the decoder reports the film's sound (channels, rate, bits)"
		return
	fi
	say "  the film's sound: $channels channels, $rate Hz, $bits bits"

	# a card takes what it is given at the pace it plays: the device is stereo, 32-bit floats, at the film's rate
	# (alsa_file_sink works in $out: it reads card.pipe there and keeps the first 200,000,000 bytes in played.pcm, which is moved to $played when it has stopped)
	( cd "$out" && exec "$out/alsa_file_sink" $((rate * 8)) 2> "$out/$name.sink.txt" ) &
	local sink=$!
	sleep 0.3
	( cd "$(film_here "$film")" && ulimit -f 400000 && ALSA_CONFIG_PATH="$card_conf" "$out/film_play_probe" "$(basename "$film")" $stop_after $as_music > "$log" 2>&1 )
	local probe_exit=$?
	sleep 0.3
	kill "$sink" 2>/dev/null
	wait "$sink" 2>/dev/null
	mv -f "$out/played.pcm" "$played" 2>/dev/null
	cat "$log" | grep -v "^  (log" | sed 's/^/  /'
	check "$probe_exit" "$name: the film played to its end through the game's players and stream"
	grep -q "played through" "$log"; check $? "$name: the sound system was started and the sound went to OpenAL"
	local given
	given=$(sed -n 's/.*sound given \([0-9]*\) bytes.*/\1/p' "$log" | head -n 1)
	[ -n "$stop_after" ] && given="all-played"
	compare_pcm "$played" "$dump" "$channels" "$rate" "$bits" "${given:-0}" "$gain" | sed 's/^/  /'
	check "${PIPESTATUS[0]}" "$name: what ALSA was given is the film's sound, in length and in every sample"
}

# a film of two channels (Bink, the music and the logos) and one of one channel (Smacker's messages), each from the data
bink_stereo="$data/FMVs/logos.bik"
smacker="$data/FMVs/message121.smk"
[ -f "$bink_stereo" ] && play_and_compare logos "$bink_stereo" 1
[ -f "$smacker" ] && play_and_compare message121 "$smacker" measure
# a level's music, opened as MusicPlayer.cpp opens it (sound only, by its own clock): the first 25 seconds of the Colony's track (the whole track is 3 minutes)
music_track="$data/FMVs/02 Colony.bik"
[ -f "$music_track" ] && play_and_compare colony-music "$music_track" 1 25000 music

# ---- which sound system the game picks ----

say "== which sound system the game picks (avpx/platform/linux/platform_sound_posix.cpp)"
g++ $flags $includes -o "$out/sound_driver_probe" "$tree/tests/linux/sound_driver_probe.cpp" "$tree/avpx/platform/linux/platform_sound_posix.cpp" -L"$openal_lib" -lopenal -Wl,-rpath,"$openal_lib" -ldl || { echo "sound_driver_probe did not build"; exit 2; }
# a card that opens and takes what it is given into a plain file (the probe opens a device and closes it, and plays nothing), and a machine with no card at all
cat > "$out/card-in-a-file.conf" <<CONF
pcm.!default {
	type file
	slave.pcm { type null }
	file "$out/driver-card.raw"
	format "raw"
}
CONF
: > "$out/no-card.conf"

# driver_case <name> <expected line start> <expected the device opens: yes|no> <env words...> -- <game words...>: runs the probe and holds its line to what is meant
driver_case() {
	local name="$1" expect="$2" opens="$3"
	shift 3
	local environment=()
	while [ "$1" != "--" ]; do environment+=("$1"); shift; done
	shift
	local answer line
	answer=$(env "${environment[@]}" "$out/sound_driver_probe" "$@" 2>"$out/driver.stderr")
	line=$(echo "$answer" | grep "^chose")
	echo "$answer" | grep -q "^self-test ok$"; check $? "$name: the probe's self-test of what a Hudson line is"
	case "$line" in "$expect"*) check 0 "$name: $line" ;; *) check 1 "$name: said \"$line\", meant \"$expect...\"" ;; esac
	if [ "$opens" = yes ]; then echo "$line" | grep -q "device none"; [ $? -ne 0 ]; check $? "$name: a device opened"; else echo "$line" | grep -q "device none"; check $? "$name: no device (the one asked for is not there)"; fi
	sed 's/^/    /' "$out/driver.stderr" | grep -v "^    ALSA lib"
}
driver_case "a card, a player" "chose alsa;" yes ALSA_CONFIG_PATH="$out/card-in-a-file.conf" --
driver_case "a card, a Hudson run" "chose null;" yes ALSA_CONFIG_PATH="$out/card-in-a-file.conf" -- -dev -statusoff -hudson level=genshd1
driver_case "no card, a player" "chose null;" yes ALSA_CONFIG_PATH="$out/no-card.conf" --
driver_case "the starter chose: null, with a card" "chose null;" yes ALSA_CONFIG_PATH="$out/card-in-a-file.conf" ALSOFT_DRIVERS=null --
driver_case "the starter chose: alsa, with no card" "chose alsa;" no ALSA_CONFIG_PATH="$out/no-card.conf" ALSOFT_DRIVERS=alsa --
rm -f "$out/driver-card.raw"

# ---- the game itself ----

# The program the game is (avp_gl), run as a player's game runs (no Hudson), hidden, for 40 seconds against the fake card, its OpenAL device at 44100 Hz (OpenAL Soft's own setting,
# in a file named by ALSOFT_CONF) so that the films it starts with, which are 44100 Hz, go out unchanged. The game starts with two films, logos.bik (15.7 s) and then IntroSound.smk
# (95 s, which the 40 seconds cut short). What ALSA was given is held to each film's decoded sound: found in what was played by its first loud sound, since the game plays
# one film after the other, and sample for sample from there. (Found by the first run of this test, 12-15: the start-up sound is these two films, one after the other.)
say "== the game itself: its start-up films' sound through ALSA"
if [ ! -x "$build/avp_gl" ] || [ -z "${DISPLAY:-}" ]; then
	say "  not run: this needs the built avp_gl and an X server (DISPLAY)"
else
	game="$out/game-run"
	mkdir -p "$game" "$out/xdg" || exit 2
	# the data as links, except the files the game writes (the game writes into its save folder, which is XDG_DATA_HOME's: made here), and the shaders, from this tree
	for entry in "$data"/*; do
		name=$(basename "$entry")
		case "$name" in avp_log*.txt | AliensVsPredator.cfg | shaders) continue ;; esac
		ln -s "$entry" "$game/$name"
	done
	mkdir -p "$game/shaders" && ln -s "$tree/avpx/shaders/glsl" "$game/shaders/glsl"
	printf '[general]\nfrequency = 44100\n' > "$out/alsoft.conf"
	( cd "$out" && exec "$out/alsa_file_sink" $((44100 * 8)) 2> "$out/game.sink.txt" ) &
	sink=$!
	sleep 0.3
	( cd "$game" && ulimit -f 400000 && ALSA_CONFIG_PATH="$card_conf" ALSOFT_CONF="$out/alsoft.conf" XDG_DATA_HOME="$out/xdg" AVPX_WINDOW_HIDDEN=1 timeout 40 "$build/avp_gl" > "$out/game.output.txt" 2>&1 )
	kill "$sink" 2>/dev/null
	wait "$sink" 2>/dev/null
	mv -f "$out/played.pcm" "$out/game.played" 2>/dev/null
	sed 's/^/  /' "$out/game.output.txt" | grep "^  \[sound\]"
	log="$out/xdg/My Games/Aliens versus Predator/avp_log.txt"
	grep -a "Initialised OpenAL successfully" "$log" > /dev/null; check $? "the game started its sound (OpenAL) on its own"
	grep -a "^film: FMVs/IntroSound.smk starts" "$log" | sed 's/^/  /' | cut -c1-200
	grep -a -q "^film: FMVs/IntroSound.smk starts" "$log"; check $? "the game started its start-up film, IntroSound.smk"
	decode_here "$data/FMVs/logos.bik" "$out/game.logos.decoded" "$out/game.logos.format.txt" /dev/null
	decode_here "$data/FMVs/IntroSound.smk" "$out/game.intro.decoded" "$out/game.intro.format.txt" /dev/null
	grep -q "^sound: 2 channels, 44100 Hz, 16 bits" "$out/game.logos.format.txt"; check $? "logos.bik's sound is 2 channels, 44100 Hz, 16 bits"
	grep -q "^sound: 2 channels, 44100 Hz, 16 bits" "$out/game.intro.format.txt"; check $? "IntroSound.smk's sound is 2 channels, 44100 Hz, 16 bits"
	compare_pcm "$out/game.played" "$out/game.logos.decoded" 2 44100 16 matching 1 search | sed 's/^/  /'
	check "${PIPESTATUS[0]}" "the game's own first film, logos.bik, came out of ALSA as the decoder's sound, every sample, to within 0.3 s of its end"
	compare_pcm "$out/game.played" "$out/game.intro.decoded" 2 44100 16 all-played 1 search | sed 's/^/  /'
	check "${PIPESTATUS[0]}" "the game's own second film, IntroSound.smk, came out of ALSA as the decoder's sound, every sample, as far as the run went"
fi

if [ "$failed" -eq 0 ]; then
	say "all sound tests passed"
	exit 0
fi
say "$failed sound checks FAILED"
exit 1
