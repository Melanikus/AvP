#!/usr/bin/env bash
# run-gl-hostile-tests.sh: builds and runs the two hostile-input tests of the OpenGL shadow mask and surface pictures on Linux (Ubuntu, 32-bit gcc), and with "mutations" as the first
# word, each mutation red: the real source with one line broken, which a test must catch. Written 2026-12-15 for the AvP port. Modified 2026-12-18 for the AvP port: a third
# test, plain_read_test (plain_write.h's PlainRead_Open on Linux, which the OpenGL renderer reads every shader file through), and its mutations of plain_write_posix.h.
#
#   bash tests/linux/run-gl-hostile-tests.sh [mutations] [folder of the third-party headers: AL/, enet/, fmt/ ...]
#
# Neither test needs an X server or a card: what the files ask of the window and the card is faked in the tests (their heads say how). Each prints "N ok, M failed".
# THE MUTATIONS. Each one is a sed on a COPY of the file (the repository's own files are never changed), the test built against the copy, and it is RED when the test fails to
# build, crashes, or says "M failed" with M above 0. A mutation that stays green is a SURVIVOR: a check that cannot fail, said at the end, and the exit code is 1.
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"
mode=""
[ "${1:-}" = "mutations" ] && { mode=mutations; shift; }
third="${1:-}"
out="${TMPDIR:-/tmp}/avp-gl-hostile-$$"
mkdir -p "$out/mut"

inc=""
for d in avpx/engine/core avpx/engine/files avpx/engine/film avpx/engine/maths avpx/engine/network avpx/engine/sound avpx/engine/text avpx/engine/world avpx/game/alien-paths avpx/game/hud avpx/game/level-objects avpx/game/levels avpx/game/main avpx/game/menus avpx/game/player avpx/game/weather-water avpx/platform/linux avpx/platform/shared avpx/renderer/opengl avpx/renderer/shared avpx/testing/support avpx/engine/memory avpx/game/creatures avpx/game/effects avpx/game/weapons avpx/testing/hudson \
	dependencies/libbinkdec/include dependencies/libsmackerdec/include dependencies/khronos-opengl/include avpx/platform/linux/include; do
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

# build <program> <test source> <the file under test> [folder of the file under test, for a mutated copy]
build_mask() { # <folder holding render_gl_shadow_mask.cpp and .h> <program>
	g++ $flags -I"$1" $inc "$root/tests/linux/gl_shadow_mask_test.cpp" "$1/render_gl_shadow_mask.cpp" -o "$2" 2>"$out/build.txt"
}
build_surface() { # <folder holding render_gl_surface_pictures.cpp> <program>
	g++ $flags $inc "$root/tests/linux/gl_surface_pictures_test.cpp" "$1/render_gl_surface_pictures.cpp" "$root/avpx/renderer/shared/render_math.cpp" -o "$2" 2>"$out/build.txt"
}
build_read() { # <folder holding plain_write_posix.h: searched first, so that a mutated copy is the one taken> <program>
	# -DPLAIN_WRITE_POSIX_H_PATH: the header's own text, which the test reads for the flags of its opens (a mutated copy's, when it mutates)
	g++ $flags -I"$1" -DPLAIN_WRITE_POSIX_H_PATH="\"$1/plain_write_posix.h\"" $inc "$root/tests/linux/plain_read_test.cpp" "$root/avpx/platform/linux/os_compat_posix.cpp" -o "$2" 2>"$out/build.txt"
}

# build_flush <folder holding logString.cpp: the real one, or a mutated copy> <program>  (added 2026-12-20: the log's crash flush thread, LogStartCrashFlush; the real logString.cpp and utilities.cpp with the small
# platform files they stand on; the test says what it stands in for. It needs no X server.)
build_flush() {
	g++ $flags $inc "$root/tests/linux/log_crash_flush_test.cpp" "$1/logString.cpp" "$root/avpx/engine/files/utilities.cpp" "$root/avpx/platform/linux/os_compat_posix.cpp" \
		"$root/avpx/platform/linux/platform_text_posix.cpp" "$root/avpx/platform/linux/platform_time_posix.cpp" -lpthread -o "$2" 2>"$out/build.txt"
}

