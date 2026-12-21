#!/usr/bin/env bash
# check-shipped-library-test.sh: the test of tools/check-shipped-library.sh, which says what a shared library that the release ships IS, by what is in it (Tao 3: nothing a build left
# in it is trusted): a 64-bit shared object, the soname the program asks for, NO run path (a folder of the runner's, found by a program that loads it), and no library asked for that is not on the
# list given. It makes small libraries of its own with the runner's gcc, in a new folder under the temporary folder, and deletes them after: a good one, and one for each way a library can go
# wrong (a run path, a library asked for that is not on the list, another soname, a 32-bit one, a plain file that is no library, a name that is not there).
# Run it from anywhere: bash tools/check-shipped-library-test.sh. It gives back 0 when every check passed. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
CHECK="$HERE/check-shipped-library.sh"
failed=0
ok() { echo "  ok  $1"; }
bad() { echo "  FAILED  $1"; failed=$((failed + 1)); }
work=$(mktemp -d "${TMPDIR:-/tmp}/check-shipped-library-test.XXXXXX") || exit 2
trap 'rm -rf -- "$work"' EXIT

[ -f "$CHECK" ] || { bad "tools/check-shipped-library.sh is not there"; echo "SOME CHECKS FAILED ($failed)"; exit 1; }
command -v gcc > /dev/null || { bad "gcc is not here, so the test cannot make a library"; echo "SOME CHECKS FAILED ($failed)"; exit 1; }

# a library that really uses the C library (puts) and the maths library (sin), so that the linker (which drops what is not used) lists both as asked for
printf '#include <math.h>\n#include <stdio.h>\ndouble half(double x) { puts("half"); return sin(x) / 2; }\n' > "$work/lib.c"
ALLOWED="libc.so.6 libm.so.6"
mk() { # mk NAME EXTRA gcc words...: a shared library named NAME in the work folder
	local name=$1; shift
	gcc -shared -fPIC -o "$work/$name" "$work/lib.c" "$@" -lm 2> "$work/gcc.err" || { bad "gcc could not make $name: $(head -n 2 "$work/gcc.err" | tr '\n' ' ')"; return 1; }
}
says() { # says WHAT EXPECTED_CODE WORDS ARGS...: run the check, want that exit code and words in what it said
	local what=$1 want=$2 words=$3; shift 3
	local said code
	said=$(bash "$CHECK" "$@" 2>&1); code=$?
	if [ "$code" -eq "$want" ] && { [ -z "$words" ] || printf '%s' "$said" | grep -qi -- "$words"; }; then ok "$what"
	else bad "$what: exit $code (wanted $want), said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
}

mk libgood.so.1 -Wl,-soname,libopenal.so.1 && says "a 64-bit library with the soname asked for, no run path, only the libraries on the list: passes" 0 "" "$work/libgood.so.1" libopenal.so.1 "$ALLOWED"
mk librpath.so.1 -Wl,-soname,libopenal.so.1 -Wl,-rpath,/home/runner/work/build/lib && says "a library with a run path (a folder of the runner's): refused" 1 "run path" "$work/librpath.so.1" libopenal.so.1 "$ALLOWED"
mk libsoname.so.1 -Wl,-soname,libother.so.1 && says "a library with another soname: refused" 1 "soname" "$work/libsoname.so.1" libopenal.so.1 "$ALLOWED"
mk libmore.so.1 -Wl,-soname,libopenal.so.1 -Wl,--no-as-needed -lstdc++ && says "a library that asks for one more library than the list (libstdc++): refused, and the words name the list" 1 "asks for" "$work/libmore.so.1" libopenal.so.1 "$ALLOWED"
says "a library that asks for fewer than the list says: refused (the list is exact, as the program's is)" 1 "asks for" "$work/libgood.so.1" libopenal.so.1 "libc.so.6 libm.so.6 libdl.so.2"
if gcc -m32 -shared -fPIC -o "$work/lib32.so.1" "$work/lib.c" -Wl,-soname,libopenal.so.1 2> /dev/null; then
	says "a 32-bit library: refused" 1 "64-bit" "$work/lib32.so.1" libopenal.so.1 "libc.so.6"
else
	ok "(no 32-bit gcc here: the 32-bit case is made from a 64-bit file's header instead)"
	cp "$work/libgood.so.1" "$work/lib32.so.1"; printf '\001' | dd of="$work/lib32.so.1" bs=1 seek=4 count=1 conv=notrunc 2> /dev/null   # byte 5 of an ELF file is its class: 1 is 32-bit, 2 is 64-bit
	says "a file whose header says 32-bit: refused" 1 "64-bit\|elf" "$work/lib32.so.1" libopenal.so.1 "$ALLOWED"
fi
printf 'this is not a library\n' > "$work/libtext.so.1"
says "a plain text file with a library's name: refused" 1 "elf\|library" "$work/libtext.so.1" libopenal.so.1 "$ALLOWED"
says "a name that is not there: refused" 1 "no file\|not there" "$work/libnothere.so.1" libopenal.so.1 "$ALLOWED"
mkdir "$work/afolder" && says "a folder where the library should be: refused" 1 "no file\|not a file\|regular" "$work/afolder" libopenal.so.1 "$ALLOWED"
ln -s libgood.so.1 "$work/liblink.so.1"
says "a link to a good library: passes (the build's name is a link to the versioned file; what it points at is read)" 0 "" "$work/liblink.so.1" libopenal.so.1 "$ALLOWED"
says "no arguments: says how it is used, exit 2" 2 "usage" 

if [ "$failed" -ne 0 ]; then echo "SOME CHECKS FAILED ($failed)"; exit 1; fi
echo "All checks passed"
exit 0
