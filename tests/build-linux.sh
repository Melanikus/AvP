#!/usr/bin/env bash
# Builds and runs the unit tests on Linux, 32-bit, with gcc, from the same tests/<name>.args files the Windows build reads (tests/build.ps1).
# Written 2026-12-15 for the AvP port: the first look at how the game's code behaves on Linux, one test at a time. A test that passes on
# Windows and fails here is a difference between the two systems, and each one is a bug to find.
#
# HOW TO RUN IT, on Linux or in WSL (it needs g++ and the 32-bit libraries: on Ubuntu, the package g++-multilib):
#   bash tests/build-linux.sh [name ...]
# With no names it takes every tests/*.args. Settings, all optional, given in the environment:
#   AVPX_LINUX_TESTS_OUT      the folder each test is built in, one folder per test (default: ~/avpx-linux-tests)
#   AVP_THIRD_PARTY_INCLUDE   a folder of third-party headers (AL/, enet/ ...), searched last, as CMakeLists.txt's option of the same name
#   AVPX_JOBS                 how many tests are built at once (default: one per processor)
# The tests are built side by side, then run one after the other, each from the top of the repository, as on Windows. The last lines say, one
# line per test, and <out>/results.txt keeps them:
#   passed / FAILED / BUILD FAILED / NOT BUILT / NOT RUN, then the test's name, then why.
#
# HOW A WINDOWS SETTING BECOMES A LINUX ONE. A .args file holds the switches of Microsoft's compiler (cl), then the source files, with paths
# from the top of the repository, and perhaps /link, then the linker's switches and libraries. Each switch is translated here, or dropped when
# it only means something to Microsoft's tools, and each one is named in the list below. A switch the list doesn't know stops that test's build
# (NOT BUILT, with the switch named), so nothing is ever dropped without saying so.
#   /I<x> /D<x> /U<x>      -> -I<x> -D<x> -U<x>, as they are, except the Microsoft-only names just below
#   /FI<x>                 -> -include <x> (the file read ahead of every source file: every test's is tests/every_test/every_test.h)
#   /D_MSVC_STL_HARDENING=1 -> -D_GLIBCXX_ASSERTIONS: the standard library's own bounds checks, gcc's own switch for them (every_test.h says why)
#   /DUSE_D3D9             -> -DUSE_NULL_RENDERER, as CMakeLists.txt: there is no Direct3D here, and the renderer that draws nothing stands in
#   /D_WINDOWS /D_WIN32_WINNT=<n>             dropped, as CMakeLists.txt drops _WINDOWS: this isn't a Windows program
#   /D_SECURE_SCL=0 /D_HAS_ITERATOR_DEBUGGING=0  dropped: they are settings of Microsoft's standard library only
#   /std:c++17             -> -std=gnu++17, what CMakeLists.txt's C++17 with CMAKE_CXX_EXTENSIONS ON asks of gcc
#   /O2                    -> -O2; with no /O, cl doesn't optimise and neither does gcc
#   /J                     -> -funsigned-char, which every test gets anyway (a plain char is unsigned in the game, CMakeLists.txt says why)
#   /fp:fast               dropped: every test gets -ffp-contract=off, as the game does (CMakeLists.txt says why)
#   /FC                    -> each source file is given to gcc by its full path. /FC makes cl's __FILE__ the file's full path, and the tests
#                          that read the game's own source find the repository's top from it (rif_mutate_test looks for "/tests/" in it)
#   /EHsc /MD /W<n> /we<n> /sdl  dropped: exceptions are on in g++ anyway; /MD picks Microsoft's run-time library; /W and /we are
#                          warnings (off here, -w, as in the game's Linux build); /sdl is Microsoft's extra checks
#   After /link:
#   <name>.lib             dropped when it is Windows' own (user32.lib, winmm.lib ...): the avpx/platform/linux/ bodies stand in for what the game uses
#   vcpkg_installed/...lib a library we build from source (enet, the post-quantum keys): the test is NOT BUILT until that library is built for Linux
#   /FORCE:UNRESOLVED      -> -Wl,--unresolved-symbols=ignore-all, the same thing: link even with names nobody defines (calling one stops the test)
#   Source files:
#   avpx/platform/windows/platform_<x>_win32.cpp -> avpx/platform/linux/platform_<x>_posix.cpp, the Linux body of the same platform interface (avpx/platform/shared/platform_<x>.h)
#   any other file of the Windows side (di_func.cpp, d3_enumerate.cpp, d3_func.cpp, shader_built_in.cpp)  the test is NOT BUILT: that file is the Windows side, with no Linux body yet
# WHAT WINDOWS GIVES EVERY PROGRAM. On Windows a test gets Windows' own calls (CreateFileA, GetLastError ...) and Microsoft's C library's
# (_snprintf, _stricmp ...) without naming them. The Linux game gets them from two stand-ins, avpx/platform/linux/os_compat_posix.cpp and
# avpx/platform/linux/platform_text_posix.cpp (avpx/platform/linux/POC-SHIMS.md says what each holds). They are built once here, into the library
# <out>/stand-ins/windows-stand-ins.a, and every test is linked with it, after its own files, so the linker takes only what the test uses.
# The library also holds the Linux bodies of two platform interfaces, avpx/platform/linux/platform_time_posix.cpp and avpx/platform/linux/platform_debug_posix.cpp: a test
# whose .args doesn't name the Windows body of one it uses (avpx/platform/windows/platform_time_win32.cpp ...) fails to link on Windows, and links here. That
# Windows failure is the .args' own (the Windows run says so); here the test is let through, to see what its code does on Linux.
# Every test also gets what CMakeLists.txt gives the game: -m32 -msse2 -mfpmath=sse -funsigned-char -ffp-contract=off -D_FILE_OFFSET_BITS=64
# -D_TIME_BITS=64 -w, and the folder avpx/platform/linux/include searched LAST (after the test's own /I folders: CMakeLists.txt says why it must be last).
#
# HOW A TEST IS JUDGED, the same as on Windows (AvP-docs' run-editor-tests.sh): it passes when it ends with code 0 and prints no line starting
# with FAILED. A test that says it tested nothing ("nothing was tested", "usage:", "no level was named" ...) has FAILED. It has 120 seconds.
# A test with a tests/<name>.runargs (the stock levels it needs) is NOT RUN yet: this script doesn't fill in those arguments.
# Each test runs with the PATH cut down to Linux's own folders, so a test that starts a program can't reach Windows' programs through WSL.