status=0

if [ -z "$mode" ]; then
	echo "== gl_shadow_mask_test"
	build_mask "$root/avpx/renderer/opengl" "$out/mask" || { echo "gl_shadow_mask_test did not build"; head -20 "$out/build.txt"; exit 1; }
	"$out/mask" || status=1
	echo "== gl_shadow_mask_test (a card that lacks a function)"
	"$out/mask" missing || status=1

	echo "== gl_surface_pictures_test"
	build_surface "$root/avpx/renderer/opengl" "$out/surface" || { echo "gl_surface_pictures_test did not build"; head -20 "$out/build.txt"; exit 1; }
	"$out/surface" || status=1

	echo "== plain_read_test"
	build_read "$root/avpx/platform/linux" "$out/read" || { echo "plain_read_test did not build"; head -20 "$out/build.txt"; exit 1; }
	# 60 seconds at most: an open that waits on the test's pipe would wait for ever (timeout's own code, 124, is a failure here); run from $out, where it makes its folder
	(cd "$out" && timeout 60 ./read) || status=1

	echo "== log_crash_flush_test"
	build_flush "$root/avpx/engine/files" "$out/flush" || { echo "log_crash_flush_test did not build"; head -20 "$out/build.txt"; exit 1; }
	# it makes its own folder in the folder it is run from; 120 seconds at most (a thread that never answers would wait for ever)
	(cd "$out" && timeout 120 ./flush) || status=1

	rm -rf "$out"
	exit $status
fi

# ---- the mutations
survivors=0
reds=0

# one <name> <test: mask|surface|missing> <file> <sed expression>
mutate() {
	local name=$1 which=$2 file=$3 expr=$4
	# ONLY=<regex of names> runs just those mutations (to try a changed one without the whole run)
	[ -n "${ONLY:-}" ] && ! echo "$name" | grep -qE "$ONLY" && return
	rm -rf "$out/mut"; mkdir -p "$out/mut"
	cp "$root/avpx/renderer/opengl/render_gl_shadow_mask.cpp" "$root/avpx/renderer/opengl/render_gl_shadow_mask.h" "$root/avpx/renderer/opengl/render_gl_surface_pictures.cpp" "$out/mut/"
	tr -d '\r' < "$root/avpx/renderer/opengl/$file" > "$out/mut/$file.orig"
	sed "$expr" "$out/mut/$file.orig" > "$out/mut/$file"
	if cmp -s "$out/mut/$file" "$out/mut/$file.orig"; then
		echo "  NOT MADE   $name   (the sed changed nothing: the line it looks for has moved)"
		survivors=$((survivors + 1))
		return
	fi

	local result
	case "$which" in
		surface)
			if ! build_surface "$out/mut" "$out/mut/p"; then echo "  RED (does not build)   $name"; reds=$((reds + 1)); return; fi
			result=$("$out/mut/p" 2>&1); local code=$?;;
		*)
			if ! build_mask "$out/mut" "$out/mut/p"; then echo "  RED (does not build)   $name"; reds=$((reds + 1)); return; fi
			if [ "$which" = missing ]; then result=$("$out/mut/p" missing 2>&1); else result=$("$out/mut/p" 2>&1); fi
			local code=$?;;
	esac
	if [ $code -ne 0 ]; then
		echo "  RED   $name   ($(echo "$result" | grep -c FAILED) checks failed, exit $code)"
		reds=$((reds + 1))
	else
		echo "  SURVIVED   $name"
		survivors=$((survivors + 1))
	fi
}

