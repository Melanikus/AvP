#!/usr/bin/env bash
# run-x11-tests.sh: builds and runs the four tests of the game's X11 window layer, its OpenGL screen calls and its flat-screen shaders, on Linux (Ubuntu, 32-bit gcc, libx11-dev:i386 and libgl-dev:i386).
# Written 2026-12-15 for the AvP port (GL sub-MVP 1).
#
#   bash tests/linux/run-x11-tests.sh [folder of the third-party headers: AL/, enet/, fmt/ ...]
#
# "mutations" as the first word runs the pointer probe against the window file with one line broken at a time (each must be RED).
# x11_input_test needs no X server (the keyboard and the mouse, from events made by the test). x11_window_probe needs one (DISPLAY): it opens its window
# UNMAPPED, so nothing is shown on any screen, and sends its own events to it from a second connection. Each prints "N ok, M failed"; this script says
# the exit code of each and ends with 1 if either failed.
set -u
mode=""
[ "${1:-}" = "mutations" ] && { mode=mutations; shift; }
root="$(cd "$(dirname "$0")/../.." && pwd)"
third="${1:-}"
out="${TMPDIR:-/tmp}/avp-x11-tests-$$"
mkdir -p "$out"

inc=""
for d in avpx/engine/core avpx/engine/files avpx/engine/film avpx/engine/maths avpx/engine/network avpx/engine/sound avpx/engine/text avpx/engine/world avpx/game/alien-paths avpx/game/hud avpx/game/level-objects avpx/game/levels avpx/game/main avpx/game/menus avpx/game/player avpx/game/weather-water avpx/platform/linux avpx/platform/shared avpx/renderer/opengl avpx/renderer/shared avpx/testing/support avpx/engine/memory avpx/game/creatures avpx/game/effects avpx/game/weapons avpx/testing/hudson \
	dependencies/libbinkdec/include dependencies/libsmackerdec/include avpx/platform/linux/include; do
	inc="$inc -I$root/$d"
done
[ -n "$third" ] && inc="$inc -I$third"

# THE WORD SIZE (added 2026-12-18): 32-bit is the default, as CMakeLists.txt's main build; AVP_WORD=64 builds and runs the same tests 64-bit (what CI's 64-bit Linux job does)
case "${AVP_WORD:-32}" in
	32) wordflag=-m32 ;;
	64) wordflag=-m64 ;;
	*) echo "AVP_WORD is 32 or 64, not '${AVP_WORD}'"; exit 2 ;;
esac

# the same settings as CMakeLists.txt: 32-bit (or 64, above), SSE2, unsigned char, no fused multiply-add, 64-bit files and times
flags="-std=gnu++17 $wordflag -msse2 -mfpmath=sse -funsigned-char -ffp-contract=off -w -DNDEBUG -DUSE_OPENAL -DUSE_NULL_RENDERER -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64"

status=0