set -u

tree="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="${AVPX_LINUX_TESTS_OUT:-$HOME/avpx-linux-tests}"
third="${AVP_THIRD_PARTY_INCLUDE:-}"
jobs="${AVPX_JOBS:-$(nproc)}"
case "$out" in /*) ;; *) echo "build-linux.sh: AVPX_LINUX_TESTS_OUT must be a full path (it is: $out)" >&2; exit 2 ;; esac
case "$jobs" in ''|*[!0-9]*) echo "build-linux.sh: AVPX_JOBS must be a number" >&2; exit 2 ;; esac

# BUILD ONE TEST: bash tests/build-linux.sh --build-one <name>. The script calls itself this way once per test, several at a time. It writes
# <out>/<name>/built.txt: one line, "built", or "NOT BUILT <why>" or "BUILD FAILED <first error>". Its compiler's words go to build.txt there.
build_one() {
	local name="$1" dir="$out/$1" args="$tree/tests/$1.args"
	mkdir -p "$dir/obj"
	: > "$dir/build.txt"
	verdict() { echo "$1" > "$dir/built.txt"; }

	local -a flags=() cflags=() sources=() link=() words=()
	local std="" afterLink=0 fullPaths=0 word src posix
	read -r -a words < <(tr '\r\n\t' '   ' < "$args")
	for word in "${words[@]}"; do
		if [ "$afterLink" -eq 1 ]; then
			case "$word" in
				/FORCE:UNRESOLVED) link+=(-Wl,--unresolved-symbols=ignore-all) ;;
				vcpkg_installed/*.lib) verdict "NOT BUILT it links $word, a library built from source that isn't built for Linux yet"; return ;;
				*/*) verdict "NOT BUILT it links $word, unknown to this script"; return ;;
				*.lib|*.LIB) ;;
				*) verdict "NOT BUILT the linker switch $word is unknown to this script"; return ;;
			esac
			continue
		fi
		case "$word" in
			/link) afterLink=1 ;;
			/std:c++17) std="-std=gnu++17" ;;
			/std:c++20) std="-std=gnu++20" ;;
			/D_MSVC_STL_HARDENING=1) flags+=(-D_GLIBCXX_ASSERTIONS) ;;
			/DUSE_D3D9) flags+=(-DUSE_NULL_RENDERER) ;;
			/D_WINDOWS|/D_WIN32_WINNT=*|/D_SECURE_SCL=0|/D_HAS_ITERATOR_DEBUGGING=0) ;;
			/D_MSVC_STL_HARDENING*|/U_MSVC_STL_HARDENING*) verdict "NOT BUILT $word turns the bounds checks off or changes them"; return ;;
			/D?*) flags+=("-D${word#/D}") ;;
			/U?*) flags+=("-U${word#/U}") ;;
			/FI?*) flags+=(-include "${word#/FI}") ;;
			/I?*) flags+=("-I${word#/I}") ;;
			/O2) flags+=(-O2) ;;
			/FC) fullPaths=1 ;;
			/J|/fp:fast|/EHsc|/MD|/W[0-4]|/we[0-9]*|/sdl) ;;
			/*) verdict "NOT BUILT the compiler switch $word is unknown to this script"; return ;;
			avpx/platform/windows/platform_*_win32.cpp)
				posix="avpx/platform/linux/${word#avpx/platform/windows/}"; posix="${posix%_win32.cpp}_posix.cpp"
				if [ -f "$tree/$posix" ]; then sources+=("$posix"); else verdict "NOT BUILT it builds $word, which has no Linux body ($posix) yet"; return; fi ;;
			avpx/platform/windows/di_func.cpp|avpx/renderer/direct3d9/d3_enumerate.cpp|avpx/renderer/direct3d9/d3_func.cpp|avpx/renderer/direct3d9/shader_built_in.cpp) verdict "NOT BUILT it builds $word, the Windows side, with no Linux body yet"; return ;;
			*.cpp|*.c) sources+=("$word") ;;
			vcpkg_installed/*.lib) verdict "NOT BUILT it links $word, a library built from source that isn't built for Linux yet"; return ;;
			*/*.lib) verdict "NOT BUILT it links $word, unknown to this script"; return ;;
			*.lib|*.LIB) ;;   # a library of Windows' own, named before /link (cl passes it on to the linker): dropped, as after /link
			*) verdict "NOT BUILT the word $word is unknown to this script"; return ;;
		esac
	done
	if [ ${#sources[@]} -eq 0 ]; then verdict "NOT BUILT its .args names no source file"; return; fi

	local -a common=(-m32 -msse2 -mfpmath=sse -funsigned-char -ffp-contract=off -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64 -w)
	local -a last=(-Iavpx/platform/linux/include)
	if [ -n "$third" ]; then last+=("-I$third"); fi
	local -a objects=()
	local i=0 obj base
	for src in "${sources[@]}"; do
		i=$((i+1)); base="$(basename "$src")"; obj="$dir/obj/$i-${base%.*}.o"
		if [ ! -f "$tree/$src" ]; then verdict "NOT BUILT its .args names $src, which isn't there"; return; fi
		if [ "$fullPaths" -eq 1 ]; then src="$tree/$src"; fi
		case "$src" in
			*.c) (cd "$tree" && gcc "${common[@]}" "${flags[@]}" "${last[@]}" -c "$src" -o "$obj") >> "$dir/build.txt" 2>&1 ;;
			*) (cd "$tree" && g++ ${std:+"$std"} "${common[@]}" "${flags[@]}" "${last[@]}" -c "$src" -o "$obj") >> "$dir/build.txt" 2>&1 ;;
		esac
		if [ $? -ne 0 ]; then
			verdict "BUILD FAILED $(grep -m1 -E 'error' "$dir/build.txt" | sed "s#^$tree/##" | cut -c1-300)"; return
		fi
		objects+=("$obj")
	done
	rm -f -- "$dir/$name"
	if ! g++ -m32 "${objects[@]}" "$out/stand-ins/windows-stand-ins.a" "${link[@]}" -o "$dir/$name" -lpthread -ldl -lm >> "$dir/build.txt" 2>&1; then
		verdict "BUILD FAILED link: $(grep -m1 -E 'undefined reference|error' "$dir/build.txt" | sed 's#^.*/obj/##' | cut -c1-300)"; return
	fi
	verdict "built"
}