echo "== mutations of render_gl_shadow_mask.cpp / .h"
mutate "a window of no size is not refused"                 mask render_gl_shadow_mask.cpp 's/ || width < 1 || height < 1)/)/'
mutate "a size change does not make a new mask"              mask render_gl_shadow_mask.cpp 's/maskWidth != width || maskHeight != height/false/'
mutate "the old mask is not given back on a size change"     mask render_gl_shadow_mask.cpp '0,/\t\tGiveBack();/s//\t\t;/'
mutate "a refusal is tried again every frame"                mask render_gl_shadow_mask.cpp 's/\t\tif (failedWidth == width && failedHeight == height)/\t\tif (false)/'
mutate "a refusal holds whatever size the window changes to" mask render_gl_shadow_mask.cpp 's/failedWidth == width && failedHeight == height/failedWidth != 0/'
mutate "the world's depth failing is ignored"                mask render_gl_shadow_mask.cpp 's/if (!copied)/if (false)/'
mutate "a depth to copy from is not used"                    mask render_gl_shadow_mask.cpp 's/depthFrom != 0 ? GLTarget_CopyDepth(depthFrom, maskTarget) : //'
mutate "the bind failing is ignored"                         mask render_gl_shadow_mask.cpp 's/return GLTarget_Bind(maskTarget);/GLTarget_Bind(maskTarget); return true;/'
mutate "a run with no screen still asks the card"            mask render_gl_shadow_mask.cpp 's/if (Headless || !EnsureFunctions()/if (!EnsureFunctions()/'
mutate "DrawInto(true) with no mask says yes"                mask render_gl_shadow_mask.cpp 's/return maskTarget != 0 && GLTarget_Bind(maskTarget);/GLTarget_Bind(maskTarget); return true;/'
mutate "DrawInto(false) does not bind the screen"            mask render_gl_shadow_mask.cpp 's/\t\tGLTarget_BindScreen();/\t\t;/'
mutate "Empty does not turn the scissor off"                 mask render_gl_shadow_mask.cpp 's/\tgl.Disable(GL_SCISSOR_TEST);/\t;/'
mutate "Empty does not put the scissor back"                 mask render_gl_shadow_mask.cpp 's/\t\tgl.Enable(GL_SCISSOR_TEST);/\t\t;/'
mutate "Empty turns the scissor on when it was off"          mask render_gl_shadow_mask.cpp 's/\tif (scissor)$/\tif (true)/'
mutate "Empty clears with no mask"                           mask render_gl_shadow_mask.cpp 's/if (maskTarget == 0 || !EnsureFunctions())/if (!EnsureFunctions())/'
mutate "the given-back mask is not forgotten"                mask render_gl_shadow_mask.cpp 's/\tmaskTarget = 0;//'
mutate "Release does not forget a refusal"                   mask render_gl_shadow_mask.cpp '/^void GLShadowMask_Release()/,/^}/ { s/^\tfailedWidth = 0;$/\t;/; s/^\tfailedHeight = 0;$/\t;/ }'
mutate "the mask is emptied to something other than 0"       mask render_gl_shadow_mask.cpp 's/GLTarget_ClearColour(maskTarget, 0, 0.0f, 0.0f, 0.0f, 0.0f)/GLTarget_ClearColour(maskTarget, 0, 1.0f, 0.0f, 0.0f, 0.0f)/'
mutate "a function the card lacks is not noticed"            missing render_gl_shadow_mask.cpp 's/all = all && address != NULL;/;/'
mutate "the flare grey: not a number paints"                 mask render_gl_shadow_mask.h 's/if (!(amount > 0.0f))/if (amount < 0.0f)/'
# the two guards of an amount above 1 (the early return at 1 and the final clamp to 255) each cover the other, so either gone alone is an EQUIVALENT mutant (nothing can show it); both gone is the one that must be red
mutate "the flare grey: above 1 is held by neither guard"       mask render_gl_shadow_mask.h 's/if (amount >= 1.0f)/if (amount >= 1.0e30f)/; s/return grey > 255 ? 255 : grey;/return grey;/'
mutate "the flare grey: rounded down"                        mask render_gl_shadow_mask.h 's/if ((float)grey < scaled)/if (false)/'