# THE MUTATIONS (added 2026-12-20, "mutations" as the first word, as run-gl-hostile-tests.sh has them): the real window file with one line broken, which the pointer probe must catch (RED), and exit 1 when one survives
if [ "$mode" = mutations ]; then
	survivors=0
	mkdir -p "$out/mut"
	probe_mutation() { # <name> <sed expression> [the probe's file, in tests/linux: x11_pointer_probe.cpp when none is given]
		local name=$1 expr=$2 probe=${3:-x11_pointer_probe.cpp}
		tr -d '\r' < "$root/avpx/platform/linux/platform_window_x11.cpp" > "$out/mut/platform_window_x11.cpp.orig"
		sed "$expr" "$out/mut/platform_window_x11.cpp.orig" > "$out/mut/platform_window_x11.cpp"
		if cmp -s "$out/mut/platform_window_x11.cpp" "$out/mut/platform_window_x11.cpp.orig"; then echo "  NOT MADE   $name   (the sed changed nothing: the line it looks for has moved)"; survivors=$((survivors + 1)); return; fi
		if ! g++ $flags $inc "$root/tests/linux/$probe" "$out/mut/platform_window_x11.cpp" -lX11 -lGL -o "$out/mut/p" 2>"$out/mut/build.txt"; then echo "  RED (does not build)   $name"; return; fi
		local result code
		result=$(timeout 60 "$out/mut/p" 2>&1); code=$?
		if [ $code -ne 0 ]; then echo "  RED   $name   ($(echo "$result" | grep -c FAILED) checks failed, exit $code)"; else echo "  SURVIVED   $name"; survivors=$((survivors + 1)); fi
	}
	echo "== mutations of platform_window_x11.cpp's pointer and double-click time"
	probe_mutation "the busy pointer is never given"                  's/^\t\tXDefineCursor(state.display, state.window, busyCursor);.*$/\t\t;/'
	probe_mutation "asked again, it is done again (refused as no change)" 's/if (busy == busyShown \&\& state.window == busyShownOn)/if (false)/'
	probe_mutation "a number of seven digits is taken"                's/++digits > 6/++digits > 60/'
	probe_mutation "a number with letters in it is taken"             's/if (\*c < .0. || \*c > .9. || ++digits > 6)/if (++digits > 6)/'
	probe_mutation "a window opened again keeps the pointer given to the one before" 's/^\tbusyShown = false;$/\t;/; s/^\tbusyShownOn = 0;$/\t;/; s/^\tbusyCursorOn = NULL;$/\t;/'
	probe_mutation "a property longer than the limit is read"         's/ \&\& after == 0 \&\& / \&\& /'
	# (a property of another type than the one asked for is no mutation to try: the server itself gives no bytes for it, so the type check beside is the second of two guards, an equivalent mutant)
	probe_mutation "a double-click time of 0 or less is taken"        's/if (into != NULL \&\& value >= 1 \&\& value <= most)/if (into != NULL \&\& value <= most)/'
	probe_mutation "a name's padding is not skipped"                  's/^\t\tr.Skip((4 - nameLength % 4) % 4);$/\t\t;/'
	probe_mutation "a window opened again is served the settings kept for the one before" 's/^\tdesktopKeptOnce = false;$/\t;/; s/^\tdesktopKeptFor = NULL;$/\t;/'
	probe_mutation "the busy pointer is given with no window"         's/if (!state.open || state.display == NULL || state.window == 0)$/if (false)/'
	echo "== mutations of platform_window_x11.cpp's files-dropped-on-the-window (the drop probe must go RED on each)"
	probe_mutation "the drag's source is not kept"                    's/dnd.source = source;/dnd.source = 0;/' x11_drop_probe.cpp
	probe_mutation "a position from any window is answered"           's/if (dnd.source == 0 || (Window)message.data.l\[0\] != dnd.source)$/if (false)/' x11_drop_probe.cpp
	probe_mutation "a list sent in pieces (INCR) is taken as the list" 's/else if (type == dnd.incr)/else if (false)/' x11_drop_probe.cpp
	probe_mutation "a source that never answers is waited for for ever" 's/if (now.tv_sec - dnd.askedAt.tv_sec > kDropSecondsToWait)/if (false)/' x11_drop_probe.cpp
	probe_mutation "a second drop is taken before the first was"      's/if (!dnd.offersFiles || dnd.news || dnd.converting)/if (!dnd.offersFiles)/' x11_drop_probe.cpp
	probe_mutation "the list's property is left on the window"        's/, True, AnyPropertyType, \&type/, False, AnyPropertyType, \&type/' x11_drop_probe.cpp
	probe_mutation "the window says it takes files with none asked"   's/if (state.acceptDrops)$/if (true)/' x11_drop_probe.cpp
	probe_mutation "an old version (below 3) of the protocol is followed" 's/version < 3/version < 1/' x11_drop_probe.cpp
	probe_mutation "a list sent in pieces (INCR) is not left alone (the property is deleted, which starts the transfer)" 's/if (type == dnd.incr)$/if (false)/' x11_drop_probe.cpp
	probe_mutation "the source is told it took the files when every name was refused" 's/taken = taken || !names\[i\].empty();/taken = true;/' x11_drop_probe.cpp
	probe_mutation "a drag that offers no files is accepted"          's/bool const accept = dnd.offersFiles \&\& !dnd.news \&\& !dnd.converting;/bool const accept = true;/' x11_drop_probe.cpp
	rm -rf "$out"
	[ $survivors -eq 0 ] || exit 1
	exit 0
