#!/usr/bin/env bash
# run-utf8-tests.sh: builds and runs utf8_convert_test (the Linux compatibility layer's MultiByteToWideChar and WideCharToMultiByte: strict UTF-8, Windows' flags and errors) on Linux (Ubuntu, gcc),
# and with "mutations" as the first word, each mutation red: the real os_compat_posix.cpp with one line broken, which the test must catch. Written 2026-12-20 for the AvP port.
#
#   bash tests/linux/run-utf8-tests.sh [mutations] [folder of the third-party headers: AL/, enet/, fmt/ ...]
#
# It needs no X server and no card. The mutations work on a COPY (the repository's file is never changed); one is RED when the test fails to build, crashes, or says "M failed" with M above 0;
# one that stays green is a SURVIVOR, said at the end, and the exit code is then 1.
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"
mode=""
[ "${1:-}" = "mutations" ] && { mode=mutations; shift; }
third="${1:-}"
out="${TMPDIR:-/tmp}/avp-utf8-$$"
mkdir -p "$out"

inc=""
for d in avpx/engine/core avpx/engine/files avpx/engine/film avpx/engine/maths avpx/engine/network avpx/engine/sound avpx/engine/text avpx/engine/world avpx/game/alien-paths avpx/game/hud avpx/game/level-objects avpx/game/levels avpx/game/main avpx/game/menus avpx/game/player avpx/game/weather-water avpx/platform/linux avpx/platform/shared avpx/renderer/opengl avpx/renderer/shared avpx/testing/support avpx/engine/memory avpx/game/creatures avpx/game/effects avpx/game/weapons avpx/testing/hudson \
	dependencies/libbinkdec/include dependencies/libsmackerdec/include avpx/platform/linux/include; do
	inc="$inc -I$root/$d"
done
[ -n "$third" ] && inc="$inc -I$third"

case "${AVP_WORD:-32}" in
	32) wordflag=-m32 ;;
	64) wordflag=-m64 ;;
	*) echo "AVP_WORD is 32 or 64, not '${AVP_WORD}'"; exit 2 ;;
esac
flags="-std=gnu++17 $wordflag -msse2 -mfpmath=sse -funsigned-char -ffp-contract=off -w -DNDEBUG -DUSE_OPENAL -DUSE_NULL_RENDERER -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64"

build() { # <os_compat_posix.cpp to use> <program>
	g++ $flags $inc "$root/tests/linux/utf8_convert_test.cpp" "$1" -lpthread -o "$2" 2>"$out/build.txt"
}

if [ -z "$mode" ]; then
	echo "== utf8_convert_test"
	build "$root/avpx/platform/linux/os_compat_posix.cpp" "$out/t" || { echo "utf8_convert_test did not build"; head -20 "$out/build.txt"; rm -rf "$out"; exit 1; }
	"$out/t"; status=$?
	rm -rf "$out"
	exit $status
fi

survivors=0
mutate() { # <name> <sed expression>
	local name=$1 expr=$2
	tr -d '\r' < "$root/avpx/platform/linux/os_compat_posix.cpp" > "$out/orig.cpp"
	sed "$expr" "$out/orig.cpp" > "$out/mut.cpp"
	if cmp -s "$out/mut.cpp" "$out/orig.cpp"; then echo "  NOT MADE   $name   (the sed changed nothing: the line it looks for has moved)"; survivors=$((survivors + 1)); return; fi
	if ! build "$out/mut.cpp" "$out/p"; then echo "  RED (does not build)   $name"; return; fi
	local result code
	result=$(timeout 60 "$out/p" 2>&1); code=$?
	if [ $code -ne 0 ]; then echo "  RED   $name   ($(echo "$result" | grep -c FAILED) checks failed, exit $code)"; else echo "  SURVIVED   $name"; survivors=$((survivors + 1)); fi
}
echo "== mutations of os_compat_posix.cpp's UTF-8 conversions (each is the real file with one line broken)"
mutate "an overlong two-byte letter is taken (C0, C1)"        's/first >= 0xC2 \&\& first <= 0xDF/first >= 0xC0 \&\& first <= 0xDF/'
mutate "an overlong three-byte letter is taken (E0 80 ..)"    's/if (first == 0xE0) low = 0xA0;/;/'
mutate "an overlong four-byte letter is taken (F0 80 ..)"     's/if (first == 0xF0) low = 0x90;/;/'
mutate "a surrogate is taken (ED A0 ..)"                      's/if (first == 0xED) high = 0x9F;/;/'
mutate "a letter above U+10FFFF is taken (F4 90 ..)"          's/if (first == 0xF4) high = 0x8F;/;/'
mutate "a stray byte (80 to C1, F5 to FF) is taken"           's/\*used = 1;   \/\/ starts no letter.*/*code = first; *used = 1; return true;/'
mutate "a letter cut short by the count reads past it"        's/if (at + k >= length)/if (false)/'
mutate "MB_ERR_INVALID_CHARS is ignored"                      's/if (flags \& MB_ERR_INVALID_CHARS)/if (false)/'
mutate "a room too small is written to (bytes to wide)"       's/if (pass == 0 \&\& toRoom > 0 \&\& put > (size_t)toRoom)/if (false)/'
mutate "a wide surrogate or above U+10FFFF is a letter"       's/if ((code >= 0xD800 \&\& code <= 0xDFFF) || code > 0x10FFFF)/if (false)/'
mutate "WC_ERR_INVALID_CHARS is ignored"                      's/if (flags \& WC_ERR_INVALID_CHARS)/if (false)/'
mutate "a replaced letter says nothing in *usedDefault"       's/\*usedDefault = TRUE;/;/'
mutate "a room too small is written to (wide to bytes)"       's/if (pass == 0 \&\& toBytes > 0 \&\& put > (size_t)toBytes)/if (false)/'
mutate "an embedded zero ends the narrowing"                  's/size_t const count = (fromChars < 0) ? wcslen(from) + 1 : (size_t)fromChars;/size_t const count = (fromChars < 0) ? wcslen(from) + 1 : wcslen(from);/'
mutate "a bad wide name goes on as the name U+FFFD makes of it (Narrow)" 's/if (!AppendUtf8(made, (unsigned long)(unsigned int)\*text, \&added))/AppendUtf8(made, (unsigned long)(unsigned int)*text, \&added); if (false)/'
# each of the file calls: the check of its name taken out (the call then goes on with what it has)
for fn in PosixShim_CreateFileW "DWORD GetFileAttributesW" "BOOL GetFileAttributesExW" PosixShim_MoveFileExW PosixShim_DeleteFileW "BOOL CreateDirectoryW" SetCurrentDirectoryW GetDiskFreeSpaceExW; do
	mutate "$fn does not check its name" "/$fn(/,/^}/ s/if (!Narrow(\(path\|from\|folder\), \&\(name\|fromName\|path\)))/if (false)/; /$fn(/,/^}/ s/if (folder \&\& !Narrow(folder, \&path))/if (false)/; /$fn(/,/^}/ s/if (!Narrow(from, \&fromName) || !Narrow(to, \&toName))/if (false)/"
done
rm -rf "$out"
echo "survivors: $survivors"
[ $survivors -eq 0 ] || exit 1
exit 0