echo "== mutations of render_gl_surface_pictures.cpp"
S=render_gl_surface_pictures.cpp
mutate "a draw with no axes goes on"                         surface $S 's/ || worldAxes == NULL)/)/'
mutate "a window of no size is not refused"                  surface $S 's/ || width < 1 || height < 1 || !EnsureFunctions())/ || !EnsureFunctions())/'
mutate "a size change does not make new targets"             surface $S 's/targetsWidth == width && targetsHeight == height/true/'
mutate "a refusal is tried again every frame"                surface $S 's/ || (failedWidth == width && failedHeight == height))/ || false)/'
mutate "a refusal holds whatever size the window changes to" surface $S 's/failedWidth == width && failedHeight == height/failedWidth != 0/'
mutate "a refusal of the card is forgotten at a new size (the capability flag is gone)" surface $S 's/cannotDrawThem || //'
mutate "Release does not forget what the card or renderer lacks"  surface $S '/^void SurfacePictures_Release()/,/^}/ s/^\tcannotDrawThem = false;$/\t;/'
mutate "the reason is written for each size, not once"            surface $S '/void SayOnce(const char \*why)/,/^\t}/ s/if (said != why)/if (true)/'
mutate "the surface pictures are not given back first"       surface $S 's/\t\tGLTarget_Release(surfaceTarget);   \/\/ the one that took the distance picture goes first/\t\tGLTarget_Release(distanceTarget);/'
mutate "the distance picture is kept when the surface ones are refused" surface $S 's/^\t\tGiveTheTargetsBack();$/\t\t;/'
# (a refused draw fails before it changes any setting, so its PutBack is an EQUIVALENT mutant when gone; the one that must be red is the PutBack at the end of a whole draw)
mutate "the card's settings are not put back after a whole draw"    surface $S 's/^\tPutBack(saved);$/\t;/'
mutate "the screen is not bound again after a refused draw"  surface $S '0,/\t\tGLTarget_BindScreen();/s//\t\t;/'
mutate "a draw adding to a list still clears"                surface $S 's/\tif (!addToWhatIsThere)$/\tif (true)/'
mutate "the normals are not emptied by a draw"               surface $S 's/\t\tGLTarget_ClearColour(surfaceTarget, 1, 0, 0, 0, 0);//'
mutate "Release does not forget a refusal"                   surface $S '/^void SurfacePictures_Release()/,/^}/ { s/^\tfailedWidth = 0;$/\t;/; s/^\tfailedHeight = 0;$/\t;/ }'
mutate "a run with no screen can draw them"                  surface $S 's/if (Headless || !PlatformGL_IsReady() || !EnsureFunctions())/if (!PlatformGL_IsReady() || !EnsureFunctions())/'
mutate "a card that can't draw them keeps the relief on"     surface $S 's/\t\ttextureRelief.TurnOff();//'
mutate "the end does not give back every target"             surface $S 's/\tGLTarget_ReleaseAll();//'
mutate "the end does not give back the list of normals"      surface $S 's/\tSurfaceNormals_Release();$/\t;/'
mutate "the start makes the list for a different size"       surface $S 's/SurfaceNormals_Create(kMainListCorners);/SurfaceNormals_Create(kMainListCorners + 1);/'
mutate "the relief depth is set with no walk"                surface $S 's/march ? ReliefDepthNow : 0.0f/ReliefDepthNow/'
mutate "the height flip is lost"                             surface $S 's/ReliefHeightFlipped ? -1.0f : 1.0f/1.0f/'
mutate "the tilt flip is lost"                               surface $S 's/ReliefTiltFlipped ? -1.0f : 1.0f/1.0f/'
mutate "relief could run with the pictures off"              surface $S 's/return textureRelief.IsOn() && d3d.surfaceReliefEffect/return d3d.surfaceReliefEffect/'
mutate "the distance is not cleared to far"                  surface $S 's/GLTarget_ClearColour(distanceTarget, 0, 1.0f, 1.0f, 1.0f, 1.0f)/GLTarget_ClearColour(distanceTarget, 0, 0.0f, 0.0f, 0.0f, 0.0f)/'
mutate "the draws asked are not counted"                     surface $S 's/\tdrawsAsked++;//'