fi

echo "== x11_input_test"
g++ $flags $inc "$root/tests/linux/x11_input_test.cpp" "$root/avpx/platform/linux/platform_input_x11.cpp" -o "$out/x11_input_test" || { echo "x11_input_test did not build"; exit 1; }
"$out/x11_input_test" || status=1

echo "== x11_window_probe"
g++ $flags $inc "$root/tests/linux/x11_window_probe.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" "$root/avpx/platform/linux/platform_window_x11_game.cpp" \
	"$root/avpx/platform/linux/platform_input_x11.cpp" "$root/tests/linux/x11_probe_helpers.cpp" -lX11 -lGL -o "$out/x11_window_probe" || { echo "x11_window_probe did not build"; exit 1; }
"$out/x11_window_probe" || status=1

echo "== x11_pointer_probe"
g++ $flags $inc "$root/tests/linux/x11_pointer_probe.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" -lX11 -lGL -o "$out/x11_pointer_probe" || { echo "x11_pointer_probe did not build"; exit 1; }
"$out/x11_pointer_probe" || status=1

echo "== x11_drop_probe"
g++ $flags $inc "$root/tests/linux/x11_drop_probe.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" -lX11 -lGL -o "$out/x11_drop_probe" || { echo "x11_drop_probe did not build"; exit 1; }
"$out/x11_drop_probe" || status=1

echo "== gl_screen_probe"
g++ $flags $inc "$root/tests/linux/gl_screen_probe.cpp" "$root/avpx/renderer/opengl/render_gl_screen.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" "$root/avpx/renderer/opengl/platform_gl_readback.cpp" \
	"$root/avpx/platform/linux/platform_time_posix.cpp" "$root/avpx/platform/linux/os_compat_posix.cpp" -lX11 -lGL -o "$out/gl_screen_probe" || { echo "gl_screen_probe did not build"; exit 1; }
"$out/gl_screen_probe" || status=1

echo "== gl_hud_shader_probe"
g++ $flags $inc -I"$root/dependencies/khronos-opengl/include" "$root/tests/linux/gl_hud_shader_probe.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" "$root/avpx/renderer/opengl/platform_gl_readback.cpp" \
	-lX11 -lGL -o "$out/gl_hud_shader_probe" || { echo "gl_hud_shader_probe did not build"; exit 1; }
(cd "$root" && "$out/gl_hud_shader_probe") || status=1

echo "== gl_editor_shader_probe"
g++ $flags $inc -I"$root/dependencies/khronos-opengl/include" "$root/tests/linux/gl_editor_shader_probe.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" "$root/avpx/renderer/opengl/platform_gl_readback.cpp" \
	-lX11 -lGL -o "$out/gl_editor_shader_probe" || { echo "gl_editor_shader_probe did not build"; exit 1; }
"$out/gl_editor_shader_probe" "$root" || status=1

echo "== gl_targets_probe"
g++ $flags $inc -I"$root/dependencies/khronos-opengl/include" "$root/tests/linux/gl_targets_probe.cpp" "$root/avpx/renderer/opengl/render_gl_targets.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" \
	-lX11 -lGL -o "$out/gl_targets_probe" || { echo "gl_targets_probe did not build"; exit 1; }
"$out/gl_targets_probe" || status=1

rm -rf "$out"
exit $status