if [ "${1:-}" = "--build-one" ]; then
	case "${2:-}" in ''|*[!A-Za-z0-9_]*) echo "build-linux.sh: --build-one needs a test's name" >&2; exit 2 ;; esac
	build_one "$2"; exit 0
fi

names=("$@")
if [ ${#names[@]} -eq 0 ]; then
	for a in "$tree"/tests/*.args; do names+=("$(basename "$a" .args)"); done
fi
for n in "${names[@]}"; do
	case "$n" in *[!A-Za-z0-9_]*|"") echo "build-linux.sh: '$n' isn't a test's name" >&2; exit 2 ;; esac
	if [ ! -f "$tree/tests/$n.args" ]; then echo "build-linux.sh: there is no tests/$n.args" >&2; exit 2; fi
done
mkdir -p "$out"

# The stand-ins, with the game's own folders and switches (CMakeLists.txt's), and the bounds checks every test has
standIns="$out/stand-ins"
mkdir -p "$standIns"
rm -f -- "$standIns/windows-stand-ins.a"
standInObjects=()
for src in avpx/platform/linux/os_compat_posix.cpp avpx/platform/linux/platform_text_posix.cpp avpx/platform/linux/platform_time_posix.cpp avpx/platform/linux/platform_debug_posix.cpp; do
	obj="$standIns/$(basename "$src" .cpp).o"
	if ! (cd "$tree" && g++ -std=gnu++17 -m32 -msse2 -mfpmath=sse -funsigned-char -ffp-contract=off -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64 -w \
		-DNDEBUG -DUSE_OPENAL -DUSE_NULL_RENDERER -D_GLIBCXX_ASSERTIONS -Iavpx/engine/core -Iavpx/engine/files -Iavpx/engine/film -Iavpx/engine/maths -Iavpx/engine/network -Iavpx/engine/sound -Iavpx/engine/text -Iavpx/engine/world -Iavpx/game/alien-paths -Iavpx/game/hud -Iavpx/game/level-objects -Iavpx/game/levels -Iavpx/game/main -Iavpx/game/menus -Iavpx/game/player -Iavpx/game/weather-water -Iavpx/platform/linux -Iavpx/platform/shared -Iavpx/renderer/opengl -Iavpx/renderer/shared -Iavpx/testing/support -Iavpx/engine/memory -Iavpx/game/creatures -Iavpx/game/effects -Iavpx/game/weapons -Iavpx/testing/hudson \
		-Iavpx/platform/linux/include ${third:+"-I$third"} -c "$src" -o "$obj") > "$standIns/build.txt" 2>&1; then
		echo "build-linux.sh: the stand-in $src doesn't build, so no test can be linked ($standIns/build.txt says why):" >&2
		grep -m3 error "$standIns/build.txt" >&2; exit 1
	fi
	standInObjects+=("$obj")
done
ar rcs "$standIns/windows-stand-ins.a" "${standInObjects[@]}"

echo "build-linux.sh: building ${#names[@]} tests in $out, $jobs at a time"
printf '%s\n' "${names[@]}" | xargs -P "$jobs" -I{} env AVPX_LINUX_TESTS_OUT="$out" AVP_THIRD_PARTY_INCLUDE="$third" bash "$tree/tests/build-linux.sh" --build-one {}

: > "$out/results.txt"
say() { echo "$1" | tee -a "$out/results.txt"; }
for name in "${names[@]}"; do
	dir="$out/$name"
	built="$(cat "$dir/built.txt" 2>/dev/null || echo "BUILD FAILED the build said nothing")"
	case "$built" in
		built) ;;
		"NOT BUILT "*) say "NOT BUILT     $name (${built#NOT BUILT })"; continue ;;
		*) say "BUILD FAILED  $name (${built#BUILD FAILED })"; continue ;;
	esac
	if [ -f "$tree/tests/$name.runargs" ]; then say "NOT RUN       $name (it has a tests/$name.runargs, which this script doesn't fill in yet)"; continue; fi
	(cd "$tree" && env PATH=/usr/local/bin:/usr/bin:/bin timeout 120 "$dir/$name" > "$dir/run.txt" 2> "$dir/run-err.txt" < /dev/null); code=$?
	oks=$(grep -cE '^\s*ok\s' "$dir/run.txt"); bads=$(grep -cE '^\s*FAILED\s' "$dir/run.txt")
	bounds=""
	if grep -q -E "Assertion '.*' failed" "$dir/run-err.txt"; then bounds=", a bounds check stopped it: $(grep -m1 -o -E "[^ ]+: Assertion '.*' failed" "$dir/run-err.txt" | sed 's#^.*/##' | cut -c1-160)"; fi
	if grep -qE 'nothing was tested|nothing was checked|nothing to run|nothing to check|^usage:|no level was named' "$dir/run.txt"; then
		say "FAILED        $name (it tested nothing)"
	elif [ "$code" -eq 0 ] && [ "$bads" -eq 0 ]; then
		said="$(grep -m1 -o -E "[0-9]+ checks, [0-9]+ failed" "$dir/run.txt")"   # some tests write "ok:", and say their own count at the end
		say "passed        $name ($oks ok${said:+, it says: $said})"
	else
		why="exit $code"; [ "$code" -eq 124 ] && why="out of time (120 s)"; [ "$code" -gt 128 ] && [ "$code" -ne 124 ] && why="exit $code, signal $((code-128))"
		first="$(grep -m1 -E '^\s*FAILED\s' "$dir/run.txt" | cut -c1-200)"
		say "FAILED        $name ($why, $bads FAILED, $oks ok$bounds)${first:+ first: $first}"
	fi
done
echo "build-linux.sh: $(grep -c '^passed' "$out/results.txt") passed, $(grep -c '^FAILED' "$out/results.txt") failed, $(grep -c '^BUILD FAILED' "$out/results.txt") build failed, $(grep -c '^NOT BUILT' "$out/results.txt") not built, $(grep -c '^NOT RUN' "$out/results.txt") not run (of ${#names[@]})"