# one <name> <sed expression>, on a copy of avpx/platform/linux/plain_write_posix.h tried by plain_read_test, with a time limit: a mutation can
# make an open wait for ever on the test's pipe, and the limit (timeout's code, 124) makes that a red
mutate_read() {
	local name=$1 expr=$2
	[ -n "${ONLY:-}" ] && ! echo "$name" | grep -qE "$ONLY" && return
	rm -rf "$out/mut"; mkdir -p "$out/mut"
	tr -d '\r' < "$root/avpx/platform/linux/plain_write_posix.h" > "$out/mut/plain_write_posix.h.orig"
	sed "$expr" "$out/mut/plain_write_posix.h.orig" > "$out/mut/plain_write_posix.h"
	if cmp -s "$out/mut/plain_write_posix.h" "$out/mut/plain_write_posix.h.orig"; then
		echo "  NOT MADE   $name   (the sed changed nothing: the line it looks for has moved)"
		survivors=$((survivors + 1))
		return
	fi

	if ! build_read "$out/mut" "$out/mut/p"; then echo "  RED (does not build)   $name"; reds=$((reds + 1)); return; fi
	local result code
	result=$(cd "$out/mut" && timeout 30 ./p 2>&1); code=$?
	if [ $code -ne 0 ]; then
		echo "  RED   $name   ($(echo "$result" | grep -c FAILED) checks failed, exit $code)"
		reds=$((reds + 1))
	else
		echo "  SURVIVED   $name"
		survivors=$((survivors + 1))
	fi
}

echo "== mutations of plain_write_posix.h's PlainRead_Open"
R='/^inline HANDLE PlainRead_Open(/,/^}/'
mutate_read "a link at the name is followed"                  "$R s/O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC/O_RDONLY | O_NONBLOCK | O_NOCTTY | O_CLOEXEC/"
mutate_read "the open waits on a pipe"                        "$R s/O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC/O_RDONLY | O_NOFOLLOW | O_NOCTTY | O_CLOEXEC/"
mutate_read "the open can make a terminal the game's"          "$R s/O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC/O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC/"
mutate_read "a folder that is a link is refused"               "$R s/open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC)/open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)/"
mutate_read "the folder is left open"                          "$R s/^\tclose(held);$/\t;/"
mutate_read "a refused file is left open"                     "$R { /if (whyNot)/,/^\t}/ s/^\t\tclose(file);$/\t\t;/ }"
mutate_read "a second name is let through"                    "$R s/what.st_nlink != 1 ? /false ? /"
mutate_read "a pipe is let through"                           "$R s/!S_ISREG(what.st_mode) ? /false ? /"
mutate_read "a folder is let through"                         "$R s/S_ISDIR(what.st_mode) ? \"the name is a folder\"/false ? \"\"/; s/!S_ISREG(what.st_mode) ? /false ? /"
mutate_read "a name with a / is let through"                  "$R s/ || name.find('\\/') != std::string::npos//"
mutate_read "a name . or .. is let through"                   "$R s/ || name == \".\" || name == \"..\"//"
mutate_read "a file that isn't there is said as refused"      "$R s/^\t\tif (error != ENOENT)$/\t\tif (true)/"
# no memory to hold the open file: the descriptor is left open (both bodies; added 2026-12-18)
mutate_read "PlainRead_Open leaves its descriptor open with no memory"  "$R { /handle == INVALID_HANDLE_VALUE/,/return handle;/ s/^\t\tclose(file);$/\t\t;/ }"
mutate_read "PlainWrite_Open leaves its descriptor open with no memory" "/^inline HANDLE PlainWrite_Open(/,/^}/ { /handle == INVALID_HANDLE_VALUE/,/return handle;/ s/^\t\tclose(file);$/\t\t;/ }"
# the open that follows a name found plain: O_NONBLOCK is tried by a pipe swapped in after the look (plain_read_test's TestFstatat), O_NOCTTY can't be tried, so the header's text is read, in code only (the
# last mutations: a flag named only in a comment after the line must be red too, as the rows once read the whole line and a comment was enough to fool them)
mutate_read "PlainWrite_Open waits for a reader or a writer"   "/^inline HANDLE PlainWrite_Open(/,/^}/ s/how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC/how | O_NOFOLLOW | O_NOCTTY | O_CLOEXEC/"
mutate_read "PlainWrite_Open can make a terminal the game's"    "/^inline HANDLE PlainWrite_Open(/,/^}/ s/how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC/how | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC/"
# O_NONBLOCK made 0 for the one open, its line as it was: only the pipe swapped in can show it (the open waits, and the time limit makes it red)
mutate_read "PlainWrite_Open's O_NONBLOCK is 0 where it is used, its line unchanged" $'/^inline HANDLE PlainWrite_Open(/,/^}/ {\n/how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);$/ {\ni #pragma push_macro("O_NONBLOCK")\ni #undef O_NONBLOCK\ni #define O_NONBLOCK 0\na #pragma pop_macro("O_NONBLOCK")\n}\n}'
# the same for an open to READ only (its line as it was): the write half of the swap row passes, so only the read half can show it, by the open waiting for a writer (added after the
# review of the swap row: every other O_NONBLOCK mutation hangs on the write half first, so the read half had never been shown red by one of its own)
mutate_read "PlainWrite_Open's O_NONBLOCK is 0 for an open to read only, its line unchanged" $'/^inline HANDLE PlainWrite_Open(/,/^}/ {\n/how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);$/ {\ni int const realNonblock = O_NONBLOCK;\ni #pragma push_macro("O_NONBLOCK")\ni #undef O_NONBLOCK\ni #define O_NONBLOCK (how == O_RDONLY ? 0 : realNonblock)\na #pragma pop_macro("O_NONBLOCK")\n}\n}'
mutate_read "PlainWrite_Open's O_NONBLOCK is named only in a comment after its line" "/^inline HANDLE PlainWrite_Open(/,/^}/ s#how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);#how | O_NOFOLLOW | O_NOCTTY | O_CLOEXEC); // O_NONBLOCK#"
mutate_read "PlainWrite_Open's O_NOCTTY is named only in a comment after its line"   "/^inline HANDLE PlainWrite_Open(/,/^}/ s#how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);#how | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC); // O_NOCTTY#"
mutate_read "PlainRead_Open's O_NOCTTY is named only in a comment after its line"    "$R s#O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);#O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC); // O_NOCTTY#"

