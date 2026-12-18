#!/usr/bin/env bash
# run-x11-tests.sh: builds and runs the four tests of the game's X11 window layer, its OpenGL screen calls and its flat-screen shaders, on Linux (Ubuntu, 32-bit gcc, libx11-dev:i386 and libgl-dev:i386).
# Written 2026-12-15 for the AvP port (GL sub-MVP 1).
#
#   bash tests/linux/run-x11-tests.sh [folder of the third-party headers: AL/, enet/, fmt/ ...]
#
# x11_input_test needs no X server (the keyboard and the mouse, from events made by the test). x11_window_probe needs one (DISPLAY): it opens its window
# UNMAPPED, so nothing is shown on any screen, and sends its own events to it from a second connection. Each prints "N ok, M failed"; this script says
# the exit code of each and ends with 1 if either failed.
set -u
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

echo "== x11_input_test"
g++ $flags $inc "$root/tests/linux/x11_input_test.cpp" "$root/avpx/platform/linux/platform_input_x11.cpp" -o "$out/x11_input_test" || { echo "x11_input_test did not build"; exit 1; }
"$out/x11_input_test" || status=1

echo "== x11_window_probe"
g++ $flags $inc "$root/tests/linux/x11_window_probe.cpp" "$root/avpx/platform/linux/platform_window_x11.cpp" "$root/avpx/platform/linux/platform_window_x11_game.cpp" \
	"$root/avpx/platform/linux/platform_input_x11.cpp" "$root/tests/linux/x11_probe_helpers.cpp" -lX11 -lGL -o "$out/x11_window_probe" || { echo "x11_window_probe did not build"; exit 1; }
"$out/x11_window_probe" || status=1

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