# one <name> <sed expression>, on a copy of avpx/engine/files/logString.cpp tried by log_crash_flush_test (added 2026-12-20), with a time limit
mutate_flush() {
	local name=$1 expr=$2
	[ -n "${ONLY:-}" ] && ! echo "$name" | grep -qE "$ONLY" && return
	rm -rf "$out/mut"; mkdir -p "$out/mut"
	tr -d '\r' < "$root/avpx/engine/files/logString.cpp" > "$out/mut/logString.cpp.orig"
	sed "$expr" "$out/mut/logString.cpp.orig" > "$out/mut/logString.cpp"
	if cmp -s "$out/mut/logString.cpp" "$out/mut/logString.cpp.orig"; then
		echo "  NOT MADE   $name   (the sed changed nothing: the line it looks for has moved)"
		survivors=$((survivors + 1))
		return
	fi

	if ! build_flush "$out/mut" "$out/mut/p"; then echo "  RED (does not build)   $name"; reds=$((reds + 1)); return; fi
	local result code
	result=$(cd "$out/mut" && timeout 120 ./p 2>&1); code=$?
	if [ $code -ne 0 ]; then
		echo "  RED   $name   ($(echo "$result" | grep -c FAILED) checks failed, exit $code)"
		reds=$((reds + 1))
	else
		echo "  SURVIVED   $name"
		survivors=$((survivors + 1))
	fi
}

echo "== mutations of logString.cpp's crash flush thread"
mutate_flush "the thread does not write what is waiting before it answers"  's/^\t\t\tlogWriter->WriteWaitingIfFree();$/\t\t\t;/'
mutate_flush "the thread never answers"                                     's/ssize_t const wrote = write(answerWrite, "k", 1);/ssize_t const wrote = 0;/'
mutate_flush "a second start is allowed"                                    's/if (started || !wakeDescriptor/if (!wakeDescriptor/'
mutate_flush "the wake end can make the handler wait"                       's/^\tfcntl(wake\[1\], F_SETFL, O_NONBLOCK);.*$/\t;/'
mutate_flush "the thread ends after its first wake"                         's/ssize_t const wrote = write(answerWrite, "k", 1);/ssize_t const wrote = write(answerWrite, "k", 1); return;/'

echo "$reds red, $survivors survived or were not made"
rm -rf "$out"
[ $survivors -eq 0 ] || exit 1
exit 0
